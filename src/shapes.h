#pragma once

bool shapesOpen;
RECT shapeMenu;
void showShapes(){
    shapeMenu=paletteBounds(actions[8],{0,0,frame.w,frame.h},px(148),px(54));
    shapesOpen=true;
}
void drawShapes(){
    fill(shapeMenu,RGB(250,250,252));
    FrameRect(buffer,&shapeMenu,GetSysColorBrush(COLOR_GRAYTEXT));
    int mid=(shapeMenu.top+shapeMenu.bottom)/2;
    RECT rows[]={{shapeMenu.left+1,shapeMenu.top+1,shapeMenu.right-1,mid},
                 {shapeMenu.left+1,mid,shapeMenu.right-1,shapeMenu.bottom-1}};
    POINT mouse{};
    GetCursorPos(&mouse);ScreenToClient(wnd,&mouse);
    for(int i=0;i<2;i++){
        RECT r=rows[i];
        auto tool=i?drawing::EllipseTool:drawing::RectangleTool;
        if(PtInRect(&r,mouse)||drawing::tool==tool) fill(r,RGB(214,235,252));
        toolbarIcon(8+i,{r.left,r.top,r.left+px(30),r.bottom},RGB(35,39,45));
        r.left+=px(30);
        label(r,i?tr(L"Ellipse",L"Эллипс"):tr(L"Rectangle",L"Прямоугольник"),RGB(25,25,25));
    }
}
