#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include "capture.h"

static HINSTANCE instance;
static HWND host;
static LPCWSTR title=L"Frame";
static NOTIFYICONDATA tray{};
static UINT taskbar;
#ifndef min
static int min(int a,int b){return a<b?a:b;}
static int max(int a,int b){return a>b?a:b;}
#endif
#include "settings.h"
#include "output.h"

static LPCWSTR clipError(){return tr(L"Cannot access clipboard.",L"Нет доступа к буферу обмена.");}
static bool updateBalloon;
static bool newReleaseNotice(ULONGLONG version){
    wchar_t previous[32]{};
    GetPrivateProfileStringW(L"Updates",L"NotifiedVersion",L"",previous,_countof(previous),ini);
    return version>parseReleaseVersion(previous);
}
static void notifyRelease(ULONGLONG version){
    if(!newReleaseNotice(version)) return;
    wchar_t label[32];
    swprintf(label,_countof(label),L"%u.%u.%u",unsigned(version>>32),unsigned(version>>16&65535),unsigned(version&65535));
    tray.uFlags=NIF_INFO;
    tray.dwInfoFlags=NIIF_INFO|NIIF_NOSOUND;
    swprintf(tray.szInfoTitle,_countof(tray.szInfoTitle),tr(L"Frame %ls is available",L"Доступна версия Frame %ls"),label);
    wcscpy_s(tray.szInfo,tr(L"Click to open update settings.",L"Нажмите, чтобы открыть настройки обновления."));
    if(Shell_NotifyIcon(NIM_MODIFY,&tray)){
        updateBalloon=true;
        WritePrivateProfileStringW(L"Updates",L"NotifiedVersion",label,ini);
    }
}
static void done(bool file){
    if(cfg.sound) MessageBeep(MB_OK);
    if(file&&cfg.notify){
        tray.uFlags=NIF_INFO;
        tray.dwInfoFlags=NIIF_INFO|NIIF_NOSOUND;
        lstrcpyn(tray.szInfoTitle,tr(L"Open latest screenshot",L"Открыть последний снимок"),64);
        lstrcpyn(tray.szInfo,saved,256);
        if(Shell_NotifyIcon(NIM_MODIFY,&tray)) updateBalloon=false;
    }
}
#include "overlay.h"

static bool editorActive(){return overlay::wnd||overlay::busy;}

static void shoot(bool full){
    if(overlay::busy||updater) return;
    if(overlay::wnd){
        if(!full) overlay::closeEditor();
        return;
    }
    HWND fullscreen=nullptr;
    HRESULT hr=capture(cfg.forceDxgi!=0,&fullscreen);
    if(FAILED(hr)){
        wchar_t msg[180];
        swprintf(msg,180,tr(L"DXGI capture failed (0x%08X). Try again in windowed mode.",
            L"Ошибка захвата DXGI (0x%08X). Повторите попытку в оконном режиме."),unsigned(hr));
        frame.clear();error(host,msg);return;
    }
    if(full){
        bool ok=copy(host,{0,0,frame.w,frame.h});
        frame.clear();
        if(ok) done(false);else error(host,clipError());
    }else if(!overlay::show(true,fullscreen)){
        frame.clear();error(host,tr(L"Cannot display selection.",L"Не удалось показать область."));
    }
}
static void preferences(){
    if(!settings) CreateDialog(instance,MAKEINTRESOURCE(1),nullptr,dialog);
    ShowWindow(settings,SW_RESTORE);SetForegroundWindow(settings);
}
static void initIcon(){
    tray.cbSize=sizeof(tray);tray.hWnd=host;tray.uID=1;tray.uCallbackMessage=WM_APP+1;
    tray.hIcon=LoadIcon(instance,MAKEINTRESOURCE(100));
    if(!tray.hIcon) tray.hIcon=LoadIcon(nullptr,IDI_APPLICATION);
    wcscpy(tray.szTip,title);
}
static bool addIcon(){
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
    return Shell_NotifyIcon(NIM_ADD,&tray);
}
static constexpr UINT noticeCallback=WM_APP+3;
#ifdef TEST_BUILD
static bool noticeShown;
#endif
static bool startupNotice(LPCWSTR warning){
    initIcon();
    tray.uCallbackMessage=noticeCallback;
    if(wcslen(warning)>=_countof(tray.szInfo)) return false;
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP|NIF_INFO;
    tray.dwInfoFlags=NIIF_INFO|NIIF_NOSOUND;
    wcscpy_s(tray.szInfoTitle,tr(L"Frame could not start",L"Не удалось запустить Frame"));
    wcscpy_s(tray.szInfo,warning);
    if(!Shell_NotifyIcon(NIM_ADD,&tray)) return false;
    if(!SetTimer(host,1,12000,nullptr)) return false;
    // Keep the notification source alive until Explorer dismisses it or the timer expires.
    MSG msg;
    while(GetMessage(&msg,nullptr,0,0)>0) DispatchMessage(&msg);
    return true;
}
static LRESULT CALLBACK dispatch(HWND h,UINT m,WPARAM wp,LPARAM lp){
    if(tray.uCallbackMessage==noticeCallback){
        if(m==noticeCallback){
#ifdef TEST_BUILD
            if(lp==NIN_BALLOONSHOW) noticeShown=true;
#endif
            if(lp==NIN_BALLOONHIDE||lp==NIN_BALLOONTIMEOUT||lp==NIN_BALLOONUSERCLICK)
                DestroyWindow(h);
            return 0;
        }
        if(m==WM_TIMER&&wp==1){DestroyWindow(h);return 0;}
        if(m==WM_HOTKEY||m==WM_APP+2) return 0;
    }
    if(m==taskbar&&taskbar){addIcon();return 0;}
    if(updater){
        if(m==WM_TIMER&&wp==updateTimer){
            bool ready=WaitForSingleObject(updateReady,0)==WAIT_OBJECT_0;
            if(!ready&&WaitForSingleObject(updater,0)==WAIT_TIMEOUT) return 0;
            KillTimer(h,updateTimer);
            CloseHandle(updater);CloseHandle(updateReady);
            updater=updateReady=nullptr;
            if(ready){
                if(settings) DestroyWindow(settings);
                DestroyWindow(h);
            }else{
                EnableWindow(settings,TRUE);
                latestFrameVersion=0;
                checkSucceeded=false;
                showFrameUpdate();
                error(settings,tr(L"Update failed. Check your connection and folder permissions. Frame was not replaced.",
                                  L"Обновление не удалось. Проверьте подключение и права на папку. Frame не заменён."));
            }
            return 0;
        }
        if(m==WM_APP+1||m==WM_APP+2||m==WM_CLOSE||m==WM_HOTKEY) return 0;
    }
    switch(m){
    case updateResultMessage:
        checking=false;
        checkSucceeded=lp!=0;
        latestFrameVersion=wp;
        if(startupCheck&&wp) notifyRelease(wp);
        startupCheck=false;
        showFrameUpdate();
        return 0;
    case WM_APP+2:
        if(!overlay::busy){
            if(overlay::wnd) SetForegroundWindow(overlay::wnd);
            else preferences();
        }
        return 0;
    case WM_HOTKEY: shoot(wp==2);return 0;
    case WM_APP+1:
        if(lp==WM_LBUTTONUP&&!overlay::wnd) shoot(false);
        if(lp==NIN_BALLOONUSERCLICK&&updateBalloon){
            if(!editorActive()){
                preferences();
                TabCtrl_SetCurSel(GetDlgItem(settings,10),3);
                tabPage();
            }
            return 0;
        }
        if(lp==NIN_BALLOONUSERCLICK&&saved[0]){
            wchar_t args[MAX_PATH+32];
            swprintf(args,MAX_PATH+32,L"/select,\"%ls\"",saved);
            ShellExecute(h,L"open",L"explorer.exe",args,nullptr,SW_SHOW);
        }
        if(lp==WM_RBUTTONUP){
            POINT p; GetCursorPos(&p);
            HMENU menu=CreatePopupMenu();
            AppendMenu(menu,MF_STRING,1,tr(L"Settings…",L"Настройки…"));
            SetMenuDefaultItem(menu,1,FALSE);
            AppendMenu(menu,MF_SEPARATOR,0,nullptr);
            AppendMenu(menu,MF_STRING,2,tr(L"Exit",L"Выход"));
            SetForegroundWindow(h);
            int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,h,nullptr);
            DestroyMenu(menu);PostMessage(h,WM_NULL,0,0);
            if(id==1) preferences();
            if(id==2) DestroyWindow(h);
        }
        return 0;
    case WM_CLOSE:
        if(overlay::wnd||overlay::busy||settings) return 0;
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if(tray.hWnd) Shell_NotifyIcon(NIM_DELETE,&tray);
        releaseKeys();
        PostQuitMessage(0);return 0;
    }
    return DefWindowProc(h,m,wp,lp);
}

#ifdef TEST_BUILD
#include "tests.h"
#endif
int WINAPI WinMain(HINSTANCE app,HINSTANCE,char* cmd,int){
    instance=app;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_WIN95_CLASSES|ICC_LINK_CLASS};
    InitCommonControlsEx(&controls);
    GetModuleFileName(nullptr,ini,MAX_PATH);
    auto sep=wcsrchr(ini,L'\\');
    if(!sep||sep-ini>MAX_PATH-16) return 1;
    wcscpy(sep+1,L"settings.ini");
    configIO(cfg,false);
    WNDCLASS wc{};
    wc.hInstance=instance;wc.lpfnWndProc=overlay::proc;wc.lpszClassName=L"UntitlenArea";
    RegisterClass(&wc);
    wc.lpszClassName=L"UntitlenHost";wc.lpfnWndProc=dispatch;
    RegisterClass(&wc);
#ifdef TEST_BUILD
    return tests();
#endif
    const bool startup=cmd&&strcmp(cmd,"--startup")==0;
    HANDLE singleton=CreateMutex(nullptr,FALSE,L"Local\\UntitlenScreenshot.01");
    if(!singleton) return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        if(startup){CloseHandle(singleton);return 0;}
        for(int i=0;i<50;i++){
            HWND existing=FindWindow(L"UntitlenHost",title);
            if(!existing) existing=FindWindow(L"UntitlenHost",L"Untitlen Screenshot");
            if(existing){
                DWORD pid=0;
                GetWindowThreadProcessId(existing,&pid);
                AllowSetForegroundWindow(pid);
                PostMessage(existing,WM_APP+2,0,0);
                break;
            }
            Sleep(20);
        }
        CloseHandle(singleton);
        return 0;
    }
    host=CreateWindow(wc.lpszClassName,title,WS_POPUP,0,0,0,0,nullptr,nullptr,app,nullptr);
    if(!host) return 2;
    wchar_t warning[640]{};
    bool repairKeys=false;
    for(int i=0;i<2;i++) if(cfg.enabled[i]&&localConflict(cfg.keys[i])){
        cfg.enabled[i]=0;
        repairKeys=true;
    }
    if(!startupKeys(cfg,warning)){
        SetWindowText(host,L"Frame Startup Notice");
        CloseHandle(singleton);
        if(!startupNotice(warning)){
            DestroyWindow(host);
            error(nullptr,warning);
        }
        return 4;
    }
    taskbar=RegisterWindowMessage(L"TaskbarCreated");
    initIcon();
    if(!addIcon()){error(host,tr(L"Tray unavailable.",L"Недоступен системный трей."));return 3;}
    queueFrameReleaseCheck(true);
    if(!startup) repairStartupPath();
    if(repairKeys){
        preferences();
        error(settings,tr(L"A shortcut reserved for editing was disabled. Choose another one in Hotkeys.",
                          L"Сочетание редактора отключено для захвата. Выберите другое на вкладке «Горячие клавиши»."));
    }else if(!strcmp(cmd,"--settings")) preferences();
    MSG msg;
    while(GetMessage(&msg,nullptr,0,0)>0){
        if(recordKey(msg)) continue;
        if(settings&&IsDialogMessage(settings,&msg)) continue;
        TranslateMessage(&msg);DispatchMessage(&msg);
    }
    CloseHandle(singleton);
    return 0;
}
