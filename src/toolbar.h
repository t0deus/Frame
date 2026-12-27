#pragma once

// Included inside namespace overlay, after fill() and label().
void layout(){
    const int margin=px(6), gap=px(2), sep=px(12);
    const bool wrap=frame.w<margin*2+px(20)*14+gap*13+sep;
    const int columns=wrap?7:14;
    const int cell=min(px(24),max(1,(frame.w-margin*2-gap*(columns-1)-sep)/columns));
    const int w=margin*2+cell*columns+gap*(columns-1)+sep;
    const int rowHeight=px(32),h=wrap?2*rowHeight:rowHeight;
    int x=max(0,min(frame.w-w,(sel.left+sel.right-w)/2));
    int y=sel.bottom+px(7);
    if(y+h>frame.h) y=sel.top-px(7)-h;
    if(y<0) y=max(0,frame.h-h-px(7));
    bar={x,y,x+w,y+h};
    // The shape button shares one slot between rectangle and ellipse.
    int order[]={4,5,6,7,8,3,14,10,11,12,13,0,1,2};
    actions[9]={}; // Ellipse is only available in the submenu.
    int cur=x+margin;
    for(int pos=0;pos<14;pos++){
        if(wrap&&pos==columns){cur=x+margin;y+=rowHeight;}
        if(pos==11) cur+=sep;
        int i=order[pos];
        actions[i]={cur,y+px(3),cur+cell,y+rowHeight-px(3)};
        cur+=cell;
        cur+=gap;
    }
}

int button(POINT p){
    if(selected()) for(int i=0;i<15;i++) if(PtInRect(actions+i,p)) return i;
    return -1;
}

void toolbarLine(int x1,int y1,int x2,int y2,COLORREF c,int weight=1){
    HPEN pen=CreatePen(PS_SOLID,max(1,weight),c);
    auto oldPen=SelectObject(buffer,pen);
    MoveToEx(buffer,x1,y1,nullptr); LineTo(buffer,x2,y2);
    SelectObject(buffer,oldPen); DeleteObject(pen);
}
void toolbarIcon(int id,RECT r,COLORREF c){
    if(!drawing::startGdiplus()) return;
    {
        using namespace Gdiplus;
        const REAL scale=(REAL)dpi/96.0f;
        const REAL cx=(REAL)(r.left+r.right)*0.5f, cy=(REAL)(r.top+r.bottom)*0.5f;
        auto point=[&](REAL x,REAL y){return PointF(cx+x*scale,cy+y*scale);};
        Graphics g(buffer);
        if(g.GetLastStatus()!=Ok) return;
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        Pen pen(Color(255,GetRValue(c),GetGValue(c),GetBValue(c)),1.45f*scale);
        pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
        GraphicsPath path;
        if(id==4){ // tapered brush handle, rounded bristles
            path.AddBezier(point(-2,0),point(1,-3),point(5,-8),point(6.5f,-6.5f));
            path.AddBezier(point(6.5f,-6.5f),point(8,-5),point(3,-1),point(0,2));
            path.CloseFigure();
            g.DrawPath(&pen,&path);
            path.Reset();
            path.AddBezier(point(-2,0),point(-6,0),point(-4,4),point(-7,6));
            path.AddBezier(point(-7,6),point(-3,7),point(0,6),point(0,2));
            path.CloseFigure();
            SolidBrush ink(Color(255,GetRValue(c),GetGValue(c),GetBValue(c)));
            g.FillPath(&ink,&path);
        }else if(id==5){ // broad highlighter with a chisel tip
            PointF body[]={point(-4,0),point(2.5f,-6.5f),point(6.5f,-2.5f),
                           point(0,4),point(-2,4),point(-4,2)};
            g.DrawPolygon(&pen,body,6);
            g.DrawLine(&pen,point(-4,0),point(0,4));
            g.DrawLine(&pen,point(-4,2),point(-6,4));
            Pen swatch(Color(255,GetRValue(drawing::color),GetGValue(drawing::color),GetBValue(drawing::color)),2*scale);
            g.DrawLine(&swatch,point(-7,6.5f),point(7,6.5f));
        }else if(id==6){ // straight line
            g.DrawLine(&pen,point(-7,5.5f),point(7,-5.5f));
        }else if(id==7){ // arrow
            g.DrawLine(&pen,point(-7,5.5f),point(7,-5.5f));
            g.DrawLine(&pen,point(7,-5.5f),point(1.8f,-5.4f));
            g.DrawLine(&pen,point(7,-5.5f),point(6.8f,-0.3f));
        }else if(id==8){ // rectangle
            g.DrawRectangle(&pen,cx-6.5f*scale,cy-5.5f*scale,13.0f*scale,11.0f*scale);
        }else if(id==9){ // ellipse
            g.DrawEllipse(&pen,cx-6.5f*scale,cy-5.5f*scale,13.0f*scale,11.0f*scale);
        }
        g.Flush(FlushIntentionSync);
    }
}

void drawActions(){
    fill(bar,RGB(250,250,252));
    FrameRect(buffer,&bar,(HBRUSH)GetStockObject(GRAY_BRUSH));
    const COLORREF blue=RGB(0,120,215);
    auto oldFont=SelectObject(buffer,icons);
    LPCWSTR glyphs[]={L"\uE8C8",L"\uE74E",L"\uE711",L"",L"",L"",L"",L"",L"",L"",L"",L"",L"\uE7A7",L"\uE7A6",L""};
    for(int i=0;i<15;i++){
        if(i==9) continue;
        RECT r=actions[i];
        bool active=(i>=4&&i<=8&&static_cast<int>(drawing::tool)==i-3)||
                    (i==14&&drawing::tool==drawing::Censor)||
                    (i==8&&drawing::tool==drawing::EllipseTool)||(i==3&&drawing::tool==drawing::TextTool);
        bool hot=(i==hover);
        COLORREF bg=active?RGB(214,235,252):hot?RGB(232,240,248):RGB(250,250,252);
        fill(r,bg);
        if(active){
            RECT mark={r.left+px(4),r.bottom-px(2),r.right-px(4),r.bottom-px(1)};
            fill(mark,blue);
        }
        if(i==10){
            int cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2,half=px(7);
            RECT swatch={cx-half,cy-half,cx+half,cy+half};
            fill(swatch,drawing::color);
            FrameRect(buffer,&swatch,GetSysColorBrush(COLOR_3DSHADOW));
        }else if(i==11){
            int cy=(r.top+r.bottom)/2, half=max(px(1),min(px(6),px(drawing::width)/2));
            toolbarLine(r.left+px(7),cy,r.right-px(7),cy,RGB(35,39,45),half);
        }else if(i==3){
            SelectObject(buffer,oldFont);
            label(r,L"T",RGB(35,39,45));
            SelectObject(buffer,icons);
        }else if(i==14){
            int x=(r.left+r.right)/2-px(7),y=(r.top+r.bottom)/2-px(7);
            for(int j=0;j<3;j++) for(int k=0;k<3;k++){
                int v=40+((k*3+j*5)%7)*25;
                fill({x+px(k*5),y+px(j*5),x+px(k*5+4),y+px(j*5+4)},RGB(v,v,v));
            }
        }else if(i>=4&&i<=8){
            toolbarIcon(i,r,RGB(35,39,45));
        }else{
            COLORREF fg=(i==0||(i==2&&hot))?RGB(255,255,255):RGB(35,39,45);
            if(i==0) fill(r,hot?RGB(0,99,177):RGB(0,120,215));
            else if(i==2&&hot) fill(r,RGB(196,43,28));
            label(r,glyphs[i],fg);
        }
    }
    SelectObject(buffer,oldFont);
    // Divider before the three file actions on the right.
    int divider=actions[0].left-px(7);
    toolbarLine(divider,actions[0].top+px(7),divider,actions[0].bottom-px(7),RGB(205,208,212),px(1));
    if((widthTip||(tipReady&&hover>=0&&hover<15))&&pressed<0&&!busy&&!drag){
        LPCWSTR tips[]={
            tr(L"Copy  (Ctrl+C)",L"Копировать  (Ctrl+C)"),
            tr(L"Save as…  (Ctrl+S)",L"Сохранить как…  (Ctrl+S)"),
            tr(L"Close  (Esc)",L"Закрыть  (Esc)"),
            tr(L"Text",L"Текст"), tr(L"Brush",L"Кисть"),
            tr(L"Marker",L"Маркер"), tr(L"Line",L"Линия"),
            tr(L"Arrow",L"Стрелка"), tr(L"Shapes",L"Фигуры"),
            L"", tr(L"Color",L"Цвет"),
            tr(L"Stroke width",L"Толщина линии"), tr(L"Undo  (Ctrl+Z)",L"Отменить  (Ctrl+Z)"),
            tr(L"Redo  (Ctrl+Y)",L"Повторить  (Ctrl+Y)"),
            tr(L"Censor",L"Цензурирование")};
        wchar_t value[48]{};
        if(widthTip){
            if(drawing::tool==drawing::Censor||drawing::tool==drawing::Marker)
                swprintf(value,48,tr(L"Diameter %d px",L"Диаметр %d пкс"),drawing::diameter(drawing::tool,drawing::width));
            else swprintf(value,48,tr(L"Brush %d px  ·  Text %d px",L"Кисть %d пкс  ·  Текст %d пкс"),
                          drawing::width,drawing::textSize(drawing::width));
        }
        LPCWSTR tip=widthTip?value:tips[hover]; SIZE size{};
        GetTextExtentPoint32(buffer,tip,lstrlen(tip),&size);
        int w=size.cx+px(18),h=size.cy+px(10),gap=px(5);
        RECT r=actions[widthTip?11:hover];
        int x=max(0,min(frame.w-w,(r.left+r.right-w)/2));
        int y=bar.bottom+gap;
        if(y+h>frame.h||bar.bottom<=sel.top) y=bar.top-gap-h;
        if(y<0) y=bar.bottom+gap;
        RECT box={x,y,x+w,y+h};
        fill(box,GetSysColor(COLOR_INFOBK));
        FrameRect(buffer,&box,GetSysColorBrush(COLOR_GRAYTEXT));
        label(box,tip,GetSysColor(COLOR_INFOTEXT));
    }
}
