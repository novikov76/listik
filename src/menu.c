#include "listik.h"
#include <math.h>

typedef struct {
    int cmd,sub;
    WCHAR glyph;
    const WCHAR *text,*shortcut;
    Note *target;
    RECT rect;
    WCHAR title[72];
} Item;

typedef struct {
    HWND win;
    int type,count,selected,w,h,shadow;
    Item items[22];
    HDC dc;
    HBITMAP bmp;
    HGDIOBJ prev;
    uint32_t *pixels,*base;
    RECT panel;
} Menu;

static struct {
    Menu root,child;
    HFONT font,icons,small,arrow;
    Note *note;
    POINT anchor;
    BOOL dark,closing;
    int dpi,page,open,delayed,alpha;
    RECT work;
} ui;
#define D(v) px((v),ui.dpi)
#define ROW(c,g,t) add(m,c,0,g,TR(t),NULL)
#define DIVIDER() add(m,NONE,0,0,NULL,NULL)
#define ITEM(c,g,t,k) add(m,c,0,g,TR(t),L##k)
#define SUB(c,g,t,s) add(m,c,s,g,TR(t),NULL)

static Item *add(Menu *m,int cmd,int sub,WCHAR glyph,const WCHAR *text,const WCHAR *shortcut){
    Item *i=&m->items[m->count++];
    i->cmd=cmd;i->sub=sub;i->glyph=glyph;i->text=text;i->shortcut=shortcut;
    return i;
}
static void build(Menu *m,int kind){
    m->type=kind;m->selected=-1;
    int w=264;
    switch(kind){
    case ROOT:
        w=306;
        SUB(CREATE,0xe710,create,ADD);
        ITEM(NEWNOTE,0xe70f,newNote,"Ctrl+Alt+N");
        SUB(NOTES,0xe8a5,notes,LIST);
        DIVIDER();
        ROW(PREFS,0xe713,preferences);
        ROW(REFRESH,0xe72c,refresh);
        ROW(TERMINAL,0xe756,terminal);
        ROW(EXPLORER,0xe838,explorer);
        DIVIDER();
        ROW(DISPLAY,0xe7f4,display);
        ROW(PERSONAL,0xe790,personalization);
        DIVIDER();
        ROW(AUTOSTART,toggleEnabled(AUTOSTART)?0xe73e:0xe823,startup);
        ROW(SHELLNEW,toggleEnabled(SHELLNEW)?0xe73e:0xe7c3,shell);
        DIVIDER();
        ROW(ABOUT,0xe946,about);
        ROW(QUIT,0xe7e8,quit);
        break;
    case ADD:
        w=272;
        ROW(NEWFOLDER,0xe838,folder);
        ROW(LINK,0xe8a7,shortcut);
        DIVIDER();
        ROW(NEWTEXT,0xe7c3,textFile);
        ITEM(NEWNOTE,0xe70f,note,"Ctrl+Alt+N");
        break;
    case LIST:{
        w=286;
        ROW(SHOW,0xe7b3,showAll);
        ROW(HIDE,0xe921,hideAll);
        ROW(OPENFILES,0xe838,openFiles);
        DIVIDER();
        ITEM(NEWNOTE,0xe710,newNote,"Ctrl+Alt+N");
        int pagesize=clamp((height(ui.work)-D(270))/max(1,D(36)),2,10);
        Note *n=app.notes;
        for(int k=0;k<ui.page*pagesize&&n;k++)n=n->next;
        if(n)DIVIDER();
        if(ui.page)ROW(PREV,0xe74a,prev);
        for(int j=0;j<pagesize&&n;j++,n=n->next){
            Item *i=add(m,SHOWONE,0,0,NULL,n->hidden?TR(hidden):NULL);
            i->target=n;
            GetWindowTextW(n->edit,i->title,COUNT(i->title));
            i->title[wcscspn(i->title,L"\n\r\t")]=0;
            if(!*i->title)lstrcpyW(i->title,TR(untitled));
            i->text=i->title;
        }
        if(n)ROW(MORE,0xe74b,next);
        break;
    }
    case PAPER:
        w=252;
        SUB(COLOR,0xe790,paper,COLORS);
        ROW(CUSTOMIZE,0xe713,custom);
        if(app.prefs.mode==FLOATING)ROW(PIN,ui.note->pin?0xe73e:0xe718,pin);
        ROW(COPYNOTE,0xe8c8,duplicate);
        DIVIDER();
        ITEM(CLOSE,0xe711,hide,"Ctrl+W");
        ROW(TRASH,0xe74d,trash);
        break;
    case COLORS:
        w=185;
        for(int j=0;j<6;j++)add(m,PAPER0+j,0,0,localized(paperNames[j]),ui.note->color==j?L"✓":NULL);
        break;
    case INKS:{
        w=180;
        static const TextId names[]={TXT_dark,TXT_blue,TXT_red};
        CHARFORMAT2W cf={0};cf.cbSize=sizeof(cf);
        SendMessageW(ui.note->edit,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
        for(int j=0;j<3;j++)add(m,INK0+j,0,0,localized(names[j]),inks[j]==cf.crTextColor?L"✓":NULL);
        break;
    }
    case EDITMENU:
        w=238;
        ITEM(UNDOEDIT,0xe7a7,undo,"Ctrl+Z");
        ITEM(REDOEDIT,0xe7a6,redo,"Ctrl+Y");
        DIVIDER();
        ITEM(CUTTEXT,0xe8c6,cut,"Ctrl+X");
        ITEM(COPYTEXT,0xe8c8,copy,"Ctrl+C");
        ITEM(PASTETEXT,0xe77f,paste,"Ctrl+V");
        DIVIDER();
        ITEM(SELECTTEXT,0xe8b3,selectAll,"Ctrl+A");
        break;
    }
    m->shadow=D(16);
    int body=min(D(w),width(ui.work));
    int row=D(36),div=D(11),y=D(5);
    int sep=0;
    for(int j=0;j<m->count;j++)if(!m->items[j].cmd)sep++;
    row=min(row,(height(ui.work)-sep*div-y*2)/max(1,m->count-sep));
    for(int j=0;j<m->count;j++){
        Item *i=&m->items[j];
        int h=i->cmd?row:div;
        i->rect=box(m->shadow+D(4),m->shadow+y,body-D(8),h);
        y+=h;
    }
    m->w=body+2*m->shadow;m->h=y+D(5)+2*m->shadow;
}
static void blur(uint32_t *p,int len,int step,int radius,uint32_t *tmp){
    int r=0,g=0,b=0,taps=radius*2+1;
    for(int i=-radius;i<len+radius;i++){
        uint32_t c=p[clamp(i,0,len-1)*step];
        r+=(c>>16)&255;g+=(c>>8)&255;b+=c&255;
        if(i>=radius){
            int x=i-radius;
            tmp[x]=((r/taps)<<16)|((g/taps)<<8)|(b/taps);
            c=p[max(0,x-radius)*step];
            r-=(c>>16)&255;g-=(c>>8)&255;b-=c&255;
        }
    }
    for(int j=0;j<len;j++)p[j*step]=tmp[j];
}
static BOOL backdrop(Menu *m){
    int w=m->w,h=m->h,s=m->shadow;
    BITMAPINFO info={0};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    HDC scr=GetDC(NULL);
    m->dc=CreateCompatibleDC(scr);
    m->bmp=CreateDIBSection(scr,&info,DIB_RGB_COLORS,(void**)&m->pixels,NULL,0);
    m->base=allocate((SIZE_T)w*h*4);
    if(!m->dc||!m->bmp||!m->base){ReleaseDC(NULL,scr);return FALSE;}
    m->prev=SelectObject(m->dc,m->bmp);
#ifndef LISTIK_TEST
    BitBlt(m->dc,s,s,width(m->panel),height(m->panel),scr,m->panel.left,m->panel.top,SRCCOPY);
#else
    fill(m->dc,box(0,0,w,h),RGB(93,128,165),0);
#endif
    ReleaseDC(NULL,scr);GdiFlush();
    uint32_t *tmp=allocate((SIZE_T)max(w,h)*4);
    if(tmp){
        for(int k=0;k<3;k++){
            for(int y=s;y<h-s;y++)blur(m->pixels+y*w+s,w-2*s,1,D(21),tmp);
            for(int x=s;x<w-s;x++)blur(m->pixels+s*w+x,h-2*s,w,D(21),tmp);
        }
        release(tmp);
    }
    uint32_t seed=4242;
    int radius=D(9);
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        int dx=s+radius-min(x,w-1-x),dy=s+radius-min(y,h-1-y);
        int a=max(0,dx),b=max(0,dy);
        float dist=(dx>0&&dy>0?sqrtf((float)(a*a+b*b)):(float)max(dx,dy))-radius-0.5f;
        int idx=w*y+x;
        if(dist>=0.5f){
            int q=clamp(s-(int)dist,0,s);
            m->base[idx]=(uint32_t)(66*q*q/(s*s))<<24;
            continue;
        }
        uint32_t c=m->pixels[idx];
        seed=1664525u*seed+1013904223u;
        int grain=(int)(seed>>29)/2-2;
        int base=(ui.dark?34:210)+grain;
        int r=base+((c>>16)&255)*(ui.dark?38:29)/255;
        int g=base+(ui.dark?2:0)+((c>>8)&255)*(ui.dark?38:29)/255;
        int bl=base+(ui.dark?9:2)+(c&255)*(ui.dark?38:29)/255;
        if(dist> -1.5f){
            int edge=ui.dark?28:-22;
            r+=edge;g+=edge;bl+=edge;
        }
        int alpha=dist<=-0.5f?255:clamp((int)(255*(0.5f-dist)),0,255);
        m->base[idx]=((uint32_t)alpha<<24)|((r*alpha/255)<<16)|((g*alpha/255)<<8)|(bl*alpha/255);
    }
    SetBkMode(m->dc,TRANSPARENT);
    return TRUE;
}

static void paintMenu(Menu *m){
    int s=m->shadow;
    COLORREF fg=ui.dark?RGB(249,249,250):RGB(29,31,34);
    COLORREF weak=ui.dark?RGB(190,192,201):RGB(83,86,94);
    COLORREF bg=ui.dark?RGB(45,46,54):RGB(238,240,244);
    GdiFlush();
    memcpy(m->pixels,m->base,(size_t)4*m->w*m->h);
    for(int j=0;j<m->count;j++){
        Item *i=&m->items[j];RECT b=i->rect;
        if(!i->cmd){
            fill(m->dc,box(b.left+D(8),(b.top+b.bottom)/2,width(b)-D(16),1),mix(bg,fg,26),0);continue;
        }
        if(j==m->selected || (m==&ui.root&&j==ui.open))
            fill(m->dc,b,ui.dark?RGB(67,69,79):RGB(216,220,227),D(5));
        RECT icon=box(b.left+D(5),b.top,D(24),height(b));
        if(i->glyph){
            WCHAR glyph[]={i->glyph,0};
            COLORREF accent=i->cmd==NEWNOTE?(ui.dark?RGB(255,221,115):RGB(145,90,8)):fg;
            if(i->cmd==TRASH)accent=ui.dark?RGB(255,170,170):RGB(172,36,47);
            label(m->dc,ui.icons,icon,glyph,accent,DT_CENTER);
        }else{
            COLORREF c=i->target?papers[i->target->color]:
                i->cmd>=INK0?inks[i->cmd-INK0]:papers[i->cmd-PAPER0];
            int sz=D(16);
            RECT dot=box((icon.left+icon.right-sz)/2,(b.top+b.bottom-sz)/2,sz,sz);
            fill(m->dc,dot,mix(c,fg,72),sz);InflateRect(&dot,-1,-1);fill(m->dc,dot,c,sz);
        }
        RECT text=b;text.left+=D(36);text.right-=D(12);
        if(i->sub){label(m->dc,ui.arrow,text,L"\xe76c",fg,DT_RIGHT);text.right-=D(24);}
        if(i->shortcut){
            label(m->dc,ui.small,text,i->shortcut,weak,DT_RIGHT);
            SIZE size;HFONT old=(HFONT)SelectObject(m->dc,ui.small);
            GetTextExtentPoint32W(m->dc,i->shortcut,lstrlenW(i->shortcut),&size);
            SelectObject(m->dc,old);text.right-=size.cx+D(10);
        }
        label(m->dc,ui.font,text,i->text,fg,DT_LEFT);
    }
    GdiFlush();
    for(int y=s;y<m->h-s;y++)for(int x=s;x<m->w-s;x++){
        int j=y*m->w+x;
        if(m->base[j]>=0xff000000u)m->pixels[j]|=0xff000000u;
    }
    if(!m->win)return;
    SIZE size={m->w,m->h};POINT pos={m->panel.left-s,m->panel.top-s},zero={0};
    BLENDFUNCTION blend={AC_SRC_OVER,0,(BYTE)(m==&ui.root?ui.alpha:255),AC_SRC_ALPHA};
    UpdateLayeredWindow(m->win,NULL,&pos,&size,m->dc,&zero,0,&blend,ULW_ALPHA);
}

static void dispose(Menu *m){
    if(m->win)DestroyWindow(m->win);
    if(m->dc&&m->prev)SelectObject(m->dc,m->prev);
    if(m->dc)DeleteDC(m->dc);
    if(m->bmp)DeleteObject(m->bmp);
    release(m->base);ZeroMemory(m,sizeof(*m));
}
static void closeMenu(void){
    if(!app.busy || ui.closing)return;
    ui.closing=TRUE;
    if(GetCapture()==ui.root.win)ReleaseCapture();
    dispose(&ui.child);dispose(&ui.root);
    DeleteObject(ui.font);DeleteObject(ui.small);DeleteObject(ui.icons);DeleteObject(ui.arrow);
    app.busy=FALSE;
}
static BOOL openMenu(Menu *m,int kind,POINT p){
    build(m,kind);
    BOOL sub=m==&ui.child;
    int w=m->w-2*m->shadow,h=m->h-2*m->shadow;
    if(p.x+w>ui.work.right)p.x=(sub?ui.root.panel.left-D(3):p.x)-w;
    if(!sub && p.y+h>ui.work.bottom)p.y-=h;
    m->panel=fit(box(p.x,p.y,w,h),ui.work);
    if(!backdrop(m))return FALSE;
    m->win=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|(sub?WS_EX_NOACTIVATE:0),
        POPUP,APP,WS_POPUP,m->panel.left-m->shadow,m->panel.top-m->shadow,m->w,m->h,
        sub?ui.root.win:NULL,NULL,app.inst,NULL);
    if(!m->win)return FALSE;
    paintMenu(m);ShowWindow(m->win,sub?SW_SHOWNOACTIVATE:SW_SHOW);
    if(!IsWindowVisible(m->win))ShowWindow(m->win,sub?SW_SHOWNOACTIVATE:SW_SHOW);
    return TRUE;
}

static void hideChild(void){
    KillTimer(ui.root.win,1);ui.delayed=-1;
    if(ui.child.win)dispose(&ui.child);
    ui.open=-1;ui.page=0;
    paintMenu(&ui.root);
}
static void expand(int index,BOOL keyboard){
    if(index<0||!ui.root.items[index].sub)return;
    KillTimer(ui.root.win,1);ui.delayed=-1;
    if(ui.child.win)dispose(&ui.child);
    ui.open=index;
    Item *i=&ui.root.items[index];
    POINT p={ui.root.panel.right+D(3),ui.root.panel.top-ui.root.shadow+i->rect.top-D(5)};
    if(!openMenu(&ui.child,i->sub,p)){dispose(&ui.child);ui.open=-1;}
    else if(keyboard){ui.child.selected=0;paintMenu(&ui.child);}
    paintMenu(&ui.root);
}

static void choose(Menu *m,int j,BOOL keyboard){
    if(j<0||j>=m->count)return;
    Item i=m->items[j];
    if(!i.cmd)return;
    if(i.sub){
        if(!keyboard&&ui.open==j)hideChild();else expand(j,keyboard);
        return;
    }
    if(i.cmd==MORE||i.cmd==PREV){ui.page+=i.cmd==MORE?1:-1;expand(ui.open,keyboard);return;}
    Note *n=i.target?i.target:ui.note;
    POINT p=ui.anchor;
    closeMenu();
    if(n && !n->hidden && IsWindowVisible(n->win)){
        if(!n->attached)SetForegroundWindow(n->win);
        SetFocus(n->edit);
    }
    perform(i.cmd,n,p);
}
static void pointer(POINT p,BOOL click){
    Menu *m=NULL;
    if(ui.child.win && PtInRect(&ui.child.panel,p))m=&ui.child;
    else if(PtInRect(&ui.root.panel,p))m=&ui.root;
    if(!m){
        if(click)closeMenu();
        return;
    }
    int x=p.x-m->panel.left+m->shadow,y=p.y-m->panel.top+m->shadow,j=-1;
    for(int k=0;k<m->count;k++)
        if(m->items[k].cmd&&hit(m->items[k].rect,x,y)){j=k;break;}
    if(m==&ui.child){
        KillTimer(ui.root.win,1);ui.delayed=-1;
        if(ui.root.selected!=ui.open){ui.root.selected=ui.open;paintMenu(&ui.root);}
    }
    if(m->selected!=j){
        m->selected=j;paintMenu(m);
        if(m==&ui.root){
            KillTimer(m->win,1);ui.delayed=-1;
            if(j>=0&&j!=ui.open){
                ui.delayed=j;SetTimer(m->win,1,150,NULL);
            }
        }
    }
    if(click&&j>=0)choose(m,j,FALSE);
}
static void keyboard(WPARAM key){
    KillTimer(ui.root.win,1);ui.delayed=-1;
    Menu *m=ui.child.win?&ui.child:&ui.root;
    if(key==VK_ESCAPE||key==VK_LEFT){
        if(ui.child.win)hideChild();else closeMenu();
    }else if(key==VK_RIGHT || key==VK_RETURN || key==VK_SPACE){
        if(m->selected<0)m->selected=0;
        if(key!=VK_RIGHT||m->items[m->selected].sub)choose(m,m->selected,TRUE);
    }else if(key==VK_UP||key==VK_DOWN||key==VK_HOME||key==VK_END){
        int step=(key==VK_UP||key==VK_END)?-1:1;
        int j=m->selected;
        if(key==VK_HOME||key==VK_END||j<0)j=step<0?0:-1;
        do{j=(j+step+m->count)%m->count;}while(!m->items[j].cmd);
        m->selected=j;paintMenu(m);
    }
}
static LRESULT CALLBACK menuProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(w!=ui.root.win||ui.closing)return DefWindowProcW(w,msg,wp,lp);
    switch(msg){
    case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:{
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        ClientToScreen(w,&p);
        pointer(p,msg!=WM_MOUSEMOVE);return 0;
    }
    case WM_KEYDOWN:keyboard(wp);return 0;
    case WM_TIMER:
        if(wp==1){
            KillTimer(w,1);
            if(ui.delayed>=0&&ui.root.items[ui.delayed].sub)expand(ui.delayed,FALSE);
            else hideChild();
        }else if(wp==2){
            ui.alpha=min(ui.alpha+29,255);paintMenu(&ui.root);
            if(ui.alpha>=255)KillTimer(w,2);
        }
        return 0;
    case WM_ACTIVATE:if(LOWORD(wp)==WA_INACTIVE)PostMessageW(w,WM_CANCELMODE,0,0);return 0;
    case WM_CAPTURECHANGED:if((HWND)lp!=w)PostMessageW(w,WM_CANCELMODE,0,0);return 0;
    case WM_CANCELMODE:case WM_CLOSE:closeMenu();return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
void cancelMenu(void){
    if(app.busy && (ui.note||ui.child.type==LIST||app.exiting))closeMenu();
}
void registerMenu(void){
    WNDCLASSEXW c={0};c.cbSize=sizeof(c);
    c.hInstance=app.inst;c.hCursor=LoadCursorW(NULL,IDC_ARROW);
    c.lpfnWndProc=menuProc;c.lpszClassName=POPUP;
    RegisterClassExW(&c);
}
void startMenu(enum MenuType type,Note *n,POINT pt){
    if(app.busy){closeMenu();return;}
    ZeroMemory(&ui,sizeof(ui));app.busy=TRUE;
    ui.work=workArea(pt);ui.anchor=pt;ui.note=n;ui.dpi=monitorDpi(pt);
    ui.open=ui.delayed=-1;ui.dark=darkMode();ui.alpha=158;
    ui.font=font(UI,D(14),400);ui.small=font(UI,D(13),400);ui.icons=font(ICONS,D(16),400);
    ui.arrow=font(ICONS,D(11),400);
    if(!openMenu(&ui.root,type,pt)){closeMenu();return;}
    SetForegroundWindow(ui.root.win);SetFocus(ui.root.win);
    SetCapture(ui.root.win);SetTimer(ui.root.win,2,23,NULL);
}
