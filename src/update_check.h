#pragma once
#include <winhttp.h>
#include <winver.h>

static constexpr UINT updateResultMessage=WM_APP+4;
static ULONGLONG latestFrameVersion,lastUpdateCheck;
static bool updateCheckStarted;
static bool checking;
static HANDLE updater,updateReady;
static constexpr UINT_PTR updateTimer=73;
static constexpr wchar_t releasesUrl[]=L"https://github.com/t0deus/Frame/releases/latest";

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
            HINTERNET request=WinHttpOpenRequest(connection,L"GET",L"/t0deus/Frame/releases/latest",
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
                    constexpr wchar_t prefix[]=L"https://github.com/t0deus/Frame/releases/tag/";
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
    PostMessageW(static_cast<HWND>(recipient),updateResultMessage,(WPARAM)(installed&&version>installed?version:0),installed&&version);
    return 0;
}

static void queueFrameReleaseCheck(bool force=false){
    ULONGLONG now=GetTickCount64();
    if(checking||updater||(!force&&updateCheckStarted&&now-lastUpdateCheck<5*60*1000)) return;
    HANDLE thread=CreateThread(nullptr,0,checkFrameRelease,host,0,nullptr);
    if(thread){
        CloseHandle(thread);
        lastUpdateCheck=now;
        updateCheckStarted=true;
        checking=true;
    }
}

// Pass only numbers to PowerShell. The executable path comes from the running process.
static bool startUpdate(ULONGLONG version,bool russian){
    auto installed=installedFrameVersion();
    if(updater||!installed||version<=installed) return false;
    wchar_t system[MAX_PATH],shell[MAX_PATH],eventName[80],command[6000];
    UINT len=GetSystemDirectoryW(system,MAX_PATH);
    if(!len||len>MAX_PATH-55) return false;
    swprintf(shell,MAX_PATH,L"%ls\\WindowsPowerShell\\v1.0\\powershell.exe",system);
    DWORD pid=GetCurrentProcessId();
    swprintf(eventName,80,L"Local\\FrameReady-%lu",pid);
    updateReady=CreateEventW(nullptr,TRUE,FALSE,eventName);
    if(!updateReady) return false;
    if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(updateReady);updateReady=nullptr;return false;}
    int n=swprintf(command,_countof(command),
        L"powershell.exe -NoLogo -NoProfile -NonInteractive -Command $id=%lu;$version='%u.%u.%u';$ru=%d;"
        LR"PS(
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$proc=Get-Process -Id $id
$exe=$proc.Path
$ready=[Threading.EventWaitHandle]::OpenExisting('Local\FrameReady-'+$id)
$tmp=$exe+'.'+[guid]::NewGuid().ToString('N')+'.exe'
$bak=$tmp+'.bak'
$swapped=$false
try {
  [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
  $release=Invoke-RestMethod 'https://api.github.com/repos/t0deus/Frame/releases/latest' -TimeoutSec 15 -UseBasicParsing
  $asset=@($release.assets | Where-Object { $_.name -ceq 'Frame.exe' })
  if($release.tag_name -cne ('v'+$version) -or $asset.Count -ne 1 -or $asset[0].digest -notmatch '^sha256:[0-9a-f]{64}$' -or $asset[0].size -gt 16777216){throw 'release'}
  $url='https://github.com/t0deus/Frame/releases/download/v'+$version+'/Frame.exe'
  Invoke-WebRequest $url -UseBasicParsing -TimeoutSec 45 -OutFile $tmp
  $sha=[Security.Cryptography.SHA256]::Create()
  try {
    $hash='sha256:'+[BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($tmp))).Replace('-','')
  } finally {$sha.Dispose()}
  if($hash -ne $asset[0].digest -or [Diagnostics.FileVersionInfo]::GetVersionInfo($tmp).FileVersion -ne $version){throw 'verification'}
  [void]$ready.Set()
  if(!$proc.WaitForExit(15000)){throw 'busy'}
  try {
    [IO.File]::Replace($tmp,$exe,$bak)
    $swapped=$true
    $new=[Diagnostics.Process]::Start($exe,'--startup')
    if($new.WaitForExit(1800) -and $new.ExitCode -ne 0){throw 'launch'}
  } catch {
    if($swapped){[IO.File]::Replace($bak,$exe,$tmp)}
    [void][Diagnostics.Process]::Start($exe,'--startup')
    Add-Type -AssemblyName System.Windows.Forms
    $msg=if($ru){'Не удалось установить обновление. Запущена предыдущая версия.'}else{'Update failed. The previous version was restarted.'}
    [void][Windows.Forms.MessageBox]::Show($msg,'Frame')
    exit 1
  }
  [IO.File]::Delete($bak)
} finally {
  [IO.File]::Delete($tmp)
}
)PS",pid,unsigned(version>>32),unsigned((version>>16)&65535),unsigned(version&65535),int(russian));
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if(n>0&&SetTimer(host,updateTimer,150,nullptr)&&
       CreateProcessW(shell,command,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,system,&si,&pi)){
        CloseHandle(pi.hThread);
        updater=pi.hProcess;
        return true;
    }
    KillTimer(host,updateTimer);
    CloseHandle(updateReady);updateReady=nullptr;
    return false;
}
