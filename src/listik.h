#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define _RICHEDIT_VER 0x0800
#define COBJMACROS
#include <windows.h>
#include <windowsx.h>
#include <ole2.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <richedit.h>
#include <stdint.h>
#include <wchar.h>

#define COUNT(x) ((int)(sizeof(x)/sizeof((x)[0])))
typedef enum { UI_AUTO, UI_ENGLISH, UI_RUSSIAN, UI_GERMAN, UI_SPANISH, UI_CHINESE, UI_COUNT } Language;
typedef enum {
#define STRING(key,en,ru,de,es,zh) TXT_##key,
#include "strings.inc"
#undef STRING
    TXT_COUNT
} TextId;
const WCHAR *localized(TextId id);
const WCHAR *translation(TextId id,int language);
void refreshLanguage(void);
#define TR(key) localized(TXT_##key)
#define APP TR(name)
#define ID_ICON 101
#ifdef LISTIK_PROBE
#define HOST L"Listik.Host.Test03"
#define INSTANCE_NAME L"Local\\Listik.Test.03"
#else
#define HOST L"Listik.Host.03"
#define INSTANCE_NAME L"Local\\Listik.SingleInstance.01"
#endif
#define NOTE L"Listik.Paper.03"
#define POPUP L"Listik.Popup.03"
#define WM_TRAY (WM_APP+10)
#define WM_NEWSHEET (WM_APP+11)
#define WM_DESKUPDATE (WM_APP+12)
#define WM_SHELLNEW (WM_APP+13)
#define DESK_RETRY 48
#define DESK_REFRESH 49
#define DESK_FALLBACK 50
#define VERSION L"0.5.0 beta"
enum ViewMode { REPLACE_ICONS, DESKTOP_ALWAYS, FLOATING };
enum DesktopState { DESK_UNAVAILABLE, ICONS_VISIBLE, ICONS_HIDDEN };
typedef struct {
    int mode,face,points,color,radius,opacity,bar,ink,language;
} Settings;
typedef struct {
    HWND root,view,list;
    DWORD thread;
    HWINEVENTHOOK events;
    int state;
    BOOL switching,pendingCreate,passive;
    UINT retries;
    POINT pendingPoint;
} Desktop;
#define LIMIT 131072
#define CAP 1024
#define UI L"Segoe UI"
#define ICONS L"Segoe MDL2 Assets"
#define SAVE_TIMER 4
#define EDIT_ID 100
#define PAPER_MIN_W 180
#define PAPER_MIN_H 140

typedef struct Note {
    struct Note *next;
    HWND win,edit,tip;
    WCHAR id[64];
    UINT dpi;
    int color,hover,pressed;
    int radius,opacity,face,points;
    BOOL presenting,pin,hidden,quick,dirty,loading,active,over,closing,saveError,resizing,dragging,attached,placing;
    POINT dragStart;
    POINT resizeStart;
    SIZE resizeSize;
    RECT rect;
    HFONT icons,ui,caption;
} Note;

typedef struct {
    HINSTANCE inst;
    HWND host;
    HMODULE rich;
    HICON icon;
    Note *notes;
    WCHAR root[CAP],exe[CAP],desktop[CAP];
    BOOL busy,warning,exiting;
    Settings prefs;
    Desktop desk;
    HWND panel;
    UINT taskbar,keys;
} App;
extern App app;
extern const COLORREF papers[6],inks[3];
extern const TextId paperNames[6];
void refreshTooltips(Note *n);
BOOL updateShellLabel(void);

enum Action {
    NONE, CREATE, NOTES, COLOR, NEWNOTE, NEWFOLDER, NEWTEXT,
    LINK, REFRESH, TERMINAL, EXPLORER, DISPLAY, PERSONAL, SHOW, HIDE, OPENFILES,
    AUTOSTART, SHELLNEW, ABOUT, QUIT, PIN, PREFS, CUSTOMIZE, COPYNOTE, TRASH, CLOSE, CUTTEXT,
    COPYTEXT, PASTETEXT, SELECTTEXT, UNDOEDIT, REDOEDIT, MORE, PREV,
    PAPER0=100, INK0=110, SHOWONE=200
};
enum MenuType { ROOT, ADD, LIST, PAPER, COLORS, INKS, EDITMENU };
enum Button { BOLD, ITALIC, UNDER, STRIKE, BULLET, NUMBER, TEXTCOLOR, CLEAR,
              PLUS, PALETTE, TOPMOST, OPTIONS, CROSS, BTN_COUNT };
static inline int px(int d,UINT dpi){ return MulDiv(d,(int)dpi,96); }
static inline int clamp(int x,int a,int b){return max(a,min(b,x));}
static inline void *allocate(SIZE_T n){return HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,n);}
static inline void release(void *p){if(p)HeapFree(GetProcessHeap(),0,p);}
static inline RECT box(int l,int t,int w,int h){RECT r={l,t,l+w,t+h};return r;}
static inline int width(RECT r){return r.right-r.left;}
static inline int height(RECT r){return r.bottom-r.top;}
static inline BOOL hit(RECT r,int x,int y){return x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;}
static inline COLORREF mix(COLORREF a,COLORREF b,int amount){
    int f=255-amount;
    return RGB((GetRValue(a)*f+GetRValue(b)*amount)/255,
               (GetGValue(a)*f+GetGValue(b)*amount)/255,
               (GetBValue(a)*f+GetBValue(b)*amount)/255);
}
RECT workArea(POINT p);
UINT monitorDpi(POINT p);
RECT fit(RECT r,RECT area);
void warn(HWND owner,const WCHAR *s);
HFONT font(const WCHAR *name,int size,int weight);
void label(HDC dc,HFONT f,RECT r,const WCHAR *text,COLORREF color,UINT align);
void fill(HDC dc,RECT r,COLORREF c,int radius);
BOOL darkMode(void);
BOOL toggleEnabled(int action);
BOOL setShellNew(BOOL enable);
void newFromExplorer(void);
void openLinkFile(const WCHAR *path,POINT p);
void perform(int action,Note *n,POINT p);
void startMenu(enum MenuType type,Note *n,POINT pt);
void registerMenu(void);
void registerPaper(void);
Note *makeNote(POINT p,Note *copy,const WCHAR *id);
void showNote(Note *n,BOOL focus);
void hideNote(Note *n);
void changeColor(Note *n,int i);
void setPinned(Note *n,BOOL pin);
void format(Note *n,int action);
void touch(Note *n);
BOOL initStore(BOOL local);
BOOL saveText(Note *n);
BOOL saveState(Note *n);
BOOL readText(Note *n);
BOOL moveTrash(Note *n);
int loadAll(void);
void newId(WCHAR *id);
void stateFor(Note *n);
void notePath(WCHAR *path,const Note *n,const WCHAR *ext);
BOOL saveAll(void);
void cancelMenu(void);
BOOL wantsWidget(int mode,int state,BOOL hidden);
void desktopRefresh(void);
void desktopStop(void);
void desktopTimer(UINT id);
void desktopUpdateNote(Note *n,BOOL focus);
void desktopRestore(void);
void desktopPlace(Note *n,RECT r);
BOOL desktopCanCreate(POINT p);
void desktopHint(void);
void desktopObserve(void);
void desktopOnChange(void);
void updateSurface(Note *n);
void updateLayout(Note *n);
void changeTextStyle(Note *n,int face,int points,BOOL apply);
void openPrefs(Note *n);
void initPrefs(void);
int welcome(void);
BOOL savePrefs(void);
extern const WCHAR *faceNames[5];
