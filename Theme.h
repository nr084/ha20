// WCX-HA 2.4 • © nr084, 30.12.2026 • GPL-2.0
#pragma once
#include <windows.h>
#include <initializer_list>
#include <commctrl.h>
#include <dwmapi.h>

namespace theme {
constexpr COLORREF surface=RGB(32,34,38), text=RGB(244,245,248),
    muted=RGB(183,188,198), accent=RGB(110,196,255), line=RGB(77,81,89);

inline bool darkColor(COLORREF c){
    return 299*GetRValue(c)+587*GetGValue(c)+114*GetBValue(c)<128000;
}

// WCX supplies the owner HWND, but no theme flag. Ask the owner to paint
// into an isolated memory DC. Never read pixels from the user's desktop.
inline int ownerTone(HWND owner){
    if(!IsWindow(owner)) return -1;
    DWORD pid=0;
    GetWindowThreadProcessId(owner,&pid);
    if(pid!=GetCurrentProcessId()) return -1;
    BOOL dark=FALSE;
    if(SUCCEEDED(DwmGetWindowAttribute(owner,20,&dark,sizeof dark)) && dark) return 1;
    if(GetWindowThreadProcessId(owner,nullptr)!=GetCurrentThreadId()) return -1;

    HDC dc=CreateCompatibleDC(nullptr);
    if(!dc) return -1;
    BITMAPINFO info{};
    info.bmiHeader={sizeof(BITMAPINFOHEADER),1,1,1,32,BI_RGB};
    void* bits=nullptr;
    auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    int tone=-1;
    if(bmp){
        auto old=SelectObject(dc,bmp);
        constexpr COLORREF marker=RGB(255,0,253);
        SetPixelV(dc,0,0,marker);
        int saved=SaveDC(dc);
        SendMessageW(owner,WM_ERASEBKGND,(WPARAM)dc,0);
        RestoreDC(dc,saved);
        auto c=GetPixel(dc,0,0);
        if(c!=CLR_INVALID && c!=marker) tone=darkColor(c);
        if(tone<0){
            auto brush=(HBRUSH)SendMessageW(owner,WM_CTLCOLORDLG,(WPARAM)dc,(LPARAM)owner);
            LOGBRUSH desc{};
            if(brush && GetObjectW(brush,sizeof desc,&desc) && desc.lbStyle==BS_SOLID)
                tone=darkColor(desc.lbColor);
        }
        SelectObject(dc,old);
        DeleteObject(bmp);
    }
    DeleteDC(dc);
    return tone;
}

inline bool prefersDark(HWND owner){
    HIGHCONTRASTW hc{sizeof hc};
    if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0) &&
       (hc.dwFlags&HCF_HIGHCONTRASTON)) return false;
    int tone=ownerTone(owner);
    if(tone<0 && owner) tone=ownerTone(GetAncestor(owner,GA_ROOTOWNER));
    if(tone>=0) return tone!=0;
    DWORD light=1,size=sizeof light;
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    return light==0;
}

inline void fill(HDC dc,RECT r,COLORREF color){
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}

// Keep native button input, accessibility, mnemonics and radio grouping.
inline LRESULT CALLBACK paint(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
    if(msg==WM_NCDESTROY) RemoveWindowSubclass(w,paint,id);
    if(msg==WM_ERASEBKGND) return 1;
    if(msg==WM_MOUSEMOVE){
        TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,w,0};
        TrackMouseEvent(&t);
        InvalidateRect(w,nullptr,FALSE);
    }
    if(msg==WM_MOUSELEAVE || msg==WM_SETFOCUS || msg==WM_KILLFOCUS ||
       msg==BM_SETCHECK || msg==BM_SETSTATE || msg==WM_UPDATEUISTATE)
        InvalidateRect(w,nullptr,FALSE);
    if(msg!=WM_PAINT && msg!=WM_PRINTCLIENT)
        return DefSubclassProc(w,msg,wp,lp);

    PAINTSTRUCT ps{};
    HDC dc=msg==WM_PAINT?BeginPaint(w,&ps):(HDC)wp;
    int saved=SaveDC(dc);
    RECT r{};
    GetClientRect(w,&r);
    fill(dc,r,surface);
    if(id==103){
        r.bottom=1;
        fill(dc,r,line);
    }else{
        WCHAR label[128]{};
        GetWindowTextW(w,label,128);
        SelectObject(dc,(HFONT)SendMessageW(w,WM_GETFONT,0,0));
        SelectObject(dc,GetStockObject(NULL_PEN));
        SelectObject(dc,GetStockObject(DC_BRUSH));
        SetBkMode(dc,TRANSPARENT);
        POINT mouse{};
        GetCursorPos(&mouse);
        ScreenToClient(w,&mouse);
        bool hot=PtInRect(&r,mouse), down=SendMessageW(w,BM_GETSTATE,0,0)&BST_PUSHED;
        auto ui=SendMessageW(w,WM_QUERYUISTATE,0,0);
        UINT flags=DT_SINGLELINE|DT_VCENTER|((ui&UISF_HIDEACCEL)?DT_HIDEPREFIX:0);
        int unit=GetDeviceCaps(dc,LOGPIXELSY);
        int radius=MulDiv(7,unit,96);
        if(id>=100){
            bool on=SendMessageW(w,BM_GETCHECK,0,0)==BST_CHECKED;
            int x=radius+1,y=r.bottom/2;
            auto dot=[&](int size,COLORREF c){
                SetDCBrushColor(dc,c);
                Ellipse(dc,x-size,y-size,x+size+1,y+size+1);
            };
            dot(radius,on?accent:hot?text:muted);
            dot(on?radius/2:radius-2,surface);
            r.left=radius*3+2;
            SetTextColor(dc,hot?accent:text);
        }else{
            bool primary=id==IDOK;
            SetDCBrushColor(dc,primary?(down?RGB(68,164,230):hot?RGB(150,212,255):accent):
                (down?line:hot?RGB(77,82,92):RGB(58,62,69)));
            RoundRect(dc,0,0,r.right,r.bottom,radius,radius);
            SetTextColor(dc,primary?RGB(10,31,45):text);
            flags|=DT_CENTER;
        }
        DrawTextW(dc,label,-1,&r,flags);
        if(GetFocus()==w && !(ui&UISF_HIDEFOCUS)){
            if(id>=100) r.left-=6;
            InflateRect(&r,-2,-2);
            DrawFocusRect(dc,&r);
        }
    }
    RestoreDC(dc,saved);
    if(msg==WM_PAINT) EndPaint(w,&ps);
    return 0;
}

struct Dialog {
    HWND owner;
    bool dark=false;
    void refresh(HWND w,bool initial=false){
        bool next=prefersDark(owner);
        if(!initial && dark==next) return;
        dark=next;
        BOOL value=dark;
        if(FAILED(DwmSetWindowAttribute(w,20,&value,sizeof value)))
            DwmSetWindowAttribute(w,19,&value,sizeof value);
        for(int id:{IDOK,IDCANCEL,100,101,102,103}){
            HWND child=GetDlgItem(w,id);
            if(dark) SetWindowSubclass(child,paint,id,0);
            else RemoveWindowSubclass(child,paint,id);
        }
        RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_FRAME);
    }
    INT_PTR colors(UINT msg,WPARAM wp) const{
        if(!dark || (msg!=WM_CTLCOLORDLG && msg!=WM_CTLCOLORSTATIC &&
                     msg!=WM_CTLCOLORBTN && msg!=WM_CTLCOLORLISTBOX)) return 0;
        HDC dc=(HDC)wp;
        SetBkColor(dc,surface);
        SetTextColor(dc,muted);
        SetDCBrushColor(dc,surface);
        return (INT_PTR)GetStockObject(DC_BRUSH);
    }
};
}
