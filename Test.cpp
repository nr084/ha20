// © nr084, 30.12.2026
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <string>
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
int main(){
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
    puts("PASS");
}
