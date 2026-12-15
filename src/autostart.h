#pragma once

static constexpr wchar_t runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static constexpr wchar_t runName[]=L"Frame";
static constexpr wchar_t legacyRunName[]=L"Untitlen Screenshot";
enum class RunEntry {Absent,Current,Other,Error};

static bool autostartPath(wchar_t (&quoted)[MAX_PATH+3]){
    wchar_t exe[MAX_PATH]{};
    DWORD length=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    if(!length||length>=MAX_PATH) return false;
    wchar_t* name=wcsrchr(exe,L'\\');
    if(name&&_wcsicmp(name+1,L"Untitlen.exe")==0){
        wcscpy(name+1,L"Frame.exe");
        DWORD attrs=GetFileAttributesW(exe);
        if(attrs==INVALID_FILE_ATTRIBUTES||(attrs&FILE_ATTRIBUTE_DIRECTORY))
            wcscpy(name+1,L"Untitlen.exe");
    }
    return swprintf(quoted,_countof(quoted),L"\"%ls\"",exe)>0;
}

static constexpr wchar_t startupArg[]=L" --startup";

static bool startupCommand(wchar_t (&command)[MAX_PATH+3]){
    if(!autostartPath(command)||wcslen(command)+_countof(startupArg)>MAX_PATH) return false;
    wcscat(command,startupArg);
    return true;
}

static RunEntry inspectRunEntry(HKEY key,LPCWSTR expected,LPCWSTR name=runName){
    wchar_t value[MAX_PATH+3]{};
    DWORD bytes=sizeof(value),type=0;
    LONG result=RegQueryValueExW(key,name,nullptr,&type,(BYTE*)value,&bytes);
    if(result==ERROR_FILE_NOT_FOUND) return RunEntry::Absent;
    if(result==ERROR_MORE_DATA) return RunEntry::Other;
    if(result!=ERROR_SUCCESS) return RunEntry::Error;
    if(type!=REG_SZ||bytes!=(wcslen(expected)+1)*sizeof(wchar_t)||
       value[bytes/sizeof(wchar_t)-1]!=0) return RunEntry::Other;
    return _wcsicmp(expected,value)==0?RunEntry::Current:RunEntry::Other;
}

static bool updateRunEntry(HKEY key,LPCWSTR expected,bool enabled){
    RunEntry state=inspectRunEntry(key,expected);
    if(state==RunEntry::Other||state==RunEntry::Error) return false;
    if((state==RunEntry::Current)==enabled) return true;
    if(!enabled) return RegDeleteValueW(key,runName)==ERROR_SUCCESS;
    return RegSetValueExW(key,runName,0,REG_SZ,(const BYTE*)expected,
        DWORD((wcslen(expected)+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}

static RunEntry inspectLegacyRunEntry(HKEY key,LPCWSTR expected){
    RunEntry state=inspectRunEntry(key,expected,legacyRunName);
    if(state!=RunEntry::Other) return state;

    // The old entry can point to the compatibility EXE beside Frame.exe.
    LPCWSTR separator=wcsrchr(expected,L'\\');
    if(!separator) return state;
    wchar_t legacy[MAX_PATH+3]{};
    int length=int(separator-expected+1);
    if(swprintf(legacy,_countof(legacy),L"%.*lsUntitlen.exe\"",length,expected)<0) return state;
    return inspectRunEntry(key,legacy,legacyRunName);
}

static bool autostartRead(HKEY root,bool& enabled){
    enabled=false;
    wchar_t expected[MAX_PATH+3]{};
    if(!autostartPath(expected)) return false;
    HKEY key{};
    LONG result=RegOpenKeyExW(root,runKey,0,KEY_QUERY_VALUE,&key);
    if(result==ERROR_FILE_NOT_FOUND||result==ERROR_PATH_NOT_FOUND) return true;
    if(result!=ERROR_SUCCESS) return false;
    RunEntry state=inspectRunEntry(key,expected);
    wchar_t command[MAX_PATH+3]{};
    if(state==RunEntry::Other&&startupCommand(command)) state=inspectRunEntry(key,command);
    RunEntry legacy=inspectLegacyRunEntry(key,expected);
    RegCloseKey(key);
    enabled=state==RunEntry::Current||legacy==RunEntry::Current;
    return state!=RunEntry::Error&&legacy!=RunEntry::Error;
}

static bool autostartWrite(HKEY root,bool enabled){
    wchar_t expected[MAX_PATH+3]{};
    if(!autostartPath(expected)) return false;
    HKEY key{};
    REGSAM access=KEY_QUERY_VALUE|KEY_SET_VALUE;
    LONG result=RegOpenKeyExW(root,runKey,0,access,&key);
    if(result==ERROR_FILE_NOT_FOUND||result==ERROR_PATH_NOT_FOUND){
        if(!enabled) return true;
        result=RegCreateKeyExW(root,runKey,0,nullptr,0,access,nullptr,&key,nullptr);
    }
    if(result!=ERROR_SUCCESS) return false;
    RunEntry legacy=inspectLegacyRunEntry(key,expected);
    wchar_t command[MAX_PATH+3]{};
    bool old=inspectRunEntry(key,expected)==RunEntry::Current;
    bool ok=legacy!=RunEntry::Error&&((old&&!enabled)?updateRunEntry(key,expected,false):
        startupCommand(command)&&updateRunEntry(key,command,enabled));
    if(ok&&legacy==RunEntry::Current) ok=RegDeleteValueW(key,legacyRunName)==ERROR_SUCCESS;
    RegCloseKey(key);
    return ok;
}

// Offer migration only for quoted Frame paths with an optional startup flag.
static bool previousFrameCommand(HKEY key,wchar_t (&path)[MAX_PATH+3]){
    DWORD bytes=sizeof(path),type=0;
    if(RegQueryValueExW(key,runName,nullptr,&type,(BYTE*)path,&bytes)!=ERROR_SUCCESS||
       type!=REG_SZ||bytes<2*sizeof(wchar_t)||bytes%sizeof(wchar_t)||
       path[bytes/sizeof(wchar_t)-1]!=0||path[0]!=L'"') return false;
    if(bytes!=(wcslen(path)+1)*sizeof(wchar_t)) return false;
    const wchar_t* quote=wcschr(path+1,L'"');
    if(!quote||(quote[1]&&wcscmp(quote+1,startupArg))) return false;
    const wchar_t* name=wcsrchr(path,L'\\');
    if(!name) return false;
    if(quote-name==10&&!_wcsnicmp(name,L"\\Frame.exe",10)) return true;
    // Browsers append a number to duplicate downloads, e.g. Frame (1).exe.
    if(_wcsnicmp(name,L"\\Frame (",8)!=0) return false;
    const wchar_t* number=name+8;
    const wchar_t* end=number;
    while(*end>=L'0'&&*end<=L'9') ++end;
    return end!=number&&quote-end==5&&!_wcsnicmp(end,L").exe",5);
}

static bool replaceStartupCommand(HKEY key,LPCWSTR before,LPCWSTR after){
    if(inspectRunEntry(key,before)!=RunEntry::Current) return false;
    return RegSetValueExW(key,runName,0,REG_SZ,(const BYTE*)after,
                          DWORD((wcslen(after)+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}

// Never create a Run entry on launch. Upgrade an existing one or repair a lost file.
static void repairStartupPath(){
    wchar_t command[MAX_PATH+3]{},previous[MAX_PATH+3]{},current[MAX_PATH+3]{};
    if(!startupCommand(command)||!autostartPath(current)) return;
    HKEY key{};
    if(RegOpenKeyExW(HKEY_CURRENT_USER,runKey,0,KEY_QUERY_VALUE|KEY_SET_VALUE,&key)!=ERROR_SUCCESS) return;
    bool repair=inspectRunEntry(key,current)==RunEntry::Current;
    if(repair) wcscpy(previous,current);
    else if(previousFrameCommand(key,previous)&&_wcsicmp(previous,command)){
        wchar_t file[MAX_PATH+3]{};
        wcscpy(file,previous+1);
        *wcschr(file,L'"')=0;
        wchar_t drive[]={file[0],L':',L'\\',0};
        if(file[1]==L':'&&file[2]==L'\\'&&GetDriveTypeW(drive)==DRIVE_FIXED&&
           GetFileAttributesW(file)==INVALID_FILE_ATTRIBUTES){
            DWORD err=GetLastError();
            repair=err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND;
        }
    }
    if(repair) replaceStartupCommand(key,previous,command);
    RegCloseKey(key);
}
