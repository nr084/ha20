// WCX-HA 2.4 • © nr084, 30.12.2026 • GPL-2.0
#define NOMINMAX
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <share.h>
#include <string>
#include <vector>
#include <set>
#include <memory>
#include <algorithm>
#include <atomic>
#include <ctime>
#include "HAEngine.h"
#include "Theme.h"
#pragma pack(push,1)
#include "wcx.h"
#pragma pack(pop)
using namespace std;
#define API extern "C" __declspec(dllexport)
#ifdef __i386__
#define WCX_NAME(n) __asm__("_" #n)
#else
#define WCX_NAME(n)
#endif
#define FAIL catch(int e){return e;} catch(...){return E_NO_MEMORY;}

wstring wide(const wchar_t* s){return s?s:L"";}
wstring decode(const char* s,UINT cp){
    if(!s || !*s) return {};
    int n=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,s,-1,nullptr,0);
    if(!n) throw E_BAD_DATA;
    wstring r(n,0);
    if(MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,s,-1,r.data(),n)!=n) throw E_BAD_DATA;
    r.pop_back();
    return r;
}
wstring wide(const char* s){return decode(s,GetACP());}
string narrow(const wstring& s,UINT cp=GetACP()){
    DWORD flags=cp==CP_UTF8 || cp==54936?WC_ERR_INVALID_CHARS:WC_NO_BEST_FIT_CHARS;
    int n=WideCharToMultiByte(cp,flags,s.c_str(),-1,nullptr,0,nullptr,nullptr);
    if(!n) throw E_BAD_DATA;
    string r(n,0);
    if(WideCharToMultiByte(cp,flags,s.c_str(),-1,r.data(),n,nullptr,nullptr)!=n) throw E_BAD_DATA;
    r.pop_back();
    if(decode(r.c_str(),cp)!=s) throw E_BAD_DATA;
    return r;
}
void validate(const wstring& path){
    if(path.empty() || path.size()>=1024) throw E_BAD_DATA;
    for(size_t i=0;i<path.size();){
        auto end=path.find(L'\\',i);
        auto part=path.substr(i,end-i);
        if(part.empty() || part.back()=='.' || part.back()==' ' ||
           part.find_first_of(L":/*?\"<>|")!=wstring::npos) throw E_BAD_DATA;
        for(auto c:part) if(c<32) throw E_BAD_DATA;
        auto base=part.substr(0,part.find_first_of(L". "));
        CharUpperBuffW(base.data(),base.size());
        if(base==L"CON" || base==L"NUL" || base==L"PRN" || base==L"AUX" ||
          (base.size()==4 && (base.starts_with(L"COM") || base.starts_with(L"LPT")) &&
           wcschr(L"0123456789¹²³",base[3]))) throw E_BAD_DATA;
        if(end==wstring::npos) break;
        i=end+1;
    }
}
// HA v2 carries no code-page tag. Never guess from a particular entry.
struct Encoding { UINT id; const wchar_t* label; };
constexpr Encoding pages[]={
    {CP_ACP,L"Windows ANSI"}, {CP_OEMCP,L"DOS OEM"},
    {866,L"DOS 866"}, {1251,L"Windows 1251"}, {437,L"DOS 437"},
    {850,L"DOS 850"}, {1252,L"Windows 1252"}, {CP_UTF8,L"UTF-8"}
};
atomic<UINT> namePage{CP_ACP};
UINT archivePage(){
    UINT cp=namePage.load();
    return cp==CP_ACP?GetACP():cp==CP_OEMCP?GetOEMCP():cp;
}
constexpr char boundary=char(0xff);
struct StoredName {
    string dir,leaf;
    StoredName(const wstring& path,UINT cp){
        // Split before encoding. A DBCS trail byte may equal 0x5c.
        for(size_t start=0;;){
            auto end=path.find(L'\\',start);
            auto part=narrow(path.substr(start,end-start),cp);
            if(part.empty() || part.find(boundary)!=string::npos) throw E_BAD_DATA;
            if(end==wstring::npos){leaf=std::move(part);break;}
            dir+=part;
            dir+=boundary;
            start=end+1;
        }
        if(dir.size()>1023 || leaf.size()>1023) throw E_BAD_DATA;
    }
};
wstring readName(const string& dir,const string& leaf,UINT cp){
    auto component=[cp](const string& bytes){
        auto value=decode(bytes.c_str(),cp);
        if(value.empty() || value.find(L'\\')!=wstring::npos || narrow(value,cp)!=bytes)
            throw E_BAD_DATA;
        return value;
    };
    wstring result;
    for(size_t start=0;start<dir.size();){
        auto end=dir.find(boundary,start);
        result+=component(dir.substr(start,end-start));
        result+=L'\\';
        if(end==string::npos) break;
        start=end+1;
    }
    result+=component(leaf);
    validate(result);
    return result;
}
using File=unique_ptr<FILE,decltype(&fclose)>;
void seek(FILE* f,long long offset){if(_fseeki64(f,offset,SEEK_SET)) throw E_EREAD;}
long long tell(FILE* f){auto p=_ftelli64(f); if(p<0) throw E_EREAD; return p;}
void writeBytes(FILE* f,const void* p,size_t n){if(fwrite(p,1,n,f)!=n) throw E_EWRITE;}
void readBytes(FILE* f,void* p,size_t n){if(fread(p,1,n,f)!=n) throw E_EREAD;}
struct Transaction {
    wstring dest,temp;
    File file{nullptr,fclose};
    Transaction(const wstring& path):dest(path){
        for(int i=0;i<64;i++){
            temp=dest+L".ha-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(i);
            int fd=_wopen(temp.c_str(),_O_BINARY|_O_CREAT|_O_EXCL|_O_RDWR,0600);
            if(fd<0) continue;
            file.reset(_fdopen(fd,"w+b"));
            if(file) return;
            _close(fd);
            DeleteFileW(temp.c_str());
            break;
        }
        throw E_ECREATE;
    }
    void commit(bool replace=true){
        if(fclose(file.release())) throw E_EWRITE;
        if(!MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH|
            (replace?MOVEFILE_REPLACE_EXISTING:0))) throw E_EWRITE;
        temp.clear();
    }
    ~Transaction(){file.reset(); if(!temp.empty()) DeleteFileW(temp.c_str());}
};
struct Progress {
    tProcessDataProc a{};
    tProcessDataProcW w{};
    void operator()(int n) const {
        if((w && !w(nullptr,n)) || (a && !a(nullptr,n))) throw E_EABORTED;
    }
};
thread_local Progress packProgress;
#pragma pack(push,1)
struct Header {BYTE type; DWORD packed,size,crc,stamp;};
#pragma pack(pop)
static_assert(sizeof(Header)==17);
struct Archive {
    wstring path,name;
    File file;
    int mode;
    Progress progress;
    Header h{};
    BYTE attr{};
    long long length,start,data,next=4;
    WORD count{};
    bool ready=false;
    const UINT cp;
    Archive(wstring p,int m,UINT page=archivePage()):path(p),file(_wfopen(p.c_str(),L"rb"),fclose),mode(m),cp(page){
        if(!file) throw E_EOPEN;
        length=_filelengthi64(_fileno(file.get()));
        WORD id;
        readBytes(file.get(),&id,2);
        if(id!=0x4148) throw E_UNKNOWN_FORMAT;
        readBytes(file.get(),&count,2);
    }
    string field(){
        string s;
        for(;;){
            int c=getc(file.get());
            if(!c) return s;
            if(c<0 || s.size()>=1023) throw E_BAD_ARCHIVE;
            s+=char(c);
        }
    }
    bool advance(){
        ready=false;
        FILE* f=file.get();
        while(next<length){
            seek(f,start=next);
            readBytes(f,&h,sizeof h);
            auto dir=field();
            auto leaf=field();
            BYTE len,md[255]{};
            readBytes(f,&len,1);
            readBytes(f,md,len);
            data=tell(f);
            next=data+h.packed;
            if(next>length) throw E_BAD_ARCHIVE;
            if(h.type==255) continue;
            if(!count) throw E_BAD_ARCHIVE;
            --count;
            if((h.type>>4)!=2) throw E_NOT_SUPPORTED;
            h.type&=15;
            if(h.type>2 && h.type!=14 && h.type!=15) throw E_NOT_SUPPORTED;
            if(h.type==0 && h.packed!=h.size) throw E_BAD_DATA;
            if(h.type==14 && (h.packed || h.size)) throw E_BAD_DATA;
            name=readName(dir,leaf,cp);
            attr=h.type==14?16:(len>=2 && md[0]==1?md[1]&39:32);
            return ready=true;
        }
        if(count) throw E_BAD_ARCHIVE;
        return false;
    }
};

template<class T> HANDLE openArchive(T* d) try {
    d->OpenResult=0;
    return new Archive(wide(d->ArcName),d->OpenMode);
} catch(int e){d->OpenResult=e;return nullptr;}
  catch(...){d->OpenResult=E_NO_MEMORY;return nullptr;}

template<class C,size_t N> void copyName(C (&buf)[N],const wstring& s){
    auto put=[&](auto& value){
        if(value.size()>=N) throw E_SMALL_BUF;
        copy(value.begin(),value.end(),buf);
        buf[value.size()]=0;
    };
    if constexpr(sizeof(C)==2) put(s);
    else {auto a=narrow(s);put(a);}
}
template<class T> int header(Archive* a,T* out) try {
    if(!a || !out) return E_EREAD;
    if(!a->advance()) return E_END_ARCHIVE;
    T t{};
    copyName(t.FileName,a->name);
    copyName(t.ArcName,a->path);
    t.PackSize=a->h.packed;
    t.UnpSize=a->h.size;
    t.FileCRC=a->h.crc;
    t.FileAttr=a->attr;
    t.Method=a->h.type;
    time_t ts=a->h.stamp;
    tm local{};
    if(!localtime_s(&local,&ts) && local.tm_year>=80)
        t.FileTime=((unsigned(local.tm_year)-80)<<25)|((local.tm_mon+1)<<21)|
            (local.tm_mday<<16)|(local.tm_hour<<11)|(local.tm_min<<5)|(local.tm_sec/2);
    *out=t;
    return 0;
} FAIL

wstring join(wstring dir,const wstring& leaf){
    if(!dir.empty() && dir.back()!=L'\\' && dir.back()!=L'/') dir+=L'\\';
    return dir+leaf;
}
template<class C> int process(Archive* a,int op,C* dir,C* name) try {
    if(!a || !a->ready) return E_EREAD;
    a->ready=false;
    if(op==PK_SKIP || a->mode==PK_OM_LIST) return 0;
    if(op!=PK_TEST && op!=PK_EXTRACT) return E_NOT_SUPPORTED;
    if(a->h.type==15) return E_NOT_SUPPORTED;
    unique_ptr<Transaction> dest;
    if(op==PK_EXTRACT){
        auto path=join(wide(dir),name?wide(name):a->name);
        if(path.empty()) return E_ECREATE;
        if(a->h.type==14){
            if(CreateDirectoryW(path.c_str(),nullptr)) return 0;
            if(GetLastError()!=ERROR_ALREADY_EXISTS) return E_ECREATE;
            auto attr=GetFileAttributesW(path.c_str());
            return attr!=INVALID_FILE_ATTRIBUTES && (attr&FILE_ATTRIBUTE_DIRECTORY)?0:E_ECREATE;
        }
        dest=make_unique<Transaction>(path);
    }
    if(a->h.type==14) return 0;
    auto engine=make_unique<HAEngine>();
    engine->progress=a->progress;
    seek(a->file.get(),a->data);
    auto crc=engine->run(a->h.type,false,a->file.get(),dest?dest->file.get():nullptr,
                         a->h.packed,a->h.size);
    if(crc!=a->h.crc) return E_BAD_DATA;
    if(dest){
        ULARGE_INTEGER stamp{};
        stamp.QuadPart=(11644473600ULL+a->h.stamp)*10000000;
        FILETIME ft{stamp.LowPart,stamp.HighPart};
        if(fflush(dest->file.get()) || !SetFileTime((HANDLE)_get_osfhandle(_fileno(dest->file.get())),nullptr,nullptr,&ft)) return E_EWRITE;
        dest->commit();
    }
    return 0;
} FAIL
API HANDLE WINAPI OpenArchive(tOpenArchiveData* d) WCX_NAME(OpenArchive);
API HANDLE WINAPI OpenArchive(tOpenArchiveData* d){return openArchive(d);}
API HANDLE WINAPI OpenArchiveW(tOpenArchiveDataW* d) WCX_NAME(OpenArchiveW);
API HANDLE WINAPI OpenArchiveW(tOpenArchiveDataW* d){return openArchive(d);}
API int WINAPI ReadHeader(Archive* a,tHeaderData* h) WCX_NAME(ReadHeader);
API int WINAPI ReadHeader(Archive* a,tHeaderData* h){return header(a,h);}
API int WINAPI ReadHeaderEx(Archive* a,tHeaderDataEx* h) WCX_NAME(ReadHeaderEx);
API int WINAPI ReadHeaderEx(Archive* a,tHeaderDataEx* h){return header(a,h);}
API int WINAPI ReadHeaderExW(Archive* a,tHeaderDataExW* h) WCX_NAME(ReadHeaderExW);
API int WINAPI ReadHeaderExW(Archive* a,tHeaderDataExW* h){return header(a,h);}
API int WINAPI ProcessFile(Archive* a,int op,char* d,char* n) WCX_NAME(ProcessFile);
API int WINAPI ProcessFile(Archive* a,int op,char* d,char* n){return process(a,op,d,n);}
API int WINAPI ProcessFileW(Archive* a,int op,WCHAR* d,WCHAR* n) WCX_NAME(ProcessFileW);
API int WINAPI ProcessFileW(Archive* a,int op,WCHAR* d,WCHAR* n){return process(a,op,d,n);}
API int WINAPI CloseArchive(Archive* a) WCX_NAME(CloseArchive);
API int WINAPI CloseArchive(Archive* a){delete a;return 0;}
API BOOL WINAPI CanYouHandleThisFileW(WCHAR* p) WCX_NAME(CanYouHandleThisFileW);
API BOOL WINAPI CanYouHandleThisFileW(WCHAR* p) try {
    Archive a(wide(p),0);
    return a.advance() || a.length==4;
} catch(...){return FALSE;}
API BOOL WINAPI CanYouHandleThisFile(char* p) WCX_NAME(CanYouHandleThisFile);
API BOOL WINAPI CanYouHandleThisFile(char* p) try {
    return CanYouHandleThisFileW(wide(p).data());
} catch(...){return FALSE;}
API void WINAPI SetChangeVolProc(HANDLE,tChangeVolProc) WCX_NAME(SetChangeVolProc);
API void WINAPI SetChangeVolProc(HANDLE,tChangeVolProc){}
API void WINAPI SetChangeVolProcW(HANDLE,tChangeVolProcW) WCX_NAME(SetChangeVolProcW);
API void WINAPI SetChangeVolProcW(HANDLE,tChangeVolProcW){}
Progress& callback(Archive* a){
    return !a || a==INVALID_HANDLE_VALUE?packProgress:a->progress;
}
API void WINAPI SetProcessDataProc(Archive* a,tProcessDataProc cb) WCX_NAME(SetProcessDataProc);
API void WINAPI SetProcessDataProc(Archive* a,tProcessDataProc cb){callback(a)={cb,nullptr};}
API void WINAPI SetProcessDataProcW(Archive* a,tProcessDataProcW cb) WCX_NAME(SetProcessDataProcW);
API void WINAPI SetProcessDataProcW(Archive* a,tProcessDataProcW cb){callback(a)={nullptr,cb};}
API int WINAPI GetPackerCaps() WCX_NAME(GetPackerCaps);
API int WINAPI GetPackerCaps(){
    return PK_CAPS_NEW|PK_CAPS_MODIFY|PK_CAPS_MULTIPLE|PK_CAPS_DELETE|
        PK_CAPS_OPTIONS|PK_CAPS_BY_CONTENT|PK_CAPS_SEARCHTEXT;
}

atomic<int> method{2};
wstring ini;
API void WINAPI PackSetDefaultParams(PackDefaultParamStruct* p) WCX_NAME(PackSetDefaultParams);
API void WINAPI PackSetDefaultParams(PackDefaultParamStruct* p) try {
    ini=wide(p->DefaultIniName);
    int m=GetPrivateProfileIntW(L"HA20",L"Method",2,ini.c_str());
    method=m>=0 && m<=2?m:2;
    UINT cp=GetPrivateProfileIntW(L"HA20",L"CodePage",CP_ACP,ini.c_str());
    namePage=any_of(begin(pages),end(pages),[cp](auto page){return page.id==cp;})?cp:CP_ACP;
} catch(...) {}
INT_PTR CALLBACK settings(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        SetWindowLongPtrW(w,DWLP_USER,lp);
        reinterpret_cast<theme::Dialog*>(lp)->refresh(w,true);
        CheckRadioButton(w,100,102,100+method.load());
        HWND box=GetDlgItem(w,104);
        for(auto [cp,label]:pages){
            wchar_t systemLabel[64]{};
            if(cp==CP_ACP || cp==CP_OEMCP){
                swprintf(systemLabel,size(systemLabel),L"%ls (%u)",label,cp==CP_ACP?GetACP():GetOEMCP());
                label=systemLabel;
            }
            auto row=SendMessageW(box,CB_ADDSTRING,0,(LPARAM)label);
            if(row<0) continue;
            SendMessageW(box,CB_SETITEMDATA,row,cp);
            if(cp==namePage.load()) SendMessageW(box,CB_SETCURSEL,row,0);
        }
        return TRUE;
    }
    auto style=reinterpret_cast<theme::Dialog*>(GetWindowLongPtrW(w,DWLP_USER));
    if(style){
        if(msg==WM_SETTINGCHANGE || msg==WM_THEMECHANGED || msg==WM_SYSCOLORCHANGE)
            PostMessageW(w,WM_APP+22,0,0);
        if(msg==WM_APP+22) style->refresh(w);
        if(auto brush=style->colors(msg,wp)) return brush;
    }
    if(msg!=WM_COMMAND) return FALSE;
    if(LOWORD(wp)==IDOK){
        auto row=SendDlgItemMessageW(w,104,CB_GETCURSEL,0,0);
        if(row!=CB_ERR){
            UINT cp=UINT(SendDlgItemMessageW(w,104,CB_GETITEMDATA,row,0));
            namePage=cp;
            wchar_t value[12]{};
            swprintf(value,size(value),L"%u",cp);
            if(!ini.empty()) WritePrivateProfileStringW(L"HA20",L"CodePage",value,ini.c_str());
        }
        for(int i=0;i<3;i++) if(IsDlgButtonChecked(w,100+i)){
            method=i;
            wchar_t value[]={wchar_t('0'+i),0};
            if(!ini.empty()) WritePrivateProfileStringW(L"HA20",L"Method",value,ini.c_str());
        }
    } else if(LOWORD(wp)!=IDCANCEL) return FALSE;
    EndDialog(w,0);
    return TRUE;
}
API void WINAPI ConfigurePacker(HWND parent,HINSTANCE module) WCX_NAME(ConfigurePacker);
API void WINAPI ConfigurePacker(HWND parent,HINSTANCE module){
    const int dialog = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN ? 1 : 2;
    theme::Dialog style{parent};
    DialogBoxParamW(module,MAKEINTRESOURCEW(dialog),parent,settings,(LPARAM)&style);
}

struct Item {
    wstring path,name;
    File held{nullptr,fclose};
};
struct NameLess {
    bool operator()(const wstring& a,const wstring& b) const {
        return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_LESS_THAN;
    }
};
struct Selection {
    set<wstring,NameLess> names,trees;
    void add(const wstring& name,bool tree){
        if(!(tree?trees:names).insert(name).second) throw E_BAD_DATA;
    }
    bool matches(const wstring& name) const {
        if(names.contains(name)) return true;
        if(trees.empty()) return false;
        if(trees.contains(name)) return true;
        for(auto pos=name.find(L'\\');pos!=wstring::npos;pos=name.find(L'\\',pos+1))
            if(trees.contains(name.substr(0,pos))) return true;
        return false;
    }
};
void append(FILE* f,Item& item,int codec,bool moveSource,UINT cp){
    StoredName stored(item.name,cp);
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if(!GetFileAttributesExW(item.path.c_str(),GetFileExInfoStandard,&info)) throw E_EOPEN;
    bool folder=info.dwFileAttributes&16;
    if(info.nFileSizeHigh && !folder) throw E_NOT_SUPPORTED;
    Header h{};
    h.size=folder?0:info.nFileSizeLow;
    h.type=0x20|(folder?14:h.size?codec:0);
    ULARGE_INTEGER stamp{};
    stamp.LowPart=info.ftLastWriteTime.dwLowDateTime;
    stamp.HighPart=info.ftLastWriteTime.dwHighDateTime;
    h.stamp=DWORD(clamp<long long>(stamp.QuadPart/10000000LL-11644473600LL,0,0xffffffffLL));
    auto pos=tell(f);
    writeBytes(f,&h,sizeof h);
    writeBytes(f,stored.dir.c_str(),stored.dir.size()+1);
    writeBytes(f,stored.leaf.c_str(),stored.leaf.size()+1);
    BYTE md[]={2,1,BYTE(info.dwFileAttributes&55)};
    writeBytes(f,md,3);
    if(folder) return;
    File src(nullptr,fclose);
    if(moveSource){
        // Keep this exact file locked until the new archive has been verified and committed.
        if(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) throw E_NOT_SUPPORTED;
        HANDLE handle=CreateFileW(item.path.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ,
                                  nullptr,OPEN_EXISTING,0,nullptr);
        if(handle==INVALID_HANDLE_VALUE) throw E_EOPEN;
        int fd=_open_osfhandle((intptr_t)handle,_O_RDONLY|_O_BINARY);
        if(fd<0){CloseHandle(handle);throw E_EOPEN;}
        src.reset(_fdopen(fd,"rb"));
        if(!src){_close(fd);throw E_EOPEN;}
    } else src.reset(_wfsopen(item.path.c_str(),L"rb",_SH_DENYWR));
    if(!src || _filelengthi64(_fileno(src.get()))!=h.size) throw E_EOPEN;
    auto engine=make_unique<HAEngine>();
    engine->progress=packProgress;
    h.crc=engine->run(h.type&15,true,src.get(),f,h.size,0xffffffff);
    if(moveSource) item.held=std::move(src);
    h.packed=engine->produced;
    auto end=tell(f);
    seek(f,pos);
    writeBytes(f,&h,sizeof h);
    seek(f,end);
}
template<class C> int modify(C* archive,C* sub,C* root,C* list,int flags,bool remove) try {
    if(flags&PK_PACK_ENCRYPT) return E_NOT_SUPPORTED;
    if(!list || !*list) return E_NO_FILES;
    wstring path=wide(archive);
    const UINT cp=archivePage();
    vector<Item> items;
    Selection selection;
    for(auto p=list;*p;p+=char_traits<C>::length(p)+1){
        auto rel=wide(p);
        if(rel.ends_with(L"\\*.*")) rel.resize(rel.size()-3);
        bool folder=rel.back()=='\\';
        if(!remove) validate(rel);
        auto src=join(wide(root),rel);
        if(folder) {rel.pop_back();src.pop_back();}
        if(!remove && !(flags&PK_PACK_SAVE_PATHS)) rel.erase(0,rel.rfind(L'\\')+1);
        auto name=join(wide(sub),rel);
        validate(name);
        selection.add(name,folder && remove);
        items.push_back({src,name});
    }
    bool exists=GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;
    if(!exists && (remove || GetLastError()!=ERROR_FILE_NOT_FOUND)) return E_EOPEN;
    Transaction tx(path);
    auto f=tx.file.get();
    writeBytes(f,"HA\0",4);
    unsigned count=0;
    bool matched=false;
    if(exists){
        Archive old(path,0,cp);
        while(old.advance()){
            if(selection.matches(old.name)){matched=true;continue;}
            ++count;
            seek(old.file.get(),old.start);
            for(auto left=old.next-old.start;left;){
                char buf[32768];
                size_t n=min<long long>(sizeof buf,left);
                readBytes(old.file.get(),buf,n);
                writeBytes(f,buf,n);
                left-=n;
            }
        }
    }
    if(remove && !matched) return E_NO_FILES;
    if(!remove){
        int codec=method.load();
        for(auto& item:items){
            if(++count>65535) return E_TOO_MANY_FILES;
            append(f,item,codec,flags&PK_PACK_MOVE_FILES,cp);
        }
    }
    seek(f,2);
    writeBytes(f,&count,2);
    if(flags&PK_PACK_MOVE_FILES){
        if(fflush(f)) return E_EWRITE;
        Archive verify(tx.temp,PK_OM_EXTRACT,cp);
        while(verify.advance()){
            int status=process<WCHAR>(&verify,PK_TEST,nullptr,nullptr);
            if(status) return status;
        }
    }
    tx.commit(exists);
    if(flags&PK_PACK_MOVE_FILES){
        FILE_DISPOSITION_INFO disposition{TRUE};
        for(auto& item:items) if(item.held){
            HANDLE handle=(HANDLE)_get_osfhandle(_fileno(item.held.get()));
            if(!SetFileInformationByHandle(handle,FileDispositionInfo,&disposition,sizeof disposition))
                return E_EWRITE;
            item.held.reset();
        }
        for(auto it=items.rbegin();it!=items.rend();++it)
            if(GetFileAttributesW(it->path.c_str())==FILE_ATTRIBUTE_DIRECTORY)
                RemoveDirectoryW(it->path.c_str());
    }
    return 0;
} FAIL
API int WINAPI PackFilesW(WCHAR* p,WCHAR* s,WCHAR* r,WCHAR* l,int f) WCX_NAME(PackFilesW);
API int WINAPI PackFilesW(WCHAR* p,WCHAR* s,WCHAR* r,WCHAR* l,int f){return modify(p,s,r,l,f,false);}
API int WINAPI PackFiles(char* p,char* s,char* r,char* l,int f) WCX_NAME(PackFiles);
API int WINAPI PackFiles(char* p,char* s,char* r,char* l,int f){return modify(p,s,r,l,f,false);}
API int WINAPI DeleteFilesW(WCHAR* p,WCHAR* l) WCX_NAME(DeleteFilesW);
API int WINAPI DeleteFilesW(WCHAR* p,WCHAR* l){return modify<WCHAR>(p,nullptr,nullptr,l,0,true);}
API int WINAPI DeleteFiles(char* p,char* l) WCX_NAME(DeleteFiles);
API int WINAPI DeleteFiles(char* p,char* l){return modify<char>(p,nullptr,nullptr,l,0,true);}
