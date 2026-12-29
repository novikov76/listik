#include "listik.h"
#include <commdlg.h>

#define RUN L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define EXT L"Software\\Classes\\.listik"
#define NEWKEY EXT L"\\ShellNew"
#define PROG L"Software\\Classes\\Listik.Note.1"
#define CMDKEY PROG L"\\shell\\open\\command"

static BOOL readValue(const WCHAR *key,const WCHAR *name,WCHAR *buf,DWORD cap){
    DWORD size=cap*sizeof(WCHAR);
    return RegGetValueW(HKEY_CURRENT_USER,key,name,RRF_RT_REG_SZ,NULL,buf,&size)==ERROR_SUCCESS;
}
static BOOL writeValue(const WCHAR *key,const WCHAR *name,const WCHAR *s){
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,name,REG_SZ,s,(lstrlenW(s)+1)*sizeof(WCHAR))==ERROR_SUCCESS;
}
BOOL toggleEnabled(int action){
    WCHAR buf[CAP],cmd[CAP];
    if(action==AUTOSTART){
        wsprintfW(cmd,L"\"%s\" --startup",app.exe);
        return readValue(RUN,L"Listik",buf,CAP)&&!lstrcmpiW(cmd,buf);
    }
    wsprintfW(cmd,L"\"%s\" --shell-new",app.exe);
    return readValue(NEWKEY,L"Command",buf,CAP)&&!lstrcmpiW(cmd,buf)
        && readValue(EXT,NULL,buf,CAP)&&!lstrcmpiW(buf,L"Listik.Note.1");
}

static void emptyKey(const WCHAR *key){
    HKEY h;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,key,0,KEY_READ,&h)==ERROR_SUCCESS){
        DWORD a=1,b=1;
        RegQueryInfoKeyW(h,NULL,NULL,NULL,&a,NULL,NULL,&b,NULL,NULL,NULL,NULL);
        RegCloseKey(h);
        if(!a&&!b)RegDeleteKeyW(HKEY_CURRENT_USER,key);
    }
}
static void removeOwn(const WCHAR *key,const WCHAR *name,const WCHAR *expected){
    WCHAR buf[CAP];
    if(readValue(key,name,buf,CAP)&&!lstrcmpiW(buf,expected))
        RegDeleteKeyValueW(HKEY_CURRENT_USER,key,name);
    emptyKey(key);
}
static BOOL occupied(const WCHAR *key,const WCHAR *name,const WCHAR *expected){
    WCHAR data[CAP];DWORD size=sizeof(data);
    LSTATUS result=RegGetValueW(HKEY_CURRENT_USER,key,name,RRF_RT_REG_SZ,NULL,data,&size);
    if(result==ERROR_FILE_NOT_FOUND||result==ERROR_PATH_NOT_FOUND)return FALSE;
    return result!=ERROR_SUCCESS||lstrcmpiW(data,expected)!=0;
}
static BOOL knownLabel(const WCHAR *name){
    for(int i=UI_ENGLISH;i<UI_COUNT;i++)
        if(!lstrcmpW(name,translation(TXT_note,i)))return TRUE;
    return FALSE;
}
BOOL updateShellLabel(void){
    // Only the owner of the enabled command may rename its own New entry.
    WCHAR buf[CAP],open[CAP];
    wsprintfW(open,L"\"%s\" --file \"%%1\"",app.exe);
    if(!toggleEnabled(SHELLNEW)||!readValue(CMDKEY,NULL,buf,CAP)||lstrcmpiW(open,buf)
       ||!readValue(PROG,NULL,buf,CAP)||!knownLabel(buf))return FALSE;
    if(!lstrcmpW(buf,TR(note)))return TRUE;
    if(!writeValue(PROG,NULL,TR(note)))return FALSE;
    SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,NULL,NULL);
    return TRUE;
}
BOOL setShellNew(BOOL enable){
    WCHAR command[CAP],icon[CAP],open[CAP],buf[CAP];
    wsprintfW(command,L"\"%s\" --shell-new",app.exe);
    wsprintfW(icon,L"\"%s\",0",app.exe);
    wsprintfW(open,L"\"%s\" --file \"%%1\"",app.exe);
    if(enable){
        if(toggleEnabled(SHELLNEW))return updateShellLabel();
        // Command launches the editor directly. Keep the open verb for older links.
        BOOL legacy=readValue(PROG,NULL,buf,CAP)&&!lstrcmpW(buf,L"Заметка Листик")
            &&readValue(CMDKEY,NULL,buf,CAP)&&!lstrcmpiW(buf,open);
        if(occupied(EXT,NULL,L"Listik.Note.1")||occupied(CMDKEY,NULL,open)
                ||occupied(PROG L"\\DefaultIcon",NULL,icon)||occupied(NEWKEY,L"Command",command)
                ||(!legacy&&occupied(PROG,NULL,TR(note))))return FALSE;
        if(!writeValue(PROG,NULL,TR(note))||!writeValue(CMDKEY,NULL,open)
                ||!writeValue(PROG L"\\DefaultIcon",NULL,icon)
                ||!writeValue(EXT,NULL,L"Listik.Note.1")||!writeValue(NEWKEY,L"Command",command))return FALSE;
        if(legacy)removeOwn(NEWKEY,L"NullFile",L"");
    }else{
        if(!toggleEnabled(SHELLNEW))return FALSE;
        removeOwn(NEWKEY,L"Command",command);
        removeOwn(EXT,NULL,L"Listik.Note.1");
        removeOwn(CMDKEY,NULL,open);
        emptyKey(PROG L"\\shell\\open");
        emptyKey(PROG L"\\shell");
        removeOwn(PROG L"\\DefaultIcon",NULL,icon);
        if(readValue(PROG,NULL,buf,CAP)&&knownLabel(buf))removeOwn(PROG,NULL,buf);
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,NULL,NULL);
    return toggleEnabled(SHELLNEW)==enable;
}
static BOOL toggle(int action){
    BOOL enable=!toggleEnabled(action);
    if(action==AUTOSTART){
        WCHAR s[CAP],buf[CAP];
        if(!enable)return RegDeleteKeyValueW(HKEY_CURRENT_USER,RUN,L"Listik")==ERROR_SUCCESS;
        wsprintfW(s,L"\"%s\" --startup",app.exe);
        if(readValue(RUN,L"Listik",buf,CAP)&&lstrcmpiW(buf,s))return FALSE;
        return writeValue(RUN,L"Listik",s);
    }
    if(enable && MessageBoxW(NULL,TR(register),APP,MB_ICONINFORMATION|MB_OKCANCEL)!=IDOK)return TRUE;
    return setShellNew(enable);
}

void newFromExplorer(void){
    POINT pt;GetCursorPos(&pt);
    app.desk.pendingCreate=FALSE;
    desktopObserve();
    Note *n=makeNote(pt,NULL,NULL);
    if(!n){warn(NULL,TR(createError));return;}
    if(!wantsWidget(app.prefs.mode,app.desk.state,FALSE)){
        // The user explicitly requested a new document while widgets are
        // hidden. Offer a temporary editor, without changing Explorer's icons.
        n->quick=TRUE;refreshTooltips(n);
        desktopUpdateNote(n,TRUE);
    }else if(n->attached && GetForegroundWindow()==app.desk.root)SetFocus(n->edit);
}

void openLinkFile(const WCHAR *path,POINT p){
    if(!wantsWidget(app.prefs.mode,app.desk.state,FALSE)){desktopHint();return;}
    int len=lstrlenW(path);
    if(len<10 || len>CAP-8 || path[1]!=L':' || path[2]!=L'\\' ||
        wcschr(path+2,L':') || lstrcmpiW(path+len-7,L".listik"))return;
    HANDLE h=CreateFileW(path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(h==INVALID_HANDLE_VALUE){warn(NULL,TR(linkError));return;}
    BY_HANDLE_FILE_INFORMATION info;
    BOOL valid=GetFileInformationByHandle(h,&info) && info.nNumberOfLinks==1 &&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));
    LARGE_INTEGER size;
    WCHAR data[80]={0};DWORD bytes=0;
    Note *n=NULL;
    if(valid&&GetFileSizeEx(h,&size)){
        if(size.QuadPart==0){
            n=makeNote(p,NULL,NULL);
            if(n){
                DWORD length=(DWORD)(wsprintfW(data,L"Listik:%s",n->id)*sizeof(WCHAR));
                if(!WriteFile(h,data,length,&bytes,NULL)||bytes!=length)
                    warn(n->win,TR(writeLinkError));
            }
        }else if(size.QuadPart<(LONGLONG)sizeof(data)&&ReadFile(h,data,(DWORD)size.QuadPart,&bytes,NULL)
                 && !wcsncmp(data,L"Listik:",7)){
            for(n=app.notes;n;n=n->next)if(!lstrcmpW(n->id,data+7))break;
            if(n)showNote(n,TRUE);
        }
    }
    CloseHandle(h);
    if(!n)warn(NULL,TR(noLink));
}

static BOOL launch(const WCHAR *file,const WCHAR *params,const WCHAR *dir){
    return (INT_PTR)ShellExecuteW(NULL,L"open",file,params,dir,SW_SHOWNORMAL)>32;
}
static BOOL shellLink(const WCHAR *target,const WCHAR *dest){
    IShellLinkW *link=NULL;IPersistFile *persist=NULL;
    HRESULT hr=CoCreateInstance(&CLSID_ShellLink,NULL,CLSCTX_INPROC_SERVER,&IID_IShellLinkW,(void**)&link);
    if(SUCCEEDED(hr)){
        hr=IShellLinkW_SetPath(link,target);
        if(SUCCEEDED(hr))hr=IShellLinkW_QueryInterface(link,&IID_IPersistFile,(void**)&persist);
        if(SUCCEEDED(hr)){
            hr=IPersistFile_Save(persist,dest,TRUE);
            IPersistFile_Release(persist);
        }
        IShellLinkW_Release(link);
    }
    return SUCCEEDED(hr);
}
static BOOL createOnDesktop(int action){
    WCHAR target[CAP]={0},path[CAP],tail[30];
    if(!app.desktop[0])return FALSE;
    if(action==LINK){
        OPENFILENAMEW dlg={0};
        dlg.lStructSize=sizeof(dlg);dlg.lpstrFilter=TR(allFiles);
        dlg.lpstrTitle=TR(fileTitle);
        dlg.lpstrFile=target;dlg.nMaxFile=COUNT(target);
        dlg.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_FILEMUSTEXIST;
        if(!GetOpenFileNameW(&dlg))return CommDlgExtendedError()==0;
    }
    const WCHAR *base=action==NEWFOLDER?TR(newFolder):action==LINK?TR(newLink):TR(newText);
    const WCHAR *ext=action==NEWFOLDER?L"":action==LINK?L".lnk":L".txt";
    for(int k=1;k<10000;k++){
        *tail=0;if(k>1)wsprintfW(tail,L" (%d)",k);
        wsprintfW(path,L"%s\\%s%s%s",app.desktop,base,tail,ext);
        if(action==NEWFOLDER){
            if(CreateDirectoryW(path,NULL)){SHChangeNotify(SHCNE_MKDIR,SHCNF_PATHW,path,NULL);return TRUE;}
        }else{
            HANDLE h=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
            if(h!=INVALID_HANDLE_VALUE){
                CloseHandle(h);
                if(action==LINK&&!shellLink(target,path)){DeleteFileW(path);return FALSE;}
                SHChangeNotify(SHCNE_CREATE,SHCNF_PATHW,path,NULL);return TRUE;
            }
        }
        DWORD err=GetLastError();
        if(err!=ERROR_FILE_EXISTS && err!=ERROR_ALREADY_EXISTS)return FALSE;
    }
    return FALSE;
}
static BOOL desktopAction(int action){
    WCHAR path[CAP],arg[CAP],dir[MAX_PATH];
    switch(action){
    case NEWFOLDER:case LINK:case NEWTEXT:return createOnDesktop(action);
    case REFRESH:SHChangeNotify(SHCNE_UPDATEDIR,SHCNF_PATHW,app.desktop,NULL);return TRUE;
    case EXPLORER:return launch(app.desktop,NULL,NULL);
    case OPENFILES:wsprintfW(path,L"%s\\notes",app.root);return launch(path,NULL,NULL);
    case DISPLAY:return launch(L"ms-settings:display",NULL,NULL);
    case PERSONAL:return launch(L"ms-settings:personalization",NULL,NULL);
    case AUTOSTART:case SHELLNEW:return toggle(action);
    case TERMINAL:
        if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA,NULL,0,dir))){
            wsprintfW(path,L"%s\\Microsoft\\WindowsApps\\wt.exe",dir);
            wsprintfW(arg,L"-d \"%s\"",app.desktop);
            if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES && launch(path,arg,app.desktop))return TRUE;
        }
        GetSystemDirectoryW(dir,MAX_PATH);wsprintfW(path,L"%s\\cmd.exe",dir);
        return launch(path,NULL,app.desktop);
    }
    return FALSE;
}

void perform(int action,Note *n,POINT p){
    if(action>=PAPER0&&action<PAPER0+6){changeColor(n,action-PAPER0);return;}
    if(action>=INK0&&action<INK0+3){format(n,action);return;}
    switch(action){
    case PREFS:openPrefs(NULL);break;
    case CUSTOMIZE:openPrefs(n);break;
    case NEWNOTE:case COPYNOTE:
        if(!desktopCanCreate(p))break;
        if(!makeNote(p,action==COPYNOTE?n:NULL,NULL))
            warn(NULL,TR(richError));
        break;
    case SHOWONE:app.desk.pendingCreate=FALSE;showNote(n,TRUE);desktopHint();break;
    case SHOW:case HIDE:
        app.desk.pendingCreate=FALSE;
        for(Note *q=app.notes;q;q=q->next){
            if(action==HIDE)hideNote(q);else showNote(q,FALSE);
        }
        if(action==SHOW&&app.notes){showNote(app.notes,TRUE);desktopHint();}
        break;
    case PIN:setPinned(n,!n->pin);break;
    case CLOSE:hideNote(n);break;
    case TRASH:
        if(!saveText(n))return;
        if(!moveTrash(n)){warn(n->win,TR(trashError));return;}
        n->closing=TRUE;DestroyWindow(n->win);break;
    case SELECTTEXT:SendMessageW(n->edit,EM_SETSEL,0,-1);break;
    case COPYTEXT:SendMessageW(n->edit,WM_COPY,0,0);break;
    case CUTTEXT:SendMessageW(n->edit,WM_CUT,0,0);break;
    case PASTETEXT:SendMessageW(n->edit,WM_PASTE,0,0);break;
    case UNDOEDIT:SendMessageW(n->edit,EM_UNDO,0,0);break;
    case REDOEDIT:SendMessageW(n->edit,EM_REDO,0,0);break;
    case QUIT:PostMessageW(app.host,WM_CLOSE,0,0);break;
    case ABOUT:{
        WCHAR text[1600];
        wsprintfW(text,TR(aboutText),VERSION,app.keys&1?L"":TR(busy),app.keys&2?L"":TR(busy),app.root);
        MessageBoxW(NULL,text,APP,MB_ICONINFORMATION|MB_OK);break;
    }
    default:
        if(!desktopAction(action))warn(NULL,TR(commandError));
        break;
    }
}
