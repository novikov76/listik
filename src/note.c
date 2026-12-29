#include "listik.h"

const COLORREF papers[6]={RGB(255,244,184),RGB(255,217,225),RGB(217,242,208),
    RGB(214,233,255),RGB(230,217,255),RGB(250,250,247)};
const TextId paperNames[6]={TXT_yellow,TXT_pink,TXT_green,TXT_sky,TXT_lilac,TXT_white};
const COLORREF inks[3]={RGB(43,43,43),RGB(25,72,177),RGB(174,38,47)};
static const DWORD effects[]={CFM_BOLD,CFM_ITALIC,CFM_UNDERLINE,CFM_STRIKEOUT};
static const TextId tips[BTN_COUNT]={
    TXT_bold,TXT_italic,TXT_underline,TXT_strike,
    TXT_bullet,TXT_number,TXT_ink,TXT_clear,
    TXT_addTip,TXT_paper,TXT_custom,TXT_actions,TXT_hideTip};
static const WCHAR *symbol(int i){
    const WCHAR *symbols[BTN_COUNT]={TR(b),TR(i),TR(u),TR(s),L"\xe8fd",L"1.",TR(a),L"\xe75c",
                                        L"\xe710",L"\xe790",L"\xe713",L"\xe712",L"\xe711"};
    return symbols[i];
}

static CHARFORMAT2W defaults(Note *n){
    CHARFORMAT2W c={0};
    c.cbSize=sizeof(c);
    c.dwMask=CFM_FACE|CFM_COLOR|CFM_SIZE|CFM_BOLD|CFM_ITALIC|CFM_UNDERLINE|CFM_STRIKEOUT|
        CFM_OFFSET|CFM_BACKCOLOR|CFM_CHARSET;
    c.dwEffects=CFE_AUTOBACKCOLOR;
    c.bCharSet=DEFAULT_CHARSET;
    c.yHeight=n->points*20;
    c.crTextColor=inks[app.prefs.ink];
    lstrcpyW(c.szFaceName,faceNames[n->face]);
    return c;
}

void changeTextStyle(Note *n,int face,int points,BOOL apply){
    n->face=clamp(face,0,4);n->points=clamp(points,9,36);
    if(!apply)return;
    CHARFORMAT2W cf=defaults(n);
    cf.dwMask=CFM_FACE|CFM_SIZE;
    SendMessageW(n->edit,EM_SETCHARFORMAT,SCF_ALL,(LPARAM)&cf);
    CHARFORMAT2W base=cf;
    SendMessageW(n->edit,EM_SETCHARFORMAT,SCF_DEFAULT,(LPARAM)&base);
    touch(n);
}

void touch(Note *n){
    if(n->loading||n->closing)return;
    n->dirty=TRUE;
    if(!SetTimer(n->win,SAVE_TIMER,500,NULL))saveText(n);
}
void setPinned(Note *n,BOOL pin){
    n->pin=pin;
    if(!n->attached && app.prefs.mode==FLOATING)SetWindowPos(n->win,pin?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    InvalidateRect(n->win,NULL,FALSE);
    if(!n->loading)saveState(n);
}
void changeColor(Note *n,int i){
    n->color=clamp(i,0,5);
    SendMessageW(n->edit,EM_SETBKGNDCOLOR,0,papers[n->color]);
    InvalidateRect(n->win,NULL,FALSE);
    if(!n->loading)saveState(n);
}
static void paragraph(Note *n,int type){
    PARAFORMAT2 p={0};
    p.cbSize=sizeof(p);
    SendMessageW(n->edit,EM_GETPARAFORMAT,0,(LPARAM)&p);
    p.wNumbering=(WORD)(p.wNumbering==type?0:type);
    p.dwMask=PFM_NUMBERING|PFM_NUMBERINGSTART|PFM_NUMBERINGSTYLE|PFM_NUMBERINGTAB|PFM_OFFSET|PFM_STARTINDENT;
    p.dxStartIndent=0;
    p.dxOffset=p.wNumbering?360:0;
    p.wNumberingStart=1;
    p.wNumberingStyle=p.wNumbering==PFN_ARABIC?PFNS_PERIOD:0;
    p.wNumberingTab=360;
    SendMessageW(n->edit,EM_SETPARAFORMAT,0,(LPARAM)&p);
}
void format(Note *n,int action){
    CHARFORMAT2W c={0};
    c.cbSize=sizeof(c);
    SendMessageW(n->edit,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&c);
    if(action==BULLET||action==NUMBER)paragraph(n,action==BULLET?PFN_BULLET:PFN_ARABIC);
    else{
        if(action==CLEAR){c=defaults(n);paragraph(n,0);}
        else if(action>=INK0 && action<INK0+3){
            c.dwMask=CFM_COLOR;c.dwEffects=0;c.crTextColor=inks[action-INK0];
        }else if(action>=0&&action<=STRIKE){
            DWORD mask=effects[action];
            c.dwEffects=(c.dwMask&mask)&&(c.dwEffects&mask)?0:mask;
            c.dwMask=mask;
        }else return;
        SendMessageW(n->edit,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&c);
    }
    SetFocus(n->edit);
    InvalidateRect(n->win,NULL,FALSE);
    touch(n);
}

static int barHeight(Note *n,int w){return px(w<px(248,n->dpi)?60:36,n->dpi);}
static RECT button(Note *n,int i,int w,int h){
    int u=n->dpi, b=px(26,u), top=px(4,u), right=w-px(5,u);
    if(i>=PLUS){
        if(i==PLUS)return box(px(6,u),top,b,b);
        return box(right-(BTN_COUNT-i)*px(29,u),top,b,b);
    }
    int cols=w<px(248,u)?4:8;
    int pitch=min(px(34,u),(w-px(24,u))/cols);
    int left=(w-pitch*cols)/2;
    int y=h-barHeight(n,w)+(i/cols)*px(26,u);
    return box(left+(i%cols)*pitch+(pitch-b)/2,y,b,b);
}
static int buttonAt(Note *n,int x,int y){
    RECT r;GetClientRect(n->win,&r);
    for(int i=0;i<BTN_COUNT;i++)if(hit(button(n,i,r.right,r.bottom),x,y))return i;
    return -1;
}

static RECT editBounds(Note *n,int w,int h){
    int u=n->dpi,x=px(17,u),y=px(38,u);
    return box(x,y,max(1,w-2*x),max(1,h-y-barHeight(n,w)-px(6,u)));
}
static const WCHAR *toolText(Note *n,int i){
    return (i==CROSS && n->quick)?TR(done):localized(tips[i]);
}
void refreshTooltips(Note *n){
    if(!n->tip)return;
    for(int i=0;i<BTN_COUNT;i++){
        TOOLINFOW t={0};t.cbSize=sizeof(t);t.hwnd=n->win;
        t.uId=(UINT_PTR)i+1;t.lpszText=(LPWSTR)toolText(n,i);
        SendMessageW(n->tip,TTM_UPDATETIPTEXTW,0,(LPARAM)&t);
    }
}
static void layout(Note *n,BOOL init){
    RECT r;GetClientRect(n->win,&r);
    int w=r.right,h=r.bottom;
    if(!n->edit || !w || !h)return;
    RECT edit=editBounds(n,w,h);
    MoveWindow(n->edit,edit.left,edit.top,width(edit),height(edit),TRUE);
    for(int i=0;i<BTN_COUNT;i++){
        TOOLINFOW t={0};t.cbSize=sizeof(t);t.hwnd=n->win;t.uFlags=TTF_SUBCLASS;
        t.uId=(UINT_PTR)i+1;t.lpszText=(LPWSTR)toolText(n,i);
        t.rect=button(n,i,w,h);
        SendMessageW(n->tip,init?TTM_ADDTOOLW:TTM_NEWTOOLRECTW,0,(LPARAM)&t);
    }
}
void updateLayout(Note *n){
    layout(n,FALSE);
    updateSurface(n);
}
#include "paper.h"

static void newFonts(Note *n){
    if(n->icons)DeleteObject(n->icons);
    if(n->ui)DeleteObject(n->ui);
    if(n->caption)DeleteObject(n->caption);
    n->icons=font(ICONS,px(16*BUTTON_SCALE,n->dpi),400);
    n->caption=font(UI,px(15*BUTTON_SCALE,n->dpi),500);
    n->ui=font(UI,px(14,n->dpi),500);
}
static void drawButton(Note *n,HDC dc,int i,RECT b,COLORREF fg,COLORREF bg,BOOL on,COLORREF ink){
    int u=n->dpi*BUTTON_SCALE;
    if(n->hover==i||on){
        COLORREF c=mix(bg,fg,n->pressed==i?54:n->hover==i?34:27);
        if(n->hover==CROSS&&i==CROSS){c=RGB(186,47,50);fg=RGB(255,255,255);}
        fill(dc,b,c,px(6,u));
    }
    HFONT f=n->icons;
    if(i<=STRIKE || i==TEXTCOLOR||i==NUMBER)f=n->caption;
    if(i<=STRIKE){
        f=CreateFontW(-px(15,u),0,0,0,i==BOLD?750:500,i==ITALIC,i==UNDER,i==STRIKE,
            DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,UI);
    }
    if(i==TEXTCOLOR){
        fill(dc,box(b.left+px(6,u),b.bottom-px(6,u),width(b)-px(12,u),px(2,u)),ink,0);
        OffsetRect(&b,0,-px(2,u));
    }
    label(dc,f,b,(i==CROSS&&n->quick)?L"\xe73e":symbol(i),fg,DT_CENTER);
    if(i<=STRIKE)DeleteObject(f);
}
static void paintToolbar(Note *n,SheetBitmap *s){
    int w=s->w,h=s->h,u=n->dpi,b=px(26,u),tile=b*BUTTON_SCALE;
    COLORREF bg=papers[n->color],fg=mix(inks[0],bg,29),grip=mix(bg,fg,113);
    int space=w-px(153,u);
    if(space>px(48,u)){
        int center=px(36,u)+space/2;
        for(int j=-1;j<=1;j++)gripDot(s,center+j*px(6,u),px(16,u),px(3,u),grip);
    }
    for(int k=0;k<3;k++)for(int l=0;l<=k;l++)
        gripDot(s,w-px(10+(k-l)*4,u),h-px(10+l*4,u),px(2,u),grip);

    SheetBitmap strip={0};
    if(!newBitmap(&strip,BTN_COUNT*tile,tile))return;
    CHARFORMAT2W c={0};c.cbSize=sizeof(c);
    PARAFORMAT2 p={0};p.cbSize=sizeof(p);
    SendMessageW(n->edit,EM_GETCHARFORMAT,SCF_SELECTION,(LPARAM)&c);
    SendMessageW(n->edit,EM_GETPARAFORMAT,0,(LPARAM)&p);
    int pad=px(34,u);
    fill(strip.dc,box(0,0,strip.w,strip.h),bg,0);
    for(int y=0;y<b;y++){
        COLORREF shade=sheetColor(bg,pad,y+px(4,u),TRUE);
        fill(strip.dc,box(PLUS*tile,y*BUTTON_SCALE,strip.w-PLUS*tile,BUTTON_SCALE),shade,0);
    }
    for(int i=0;i<BTN_COUNT;i++){
        BOOL on=(i<=STRIKE && (c.dwMask&c.dwEffects&effects[i])) ||
            (i==BULLET&&p.wNumbering==1)||(i==NUMBER&&p.wNumbering==2);
        drawButton(n,strip.dc,i,box(i*tile,0,tile,tile),fg,bg,on,
            c.dwEffects&CFE_AUTOCOLOR?inks[0]:c.crTextColor);
    }
    GdiFlush();
    for(int i=0;i<BTN_COUNT;i++){
        RECT pos=button(n,i,w,h);
        if(pos.left<0 || pos.top<0 || pos.right>w || pos.bottom>h)continue;
        for(int y=0;y<b;y++){
            uint32_t *dst=s->pixels+(y+pos.top)*w+pos.left;
            uint32_t *src=strip.pixels+y*BUTTON_SCALE*strip.w+i*tile;
            for(int x=0;x<b;x++)dst[x]=sampleButton(src+x*BUTTON_SCALE,strip.w);
        }
    }
    freeBitmap(&strip);
}
static BOOL composePaper(Note *n,SheetBitmap *s,int w,int h){
    if(!newBitmap(s,w,h))return FALSE;
    BOOL visible=n->active||n->over||app.prefs.bar;
    int pad=px(34,n->dpi);
    RECT edit=editBounds(n,w,h);
    BYTE opacity=sheetAlpha(n);
    for(int y=0;y<h;y++){
        uint32_t color=asPixel(sheetColor(papers[n->color],pad,y,visible));
        uint32_t *row=s->pixels+(size_t)y*w;
        for(int x=0;x<w;x++)row[x]=color;
        if(opacity!=255 && y>=edit.top && y<edit.bottom){
            // The editor has its own opacity. Keep hit testing alive under it:
            // a fully transparent parent would pass clicks to the desktop.
            int a=opacity<128?2:1;
            uint32_t under=withAlpha(color,a);
            for(int x=edit.left;x<min(w,edit.right);x++)row[x]=under;
        }
    }
    if(visible)paintToolbar(n,s);
    smoothEdges(s,px(n->radius<0?app.prefs.radius:n->radius,n->dpi));
    return TRUE;
}

// Commit dimensions and all pixels in one operation. During an interactive
// resize the old complete frame stays on screen until the new one is ready.
static BOOL presentPaper(Note *n,int w,int h){
    if(n->presenting || !n->edit || w<=0 || h<=0 || IsIconic(n->win))return FALSE;
    n->presenting=TRUE;
    SheetBitmap frame={0};
    BOOL ok=composePaper(n,&frame,w,h);
    if(ok){
        POINT zero={0};SIZE sz={w,h};
        BLENDFUNCTION blend={AC_SRC_OVER,0,sheetAlpha(n),AC_SRC_ALPHA};
        ok=UpdateLayeredWindow(n->win,NULL,NULL,&sz,frame.dc,&zero,0,&blend,ULW_ALPHA);
        freeBitmap(&frame);
    }
    n->presenting=FALSE;
    return ok;
}
void updateSurface(Note *n){
    if(!n->edit||n->presenting||IsIconic(n->win))return;
    RECT r;GetClientRect(n->win,&r);
    SetLayeredWindowAttributes(n->edit,0,sheetAlpha(n),LWA_ALPHA);
    presentPaper(n,r.right,r.bottom);
    RedrawWindow(n->edit,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
}
static void resizePaper(Note *n,int w,int h){
    RECT r;GetClientRect(n->win,&r);
    if(w==r.right && h==r.bottom)return;
    if(presentPaper(n,w,h)){
        layout(n,FALSE);
        RedrawWindow(n->edit,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    }
}
static void hover(Note *n,HWND win,int i){
    if(!n->over||i!=n->hover){
        n->over=TRUE;n->hover=i;InvalidateRect(n->win,NULL,FALSE);
    }
    TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,win,0};
    TrackMouseEvent(&t);
}
static void leave(Note *n){
    POINT p;GetCursorPos(&p);ScreenToClient(n->win,&p);
    RECT r;GetClientRect(n->win,&r);
    n->over=PtInRect(&r,p);
    n->hover=-1;
    InvalidateRect(n->win,NULL,FALSE);
}
static void activateButton(Note *n,int i){
    RECT r;GetClientRect(n->win,&r);
    RECT b=button(n,i,r.right,r.bottom);
    POINT p={b.left,b.bottom};ClientToScreen(n->win,&p);
    switch(i){
    case PLUS: perform(NEWNOTE,n,p);break;
    case PALETTE:startMenu(COLORS,n,p);break;
    case TOPMOST:openPrefs(n);break;
    case OPTIONS:startMenu(PAPER,n,p);break;
    case CROSS:SendMessageW(n->win,WM_CLOSE,0,0);break;
    case TEXTCOLOR:startMenu(INKS,n,p);break;
    default:format(n,i);break;
    }
}
static LRESULT CALLBACK editor(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
    Note *n=(Note*)data;
    switch(m){
    case WM_PAINT:{
        LRESULT result=DefSubclassProc(w,m,wp,lp);
        if(GetWindowTextLengthW(w)==0){
            HDC dc=GetDC(w);
            RECT r;GetClientRect(w,&r);
            r.left=px(5,n->dpi);r.bottom=px(23,n->dpi);
            // A partial RichEdit repaint must not stamp the hint over its previous glyphs.
            RECT hint=r;
            hint.right=min(hint.right,hint.left+px(145,n->dpi));
            fill(dc,hint,papers[n->color],0);
            label(dc,n->ui,r,TR(placeholder),mix(papers[n->color],inks[0],164),DT_LEFT);
            ReleaseDC(w,dc);
        }
        return result;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        n->active=m==WM_SETFOCUS;InvalidateRect(n->win,NULL,FALSE);break;
    case WM_LBUTTONDOWN:
        if(n->attached)SetWindowPos(n->win,HWND_TOP,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);
        break;
    case WM_MOUSEMOVE:hover(n,w,-1);break;
    case WM_MOUSELEAVE:leave(n);break;
    case WM_CONTEXTMENU:{
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if(lp==-1){GetCaretPos(&p);ClientToScreen(w,&p);}
        startMenu(EDITMENU,n,p);return 0;
    }
    case WM_PASTE:
        SendMessageW(w,EM_PASTESPECIAL,CF_UNICODETEXT,0);return 0;
    case WM_KEYDOWN:{
        BOOL ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
        if(GetKeyState(VK_MENU)<0)break;
        int a=-1;
        if(ctrl){
            if(wp=='B')a=BOLD;
            if(wp=='I')a=ITALIC;
            if(wp=='U')a=UNDER;
            if(shift && wp=='X')a=STRIKE;
            if(shift && wp=='L')a=BULLET;
            if(shift && wp=='7')a=NUMBER;
            if(wp=='S'){saveText(n);return 0;}
            if(wp=='W'){PostMessageW(n->win,WM_CLOSE,0,0);return 0;}
            if(wp=='N'){PostMessageW(app.host,WM_NEWSHEET,0,0);return 0;}
        }
        if((ctrl&&wp=='V')||(shift&&wp==VK_INSERT)){SendMessageW(w,WM_PASTE,0,0);return 0;}
        if(a>=0){format(n,a);return 0;}
        break;
    }
    case WM_CHAR:
        if(GetKeyState(VK_CONTROL)<0 && (wp==2||wp==9||wp==21||wp==22||wp==23||wp==14||
            wp==19||wp==12||(wp==24&&GetKeyState(VK_SHIFT)<0)))return 0;
        break;
    case WM_NCDESTROY:RemoveWindowSubclass(w,editor,id);break;
    }
    return DefSubclassProc(w,m,wp,lp);
}

static LRESULT CALLBACK paperProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    Note *n=(Note*)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(m==WM_NCCREATE){
        n=(Note*)((CREATESTRUCTW*)lp)->lpCreateParams;n->win=w;
        SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)n);
    }
    if(!n)return DefWindowProcW(w,m,wp,lp);
    switch(m){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;BeginPaint(w,&ps);EndPaint(w,&ps);
        RECT r;GetClientRect(w,&r);
        if(!n->loading&&!n->placing)presentPaper(n,r.right,r.bottom);
        return 0;
    }
    case WM_ACTIVATE:
        n->active=LOWORD(wp)!=WA_INACTIVE;
        if(n->active && n->edit)SetFocus(n->edit);
        InvalidateRect(w,NULL,FALSE);return 0;
    case WM_SETFOCUS:if(n->edit)SetFocus(n->edit);return 0;
    case WM_SIZE:if(wp!=SIZE_MINIMIZED && n->edit && !n->presenting && !n->placing)updateLayout(n);return 0;
    case WM_DPICHANGED:{
        n->dpi=HIWORD(wp);
        RECT r=*(RECT*)lp;newFonts(n);
        if(!n->placing && !n->attached)desktopPlace(n,r);
        updateLayout(n);return 0;
    }
    case WM_GETMINMAXINFO:{
        MINMAXINFO *mi=(MINMAXINFO*)lp;
        mi->ptMinTrackSize.x=px(PAPER_MIN_W,n->dpi);
        mi->ptMinTrackSize.y=px(PAPER_MIN_H,n->dpi);return 0;
    }
    case WM_EXITSIZEMOVE:if(!n->loading)saveState(n);return 0;
    case WM_NCHITTEST:{
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&p);
        RECT r;GetClientRect(w,&r);
        if(r.right-p.x+r.bottom-p.y<=px(29,n->dpi)&&r.right-p.x<=px(20,n->dpi)&&r.bottom-p.y<=px(20,n->dpi))return HTBOTTOMRIGHT;
        return HTCLIENT;
    }
    case WM_NCLBUTTONDOWN:
        if(wp==HTBOTTOMRIGHT){
            RECT r;GetWindowRect(w,&r);
            n->resizeStart.x=GET_X_LPARAM(lp);n->resizeStart.y=GET_Y_LPARAM(lp);
            n->resizeSize.cx=width(r);n->resizeSize.cy=height(r);
            n->resizing=TRUE;SetCapture(w);return 0;
        }
        break;
    case WM_LBUTTONDOWN:{
        int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
        if(n->attached)SetWindowPos(w,HWND_TOP,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);
        int i=buttonAt(n,x,y);
        if(i>=0){n->pressed=i;SetCapture(w);InvalidateRect(w,NULL,FALSE);}
        else if(y<px(37,n->dpi)){
            n->dragging=TRUE;n->dragStart.x=x;n->dragStart.y=y;SetCapture(w);
        }else SetFocus(n->edit);
        return 0;
    }
    case WM_LBUTTONUP:{
        int b=n->pressed;
        if(GetCapture()==w)ReleaseCapture();
        if(b>=0&&b==buttonAt(n,GET_X_LPARAM(lp),GET_Y_LPARAM(lp)))activateButton(n,b);
        return 0;
    }
    case WM_CAPTURECHANGED:
        if(n->resizing||n->dragging){n->resizing=n->dragging=FALSE;saveState(n);}
        n->pressed=-1;InvalidateRect(w,NULL,FALSE);return 0;
    case WM_MOUSEMOVE:
        if(n->dragging){
            POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ClientToScreen(w,&p);
            RECT r;GetWindowRect(w,&r);
            RECT next=box(p.x-n->dragStart.x,p.y-n->dragStart.y,width(r),height(r));
            RECT area=workArea(p);
            if(p.y>=area.top && p.y<area.bottom)next=fit(next,area);
            desktopPlace(n,next);
        }else if(n->resizing){
            POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ClientToScreen(w,&p);
            int cx=n->resizeSize.cx+p.x-n->resizeStart.x;
            int cy=n->resizeSize.cy+p.y-n->resizeStart.y;
            RECT r;GetWindowRect(w,&r);POINT at={r.left,r.top};RECT area=workArea(at);
            cx=min(cx,area.right-r.left);cy=min(cy,area.bottom-r.top);
            resizePaper(n,max(px(PAPER_MIN_W,n->dpi),cx),max(px(PAPER_MIN_H,n->dpi),cy));
        }else hover(n,w,buttonAt(n,GET_X_LPARAM(lp),GET_Y_LPARAM(lp)));
        return 0;
    case WM_MOUSELEAVE:leave(n);return 0;
    case WM_SETCURSOR:
        if(n->dragging){SetCursor(LoadCursorW(NULL,IDC_SIZEALL));return TRUE;}
        if(n->resizing||LOWORD(lp)==HTBOTTOMRIGHT){SetCursor(LoadCursorW(NULL,IDC_SIZENWSE));return TRUE;}
        if(LOWORD(lp)==HTCLIENT && n->hover>=0){SetCursor(LoadCursorW(NULL,IDC_HAND));return TRUE;}
        break;
    case WM_CONTEXTMENU:{
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if(lp==-1)GetCursorPos(&p);
        startMenu(PAPER,n,p);return 0;
    }
    case WM_COMMAND:
        if(LOWORD(wp)==EDIT_ID && HIWORD(wp)==EN_CHANGE){
            if(GetWindowTextLengthW(n->edit)<=2)InvalidateRect(n->edit,NULL,FALSE);
            touch(n);
        }
        if(LOWORD(wp)==EDIT_ID && HIWORD(wp)==EN_MAXTEXT)MessageBeep(MB_ICONWARNING);
        return 0;
    case WM_NOTIFY:
        if(((NMHDR*)lp)->code==EN_SELCHANGE)InvalidateRect(w,NULL,FALSE);
        return 0;
    case WM_TIMER:if(wp==SAVE_TIMER)saveText(n);return 0;
    case WM_CLOSE:
        if(n->quick && GetWindowTextLengthW(n->edit)){
            if(saveText(n)){n->quick=FALSE;refreshTooltips(n);desktopUpdateNote(n,FALSE);}
        }else hideNote(n);
        return 0;
    case WM_QUERYENDSESSION:return saveText(n);
    case WM_DESTROY:
        if(!n->closing && !n->loading && !app.exiting && n->dirty && IsWindow(n->edit))saveText(n);
        break;
    case WM_NCDESTROY:{
        if(!app.exiting && n->attached && !n->closing && !n->loading && app.host){
            cancelMenu();
            PostMessageW(app.host,WM_DESKUPDATE,EVENT_OBJECT_DESTROY,1);
        }
        Note **q=&app.notes;while(*q && *q!=n)q=&(*q)->next;
        if(*q)*q=n->next;
        if(n->tip)DestroyWindow(n->tip);
        DeleteObject(n->ui);DeleteObject(n->icons);DeleteObject(n->caption);
        SetWindowLongPtrW(w,GWLP_USERDATA,0);
        if(!n->loading)release(n);
        break;
    }
    }
    return DefWindowProcW(w,m,wp,lp);
}

void registerPaper(void){
    WNDCLASSEXW c={0};c.cbSize=sizeof(c);c.hInstance=app.inst;
    c.hCursor=LoadCursorW(NULL,IDC_ARROW);c.hIcon=app.icon;
    c.lpszClassName=NOTE;c.lpfnWndProc=paperProc;
    c.style=CS_HREDRAW|CS_VREDRAW|CS_DBLCLKS;
    RegisterClassExW(&c);
}
void showNote(Note *n,BOOL focus){
    BOOL changed=n->hidden;
    n->hidden=FALSE;
    desktopUpdateNote(n,focus);
    if(changed)saveState(n);
}
void hideNote(Note *n){
    if(n->hidden||n->closing)return;
    n->hidden=TRUE;
    if(saveText(n))desktopUpdateNote(n,FALSE);
    else n->hidden=FALSE;
}
Note *makeNote(POINT p,Note *copy,const WCHAR *id){
    if(copy && !saveText(copy))return NULL;
    if(!app.rich)app.rich=LoadLibraryExW(L"msftedit.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!app.rich)return NULL;
    Note *n=allocate(sizeof(*n));
    if(!n)return NULL;
    n->loading=TRUE;n->hover=n->pressed=-1;
    n->dpi=monitorDpi(p);
    n->color=app.prefs.color;n->face=app.prefs.face;n->points=app.prefs.points;
    n->radius=n->opacity=-1;
    int size=px(320,n->dpi),d=px(18,n->dpi);
    RECT area=workArea(p);
    n->rect=fit(box(p.x+d,p.y+d,size,size),area);
    if(id){lstrcpynW(n->id,id,COUNT(n->id));stateFor(n);}
    else {
        for(int i=0;i<12;i++){
            BOOL overlap=FALSE;
            for(Note *q=app.notes;q;q=q->next){
                RECT rr;GetWindowRect(q->win,&rr);
                if(!q->hidden && abs(rr.left-n->rect.left)<d&&abs(rr.top-n->rect.top)<d){overlap=TRUE;break;}
            }
            if(!overlap)break;
            int dx=p.x>(area.left+area.right)/2?-2*d:2*d;
            int dy=p.y>(area.top+area.bottom)/2?-2*d:2*d;
            OffsetRect(&n->rect,dx,dy);n->rect=fit(n->rect,area);
        }
        newId(n->id);
        if(copy){
            n->color=copy->color;n->radius=copy->radius;n->opacity=copy->opacity;
            n->face=copy->face;n->points=copy->points;
        }
    }
    RECT r=n->rect;
    HWND w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_NOPARENTNOTIFY,NOTE,APP,WS_POPUP|WS_CLIPCHILDREN,
        r.left,r.top,width(r),height(r),NULL,NULL,app.inst,n);
    if(!w){release(n);return NULL;}
    n->dpi=GetDpiForWindow(w);newFonts(n);
    n->edit=CreateWindowExW(WS_EX_LAYERED,L"RICHEDIT50W",L"",WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_AUTOVSCROLL|
        ES_WANTRETURN|ES_NOHIDESEL|ES_NOOLEDRAGDROP,0,0,0,0,w,(HMENU)(INT_PTR)EDIT_ID,app.inst,NULL);
    if(!n->edit)goto fail;
    SetWindowSubclass(n->edit,editor,1,(DWORD_PTR)n);
    n->tip=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE,TOOLTIPS_CLASSW,NULL,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
        CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,w,NULL,app.inst,NULL);
    layout(n,TRUE);
    SendMessageW(n->edit,EM_EXLIMITTEXT,0,LIMIT);
    SendMessageW(n->edit,EM_SETEDITSTYLEEX,SES_EX_NOTABLE,SES_EX_NOTABLE);
    CHARFORMAT2W c=defaults(n);
    SendMessageW(n->edit,EM_SETCHARFORMAT,SCF_ALL,(LPARAM)&c);
    changeColor(n,n->color);
    if(id||copy){
        WCHAR orig[64];lstrcpyW(orig,n->id);
        if(copy)lstrcpyW(n->id,copy->id);
        if(!readText(n))goto fail;
        if(!GetWindowTextLengthW(n->edit))
            SendMessageW(n->edit,EM_SETCHARFORMAT,SCF_ALL,(LPARAM)&c);
        lstrcpyW(n->id,orig);
    }
    SendMessageW(n->edit,EM_SETEVENTMASK,0,ENM_CHANGE|ENM_SELCHANGE);
    if(n->pin)setPinned(n,TRUE);
    n->next=app.notes;app.notes=n;
    n->loading=FALSE;updateSurface(n);
    if(!id){n->dirty=TRUE;saveText(n);}
#ifndef LISTIK_TEST
    if(!n->hidden)desktopUpdateNote(n,!id&&!app.desk.passive);
#endif
    return n;
fail:
    DestroyWindow(w);release(n);return NULL;
}
