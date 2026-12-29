#include "listik.h"

/* Windows owns the Show desktop icons setting. Persistent n->hidden only
   records explicit user actions. Visibility changes never close RichEdit. */
BOOL wantsWidget(int mode,int state,BOOL hidden){
    if(hidden)return FALSE;
    if(mode==FLOATING)return TRUE;
    return state!=DESK_UNAVAILABLE && (mode==DESKTOP_ALWAYS||state==ICONS_HIDDEN);
}

static HWND desktopRoot(HWND *view,HWND *list){
    HWND w=GetShellWindow(),worker=NULL;
    for(;;){
        if(w && IsWindowVisible(w)){
            HWND def=FindWindowExW(w,NULL,L"SHELLDLL_DefView",NULL);
            if(def && IsWindowVisible(def)){
                HWND icons=FindWindowExW(def,NULL,L"SysListView32",NULL);
                if(icons){
                    *view=def;*list=icons;return w;
                }
            }
        }
        worker=FindWindowExW(NULL,worker,L"WorkerW",NULL);
        if(!worker)return NULL;
        w=worker;
    }
}

static void CALLBACK desktopEvent(HWINEVENTHOOK event,DWORD kind,HWND w,LONG obj,LONG item,
                                  DWORD thread,DWORD time){
    (void)event;(void)thread;(void)time;
    if(obj!=OBJID_WINDOW||item!=CHILDID_SELF||!app.host||app.exiting)return;
    Desktop *d=&app.desk;
    if(w==d->list||w==d->view||w==d->root){
        PostMessageW(app.host,WM_DESKUPDATE,kind,0);
    }
}
void desktopStop(void){
    if(app.desk.events)UnhookWinEvent(app.desk.events);
    app.desk.events=NULL;
    app.desk.thread=0;
    if(app.host){
        KillTimer(app.host,DESK_RETRY);
        KillTimer(app.host,DESK_REFRESH);
        KillTimer(app.host,DESK_FALLBACK);
    }
}

void desktopObserve(void){
    Desktop *d=&app.desk;
    HWND view=NULL,list=NULL,root=desktopRoot(&view,&list);
    DWORD pid=0,thread=list?GetWindowThreadProcessId(list,&pid):0;
    if(thread!=d->thread || d->list!=list || !d->events){
        desktopStop();
        d->thread=thread;
        if(thread && pid){
            // Only observe the desktop shell thread. No callback DLL in Explorer.
            d->events=SetWinEventHook(EVENT_OBJECT_DESTROY,EVENT_OBJECT_HIDE,NULL,desktopEvent,
                pid,thread,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
            if(!d->events && app.host)SetTimer(app.host,DESK_FALLBACK,1200,NULL);
        }
    }
    d->root=root;d->view=view;d->list=list;
    // The list keeps its handle even when the desktop has zero files.
    d->state=list && IsWindow(list)?
        ((GetWindowLongPtrW(list,GWL_STYLE)&WS_VISIBLE)?ICONS_VISIBLE:ICONS_HIDDEN):DESK_UNAVAILABLE;
    if(app.host){
        if(d->state!=DESK_UNAVAILABLE){
            KillTimer(app.host,DESK_RETRY);d->retries=0;
        }else{
            SetTimer(app.host,DESK_RETRY,d->retries<12?350:4000,NULL);
            if(d->retries<12)d->retries++;
        }
    }
}

void desktopPlace(Note *n,RECT r){
    POINT pt={r.left,r.top};
    if(n->attached)ScreenToClient(GetParent(n->win),&pt);
    SetWindowPos(n->win,NULL,pt.x,pt.y,width(r),height(r),SWP_NOZORDER|SWP_NOACTIVATE);
}

static BOOL bindWindow(Note *n,HWND parent){
    HWND w=n->win;
    if((n->attached && GetParent(w)==parent && parent)||(!n->attached && !parent))return TRUE;
    RECT rect=n->rect;
    if(!n->attached||IsWindow(GetParent(w)))GetWindowRect(w,&rect);
    LONG_PTR style=GetWindowLongPtrW(w,GWL_STYLE);
    n->placing=TRUE;
    if(style&WS_VISIBLE)ShowWindow(w,SW_HIDE);
    style &= ~WS_VISIBLE;
    // A redirected surface allocated for a top-level popup may stay blank
    // under the shell. Release it before changing the parent and make a
    // fresh surface in the destination window tree.
    LONG_PTR ex=GetWindowLongPtrW(w,GWL_EXSTYLE);
    SetWindowLongPtrW(w,GWL_EXSTYLE,ex & ~(LONG_PTR)WS_EX_LAYERED);
    if(parent){
        SetWindowPos(w,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        SetWindowLongPtrW(w,GWL_STYLE,(style & ~WS_POPUP)|WS_CHILD|WS_CLIPSIBLINGS);
    }
    SetLastError(0);
    HWND old=SetParent(w,parent);
    if(!old && GetLastError()){
        SetWindowLongPtrW(w,GWL_STYLE,style);
        SetWindowLongPtrW(w,GWL_EXSTYLE,ex);
        updateSurface(n);
        n->placing=FALSE;
        return FALSE;
    }
    n->attached=parent!=NULL;
    if(!parent)SetWindowLongPtrW(w,GWL_STYLE,(style & ~(WS_CHILD|WS_CLIPSIBLINGS))|WS_POPUP);
    LONG_PTR dest=GetWindowLongPtrW(w,GWL_EXSTYLE)|WS_EX_LAYERED;
    if(parent)dest &= ~(LONG_PTR)(WS_EX_TOOLWINDOW|WS_EX_TOPMOST);
    else dest |= WS_EX_TOOLWINDOW;
    SetWindowLongPtrW(w,GWL_EXSTYLE,dest);
    POINT p={rect.left,rect.top};if(parent)ScreenToClient(parent,&p);
    SetWindowPos(w,parent?HWND_TOP:(n->pin?HWND_TOPMOST:HWND_NOTOPMOST),
        p.x,p.y,width(rect),height(rect),SWP_NOACTIVATE|SWP_FRAMECHANGED);
    n->placing=FALSE;
    updateSurface(n);
    return TRUE;
}

void desktopUpdateNote(Note *n,BOOL focus){
    if(!n||n->closing||n->loading||n->placing||!IsWindow(n->win))return;
    Desktop *d=&app.desk;
    if(n->quick&&(n->hidden||wantsWidget(app.prefs.mode,d->state,FALSE))){
        n->quick=FALSE;refreshTooltips(n);
    }
    BOOL show=n->quick||wantsWidget(app.prefs.mode,d->state,n->hidden);
    HWND parent=(n->quick||app.prefs.mode==FLOATING)?NULL:d->view;
    HWND w=n->win;
    if(!show){
        if(GetWindowLongPtrW(w,GWL_STYLE)&WS_VISIBLE){
            if(GetCapture()==w)ReleaseCapture();
            n->over=n->active=FALSE;n->pressed=n->hover=-1;
            ShowWindow(w,SW_HIDE);
        }
        // Keep a live editor when Explorer temporarily disappears.
        if(!parent && n->attached)bindWindow(n,NULL);
        return;
    }
    if(!bindWindow(n,parent)){
        if(!app.warning && d->retries==0){
            d->retries=1;
            warn(NULL,TR(attachError));
        }
        return;
    }
    if(n->attached){
        if(!(GetWindowLongPtrW(w,GWL_STYLE)&WS_VISIBLE)||focus)
            SetWindowPos(w,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
        if(focus && GetForegroundWindow()==d->root)SetFocus(n->edit);
    }else{
        if(IsIconic(w))ShowWindow(w,SW_RESTORE);
        if(!IsWindowVisible(w)||focus)ShowWindow(w,focus?SW_SHOW:SW_SHOWNOACTIVATE);
        if(!IsWindowVisible(w))ShowWindow(w,SW_SHOWNOACTIVATE);
        if(focus){SetForegroundWindow(w);SetFocus(n->edit);}
    }
    InvalidateRect(w,NULL,FALSE);
}

void desktopRestore(void){
    if(app.desk.switching||app.exiting)return;
    app.desk.switching=TRUE;
    if(!wantsWidget(app.prefs.mode,app.desk.state,FALSE))cancelMenu();
    for(Note *n=app.notes;n;n=n->next)desktopUpdateNote(n,FALSE);
    app.desk.switching=FALSE;
    if(app.desk.pendingCreate && wantsWidget(app.prefs.mode,app.desk.state,FALSE)){
        app.desk.pendingCreate=FALSE;
        // Skip any foreground activation during a shell notification.
        POINT p=app.desk.pendingPoint;
        app.desk.passive=TRUE;
        Note *n=makeNote(p,NULL,NULL);
        app.desk.passive=FALSE;
        if(!n)warn(NULL,TR(createError));
    }
}
void desktopRefresh(void){
    if(app.exiting)return;
    desktopObserve();
    desktopRestore();
}
void desktopOnChange(void){
    desktopRefresh();
    if(app.host)SetTimer(app.host,DESK_REFRESH,180,NULL);
}
void desktopTimer(UINT id){
    if(id==DESK_REFRESH||id==DESK_RETRY)KillTimer(app.host,id);
    if(id==DESK_REFRESH||id==DESK_RETRY||id==DESK_FALLBACK)desktopRefresh();
}
#ifndef LISTIK_TEST
// A tray launch can supply SW_HIDE for the process's first window. Explicitly
// show the hint so its modal loop can always be dismissed by the user.
static HRESULT CALLBACK hintEvent(HWND w,UINT msg,WPARAM wp,LPARAM lp,LONG_PTR ctx){
    (void)wp;(void)lp;(void)ctx;
    if(msg==TDN_CREATED)ShowWindow(w,SW_SHOWNORMAL);
    return S_OK;
}
#endif
void desktopHint(void){
    if(app.prefs.mode==FLOATING||wantsWidget(app.prefs.mode,app.desk.state,FALSE))return;
    if(app.warning)return;
    app.warning=TRUE;
#ifndef LISTIK_TEST
    BOOL icons=app.desk.state==ICONS_VISIBLE;
    const WCHAR *headline=icons?TR(showTitle):TR(waiting);
    const WCHAR *body=icons?
        TR(showHelp):
        TR(waitingHelp);
    TASKDIALOGCONFIG t={0};t.cbSize=sizeof(t);
    t.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_USE_HICON_MAIN;
    t.hMainIcon=app.icon;t.pszWindowTitle=APP;
    t.pszMainInstruction=headline;t.pszContent=body;
    t.pfCallback=hintEvent;
    t.dwCommonButtons=TDCBF_OK_BUTTON;t.cxWidth=252;
    if(FAILED(TaskDialogIndirect(&t,NULL,NULL,NULL)))
        MessageBoxW(NULL,body,headline,MB_OK|MB_ICONINFORMATION|MB_SETFOREGROUND);
#endif
    app.warning=FALSE;
}
BOOL desktopCanCreate(POINT p){
    if(wantsWidget(app.prefs.mode,app.desk.state,FALSE)){
        app.desk.pendingCreate=FALSE;return TRUE;
    }
    app.desk.pendingCreate=TRUE;app.desk.pendingPoint=p;
    desktopHint();
    return FALSE;
}
