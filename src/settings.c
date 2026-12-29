#include "listik.h"
#include "../res/prefs.h"

const WCHAR *faceNames[5]={UI,L"Arial",L"Georgia",L"Consolas",L"Ink Free"};
static const Settings factory={REPLACE_ICONS,0,12,0,18,100,0,0,UI_AUTO};
static const TextId modes[]={TXT_replace,TXT_desktop,TXT_floating};
static const TextId inkNames[]={TXT_dark,TXT_blue,TXT_red};

void initPrefs(void){
    app.prefs=factory;
    WCHAR path[CAP];wsprintfW(path,L"%s\\settings.ini",app.root);
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)return;
    #define LOAD(field,a,b) app.prefs.field=clamp((int)GetPrivateProfileIntW(L"listik",L## #field,factory.field,path),a,b)
    LOAD(mode,0,2);LOAD(color,0,5);LOAD(face,0,4);LOAD(points,9,36);
    LOAD(radius,0,36);LOAD(opacity,45,100);LOAD(bar,0,1);LOAD(ink,0,2);LOAD(language,UI_AUTO,UI_COUNT-1);
    #undef LOAD
}

BOOL savePrefs(void){
    Settings s=app.prefs;
    WCHAR info[384],file[CAP],temp[CAP];
    wsprintfW(file,L"%s\\settings.ini",app.root);
    wsprintfW(temp,L"%s.tmp",file);
    DWORD size=(DWORD)sizeof(WCHAR)*wsprintfW(info,L"\xfeff[listik]\r\nmode=%d\r\nface=%d\r\npoints=%d\r\n"
       L"color=%d\r\nradius=%d\r\nopacity=%d\r\nbar=%d\r\nink=%d\r\nlanguage=%d\r\n",
       s.mode,s.face,s.points,s.color,s.radius,s.opacity,s.bar,s.ink,s.language);
    HANDLE f=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return FALSE;
    DWORD bytes=0;
    BOOL ok=WriteFile(f,info,size,&bytes,NULL)&&bytes==size;
    if(!CloseHandle(f))ok=FALSE;
    if(ok&&MoveFileExW(temp,file,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return TRUE;
    DeleteFileW(temp);return FALSE;
}

typedef struct {
    Settings pending;
    WCHAR id[64];
    BOOL local;
} PreferenceEdit;
static Note *findNote(PreferenceEdit *p){
    for(Note *n=app.notes;n;n=n->next)if(!lstrcmpW(n->id,p->id))return n;
    return NULL;
}
static void option(HWND h,int id,const WCHAR *s,int value){
    LRESULT index=SendDlgItemMessageW(h,id,CB_ADDSTRING,0,(LPARAM)s);
    SendDlgItemMessageW(h,id,CB_SETITEMDATA,index,value);
}
static void addLanguages(HWND h){
    option(h,ID_LANGUAGE,TR(system),UI_AUTO);
    option(h,ID_LANGUAGE,L"English",UI_ENGLISH);
    option(h,ID_LANGUAGE,L"Русский",UI_RUSSIAN);
    option(h,ID_LANGUAGE,L"Deutsch",UI_GERMAN);
    option(h,ID_LANGUAGE,L"Español",UI_SPANISH);
    option(h,ID_LANGUAGE,L"简体中文",UI_CHINESE);
}
static int valueOf(HWND h,int id){
    LRESULT i=SendDlgItemMessageW(h,id,CB_GETCURSEL,0,0);
    return (int)SendDlgItemMessageW(h,id,CB_GETITEMDATA,i,0);
}
static void selectValue(HWND h,int id,int value){
    int count=(int)SendDlgItemMessageW(h,id,CB_GETCOUNT,0,0);
    for(int i=0;i<count;i++)if((int)SendDlgItemMessageW(h,id,CB_GETITEMDATA,i,0)==value){
        SendDlgItemMessageW(h,id,CB_SETCURSEL,i,0);return;
    }
}
static void setHint(HWND h,PreferenceEdit *p){
    static const TextId help[]={
        TXT_replaceHelp,
        TXT_desktopHelp,
        TXT_floatingHelp};
    SetDlgItemTextW(h,ID_INFO,p->local?
        TR(localHelp):
        localized(help[p->pending.mode]));
}
static void updateControls(HWND h,PreferenceEdit *p){
    Settings s=p->pending;
    selectValue(h,ID_LANGUAGE,s.language);
    selectValue(h,ID_MODE,s.mode);selectValue(h,ID_FACE,s.face);
    selectValue(h,ID_SIZE,s.points);selectValue(h,ID_ANGLE,s.radius);
    selectValue(h,ID_OPACITY,s.opacity);selectValue(h,ID_TEXT,s.ink);
    CheckDlgButton(h,ID_TOOLS,s.bar?BST_CHECKED:BST_UNCHECKED);
    setHint(h,p);InvalidateRect(h,NULL,TRUE);
}
static void drawSettings(HWND h,DRAWITEMSTRUCT *item,PreferenceEdit *p){
    HDC dc=item->hDC;
    int u=GetDpiForWindow(h);
    RECT r=item->rcItem;
    Settings s=p->pending;
    FillRect(dc,&r,GetSysColorBrush(COLOR_3DFACE));
    if(item->CtlID==ID_DEMO){
        int op=s.opacity<0?app.prefs.opacity:s.opacity;
        COLORREF bg=mix(RGB(95,99,114),papers[s.color],op*255/100);
        int rad=px(s.radius<0?app.prefs.radius:s.radius,u);
        InflateRect(&r,-px(2,u),-px(2,u));
        fill(dc,r,bg,rad);
        HFONT caption=font(UI,px(12,u),500);
        RECT line=r;line.left+=px(18,u);line.top+=px(6,u);line.bottom=line.top+px(23,u);
        label(dc,caption,line,p->local?TR(thisNote):TR(newNotes),mix(bg,inks[0],185),DT_LEFT);
        DeleteObject(caption);
        HFONT type=font(faceNames[s.face],MulDiv(s.points,u,72),400);
        line.top=line.bottom;line.right-=px(12,u);line.bottom=r.bottom-px(6,u);
        label(dc,type,line,TR(preview),inks[s.ink],DT_LEFT);
        DeleteObject(type);
    }else if(item->CtlID>=ID_COLOR_FIRST&&item->CtlID<ID_COLOR_FIRST+6){
        int i=item->CtlID-ID_COLOR_FIRST;
        int side=min(width(r),height(r))-px(4,u);
        RECT b=box((r.left+r.right-side)/2,(r.top+r.bottom-side)/2,side,side);
        fill(dc,b,i==s.color?RGB(39,90,160):RGB(170,171,174),side);
        int k=i==s.color?px(2,u):1;
        InflateRect(&b,-k,-k);fill(dc,b,papers[i],side);
        if(i==s.color){
            HFONT f=font(ICONS,px(13,u),400);label(dc,f,b,L"\xe73e",inks[0],DT_CENTER);DeleteObject(f);
        }
        if(item->itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
    }
}
static BOOL commitSettings(HWND h,PreferenceEdit *p){
    Settings s=p->pending;
    if(p->local){
        Note *n=findNote(p);
        if(!n)return TRUE;
        BOOL apply=IsDlgButtonChecked(h,ID_INHERIT)==BST_CHECKED;
        n->radius=s.radius;n->opacity=s.opacity;
        if(apply||!GetWindowTextLengthW(n->edit))
            changeTextStyle(n,s.face,s.points,TRUE);
        changeColor(n,s.color);updateSurface(n);
        return saveText(n);
    }
    Settings prev=app.prefs;
    app.prefs=s;
    if(!savePrefs()){
        app.prefs=prev;
        warn(h,TR(savePrefsError));
        return FALSE;
    }
    if(prev.language!=s.language)refreshLanguage();
    for(Note *n=app.notes;n;n=n->next)updateSurface(n);
    if(prev.mode!=s.mode)desktopRefresh();
    return TRUE;
}

static INT_PTR CALLBACK prefsProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    PreferenceEdit *p=(PreferenceEdit*)GetWindowLongPtrW(h,DWLP_USER);
    if(msg==WM_INITDIALOG){
        p=(PreferenceEdit*)lp;
        SetWindowLongPtrW(h,DWLP_USER,(LONG_PTR)p);app.panel=h;
        SendMessageW(h,WM_SETICON,ICON_SMALL,(LPARAM)app.icon);
        SetWindowTextW(h,TR(preferences));
        SetDlgItemTextW(h,ID_LANGUAGE_LABEL,TR(language));
        SetDlgItemTextW(h,ID_MODE_LABEL,TR(mode));
        SetDlgItemTextW(h,ID_PAPER_LABEL,TR(paper));
        SetDlgItemTextW(h,ID_FONT_LABEL,TR(font));
        SetDlgItemTextW(h,ID_RADIUS_LABEL,TR(radius));
        SetDlgItemTextW(h,ID_OPACITY_LABEL,TR(opacity));
        SetDlgItemTextW(h,ID_TEXT_LABEL,TR(ink));
        SetDlgItemTextW(h,ID_TOOLS,TR(toolbar));
        SetDlgItemTextW(h,ID_INHERIT,TR(applyFont));
        SetDlgItemTextW(h,ID_DEFAULTS,TR(reset));
        SetDlgItemTextW(h,IDOK,TR(save));
        SetDlgItemTextW(h,IDCANCEL,TR(cancel));
        for(int i=0;i<6;i++)SetDlgItemTextW(h,ID_COLOR_FIRST+i,localized(paperNames[i]));
        addLanguages(h);
        if(p->local){
            ShowWindow(GetDlgItem(h,ID_LANGUAGE_LABEL),SW_HIDE);
            ShowWindow(GetDlgItem(h,ID_LANGUAGE),SW_HIDE);
            SetWindowTextW(h,TR(custom));
            SetDlgItemTextW(h,ID_MODE_LABEL,TR(oneOnly));
            ShowWindow(GetDlgItem(h,ID_MODE),SW_HIDE);
            ShowWindow(GetDlgItem(h,ID_TEXT_LABEL),SW_HIDE);
            ShowWindow(GetDlgItem(h,ID_TEXT),SW_HIDE);
            ShowWindow(GetDlgItem(h,ID_TOOLS),SW_HIDE);
            SetDlgItemTextW(h,ID_DEFAULTS,TR(defaults));
            option(h,ID_ANGLE,TR(inherit),-1);
            option(h,ID_OPACITY,TR(inherit),-1);
        }else ShowWindow(GetDlgItem(h,ID_INHERIT),SW_HIDE);
        for(int i=0;i<3;i++){option(h,ID_MODE,localized(modes[i]),i);option(h,ID_TEXT,localized(inkNames[i]),i);}
        for(int i=0;i<5;i++)option(h,ID_FACE,faceNames[i],i);
        WCHAR text[48];
        for(int i=9;i<=36;i++){
            wsprintfW(text,TR(unit),i);option(h,ID_SIZE,text,i);
        }
        for(int i=0;i<=36;i++){
            if(!i)lstrcpyW(text,TR(square));
            else wsprintfW(text,L"%d",i);
            option(h,ID_ANGLE,text,i);
        }
        for(int i=100;i>=45;i--){
            wsprintfW(text,L"%d %%",i);option(h,ID_OPACITY,text,i);
        }
        updateControls(h,p);
        POINT pos;GetCursorPos(&pos);
        RECT b;GetWindowRect(h,&b);
        RECT a=workArea(pos);
        SetWindowPos(h,HWND_TOP,(a.left+a.right-width(b))/2,(a.top+a.bottom-height(b))/2,
            0,0,SWP_NOSIZE|SWP_NOACTIVATE);
        PostMessageW(h,WM_APP+51,0,0);
        return TRUE;
    }
    if(!p)return FALSE;
    if(msg==WM_APP+51){
        if(app.panel==h && !IsWindowVisible(h))ShowWindow(h,SW_SHOW);
        return TRUE;
    }
    if(msg==WM_DRAWITEM){drawSettings(h,(DRAWITEMSTRUCT*)lp,p);return TRUE;}
    if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg==WM_DESTROY){app.panel=NULL;return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(wp);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(id==IDOK){if(commitSettings(h,p))EndDialog(h,IDOK);return TRUE;}
    if(id==ID_DEFAULTS){
        int language=p->pending.language;
        p->pending=p->local?app.prefs:factory;
        p->pending.language=language;
        if(p->local){
            p->pending.radius=p->pending.opacity=-1;
            CheckDlgButton(h,ID_INHERIT,BST_CHECKED);
        }
        updateControls(h,p);return TRUE;
    }
    if(id>=ID_COLOR_FIRST && id<ID_COLOR_FIRST+6){
        p->pending.color=id-ID_COLOR_FIRST;
        for(int i=0;i<6;i++)InvalidateRect(GetDlgItem(h,ID_COLOR_FIRST+i),NULL,FALSE);
    }else if(HIWORD(wp)==CBN_SELCHANGE){
        Settings *s=&p->pending;
        if(!p->local)s->language=valueOf(h,ID_LANGUAGE);
        s->mode=valueOf(h,ID_MODE);s->face=valueOf(h,ID_FACE);s->points=valueOf(h,ID_SIZE);
        s->radius=valueOf(h,ID_ANGLE);s->opacity=valueOf(h,ID_OPACITY);s->ink=valueOf(h,ID_TEXT);
        if(p->local&&(id==ID_FACE||id==ID_SIZE))CheckDlgButton(h,ID_INHERIT,BST_CHECKED);
        setHint(h,p);
    }else if(id==ID_TOOLS)p->pending.bar=IsDlgButtonChecked(h,ID_TOOLS)==BST_CHECKED;
    else return FALSE;
    InvalidateRect(GetDlgItem(h,ID_DEMO),NULL,FALSE);return TRUE;
}

void openPrefs(Note *n){
    if(app.panel){SetForegroundWindow(app.panel);return;}
    PreferenceEdit p={0};p.pending=app.prefs;
    if(n){
        p.local=TRUE;lstrcpyW(p.id,n->id);
        p.pending.face=n->face;p.pending.points=n->points;p.pending.color=n->color;
        p.pending.radius=n->radius;p.pending.opacity=n->opacity;
    }
    INT_PTR result=DialogBoxParamW(app.inst,MAKEINTRESOURCEW(ID_PREFS),NULL,prefsProc,(LPARAM)&p);
    if(result==-1)warn(NULL,TR(settingsError));
}

static void welcomeLabels(HWND h){
    int lang=valueOf(h,ID_LANGUAGE);
    SetWindowTextW(h,translation(TXT_welcome,lang));
    SetDlgItemTextW(h,ID_LANGUAGE_LABEL,translation(TXT_language,lang));
    SetDlgItemTextW(h,ID_GUIDE,translation(TXT_guide,lang));
    SetDlgItemTextW(h,ID_MOVE_GUIDE,translation(TXT_moveGuide,lang));
    SetDlgItemTextW(h,ID_NEW_GUIDE,translation(TXT_newNote,lang));
    SetDlgItemTextW(h,ID_MENU_GUIDE,translation(TXT_menuGuide,lang));
    SetDlgItemTextW(h,IDOK,translation(TXT_begin,lang));
    SetDlgItemTextW(h,IDCANCEL,translation(TXT_later,lang));
    InvalidateRect(GetDlgItem(h,ID_DEMO),NULL,TRUE);
}

static INT_PTR CALLBACK welcomeProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        addLanguages(h);selectValue(h,ID_LANGUAGE,app.prefs.language);
        welcomeLabels(h);return TRUE;
    }
    if(msg==WM_DRAWITEM && wp==ID_DEMO){
        DRAWITEMSTRUCT *item=(DRAWITEMSTRUCT*)lp;
        HDC dc=item->hDC;
        RECT r=item->rcItem;
        int dpi=GetDpiForWindow(h);
        FillRect(dc,&r,GetSysColorBrush(COLOR_3DFACE));
        InflateRect(&r,-2,-2);
        fill(dc,r,RGB(26,39,65),px(16,dpi));
        int size=px(34,dpi);
        DrawIconEx(dc,px(16,dpi),(r.bottom-size)/2,app.icon,size,size,0,NULL,DI_NORMAL);
        r.left+=px(62,dpi);
        const WCHAR *headline=translation(TXT_greeting,valueOf(h,ID_LANGUAGE));
        HFONT f=font(UI,px(19,dpi),600);
        label(dc,f,r,headline,RGB(255,244,181),DT_LEFT);
        DeleteObject(f);return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(wp)==ID_LANGUAGE && HIWORD(wp)==CBN_SELCHANGE){
        welcomeLabels(h);return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL))){
        app.prefs.language=valueOf(h,ID_LANGUAGE);
        if(!savePrefs())warn(h,TR(savePrefsError));
        refreshLanguage();
        EndDialog(h,msg==WM_CLOSE?IDCANCEL:LOWORD(wp));return TRUE;
    }
    return FALSE;
}

// Only called on interactive launches with an empty note store.
int welcome(void){
    WCHAR path[CAP];wsprintfW(path,L"%s\\settings.ini",app.root);
    if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES)return 0;
    return (int)DialogBoxParamW(app.inst,MAKEINTRESOURCEW(ID_WELCOME),NULL,welcomeProc,0);
}
