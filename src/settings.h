#pragma once
#include "autostart.h"
#include "update_check.h"
static HWND settings;
static HICON settingsGitHubIcon,settingsPreviewIcon;
static HICON settingsIcons[2];
static constexpr wchar_t githubProjectUrl[]=L"https://github.com/t0deus/Frame";

static void setSettingsIcons(HWND dialogWindow){
    UINT dpi=GetDpiForWindow(dialogWindow);
    const WPARAM sizes[]={ICON_SMALL,ICON_BIG};
    for(int i=0;i<_countof(sizes);i++){
        WPARAM sizeClass=sizes[i];
        int cx=GetSystemMetricsForDpi(sizeClass==ICON_SMALL?SM_CXSMICON:SM_CXICON,dpi);
        int cy=GetSystemMetricsForDpi(sizeClass==ICON_SMALL?SM_CYSMICON:SM_CYICON,dpi);
        settingsIcons[i]=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(100),IMAGE_ICON,cx,cy,0);
        if(settingsIcons[i]) SendMessageW(dialogWindow,WM_SETICON,sizeClass,(LPARAM)settingsIcons[i]);
    }
    const int size=MulDiv(16,dpi,96);
    settingsGitHubIcon=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,size,size,0);
    if(settingsGitHubIcon)
        SendDlgItemMessageW(dialogWindow,51,STM_SETICON,(WPARAM)settingsGitHubIcon,0);
    const int preview=MulDiv(128,dpi,96);
    settingsPreviewIcon=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(100),IMAGE_ICON,preview,preview,0);
    if(settingsPreviewIcon)
        SendDlgItemMessageW(dialogWindow,52,STM_SETICON,(WPARAM)settingsPreviewIcon,0);
}
static bool registered[2];
static bool autostartAtOpen,autostartStateKnown;
static wchar_t ini[MAX_PATH];
struct Config {
    int lang,notify,sound,format,quality,keys[2],enabled[2],forceDxgi;
};
static Config cfg,draft;
static bool russianUI(){return cfg.lang==1||(!cfg.lang&&PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_RUSSIAN);}
static LPCWSTR tr(LPCWSTR en,LPCWSTR ru){return russianUI()?ru:en;}
static void error(HWND h,LPCWSTR message){
    MessageBox(h,message,title,MB_ICONWARNING|MB_TOPMOST);
}
static bool configIO(Config& c,bool write){
    int* fields[]={&c.lang,&c.notify,&c.sound,&c.format,&c.quality,&c.keys[0],&c.keys[1],
                   &c.enabled[0],&c.enabled[1],&c.forceDxgi};
    LPCWSTR names[]={L"Language",L"Notify",L"Sound",L"Format",L"Quality",L"Area",L"Full",
                     L"AreaEnabled",L"FullEnabled",L"ForceDXGI"};
    int defaults[]={0,1,0,0,92,VK_SNAPSHOT,VK_SNAPSHOT|(MOD_SHIFT<<8),1,1,0};
    int limits[]={2,1,1,2,100,2047,2047,1,1,1};
    if(write){
        wchar_t folder[MAX_PATH],temp[MAX_PATH];
        wcscpy_s(folder,ini);
        wchar_t* slash=wcsrchr(folder,L'\\');
        if(!slash) return false;
        slash[1]=0;
        if(!GetTempFileName(folder,L"frm",0,temp)) return false;
        bool ok=true;
        DWORD attr=GetFileAttributes(ini);
        if(attr!=INVALID_FILE_ATTRIBUTES){
            ok=!(attr&FILE_ATTRIBUTE_READONLY)&&CopyFile(ini,temp,FALSE);
        }else if(GetLastError()!=ERROR_FILE_NOT_FOUND) ok=false;
        if(ok) for(size_t i=0;i<_countof(fields);i++){
            wchar_t num[20]; swprintf(num,20,L"%d",*fields[i]);
            if(!WritePrivateProfileString(L"Settings",names[i],num,temp)){ok=false;break;}
        }
        if(ok) WritePrivateProfileString(nullptr,nullptr,nullptr,temp);
        if(ok) ok=MoveFileEx(temp,ini,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
        if(!ok){
            SetFileAttributes(temp,FILE_ATTRIBUTE_NORMAL);
            DeleteFile(temp);
        }
        return ok;
    }
    for(size_t i=0;i<_countof(fields);i++){
        int v=GetPrivateProfileInt(L"Settings",names[i],defaults[i],ini);
        *fields[i]=v<0||v>limits[i]||(i==4&&!v)||((i==5||i==6)&&!(v&255))?defaults[i]:v;
    }
    return true;
}
static void releaseKeys(){
    for(int i=0;i<2;i++){
        if(registered[i]) UnregisterHotKey(host,i+1);
        registered[i]=false;
    }
}
static DWORD keyErrors[2];
static bool bindKeys(Config c){
    releaseKeys();
    for(int i=0;i<2;i++) if(c.enabled[i]){
        SetLastError(ERROR_SUCCESS);
        registered[i]=RegisterHotKey(host,i+1,(c.keys[i]>>8)|MOD_NOREPEAT,c.keys[i]&255);
        keyErrors[i]=registered[i]?ERROR_SUCCESS:GetLastError();
    }
    return (!c.enabled[0]||registered[0])&&(!c.enabled[1]||registered[1]);
}
static void restoreHotkeys(HWND h){
    if(!bindKeys(cfg))
        error(h,tr(L"Some previous shortcuts are now unavailable. Check Hotkeys.",
                   L"Часть прежних сочетаний теперь занята. Проверьте горячие клавиши."));
}
static bool localConflict(int key){
    int k=key&255, mods=(key>>8)&7;
    return mods==MOD_CONTROL&&wcschr(L"ACSVXYZ",k)!=nullptr;
}
static void formatKey(int v,wchar_t (&text)[140]){
        int k=v&255;
        wchar_t name[72]{};
        if(k==VK_SNAPSHOT) wcscpy(name,L"PrintScreen");
        else if(!GetKeyNameText(MapVirtualKey(k,MAPVK_VK_TO_VSC)<<16,name,72))
            swprintf(name,72,L"VK %d",k);
        swprintf(text,140,L"%ls%ls%ls%ls",v&(MOD_CONTROL<<8)?L"Ctrl + ":L"",
            v&(MOD_ALT<<8)?L"Alt + ":L"",v&(MOD_SHIFT<<8)?L"Shift + ":L"",name);
}
static bool duplicateKeys(const Config& c,wchar_t (&message)[640]){
    if(!c.enabled[0]||!c.enabled[1]||c.keys[0]!=c.keys[1]) return false;
    wchar_t key[140];
    formatKey(c.keys[0],key);
    swprintf(message,640,tr(L"%ls is assigned to both actions. Choose different shortcuts.",
        L"%ls назначено для обоих действий. Выберите разные сочетания."),key);
    return true;
}
static void keyWarning(const Config& c,bool startup,wchar_t (&message)[640]){
    wchar_t lines[2][220]{};
    for(int i=0;i<2;i++) if(c.enabled[i]&&!registered[i]){
        wchar_t key[140];
        formatKey(c.keys[i],key);
        LPCWSTR action=i?tr(L"Full screen",L"Весь экран"):tr(L"Select area",L"Выделение области");
        LPCWSTR reason=keyErrors[i]==ERROR_HOTKEY_ALREADY_REGISTERED?
            tr(L"already in use",L"уже занято"):tr(L"unavailable",L"недоступно");
        swprintf(lines[i],220,L"%ls — %ls (%ls)\n",action,key,reason);
    }
    if(startup){
        swprintf(message,640,L"%ls\n%ls%ls",
            tr(L"Could not register shortcuts",L"Не удалось зарегистрировать клавиши"),
            lines[0],lines[1]);
        message[wcslen(message)-1]=0;
        return;
    }
    swprintf(message,640,L"%ls\n\n%ls%ls\n%ls",
        tr(L"Settings were not saved.",L"Настройки не сохранены."),
        lines[0],lines[1],
        tr(L"Choose a different shortcut or free it in the other app or Windows.",
           L"Выберите другое сочетание или освободите его в другой программе или в настройках Windows."));
}
static bool startupKeys(Config c,wchar_t (&message)[640]){
    if(duplicateKeys(c,message)) return false;
    if(bindKeys(c)) return true;
    releaseKeys();
    Sleep(180);
    if(bindKeys(c)) return true;
    keyWarning(c,true,message);
    releaseKeys();
    return false;
}
static int listening=-1;
static HWND altPrintInput;
static void releaseAltPrintInput(){
    if(altPrintInput) UnregisterHotKey(altPrintInput,3);
    altPrintInput=nullptr;
}
static void keyLabels(){
    for(int i=0;i<2;i++){
        wchar_t text[140];
        formatKey(draft.keys[i],text);
        SetDlgItemText(settings,31+i*2,listening==i?tr(L"Press keys…",L"Нажмите клавиши…"):text);
    }
}
static bool editorActive();
static bool checkSucceeded;
static void showFrameUpdate(){
    if(!settings) return;
    HWND tabs=GetDlgItem(settings,10);
    LPCWSTR caption=latestFrameVersion?tr(L"Other  ● Update",L"Другое  ● Обновление"):tr(L"Other",L"Другое");
    wchar_t current[64]{};
    TCITEM tab{};
    tab.mask=TCIF_TEXT; tab.pszText=current; tab.cchTextMax=_countof(current);
    if(!TabCtrl_GetItem(tabs,3,&tab)||wcscmp(current,caption)){
        tab.pszText=const_cast<LPWSTR>(caption);
        TabCtrl_SetItem(tabs,3,&tab);
    }
    EnableWindow(GetDlgItem(settings,55),!checking&&!updater);
    SetDlgItemTextW(settings,55,updater?tr(L"Updating…",L"Обновление…"):
        checking?tr(L"Checking…",L"Проверка…"):latestFrameVersion?tr(L"Update",L"Обновить"):
        tr(L"Check for updates",L"Проверить обновления"));
    SetDlgItemTextW(settings,56,updater?tr(L"Downloading and verifying Frame…",L"Загрузка и проверка Frame…"):
        checking?tr(L"Checking GitHub for updates…",L"Проверка обновлений на GitHub…"):
        latestFrameVersion?tr(L"Updating will save settings and restart Frame.",L"При обновлении Frame сохранит настройки и перезапустится."):
        checkSucceeded?tr(L"Frame is up to date.",L"Установлена последняя версия."):
        tr(L"Could not check for updates.",L"Не удалось проверить обновления."));
    wchar_t label[96]{};
    if(latestFrameVersion)
        swprintf(label,_countof(label),tr(L"<a>New version %u.%u.%u</a>",L"<a>Новая версия %u.%u.%u</a>"),
                 unsigned((latestFrameVersion>>32)&65535),unsigned((latestFrameVersion>>16)&65535),
                 unsigned(latestFrameVersion&65535));
    SetDlgItemTextW(settings,53,label);
    ShowWindow(GetDlgItem(settings,53),
               latestFrameVersion&&TabCtrl_GetCurSel(GetDlgItem(settings,10))==3?SW_SHOW:SW_HIDE);
}
static void tabPage(){
    int idx=TabCtrl_GetCurSel(GetDlgItem(settings,10));
    for(int i=20;i<=56;i++) if(i!=53&&GetDlgItem(settings,i))
        ShowWindow(GetDlgItem(settings,i),i/10==idx+2?SW_SHOW:SW_HIDE);
    showFrameUpdate();
    releaseAltPrintInput();
    listening=-1; keyLabels();
}
static bool recordKey(MSG m){
    if(!settings||listening<0) return false;
    if(m.message!=WM_KEYDOWN&&m.message!=WM_SYSKEYDOWN&&m.message!=WM_HOTKEY&&
       !((m.message==WM_KEYUP||m.message==WM_SYSKEYUP)&&m.wParam==VK_SNAPSHOT)) return false;
    int k=(int)m.wParam;
    if(k==VK_TAB&&m.message!=WM_HOTKEY) return false;
    int mods=((GetKeyState(VK_CONTROL)&0x8000)?MOD_CONTROL:0)|
             ((GetKeyState(VK_SHIFT)&0x8000)?MOD_SHIFT:0)|
             (((GetKeyState(VK_MENU)&0x8000)||(m.lParam&(1LL<<29)))?MOD_ALT:0);
    if(m.message==WM_HOTKEY){k=HIWORD(m.lParam);mods=LOWORD(m.lParam)&7;}
    if(k==VK_CONTROL||k==VK_SHIFT||k==VK_MENU||k==VK_LWIN||k==VK_RWIN) return true;
    if(k!=VK_ESCAPE){
        HWND input=GetDlgItem(settings,31+listening*2);
        if(!mods&&k!=VK_SNAPSHOT&&(k<VK_F1||k>VK_F24)){
            error(settings,tr(L"Use Ctrl, Alt or Shift with a letter or number. F1–F24 and PrintScreen can be used alone.",L"Добавьте Ctrl, Alt или Shift к букве или цифре. F1–F24 и PrintScreen можно использовать без модификатора."));
            SetFocus(input); return true;
        }
        int candidate=k|(mods<<8);
        if(localConflict(candidate)){
            error(settings,tr(L"This shortcut is reserved for editing.",L"Это сочетание зарезервировано для редактирования."));
            SetFocus(input); return true;
        }
        draft.keys[listening]=candidate;
    }
    releaseAltPrintInput();
    listening=-1; keyLabels();
    SetFocus(GetDlgItem(settings,10));
    return true;
}
static void localize(){
    HWND h=settings;
    LPCWSTR caption=tr(L"Frame Settings",L"Настройки Frame");
    ULONGLONG version=installedFrameVersion();
    if(version){
        wchar_t number[24],windowTitle[96],versionLabel[96];
        swprintf(number,_countof(number),L"%u.%u.%u",
            unsigned((version>>32)&65535),unsigned((version>>16)&65535),unsigned(version&65535));
        swprintf(windowTitle,_countof(windowTitle),L"%ls %ls",caption,number);
        swprintf(versionLabel,_countof(versionLabel),tr(L"Current version %ls",L"Текущая версия %ls"),number);
        SetWindowTextW(h,windowTitle);
        SetDlgItemTextW(h,54,versionLabel);
    }else{
        SetWindowTextW(h,caption);
        SetDlgItemTextW(h,54,tr(L"Version unavailable",L"Версия неизвестна"));
    }
    LPCWSTR tabs[]={tr(L"General",L"Основные"),tr(L"Hotkeys",L"Горячие клавиши"),tr(L"Formats",L"Форматы"),tr(L"Other",L"Другое")};
    HWND tab=GetDlgItem(h,10);
    int sel=TabCtrl_GetCurSel(tab);
    TabCtrl_DeleteAllItems(tab);
    for(int i=0;i<_countof(tabs);i++){
        TCITEM item{}; item.mask=TCIF_TEXT; item.pszText=const_cast<LPWSTR>(tabs[i]);
        TabCtrl_InsertItem(tab,i,&item);
    }
    TabCtrl_SetCurSel(tab,max(sel,0));
    SetDlgItemText(h,20,tr(L"Interface language",L"Язык интерфейса"));
    SetDlgItemText(h,25,tr(L"Start with Windows",L"Запускать вместе с Windows"));
    SetDlgItemText(h,22,tr(L"Notify when a file is saved",L"Показывать уведомление о сохранении файла"));
    SetDlgItemText(h,23,tr(L"Play sound",L"Звук при копировании и сохранении"));
    SetDlgItemText(h,26,tr(L"Always use DXGI (for games)",L"Всегда использовать DXGI (для игр)"));
    SetDlgItemText(h,30,tr(L"Select a screen area",L"Выделить область экрана"));
    SetDlgItemText(h,32,tr(L"Copy the entire screen",L"Скопировать весь экран"));
    SetDlgItemText(h,34,tr(L"Use Ctrl, Alt or Shift with letters and digits. F1–F24 and PrintScreen work alone. Esc cancels.",
        L"Для букв и цифр добавьте Ctrl, Alt или Shift. F1–F24 и PrintScreen работают отдельно. Esc отменяет ввод."));
    SetDlgItemText(h,40,tr(L"Default file format",L"Формат файла по умолчанию"));
    SetDlgItemText(h,42,tr(L"JPEG quality",L"Качество JPEG"));
    SetDlgItemText(h,45,tr(L"Quality (1–100) applies only to JPEG files. PNG and BMP are lossless.",
        L"Качество от 1 до 100 применяется только к JPEG. PNG и BMP сохраняются без потерь."));
    SetDlgItemText(h,2,tr(L"Cancel",L"Отмена"));

    SendDlgItemMessage(h,21,CB_RESETCONTENT,0,0);
    LPCWSTR langs[]={tr(L"Use Windows language",L"Windows (системный)"),L"Русский",L"English"};
    for(auto name:langs) SendDlgItemMessage(h,21,CB_ADDSTRING,0,(LPARAM)name);
    SendDlgItemMessage(h,21,CB_SETCURSEL,cfg.lang,0);
    tabPage();
}
static INT_PTR CALLBACK dialog(HWND h,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_CTLCOLORSTATIC){
        SetBkColor((HDC)wp,GetSysColor(COLOR_WINDOW));
        return (INT_PTR)GetSysColorBrush(COLOR_WINDOW);
    }
    if(m==WM_INITDIALOG){
        settings=h; draft=cfg;
        // The tab and its page controls are siblings. Keep the background behind every page.
        SetWindowPos(GetDlgItem(h,10),HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        setSettingsIcons(h);
        autostartStateKnown=autostartRead(HKEY_CURRENT_USER,autostartAtOpen);
        CheckDlgButton(h,25,autostartStateKnown&&autostartAtOpen);
        EnableWindow(GetDlgItem(h,25),autostartStateKnown);
        if(!autostartStateKnown) error(h,tr(L"Could not read the current Windows startup setting. Startup changes are disabled.",L"Не удалось прочитать текущую настройку автозапуска Windows. Изменение автозапуска отключено."));
        LPCWSTR formats[]={L"PNG",L"JPEG (*.jpg)",L"BMP"};
        for(auto name:formats) SendDlgItemMessage(h,41,CB_ADDSTRING,0,(LPARAM)name);
        SendDlgItemMessage(h,41,CB_SETCURSEL,cfg.format,0);
        CheckDlgButton(h,22,cfg.notify); CheckDlgButton(h,23,cfg.sound);
        CheckDlgButton(h,26,cfg.forceDxgi);
        for(int i=0;i<2;i++){
            CheckDlgButton(h,30+2*i,cfg.enabled[i]);
            EnableWindow(GetDlgItem(h,31+2*i),cfg.enabled[i]);
        }
        SendDlgItemMessage(h,44,TBM_SETRANGE,TRUE,MAKELONG(1,100));
        SendDlgItemMessage(h,43,EM_SETLIMITTEXT,3,0);
        SetDlgItemInt(h,43,cfg.quality,FALSE);
        queueFrameReleaseCheck();
        localize();
        return TRUE;
    }
    if(m==WM_HSCROLL&&(HWND)lp==GetDlgItem(h,44)){
        SetDlgItemInt(h,43,SendDlgItemMessage(h,44,TBM_GETPOS,0,0),FALSE);
        return TRUE;
    }
    if(m==WM_NOTIFY){
        const auto& notification=*reinterpret_cast<NMHDR*>(lp);
        if(notification.idFrom==10&&notification.code==TCN_SELCHANGE){
            tabPage();
            return TRUE;
        }
        if((notification.idFrom==50||notification.idFrom==53)&&(notification.code==NM_CLICK||notification.code==NM_RETURN)){
            if(reinterpret_cast<INT_PTR>(ShellExecuteW(h,L"open",notification.idFrom==53?releasesUrl:githubProjectUrl,nullptr,nullptr,SW_SHOWNORMAL))<=32)
                error(h,tr(L"Could not open GitHub.",L"Не удалось открыть GitHub."));
            return TRUE;
        }
    }
    if(m==WM_CLOSE){if(!updater) DestroyWindow(h);return TRUE;}
    if(m==WM_DESTROY){releaseAltPrintInput();settings=nullptr;listening=-1;autostartStateKnown=false;return TRUE;}
    if(m==WM_NCDESTROY){
        if(settingsGitHubIcon) DestroyIcon(settingsGitHubIcon);
        settingsGitHubIcon=nullptr;
        if(settingsPreviewIcon) DestroyIcon(settingsPreviewIcon);
        settingsPreviewIcon=nullptr;
        for(auto& icon : settingsIcons){
            if(icon) DestroyIcon(icon);
            icon=nullptr;
        }
        return FALSE;
    }
    if(m!=WM_COMMAND) return FALSE;
    if(updater) return TRUE;
    int id=LOWORD(wp);
    if(id==55){
        if(checking||TabCtrl_GetCurSel(GetDlgItem(h,10))!=3) return TRUE;
        if(!latestFrameVersion){queueFrameReleaseCheck(true);showFrameUpdate();return TRUE;}
        if(editorActive()){
            error(h,tr(L"Finish the screenshot first.",L"Сначала завершите работу со снимком."));
            return TRUE;
        }
    }
    if(id==2){DestroyWindow(h);return TRUE;}
    if(id==43&&HIWORD(wp)==EN_CHANGE){
        int value=GetDlgItemInt(h,43,nullptr,FALSE);
        if(value>=1&&value<=100) SendDlgItemMessage(h,44,TBM_SETPOS,TRUE,value);
        return TRUE;
    }
    if(id==30||id==32){
        EnableWindow(GetDlgItem(h,id+1),IsDlgButtonChecked(h,id));
        return TRUE;
    }
    if(id==31||id==33){
        if(HIWORD(wp)==EN_SETFOCUS){
            listening=(id-31)/2;
            // Windows may consume Alt+PrintScreen before the edit receives a key message.
            releaseAltPrintInput();
            if(RegisterHotKey((HWND)lp,3,MOD_ALT|MOD_NOREPEAT,VK_SNAPSHOT)) altPrintInput=(HWND)lp;
            keyLabels();
        }
        if(HIWORD(wp)==EN_KILLFOCUS){releaseAltPrintInput();listening=-1;keyLabels();}
        return TRUE;
    }
    if(id!=1&&id!=55) return FALSE;
    releaseAltPrintInput();
    draft.lang=SendDlgItemMessage(h,21,CB_GETCURSEL,0,0);
    draft.format=SendDlgItemMessage(h,41,CB_GETCURSEL,0,0);
    draft.notify=IsDlgButtonChecked(h,22);draft.sound=IsDlgButtonChecked(h,23);
    draft.forceDxgi=IsDlgButtonChecked(h,26);
    draft.enabled[0]=IsDlgButtonChecked(h,30);draft.enabled[1]=IsDlgButtonChecked(h,32);
    bool autostartNow=IsDlgButtonChecked(h,25)!=0;
    draft.quality=GetDlgItemInt(h,43,nullptr,FALSE);
    if(draft.quality<1||draft.quality>100){error(h,tr(L"JPEG quality must be 1–100.",L"Качество JPG от 1 до 100."));return TRUE;}
    for(int i=0;i<2;i++) if(draft.enabled[i]&&localConflict(draft.keys[i])){
        error(h,tr(L"Choose another shortcut. This one is reserved for editing.",L"Выберите другое сочетание. Это занято редактором."));
        return TRUE;
    }
    wchar_t warning[640]{};
    if(duplicateKeys(draft,warning)){error(h,warning);return TRUE;}
    if(!bindKeys(draft)){
        keyWarning(draft,false,warning);
        restoreHotkeys(h);
        error(h,warning);
        return TRUE;
    }
    bool autostartChanged=autostartStateKnown&&(autostartNow!=autostartAtOpen);
    wchar_t previous[MAX_PATH+3]{},expected[MAX_PATH+3]{};
    HKEY migrationKey=nullptr;
    if(autostartChanged&&!autostartWrite(HKEY_CURRENT_USER,autostartNow)){
        bool canMove=autostartNow&&startupCommand(expected)&&
            RegOpenKeyExW(HKEY_CURRENT_USER,runKey,0,KEY_QUERY_VALUE|KEY_SET_VALUE,&migrationKey)==ERROR_SUCCESS&&
            previousFrameCommand(migrationKey,previous)&&_wcsicmp(previous,expected)!=0;
        if(canMove){
            wchar_t question[2*MAX_PATH+180];
            swprintf(question,_countof(question),tr(
                L"Windows starts %ls.\n\nReplace this entry with %ls?",
                L"Сейчас Windows запускает %ls.\n\nЗаменить этот путь на %ls?"),previous,expected);
            if(MessageBox(h,question,title,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES){
                RegCloseKey(migrationKey);
                restoreHotkeys(h);
                return TRUE;
            }
        }
        if(!canMove||!replaceStartupCommand(migrationKey,previous,expected)){
            if(migrationKey) RegCloseKey(migrationKey);
            restoreHotkeys(h);
            error(h,tr(L"Could not update the Windows startup entry.",L"Не удалось изменить запись автозапуска Windows."));
            return TRUE;
        }
    }
    if(!configIO(draft,true)){
        bool startupRestored=migrationKey?replaceStartupCommand(migrationKey,expected,previous):
            !autostartChanged||autostartWrite(HKEY_CURRENT_USER,autostartAtOpen);
        if(migrationKey) RegCloseKey(migrationKey);
        restoreHotkeys(h);
        error(h,startupRestored?
            tr(L"Cannot write settings.ini beside the EXE. The previous settings were kept.",L"Не удалось записать settings.ini рядом с EXE. Прежние настройки сохранены."):
            tr(L"Cannot write settings.ini, and the Windows startup setting could not be restored. Check Settings before continuing.",L"Не удалось записать settings.ini и восстановить прежнюю настройку автозапуска Windows. Проверьте настройки перед продолжением."));
        return TRUE;
    }
    if(migrationKey) RegCloseKey(migrationKey);
    if(cfg.forceDxgi&&!draft.forceDxgi) devices.reset();
    cfg=draft;
    if(id==55){
        if(editorActive()||!startUpdate(latestFrameVersion,russianUI())){
            error(h,tr(L"Could not start the update.",L"Не удалось запустить обновление."));
            return TRUE;
        }
        showFrameUpdate();
        EnableWindow(h,FALSE);
        return TRUE;
    }
    DestroyWindow(h);
    return TRUE;
}
