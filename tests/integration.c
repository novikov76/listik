#define LISTIK_TEST
#include "../src/main.c"
#include "../src/store.c"
#include "../src/note.c"
#include "../src/menu.c"
#include "../src/shell.c"
#include "../src/desktop.c"
#include "../src/settings.c"
#include <stdio.h>

static FILE *logfile;
#define CHECK(test) do{BOOL success=!!(test);fprintf(logfile,"%s  %s at %d\n",success?"PASS":"FAIL",#test,__LINE__);fflush(logfile);if(!success)return 1;}while(0)

static void bmp(HDC dc,int w,int h,const WCHAR *name){
    HDC back=CreateCompatibleDC(dc);
    BITMAPINFO b={0};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    b.bmiHeader.biWidth=w;b.bmiHeader.biHeight=-h;
    b.bmiHeader.biBitCount=32;b.bmiHeader.biPlanes=1;
    BYTE *data;HBITMAP image=CreateDIBSection(dc,&b,DIB_RGB_COLORS,(void**)&data,NULL,0);
    HGDIOBJ prev=SelectObject(back,image);
    BitBlt(back,0,0,w,h,dc,0,0,SRCCOPY);GdiFlush();
    BITMAPFILEHEADER f={0};f.bfType=0x4d42;
    f.bfOffBits=sizeof(f)+sizeof(BITMAPINFOHEADER);f.bfSize=f.bfOffBits+w*h*4;
    FILE *file=_wfopen(name,L"wb");
    if(file){fwrite(&f,sizeof(f),1,file);fwrite(&b.bmiHeader,sizeof(BITMAPINFOHEADER),1,file);
        fwrite(data,w*h*4,1,file);fclose(file);}
    SelectObject(back,prev);DeleteObject(image);DeleteDC(back);
}
static void previewNote(Note *n,const WCHAR *file,HDC target,int x,int y){
    RECT r;GetClientRect(n->win,&r);
    HDC screen=GetDC(NULL),dc=CreateCompatibleDC(screen);
    HBITMAP image=CreateCompatibleBitmap(screen,r.right,r.bottom);
    HGDIOBJ prev=SelectObject(dc,image);ReleaseDC(NULL,screen);
    SheetBitmap paper={0};
    n->active=TRUE;
    if(!composePaper(n,&paper,r.right,r.bottom)){n->active=FALSE;SelectObject(dc,prev);DeleteObject(image);DeleteDC(dc);return;}
    n->active=FALSE;
    if(target)BitBlt(dc,0,0,r.right,r.bottom,target,x,y,SRCCOPY);
    else fill(dc,r,RGB(44,55,75),0);
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    GdiAlphaBlend(dc,0,0,r.right,r.bottom,paper.dc,0,0,r.right,r.bottom,blend);
    freeBitmap(&paper);
    RECT ed;GetWindowRect(n->edit,&ed);
    MapWindowPoints(NULL,n->win,(POINT*)&ed,2);
    int save=SaveDC(dc);
    IntersectClipRect(dc,ed.left,ed.top,ed.right,ed.bottom);
    SetViewportOrgEx(dc,ed.left,ed.top,NULL);
    SendMessageW(n->edit,WM_PRINTCLIENT,(WPARAM)dc,PRF_CLIENT|PRF_ERASEBKGND);
    RestoreDC(dc,save);
    if(file)bmp(dc,r.right,r.bottom,file);
    if(target){
        BitBlt(target,x,y,r.right,r.bottom,dc,0,0,SRCCOPY);
    }
    SelectObject(dc,prev);DeleteObject(image);DeleteDC(dc);
}
// Draw the same GDI widgets on a fixed test background. No desktop capture.
static void composite(Menu *m,uint32_t *dst,int stride,int x,int y){
    for(int row=0;row<m->h;row++){
        for(int col=0;col<m->w;col++){
            uint32_t src=m->pixels[row*m->w+col];
            uint32_t *p=dst+(y+row-m->shadow)*stride+x+col-m->shadow;
            int a=255-(src>>24);
            uint32_t v=src&0xffffff;
            for(int j=0;j<24;j+=8)v+=(((*p>>j)&255)*a/255)<<j;
            *p=v;
        }
    }
}
static void scene(Note *n){
    int u=n->dpi,w=px(760,u),h=px(622,u);
    HDC screen=GetDC(NULL),dc=CreateCompatibleDC(screen);
    BITMAPINFO b={0};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    b.bmiHeader.biWidth=w;b.bmiHeader.biHeight=-h;
    b.bmiHeader.biBitCount=32;b.bmiHeader.biPlanes=1;
    uint32_t *pixels;
    HBITMAP image=CreateDIBSection(screen,&b,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
    HGDIOBJ prev=SelectObject(dc,image);ReleaseDC(NULL,screen);
    ZeroMemory(&ui,sizeof(ui));ui.dpi=u;ui.dark=TRUE;
    ui.work=box(0,0,w,h);ui.open=0;ui.note=n;
    ui.font=font(UI,D(14),400);ui.small=font(UI,D(13),400);ui.icons=font(ICONS,D(16),400);
    ui.arrow=font(ICONS,D(11),400);
    int x0=D(398),y0=D(242),right=x0+D(320),bottom=y0+D(320);
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        double xx=(double)x/w, yy=(double)y/h;
        double light=exp(-4*((xx-0.8)*(xx-0.8)+yy*yy));
        double cyan=exp(-4*(xx*xx+(yy-0.9)*(yy-0.9)));
        int r=(int)(60+81*light-28*cyan);
        int g=(int)(74+69*light+43*cyan);
        int blue=(int)(123+73*light+18*cyan);
        int dx=max(0,max(x0-x,x-right)),dy=max(0,max(y0+D(9)-y,y-bottom-D(9)));
        double shadow=1.0-0.34*exp(-(dx*dx+dy*dy)/(double)(D(19)*D(19)));
        pixels[w*y+x]=RGB(blue*shadow,g*shadow,r*shadow);
    }
    for(int i=0;i<2;i++){
        Menu *m=i?&ui.child:&ui.root;
        build(m,i?ADD:ROOT);
        m->panel=box(0,0,m->w-2*m->shadow,m->h-2*m->shadow);
        m->selected=i?4:0;
        if(backdrop(m)){paintMenu(m);composite(m,pixels,w,i?D(351):D(42),D(46));}
    }
    previewNote(n,NULL,dc,x0,y0);
    bmp(dc,w,h,L"Listik-preview.bmp");
    app.busy=TRUE;closeMenu();
    SelectObject(dc,prev);DeleteObject(image);DeleteDC(dc);
}
static BOOL previewMenu(Note *n,int type,int dpi,BOOL dark,int sel,const WCHAR *file){
    ZeroMemory(&ui,sizeof(ui));
    ui.work=box(0,0,1920,1080);ui.note=n;ui.dpi=dpi;ui.open=-1;ui.dark=dark;ui.alpha=255;
    ui.font=font(UI,D(14),400);ui.small=font(UI,D(13),400);ui.icons=font(ICONS,D(16),400);
    ui.arrow=font(ICONS,D(11),400);
    Menu *m=&ui.root;
    build(m,type);m->selected=sel;
    m->panel=box(0,0,m->w-2*m->shadow,m->h-2*m->shadow);
    if(!backdrop(m))return FALSE;
    paintMenu(m);bmp(m->dc,m->w,m->h,file);
    app.busy=TRUE;closeMenu();return TRUE;
}
int WINAPI wWinMain(HINSTANCE i,HINSTANCE prev,LPWSTR cmd,int show){
    (void)prev;(void)cmd;(void)show;
    SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);
    logfile=fopen("report.txt","w");if(!logfile)return 2;
    app.inst=i;
    CHECK(SUCCEEDED(OleInitialize(NULL)));
    INITCOMMONCONTROLSEX c={sizeof(c),ICC_WIN95_CLASSES};InitCommonControlsEx(&c);
    app.icon=LoadIconW(i,MAKEINTRESOURCEW(ID_ICON));CHECK(app.icon!=NULL);
    registerPaper();registerMenu();
    CHECK(initStore(TRUE));
    initPrefs();
    CHECK(app.prefs.mode==REPLACE_ICONS && app.prefs.radius==18 && app.prefs.points==12);
    CHECK(wantsWidget(REPLACE_ICONS,ICONS_HIDDEN,FALSE));
    CHECK(!wantsWidget(REPLACE_ICONS,ICONS_VISIBLE,FALSE));
    CHECK(!wantsWidget(REPLACE_ICONS,DESK_UNAVAILABLE,FALSE));
    CHECK(wantsWidget(DESKTOP_ALWAYS,ICONS_VISIBLE,FALSE));
    CHECK(!wantsWidget(DESKTOP_ALWAYS,DESK_UNAVAILABLE,FALSE));
    CHECK(wantsWidget(FLOATING,DESK_UNAVAILABLE,FALSE));
    CHECK(!wantsWidget(FLOATING,ICONS_HIDDEN,TRUE));
    app.prefs.radius=27;app.prefs.opacity=81;app.prefs.mode=DESKTOP_ALWAYS;
    CHECK(savePrefs());initPrefs();
    CHECK(app.prefs.radius==27&&app.prefs.opacity==81&&app.prefs.mode==DESKTOP_ALWAYS);
    CHECK(app.prefs.language==UI_AUTO);
    app.prefs=factory;app.prefs.language=UI_ENGLISH;
    CHECK(savePrefs());initPrefs();CHECK(app.prefs.language==UI_ENGLISH);
    CHECK(welcome()==0); // preferences already exist
    HWND tour=CreateDialogParamW(i,MAKEINTRESOURCEW(ID_WELCOME),NULL,welcomeProc,0);
    CHECK(tour!=NULL);
    CHECK(SendDlgItemMessageW(tour,ID_LANGUAGE,CB_GETCOUNT,0,0)==UI_COUNT);
    for(int lang=UI_ENGLISH;lang<UI_COUNT;lang++){
        selectValue(tour,ID_LANGUAGE,lang);
        SendMessageW(tour,WM_COMMAND,MAKEWPARAM(ID_LANGUAGE,CBN_SELCHANGE),0);
        WCHAR title[128];GetWindowTextW(tour,title,128);
        CHECK(!lstrcmpW(title,translation(TXT_welcome,lang)));
        CHECK(knownLabel(translation(TXT_note,lang)));
        BOOL full=TRUE;
        for(int key=0;key<TXT_COUNT;key++)if(!*translation((TextId)key,lang))full=FALSE;
        CHECK(full);
        app.prefs.language=lang;
        CHECK(savePrefs());initPrefs();CHECK(app.prefs.language==lang);
    }
    DestroyWindow(tour);
    app.prefs.language=UI_ENGLISH;CHECK(savePrefs());
    CHECK(loadAll()==0);
    POINT p={100,120};
    Note *n=makeNote(p,NULL,NULL);
    CHECK(n!=NULL);CHECK(n->edit!=NULL);CHECK(!n->saveError);
    CHECK(GetWindowLongPtrW(n->win,GWL_EXSTYLE)&WS_EX_TOOLWINDOW);
    WCHAR id[64];lstrcpyW(id,n->id);
    const WCHAR *test=L"Планы на пятницу\r\n\r\nЗабрать заказ до 17:00\r\nКупить бумагу и краски\r\nПозвонить Саше";
    SetWindowTextW(n->edit,test);
    SendMessageW(n->edit,EM_SETSEL,0,16);format(n,BOLD);
    SendMessageW(n->edit,EM_SETSEL,35,40);format(n,INK0+1);
    SendMessageW(n->edit,EM_SETSEL,0,0);
    CHECK(n->dirty);
    DWORD started=GetTickCount();MSG msg;
    while(n->dirty && GetTickCount()-started<1200){
        while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        Sleep(10);
    }
    CHECK(!n->dirty);
    WCHAR wide[256],path[CAP];char utf8[512]={0};
    notePath(path,n,L"txt");FILE *f=_wfopen(path,L"rb");CHECK(f!=NULL);
    size_t read=fread(utf8,1,sizeof(utf8)-1,f);fclose(f);CHECK(read>0);
    MultiByteToWideChar(CP_UTF8,0,utf8,-1,wide,256);
    CHECK(!lstrcmpW(wide,test));
    previewNote(n,L"note.bmp",NULL,0,0);
    scene(n);
    PreferenceEdit settings={0};settings.pending=app.prefs;
    HWND panel=CreateDialogParamW(app.inst,MAKEINTRESOURCEW(ID_PREFS),NULL,prefsProc,(LPARAM)&settings);
    CHECK(panel!=NULL);
    GetWindowTextW(panel,wide,256);CHECK(!lstrcmpW(wide,L"Listik settings"));
    RECT dialog;GetWindowRect(panel,&dialog);
    dialog=box(0,0,width(dialog),height(dialog));
    HDC base=GetDC(NULL),memory=CreateCompatibleDC(base);
    HBITMAP image=CreateCompatibleBitmap(base,dialog.right,dialog.bottom);
    HGDIOBJ prevImage=SelectObject(memory,image);
    SendMessageW(panel,WM_PRINT,(WPARAM)memory,PRF_NONCLIENT|PRF_CLIENT|PRF_CHILDREN|PRF_ERASEBKGND);
    bmp(memory,dialog.right,dialog.bottom,L"settings.bmp");
    SelectObject(memory,prevImage);DeleteObject(image);DeleteDC(memory);ReleaseDC(NULL,base);
    selectValue(panel,ID_FACE,3);selectValue(panel,ID_SIZE,20);
    SendMessageW(panel,WM_COMMAND,MAKEWPARAM(ID_SIZE,CBN_SELCHANGE),0);
    CHECK(settings.pending.face==3&&settings.pending.points==20);
    CHECK(app.prefs.face==0&&app.prefs.points==12);
    SendMessageW(panel,WM_COMMAND,ID_DEFAULTS,0);
    CHECK(settings.pending.face==0&&settings.pending.points==12);
    CHECK(valueOf(panel,ID_LANGUAGE)==UI_ENGLISH);
    CHECK(SendDlgItemMessageW(panel,ID_LANGUAGE,CB_GETCOUNT,0,0)==UI_COUNT);
    BOOL complete=TRUE;
    for(int key=0;key<TXT_COUNT;key++){
        const WCHAR *en=translation((TextId)key,UI_ENGLISH),*ru=translation((TextId)key,UI_RUSSIAN);
        if(!en[0]||!ru[0])complete=FALSE;
        for(;*en;en++)if(*en>=0x400 && *en<0x500)complete=FALSE;
    }
    CHECK(complete);
    CHECK(!lstrcmpW(TR(note),L"Note") && !lstrcmpW(symbol(BOLD),L"B"));
    CHECK(knownLabel(translation(TXT_note,UI_AUTO)));
    GetDlgItemTextW(panel,IDOK,wide,256);CHECK(!lstrcmpW(wide,L"Save"));
    selectValue(panel,ID_LANGUAGE,UI_RUSSIAN);
    SendMessageW(panel,WM_COMMAND,MAKEWPARAM(ID_LANGUAGE,CBN_SELCHANGE),0);
    CHECK(settings.pending.language==UI_RUSSIAN && app.prefs.language==UI_ENGLISH);
    SendMessageW(n->edit,EM_SETSEL,3,9);
    CHECK(commitSettings(panel,&settings));
    DestroyWindow(panel);
    CHECK(!lstrcmpW(TR(note),L"Заметка")&&!lstrcmpW(symbol(BOLD),L"Ж"));
    CHECK(!lstrcmpW(toolText(n,BOLD),L"Жирный  Ctrl+B"));
    CHECK(knownLabel(L"Note") && knownLabel(L"Заметка") && !knownLabel(L"Different app"));
    GetWindowTextW(n->win,wide,256);CHECK(!lstrcmpW(wide,L"Листик"));
    CHARRANGE kept;SendMessageW(n->edit,EM_EXGETSEL,0,(LPARAM)&kept);
    CHECK(kept.cpMin==3 && kept.cpMax==9);
    GetWindowTextW(n->edit,wide,256);CHECK(!lstrcmpW(test,wide));
    initPrefs();CHECK(app.prefs.language==UI_RUSSIAN);
    settings.pending=app.prefs;
    panel=CreateDialogParamW(app.inst,MAKEINTRESOURCEW(ID_PREFS),NULL,prefsProc,(LPARAM)&settings);
    CHECK(panel && valueOf(panel,ID_LANGUAGE)==UI_RUSSIAN);
    GetDlgItemTextW(panel,IDOK,wide,256);CHECK(!lstrcmpW(wide,L"Сохранить"));
    selectValue(panel,ID_LANGUAGE,UI_ENGLISH);
    SendMessageW(panel,WM_COMMAND,MAKEWPARAM(ID_LANGUAGE,CBN_SELCHANGE),0);
    CHECK(commitSettings(panel,&settings));DestroyWindow(panel);
    initPrefs();CHECK(app.prefs.language==UI_ENGLISH);
    GetWindowTextW(n->win,wide,256);CHECK(!lstrcmpW(wide,L"Listik"));
    GetWindowTextW(n->edit,wide,256);CHECK(!lstrcmpW(test,wide));
    SendMessageW(n->edit,EM_SETSEL,0,0);
    CHECK(previewMenu(n,ROOT,120,TRUE,0,L"menu.bmp"));
    CHECK(previewMenu(n,ADD,120,TRUE,4,L"add.bmp"));
    CHECK(previewMenu(n,ROOT,96,FALSE,2,L"light.bmp"));
    CHECK(previewMenu(n,LIST,120,FALSE,4,L"list.bmp"));
    CHECK(previewMenu(n,COLORS,144,TRUE,2,L"colors.bmp"));
    CHECK(previewMenu(n,PAPER,96,TRUE,1,L"actions.bmp"));
    CHECK(previewMenu(n,EDITMENU,96,TRUE,1,L"edit.bmp"));
    CHECK(!desktopCanCreate(p));
    CHECK(app.desk.pendingCreate);
    perform(HIDE,NULL,p);
    CHECK(!app.desk.pendingCreate&&n->hidden);
    showNote(n,FALSE);
    CHECK(!n->hidden && !IsWindowVisible(n->win));
    SheetBitmap frame={0};
    CHECK(composePaper(n,&frame,320,320));
    CHECK(frame.pixels[0]==0 && frame.pixels[40*320+40]==asPixel(papers[n->color]));
    int partial=0;BOOL mirrored=TRUE;
    for(int y=0;y<18;y++)for(int x=0;x<18;x++){
        uint32_t v=frame.pixels[y*320+x],a=v>>24;
        if(a>0&&a<255)partial++;
        if((frame.pixels[y*320+319-x]>>24)!=a || (frame.pixels[(319-y)*320+x]>>24)!=a ||
           ((v>>16)&255)>a || ((v>>8)&255)>a || (v&255)>a)mirrored=FALSE;
    }
    CHECK(partial>=16 && mirrored);
    freeBitmap(&frame);
    n->radius=0;CHECK(composePaper(n,&frame,180,140));
    CHECK((frame.pixels[0]>>24)==255 && (frame.pixels[179+139*180]>>24)==255);
    freeBitmap(&frame);n->radius=-1;
    // At 96 dpi the reported failure went from 304 x 140 to 914 x 673.
    // Send a burst with no WM_PAINT in between, and check both surfaces.
    RECT baseRect;GetWindowRect(n->win,&baseRect);
    UINT dpi=n->dpi;
    BOOL sizesOK=TRUE;
    n->over=TRUE;n->radius=36;
    for(int k=0;k<25;k++){
        int i=k<13?k:24-k;
        int w=px(304+610*i/12,dpi),h=px(140+533*i/12,dpi);
        resizePaper(n,w,h);
        RECT win,ed;GetClientRect(n->win,&win);GetWindowRect(n->edit,&ed);
        MapWindowPoints(NULL,n->win,(POINT*)&ed,2);
        RECT want=editBounds(n,w,h);
        if(win.right!=w || win.bottom!=h || !EqualRect(&want,&ed) || n->presenting)sizesOK=FALSE;
    }
    CHECK(sizesOK);
    CHECK(composePaper(n,&frame,914,673));
    CHECK(frame.pixels[672*914+913]==0 && frame.pixels[600*914+880]==asPixel(papers[n->color]));
    freeBitmap(&frame);n->radius=-1;n->over=FALSE;
    resizePaper(n,width(baseRect),height(baseRect));
    GetWindowTextW(n->edit,wide,256);CHECK(!lstrcmpW(wide,test));
    HWND standIn=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP|WS_CLIPCHILDREN,
        -20,-1080,2100,2300,NULL,NULL,app.inst,NULL);
    CHECK(standIn!=NULL);
    app.desk.view=app.desk.root=standIn;
    Note *other=makeNote(p,NULL,NULL);
    CHECK(other!=NULL);hideNote(other);
    BOOL passed=TRUE;
    SendMessageW(n->edit,EM_SETSEL,1,7);
    HWND original=n->edit;
    RECT oldRect;GetWindowRect(n->win,&oldRect);
    for(int k=0;k<40;k++){
        app.desk.state=(k%2==0)?ICONS_HIDDEN:ICONS_VISIBLE;
        desktopRestore();
        BOOL visible=(GetWindowLongPtrW(n->win,GWL_STYLE)&WS_VISIBLE)!=0;
        if(visible!=(k%2==0)||n->hidden||!other->hidden||other->edit==NULL ||
            n->edit!=original||(GetWindowLongPtrW(other->win,GWL_STYLE)&WS_VISIBLE))passed=FALSE;
    }
    CHECK(passed);
    app.desk.pendingCreate=TRUE;app.desk.pendingPoint=p;
    app.desk.state=ICONS_HIDDEN;desktopRestore();
    CHECK(app.notes!=other && !app.desk.pendingCreate);
    Note *fresh=app.notes;desktopRestore();CHECK(app.notes==fresh);
    perform(TRASH,fresh,p);CHECK(app.notes==other);
    app.desk.state=ICONS_VISIBLE;desktopRestore();
    CHARRANGE sel;
    SendMessageW(n->edit,EM_EXGETSEL,0,(LPARAM)&sel);
    CHECK(sel.cpMin==1 && sel.cpMax==7);
    CHECK(GetParent(n->win)==standIn&&n->attached);
    RECT result;GetWindowRect(n->win,&result);
    CHECK(EqualRect(&oldRect,&result));
    notePath(path,n,L"ini");CHECK(GetPrivateProfileIntW(L"paper",L"hidden",1,path)==0);
    notePath(path,other,L"ini");CHECK(GetPrivateProfileIntW(L"paper",L"hidden",0,path)==1);
    perform(TRASH,other,p);
    CHECK(app.notes==n);
    // Explorer's New command offers an editor even while icons hide widgets.
    // Completing a filled note keeps it eligible for the next desktop reveal.
    CHECK(app.desk.state==ICONS_VISIBLE && GetWindowTextLengthW(n->edit)>0);
    n->quick=TRUE;desktopUpdateNote(n,FALSE);
    CHECK(!n->attached && IsWindowVisible(n->win));
    SendMessageW(n->win,WM_CLOSE,0,0);
    CHECK(!n->quick && !n->hidden && !IsWindowVisible(n->win));
    app.desk.state=ICONS_HIDDEN;desktopRestore();
    CHECK(n->attached && GetParent(n->win)==standIn && (GetWindowLongPtrW(n->win,GWL_STYLE)&WS_VISIBLE));
    GetWindowTextW(n->edit,wide,256);CHECK(!lstrcmpW(test,wide));
    app.desk.state=ICONS_VISIBLE;desktopRestore();
    Note *empty=makeNote(p,NULL,NULL);
    CHECK(empty!=NULL);
    empty->quick=TRUE;desktopUpdateNote(empty,FALSE);
    CHECK(IsWindowVisible(empty->win));
    SendMessageW(empty->win,WM_CLOSE,0,0);
    CHECK(!empty->quick && empty->hidden && !IsWindowVisible(empty->win));
    app.desk.state=ICONS_HIDDEN;desktopRestore();
    CHECK(!(GetWindowLongPtrW(empty->win,GWL_STYLE)&WS_VISIBLE));
    perform(TRASH,empty,p);CHECK(app.notes==n);
    app.desk.state=DESK_UNAVAILABLE;app.desk.view=app.desk.root=NULL;desktopRestore();
    CHECK(!n->attached && GetParent(n->win)==NULL && !n->hidden);
    DestroyWindow(standIn);
    app.prefs.mode=FLOATING;
    int u=n->dpi;
    SetWindowPos(n->win,NULL,56,63,px(180,u),px(140,u),SWP_NOACTIVATE|SWP_NOZORDER);
    previewNote(n,L"min.bmp",NULL,0,0);
    changeColor(n,3);setPinned(n,TRUE);
    n->radius=12;n->opacity=75;changeTextStyle(n,3,14,TRUE);updateSurface(n);
    BYTE opacity;DWORD flag;
    CHECK(GetLayeredWindowAttributes(n->edit,NULL,&opacity,&flag)&&opacity==191 && sheetAlpha(n)==191);
    CHECK(GetWindowLongPtrW(n->win,GWL_EXSTYLE)&WS_EX_TOPMOST);
    hideNote(n);CHECK(n->hidden);CHECK(saveAll());
    RECT before;GetWindowRect(n->win,&before);
    DestroyWindow(n->win);CHECK(!app.notes);
    CHECK(loadAll()==1);n=app.notes;CHECK(n!=NULL);
    CHECK(!lstrcmpW(n->id,id));CHECK(n->hidden&&n->pin&&n->color==3);
    CHECK(n->radius==12 && n->opacity==75 && n->face==3 && n->points==14);
    RECT after;GetWindowRect(n->win,&after);
    CHECK(EqualRect(&before,&after));
    GetWindowTextW(n->edit,wide,256);CHECK(!lstrcmpW(test,wide));
    CHARFORMAT2W cf={0};cf.cbSize=sizeof(cf);
    SendMessageW(n->edit,EM_SETSEL,0,5);
    SendMessageW(n->edit,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
    CHECK(cf.dwEffects&CFE_BOLD);
    SendMessageW(n->edit,EM_SETSEL,36,39);
    SendMessageW(n->edit,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
    CHECK(cf.crTextColor==inks[1]);
    format(n,ITALIC);format(n,UNDER);format(n,STRIKE);
    SendMessageW(n->edit,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
    CHECK((cf.dwEffects&(CFE_ITALIC|CFE_UNDERLINE|CFE_STRIKEOUT))==(CFE_ITALIC|CFE_UNDERLINE|CFE_STRIKEOUT));
    format(n,BULLET);PARAFORMAT2 para={0};para.cbSize=sizeof(para);
    SendMessageW(n->edit,EM_GETPARAFORMAT,0,(LPARAM)&para);CHECK(para.wNumbering==PFN_BULLET);
    format(n,NUMBER);SendMessageW(n->edit,EM_GETPARAFORMAT,0,(LPARAM)&para);CHECK(para.wNumbering==PFN_ARABIC);
    format(n,CLEAR);SendMessageW(n->edit,EM_GETPARAFORMAT,0,(LPARAM)&para);CHECK(!para.wNumbering);
    CHECK(saveAll());
    Note *copy=makeNote(p,n,NULL);CHECK(copy!=NULL);CHECK(lstrcmpW(n->id,copy->id)!=0);
    GetWindowTextW(copy->edit,wide,256);CHECK(!lstrcmpW(test,wide));
    perform(TRASH,copy,p);CHECK(app.notes==n);
    perform(TRASH,n,p);CHECK(!app.notes);CHECK(loadAll()==0);
    wsprintfW(path,L"%s\\trash\\%s.rtf",app.root,id);CHECK(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES);
    RECT bounds=fit(box(1600,900,450,700),box(0,0,1680,970));
    CHECK(bounds.bottom==970 && bounds.right==1680);
    FreeLibrary(app.rich);OleUninitialize();
    fprintf(logfile,"OK\n");fclose(logfile);return 0;
}
