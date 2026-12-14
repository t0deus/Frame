#pragma once

// Included inside namespace overlay, after fill(), label(), and toolbar.h.
void closeSizeFields(bool commit);
namespace dimensions_detail {
RECT bounds(){
    const int w=px(180),h=px(32),gap=px(7);
    int x=max(0,min(frame.w-w,sel.left));
    int y=sel.top-h-gap;
    if(y<0) y=px(4);
    RECT r={x,y,x+w,y+h},overlap;
    if(IntersectRect(&overlap,&r,&bar)){
        if(bar.top>=h+gap) y=bar.top-h-gap;
        else y=min(frame.h-h,bar.bottom+gap);
    }
    return {x,y,x+w,y+h};
}
RECT fieldRect(RECT panel,bool second){
    int x=panel.left+px(second?82:6);
    return {x,panel.top+px(5),x+px(56),panel.bottom-px(5)};
}
RECT applyRect(RECT panel){
    return {panel.right-px(32),panel.top+px(3),panel.right-px(4),panel.bottom-px(3)};
}
LRESULT CALLBACK editProc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(msg==WM_CHAR&&(wp==VK_TAB||wp==VK_RETURN||wp==VK_ESCAPE)) return 0;
    if(msg==WM_KEYDOWN){
        if(wp==VK_RETURN){closeSizeFields(true);InvalidateRect(wnd,nullptr,FALSE);return 0;}
        if(wp==VK_ESCAPE){closeSizeFields(false);InvalidateRect(wnd,nullptr,FALSE);return 0;}
        if(wp==VK_TAB){
            SetFocus(h==sizeWidth?sizeHeight:sizeWidth);
            SendMessageW(GetFocus(),EM_SETSEL,0,-1);
            return 0;
        }
    }
    if(msg==WM_SETFOCUS||msg==WM_KILLFOCUS) InvalidateRect(wnd,nullptr,FALSE);
    return DefSubclassProc(h,msg,wp,lp);
}
}

RECT sizeBadge(){return dimensions_detail::bounds();}

void closeSizeFields(bool commit){
    if(!sizeWidth&&!sizeHeight) return;
    wchar_t a[16]{},b[16]{};
    if(commit&&sizeWidth&&sizeHeight){
        GetWindowTextW(sizeWidth,a,16); GetWindowTextW(sizeHeight,b,16);
    }
    wchar_t *endA=nullptr,*endB=nullptr;
    long width=wcstol(a,&endA,10),height=wcstol(b,&endB,10);
    bool badWidth=endA==a||*endA||width<1||width>frame.w;
    bool badHeight=endB==b||*endB||height<1||height>frame.h;
    if(commit&&(badWidth||badHeight)){
        HWND field=badWidth?sizeWidth:sizeHeight;
        SetFocus(field);
        SendMessage(field,EM_SETSEL,0,-1);
        wchar_t range[96];
        swprintf(range,96,tr(L"Enter a value from 1 to %d px.",L"Введите значение от 1 до %d пикселей."),
                 badWidth?frame.w:frame.h);
        EDITBALLOONTIP tip={sizeof(tip),tr(L"Invalid size",L"Неверный размер"),range,TTI_WARNING};
        if(IsWindowVisible(field)) SendMessage(field,EM_SHOWBALLOONTIP,0,(LPARAM)&tip);
        return;
    }
    HWND w=sizeWidth,h=sizeHeight;
    sizeWidth=sizeHeight=nullptr;
    if(w) DestroyWindow(w);
    if(h) DestroyWindow(h);
    if(IsWindow(wnd)&&IsWindowVisible(wnd)) SetFocus(wnd);
    if(!commit) return;
    int left=max(0,min(frame.w-(int)width,sel.left));
    int top=max(0,min(frame.h-(int)height,sel.top));
    sel={left,top,left+(int)width,top+(int)height};
    layout();
    InvalidateRect(wnd,nullptr,FALSE);
}

void showSizeFields(POINT click={-1,-1}){
    if(sizeWidth||!selected()) return;
    RECT r=sizeBadge();
    TEXTMETRIC tm{};
    GetTextMetrics(buffer,&tm);
    auto field=[&](bool second){
        RECT box=dimensions_detail::fieldRect(r,second);
        int y=(box.top+box.bottom-tm.tmHeight)/2;
        return CreateWindowExW(0,L"EDIT",nullptr,WS_CHILD|WS_VISIBLE|ES_NUMBER|ES_AUTOHSCROLL|ES_CENTER,
            box.left+px(2),y,box.right-box.left-px(4),tm.tmHeight,wnd,nullptr,instance,nullptr);
    };
    sizeWidth=field(false);
    sizeHeight=field(true);
    if(!sizeWidth||!sizeHeight){closeSizeFields(false);return;}
    wchar_t value[16];
    swprintf(value,16,L"%d",sel.right-sel.left); SetWindowTextW(sizeWidth,value);
    swprintf(value,16,L"%d",sel.bottom-sel.top); SetWindowTextW(sizeHeight,value);
    SendMessageW(sizeWidth,EM_SETLIMITTEXT,5,0);
    SendMessageW(sizeHeight,EM_SETLIMITTEXT,5,0);
    SendMessageW(sizeWidth,WM_SETFONT,(WPARAM)font,TRUE);
    SendMessageW(sizeHeight,WM_SETFONT,(WPARAM)font,TRUE);
    SetWindowSubclass(sizeWidth,dimensions_detail::editProc,1,0);
    SetWindowSubclass(sizeHeight,dimensions_detail::editProc,1,0);
    HWND fieldToFocus=PtInRect(&r,click)&&click.x>=r.left+px(82)&&click.x<r.left+px(138)
        ?sizeHeight:sizeWidth;
    SetFocus(fieldToFocus);
    SendMessageW(fieldToFocus,EM_SETSEL,0,-1);
    InvalidateRect(wnd,nullptr,FALSE);
}

void drawSizeBadge(){
    if(!selected()) return;
    RECT r=sizeBadge();
    fill(r,RGB(250,250,252));
    FrameRect(buffer,&r,GetSysColorBrush(COLOR_3DSHADOW));
    for(int i=0;i<2;i++){
        RECT box=dimensions_detail::fieldRect(r,i!=0);
        fill(box,RGB(255,255,255));
        HWND field=i?sizeHeight:sizeWidth;
        bool focus=field&&GetFocus()==field;
        SetDCBrushColor(buffer,focus?RGB(0,120,215):RGB(193,198,205));
        FrameRect(buffer,&box,(HBRUSH)GetStockObject(DC_BRUSH));
        if(!field){
            wchar_t value[16];
            swprintf(value,16,L"%ld",i?sel.bottom-sel.top:sel.right-sel.left);
            label(box,value,RGB(35,39,45));
        }
    }
    label({r.left+px(62),r.top,r.left+px(82),r.bottom},L"×",RGB(75,80,87));
    RECT check=dimensions_detail::applyRect(r);
    fill(check,RGB(0,120,215));
    auto oldFont=SelectObject(buffer,icons);
    label(check,L"\uE73E",RGB(255,255,255));
    SelectObject(buffer,oldFont);
}

bool sizeClick(POINT p){
    if(!sizeWidth&&!sizeHeight) return false;
    RECT r=sizeBadge();
    RECT apply=dimensions_detail::applyRect(r);
    if(PtInRect(&apply,p)){closeSizeFields(true);return true;}
    if(PtInRect(&r,p)) return true;
    closeSizeFields(true);
    return true;
}
