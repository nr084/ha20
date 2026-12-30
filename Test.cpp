// © nr084, 30.12.2026
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <process.h>
#pragma pack(push,1)
#include "wcx.h"
#pragma pack(pop)
#define CHECK(x) if(!(x)){printf("FAIL line %d: %s\n",__LINE__,#x);return 1;}
#include "Theme.h"

static LRESULT CALLBACK hostProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_ERASEBKGND){
        RECT r{0,0,500,500};
        theme::fill((HDC)wp,r,GetWindowLongPtrW(w,GWLP_USERDATA)?RGB(28,28,28):RGB(250,250,250));
        return 1;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
static INT_PTR CALLBACK noop(HWND,UINT,WPARAM,LPARAM){return FALSE;}

static int testThemes(HMODULE lib){
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpfnWndProc=hostProc;
    cls.lpszClassName=L"HAThemeTest";
    CHECK(RegisterClassW(&cls));
    HWND host=CreateWindowW(cls.lpszClassName,L"",WS_POPUP,0,0,500,500,nullptr,nullptr,cls.hInstance,nullptr);
    CHECK(host);
    HIGHCONTRASTW hc{sizeof hc};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0);
    for(int language:{1,2}){
        HWND w=CreateDialogParamW(lib,MAKEINTRESOURCEW(language),host,noop,0);
        CHECK(w);
        CHECK(GetDlgItem(w,104));
        for(int id:{100,101,102,105}){
            HWND control=GetDlgItem(w,id);
            RECT area{},text{};
            wchar_t label[128]{};
            CHECK(GetClientRect(control,&area) && GetWindowTextW(control,label,128));
            HDC dc=GetDC(control);
            auto prev=SelectObject(dc,(HFONT)SendMessageW(control,WM_GETFONT,0,0));
            DrawTextW(dc,label,-1,&text,DT_CALCRECT|DT_SINGLELINE);
            CHECK(text.right+(id==105?0:MulDiv(24,GetDeviceCaps(dc,LOGPIXELSY),96))<=area.right);
            CHECK(text.bottom<=area.bottom);
            SelectObject(dc,prev);
            ReleaseDC(control,dc);
        }
        theme::Dialog style{host};
        CheckRadioButton(w,100,102,101);
        for(int dark:{0,1,0,1}){
            SetWindowLongPtrW(host,GWLP_USERDATA,dark);
            CHECK(theme::ownerTone(host)==dark);
            style.refresh(w);
            CHECK(style.dark==(dark && !(hc.dwFlags&HCF_HIGHCONTRASTON)));
            CHECK(IsDlgButtonChecked(w,101)==BST_CHECKED);
            if(style.dark){
                HDC screen=GetDC(nullptr);
                HDC dc=CreateCompatibleDC(screen);
                HBITMAP image=CreateCompatibleBitmap(screen,256,100);
                auto prev=SelectObject(dc,image);
                SendMessageW(GetDlgItem(w,IDOK),WM_PRINTCLIENT,(WPARAM)dc,PRF_CLIENT);
                CHECK(GetPixel(dc,0,0)==theme::surface);
                SelectObject(dc,prev);
                DeleteObject(image);
                DeleteDC(dc);
                ReleaseDC(nullptr,screen);
            }
        }
        DestroyWindow(w);
    }
    DestroyWindow(host);
    UnregisterClassW(cls.lpszClassName,cls.hInstance);
    puts("Theme transitions OK");
    return 0;
}

int WINAPI cancel(WCHAR*,int){return 0;}
// Exercise the real WCX dialog in this test thread only.
static bool dialogOK;
static int dialogAction;
static BOOL CALLBACK findSettings(HWND w,LPARAM target){
    if(!GetDlgItem(w,104)) return TRUE;
    *reinterpret_cast<HWND*>(target)=w;
    return FALSE;
}
static void CALLBACK chooseEncoding(HWND,UINT,UINT_PTR timer,DWORD){
    HWND dialog=nullptr;
    EnumThreadWindows(GetCurrentThreadId(),findSettings,(LPARAM)&dialog);
    HWND box=GetDlgItem(dialog,104);
    if(!box) return;
    KillTimer(nullptr,timer);
    auto current=SendMessageW(box,CB_GETCURSEL,0,0);
    UINT expected=dialogAction==IDOK?1251:866;
    UINT choice=dialogAction==IDOK?866:1251;
    auto rows=SendMessageW(box,CB_GETCOUNT,0,0);
    for(int row=0;row<rows;++row){
        if(SendMessageW(box,CB_GETITEMDATA,row,0)!=choice) continue;
        dialogOK=rows==8 && SendMessageW(box,CB_GETITEMDATA,current,0)==expected &&
                 SendMessageW(box,CB_SETCURSEL,row,0)==row;
    }
    SendMessageW(dialog,WM_COMMAND,dialogAction,0);
}
static std::string contents(const wchar_t* path){
    FILE* f=_wfopen(path,L"rb");
    if(!f) return {};
    std::string data;
    for(int ch;(ch=getc(f))!=EOF;) data+=char(ch);
    fclose(f);
    return data;
}
int main(int argc,char** argv){
    auto lib=LoadLibraryW(sizeof(void*)==8?L"HA.wcx64":L"HA.wcx");
    CHECK(lib);
    CHECK(!testThemes(lib));
#define GET(n,r,...) auto n=(r(WINAPI*)(__VA_ARGS__))GetProcAddress(lib,#n); CHECK(n)
    GET(OpenArchive,HANDLE,tOpenArchiveData*);
    GET(ReadHeader,int,HANDLE,tHeaderData*);
    GET(ReadHeaderEx,int,HANDLE,tHeaderDataEx*);
    GET(ProcessFile,int,HANDLE,int,const char*,const char*);
    GET(PackFiles,int,const char*,const char*,const char*,const char*,int);
    GET(DeleteFiles,int,const char*,const char*);
    GET(GetPackerCaps,int);
    CHECK(GetPackerCaps()==223);
    GET(OpenArchiveW,HANDLE,tOpenArchiveDataW*);
    GET(ReadHeaderExW,int,HANDLE,tHeaderDataExW*);
    GET(ProcessFileW,int,HANDLE,int,const WCHAR*,const WCHAR*);
    GET(CloseArchive,int,HANDLE);
    GET(PackFilesW,int,const WCHAR*,const WCHAR*,const WCHAR*,const WCHAR*,int);
    GET(DeleteFilesW,int,const WCHAR*,const WCHAR*);
    GET(PackSetDefaultParams,void,PackDefaultParamStruct*);
    GET(ConfigurePacker,void,HWND,HINSTANCE);
    GET(SetProcessDataProcW,void,HANDLE,tProcessDataProcW);
    CHECK(FindResourceW(lib,MAKEINTRESOURCEW(1),MAKEINTRESOURCEW(5)));
    CHECK(FindResourceW(lib,MAKEINTRESOURCEW(2),MAKEINTRESOURCEW(5)));
    PackDefaultParamStruct cfg{};
    GetFullPathNameA("test.ini",MAX_PATH,cfg.DefaultIniName,nullptr);
    WCHAR path[]=L"demo-Ω.ha";
    tOpenArchiveDataW d{path,1};
    tHeaderDataExW h{};
    for(int codec=0;codec<3;++codec){
        char value[]={(char)('0'+codec),0};
        WritePrivateProfileStringA("HA20","Method",value,cfg.DefaultIniName);
        PackSetDefaultParams(&cfg);
        for(int size:{0,1,2,31,8192,31457,160000,200003}){
            DeleteFileW(path);
            std::string bytes(size,0);
            for(int i=0;i<size;++i) bytes[i]=size%2?rand()%256:i%61;
            FILE* f=fopen("a.bin","wb");CHECK(f);
            fwrite(bytes.data(),1,size,f);fclose(f);
            CHECK(!PackFilesW(path,L"sub",L".",L"a.bin\0",2));
            FILE* raw=_wfopen(path,L"rb");CHECK(raw);
            CHECK(!fseek(raw,21,SEEK_SET));
            unsigned char prefix[5]{};
            CHECK(fread(prefix,1,5,raw)==5 && !memcmp(prefix,"sub\xff",5));
            fclose(raw);
            HANDLE a=OpenArchiveW(&d);CHECK(a);
            CHECK(!ReadHeaderExW(a,&h));
            CHECK(h.Method==(size?codec:0) && h.UnpSize==size && !wcscmp(h.FileName,L"sub\\a.bin"));
            int result=ProcessFileW(a,2,nullptr,L"copy.bin");
            printf("method=%d size=%d packed=%u result=%d\n",codec,size,h.PackSize,result);fflush(stdout);
            CHECK(!result);
            CHECK(ReadHeaderExW(a,&h)==10);
            CloseArchive(a);
            f=fopen("copy.bin","rb");CHECK(f);
            std::string copy(size,0);fread(copy.data(),1,size,f);CHECK(getc(f)==EOF);fclose(f);
            CHECK(copy==bytes);
        }
        CHECK(!PackFilesW(path,nullptr,L".",L"a.bin\0",2));
        CHECK(!DeleteFilesW(path,L"sub\\a.bin\0"));
        HANDLE a=OpenArchiveW(&d);CHECK(a && !ReadHeaderExW(a,&h));
        SetProcessDataProcW(a,cancel);
        CHECK(ProcessFileW(a,1,nullptr,nullptr)==21);
        CloseArchive(a);

        FILE* f=_wfopen(path,L"r+b");CHECK(f);
        fseek(f,13,0);int b=getc(f);fseek(f,13,0);putc(b^1,f);fclose(f);
        a=OpenArchiveW(&d);CHECK(a && !ReadHeaderExW(a,&h));
        CHECK(ProcessFileW(a,2,nullptr,L"bad.bin")==12);
        CHECK(GetFileAttributesW(L"bad.bin")==INVALID_FILE_ATTRIBUTES);
        CloseArchive(a);
        CHECK(PackFilesW(path,nullptr,L".",L"..\\a.bin\0",2)==12);
    }
    DeleteFileW(path);
    CHECK(PackFilesW(path,nullptr,L".",L"a.bin\0A.bin\0",2)==E_BAD_DATA);
    CHECK(!PackFilesW(path,L"one\\sub",L".",L"a.bin\0",2));
    CHECK(!PackFilesW(path,L"ones",L".",L"a.bin\0",2));
    CHECK(!PackFilesW(path,L"ones",L".",L"a.bin\0",2));
    CHECK(!DeleteFilesW(path,L"ONE\\*.*\0"));
    HANDLE tree=OpenArchiveW(&d);
    CHECK(tree && !ReadHeaderExW(tree,&h) && !wcscmp(h.FileName,L"ones\\a.bin"));
    CHECK(!ProcessFileW(tree,PK_TEST,nullptr,nullptr));
    CHECK(ReadHeaderExW(tree,&h)==E_END_ARCHIVE);
    CloseArchive(tree);
    DeleteFileW(path);
    CHECK(!PackFilesW(path,nullptr,L".",L"a.bin\0",3));
    CHECK(GetFileAttributesW(L"a.bin")==INVALID_FILE_ATTRIBUTES);
    HANDLE reader=OpenArchiveW(&d);
    CHECK(reader && !ReadHeaderExW(reader,&h));
    CHECK(!ProcessFileW(reader,PK_TEST,nullptr,nullptr));
    CloseArchive(reader);
    CHECK(PackFilesW(path,nullptr,L".",L"copy.bin\0missing.bin\0",3)!=0);
    CHECK(GetFileAttributesW(L"copy.bin")!=INVALID_FILE_ATTRIBUTES);
    reader=OpenArchiveW(&d);
    CHECK(reader && !ReadHeaderExW(reader,&h) && !ProcessFileW(reader,1,nullptr,nullptr));
    CloseArchive(reader);
    // Independent CPY fixture, standard CRC32 check value for "123456789".
    const unsigned char fixture[]={'H','A',1,0,32,9,0,0,0,9,0,0,0,0x26,0x39,0xf4,0xcb,
        0,0,0,0,0,'a','b','c','d',0,2,1,32,'1','2','3','4','5','6','7','8','9'};
    for(size_t n=0;n<=sizeof fixture;++n){
        FILE* file=_wfopen(path,L"wb");CHECK(file);
        fwrite(fixture,1,n,file);fclose(file);
        reader=OpenArchiveW(&d);
        bool valid=reader && !ReadHeaderExW(reader,&h) && !ProcessFileW(reader,1,nullptr,nullptr);
        CHECK(valid==(n==sizeof fixture));
        if(reader) CloseArchive(reader);
    }
    FILE* file=_wfopen(path,L"r+b");CHECK(file);
    fseek(file,22,0);fwrite("..\\x",1,4,file);fclose(file);
    reader=OpenArchiveW(&d);CHECK(reader && ReadHeaderExW(reader,&h)==E_BAD_DATA);
    CloseArchive(reader);
    char archive[]="legacy.ha";
    CHECK(!PackFiles(archive,nullptr,".","copy.bin\0",2));
    tOpenArchiveData legacy{archive,1};
    HANDLE old=OpenArchive(&legacy);
    tHeaderData basic{};
    CHECK(old && !ReadHeader(old,&basic) && !strcmp(basic.FileName,"copy.bin"));
    CHECK(!ProcessFile(old,PK_TEST,nullptr,nullptr));
    CloseArchive(old);
    old=OpenArchive(&legacy);
    tHeaderDataEx ex{};
    CHECK(old && !ReadHeaderEx(old,&ex) && ex.UnpSize==200003);
    CHECK(!ProcessFile(old,PK_SKIP,nullptr,nullptr));
    CloseArchive(old);
    CHECK(!DeleteFiles(archive,"copy.bin\0"));
    for(int codec:{1,2}){
        char value[]={(char)('0'+codec),0};
        WritePrivateProfileStringA("HA20","Method",value,cfg.DefaultIniName);
        PackSetDefaultParams(&cfg);
        DeleteFileW(path);
        CHECK(!PackFilesW(path,nullptr,L".",L"copy.bin\0",2));
        for(long offset=34;offset<130;++offset){
            file=_wfopen(path,L"r+b");CHECK(file);
            fseek(file,offset,0);int byte=getc(file);
            fseek(file,offset,0);putc(byte^0x40,file);fclose(file);
            reader=OpenArchiveW(&d);
            CHECK(reader && !ReadHeaderExW(reader,&h));
            CHECK(ProcessFileW(reader,PK_TEST,nullptr,nullptr)!=0);
            CloseArchive(reader);
            file=_wfopen(path,L"r+b");CHECK(file);
            fseek(file,offset,0);putc(byte,file);fclose(file);
        }
    }
    auto configure=[&](const char* page,const char* method="0"){
        WritePrivateProfileStringA("HA20","CodePage",page,cfg.DefaultIniName);
        WritePrivateProfileStringA("HA20","Method",method,cfg.DefaultIniName);
        PackSetDefaultParams(&cfg);
    };
    const auto original=contents(L"copy.bin");
    CHECK(original.size()==200003);
    CHECK(CopyFileW(L"copy.bin",L"я.txt",TRUE));
    CHECK(CopyFileW(L"copy.bin",L"東京🌍.txt",TRUE));
    DeleteFileW(path);
    configure("866");
    CHECK(!PackFilesW(path,L"я",L".",L"я.txt\0",2));
    auto raw=contents(path);
    CHECK(raw.substr(21,9)==std::string("\xef\xff\0\xef.txt\0",9));
    reader=OpenArchiveW(&d);
    configure("1251");
    CHECK(reader && !ReadHeaderExW(reader,&h) && !wcscmp(h.FileName,L"я\\я.txt"));
    CHECK(!ProcessFileW(reader,PK_EXTRACT,nullptr,L"out.bin"));
    CloseArchive(reader);
    CHECK(contents(L"out.bin")==original);
    CHECK(PackFilesW(path,nullptr,L".",L"я.txt\0",3)==E_BAD_DATA);
    CHECK(PackFilesW(path,L"я",L".",L"copy.bin\0",2)==E_BAD_DATA);
    CHECK(PackFilesW(path,nullptr,L".",L"東京🌍.txt\0",3)==E_BAD_DATA);
    CHECK(contents(path)==raw && contents(L"я.txt")==original && contents(L"東京🌍.txt")==original);
    configure("65001");
    reader=OpenArchiveW(&d);
    CHECK(reader && ReadHeaderExW(reader,&h)==E_BAD_DATA);
    CloseArchive(reader);
    configure("866");
    CHECK(!PackFilesW(path,nullptr,L".",L"copy.bin\0",2));
    CHECK(contents(path).substr(4,raw.size()-4)==raw.substr(4));
    CHECK(!DeleteFilesW(path,L"Я\\Я.TXT\0"));
    reader=OpenArchiveW(&d);
    CHECK(reader && !ReadHeaderExW(reader,&h) && !wcscmp(h.FileName,L"copy.bin"));
    CHECK(ReadHeaderExW(reader,&h)==E_END_ARCHIVE);
    CloseArchive(reader);
    configure("65001");
    DeleteFileW(path);
    CHECK(!PackFilesW(path,L"я",L".",L"東京🌍.txt\0",2));
    reader=OpenArchiveW(&d);
    CHECK(reader && !ReadHeaderExW(reader,&h) && !wcscmp(h.FileName,L"я\\東京🌍.txt"));
    CHECK(!ProcessFileW(reader,PK_EXTRACT,nullptr,L"out.bin"));
    CloseArchive(reader);
    CHECK(contents(L"out.bin")==original);
    for(auto page:{"437","850","1252","1","0","99999"}){
        configure(page);
        DeleteFileW(path);
        bool fixed=atoi(page)>1 && atoi(page)!=99999;
        auto prefix=fixed?L"é":L"ascii";
        CHECK(!PackFilesW(path,prefix,L".",L"copy.bin\0",2));
        if(fixed){
            auto bytes=contents(path);
            CHECK(bytes.size()>23 && (unsigned char)bytes[21]==(atoi(page)==1252?0xe9:0x82));
            CHECK((unsigned char)bytes[22]==0xff && !bytes[23]);
        }
        reader=OpenArchiveW(&d);
        CHECK(reader && !ReadHeaderExW(reader,&h));
        CHECK(std::wstring(h.FileName)==std::wstring(prefix)+L"\\copy.bin");
        CHECK(!ProcessFileW(reader,PK_TEST,nullptr,nullptr));
        CloseArchive(reader);
    }
    configure("866");
    CHECK(PackFilesW(path,nullptr,L".",L"я.txt\0Я.TXT\0",2)==E_BAD_DATA);
    for(auto bad:{"a\\bc","NUL.","a:b.","a/bc"}){
        file=_wfopen(path,L"wb");CHECK(file);
        fwrite(fixture,1,sizeof fixture,file);
        fseek(file,22,SEEK_SET);fwrite(bad,1,4,file);fclose(file);
        reader=OpenArchiveW(&d);
        CHECK(reader && ReadHeaderExW(reader,&h)==E_BAD_DATA);
        CloseArchive(reader);
    }
    CHECK(CreateDirectoryW(L"folder",nullptr));
    DeleteFileW(path);
    CHECK(!PackFilesW(path,nullptr,L".",L"folder\\\0",2));
    reader=OpenArchiveW(&d);
    CHECK(reader && !ReadHeaderExW(reader,&h) && h.Method==14);
    CHECK(ProcessFileW(reader,PK_EXTRACT,nullptr,L"copy.bin")==E_ECREATE);
    CloseArchive(reader);
    puts("Name conversion, preservation and directory tests OK");
    if(argc==2 && !strcmp(argv[1],"--interop")){
        configure("1251");
        for(int action:{IDOK,IDCANCEL}){
            dialogOK=false;
            dialogAction=action;
            CHECK(SetTimer(nullptr,0,30,chooseEncoding));
            ConfigurePacker(nullptr,lib);
            CHECK(dialogOK && GetPrivateProfileIntA("HA20","CodePage",0,cfg.DefaultIniName)==866);
        }
        puts("Settings OK and Cancel passed");
        const wchar_t* nested=GetACP()==1251?L"тест\\мир.txt":L"test\\file.txt";
        CHECK(CreateDirectoryW(GetACP()==1251?L"тест":L"test",nullptr));
        std::string payload;
        for(int i=0;i<1000;++i) payload+="Total Commander HA archive 0123456789\r\n";
        file=_wfopen(nested,L"wb");CHECK(file);
        CHECK(fwrite(payload.data(),1,payload.size(),file)==payload.size());
        fclose(file);
        WCHAR ref[]=L"ref.ha";
        tOpenArchiveDataW external{ref,PK_OM_EXTRACT};
        for(int m=0;m<3;++m){
            configure("0",std::to_string(m).c_str());
            const wchar_t* exe=L".\\reference.exe";
            std::wstring cmd=L"aq"+std::to_wstring(m);
            CHECK(!_wspawnl(_P_WAIT,exe,exe,cmd.c_str(),ref,nested,(wchar_t*)nullptr));
            reader=OpenArchiveW(&external);
            CHECK(reader && !ReadHeaderExW(reader,&h) && h.Method==m && !wcscmp(h.FileName,nested));
            CHECK(!ProcessFileW(reader,PK_EXTRACT,nullptr,L"from-ha.bin"));
            CloseArchive(reader);
            CHECK(contents(L"from-ha.bin")==payload && DeleteFileW(L"from-ha.bin"));
            CHECK(DeleteFileW(ref));
            std::wstring list=nested;
            list.push_back(0);
            CHECK(!PackFilesW(ref,nullptr,L".",list.c_str(),PK_PACK_SAVE_PATHS));
            CHECK(DeleteFileW(nested));
            CHECK(!_wspawnl(_P_WAIT,exe,exe,L"xqy",ref,(wchar_t*)nullptr));
            CHECK(contents(nested)==payload);
            CHECK(DeleteFileW(ref));
        }
        printf("HA 0.999b interoperability OK, ACP %u\n",GetACP());
    }
    puts("PASS");
}
