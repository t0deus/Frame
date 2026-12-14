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
RECT bounds,cells[19];
int hot=-1;
COLORREF colors[]={
    RGB(20,20,20),RGB(107,114,128),RGB(255,255,255),drawing::defaultColor,RGB(255,119,21),RGB(255,215,0),
    RGB(135,205,30),RGB(0,161,85),RGB(0,164,152),RGB(0,188,231),RGB(0,120,215),RGB(43,57,155),
    RGB(118,68,212),RGB(214,48,168),RGB(255,122,165),RGB(145,82,45),RGB(251,183,97),RGB(187,231,255)
};
void show(){
    int pad=px(6),cell=px(24);
    bounds=paletteBounds(actions[10],{0,0,frame.w,frame.h},cell*6+2*pad,cell*3+px(28)+2*pad);
    for(int i=0;i<18;i++){
        int x=bounds.left+pad+(i%6)*cell,y=bounds.top+pad+(i/6)*cell;
        cells[i]={x,y,x+cell,y+cell};
    }
    cells[18]={bounds.left+pad,cells[17].bottom+px(4),bounds.right-pad,bounds.bottom-pad};
    open=true;hot=-1;
}
int hit(POINT p){
    for(int i=0;i<19;i++) if(PtInRect(cells+i,p)) return i;
    return -1;
}
void draw(){
    fill(bounds,RGB(250,250,252));
    FrameRect(buffer,&bounds,GetSysColorBrush(COLOR_GRAYTEXT));
    for(int i=0;i<18;i++){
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
    fill(cells[18],hot==18?RGB(211,233,253):RGB(237,239,242));
    label(cells[18],tr(L"Other color…",L"Другой цвет…"),RGB(23,32,43));
}
void choose(int id){
    open=false;hot=-1;
    if(id<0) return;
    if(id<18){drawing::color=colors[id];return;}
    PalettePlacement place{};
    if(!palettePlacement(&place)) return;
    busy=true;
    InvalidateRect(wnd,nullptr,FALSE);
    UpdateWindow(wnd);
        static COLORREF custom[16]={RGB(239,55,55),RGB(255,216,0),RGB(22,165,103),
            RGB(0,120,215),RGB(141,66,211),RGB(255,255,255)};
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
