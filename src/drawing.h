#pragma once
#include <math.h>

// Uses the Win32 and GDI+ declarations included by output.h.
namespace drawing {

enum Tool { Select, Brush, Marker, Line, Arrow, RectangleTool, EllipseTool, TextTool, Censor };
enum EntryKind { DrawEntry, MoveTextEntry };
inline int textSize(int stroke){return max(8,min(96,stroke*6));}

inline Tool tool = Select;
inline constexpr COLORREF defaultColor = RGB(255,0,0);
inline COLORREF color = defaultColor;
inline int width = 3;
inline int diameter(Tool t,int size){
    return t==Marker?size*4:t==Censor?12+size*4:size;
}

struct Object {
    Gdiplus::TextureBrush* mosaic;
    RECT mosaicArea;
    EntryKind kind;
    Tool type;
    COLORREF color;
    int width;
    POINT* points;
    int count;
    int capacity;
    wchar_t* text;
    int moveTarget;
    POINT moveFrom,moveTo;
    Gdiplus::REAL textWidth;
    Gdiplus::REAL textHeight;
    Gdiplus::REAL textOffsetX;
    Gdiplus::REAL textOffsetY;
    bool textMetricsValid;
};

static Object* objects = nullptr;
static int objectCount = 0;
static int objectCapacity = 0;
static int historyPosition = 0;
static Object current{};
static bool drawingNow = false;
static bool textMoveNow = false;
static int movingTextIndex = -1;
static POINT movingTextOrigin{};
static POINT movingTextGrabOffset{};
static POINT movingTextOriginalOrigin{};

static ULONG_PTR gdiplusToken = 0;
static bool gdiplusStarted = false;

inline bool active() { return drawingNow; }
static bool startGdiplus();
static bool measureText(Object& o,POINT origin,Gdiplus::RectF& bounds);
inline bool empty() {
    if(drawingNow || textMoveNow) return false;
    for(int i=0;i<historyPosition;i++) if(objects[i].kind==DrawEntry) return false;
    return true;
}

static void freeObject(Object& o) {
    delete o.mosaic;
    o.mosaic=nullptr;
    if(o.points) HeapFree(GetProcessHeap(),0,o.points);
    if(o.text) HeapFree(GetProcessHeap(),0,o.text);
    o.points=nullptr; o.text=nullptr; o.count=o.capacity=0;
}

static bool ensurePoints(Object& o,int needed) {
    if(needed<=o.capacity) return true;
    int cap=o.capacity?o.capacity*2:16;
    while(cap<needed) cap*=2;
    void* p=o.points?HeapReAlloc(GetProcessHeap(),0,o.points,size_t(cap)*sizeof(POINT)):
                     HeapAlloc(GetProcessHeap(),0,size_t(cap)*sizeof(POINT));
    if(!p) return false;
    o.points=(POINT*)p; o.capacity=cap;
    return true;
}

static bool addPoint(Object& o,POINT p) {
    if(o.count && o.points[o.count-1].x==p.x && o.points[o.count-1].y==p.y) return true;
    if(!ensurePoints(o,o.count+1)) return false;
    o.points[o.count++]=p;
    return true;
}

static bool measureText(Object& o,POINT origin,Gdiplus::RectF& bounds) {
    using namespace Gdiplus;
    if(!o.text || !startGdiplus()) return false;
    if(!o.textMetricsValid) {
        FontFamily family(L"Segoe UI");
        Font font(&family,(REAL)textSize(o.width),FontStyleRegular,UnitPixel);
        Bitmap bitmap(1,1,PixelFormat32bppARGB);
        Graphics graphics(&bitmap);
        StringFormat format(StringFormatFlagsNoFitBlackBox | StringFormatFlagsLineLimit | StringFormatFlagsNoClip);
        if(format.GetLastStatus()!=Ok || graphics.GetLastStatus()!=Ok || font.GetLastStatus()!=Ok ||
           graphics.MeasureString(o.text,-1,&font,PointF(0,0),&format,&bounds)!=Ok) return false;
        o.textWidth=bounds.Width;
        o.textHeight=bounds.Height;
        o.textOffsetX=bounds.X;
        o.textOffsetY=bounds.Y;
        o.textMetricsValid=true;
    }
    bounds=RectF((REAL)origin.x+o.textOffsetX,(REAL)origin.y+o.textOffsetY,o.textWidth,o.textHeight);
    return true;
}
static void discardRedo() {
    for(int i=historyPosition;i<objectCount;i++) freeObject(objects[i]);
    objectCount=historyPosition;
}

static bool appendObject(Object& o) {
    discardRedo();
    if(objectCount==objectCapacity) {
        int cap=objectCapacity?objectCapacity*2:16;
        void* p=objects?HeapReAlloc(GetProcessHeap(),0,objects,size_t(cap)*sizeof(Object)):
                        HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,size_t(cap)*sizeof(Object));
        if(!p) return false;
        objects=(Object*)p;
        for(int i=objectCapacity;i<cap;i++) objects[i]={};
        objectCapacity=cap;
    }
    objects[objectCount++]=o;
    historyPosition=objectCount;
    o={};
    return true;
}

static void invalidateMosaics(){
    for(int i=0;i<objectCount;i++){
        delete objects[i].mosaic;
        objects[i].mosaic=nullptr;
    }
}
inline void cancel() {
    if(textMoveNow) invalidateMosaics();
    freeObject(current);
    drawingNow=false;
    textMoveNow=false;
    movingTextIndex=-1;
}

inline void reset() {
    cancel();
    for(int i=0;i<objectCount;i++) freeObject(objects[i]);
    if(objects) HeapFree(GetProcessHeap(),0,objects);
    objects=nullptr; objectCount=objectCapacity=historyPosition=0;
    if(gdiplusStarted) {
        Gdiplus::GdiplusShutdown(gdiplusToken);
        gdiplusStarted=false; gdiplusToken=0;
    }
}

inline void undo() {
    if(drawingNow || textMoveNow) cancel();
    if(historyPosition==0) return;
    const Object& entry=objects[--historyPosition];
    if(entry.kind==MoveTextEntry){objects[entry.moveTarget].points[0]=entry.moveFrom;invalidateMosaics();}
}

inline void redo() {
    if(drawingNow || textMoveNow) cancel();
    if(historyPosition==objectCount) return;
    const Object& entry=objects[historyPosition++];
    if(entry.kind==MoveTextEntry){objects[entry.moveTarget].points[0]=entry.moveTo;invalidateMosaics();}
}

static POINT constrained(POINT start,POINT end) {
    int dx=end.x-start.x,dy=end.y-start.y;
    int extent=max(abs(dx),abs(dy));
    end.x=start.x+(dx<0?-extent:extent);
    end.y=start.y+(dy<0?-extent:extent);
    return end;
}

inline void begin(POINT p) {
    cancel();
    if(tool==Select || tool==TextTool) return;
    current={};
    current.type=tool;
    current.color=color;
    current.width=width<1?1:width;
    if(!addPoint(current,p)) return;
    if(tool!=Brush && tool!=Marker && tool!=Censor) current.points[current.count++]=p;
    drawingNow=true;
}

inline bool addText(POINT origin,LPCWSTR text) {
    if(!text || !*text) return false;
    size_t length=wcslen(text);
    if(length>(SIZE_MAX/sizeof(wchar_t))-1) return false;
    Object o{};
    o.type=TextTool;
    o.color=color;
    o.width=width<1?1:width;
    o.points=(POINT*)HeapAlloc(GetProcessHeap(),0,sizeof(POINT));
    o.text=(wchar_t*)HeapAlloc(GetProcessHeap(),0,(length+1)*sizeof(wchar_t));
    if(!o.points || !o.text) { freeObject(o); return false; }
    o.points[0]=origin;
    o.count=o.capacity=1;
    memcpy(o.text,text,(length+1)*sizeof(wchar_t));
    if(appendObject(o)) return true;
    freeObject(o);
    return false;
}

inline void move(POINT p,bool shift) {
    if(!drawingNow) return;

    if(current.type==Brush || current.type==Marker || current.type==Censor) addPoint(current,p);
    else if(shift && (current.type==Line || current.type==Arrow) && current.count>=2){
        POINT a=current.points[0];
        int dx=p.x-a.x,dy=p.y-a.y;
        // Project onto the closest multiple of 45 degrees (tan 22.5 degrees).
        if(abs(dy)<=abs(dx)*0.41421356) p.y=a.y;
        else if(abs(dx)<=abs(dy)*0.41421356) p.x=a.x;
        else {
            int d=(abs(dx)+abs(dy)+1)/2;
            p={a.x+(dx<0?-d:d),a.y+(dy<0?-d:d)};
        }
        current.points[1]=p;
    }
    else if(current.count>=2) current.points[1]=shift &&
        (current.type==RectangleTool || current.type==EllipseTool)
        ? constrained(current.points[0],p) : p;
}

inline void finish(POINT p,bool shift) {
    if(!drawingNow) return;
    move(p,shift);
    drawingNow=false;

    if(current.count && appendObject(current)) return;
    freeObject(current);
}

inline bool textAt(POINT p) {
    if(!startGdiplus()) return false;
    for(int i=historyPosition-1;i>=0;i--) {
        if(objects[i].type!=TextTool) continue;
        POINT origin=(textMoveNow && i==movingTextIndex)?movingTextOrigin:objects[i].points[0];
        Gdiplus::RectF bounds;
        if(measureText(objects[i],origin,bounds) && bounds.Contains((Gdiplus::REAL)p.x,(Gdiplus::REAL)p.y)) return true;
    }
    return false;
}

inline bool textBounds(int index,RECT& rect) {
    if(index<0 || index>=historyPosition || objects[index].type!=TextTool) return false;
    POINT origin=textMoveNow && index==movingTextIndex?movingTextOrigin:objects[index].points[0];
    Gdiplus::RectF bounds;
    if(!measureText(objects[index],origin,bounds)) return false;
    rect={(LONG)floorf(bounds.X),(LONG)floorf(bounds.Y),
          (LONG)ceilf(bounds.GetRight()),(LONG)ceilf(bounds.GetBottom())};
    return !IsRectEmpty(&rect);
}

inline bool beginTextMove(POINT p,int index=-1) {
    if(drawingNow || textMoveNow) cancel();
    if(index<0) {
        for(int i=historyPosition-1;i>=0;i--) {
            RECT bounds;
            if(textBounds(i,bounds)&&PtInRect(&bounds,p)){index=i;break;}
        }
    }
    if(index<0 || index>=historyPosition || objects[index].type!=TextTool) return false;
    POINT origin=objects[index].points[0];
    textMoveNow=true;
    movingTextIndex=index;
    movingTextOrigin=origin;
    movingTextOriginalOrigin=origin;
    movingTextGrabOffset={p.x-origin.x,p.y-origin.y};
    return true;
}

inline bool movingText() { return textMoveNow; }

inline void moveText(POINT p,RECT selection) {
    if(!textMoveNow || movingTextIndex<0 || movingTextIndex>=objectCount) return;
    Object& text=objects[movingTextIndex];
    POINT next={p.x-movingTextGrabOffset.x,p.y-movingTextGrabOffset.y};
    Gdiplus::RectF measured;
    if(measureText(text,{0,0},measured)) {
        int selectionWidth=selection.right-selection.left;
        int selectionHeight=selection.bottom-selection.top;
        int textWidth=(int)ceilf(measured.Width);
        int textHeight=(int)ceilf(measured.Height);
        int minX=selection.left-(int)floorf(measured.X);
        int minY=selection.top-(int)floorf(measured.Y);
        int maxX=selection.right-textWidth-(int)ceilf(measured.X);
        int maxY=selection.bottom-textHeight-(int)ceilf(measured.Y);
        if(maxX<minX) maxX=minX;
        if(maxY<minY) maxY=minY;
        if(selectionWidth>0) next.x=max(minX,min(next.x,maxX));
        if(selectionHeight>0) next.y=max(minY,min(next.y,maxY));
    }
    if(next.x!=movingTextOrigin.x||next.y!=movingTextOrigin.y) invalidateMosaics();
    movingTextOrigin=next;
}

inline void finishTextMove() {
    if(!textMoveNow) return;
    bool changed=movingTextOrigin.x!=movingTextOriginalOrigin.x ||
                 movingTextOrigin.y!=movingTextOriginalOrigin.y;
    if(changed) {
        Object action{};
        action.kind=MoveTextEntry;
        action.moveTarget=movingTextIndex;
        action.moveFrom=movingTextOriginalOrigin;
        action.moveTo=movingTextOrigin;
        if(appendObject(action)) objects[movingTextIndex].points[0]=movingTextOrigin;
        else invalidateMosaics();
    }
    textMoveNow=false;
    movingTextIndex=-1;
}

static bool startGdiplus() {
    if(gdiplusStarted) return true;
    Gdiplus::GdiplusStartupInput input;
    if(Gdiplus::GdiplusStartup(&gdiplusToken,&input,nullptr)!=Gdiplus::Ok) return false;
    gdiplusStarted=true;
    return true;
}

static Gdiplus::Color objectColor(const Object& o) {
    BYTE alpha=o.type==Marker?112:255;
    return Gdiplus::Color(alpha,GetRValue(o.color),GetGValue(o.color),GetBValue(o.color));
}

static bool drawStroke(Gdiplus::Graphics& g,const Object& o,Gdiplus::TextureBrush* mosaic);
static bool prepareMosaic(int index,Object& owner){
    using namespace Gdiplus;
    if(!frame.data||!owner.count) return false;
    constexpr int block=4;
    int radius=diameter(Censor,owner.width)/2+1;
    POINT p=owner.points[0];
    RECT area={p.x,p.y,p.x+1,p.y+1};
    for(int i=1;i<owner.count;i++){
        p=owner.points[i];
        area.left=min(area.left,p.x); area.top=min(area.top,p.y);
        area.right=max(area.right,p.x+1); area.bottom=max(area.bottom,p.y+1);
    }
    InflateRect(&area,radius,radius);
    RECT screenRect={0,0,frame.w,frame.h};
    if(!IntersectRect(&area,&area,&screenRect)) return false;
    RECT cached=owner.mosaicArea;
    if(owner.mosaic && area.left>=cached.left && area.top>=cached.top &&
       area.right<=cached.right && area.bottom<=cached.bottom) return true;
    // Reserve space for the next mouse moves, keeping tile boundaries screen-aligned.
    if(&owner==&current) InflateRect(&area,48,48);
    int shift=0;
    for(int i=0;i<index;i++) if(objects[i].type==Censor) shift=block/2-shift;
    auto align=[&](int v){return (max(0,v)+shift)/block*block-shift;};
    area.left=max(0,align(area.left)); area.top=max(0,align(area.top));
    area.right=min(frame.w,align(area.right+block-1));
    area.bottom=min(frame.h,align(area.bottom+block-1));
    int w=area.right-area.left,h=area.bottom-area.top;
    Frame composite;
    if(!composite.init(w,h)) return false;
    for(int y=0;y<h;y++) memcpy(composite.data+y*w,frame.data+(area.top+y)*frame.w+area.left,w*4);
    Bitmap layer(w,h,w*4,PixelFormat32bppRGB,(BYTE*)composite.data);
    if(layer.GetLastStatus()!=Ok) return false;
    if(index){
        Graphics g(&layer);
        if(g.SetSmoothingMode(SmoothingModeAntiAlias)!=Ok||g.SetPixelOffsetMode(PixelOffsetModeHighQuality)!=Ok||
           g.TranslateTransform(-area.left,-area.top)!=Ok) return false;
        for(int i=0;i<index;i++){
            Object item=objects[i];
            RECT overlap;
            if(item.type==Censor&&!IntersectRect(&overlap,&area,&item.mosaicArea)) continue;
            if(textMoveNow&&i==movingTextIndex) item.points=&movingTextOrigin;
            if(!drawStroke(g,item,item.mosaic)) return false;
        }
    }
    // Fill at native resolution so GDI+ cannot interpolate between adjacent tiles.
    for(int y=align(area.top);y<area.bottom;y+=block) for(int x=align(area.left);x<area.right;x+=block){
        int r=0,g=0,b=0;
        int left=max(0,x-area.left),top=max(0,y-area.top);
        int right=min(w,x+block-area.left),bottom=min(h,y+block-area.top);
        for(int j=top;j<bottom;j++) for(int i=left;i<right;i++){
            DWORD pixel=composite.data[j*w+i];
            r+=(pixel>>16)&255; g+=(pixel>>8)&255; b+=pixel&255;
        }
        int n=(right-left)*(bottom-top);
        DWORD color=0xff000000|((r/n)<<16)|((g/n)<<8)|(b/n);
        for(int j=top;j<bottom;j++) for(int i=left;i<right;i++) composite.data[j*w+i]=color;
    }
    auto brush=new TextureBrush(&layer,WrapModeClamp);
    if(!brush||brush->GetLastStatus()!=Ok||brush->TranslateTransform(area.left,area.top)!=Ok){
        delete brush;
        return false;
    }
    delete owner.mosaic;
    owner.mosaicArea=area;
    owner.mosaic=brush;
    return true;
}

static bool drawStroke(Gdiplus::Graphics& g,const Object& o, Gdiplus::TextureBrush* mosaic) {
    using namespace Gdiplus;
    if(o.count<=0 || o.kind==MoveTextEntry) return true;
    if(o.type==TextTool) {
        if(!o.text) return false;
        FontFamily family(L"Segoe UI");
        Font font(&family,(REAL)textSize(o.width),FontStyleRegular,UnitPixel);
        SolidBrush brush(objectColor(o));
        POINT p=o.points[0];
        PointF origin((REAL)p.x,(REAL)p.y);
        StringFormat format(StringFormatFlagsNoFitBlackBox | StringFormatFlagsLineLimit | StringFormatFlagsNoClip);
        if(family.GetLastStatus()!=Ok || font.GetLastStatus()!=Ok || brush.GetLastStatus()!=Ok || format.GetLastStatus()!=Ok) return false;
        return g.DrawString(o.text,-1,&font,origin,&format,&brush)==Ok;
    }
    REAL w=(REAL)diameter(o.type,o.width);
    if(o.type==Censor){
        if(!mosaic) return false;
        GraphicsState state=g.Save();
        bool ok=g.SetInterpolationMode(InterpolationModeNearestNeighbor)==Ok &&
                g.SetSmoothingMode(SmoothingModeNone)==Ok;
        if(o.count==1){
            ok=ok&&g.FillEllipse(mosaic,o.points[0].x-w/2,o.points[0].y-w/2,w,w)==Ok;
        }else{
            Pen pen(mosaic,w);
            ok=ok&&pen.GetLastStatus()==Ok&&pen.SetStartCap(LineCapRound)==Ok&&
               pen.SetEndCap(LineCapRound)==Ok&&pen.SetLineJoin(LineJoinRound)==Ok&&
               g.DrawLines(&pen,(Point*)o.points,o.count)==Ok;
        }
        return g.Restore(state)==Ok&&ok;
    }
    Color c=objectColor(o);
    if(o.count==1) {
        SolidBrush b(c);
        REAL r=w/2.0f;
        if(b.GetLastStatus()!=Ok) return false;
        return g.FillEllipse(&b,(REAL)o.points[0].x-r,(REAL)o.points[0].y-r,w,w)==Ok;
    }
    GraphicsPath path;
    PointF tip[3];
    if(o.type==Brush || o.type==Marker) {
        if(path.AddLines((Point*)o.points,o.count)!=Ok) return false;
    } else if(o.type==Line || o.type==Arrow) {
        REAL x1=(REAL)o.points[0].x,y1=(REAL)o.points[0].y;
        REAL x2=(REAL)o.points[1].x,y2=(REAL)o.points[1].y;
        if(o.type==Arrow){
            REAL dx=x2-x1,dy=y2-y1,len=sqrtf(dx*dx+dy*dy);
            if(len<0.01f) return true;
            REAL head=fminf(len, fmaxf(10.0f,w*4.0f)),ux=dx/len,uy=dy/len;
            REAL bx=x2-ux*head,by=y2-uy*head,side=head*0.48f;
            tip[0]={x2,y2};
            tip[1]={bx-uy*side,by+ux*side};
            tip[2]={bx+uy*side,by-ux*side};
            x2=bx+ux*head*0.2f;
            y2=by+uy*head*0.2f;
        }
        if(path.AddLine(x1,y1,x2,y2)!=Ok) return false;
    } else {
        int x1=o.points[0].x,y1=o.points[0].y,x2=o.points[1].x,y2=o.points[1].y;
        REAL x=(REAL)min(x1,x2), y=(REAL)min(y1,y2);
        REAL rw=(REAL)abs(x2-x1), rh=(REAL)abs(y2-y1);
        // GDI+ rejects zero-sized rectangles/ellipses; treat them as a line.
        if(rw<=0 || rh<=0) {
            if(rw==0 && rh==0) return true;
            if(path.AddLine((REAL)x1,(REAL)y1,(REAL)x2,(REAL)y2)!=Ok) return false;
        } else if(o.type==RectangleTool) {
            if(path.AddRectangle(RectF(x,y,rw,rh))!=Ok) return false;
        } else if(path.AddEllipse(RectF(x,y,rw,rh))!=Ok) return false;
    }
    Pen pen(c,w);
    if(pen.GetLastStatus()!=Ok) return false;
    if(pen.SetStartCap(LineCapRound)!=Ok || pen.SetEndCap(o.type==Arrow?LineCapFlat:LineCapRound)!=Ok ||
       pen.SetLineJoin(o.type==RectangleTool?LineJoinMiter:LineJoinRound)!=Ok ||
       g.DrawPath(&pen,&path)!=Ok) return false;
    if(o.type==Arrow) {
        SolidBrush fill(c);
        if(fill.GetLastStatus()!=Ok || g.FillPolygon(&fill,tip,3)!=Ok) return false;
    }
    return true;
}

static bool renderGraphics(Gdiplus::Graphics& g,RECT selection,int originX,int originY,HRGN dirty=nullptr) {
    using namespace Gdiplus;
    int w=selection.right-selection.left,h=selection.bottom-selection.top;
    if(w<=0 || h<=0) return false;
    if(g.SetSmoothingMode(SmoothingModeAntiAlias)!=Ok || g.SetPixelOffsetMode(PixelOffsetModeHighQuality)!=Ok ||
       g.SetCompositingMode(CompositingModeSourceOver)!=Ok ||
       g.TranslateTransform((REAL)-originX,(REAL)-originY)!=Ok ||
       g.SetClip(RectF((REAL)selection.left,(REAL)selection.top,(REAL)w,(REAL)h),CombineModeReplace)!=Ok) return false;
    if(dirty&&g.SetClip(dirty,CombineModeIntersect)!=Ok) return false;
    for(int i=0;i<historyPosition+int(drawingNow);i++){
        Object& item=i==historyPosition?current:objects[i];
        if(item.kind==MoveTextEntry) continue;
        if(item.type==Censor&&!prepareMosaic(i,item)) return false;
        Object preview=item;
        if(textMoveNow&&i==movingTextIndex) preview.points=&movingTextOrigin;
        if(!drawStroke(g,preview,item.mosaic)) return false;
    }
    return g.GetLastStatus()==Ok;
}

inline void render(HDC dc,RECT selection,HRGN dirty=nullptr) {
    if(empty() || !dc || !startGdiplus()) return;
    Gdiplus::Graphics g(dc);
    renderGraphics(g,selection,0,0,dirty);
}

inline bool flatten(RECT selection,DWORD* dest,int stridePixels) {
    if(!dest || !startGdiplus()) return false;
    int w=selection.right-selection.left,h=selection.bottom-selection.top;
    if(w<=0 || h<=0 || stridePixels<w) return false;
    Gdiplus::Bitmap bitmap(w,h,stridePixels*4,PixelFormat32bppRGB,(BYTE*)dest);
    if(bitmap.GetLastStatus()!=Gdiplus::Ok) return false;
    Gdiplus::Graphics g(&bitmap);
    if(g.GetLastStatus()!=Gdiplus::Ok) return false;
    return renderGraphics(g,selection,selection.left,selection.top);
}

} // namespace drawing
