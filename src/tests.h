#pragma once
static int tests(){
    FILE* f=fopen("checks.txt","w");
    if(!f) return 99;
    int failures=0;
    // Synthetic input starts with no modifiers held in this test thread.
    BYTE initialKeys[256]{};
    SetKeyboardState(initialKeys);
    auto check=[&](bool pass,const char* name){
        fprintf(f,"%s %s\n",pass?"PASS":"FAIL",name);fflush(f);
        if(!pass) ++failures;
    };
    // Exercise the value operations on a private volatile key, never on Windows Run.
    wchar_t testPath[128],command[MAX_PATH+3]{};
    swprintf(testPath,128,L"Software\\UntitlenTest-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
    HKEY testKey{};
    DWORD disposition=0;
    LONG created=RegCreateKeyExW(HKEY_CURRENT_USER,testPath,0,nullptr,REG_OPTION_VOLATILE,
                              KEY_QUERY_VALUE|KEY_SET_VALUE,nullptr,&testKey,&disposition);
    check(created==ERROR_SUCCESS&&disposition==REG_CREATED_NEW_KEY,"Temporary test key");
    if(created==ERROR_SUCCESS&&disposition==REG_CREATED_NEW_KEY){
        check(autostartPath(command)&&command[0]=='"'&&command[wcslen(command)-1]=='"',"Startup path quoted");
        check(updateRunEntry(testKey,command,true)&&inspectRunEntry(testKey,command)==RunEntry::Current,"Enable startup");
        check(!updateRunEntry(testKey,L"other",false)&&!updateRunEntry(testKey,L"other",true)&&
            inspectRunEntry(testKey,command)==RunEntry::Current,"Protect other startup paths");
        check(updateRunEntry(testKey,command,false)&&inspectRunEntry(testKey,command)==RunEntry::Absent,"Disable startup");
        const wchar_t legacyPath[]=L"\"C:\\Frame test\\Untitlen.exe\"";
        check(RegSetValueExW(testKey,legacyRunName,0,REG_SZ,(const BYTE*)legacyPath,sizeof(legacyPath))==ERROR_SUCCESS&&
              inspectLegacyRunEntry(testKey,L"\"C:\\Frame test\\Frame.exe\"")==RunEntry::Current&&
              inspectLegacyRunEntry(testKey,L"\"C:\\Other\\Frame.exe\"")==RunEntry::Other,
              "Recognize legacy autostart only in the same folder");
        const wchar_t oldPath[]=L"\"C:\\Frame old\\Frame.exe\"";
        wchar_t previous[MAX_PATH+3]{};
        check(updateRunEntry(testKey,oldPath,true)&&previousFrameCommand(testKey,previous)&&
              !replaceStartupCommand(testKey,L"stale",command)&&replaceStartupCommand(testKey,previous,command)&&
              replaceStartupCommand(testKey,command,previous)&&inspectRunEntry(testKey,oldPath)==RunEntry::Current,
              "Migrate startup path and restore it on rollback");
        check(updateRunEntry(testKey,oldPath,false)&&updateRunEntry(testKey,L"other",true)&&
              !previousFrameCommand(testKey,previous),"Do not migrate unrelated commands");
        RegCloseKey(testKey);
        check(RegDeleteKeyW(HKEY_CURRENT_USER,testPath)==ERROR_SUCCESS,"Clean up temporary test key");
    }else if(testKey) RegCloseKey(testKey);
    host=CreateWindow(L"UntitlenHost",title,WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    check(localConflict('C'|(MOD_CONTROL<<8))&&localConflict('Y'|(MOD_CONTROL<<8))&&
          !localConflict(VK_SNAPSHOT)&&!localConflict('C'|((MOD_CONTROL|MOD_SHIFT)<<8)),
          "Reserve local editor shortcuts");
    wchar_t originalIni[MAX_PATH],testIni[MAX_PATH];
    wcscpy(originalIni,ini);
    if(GetTempFileName(L".",L"ini",0,testIni)){
        GetFullPathName(testIni,MAX_PATH,ini,nullptr);
        WritePrivateProfileString(L"Custom",L"Keep",L"42",ini);
        auto release=parseReleaseVersion(L"1.2.3");
        check(newReleaseNotice(release),"First notice for release");
        WritePrivateProfileStringW(L"Updates",L"NotifiedVersion",L"1.2.3",ini);
        check(!newReleaseNotice(release)&&newReleaseNotice(release+1),"Notify once per release");
        Config sample=cfg,readBack{};
        sample.forceDxgi=1;
        sample.quality=73;
        bool ok=configIO(sample,true)&&configIO(readBack,false);
        check(ok&&readBack.forceDxgi==1&&readBack.quality==73&&GetPrivateProfileInt(L"Custom",L"Keep",0,ini)==42,
              "Atomic settings preserve extra entries");
        SetFileAttributes(ini,FILE_ATTRIBUTE_READONLY);
        sample.quality=33;
        check(!configIO(sample,true)&&GetPrivateProfileInt(L"Settings",L"Quality",0,ini)==73,
              "Read-only settings stay intact");
        SetFileAttributes(ini,FILE_ATTRIBUTE_NORMAL);
        DeleteFile(ini);
        wcscpy(ini,originalIni);
    }else check(false,"Temporary settings file");
    Config shortcuts=cfg;
    if(GetEnvironmentVariable(L"UNTITLEN_TEST_ALT_KEYS",nullptr,0)){
        shortcuts.keys[0]=VK_F21|((MOD_CONTROL|MOD_SHIFT)<<8);
        shortcuts.keys[1]=VK_F22|((MOD_CONTROL|MOD_SHIFT)<<8);
    }
    wchar_t warning[640]{};
    if(GetEnvironmentVariable(L"FRAME_TEST_BUSY_PRINTSCREEN",nullptr,0)){
        check(!startupKeys(cfg,warning)&&wcsstr(warning,L"PrintScreen")&&
              keyErrors[0]==ERROR_HOTKEY_ALREADY_REGISTERED,"External PrintScreen conflict");
        releaseKeys();
        if(GetEnvironmentVariable(L"FRAME_TEST_NOTICE",nullptr,0)){
            bool sent=startupNotice(warning);
            check(sent,"Windows accepted notification");
            check(noticeShown,"Windows reported notification visible");
            check(!IsWindow(host),"Notification window closed");
            fclose(f);
            return failures;
        }
    }
    Config same=shortcuts;
    same.keys[1]=same.keys[0];
    check(!startupKeys(same,warning)&&duplicateKeys(same,warning),"Reject duplicate shortcut");
    same.enabled[1]=0;
    check(!duplicateKeys(same,warning),"Ignore disabled duplicate");
    auto reserve=[&](int i){
        return RegisterHotKey(nullptr,100+i,shortcuts.keys[i]>>8,shortcuts.keys[i]&255);
    };
    for(int mask=1;mask<=3;mask++){
        for(int i=0;i<2;i++) if(mask&(1<<i)) check(reserve(i),"Reserve shortcut");
        int language=cfg.lang;
        cfg.lang=2;
        check(!bindKeys(shortcuts),"Reject occupied settings");
        keyWarning(shortcuts,false,warning);
        check(wcsstr(warning,L"not saved")&&wcsstr(warning,L"already in use")&&
              !!wcsstr(warning,L"Select area")==!!(mask&1)&&
              !!wcsstr(warning,L"Full screen")==!!(mask&2),"Warning lists only conflicting actions");
        cfg.lang=1;
        check(!startupKeys(shortcuts,warning),"Reject startup on conflict");
        check(wcsstr(warning,L"уже занято")!=nullptr,"Russian conflict warning");
        check(wcslen(warning)<_countof(tray.szInfo)&&
              !!wcsstr(warning,L"Выделение области")==!!(mask&1)&&
              !!wcsstr(warning,L"Весь экран")==!!(mask&2),"Compact Windows notification");
        cfg.lang=language;
        check(!registered[0]&&!registered[1],"Release partial registration");
        for(int i=0;i<2;i++){
            if(!(mask&(1<<i))) check(reserve(i),"Other shortcut still free");
            else {
                wchar_t key[140];
                formatKey(shortcuts.keys[i],key);
                check(wcsstr(warning,key)!=nullptr,"Warning names unavailable shortcut");
            }
            UnregisterHotKey(nullptr,100+i);
        }
    }
    Config one=shortcuts;
    one.enabled[0]=0;
    check(reserve(0)&&startupKeys(one,warning)&&!registered[0]&&registered[1],"Ignore disabled shortcut");
    UnregisterHotKey(nullptr,100);
    bool bound=startupKeys(shortcuts,warning);
    DWORD why=GetLastError();
    fprintf(f,"keys %d %d bound %d %d error %lu\n",shortcuts.keys[0],shortcuts.keys[1],registered[0],registered[1],why);
    check(bound,"Hotkeys");
    taskbar=RegisterWindowMessage(L"TaskbarCreated");
    SendMessage(host,WM_APP+2,0,0);
    check(!checking,"Settings do not start a release check");
    HWND first=settings;
    SendMessage(host,WM_APP+2,0,0);
    check(first&&first==settings,"Repeat activation reuses settings");
    if(settings) DestroyWindow(settings);
    HWND h=CreateDialog(instance,MAKEINTRESOURCE(1),nullptr,dialog);
    check(h&&TabCtrl_GetItemCount(GetDlgItem(h,10))==4&&GetDlgItemInt(h,43,nullptr,FALSE)==cfg.quality,"Settings");
    if(h){
        check(SendMessage(h,WM_GETICON,ICON_SMALL,0)&&SendMessage(h,WM_GETICON,ICON_BIG,0),
              "Frame icon installed on settings dialog");
        HWND tab=GetDlgItem(h,10),github=GetDlgItem(h,50),githubIcon=GetDlgItem(h,51);
        for(int i=0;i<2;i++){
            HWND input=GetDlgItem(h,31+i*2);
            int prior=draft.keys[i];
            SendMessage(h,WM_COMMAND,MAKEWPARAM(31+i*2,EN_SETFOCUS),(LPARAM)input);
            MSG key{input,WM_HOTKEY,3,MAKELPARAM(MOD_ALT,VK_SNAPSHOT)};
            if(i){key.message=WM_SYSKEYUP;key.wParam=VK_SNAPSHOT;key.lParam=1LL<<29;}
            check(recordKey(key)&&draft.keys[i]==(VK_SNAPSHOT|(MOD_ALT<<8))&&!altPrintInput,
                  "Record Alt + PrintScreen and release temporary binding");
            draft.keys[i]=prior;
        }
        keyLabels();
        check(!(GetWindowLongPtr(GetDlgItem(h,55),GWL_STYLE)&WS_VISIBLE),"Update button hidden on General");
        check(!startUpdate(installedFrameVersion(),false),"Reject same version before starting installer");
        SendMessage(host,updateResultMessage,installedFrameVersion()+1,1);
        wchar_t tabName[64]{};
        TCITEM other{};other.mask=TCIF_TEXT;other.pszText=tabName;other.cchTextMax=64;
        TabCtrl_GetItem(tab,3,&other);
        check(wcsstr(tabName,L"●")&&!updater,"Update badge without automatic installation");
        check(github&&githubIcon&&!(GetWindowLongPtr(github,GWL_STYLE)&WS_VISIBLE)&&
              !(GetWindowLongPtr(githubIcon,GWL_STYLE)&WS_VISIBLE),"GitHub link and icon hidden on General tab");
        TabCtrl_SetCurSel(tab,3);
        NMHDR changed{tab,10,TCN_SELCHANGE};
        SendMessage(h,WM_NOTIFY,10,(LPARAM)&changed);
        check((GetWindowLongPtr(GetDlgItem(h,55),GWL_STYLE)&WS_VISIBLE)&&
              IsWindowEnabled(GetDlgItem(h,55))&&!updater,"Manual update available on Other");
        auto otherPageIntact=[&](){
            for(int id=50;id<=56;id++){
                HWND control=GetDlgItem(h,id);
                if(id!=53&&!(GetWindowLongPtr(control,GWL_STYLE)&WS_VISIBLE)) return false;
                for(HWND sibling=GetWindow(tab,GW_HWNDNEXT);sibling;sibling=GetWindow(sibling,GW_HWNDNEXT))
                    if(sibling==control) return false;
            }
            return true;
        };
        check(otherPageIntact()&&(GetWindowLongPtr(GetDlgItem(h,53),GWL_STYLE)&WS_VISIBLE),
              "Available version and controls above tab background");
        SendMessage(host,updateResultMessage,0,1);
        check(otherPageIntact()&&!(GetWindowLongPtr(GetDlgItem(h,53),GWL_STYLE)&WS_VISIBLE),
              "Current version keeps all Other controls above tab background");
        checking=true;
        showFrameUpdate();
        check(otherPageIntact()&&!IsWindowEnabled(GetDlgItem(h,55))&&GetWindowTextLengthW(GetDlgItem(h,56))>0,
              "Manual check keeps Other page and progress text visible");
        SendMessage(host,updateResultMessage,0,0);
        check(otherPageIntact()&&IsWindowEnabled(GetDlgItem(h,55))&&GetWindowTextLengthW(GetDlgItem(h,56))>0,
              "Failed check allows retry without hiding controls");
        SendMessage(host,updateResultMessage,0,1);
        TabCtrl_GetItem(tab,3,&other);
        check(!wcsstr(tabName,L"●")&&!updater,"Clear badge when current");
        RECT linkRect{},iconRect{};
        LITEM link{};
        link.mask=LIF_ITEMINDEX|LIF_STATE;
        link.stateMask=LIS_ENABLED;
        check((GetWindowLongPtr(github,GWL_STYLE)&(WS_VISIBLE|WS_TABSTOP))==(WS_VISIBLE|WS_TABSTOP)&&
              (GetWindowLongPtr(githubIcon,GWL_STYLE)&WS_VISIBLE)&&
              !(GetWindowLongPtr(GetDlgItem(h,25),GWL_STYLE)&WS_VISIBLE)&&
              SendMessage(github,LM_GETITEM,0,(LPARAM)&link)&&(link.state&LIS_ENABLED)&&
              SendMessage(githubIcon,STM_GETICON,0,0)&&
              GetWindowRect(github, &linkRect)&&GetWindowRect(githubIcon, &iconRect)&&
              iconRect.right<=linkRect.left,"Other tab shows an enabled GitHub hyperlink beside its icon");
        TabCtrl_SetCurSel(tab,0);
        SendMessage(h,WM_NOTIFY,10,(LPARAM)&changed);
        RECT prev{},next{};
        bool ordered=true;
        int items[]={25,22,23,26,21};
        for(int id:items){
            if(!GetWindowRect(GetDlgItem(h,id),&next)||next.top<prev.bottom) ordered=false;
            prev=next;
        }
        check(ordered,"Startup checkbox first, no overlap");
        check(SendDlgItemMessage(h,44,TBM_GETPOS,0,0)==cfg.quality,"Initial quality");
        SetDlgItemInt(h,43,67,FALSE);
        check(SendDlgItemMessage(h,44,TBM_GETPOS,0,0)==67,"Numeric quality");
        SendDlgItemMessage(h,44,TBM_SETPOS,TRUE,100);
        SendMessage(h,WM_HSCROLL,TB_ENDTRACK,(LPARAM)GetDlgItem(h,44));
        check(GetDlgItemInt(h,43,nullptr,FALSE)==100,"Slider quality");
        SendDlgItemMessage(h,30,BM_CLICK,0,0);
        check(!IsWindowEnabled(GetDlgItem(h,31)),"Disable shortcut field");
        SendMessage(h,WM_COMMAND,IDCANCEL,0);
        check(cfg.enabled[0]&&cfg.quality==shortcuts.quality,"Cancel changes");
    }
    frame.init(800,600);
    for(int i=0;i<800*600;i++) frame.data[i]=0xff000000u|(i%800)<<8|(i/800);
    using namespace overlay;
    dpi=96;
    RECT work={-1920,0,0,1040};
    RECT anchors[]={{-1920,0,-1896,26},{-24,1014,0,1040},{-820,580,-796,606}};
    for(RECT anchorRect:anchors){
        RECT popup=paletteBounds(anchorRect,work,180,124);
        RECT intersect;
        check(popup.left>=work.left&&popup.right<=work.right&&popup.top>=work.top&&
              popup.bottom<=work.bottom&&!IntersectRect(&intersect,&popup,&anchorRect)&&
              popup.right-popup.left==180&&popup.bottom-popup.top==124&&
              min(abs(popup.top-anchorRect.bottom),abs(popup.bottom-anchorRect.top))<20,
              "Palette fits near button");
    }
    anchor={780,570};drag=Fresh;update({721,489});
    check(sel.left==721&&sel.top==489&&sel.right==780&&sel.bottom==570,"Reverse drag");
    check(bar.right<=800&&bar.bottom<sel.top,"Toolbar");
    initial=sel;drag=Move;anchor={740,510};update({0,0});
    check(!sel.top&&!sel.left&&sel.right==59&&sel.bottom==81,"Move");
    initial=sel;drag=Bottom|Right;update({320,160});
    check(sel.right==320&&sel.bottom==160,"Resize");
    RECT crop={11,9,318,153};
    for(int i=0;i<3;i++){
        wchar_t name[50];swprintf(name,50,L"sample.%ls",extensions[i]);
        check(encode(name,crop,i,92),"Encoder");
    }
    HGLOBAL dib=makeDib(crop);
    auto hdr=(BITMAPINFOHEADER*)GlobalLock(dib);
    check(hdr&&hdr->biWidth==307&&hdr->biHeight==144&&
        ((DWORD*)(hdr+1))[0]==frame.data[152*800+11],"Clipboard DIB");
    GlobalUnlock(dib); GlobalFree(dib);
    screen={0,0,800,600};
    check(show(false),"Overlay window");
    if(wnd){
        HMONITOR target=MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof(mi)};
        RECT original{};
        GetWindowRect(wnd,&original);
        GetMonitorInfo(target,&mi);
        RECT r=mi.rcMonitor;
        SetWindowPos(wnd,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE|SWP_NOZORDER);
        check(fullscreenOn(wnd,target),"Fullscreen capture uses monitor bounds");
        SetWindowPos(wnd,nullptr,original.left,original.top,original.right-original.left,original.bottom-original.top,SWP_NOACTIVATE|SWP_NOZORDER);
        check(!fullscreenOn(nullptr,target),"No foreground window");
    }
    if(wnd){
        sel={100,100,500,400}; layout();
        HDC dc=GetDC(wnd);
        draw(dc);
        check(GetPixel(buffer,200,200)==RGB(0,200,200),"Selection pixels");
        check(GetGValue(GetPixel(buffer,200,25))<150,"Dimmed exterior");
        check(IsRectEmpty(&actions[9]),"Ellipse only in submenu");
        for(int i=0;i<15;i++){
            if(i==9) continue;
            RECT r=actions[i];
            check(button({(r.left+r.right)/2,(r.top+r.bottom)/2})==i,"Toolbar action");
        }
        // Export only the toolbar drawn on the synthetic test image.
        int w=bar.right-bar.left,hgt=bar.bottom-bar.top;
        for(int y=0;y<hgt;y++) for(int x=0;x<w;x++){
            auto c=GetPixel(buffer,bar.left+x,bar.top+y);
            frame.data[y*frame.w+x]=RGB(GetBValue(c),GetGValue(c),GetRValue(c));
        }
        check(encode(L"toolbar.png",{0,0,w,hgt},0,100),"Toolbar preview");
        for(int i=0;i<3;i++){
            RECT a=actions[i];
            SendMessage(wnd,WM_MOUSEMOVE,0,MAKELPARAM((a.left+a.right)/2,(a.top+a.bottom)/2));
            draw(dc);
            check(hover==i,"Hover action");
            check(!tipReady,"Tooltip waits");
            if(i==0){
                ULONGLONG start=GetTickCount64();
                MSG timer{};
                while(!tipReady&&GetTickCount64()-start<1500){
                    if(PeekMessage(&timer,wnd,WM_TIMER,WM_TIMER,PM_REMOVE)) DispatchMessage(&timer);
                    else Sleep(5);
                }
                auto elapsed=GetTickCount64()-start;
                fprintf(f,"Tooltip delay %llu ms\n",elapsed);
                check(tipReady&&elapsed>=650&&elapsed<950,"Tooltip near 700 ms");
            }else SendMessage(wnd,WM_TIMER,tipTimer,0);
            check(tipReady,"Tooltip after timer");
            POINT inside={a.left+1,a.top+1};
            SendMessage(wnd,WM_MOUSEMOVE,0,MAKELPARAM(inside.x,inside.y));
            check(tipReady,"Tooltip timer survives movement inside button");
            if(i==1){
                int width=px(220),height=px(85);
                int left=max(0,min(frame.w-width,(a.left+a.right-width)/2));
                draw(dc);
                for(int y=0;y<height;y++) for(int x=0;x<width;x++){
                    auto c=GetPixel(buffer,left+x,bar.top-px(6)+y);
                    frame.data[y*frame.w+x]=RGB(GetBValue(c),GetGValue(c),GetRValue(c));
                }
                check(encode(L"hover.png",{0,0,width,height},0,100),"Tooltip preview");
            }
            POINT other={(actions[(i+1)%3].left+actions[(i+1)%3].right)/2,(actions[(i+1)%3].top+actions[(i+1)%3].bottom)/2};
            SendMessage(wnd,WM_MOUSEMOVE,0,MAKELPARAM(other.x,other.y));
            check(!tipReady,"Tooltip resets on button change");
            SendMessage(wnd,WM_MOUSELEAVE,0,0);
            check(hover==-1&&!tipReady,"Hide tooltip on leave");
        }
        int startWidth=drawing::width;
        SendMessage(wnd,WM_MOUSEWHEEL,MAKEWPARAM(0,120),0);
        check(!widthTip&&drawing::width==startWidth,"Plain wheel ignored");
        for(int pass=0;pass<2;pass++){
            SendMessage(wnd,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,60),0);
            check(drawing::width==startWidth,"Accumulate partial wheel");
            SendMessage(wnd,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,60),0);
            check(widthTip&&drawing::width==startWidth+1,"Wheel size notification");
            draw(dc);
            if(!pass){
                int height=min(frame.h-bar.top,px(75));
                for(int y=0;y<height;y++) for(int x=0;x<w;x++){
                    auto c=GetPixel(buffer,bar.left+x,bar.top+y);
                    frame.data[y*frame.w+x]=RGB(GetBValue(c),GetGValue(c),GetRValue(c));
                }
                check(encode(L"wheel.png",{0,0,w,height},0,100),"Wheel preview");
            }
            startText({130,150});
            if(textField){
                SendMessage(textField,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,-120),0);
                LOGFONTW lf{};
                GetObjectW(textFont,sizeof(lf),&lf);
                check(drawing::width==startWidth&&lf.lfHeight==-drawing::textSize(startWidth),"Wheel updates draft font");
                closeText(false);
            }else check(false,"Draft for wheel test");
            SendMessage(wnd,WM_TIMER,widthTimer,0);
            check(!widthTip,"Wheel notification expires");
        }
        action(11);
        int middle=(widthBox.top+widthBox.bottom)/2;
        auto clickWidth=[&](int x){
            SendMessage(wnd,WM_LBUTTONDOWN,0,MAKELPARAM(x,middle));
            SendMessage(wnd,WM_LBUTTONUP,0,MAKELPARAM(x,middle));
        };
        clickWidth(widthBox.right-8);
        check(widthOpen&&drawing::width==startWidth+1,"Increase stroke with arrow");
        SendMessage(wnd,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,12000),0);
        clickWidth(widthBox.right-8);
        check(drawing::width==maxStroke,"Wheel and arrow upper bound");
        SendMessage(wnd,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,-12000),0);
        clickWidth(widthBox.left+8);
        check(drawing::width==minStroke,"Wheel and arrow lower bound");
        SendMessage(wnd,WM_KEYDOWN,VK_ESCAPE,0);
        check(!widthOpen,"Close width control");
        drawing::width=startWidth;
        action(4);
        SendMessage(wnd,WM_MOUSEMOVE,0,MAKELPARAM(250,180));
        check(brushCursor&&editorCursor==brushCursor&&cursorDiameter==startWidth,"Brush cursor");
        SendMessage(wnd,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,120),0);
        check(cursorDiameter==startWidth+1,"Resize brush cursor");
        SendMessage(wnd,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,-120),0);
        action(11);
        SendMessage(wnd,WM_LBUTTONDOWN,0,MAKELPARAM(250,180));
        SendMessage(wnd,WM_LBUTTONUP,0,MAKELPARAM(250,180));
        check(!widthOpen&&drawing::empty(),"Closing width popup leaves canvas untouched");
        drawing::reset();
        SendMessage(wnd,WM_MOUSEMOVE,0,MAKELPARAM(250,180));
        SendMessage(wnd,WM_LBUTTONDOWN,0,MAKELPARAM(250,180));
        SendMessage(wnd,WM_KEYDOWN,VK_ESCAPE,0);
        check(editorCursor==selectionCrosshair()&&!drawing::active(),"Escape restores crosshair immediately");
        SendMessage(wnd,WM_LBUTTONUP,0,MAKELPARAM(250,180));
        SendMessage(wnd,WM_TIMER,widthTimer,0);
        action(3);
        SendMessage(wnd,WM_MOUSEMOVE,0,MAKELPARAM(250,180));
        check(editorCursor==LoadCursorW(nullptr,IDC_IBEAM),"Text cursor");
        check(drawing::addText({180,190},L"Frame"),"Add text at current width");
        ExportPixels small(sel);
        SendMessage(wnd,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,360),0);
        ExportPixels afterScroll(sel);
        check(small.data&&afterScroll.data&&!memcmp(small.data,afterScroll.data,
              size_t(small.stride)*(sel.bottom-sel.top)*4),"Wheel preserves committed text");
        drawing::width=startWidth;
        drawing::reset();
        SendMessage(wnd,WM_TIMER,widthTimer,0);
        action(14);
        for(int y=132;y<204;y++) for(int x=132;x<372;x++)
            frame.data[y*frame.w+x]=x%2?(x<240?0xff0000:0xffffff):0;
        drawing::begin({150,180});
        drawing::finish({350,180},false);
        draw(dc);
        check(GetPixel(buffer,250,180)==RGB(127,127,127),"Mosaic preview");
        {
            ExportPixels result({137,159,365,202});
            bool mixed=result.data!=nullptr;
            for(int x=150;x<350&&mixed;x++){
                DWORD pixel=result.data[21*result.stride+x-137]&0xffffff;
                COLORREF preview=GetPixel(buffer,x,180);
                mixed=pixel==RGB(GetBValue(preview),GetGValue(preview),GetRValue(preview))&&
                      (pixel>>16)==127 && (x>=234||pixel==0x7f0000) && (x<246||pixel==0x7f7f7f);
            }
            check(mixed,"Mosaic crop continuous and aligned");
            check(result.data&&(result.data[1]&0xffffff)==0,"Outside mosaic unchanged");
        }
        drawing::begin({0,180});
        draw(dc);
        int firstRight=drawing::current.mosaicArea.right;
        drawing::move({345,180},false);
        draw(dc);
        check(firstRight<150&&drawing::current.mosaicArea.right>=357&&GetGValue(GetPixel(buffer,239,180))==63,
              "Growing mosaic from screen edge");
        drawing::cancel();
        // A sharp boundary at x=240 must spread further with each pass.
        auto sampleGreen=[](int x){
            ExportPixels px({x,180,x+1,181});
            return px.data?int((*px.data>>8)&255):-1;
        };
        drawing::begin({150,180});
        drawing::finish({350,180},false);
        int second=sampleGreen(239);
        check(sampleGreen(237)==0&&sampleGreen(238)==second&&sampleGreen(241)==second&&sampleGreen(242)==127,
              "Sharp 4px tiles on second pass");
        check(drawing::objects[1].mosaicArea.right-drawing::objects[1].mosaicArea.left<360,"Local mosaic cache");
        draw(dc);
        check(second>0&&second<127&&sampleGreen(237)==0&&GetGValue(GetPixel(buffer,239,180))==second,
              "Second mosaic mixes adjacent blocks in preview and export");
        drawing::begin({150,180});
        drawing::finish({350,180},false);
        int third=sampleGreen(237);
        check(third>0&&third<second,"Third mosaic spreads the transition");
        drawing::undo();
        check(sampleGreen(237)==0&&sampleGreen(239)==second,"Undo one mosaic layer");
        drawing::redo();
        check(sampleGreen(237)==third,"Redo one mosaic layer");
        drawing::undo();
        drawing::undo();
        drawing::undo();
        check(drawing::empty(),"Undo mosaic");
        drawing::redo();
        drawing::begin({288,163});
        drawing::finish({288,163},false);
        ExportPixels dot({288,163,289,164});
        check(dot.data&&(*dot.data&0xffffff)==0x7f7f7f,"Single mosaic dab");
        RECT redacted={137,159,365,202};
        HGLOBAL memory=makeDib(redacted);
        auto header=memory?(BITMAPINFOHEADER*)GlobalLock(memory):nullptr;
        check(header&&(((DWORD*)(header+1))[21*228+113]&0xffffff)==0x7f7f7f,"Mosaic on clipboard DIB");
        if(header) GlobalUnlock(memory);
        if(memory) GlobalFree(memory);
        for(int fmt=0;fmt<3;fmt++){
            wchar_t name[40];swprintf(name,40,L"mosaic.%ls",extensions[fmt]);
            bool written=encode(name,redacted,fmt,95);
            Gdiplus::Bitmap exported(name);
            Gdiplus::Color pixel;
            check(written&&exported.GetPixel(113,21,&pixel)==Gdiplus::Ok&&
                  abs(int(pixel.GetGreen())-127)<8,"Mosaic in saved image");
        }
        drawing::tool=drawing::Brush;
        drawing::begin({260,170});
        drawing::finish({330,170},false);
        drawing::tool=drawing::Censor;
        drawing::begin({260,170});
        drawing::finish({330,170},false);
        ExportPixels layered(redacted);
        int offset=11*228+151;
        DWORD mixedInk=layered.data?layered.data[offset]&0xffffff:0;
        check((mixedInk>>16)>((mixedInk>>8)&255)&&mixedInk!=0xff0000,"Mosaic mixes previous brush strokes");
        draw(dc);
        auto seen=GetPixel(buffer,288,170);
        check(mixedInk==RGB(GetBValue(seen),GetGValue(seen),GetRValue(seen)),"Layered mosaic matches preview");
        drawing::undo();
        ExportPixels sharp(redacted);
        check(sharp.data&&(sharp.data[offset]&0xffffff)==0xff0000,"Undo mosaic restores brush");
        drawing::redo();
        ExportPixels again(redacted);
        check(again.data&&(again.data[offset]&0xffffff)==mixedInk,"Redo mosaic preserves colors");
        drawing::reset();
        drawing::addText({255,165},L"Frame");
        drawing::tool=drawing::Censor;
        drawing::begin({250,176});
        drawing::finish({350,176},false);
        ExportPixels letters(redacted);
        bool hasRed=false;
        if(letters.data) for(int x=260;x<310;x++){
            DWORD value=letters.data[17*228+x-137];
            if(((value>>16)&255)>((value>>8)&255)+5) hasRed=true;
        }
        check(hasRed,"Mosaic includes text color");
        for(int y=132;y<204;y++) for(int x=132;x<372;x++)
            frame.data[y*frame.w+x]=0xff000000u|(x<<8)|y;
        drawing::reset();
        drawing::tool=drawing::Select;
        WORD glyphs[3]{};
        auto previous=SelectObject(buffer,icons);
        DWORD found=GetGlyphIndicesW(buffer,L"\uE8C8\uE74E\uE711",3,glyphs,GGI_MARK_NONEXISTING_GLYPHS);
        SelectObject(buffer,previous);
        check(found==3&&glyphs[0]!=0xffff&&glyphs[1]!=0xffff&&glyphs[2]!=0xffff,"Toolbar glyphs");
        int original=dpi;
        auto originalIcons=icons;
        for(int scale=96;scale<=192;scale+=24){
            dpi=scale; layout();
            icons=createIconFont();
            int bw=bar.right-bar.left,bh=bar.bottom-bar.top;
            bool valid=bar.left>=0&&bar.right<=frame.w&&bw<=px(405)&&bh<=px(34);
            for(int i=0;i<14;i++){
                if(i==9) continue;
                RECT r=actions[i];
                valid=valid&&r.left>=bar.left&&r.right<=bar.right&&r.top>=bar.top&&r.bottom<=bar.bottom&&
                    r.right-r.left>=px(20)&&button({(r.left+r.right)/2,(r.top+r.bottom)/2})==i;
                RECT overlap;
                for(int j=0;j<i;j++) if(IntersectRect(&overlap,&r,&actions[j])) valid=false;
            }
            check(valid,"DPI layout");
            if(valid){
                drawActions();
                wchar_t file[40];
                swprintf(file,40,L"toolbar-%d.png",MulDiv(scale,100,96));
                for(int y=0;y<bh;y++) for(int x=0;x<bw;x++){
                    COLORREF c=GetPixel(buffer,bar.left+x,bar.top+y);
                    frame.data[y*frame.w+x]=RGB(GetBValue(c),GetGValue(c),GetRValue(c));
                }
                check(encode(file,{0,0,bw,bh},0,100),"Scaled toolbar");
            }
            DeleteObject(icons);
        }
        icons=originalIcons;
        dpi=original;
        sel={40,60,760,360};
        layout();
        for(int j=0;j<frame.w*frame.h;j++) frame.data[j]=0xfffafafa;
        auto mouse=[](UINT msg,int x,int y){SendMessage(wnd,msg,0,MAKELPARAM(x,y));};
        auto click=[&](int i){
            RECT a=actions[i];
            int x=(a.left+a.right)/2,y=(a.top+a.bottom)/2;
            mouse(WM_LBUTTONDOWN,x,y);mouse(WM_LBUTTONUP,x,y);
        };
        BOOL animation=panelFade.enabled;
        panelFade.enabled=TRUE;
        mouse(WM_LBUTTONDOWN,200,200);
        mouse(WM_MOUSEMOVE,210,210);
        check(panelFade.target==PanelFade::dragOpacity&&panelFade.duration,"Panel fades on move");
        panelFade.tick(panelFade.start+panelFade.duration/2);
        draw(dc);
        COLORREF mid=GetPixel(buffer,bar.left+2,bar.top+2);
        check(panelFade.alpha>PanelFade::dragOpacity&&panelFade.alpha<255&&
              abs(int(GetRValue(mid))-250*panelFade.alpha/255)<=2,
              "Panel blends over desktop");
        RECT movingBadge=sizeBadge();
        COLORREF fadedBadge=GetPixel(buffer,movingBadge.left+2,movingBadge.top+2);
        int badgeBackground=GetRValue(GetPixel(dimmed,movingBadge.left+2,movingBadge.top+2));
        int expectedBadge=badgeBackground+(250-badgeBackground)*panelFade.alpha/255;
        check(abs(int(GetRValue(fadedBadge))-expectedBadge)<=2,
              "Dimensions badge blends at the same opacity as toolbar");
        panelFade.tick(panelFade.start+panelFade.duration);
        check(panelFade.alpha==PanelFade::dragOpacity&&!panelFade.duration,"Panel stays visible while dragging");
        mouse(WM_LBUTTONUP,210,210);
        check(panelFade.target==255&&panelFade.duration,"Panel fades back on release");
        panelFade.tick(panelFade.start+140);
        check(panelFade.alpha==255&&!panelFade.duration,"Fade in stops");
        draw(dc);
        check(GetPixel(buffer,movingBadge.left+2,movingBadge.top+2)==RGB(250,250,252),
              "Dimensions badge returns to full opacity");
        panelFade.enabled=animation;
        RECT beforeKeys=sel;
        BYTE originalKeys[256]{};
        bool loadedKeys=GetKeyboardState(originalKeys);
        check(loadedKeys,"Read keyboard state for arrow tests");
        if(loadedKeys){
            BYTE keys[256];
            memcpy(keys,originalKeys,sizeof(keys));
            keys[VK_CONTROL]=keys[VK_SHIFT]=0;
            check(SetKeyboardState(keys),"Set unmodified keyboard state");
            SendMessage(wnd,WM_KEYDOWN,VK_RIGHT,0);
            RECT expected=beforeKeys;
            OffsetRect(&expected,1,0);
            check(EqualRect(&sel,&expected),"Arrow moves selection without resizing");
            keys[VK_SHIFT]=0x80;
            check(SetKeyboardState(keys),"Set Shift for arrow test");
            SendMessage(wnd,WM_KEYDOWN,VK_DOWN,0);
            OffsetRect(&expected,0,10);
            check(EqualRect(&sel,&expected),"Shift and arrow move selection ten pixels");
            SetKeyboardState(originalKeys);
        }
        sel=beforeKeys;
        layout();
        RECT badge=sizeBadge();
        mouse(WM_LBUTTONDOWN,badge.left+10,badge.top+10);
        mouse(WM_LBUTTONUP,badge.left+10,badge.top+10);
        check(sizeWidth&&sizeHeight,"Dimension editor opens");
        if(sizeWidth&&sizeHeight){
            draw(dc);
            RECT panel=sizeBadge();
            check(EqualRect(&badge,&panel),"Dimension panel keeps its size and position while editing");
            HWND fields[]={sizeWidth,sizeHeight};
            for(HWND field:fields){
                RECT rect;
                GetWindowRect(field,&rect);
                MapWindowPoints(nullptr,wnd,(POINT*)&rect,2);
                int saved=SaveDC(buffer);
                SetViewportOrgEx(buffer,rect.left,rect.top,nullptr);
                SendMessage(field,WM_PRINTCLIENT,(WPARAM)buffer,PRF_CLIENT);
                RestoreDC(buffer,saved);
            }
            int w=panel.right-panel.left,h=panel.bottom-panel.top;
            for(int y=0;y<h;y++) for(int x=0;x<w;x++){
                auto c=GetPixel(buffer,panel.left+x,panel.top+y);
                frame.data[y*frame.w+x]=RGB(GetBValue(c),GetGValue(c),GetRValue(c));
            }
            check(encode(L"dimensions.png",{0,0,w,h},0,100),"Dimension preview");
            SetWindowTextW(sizeWidth,L"400");
            SendMessage(sizeWidth,WM_KEYDOWN,VK_TAB,0);
            check(GetFocus()==sizeHeight,"Tab switches dimension");
            SetWindowTextW(sizeHeight,L"240");
            SendMessage(sizeHeight,WM_KEYDOWN,VK_RETURN,0);
            check(!sizeWidth&&sel.right-sel.left==400&&sel.bottom-sel.top==240,"Enter applies dimensions");
            showSizeFields();
            SetWindowTextW(sizeWidth,L"0");
            SendMessage(sizeWidth,WM_KEYDOWN,VK_RETURN,0);
            check(sizeWidth&&GetFocus()==sizeWidth&&sel.right-sel.left==400,"Keep invalid dimensions editable");
            SetWindowTextW(sizeWidth,L"111");
            SendMessage(sizeWidth,WM_KEYDOWN,VK_ESCAPE,0);
            check(!sizeWidth&&sel.right-sel.left==400,"Escape cancels dimensions");
            showSizeFields();
            SetWindowTextW(sizeWidth,L"800");
            SetWindowTextW(sizeHeight,L"600");
            RECT apply=dimensions_detail::applyRect(sizeBadge());
            mouse(WM_LBUTTONDOWN,apply.left+4,apply.top+4);
            mouse(WM_LBUTTONUP,apply.left+4,apply.top+4);
            RECT full={0,0,800,600},overlap,display=sizeBadge();
            check(!sizeWidth&&EqualRect(&sel,&full)&&!IntersectRect(&overlap,&bar,&display),
                  "Checkmark applies exact dimensions near screen edge");
            closeSizeFields(false);
        }
        int savedDpi=dpi;
        dpi=192;
        frame.w=600;
        layout();
        check(bar.right<=600&&actions[2].right<=600&&actions[2].top>actions[4].top,
              "Toolbar wraps on narrow high DPI displays");
        frame.w=800;
        dpi=savedDpi;
        sel={40,60,760,360};layout();
        for(int j=0;j<frame.w*frame.h;j++) frame.data[j]=0xfffafafa;
        click(8);
        mouse(WM_LBUTTONDOWN,100,110);
        mouse(WM_LBUTTONUP,250,200);
        check(!drawing::empty()&&!shapesOpen,"Draw rectangle immediately after choosing shapes");
        click(3);
        mouse(WM_LBUTTONDOWN,300,160);
        if(textField) SetWindowTextW(textField,L"draft");
        HWND originalEditor=wnd,originalDraft=textField;
        SendMessage(host,WM_APP+2,0,0);
        check(originalDraft&&wnd==originalEditor&&textField==originalDraft&&!drawing::empty()&&!settings,
              "Repeat activation preserves the active editor");
        SendMessage(host,WM_CLOSE,0,0);
        check(IsWindow(host)&&wnd==originalEditor&&textField==originalDraft,"Refuse update while editing");
        SendMessage(host,WM_HOTKEY,2,0);
        check(wnd==originalEditor&&textField==originalDraft&&!drawing::empty(),
              "Full screen shortcut preserves draft");
        SendMessage(wnd,WM_DISPLAYCHANGE,32,MAKELPARAM(800,600));
        check(wnd==originalEditor&&textField==originalDraft&&!drawing::empty(),
              "Display change preserves draft");
        closeText(false);
        drawing::reset();
        drawing::tool=drawing::Select;
        auto selectTool=[&](int id){
            if(id!=8&&id!=9){click(id);return;}
            click(8);
            check(drawing::tool==drawing::RectangleTool,"Rectangle selected when shape menu opens");
            check(shapesOpen&&shapeMenu.top>=actions[8].bottom,"Shape submenu");
            mouse(WM_LBUTTONDOWN,shapeMenu.left+10,
                shapeMenu.top+(shapeMenu.bottom-shapeMenu.top)*(id==8?1:3)/4);
        };
        click(10);
        draw(dc);
        check(palette::open&&palette::bounds.top>actions[10].bottom,"Palette opens by color");
        int pw=bar.right-bar.left,ph=palette::bounds.bottom-bar.top+px(6);
        if(pw<=frame.w&&ph<frame.h&&bar.top+ph<=frame.h){
            for(int y=0;y<ph;y++) for(int x=0;x<pw;x++){
                auto c=GetPixel(buffer,bar.left+x,bar.top+y);
                frame.data[y*frame.w+x]=RGB(GetBValue(c),GetGValue(c),GetRValue(c));
            }
            check(encode(L"palette.png",{0,0,pw,ph},0,100),"Palette preview");
            for(int j=0;j<frame.w*frame.h;j++) frame.data[j]=0xfffafafa;
        }
        bool paletteOK=palette::other==10;
        for(int i=0;i<palette::other;i++){
            RECT cell=palette::cells[i];
            POINT pt={(cell.left+cell.right)/2,(cell.top+cell.bottom)/2};
            paletteOK=paletteOK&&palette::hit(pt)==i&&GetPixel(buffer,pt.x,pt.y)==palette::colors[i];
        }
        check(paletteOK,"Ten palette swatches match RGB and hit targets");
        SendMessage(wnd,WM_KEYDOWN,VK_RIGHT,0);
        SendMessage(wnd,WM_KEYDOWN,VK_DOWN,0);
        check(palette::hot==5,"Palette keyboard navigation across five columns");
        RECT tile=palette::cells[9];
        mouse(WM_LBUTTONDOWN,tile.left+4,tile.top+4);
        mouse(WM_LBUTTONUP,tile.left+4,tile.top+4);
        check(!palette::open&&drawing::color==RGB(255,0,255),"Palette color");
        click(10);
        SendMessage(wnd,WM_KEYDOWN,VK_ESCAPE,0);
        check(wnd&&!palette::open&&drawing::color==RGB(255,0,255),"Cancel palette");
        RECT originalSelection=sel;
        drawing::reset();
        drawing::tool=drawing::Line;
        drawing::color=palette::colors[3];
        mouse(WM_LBUTTONDOWN,15,150);
        mouse(WM_MOUSEMOVE,90,150);
        draw(dc);
        check(drawing::active()&&GetPixel(buffer,25,150)==RGB(255,0,0),
              "Live stroke can start outside selection");
        mouse(WM_LBUTTONUP,90,150);
        draw(dc);
        check(GetPixel(buffer,25,150)==RGB(255,0,0),"Committed stroke stays visible outside selection");
        ExportPixels cropped(sel);
        check(cropped.data&&cropped.stride==sel.right-sel.left&&
              (cropped.data[(150-sel.top)*cropped.stride+50-sel.left]&0xffffff)==0xff0000,
              "Export contains only the crop of a crossing stroke");
        sel.left=100;
        layout();
        draw(dc);
        check(GetPixel(buffer,50,150)==RGB(255,0,0),"Shrinking selection keeps excluded stroke visible");
        ExportPixels excluded(sel);
        check(excluded.data&&(excluded.data[(150-sel.top)*excluded.stride]&0xffffff)==0xfafafa,
              "Export excludes stroke beyond the new crop");
        sel={0,sel.top,sel.right,sel.bottom};
        layout();
        ExportPixels included(sel);
        check(included.data&&(included.data[(150-sel.top)*included.stride+25]&0xffffff)==0xff0000,
              "Expanding selection includes previously excluded stroke");
        sel=originalSelection;
        layout();
        drawing::reset();
        drawing::tool=drawing::TextTool;
        mouse(WM_LBUTTONDOWN,300,25);
        check(textField&&textOrigin.y==25,"Text editor opens outside selection");
        if(textField){
            SetWindowTextW(textField,L"Outside");
            check(closeText(true)&&drawing::textAt({305,30}),"Text commits outside selection");
            RECT handle{};
            check(textHandle(0,handle),"Text move handle is available outside selection");
            mouse(WM_LBUTTONDOWN,305,30);
            mouse(WM_LBUTTONUP,345,40);
            check(drawing::textAt({345,40})&&drawing::textBounds(0,handle)&&handle.top<sel.top,
                  "Committed text can move outside selection");
        }
        drawing::reset();
        COLORREF colors[]={RGB(33,99,201),RGB(255,204,0),RGB(18,146,93),
                           RGB(228,52,61),RGB(100,72,190),RGB(7,143,157)};
        drawing::width=5;
        for(int i=0;i<6;i++){
            selectTool(i+4);
            check(int(drawing::tool)==i+1,"Tool selection");
            drawing::color=colors[i];
            int x=80+(i%3)*240,y=100+(i/3)*150;
            mouse(WM_LBUTTONDOWN,x,y+(i==3?70:0));
            if(i==0){
                for(int k=0;k<=160;k+=2)
                    mouse(WM_MOUSEMOVE,x+k,y+(k%80<40?k%80:80-k%80));
            }else mouse(WM_MOUSEMOVE,x+80,y+35);
            mouse(WM_LBUTTONUP,x+160,y+(i==0||i==3?0:70));
            check(!drawing::active()&&!drawing::empty(),"Commit drawing");
        }
        auto countInk=[](DWORD* pixels,int startX,int startY){
            int total=0;
            if(pixels) for(int y=startY;y<startY+150;y++) for(int x=startX;x<startX+240;x++)
                total+=(pixels[y*720+x]&0xffffff)!=0xfafafa;
            return total;
        };
        ExportPixels annotated(sel);
        for(int i=0;i<6;i++)
            check(countInk(annotated.data,i%3*240,i/3*150)>100,"Tool visible in export");
        check(encode(L"drawing.png",sel,0,100),"Drawing PNG");
        HGLOBAL out=makeDib(sel);
        auto data=(BITMAPINFOHEADER*)GlobalLock(out);
        bool same=data&&annotated.data;
        for(int y=0;y<300&&same;y++)
            same=!memcmp((DWORD*)(data+1)+(299-y)*720,annotated.data+y*720,720*4);
        check(same,"Clipboard equals annotated crop");
        GlobalUnlock(out);GlobalFree(out);
        click(12);
        ExportPixels undone(sel);
        check(undone.data&&!countInk(undone.data,480,150),"Undo ellipse");
        click(13);
        ExportPixels redone(sel);
        check(countInk(redone.data,480,150)>100,"Redo ellipse");
        draw(dc);
        check(GetPixel(buffer,320,285)!=RGB(250,250,250),"Rectangle visible in preview");
        check(frame.data[285*800+320]==0xfffafafa,"Frozen pixels untouched");
        for(int tool=drawing::Line;tool<=drawing::Arrow;tool++){
            drawing::reset();
            drawing::tool=drawing::Tool(tool);
            drawing::begin({200,200});
            drawing::move({150,190},true);
            check(drawing::current.points[1].y==200,"Shift horizontal");
            drawing::move({207,240},true);
            check(drawing::current.points[1].x==200,"Shift vertical");
            drawing::move({207,240},false);
            check(drawing::current.points[1].x==207,"Release Shift");
            drawing::finish({165,225},true);
            POINT end=drawing::objects[0].points[1];
            check(end.x==170&&end.y==230,"Shift diagonal");
        }
        for(int id=8;id<=9;id++){
            drawing::reset();
            selectTool(id);
            drawing::begin({300,210});
            drawing::finish({220,180},true);
            ExportPixels shape(sel);
            int left=720,top=300,right=0,bottom=0;
            if(shape.data) for(int y=0;y<300;y++) for(int x=0;x<720;x++){
                if((shape.data[y*720+x]&0xffffff)==0xfafafa) continue;
                left=min(left,x);top=min(top,y);right=max(right,x);bottom=max(bottom,y);
            }
            check(right-left>=80&&abs((right-left)-(bottom-top))<=1,
                  id==8?"Shift square":"Shift circle");
        }
        drawing::reset();
        click(3);
        drawing::color=RGB(21,86,180);
        mouse(WM_LBUTTONDOWN,80,100);
        check(textField!=nullptr,"Text field opens");
        if(textField){
            SetWindowTextW(textField,L"Text\r\nTest");
            draw(dc);
            check(GetPixel(buffer,bar.left+2,bar.top+2)==RGB(250,250,252),"Toolbar during text");
            HWND draft=textField;
            RECT outline=textOutline();
            int x=(outline.left+outline.right)/2,y=outline.bottom-2;
            mouse(WM_LBUTTONDOWN,x,y);
            mouse(WM_MOUSEMOVE,x+40,y+30);
            RECT preview=textDisplayBounds();
            check(draggingTextField&&preview.left==120&&preview.top==130&&
                  textBounds.left==80&&textBounds.top==100&&!(GetWindowLongPtr(draft,GWL_STYLE)&WS_VISIBLE),
                  "Text drag paints a preview without moving the native editor");
            draw(dc);
            int previewInk=0;
            for(int y=preview.top;y<preview.bottom;y++) for(int x=preview.left;x<preview.right;x++)
                previewInk+=GetPixel(buffer,x,y)!=RGB(250,250,250);
            check(previewInk>30,"Buffered text preview contains the draft");
            mouse(WM_LBUTTONUP,x+40,y+30);
            check(textField==draft&&textOrigin.x==120&&textOrigin.y==130&&drawing::empty(),
                  "Move text before committing while preserving the editor");
            outline=textOutline();
            x=(outline.left+outline.right)/2;
            y=outline.bottom-2;
            mouse(WM_LBUTTONDOWN,x,y);
            mouse(WM_LBUTTONUP,x-40,y-30);
            mouse(WM_LBUTTONDOWN,275,220);
            check(textField&&textOrigin.x==275&&textOrigin.y==220&&drawing::textAt({90,110}),
                  "Clicking elsewhere commits text and opens the next editor");
            closeText(false);
            ExportPixels text(sel);
            bool colored=false;
            if(text.data) for(int y=35;y<104;y++) for(int x=38;x<180;x++){
                DWORD pixel=text.data[y*720+x];
                if((pixel&0xffffff)==0x1556b4) colored=true;
            }
            check(colored,"Text exports in selected color");
            mouse(WM_LBUTTONDOWN,90,110);
            mouse(WM_MOUSEMOVE,190,155);
            check(drawing::movingText()&&!textField,"Drag text with text tool");
            mouse(WM_LBUTTONUP,190,155);
            ExportPixels moved(sel);
            bool translated=text.data&&moved.data;
            if(translated) for(int y=35;y<95;y++) for(int x=38;x<115;x++){
                if(text.data[y*720+x]!=moved.data[(y+45)*720+x+100] ||
                   (moved.data[y*720+x]&0xffffff)!=0xfafafa) translated=false;
            }
            check(translated,"Moved text exports at new position");
            drawing::undo();
            check(drawing::textAt({90,110}),"Undo text move");
            drawing::redo();
            check(drawing::textAt({190,155}),"Redo text move");
            drawing::tool=drawing::Select;
            RECT handle{};
            bool hasHandle=textHandle(drawing::historyPosition-2,handle);
            draw(dc);
            check(hasHandle&&GetPixel(buffer,handle.left+2,handle.top+2)==RGB(0,120,215),
                  "Visible text move handle");
            if(hasHandle){
                int x=(handle.left+handle.right)/2,y=(handle.top+handle.bottom)/2;
                check(moved.data&&(moved.data[(y-sel.top)*720+x-sel.left]&0xffffff)==0xfafafa,
                      "Text move handle is excluded from export");
                mouse(WM_LBUTTONDOWN,x,y);
                mouse(WM_MOUSEMOVE,x+60,y+55);
            }
            check(drawing::movingText(),"Drag text by handle in selection mode");
            SendMessage(wnd,WM_KEYDOWN,VK_ESCAPE,0);
            check(!drawing::movingText()&&drawing::textAt({190,155}),"Cancel drag");
            drawing::undo();
            drawing::undo();
            check(drawing::empty(),"Undo text");
        }
        bool repeated=true;
        for(int pass=0;pass<20;pass++){
            drawing::reset();
            repeated &= drawing::addText({80,100},L"Frame / Текст");
            draw(dc);
            ExportPixels sample(sel);
            repeated &= countInk(sample.data,0,0)>100 && drawing::textAt({90,110});
        }
        check(repeated,"Text preview and export across 20 GDI+ sessions");
        drawing::reset();
        click(5);
        drawing::color=RGB(255,200,0);
        drawing::begin({120,140});
        drawing::move({200,140},false);
        draw(dc);
        check(GetPixel(buffer,bar.left+2,bar.top+2)==RGB(250,250,252),"Toolbar during stroke");
        drawing::finish({160,140},false);
        ExportPixels marked(sel);
        check(marked.data&&(marked.data[80*720+100]&255)>90&&
              (marked.data[80*720+100]&255)<210&&
              marked.data[80*720+100]==marked.data[80*720+140],"Marker uniform alpha");
        drawing::undo();
        check(drawing::empty(),"Undo all");
        drawing::begin({90,90});
        drawing::cancel();
        check(drawing::empty(),"Cancel stroke");
        drawing::tool=drawing::Brush;
        drawing::begin({90,90});
        drawing::finish({100,100},false);
        check(!drawing::empty(),"Keep committed drawing for Escape tests");
        ExportPixels kept(sel);
        drawing::begin({100,100});
        drawing::move({120,120},false);
        int savedPosition=drawing::historyPosition;
        SendMessage(wnd,WM_KEYDOWN,VK_ESCAPE,0);
        check(!drawing::active()&&drawing::tool==drawing::Select&&
              drawing::historyPosition==savedPosition&&!drawing::empty()&&kept.data&&
              countInk(kept.data,0,0)>0&&sel.left==40&&sel.right==760,
              "Escape cancels unfinished stroke and selects without losing image or selection");
        drawing::tool=drawing::Line;
        SendMessage(wnd,WM_KEYDOWN,VK_ESCAPE,0);
        check(wnd&&drawing::tool==drawing::Select&&drawing::historyPosition==savedPosition,
              "Escape switches tool to selection and preserves drawing");
        drawing::tool=drawing::Brush;
        SendMessage(wnd,WM_KEYDOWN,VK_ESCAPE,1LL<<30);
        check(wnd&&drawing::tool==drawing::Brush,"Ignore repeated Escape keydown");
        drawing::tool=drawing::Select;
        ReleaseDC(wnd,dc);
        SendMessage(wnd,WM_KEYDOWN,VK_ESCAPE,0);
        check(!wnd&&!frame.data,"Escape and free");
    }
    frame.clear();
    frame.init(8,8);
    check(!hasImage(frame),"Blank desktop requests DXGI fallback");
    frame.data[63]=1;
    check(hasImage(frame),"Keep nearly black desktop");
    frame.clear();
    profileFile=f;
    profileStart=GetTickCount64();
    for(int i=0;i<3;i++){
        auto result=capture(false);
        check(SUCCEEDED(result)&&frame.data&&hasImage(frame),"Automatic desktop capture");
        if(frame.data){
            RECT sample={0,0,min(40,frame.w),min(40,frame.h)};
            HGLOBAL dib=makeDib(sample);
            check(dib!=nullptr,"Automatic capture exports to memory");
            if(dib) GlobalFree(dib);
        }
        frame.clear();
    }
    if(GetEnvironmentVariableW(L"FRAME_STRESS",nullptr,0)){
        bool ok=true;
        for(int i=1;i<=100;i++){
            if(FAILED(capture(false))||!frame.data||!show(false)){ok=false;break;}
            drawing::tool=drawing::Censor;
            drawing::begin({20,20});
            drawing::finish({125,80},false);
            if(!brushOutline(drawing::diameter(drawing::Censor,i%64+1))) ok=false;
            HDC target=GetDC(wnd);
            draw(target);
            ReleaseDC(wnd,target);
            DestroyWindow(wnd);
            if(brushCursor||drawing::objects) ok=false;
            if(i==1||i%10==0){
                DWORD count=0;
                GetProcessHandleCount(GetCurrentProcess(),&count);
                fprintf(f,"Cycle %d handles=%lu GDI=%lu USER=%lu DXGI=%u\n",i,count,
                        GetGuiResources(GetCurrentProcess(),0),GetGuiResources(GetCurrentProcess(),1),deviceCreations);
            }
        }
        check(ok,"100 automatic capture and editor cycles");
    }
    for(int i=0;i<3;i++){
        Sleep(400); auto start=GetTickCount64();
        profileStart=GetTickCount64(); profileFile=f; auto hr=capture();
        fprintf(f,"DXGI 0x%08x %dx%d %llu ms\n",unsigned(hr),frame.w,frame.h,GetTickCount64()-start);
        check(SUCCEEDED(hr)&&frame.data,"Capture");
        int colored=0;
        if(frame.data) for(int j=0;j<frame.w*frame.h;j++) colored+=!!(frame.data[j]&0xffffff);
        fprintf(f,"Non-black pixels %d\n",colored);
        check(colored>0,"Visible desktop");
        if(frame.data&&show(false)){
            auto dc=GetDC(wnd);
            draw(dc);
            int visible=0;
            for(int y=100;y<frame.h;y+=87) for(int x=10;x<frame.w;x+=111)
                visible+=GetPixel(buffer,x,y)!=0;
            check(visible>0,"Desktop preview");
            ReleaseDC(wnd,dc);
            DestroyWindow(wnd);
        }
        frame.clear();
    }
    check(deviceCreations==1,"Reuse the Direct3D device for consecutive captures on one adapter");
    devices.reset();
    check(!devices.factory.p&&!devices.first,"Release cached capture devices");
    fclose(f);
    return failures;
}
