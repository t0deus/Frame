#pragma once

// Only schedule frames while the selection panels are changing opacity.
struct PanelFade {
    static constexpr UINT_PTR timer=2;
    static constexpr int dragOpacity=115;
    BOOL enabled=TRUE;
    int alpha=255,from=255,target=255;
    ULONGLONG start=0,duration=0;

    void snap(int value){
        KillTimer(wnd,timer);
        alpha=from=target=value;
        duration=0;
    }
    void tick(ULONGLONG now){
        if(!duration) return;
        if(now-start>=duration){snap(target);return;}
        double t=double(now-start)/duration;
        alpha=int(from+(target-from)*t*t*(3-2*t)+0.5);
    }
    void to(int value){
        if(value==target) return;
        ULONGLONG now=GetTickCount64();
        tick(now);
        if(!enabled||value==alpha){snap(value);return;}
        from=alpha;target=value;start=now;
        duration=(value>from?140:110)*abs(target-from)/255;
        if(!duration||!SetTimer(wnd,timer,15,nullptr)) snap(value);
    }
} panelFade;

// Reuse one background bitmap for both panels.
HDC panelScratch;
HBITMAP panelScratchBitmap,panelScratchOriginal;
SIZE panelScratchSize;

void releasePanelScratch(){
    if(panelScratchBitmap){
        if(panelScratchOriginal) SelectObject(panelScratch,panelScratchOriginal);
        DeleteObject(panelScratchBitmap);
    }
    if(panelScratch) DeleteDC(panelScratch);
    panelScratch=nullptr;
    panelScratchBitmap=panelScratchOriginal=nullptr;
    panelScratchSize={};
}

void drawFadingPanel(RECT bounds,void (*drawPanel)()){
    if(!panelFade.alpha) return;
    if(panelFade.alpha==255){drawPanel();return;}
    RECT visible,canvas=canvasBounds();
    if(!IntersectRect(&visible,&bounds,&canvas)) return;
    int w=visible.right-visible.left,h=visible.bottom-visible.top;
    if(panelScratchSize.cx<w||panelScratchSize.cy<h){
        SIZE needed={max(panelScratchSize.cx,w),max(panelScratchSize.cy,h)};
        releasePanelScratch();
        panelScratch=CreateCompatibleDC(buffer);
        if(panelScratch) panelScratchBitmap=CreateCompatibleBitmap(buffer,needed.cx,needed.cy);
        if(panelScratchBitmap){
            panelScratchOriginal=(HBITMAP)SelectObject(panelScratch,panelScratchBitmap);
            if(panelScratchOriginal) panelScratchSize=needed;
        }
    }
    bool saved=panelScratchOriginal&&
        BitBlt(panelScratch,0,0,w,h,buffer,visible.left,visible.top,SRCCOPY);
    drawPanel();
    if(saved){
        BLENDFUNCTION blend={AC_SRC_OVER,0,(BYTE)(255-panelFade.alpha),0};
        GdiAlphaBlend(buffer,visible.left,visible.top,w,h,panelScratch,0,0,w,h,blend);
    }
}
