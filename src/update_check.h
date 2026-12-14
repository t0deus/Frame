#pragma once
#include <winhttp.h>
#include <winver.h>

static constexpr UINT updateResultMessage=WM_APP+4;
static ULONGLONG latestFrameVersion,lastUpdateCheck;
static bool updateCheckStarted;
static constexpr wchar_t releasesUrl[]=L"https://github.com/t0deus/Frame-screenshot/releases/latest";

static ULONGLONG parseReleaseVersion(const wchar_t* tag){
    if(*tag==L'v') ++tag;
    ULONGLONG version=0;
    for(int part=0;part<3;part++){
        unsigned value=0;
        if(*tag<L'0'||*tag>L'9') return 0;
        do {
            value=value*10+(*tag++-L'0');
            if(value>65535) return 0;
        }while(*tag>=L'0'&&*tag<=L'9');
        version=(version<<16)|value;
        if(part<2&&*tag++!=L'.') return 0;
    }
    return *tag?0:version;
}

static ULONGLONG installedFrameVersion(){
    wchar_t path[MAX_PATH];
    DWORD length=GetModuleFileNameW(nullptr,path,_countof(path));
    if(!length||length>=_countof(path)) return 0;
    DWORD unused=0,size=GetFileVersionInfoSizeW(path,&unused);
    auto data=size?(BYTE*)HeapAlloc(GetProcessHeap(),0,size):nullptr;
    if(!data) return 0;
    void* root=nullptr;
    UINT rootSize=0;
    ULONGLONG version=0;
    if(GetFileVersionInfoW(path,0,size,data)&&VerQueryValueW(data,L"\\",&root,&rootSize)&&
       rootSize>=sizeof(VS_FIXEDFILEINFO)){
        auto info=static_cast<const VS_FIXEDFILEINFO*>(root);
        version=(ULONGLONG(info->dwFileVersionMS)<<16)|HIWORD(info->dwFileVersionLS);
    }
    HeapFree(GetProcessHeap(),0,data);
    return version;
}

static DWORD WINAPI checkFrameRelease(void* recipient){
    ULONGLONG version=0;
    HINTERNET session=WinHttpOpen(L"Frame release check",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                 WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(session){
        WinHttpSetTimeouts(session,3000,3000,3000,4000);
        HINTERNET connection=WinHttpConnect(session,L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
        if(connection){
            HINTERNET request=WinHttpOpenRequest(connection,L"GET",L"/t0deus/Frame-screenshot/releases/latest",
                                                 nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                 WINHTTP_FLAG_SECURE);
            if(request){
                DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
                wchar_t location[256];
                DWORD size=sizeof(location);
                if(WinHttpSetOption(request,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled))&&
                   WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)&&
                   WinHttpReceiveResponse(request,nullptr)&&
                   WinHttpQueryHeaders(request,WINHTTP_QUERY_LOCATION,WINHTTP_HEADER_NAME_BY_INDEX,
                                       location,&size,WINHTTP_NO_HEADER_INDEX)){
                    constexpr wchar_t prefix[]=L"https://github.com/t0deus/Frame-screenshot/releases/tag/";
                    if(wcsncmp(location,prefix,_countof(prefix)-1)==0)
                        version=parseReleaseVersion(location+_countof(prefix)-1);
                }
                WinHttpCloseHandle(request);
            }
            WinHttpCloseHandle(connection);
        }
        WinHttpCloseHandle(session);
    }
    ULONGLONG installed=installedFrameVersion();
    PostMessageW(static_cast<HWND>(recipient),updateResultMessage,(WPARAM)(installed&&version>installed?version:0),0);
    return 0;
}

static void queueFrameReleaseCheck(){
    ULONGLONG now=GetTickCount64();
    if(updateCheckStarted&&now-lastUpdateCheck<5*60*1000) return;
    HANDLE thread=CreateThread(nullptr,0,checkFrameRelease,host,0,nullptr);
    if(thread){
        CloseHandle(thread);
        lastUpdateCheck=now;
        updateCheckStarted=true;
    }
}
