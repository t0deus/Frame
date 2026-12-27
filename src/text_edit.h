#pragma once

HWND textField;
HFONT textFont;
HBRUSH textBackground;
POINT textOrigin;
RECT textBounds;
bool draggingTextField;
POINT textDragOffset,textScrollOffset;
wchar_t textDragPreview[2049];


bool closeText(bool commit){
    if(!textField) return true;
    wchar_t content[2049]{};
    if(commit) GetWindowTextW(textField,content,_countof(content));
    if(content[0]&&!drawing::addText(textOrigin,content)){
        busy=true;
        error(wnd,tr(L"Unable to add text. The draft is still open.",L"Не удалось добавить текст. Черновик сохранён в поле ввода."));
        busy=false;
        SetFocus(textField);
        return false;
    }
    bool hadCapture=draggingTextField&&GetCapture()==wnd;
    draggingTextField=false;
    if(hadCapture) ReleaseCapture();
    HWND field=textField;
    textField=nullptr;
    DestroyWindow(field);
    DeleteObject(textFont);
    DeleteObject(textBackground);
    textFont=nullptr;
    textBackground=nullptr;

    if(commit){
        SetFocus(wnd);
        InvalidateRect(wnd,nullptr,FALSE);
    }
    return true;
}

void fitTextField(){
    if(!textField) return;
    HDC dc=GetDC(textField);
    auto previous=SelectObject(dc,textFont);
    TEXTMETRIC metrics{};
    GetTextMetrics(dc,&metrics);
    wchar_t content[2049]{};
    GetWindowTextW(textField,content,_countof(content));
    int width=px(42),lines=1;
    auto start=content;
    for(auto end=content;;end++){
        if(*end!=L'\n'&&*end) continue;
        int length=int(end-start);
        if(length&&start[length-1]==L'\r') --length;
        SIZE size{};
        GetTextExtentPoint32W(dc,start,length,&size);
        width=max(width,size.cx+px(12));
        if(!*end) break;
        start=end+1;
        ++lines;
    }
    SelectObject(dc,previous);
    ReleaseDC(textField,dc);
    width=min(width,frame.w-textOrigin.x);
    int bottom=frame.h;
    if(bar.top>textOrigin.y&&bar.top<bottom&&bar.left<textOrigin.x+width&&bar.right>textOrigin.x)
        bottom=bar.top-px(3);
    int height=min(bottom-textOrigin.y,metrics.tmHeight*lines+2);
    if(width<1||height<1) return;
    RECT bounds={textOrigin.x,textOrigin.y,textOrigin.x+width,textOrigin.y+height};
    if(EqualRect(&bounds,&textBounds)) return;
    textBounds=bounds;

    // The native edit control paints over a snapshot of the pixels behind it.
    HDC background=CreateCompatibleDC(buffer);
    HBITMAP bitmap=CreateCompatibleBitmap(buffer,width,height);
    HGDIOBJ oldBitmap=SelectObject(background,bitmap);
    BitBlt(background,0,0,width,height,buffer,textOrigin.x,textOrigin.y,SRCCOPY);
    SelectObject(background,oldBitmap);
    DeleteDC(background);
    HBRUSH pattern=CreatePatternBrush(bitmap);
    DeleteObject(bitmap);
    if(textBackground) DeleteObject(textBackground);
    textBackground=pattern;
    SetWindowPos(textField,HWND_TOP,textOrigin.x,textOrigin.y,width,height,SWP_NOACTIVATE);
    InvalidateRect(textField,nullptr,TRUE);
    InvalidateRect(wnd,nullptr,FALSE);
}

RECT textDisplayBounds(){
    RECT bounds=textBounds;
    if(draggingTextField)
        OffsetRect(&bounds,textOrigin.x-bounds.left,textOrigin.y-bounds.top);
    return bounds;
}

RECT textOutline(){
    RECT outline=textDisplayBounds();
    InflateRect(&outline,px(3),px(3));
    outline.bottom+=px(3);
    return outline;
}

bool textOutlineHit(POINT p){
    if(!textField) return false;
    RECT outline=textOutline();
    return PtInRect(&outline,p)&&!PtInRect(&textBounds,p)&&!PtInRect(&bar,p);
}

void beginTextFieldDrag(POINT p){
    GetWindowTextW(textField,textDragPreview,_countof(textDragPreview));
    LRESULT position=SendMessageW(textField,EM_POSFROMCHAR,0,0);
    textScrollOffset={0,0};
    if(position!=-1) textScrollOffset={GET_X_LPARAM(position),GET_Y_LPARAM(position)};
    textDragOffset={p.x-textOrigin.x,p.y-textOrigin.y};
    draggingTextField=true;
    SetCapture(wnd);
    ShowWindow(textField,SW_HIDE);
    InvalidateRect(wnd,nullptr,FALSE);
}

void moveTextField(POINT p){
    int width=textBounds.right-textBounds.left,height=textBounds.bottom-textBounds.top;
    POINT next={max(0,min(frame.w-width,p.x-textDragOffset.x)),
                max(0,min(frame.h-height,p.y-textDragOffset.y))};
    RECT bounds={next.x,next.y,next.x+width,next.y+height},overlap;
    if(IntersectRect(&overlap,&bounds,&bar)) return;
    if(next.x==textOrigin.x&&next.y==textOrigin.y) return;
    textOrigin=next;
    InvalidateRect(wnd,nullptr,FALSE);
}

void drawTextOutline(HDC dc){
    RECT outline=textOutline();
    int state=SaveDC(dc);
    IntersectClipRect(dc,0,0,frame.w,frame.h);
    ExcludeClipRect(dc,bar.left,bar.top,bar.right,bar.bottom);
    HBRUSH accent=GetSysColorBrush(COLOR_HIGHLIGHT);
    FrameRect(dc,&outline,accent);
    int x=(outline.left+outline.right)/2;
    RECT grip={x-px(8),outline.bottom-px(4),x+px(8),outline.bottom};
    FillRect(dc,&grip,accent);
    RestoreDC(dc,state);
}

void drawTextDragPreview(){
    RECT bounds=textDisplayBounds();
    int savedDC=SaveDC(buffer);
    IntersectClipRect(buffer,bounds.left,bounds.top,bounds.right,bounds.bottom);
    bounds.left+=textScrollOffset.x;
    bounds.top+=textScrollOffset.y;
    SelectObject(buffer,textFont);
    SetTextColor(buffer,drawing::color);
    DrawTextW(buffer,textDragPreview,-1,&bounds,DT_LEFT|DT_NOPREFIX|DT_EDITCONTROL);
    RestoreDC(buffer,savedDC);
    drawTextOutline(buffer);
}

LRESULT CALLBACK textProc(HWND field,UINT msg,WPARAM key,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(msg==WM_MOUSEWHEEL && (key&MK_CONTROL)) return SendMessageW(wnd,msg,key,lp);
    bool commit=key==VK_RETURN&&(GetKeyState(VK_CONTROL)&0x8000);
    if(msg==WM_KEYDOWN&&(key==VK_ESCAPE||commit)){
        closeText(commit);
        if(!commit){
            drawing::tool=drawing::Select;
            SetFocus(wnd);
            InvalidateRect(wnd,nullptr,FALSE);
        }
        return 0;
    }
    return DefSubclassProc(field,msg,key,lp);
}

HFONT makeTextFont(int width){
    return CreateFont(-drawing::textSize(width),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,
                      CLEARTYPE_QUALITY,0,L"Segoe UI");
}
void startText(POINT at){
    constexpr int minimumWidth=12,minimumHeight=24;
    if(frame.w<minimumWidth||frame.h<minimumHeight) return;
    textOrigin={min(at.x,frame.w-minimumWidth),min(at.y,frame.h-minimumHeight)};
    textBounds={};
    textFont=makeTextFont(drawing::width);
    textField=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_MULTILINE|ES_WANTRETURN|
        ES_AUTOHSCROLL|ES_AUTOVSCROLL,textOrigin.x,textOrigin.y,1,1,wnd,nullptr,instance,nullptr);
    if(!textField){
        DeleteObject(textFont);
        textFont=nullptr;
        return;
    }
    SendMessageW(textField,WM_SETFONT,(WPARAM)textFont,FALSE);
    SendMessageW(textField,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
    SendMessageW(textField,EM_SETLIMITTEXT,2048,0);
    SetWindowSubclass(textField,textProc,1,0);
    fitTextField();
    ShowWindow(textField,SW_SHOW);
    SetFocus(textField);
}
