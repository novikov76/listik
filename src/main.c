#include "listik.h"
#include <shellscalingapi.h>

App app;
static const WCHAR *const translations[TXT_COUNT][UI_COUNT-1]={
#define STRING(key,en,ru,de,es,zh) {L##en,L##ru,L##de,L##es,L##zh},
#include "strings.inc"
#undef STRING
};

const WCHAR *translation(TextId id,int language){
    if(language==UI_AUTO){
        switch(PRIMARYLANGID(GetUserDefaultUILanguage())){
        case LANG_RUSSIAN: language=UI_RUSSIAN;break;
        case LANG_GERMAN: language=UI_GERMAN;break;
        case LANG_SPANISH: language=UI_SPANISH;break;
        case LANG_CHINESE: language=UI_CHINESE;break;
        default: language=UI_ENGLISH;break;
        }
    }
    return translations[id][language>UI_AUTO&&language<UI_COUNT?language-1:0];
}
const WCHAR *localized(TextId id){
    return translation(id,app.prefs.language);
}

RECT workArea(POINT p){
    MONITORINFO m={0};m.cbSize=sizeof(m);
    GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&m);
    return m.rcWork;
}
UINT monitorDpi(POINT p){
    UINT x=96,y=96;
    GetDpiForMonitor(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),MDT_EFFECTIVE_DPI,&x,&y);
    return x;
}
RECT fit(RECT r,RECT area){
    int w=min(width(r),width(area)),h=min(height(r),height(area));
    return box(clamp(r.left,area.left,area.right-w),clamp(r.top,area.top,area.bottom-h),w,h);
}
void warn(HWND owner,const WCHAR *s){
    if(app.warning)return;
    app.warning=TRUE;
#ifdef LISTIK_TEST
    (void)owner; OutputDebugStringW(s);
#else
    MessageBoxW(owner,s,APP,MB_ICONWARNING|MB_OK);
#endif
    app.warning=FALSE;
}
HFONT font(const WCHAR *name,int size,int weight){
    return CreateFontW(-size,0,0,0,weight,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,name);
}
void label(HDC dc,HFONT f,RECT r,const WCHAR *text,COLORREF color,UINT align){
    HFONT prev=SelectObject(dc,f);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    DrawTextW(dc,text,-1,&r,DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|align);
    SelectObject(dc,prev);
}
void fill(HDC dc,RECT r,COLORREF color,int radius){
    HBRUSH b=GetStockObject(DC_BRUSH);
    SetDCBrushColor(dc,color);
    if(radius>0){
        HGDIOBJ prev=SelectObject(dc,b),pen=SelectObject(dc,GetStockObject(NULL_PEN));
        RoundRect(dc,r.left,r.top,r.right+1,r.bottom+1,radius*2,radius*2);
        SelectObject(dc,prev);SelectObject(dc,pen);
    }else FillRect(dc,&r,b);
}
BOOL darkMode(void){
    DWORD light=0,size=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,NULL,&light,&size);
    return !light;
}

#ifndef LISTIK_TEST
static BOOL tray(DWORD action){
    NOTIFYICONDATAW t={0};t.cbSize=sizeof(t);t.hWnd=app.host;t.uID=1;
    t.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;t.uCallbackMessage=WM_TRAY;t.hIcon=app.icon;
    lstrcpyW(t.szTip,TR(trayTip));
    return Shell_NotifyIconW(action,&t);
}
static void openAtCursor(BOOL menu){
    POINT p;GetCursorPos(&p);
    if(menu){SetForegroundWindow(app.host);startMenu(ROOT,NULL,p);}
    else perform(NEWNOTE,NULL,p);
}

static LRESULT CALLBACK hostProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(app.taskbar&&m==app.taskbar){
        tray(NIM_ADD);desktopOnChange();return 0;
    }
    switch(m){
    case WM_DESKUPDATE:
        desktopOnChange();
        if(lp==1 && !app.exiting)loadAll();
        return 0;
    case WM_TIMER:
        if(wp==51){KillTimer(w,51);PostMessageW(w,WM_CLOSE,0,0);return 0;}
        desktopTimer((UINT)wp);return 0;
    case WM_NEWSHEET:openAtCursor(FALSE);return 0;
    case WM_SHELLNEW:newFromExplorer();return 0;
    case WM_TRAY:
        if(lp==WM_LBUTTONUP || lp==NIN_SELECT || lp==NIN_KEYSELECT)openAtCursor(FALSE);
        if(lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU)openAtCursor(TRUE);
        return 0;
    case WM_HOTKEY:openAtCursor(wp==1);return 0;
    case WM_COPYDATA:{
        const COPYDATASTRUCT *d=(const COPYDATASTRUCT*)lp;
        if(!d||d->dwData!=10||d->cbData<2||d->cbData>CAP*sizeof(WCHAR)||d->cbData%2||app.busy)return 0;
        WCHAR file[CAP]={0};memcpy(file,d->lpData,d->cbData);file[CAP-1]=0;
        POINT p;GetCursorPos(&p);
        openLinkFile(file,p);return 1;
    }
    case WM_QUERYENDSESSION:return saveAll();
    case WM_ENDSESSION:if(!wp)return 0;break;
    case WM_CLOSE:{
        if(app.panel){SendMessageW(app.panel,WM_CLOSE,0,0);SetTimer(w,51,150,NULL);return 0;}
        if(!saveAll())return 0;
        app.exiting=TRUE;desktopStop();cancelMenu();
        while(app.notes)DestroyWindow(app.notes->win);
        DestroyWindow(w);return 0;
    }
    case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:
        if(!app.host)return 0;
        desktopOnChange();
        for(Note *n=app.notes;n;n=n->next){
            RECT r;GetWindowRect(n->win,&r);
            if(IsIconic(n->win))continue;
            POINT p={r.left,r.top};
            RECT q=fit(r,workArea(p));
            if(!EqualRect(&r,&q))desktopPlace(n,q);
        }
        return 0;
    case WM_DESTROY:
        desktopStop();tray(NIM_DELETE);UnregisterHotKey(w,1);UnregisterHotKey(w,2);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,m,wp,lp);
}

int WINAPI wWinMain(HINSTANCE inst,HINSTANCE prev,LPWSTR cmd,int show){
    (void)prev;(void)cmd;(void)show;
    app.inst=inst;
    int argc=0;WCHAR **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(argc==2 && (!lstrcmpiW(argv[1],L"--enable-shell") || !lstrcmpiW(argv[1],L"--disable-shell"))){
        BOOL enable=!lstrcmpiW(argv[1],L"--enable-shell");
        LocalFree(argv);
        if(!initStore(FALSE))return 1;
        initPrefs();
        return setShellNew(enable)?0:1;
    }
    BOOL shellNew=argc>=2&&!lstrcmpiW(argv[1],L"--shell-new");
    BOOL startup=argc>1&&!lstrcmpiW(argv[1],L"--startup");
    BOOL fresh=argc==2&&!lstrcmpiW(argv[1],L"--new");
    const WCHAR *file=argc==3&&!lstrcmpiW(argv[1],L"--file")?argv[2]:NULL;
    HANDLE mutex=CreateMutexW(NULL,FALSE,INSTANCE_NAME);
    if(mutex&&GetLastError()==ERROR_ALREADY_EXISTS){
        HWND other=FindWindowW(HOST,NULL);
#ifndef LISTIK_PROBE
        if(!other && !startup){
            HWND legacy=FindWindowW(L"Listik.Host.01",NULL);
            if(legacy && MessageBoxW(NULL,TR(oldVersion),APP,MB_YESNO|MB_ICONQUESTION)==IDYES){
                DWORD pid=0;GetWindowThreadProcessId(legacy,&pid);
                HANDLE prior=OpenProcess(SYNCHRONIZE,FALSE,pid);
                if(prior){
                    PostMessageW(legacy,WM_CLOSE,0,0);
                    DWORD status=WaitForSingleObject(prior,5000);
                    CloseHandle(prior);
                    if(status==WAIT_OBJECT_0)goto start;
                }
                warn(NULL,TR(closeFirst));
            }
        }
#endif
        if(other){
            DWORD pid;GetWindowThreadProcessId(other,&pid);AllowSetForegroundWindow(pid);
            if(file){
                COPYDATASTRUCT d={10,(lstrlenW(file)+1)*sizeof(WCHAR),(PVOID)file};
                SendMessageTimeoutW(other,WM_COPYDATA,0,(LPARAM)&d,SMTO_ABORTIFHUNG,3000,NULL);
            }else if(!startup)PostMessageW(other,shellNew?WM_SHELLNEW:WM_NEWSHEET,0,0);
        }
        CloseHandle(mutex);LocalFree(argv);return 0;
    }
#ifndef LISTIK_PROBE
start:
#endif
    ;
    HRESULT ole=OleInitialize(NULL);
    INITCOMMONCONTROLSEX ctls={sizeof(ctls),ICC_WIN95_CLASSES};InitCommonControlsEx(&ctls);
    app.icon=LoadIconW(inst,MAKEINTRESOURCEW(ID_ICON));
    if(!initStore(FALSE)){warn(NULL,TR(storageError));return 1;}
    initPrefs();
    if(toggleEnabled(SHELLNEW))updateShellLabel();
    SHGetFolderPathW(NULL,CSIDL_DESKTOPDIRECTORY,NULL,0,app.desktop);
    WNDCLASSEXW c={0};c.cbSize=sizeof(c);
    c.hInstance=inst;c.lpszClassName=HOST;c.lpfnWndProc=hostProc;c.hIcon=app.icon;
    RegisterClassExW(&c);registerPaper();registerMenu();
    app.taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    app.host=CreateWindowExW(WS_EX_TOOLWINDOW,HOST,APP,WS_POPUP,0,0,0,0,NULL,NULL,inst,NULL);
    if(!app.host||!tray(NIM_ADD)){warn(NULL,TR(trayError));return 1;}
#ifndef LISTIK_PROBE
    if(RegisterHotKey(app.host,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'M'))app.keys|=1;
    if(RegisterHotKey(app.host,2,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'N'))app.keys|=2;
#else
    app.keys=3;
#endif
    desktopObserve();
    int existing=loadAll();
    if(file){POINT p;GetCursorPos(&p);openLinkFile(file,p);}
    else if(shellNew)newFromExplorer();
    else if(fresh){
        POINT p;GetCursorPos(&p);
        if(wantsWidget(app.prefs.mode,app.desk.state,FALSE))perform(NEWNOTE,NULL,p);
        else {app.desk.pendingPoint=p;app.desk.pendingCreate=TRUE;}
    }
    else if(!startup){
        if(!existing){
            int choice=welcome();
            if(choice==IDOK)newFromExplorer();
            else if(choice!=IDCANCEL)openAtCursor(FALSE);
        }
        else{
            Note *first=app.notes;
            while(first&&first->hidden)first=first->next;
            if(first){
                desktopUpdateNote(first,TRUE);
                if(!wantsWidget(app.prefs.mode,app.desk.state,FALSE))desktopHint();
            }else openAtCursor(TRUE);
        }
    }
    if(app.keys!=3&&!startup&&!fresh&&!shellNew)warn(NULL,TR(keysBusy));
    LocalFree(argv);
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    if(app.rich)FreeLibrary(app.rich);
    if(SUCCEEDED(ole))OleUninitialize();
    if(mutex)CloseHandle(mutex);
    return 0;
}
#endif

void refreshLanguage(void){
#ifndef LISTIK_TEST
    if(app.host){
        SetWindowTextW(app.host,APP);
        tray(NIM_MODIFY);
    }
    if(toggleEnabled(SHELLNEW)&&!updateShellLabel())warn(app.panel,TR(shellError));
#endif
    for(Note *n=app.notes;n;n=n->next){
        SetWindowTextW(n->win,APP);
        refreshTooltips(n);
        InvalidateRect(n->edit,NULL,TRUE);
        InvalidateRect(n->win,NULL,FALSE);
    }
}
