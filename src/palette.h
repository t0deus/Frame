#pragma once

// Included inside namespace overlay, after toolbar.h.
// All rectangles passed to paletteBounds are in screen coordinates.
RECT paletteBounds(RECT anchor,RECT work,int w,int h){
    const int gap=px(4);
    int workW=max(0,work.right-work.left),workH=max(0,work.bottom-work.top);
    w=min(max(0,w),workW);
    h=min(max(0,h),workH);

    int x=(anchor.left+anchor.right-w)/2;
    x=max(work.left,min(work.right-w,x));

    int below=work.bottom-(anchor.bottom+gap);
    int above=(anchor.top-gap)-work.top;
    int y;
    if(below>=h) y=anchor.bottom+gap;
    else if(above>=h) y=anchor.top-gap-h;
    else if(below>=above){
        y=anchor.bottom+gap;
        y=max(work.top,min(work.bottom-h,y));
    }else{
        y=anchor.top-gap-h;
        y=max(work.top,min(work.bottom-h,y));
    }
    return {x,y,x+w,y+h};
}

struct PalettePlacement { RECT anchor,work; };

bool palettePlacement(PalettePlacement* p){
    if(!p||!wnd) return false;
    RECT r=actions[10];
    POINT tl={r.left,r.top},br={r.right,r.bottom};
    if(!ClientToScreen(wnd,&tl)||!ClientToScreen(wnd,&br)) return false;
    p->anchor={tl.x,tl.y,br.x,br.y};

    MONITORINFO mi{}; mi.cbSize=sizeof(mi);
    HMONITOR mon=MonitorFromRect(&p->anchor,MONITOR_DEFAULTTONEAREST);
    if(mon&&GetMonitorInfoW(mon,&mi)) p->work=mi.rcWork;
    else if(!SystemParametersInfoW(SPI_GETWORKAREA,0,&p->work,0))
        p->work={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    return true;
}

UINT_PTR CALLBACK paletteChooseColorHook(HWND dialog,UINT message,WPARAM,LPARAM lp){
    if(message==WM_INITDIALOG){
        CHOOSECOLORW* cc=(CHOOSECOLORW*)lp;
        PalettePlacement* place=cc?(PalettePlacement*)cc->lCustData:nullptr;
        if(place){
            RECT dialogRect{};
            if(GetWindowRect(dialog,&dialogRect)){
                RECT r=paletteBounds(place->anchor,place->work,
                    dialogRect.right-dialogRect.left,dialogRect.bottom-dialogRect.top);
                SetWindowPos(dialog,HWND_TOPMOST,r.left,r.top,0,0,SWP_NOSIZE|SWP_SHOWWINDOW);
            }
        }
    }
    return 0;
}

namespace palette {
bool open=false;
int hot=-1;
constexpr COLORREF colors[]={
    RGB(0,0,0),RGB(255,255,255),RGB(128,128,128),RGB(255,0,0),RGB(0,255,0),
    RGB(0,0,255),RGB(255,255,0),RGB(255,165,0),RGB(0,255,255),RGB(255,0,255)
};
constexpr int columns=5,other=_countof(colors);
RECT bounds,cells[other+1];
void show(){
    int pad=px(6),cell=px(24);
    bounds=paletteBounds(actions[10],{0,0,frame.w,frame.h},cell*columns+2*pad,cell*(other/columns)+px(28)+2*pad);
    for(int i=0;i<other;i++){
        int x=bounds.left+pad+(i%columns)*cell,y=bounds.top+pad+(i/columns)*cell;
        cells[i]={x,y,x+cell,y+cell};
    }
    cells[other]={bounds.left+pad,cells[other-1].bottom+px(4),bounds.right-pad,bounds.bottom-pad};
    open=true;hot=-1;
}
int hit(POINT p){
    for(int i=0;i<=other;i++) if(PtInRect(cells+i,p)) return i;
    return -1;
}
void draw(){
    fill(bounds,RGB(250,250,252));
    FrameRect(buffer,&bounds,GetSysColorBrush(COLOR_GRAYTEXT));
    for(int i=0;i<other;i++){
        RECT r=cells[i];
        if(i==hot||drawing::color==colors[i]){
            fill(r,i==hot?RGB(211,233,253):RGB(0,120,215));
            InflateRect(&r,-px(2),-px(2));
            fill(r,RGB(255,255,255));
            r=cells[i];
        }
        InflateRect(&r,-px(3),-px(3));
        fill(r,colors[i]);
        if(colors[i]==RGB(255,255,255)) FrameRect(buffer,&r,GetSysColorBrush(COLOR_3DSHADOW));
    }
    fill(cells[other],hot==other?RGB(211,233,253):RGB(237,239,242));
    label(cells[other],tr(L"Other color…",L"Другой цвет…"),RGB(23,32,43));
}
void choose(int id){
    open=false;hot=-1;
    if(id<0) return;
    if(id<other){drawing::color=colors[id];return;}
    PalettePlacement place{};
    if(!palettePlacement(&place)) return;
    busy=true;
    InvalidateRect(wnd,nullptr,FALSE);
    UpdateWindow(wnd);
        static COLORREF custom[16]{};
        static bool initialized=false;
        if(!initialized){memcpy(custom,colors,sizeof(colors));initialized=true;}
        CHOOSECOLORW chooser{};
        chooser.lStructSize=sizeof(chooser);
        chooser.hwndOwner=wnd;
        chooser.rgbResult=drawing::color;
        chooser.lpCustColors=custom;
        chooser.Flags=CC_RGBINIT|CC_FULLOPEN|CC_ENABLEHOOK;
        chooser.lpfnHook=paletteChooseColorHook;
        chooser.lCustData=(LPARAM)&place;
        if(ChooseColorW(&chooser)) drawing::color=chooser.rgbResult;
        busy=false;
    }
}
