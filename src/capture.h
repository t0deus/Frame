#pragma once
#include <d3d11.h>
#include <dxgi1_2.h>

template<class T> struct Ref {
    T* p=nullptr;
    Ref()=default;
    Ref(const Ref&)=delete;
    Ref& operator=(const Ref&)=delete;
    void reset(){ if(p){p->Release();p=nullptr;} }
    ~Ref(){ reset(); }
    T* operator->(){return p;}
    void** out(){return reinterpret_cast<void**>(&p);}
};

struct Frame {
    int w=0,h=0;
    DWORD* data=nullptr;
    HBITMAP desktopBitmap=nullptr;
    void clear(){
        if(desktopBitmap) DeleteObject(desktopBitmap);
        else if(data) VirtualFree(data,0,MEM_RELEASE);
        desktopBitmap=nullptr;
        data=nullptr;
    }
    bool init(int width,int height,bool bitmap=false){
        clear();
        w=width; h=height;
        if(bitmap){
            BITMAPINFO info{};
            info.bmiHeader=header(w,h);
            void* pixels=nullptr;
            desktopBitmap=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
            if(desktopBitmap){data=static_cast<DWORD*>(pixels);return true;}
        }
        data=(DWORD*)VirtualAlloc(nullptr,size_t(w)*h*4,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
        return data!=nullptr;
    }
    ~Frame(){clear();}
    BITMAPINFOHEADER header(int width,int height){
        return {sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
    }
};
static Frame frame;
static RECT screen;

#ifdef TEST_BUILD
static FILE* profileFile;
static unsigned deviceCreations;
static ULONGLONG profileStart;
#define PROFILE() fprintf(profileFile,"line %d: %llu ms ",__LINE__,GetTickCount64()-profileStart)
#else
#define PROFILE() ((void)0)
#endif
#define CHECKHR(expr) do { HRESULT status_=(expr); if(FAILED(status_)) return status_; } while(0)
// Captures run on the UI thread. Keep one device for each adapter in the
// current factory, but never keep a duplication session or a desktop texture.
struct CaptureDevices {
    struct Node {
        UINT index;
        ID3D11Device* device;
        Node* next;
    };
    Ref<IDXGIFactory1> factory;
    Node* first=nullptr;

    void reset(){
        while(first){
            Node* node=first;
            first=node->next;
            node->device->Release();
            free(node);
        }
        factory.reset();
    }
    ~CaptureDevices(){ reset(); }

    HRESULT get(UINT index,IDXGIAdapter1* adapter,ID3D11Device** device){
        for(Node* node=first;node;node=node->next){
            if(node->index==index){
                CHECKHR(node->device->GetDeviceRemovedReason());
                *device=node->device;
                return S_OK;
            }
        }
        CHECKHR(D3D11CreateDevice(adapter,D3D_DRIVER_TYPE_UNKNOWN,nullptr,
            D3D11_CREATE_DEVICE_SINGLETHREADED,nullptr,0,D3D11_SDK_VERSION,device,nullptr,nullptr));
#ifdef TEST_BUILD
        ++deviceCreations;
#endif
        Node* node=(Node*)malloc(sizeof(Node));
        if(!node){
            (*device)->Release();
            *device=nullptr;
            return E_OUTOFMEMORY;
        }
        *node={index,*device,first};
        first=node;
        return S_OK;
    }
};
static CaptureDevices devices;

static HRESULT readDisplay(ID3D11Device* dev,IDXGIOutput* output,DXGI_OUTPUT_DESC desc){
    Ref<ID3D11DeviceContext> ctx;
    dev->GetImmediateContext(&ctx.p);
    Ref<IDXGIOutput1> out;
    Ref<IDXGIOutputDuplication> dup;
    CHECKHR(output->QueryInterface(__uuidof(IDXGIOutput1),out.out()));
    PROFILE(); CHECKHR(out->DuplicateOutput(dev,&dup.p));
    Ref<IDXGIResource> resource;
    DXGI_OUTDUPL_FRAME_INFO info{};
    // A pointer update can arrive before the first desktop image.
    ULONGLONG deadline=GetTickCount64()+600;
    for(;;){
        auto now=GetTickCount64();
        if(now>=deadline) return DXGI_ERROR_WAIT_TIMEOUT;
        CHECKHR(dup->AcquireNextFrame(DWORD(deadline-now),&info,&resource.p));
        if(info.LastPresentTime.QuadPart!=0) break;
        resource->Release();
        resource.p=nullptr;
        CHECKHR(dup->ReleaseFrame());
    }
    struct Lease { IDXGIOutputDuplication* d; ~Lease(){d->ReleaseFrame();} } lease{dup.p};
    PROFILE(); Ref<ID3D11Texture2D> tex,stage;
    CHECKHR(resource->QueryInterface(__uuidof(ID3D11Texture2D),tex.out()));
    D3D11_TEXTURE2D_DESC td{};
    tex->GetDesc(&td);
    td.Usage=D3D11_USAGE_STAGING;
    td.BindFlags=td.MiscFlags=0;
    td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    CHECKHR(dev->CreateTexture2D(&td,nullptr,&stage.p));
    ctx->CopyResource(stage.p,tex.p);
    screen=desc.DesktopCoordinates;
    int w=screen.right-screen.left,h=screen.bottom-screen.top;
    bool swap=desc.Rotation==DXGI_MODE_ROTATION_ROTATE90 || desc.Rotation==DXGI_MODE_ROTATION_ROTATE270;
    if(td.Width!=UINT(swap?h:w)||td.Height!=UINT(swap?w:h)) return E_FAIL;
    if(!frame.init(w,h,true)) return E_OUTOFMEMORY;
    D3D11_MAPPED_SUBRESOURCE map{};
    CHECKHR(ctx->Map(stage.p,0,D3D11_MAP_READ,0,&map));
    for(int y=0;y<(int)td.Height;y++){
        auto row=(DWORD*)((BYTE*)map.pData+y*map.RowPitch);
        switch(desc.Rotation){
        case DXGI_MODE_ROTATION_ROTATE90:
            for(int x=0;x<h;x++) frame.data[x*w+w-1-y]=row[x];
            break;
        case DXGI_MODE_ROTATION_ROTATE180:
            for(int x=0;x<w;x++) frame.data[(h-y)*w-1-x]=row[x];
            break;
        case DXGI_MODE_ROTATION_ROTATE270:
            for(int x=0;x<h;x++) frame.data[(h-1-x)*w+y]=row[x];
            break;
        default: memcpy(frame.data+y*w,row,w*4);
        }
    }
    PROFILE(); ctx->Unmap(stage.p,0);
    return S_OK;
}

static HRESULT captureMonitor(HMONITOR monitor){
    if(devices.factory.p&&!devices.factory->IsCurrent()) devices.reset();
    if(!devices.factory.p){
        CHECKHR(CreateDXGIFactory1(__uuidof(IDXGIFactory1),devices.factory.out()));
    }
    for(UINT i=0;;i++){
        Ref<IDXGIAdapter1> adapter;
        CHECKHR(devices.factory->EnumAdapters1(i,&adapter.p));
        for(UINT j=0;;j++){
            Ref<IDXGIOutput> output;
            if(FAILED(adapter->EnumOutputs(j,&output.p))) break;
            DXGI_OUTPUT_DESC desc{};
            if(FAILED(output->GetDesc(&desc))||desc.Monitor!=monitor) continue;
            ID3D11Device* device=nullptr;
            PROFILE();
            CHECKHR(devices.get(i,adapter.p,&device));
            return readDisplay(device,output.p,desc);
        }
    }
}

static bool hasImage(const Frame& image){
    for(size_t i=0;i<size_t(image.w)*image.h;i++)
        if(image.data[i]&0x00ffffff) return true;
    return false;
}

static bool captureDesktop(HMONITOR monitor){
    MONITORINFO mi{sizeof(mi)};
    if(!GetMonitorInfo(monitor,&mi)) return false;
    screen=mi.rcMonitor;
    frame.clear();
    frame.w=screen.right-screen.left;
    frame.h=screen.bottom-screen.top;
    HDC desktop=GetDC(nullptr);
    if(!desktop) return false;
    HDC target=CreateCompatibleDC(desktop);
    BITMAPINFO info{};
    info.bmiHeader=frame.header(frame.w,frame.h);
    void* bits=nullptr;
    frame.desktopBitmap=CreateDIBSection(desktop,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    frame.data=static_cast<DWORD*>(bits);
    HGDIOBJ old=target&&frame.desktopBitmap?SelectObject(target,frame.desktopBitmap):nullptr;
    bool ok=old&&BitBlt(target,0,0,frame.w,frame.h,desktop,screen.left,screen.top,SRCCOPY|CAPTUREBLT)
            &&GdiFlush();
    if(old) SelectObject(target,old);
    if(target) DeleteDC(target);
    ReleaseDC(nullptr,desktop);
    if(ok&&frame.data&&hasImage(frame)) return true;
    frame.clear();
    return false;
}

static bool fullscreenOn(HWND window,HMONITOR monitor){
    MONITORINFO mi{sizeof(mi)};
    RECT client{};
    POINT origin{};
    if(!window || window==GetShellWindow() || window==GetDesktopWindow() ||
       IsIconic(window) || !GetMonitorInfo(monitor,&mi) ||
       !GetClientRect(window,&client) || !ClientToScreen(window,&origin)) return false;
    OffsetRect(&client,origin.x,origin.y);
    return EqualRect(&client,&mi.rcMonitor);
}

static HRESULT capture(bool forceDxgi=true,HWND* fullscreen=nullptr){
    POINT pt{};
    GetCursorPos(&pt);
    HMONITOR monitor=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
    HWND active=GetForegroundWindow();
    bool exclusiveCandidate=fullscreenOn(active,monitor);
    if(fullscreen) *fullscreen=exclusiveCandidate?active:nullptr;
    // GDI can return a valid but stale desktop image behind a fullscreen game.
    if(!forceDxgi&&!exclusiveCandidate&&captureDesktop(monitor)) return S_OK;
    HRESULT hr=captureMonitor(monitor);
    if(hr==DXGI_ERROR_DEVICE_REMOVED||hr==DXGI_ERROR_DEVICE_RESET||
       hr==DXGI_ERROR_DEVICE_HUNG||hr==DXGI_ERROR_DRIVER_INTERNAL_ERROR||
       hr==DXGI_ERROR_NOT_FOUND||hr==DXGI_ERROR_ACCESS_LOST){
        devices.reset();
        hr=captureMonitor(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST));
    }
    return hr;
}
