#pragma once
#include <gdiplus.h>
#include <commdlg.h>
#include "drawing.h"

// Never draw into the frozen desktop. Allocate a crop only for annotated exports.
struct ExportPixels {
    Frame crop;
    DWORD* data=nullptr;
    int stride=0;
    explicit ExportPixels(RECT r){
        stride=frame.w;
        data=frame.data+r.top*stride+r.left;
        if(drawing::empty()) return;
        int w=r.right-r.left,h=r.bottom-r.top;
        if(!crop.init(w,h)){data=nullptr;return;}
        for(int y=0;y<h;y++) memcpy(crop.data+y*w,data+y*stride,w*4);
        stride=w;
        data=drawing::flatten(r,crop.data,w)?crop.data:nullptr;
    }
};

static HGLOBAL makeDib(RECT r){
    ExportPixels pixels(r);
    if(!pixels.data) return nullptr;
    int w=r.right-r.left,h=r.bottom-r.top;
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,sizeof(BITMAPINFOHEADER)+size_t(w)*h*4);
    if(!mem) return nullptr;
    auto head=(BITMAPINFOHEADER*)GlobalLock(mem);
    if(!head){GlobalFree(mem);return nullptr;}
    *head=frame.header(w,h);
    head->biHeight=h;
    auto dest=(DWORD*)(head+1);
    for(int y=0;y<h;y++)
        memcpy(dest+y*w,pixels.data+(h-1-y)*pixels.stride,w*4);
    GlobalUnlock(mem);
    return mem;
}
static bool copy(HWND owner, RECT r){
    HGLOBAL mem=makeDib(r);
    if(!mem) return false;
    for(int i=0;i<6;i++){
        if(OpenClipboard(owner)){
            bool ok=EmptyClipboard() && SetClipboardData(CF_DIB,mem);
            CloseClipboard();
            if(ok) return true;
            break;
        }
        Sleep(10);
    }
    GlobalFree(mem);
    return false;
}

static const wchar_t* extensions[]={L"png",L"jpg",L"bmp"};
static bool encode(const wchar_t* path,RECT r,int fmt,int quality){
    ExportPixels pixels(r);
    if(!pixels.data) return false;
    using namespace Gdiplus;
    ULONG_PTR token;
    GdiplusStartupInput input;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok) return false;
    bool ok=false;
    {
        Bitmap bitmap(r.right-r.left,r.bottom-r.top,pixels.stride*4,PixelFormat32bppRGB,
                      (BYTE*)pixels.data);
        CLSID codec={0x557cf400u+(fmt==0?6u:fmt==1?1u:0u),0x1a04,0x11d3,
            {0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        EncoderParameters params{};
        params.Count=1;
        params.Parameter[0]={EncoderQuality,1,EncoderParameterValueTypeLong,&quality};
        ok=bitmap.Save(path,&codec,fmt==1?&params:nullptr)==Ok;
    }
    GdiplusShutdown(token);
    return ok;
}

static wchar_t saved[MAX_PATH];
static int saveAs(HWND owner,RECT r){
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t path[MAX_PATH];
    wchar_t name[MAX_PATH];
    swprintf(name,MAX_PATH,L"Screenshot_%04d-%02d-%02d_%02d-%02d-%02d",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    wchar_t lastFolder[MAX_PATH];
    GetPrivateProfileString(L"Save",L"LastFolder",L"",lastFolder,MAX_PATH,ini);
    size_t length=wcslen(lastFolder);
    DWORD attrs=length&&lastFolder[length-1]==L'\\'&&length+wcslen(name)<MAX_PATH?
        GetFileAttributes(lastFolder):INVALID_FILE_ATTRIBUTES;
    if(attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_DIRECTORY))
        swprintf(path,MAX_PATH,L"%ls%ls",lastFolder,name);
    else wcscpy(path,name);
    OPENFILENAME of{sizeof(of)};
    of.hwndOwner=owner;
    of.lpstrFile=path; of.nMaxFile=MAX_PATH;
    of.lpstrFilter=L"PNG (*.png)\0*.png\0JPEG (*.jpg, *.jpeg)\0*.jpg;*.jpeg\0BMP (*.bmp)\0*.bmp\0";
    of.nFilterIndex=cfg.format+1;
    of.lpstrDefExt=extensions[cfg.format];
    of.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
    if(!GetSaveFileName(&of)) return CommDlgExtendedError()?-1:0;
    auto ext=wcsrchr(path,L'.');
    int fmt=-1;
    if(ext){
        for(int i=0;i<3;i++) if(!_wcsicmp(ext+1,extensions[i])) fmt=i;
        if(!_wcsicmp(ext,L".jpeg")) fmt=1;
    }
    if(fmt<0) return -1;
    // Replace the destination only after the entire image is written.
    wchar_t dir[MAX_PATH],temp[MAX_PATH];
    wcscpy(dir,path);
    auto slash=wcsrchr(dir,L'\\');
    if(!slash) return -1;
    slash[1]=0;
    if(!GetTempFileName(dir,L"uts",0,temp)) return -1;
    if(!encode(temp,r,fmt,cfg.quality)||!MoveFileEx(temp,path,MOVEFILE_REPLACE_EXISTING)){
        DeleteFile(temp);
        return -1;
    }
    wcscpy(saved,path);
    WritePrivateProfileString(L"Save",L"LastFolder",dir,ini);
    return 1;
}
