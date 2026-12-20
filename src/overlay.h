#pragma once
namespace overlay {
HWND wnd,returnWindow;
RECT sel,initial,bar,actions[14];
POINT anchor;
int drag,hover=-1,pressed=-1,dpi;
bool busy;
bool tipReady;
HWND sizeWidth,sizeHeight;
const UINT_PTR tipTimer=1;
HDC buffer,dimmed,originalFrame;
HRGN paintRegion;
HBITMAP shade,previousShade;
HBITMAP surface,old;
HFONT font,icons;
HCURSOR editorCursor;

HCURSOR selectionCrosshair(){
    static HCURSOR cursor=nullptr;
    if(!cursor) cursor=LoadCursorW(instance,MAKEINTRESOURCEW(102));
    return cursor?cursor:LoadCursorW(nullptr,IDC_CROSS);
}
void setEditorCursor(LPCWSTR id){
    editorCursor=id==IDC_CROSS?selectionCrosshair():LoadCursorW(nullptr,id);
    SetCursor(editorCursor);
}
int px(int v){return MulDiv(v,dpi,96);}
HFONT createIconFont(){
    return CreateFont(-px(14),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe MDL2 Assets");
}
RECT canvasBounds(){return {0,0,frame.w,frame.h};}
bool selected(){return !IsRectEmpty(&sel);}
void layout();
enum {Left=1,Right=2,Top=4,Bottom=8,Move=16,Fresh=32};
int hit(POINT p){
    if(!selected()) return Fresh;
    RECT area=sel;
    int b=px(5);
    InflateRect(&area,b,b);
    if(!PtInRect(&area,p)) return Fresh;
    int x=abs(p.x-sel.left)<=b?Left:abs(p.x-sel.right)<=b?Right:0;
    int y=abs(p.y-sel.top)<=b?Top:abs(p.y-sel.bottom)<=b?Bottom:0;
    return x|y?x|y:Move;
}
void fill(RECT r,COLORREF c){
    SetDCBrushColor(buffer,c);
    FillRect(buffer,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void label(RECT r,LPCWSTR s,COLORREF c){
    SetTextColor(buffer,c);
    DrawText(buffer,s,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
}
#include "toolbar.h"
#include "panel_fade.h"
#include "dimensions.h"
#include "palette.h"
#include "shapes.h"
#include "text_edit.h"
bool showTextHandles(){
    return selected()&&!drag&&!textField&&!sizeWidth&&
        (drawing::tool==drawing::Select||drawing::tool==drawing::TextTool);
}
bool canMoveText(POINT p){
    RECT canvas=canvasBounds();
    return showTextHandles()&&PtInRect(&canvas,p)&&!PtInRect(&bar,p);
}
bool textHandle(int index,RECT& handle){
    RECT bounds,visible,canvas=canvasBounds();
    if(!drawing::textBounds(index,bounds)||!IntersectRect(&visible,&bounds,&canvas)) return false;
    int size=px(19),gap=px(3);
    if(canvas.right<size||canvas.bottom<size) return false;
    int x=min(visible.left,canvas.right-size),y=min(visible.top,canvas.bottom-size);
    POINT positions[]={{visible.left-size-gap,y},{x,visible.top-size-gap},
                       {visible.right+gap,y},{x,visible.bottom+gap}};
    RECT overlap,badge=sizeBadge();
    for(POINT p:positions){
        handle={p.x,p.y,p.x+size,p.y+size};
        if(handle.left<canvas.left||handle.top<canvas.top||handle.right>canvas.right||handle.bottom>canvas.bottom)
            continue;
        if(IntersectRect(&overlap,&handle,&bar)) continue;
        if(IntersectRect(&overlap,&handle,&badge)) continue;
        return true;
    }
    return false;
}
int textHandleAt(POINT p){
    if(!canMoveText(p)) return -1;
    for(int i=drawing::historyPosition-1;i>=0;i--){
        RECT handle;
        if(textHandle(i,handle)&&PtInRect(&handle,p)) return i;
    }
    return -1;
}
void drawTextHandles(){
    if(!showTextHandles()) return;
    for(int i=0;i<drawing::historyPosition;i++){
        RECT handle;
        if(!textHandle(i,handle)) continue;
        fill(handle,RGB(0,120,215));
        FrameRect(buffer,&handle,(HBRUSH)GetStockObject(WHITE_BRUSH));
        auto oldFont=SelectObject(buffer,icons);
        label(handle,L"\uE7C2",RGB(255,255,255));
        SelectObject(buffer,oldFont);
    }
}
bool drawingMode(){return drawing::tool!=drawing::Select&&selected();}
bool badgeVisible(){
    return selected()&&(!drawingMode()||sizeBadge().bottom<=sel.top);
}
bool shiftDown(){return (GetKeyState(VK_SHIFT)&0x8000)!=0;}
void chooseStyle(int id){
    if(id==10){
        palette::show();
    }else{
        HMENU menu=CreatePopupMenu();
        int widths[]={1,2,3,4,6,8,12};
        for(int value:widths){
            wchar_t name[24];
            swprintf(name,24,L"%d px",value);
            AppendMenu(menu,MF_STRING|(drawing::width==value?MF_CHECKED:0),value,name);
        }
        POINT pos={actions[id].left,actions[id].bottom};
        ClientToScreen(wnd,&pos);
        int value=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,pos.x,pos.y,0,wnd,nullptr);
        DestroyMenu(menu);
        if(value) drawing::width=value;
    }
}
void drawScene(HRGN dirty=nullptr){
    BITMAPINFO info{};
    info.bmiHeader=frame.header(frame.w,frame.h);
    RECT full=canvasBounds();
    BitBlt(buffer,0,0,frame.w,frame.h,dimmed,0,0,SRCCOPY);
    if(selected()){
        if(!originalFrame||!BitBlt(buffer,sel.left,sel.top,sel.right-sel.left,sel.bottom-sel.top,
                                   originalFrame,sel.left,sel.top,SRCCOPY)){
            IntersectClipRect(buffer,sel.left,sel.top,sel.right,sel.bottom);
            StretchDIBits(buffer,0,0,frame.w,frame.h,0,0,frame.w,frame.h,
                          frame.data,&info,DIB_RGB_COLORS,SRCCOPY);
            SelectClipRgn(buffer,dirty);
        }
    }
    drawing::render(buffer,full,dirty);
    auto blue=RGB(0,120,215);
    if(selected()){
        RECT border=sel;
        InflateRect(&border,1,1);
        SetDCBrushColor(buffer,blue);
        FrameRect(buffer,&border,(HBRUSH)GetStockObject(DC_BRUSH));
        int xs[]={sel.left,(sel.left+sel.right)/2,sel.right};
        int ys[]={sel.top,(sel.top+sel.bottom)/2,sel.bottom};
        int d=px(3);
        for(int i=0;i<3;i++) for(int j=0;j<3;j++) if(i!=1||j!=1){
            int x=xs[i],y=ys[j];
            fill({x-d,y-d,x+d,y+d},blue);
            fill({x-d+1,y-d+1,x+d-1,y+d-1},RGB(255,255,255));
        }
        drawTextHandles();
        if(sizeWidth) drawSizeBadge();
        else if(badgeVisible()) drawFadingPanel(sizeBadge(),drawSizeBadge);
        drawFadingPanel(bar,drawActions);
        if(palette::open) palette::draw();
        if(shapesOpen) drawShapes();
    }else if(!drag){
        full.bottom=px(80);
        label(full,tr(L"Drag to select an area    •    Esc to cancel",L"Выделите область мышью    •    Esc для отмены"),RGB(255,255,255));
    }
}
void draw(HDC dc,HRGN dirty=nullptr){
    drawScene(dirty);
    if(draggingTextField) drawTextDragPreview();
    BitBlt(dc,0,0,frame.w,frame.h,buffer,0,0,SRCCOPY);
    if(textField&&!draggingTextField) drawTextOutline(dc);
}

void finishTextFieldDrag(bool restoreFocus){
    draggingTextField=false;
    // Refresh the clean background before putting the native control back.
    drawScene();
    fitTextField();
    ShowWindow(textField,SW_SHOWNOACTIVATE);
    if(restoreFocus) SetFocus(textField);
    InvalidateRect(wnd,nullptr,FALSE);
}
void closeEditor(){
    HWND game=returnWindow;
    if(game && GetForegroundWindow()==wnd && IsIconic(game)){
        ShowWindowAsync(game,SW_RESTORE);
        SetForegroundWindow(game);
    }
    DestroyWindow(wnd);
}
void action(int id){
    if(busy||drag||drawing::active()||drawing::movingText()) return;
    if(id==2){closeEditor();return;}
    if(!selected()) return;
    if(id>=3){
        if(id==3) drawing::tool=drawing::TextTool;
        else if(id==8){drawing::tool=drawing::RectangleTool;showShapes();}
        else if(id<=7) drawing::tool=static_cast<drawing::Tool>(id-3);
        else if(id==12) drawing::undo();
        else if(id==13) drawing::redo();
        else {busy=true;chooseStyle(id);busy=false;}
        return;
    }
    busy=true;
    int result=id?saveAs(wnd,sel):(copy(wnd,sel)?1:-1);
    if(result>0){
        closeEditor();
        done(id==1);
    }else if(result<0) error(wnd,id?tr(L"Cannot save. Check the folder and extension (PNG, JPG, BMP).",L"Ошибка записи. Проверьте папку и расширение (PNG, JPG, BMP)."):clipError());
    busy=false;
}
void update(POINT p){
    int x=max(0,min(frame.w,p.x)),y=max(0,min(frame.h,p.y));
    RECT r=initial;
    if(drag==Fresh) r={anchor.x,anchor.y,x,y};
    if(drag==Move) OffsetRect(&r,max(-r.left,min(frame.w-r.right,x-anchor.x)),
                                 max(-r.top,min(frame.h-r.bottom,y-anchor.y)));
    if(drag&Left) r.left=x;
    if(drag&Right) r.right=x;
    if(drag&Top) r.top=y;
    if(drag&Bottom) r.bottom=y;
    sel={min(r.left,r.right),min(r.top,r.bottom),max(r.left,r.right),max(r.top,r.bottom)};
    layout();
}
// The shared interior is unchanged. Include handles and both panel positions.
void invalidateSelection(RECT area,RECT shared,RECT toolbar,RECT badge){
    if(IsRectEmpty(&area)) return;
    InflateRect(&area,px(4),px(4));
    if(IsRectEmpty(&shared)) InvalidateRect(wnd,&area,FALSE);
    else {
        RECT strips[]={{area.left,area.top,area.right,shared.top},
                       {area.left,shared.bottom,area.right,area.bottom},
                       {area.left,shared.top,shared.left,shared.bottom},
                       {shared.right,shared.top,area.right,shared.bottom}};
        for(auto& r:strips) InvalidateRect(wnd,&r,FALSE);
    }
    InvalidateRect(wnd,&toolbar,FALSE);
    InvalidateRect(wnd,&badge,FALSE);
}

void dragSelection(POINT p){
    RECT before=sel,oldBar=bar,oldBadge=sizeBadge();
    update(p);
    if(EqualRect(&before,&sel)) return;
    if(!EqualRect(&initial,&sel)) panelFade.to(PanelFade::dragOpacity);
    RECT shared{};
    if(IntersectRect(&shared,&before,&sel)) InflateRect(&shared,-px(4),-px(4));
    invalidateSelection(before,shared,oldBar,oldBadge);
    invalidateSelection(sel,shared,bar,sizeBadge());
}

LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM key,LPARAM lp){
    POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    switch(msg){
    case WM_PAINT:{
        // Preserve the disjoint strips accumulated by Windows between mouse events.
        HRGN dirty=nullptr;
        if(buffer&&paintRegion&&GetUpdateRgn(h,paintRegion,FALSE)>NULLREGION&&
           SelectClipRgn(buffer,paintRegion)!=ERROR) dirty=paintRegion;
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(h,&ps);
        if(buffer) draw(dc,dirty);
        if(dirty) SelectClipRgn(buffer,nullptr);
        EndPaint(h,&ps);
        return 0;
    }
    case WM_SETCURSOR:
        if((HWND)key==h&&LOWORD(lp)==HTCLIENT){
            SetCursor(editorCursor?editorCursor:selectionCrosshair());
            return TRUE;
        }
        return DefWindowProc(h,msg,key,lp);
    case WM_COMMAND:
        if(textField&&(HWND)lp==textField&&HIWORD(key)==EN_CHANGE){
            fitTextField();
            return 0;
        }
        break;
    case WM_CTLCOLOREDIT:
        if(sizeWidth&&((HWND)lp==sizeWidth||(HWND)lp==sizeHeight)){
            SetTextColor((HDC)key,RGB(35,39,45));
            SetBkColor((HDC)key,RGB(255,255,255));
            return (LRESULT)GetStockObject(WHITE_BRUSH);
        }
        if((HWND)lp==textField){
            SetTextColor((HDC)key,drawing::color);
            SetBkMode((HDC)key,TRANSPARENT);
            return (LRESULT)(textBackground?textBackground:GetSysColorBrush(COLOR_WINDOW));
        }
        break;
    case WM_LBUTTONDOWN:{
        if(busy) return 0;
        if(sizeWidth&&sizeClick(p)) break;
        RECT currentBadge=sizeBadge();
        if(badgeVisible()&&!shapesOpen&&!palette::open&&PtInRect(&currentBadge,p)){
            KillTimer(h,tipTimer);tipReady=false;hover=-1;
            if(textField&&!closeText(true)) break;
            showSizeFields(p);
            break;
        }
        if(shapesOpen){
            shapesOpen=false;
            if(PtInRect(&shapeMenu,p)){
                drawing::tool=p.y<(shapeMenu.top+shapeMenu.bottom)/2?drawing::RectangleTool:drawing::EllipseTool;
                break;
            }
        }
        if(palette::open){palette::choose(palette::hit(p));break;}
        if(textOutlineHit(p)){
            beginTextFieldDrag(p);
            setEditorCursor(IDC_SIZEALL);
            return 0;
        }
        if(textField){
            if(!closeText(true)) break;
            RECT canvas=canvasBounds();
            if(!PtInRect(&canvas,p)&&button(p)<0) break;
            UpdateWindow(h);
        }
        KillTimer(h,tipTimer);tipReady=false;
        SetCapture(h);
        pressed=button(p);
        hover=pressed;
        if(pressed<0){
            if(selected()&&PtInRect(&bar,p)) break;
            if(canMoveText(p)&&drawing::beginTextMove(p,textHandleAt(p))){
                setEditorCursor(IDC_SIZEALL);
                break;
            }
            if(drawingMode()){
                RECT canvas=canvasBounds();
                if(PtInRect(&canvas,p)){
                    if(drawing::tool==drawing::TextTool){
                        ReleaseCapture();
                        startText(p);
                    }else drawing::begin(p);
                }
                break;
            }
            drag=hit(p); anchor=p; initial=sel;
            if(drag==Fresh) panelFade.snap(PanelFade::dragOpacity);
            update(p);
        }
        break;
    }
    case WM_MOUSEMOVE:{
        if(draggingTextField||textOutlineHit(p)){
            setEditorCursor(IDC_SIZEALL);
            if(draggingTextField) moveTextField(p);
            return 0;
        }
        if(shapesOpen){setEditorCursor(PtInRect(&shapeMenu,p)?IDC_HAND:IDC_ARROW);break;}
        if(palette::open){
            int id=palette::hit(p);
            setEditorCursor(id<0?IDC_ARROW:IDC_HAND);
            if(id==palette::hot) return 0;
            palette::hot=id;
            break;
        }
        if(drawing::active()){
            setEditorCursor(IDC_CROSS);
            drawing::move(p,shiftDown());
            break;
        }
        if(drawing::movingText()){
            setEditorCursor(IDC_SIZEALL);
            drawing::moveText(p,canvasBounds());
            break;
        }
        RECT badge=sizeBadge();
        if(!drag&&badgeVisible()&&PtInRect(&badge,p)){
            setEditorCursor(IDC_HAND);
            if(hover<0) return 0;
            KillTimer(h,tipTimer);tipReady=false;hover=-1;
            break;
        }
        int b=drag?-1:button(p),mode=drag?drag:drawingMode()?Fresh:hit(p);
        if(!drag&&canMoveText(p)&&(textHandleAt(p)>=0||drawing::textAt(p))) mode=Move;
        if(b>=0&&hover<0){
            TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,h,0};
            TrackMouseEvent(&track);
        }
        setEditorCursor(b>=0?IDC_HAND:mode==Move?IDC_SIZEALL:mode==Fresh?IDC_CROSS:
            mode<=2?IDC_SIZEWE:mode==4||mode==8?IDC_SIZENS:mode==5||mode==10?IDC_SIZENWSE:IDC_SIZENESW);
        if(drag){
            dragSelection(p);
            return 0;
        }
        if(!drag&&hover==b) return 0;
        KillTimer(h,tipTimer);tipReady=false;hover=b;
        if(b>=0&&!drag&&pressed<0) SetTimer(h,tipTimer,1000,nullptr);
        break;
    }
    case WM_MOUSELEAVE: KillTimer(h,tipTimer);tipReady=false;hover=-1; break;
    case WM_LBUTTONUP:{
        if(draggingTextField){
            moveTextField(p);
            finishTextFieldDrag(true);
            ReleaseCapture();
            return 0;
        }
        int b=pressed;
        if(drawing::movingText()){
            drawing::moveText(p,canvasBounds());
            drawing::finishTextMove();
        }
        if(drawing::active()) drawing::finish(p,shiftDown());
        if(drag){update(p);panelFade.to(selected()?255:0);}
        KillTimer(h,tipTimer);tipReady=false;drag=0; pressed=-1; hover=-1; ReleaseCapture();
        if(b>=0&&button(p)==b) action(b);
        break;
    }
    case WM_CAPTURECHANGED:
        if(draggingTextField) finishTextFieldDrag(GetForegroundWindow()==h);
        if(drag) panelFade.to(selected()?255:0);
        if(drawing::active()||drawing::movingText()) drawing::cancel();
        KillTimer(h,tipTimer);tipReady=false;drag=0; pressed=-1; hover=-1; break;
    case WM_TIMER:
        if(key==panelFade.timer){
            panelFade.tick(GetTickCount64());
            InvalidateRect(h,&bar,FALSE);
            if(badgeVisible()){
                RECT badge=sizeBadge();
                InvalidateRect(h,&badge,FALSE);
            }
            return 0;
        }
        if(key==tipTimer){KillTimer(h,tipTimer);if(hover>=0&&pressed<0&&!drag&&!busy){tipReady=true;InvalidateRect(h,nullptr,FALSE);}return 0;}
        break;
    case WM_KEYDOWN:
        if(sizeWidth) return 0;
        if(key==VK_ESCAPE&&(lp&(1LL<<30))) break;
        if(draggingTextField){
            if(key==VK_ESCAPE){
                textOrigin={textBounds.left,textBounds.top};
                finishTextFieldDrag(true);
                ReleaseCapture();
            }
            break;
        }
        if(drawing::movingText()){
            if(key==VK_ESCAPE){drawing::cancel();ReleaseCapture();}
            break;
        }
        if(shapesOpen){
            if(key==VK_ESCAPE) shapesOpen=false;
            break;
        }
        if(palette::open){
            int &i=palette::hot;
            if(key==VK_ESCAPE) palette::choose(-1);
            else if(key==VK_RETURN&&i>=0) palette::choose(i);
            else if(key==VK_LEFT) i=i<=0?18:i-1;
            else if(key==VK_RIGHT) i=(i+1)%19;
            else if(key==VK_DOWN) i=i<0?0:min(18,i+6);
            else if(key==VK_UP) i=max(0,i-6);
            break;
        }
        if(drawing::active()){
            if(key==VK_ESCAPE){drawing::cancel();ReleaseCapture();drawing::tool=drawing::Select;}
            break;
        }
        if(key==VK_ESCAPE){
            if(drawing::tool!=drawing::Select){drawing::tool=drawing::Select;break;}
            closeEditor();return 0;
        }
        if(drag) return 0;
        if(selected()&&!busy&&!textField&&drawing::tool==drawing::Select&&
           key>=VK_LEFT&&key<=VK_DOWN&&!(GetKeyState(VK_CONTROL)&0x8000)){
            int step=(GetKeyState(VK_SHIFT)&0x8000)?10:1;
            int dx=(key==VK_RIGHT?step:key==VK_LEFT?-step:0);
            int dy=(key==VK_DOWN?step:key==VK_UP?-step:0);
            dx=max(-sel.left,min(frame.w-sel.right,dx));
            dy=max(-sel.top,min(frame.h-sel.bottom,dy));
            OffsetRect(&sel,dx,dy);
            hover=-1;
            layout();
            break;
        }
        if(key==VK_RETURN) action(0);
        if(GetKeyState(VK_CONTROL)&0x8000){
            if(key=='Z') drawing::undo();
            if(key=='Y') drawing::redo();
            if(key=='A'){sel={0,0,frame.w,frame.h};hover=-1;layout();}
            if(key=='C') action(0);
            if(key=='S') action(1);
        }
        break;
    case WM_DISPLAYCHANGE:{
        // Keep original frame coordinates and pixels even if its output disappeared.
        MONITORINFO monitor{sizeof(monitor)};
        if(GetMonitorInfo(MonitorFromRect(&screen,MONITOR_DEFAULTTONEAREST),&monitor)){
            screen=monitor.rcMonitor;
            SetWindowPos(h,nullptr,screen.left,screen.top,0,0,
                         SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
        return 0;
    }
    case WM_CLOSE: closeEditor();return 0;
    case WM_DESTROY:
        panelFade.snap(255);
        releasePanelScratch();
        if(originalFrame){DeleteDC(originalFrame);originalFrame=nullptr;}
        if(paintRegion){DeleteObject(paintRegion);paintRegion=nullptr;}
        closeSizeFields(false);
        closeText(false);
        shapesOpen=false;
        palette::open=false;
        drawing::reset();
        KillTimer(h,tipTimer);tipReady=false;
        SelectObject(dimmed,previousShade);
        DeleteDC(dimmed); DeleteObject(shade);
        SelectObject(buffer,old);
        DeleteDC(buffer); buffer=nullptr;
        DeleteObject(surface); DeleteObject(font); DeleteObject(icons);
        returnWindow=nullptr;
        wnd=nullptr; frame.clear(); return 0;
    default:return DefWindowProc(h,msg,key,lp);
    }
    if(wnd) InvalidateRect(h,nullptr,FALSE);
    return 0;
}
bool show(bool visible=true,HWND fullscreen=nullptr){
    drawing::tool=drawing::Select;
    sel={}; drag=0; hover=pressed=-1;tipReady=false;
    editorCursor=selectionCrosshair();
    wnd=CreateWindowEx(WS_EX_TOPMOST,L"UntitlenArea",title,WS_POPUP|WS_CLIPCHILDREN,
        screen.left,screen.top,frame.w,frame.h,nullptr,nullptr,instance,nullptr);
    if(!wnd) return false;
    dpi=GetDpiForWindow(wnd);
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&panelFade.enabled,0);
    HDC dc=GetDC(wnd);
    paintRegion=CreateRectRgn(0,0,0,0);
    if(frame.desktopBitmap){
        originalFrame=CreateCompatibleDC(dc);
        if(originalFrame&&!SelectObject(originalFrame,frame.desktopBitmap)){
            DeleteDC(originalFrame);originalFrame=nullptr;
        }
    }
    buffer=CreateCompatibleDC(dc);
    surface=CreateCompatibleBitmap(dc,frame.w,frame.h);
    dimmed=CreateCompatibleDC(dc);
    BITMAPINFO bi{};
    bi.bmiHeader=frame.header(frame.w,frame.h);
    DWORD* pixels=nullptr;
    shade=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
    ReleaseDC(wnd,dc);
    if(!buffer||!surface||!dimmed||!shade){DestroyWindow(wnd);return false;}
    previousShade=(HBITMAP)SelectObject(dimmed,shade);
    for(int i=0;i<frame.w*frame.h;i++) pixels[i]=(frame.data[i]&0xfefefe)>>1;
    old=(HBITMAP)SelectObject(buffer,surface);
    font=CreateFont(-px(14),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    icons=createIconFont();
    SelectObject(buffer,font);
    SetBkMode(buffer,TRANSPARENT);
    if(!visible) return true;
    if(fullscreen && GetForegroundWindow()==fullscreen && !IsIconic(fullscreen)) returnWindow=fullscreen;
    if(!SetWindowPos(wnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW)){
        DestroyWindow(wnd);
        return false;
    }
    SetForegroundWindow(wnd); SetFocus(wnd);
    setEditorCursor(IDC_CROSS);
    UpdateWindow(wnd);
    return true;
}
}
