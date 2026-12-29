#include "listik.h"

static BOOL directory(const WCHAR *path){
    if(CreateDirectoryW(path,NULL)) return TRUE;
    DWORD a=GetFileAttributesW(path);
    return a!=INVALID_FILE_ATTRIBUTES && (a&FILE_ATTRIBUTE_DIRECTORY);
}

BOOL initStore(BOOL local){
    WCHAR dir[CAP];
    if(!GetModuleFileNameW(NULL,app.exe,CAP) || lstrlenW(app.exe)>CAP-128)return FALSE;
    lstrcpyW(dir,app.exe);
    WCHAR *end=wcsrchr(dir,L'\\');
    if(!end)return FALSE;
    *end=0;
    wsprintfW(app.root,L"%s\\portable.txt",dir);
    if(local || GetFileAttributesW(app.root)!=INVALID_FILE_ATTRIBUTES)
        wsprintfW(app.root,L"%s\\data",dir);
    else {
        if(FAILED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA,NULL,0,dir)))return FALSE;
        wsprintfW(app.root,L"%s\\Listik",dir);
    }
    if(!directory(app.root))return FALSE;
    wsprintfW(dir,L"%s\\notes",app.root);
    if(!directory(dir))return FALSE;
    wsprintfW(dir,L"%s\\trash",app.root);
    return directory(dir);
}

void notePath(WCHAR *path,const Note *n,const WCHAR *ext){
    wsprintfW(path,L"%s\\notes\\%s.%s",app.root,n->id,ext);
}
void newId(WCHAR *id){
    SYSTEMTIME t; GetLocalTime(&t);
    GUID g; CoCreateGuid(&g);
    wsprintfW(id,L"%04d%02d%02d-%02d%02d%02d-%08x%04x",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,g.Data1,g.Data2);
}

static DWORD CALLBACK streamOut(DWORD_PTR f,LPBYTE data,LONG len,LONG *done){
    DWORD count=0;
    BOOL ok=WriteFile((HANDLE)f,data,(DWORD)len,&count,NULL);
    *done=(LONG)count;
    return ok&&*done==len ? 0 : 1;
}
static DWORD CALLBACK streamIn(DWORD_PTR f,LPBYTE data,LONG len,LONG *done){
    DWORD count=0;
    BOOL ok=ReadFile((HANDLE)f,data,(DWORD)len,&count,NULL);
    *done=(LONG)count;
    return ok?0:1;
}

static BOOL replaceFile(Note *n,const WCHAR *ext,const void *bytes,DWORD size){
    WCHAR file[CAP],tmp[CAP];
    notePath(file,n,ext);
    wsprintfW(tmp,L"%s.tmp",file);
    HANDLE h=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return FALSE;
    BOOL ok;
    if(bytes){
        DWORD total=0;
        ok=WriteFile(h,bytes,size,&total,NULL)&&total==size;
    }else{
        EDITSTREAM s={(DWORD_PTR)h,0,streamOut};
        SendMessageW(n->edit,EM_STREAMOUT,SF_RTFNOOBJS,(LPARAM)&s);
        ok=!s.dwError && GetFileSize(h,NULL)>0;
    }
    if(!CloseHandle(h))ok=FALSE;
    if(ok && MoveFileExW(tmp,file,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return TRUE;
    DeleteFileW(tmp);
    return FALSE;
}

BOOL saveState(Note *n){
    WCHAR info[320];
    if(!n->placing && IsWindow(n->win) && !IsIconic(n->win) &&
        (!n->attached || IsWindow(GetParent(n->win))))GetWindowRect(n->win,&n->rect);
    RECT r=n->rect;
    int count=wsprintfW(info,L"\xfeff[paper]\r\nx=%d\r\ny=%d\r\nw=%d\r\nh=%d\r\n"
        L"dpi=%d\r\ncolor=%d\r\npin=%d\r\nhidden=%d\r\n"
        L"radius=%d\r\nopacity=%d\r\nface=%d\r\npoints=%d\r\n",
        r.left,r.top,width(r),height(r),n->dpi,n->color,!!n->pin,!!n->hidden,n->radius,n->opacity,n->face,n->points);
    return replaceFile(n,L"ini",info,(DWORD)(count*sizeof(WCHAR)));
}

void stateFor(Note *n){
    WCHAR file[CAP];notePath(file,n,L"ini");
    if(GetFileAttributesW(file)==INVALID_FILE_ATTRIBUTES)return;
    #define VALUE(k,d) ((int)GetPrivateProfileIntW(L"paper",L##k,(d),file))
    POINT p={clamp(VALUE("x",n->rect.left),-100000,100000),
             clamp(VALUE("y",n->rect.top),-100000,100000)};
    n->dpi=monitorDpi(p);
    int prev=clamp(VALUE("dpi",96),48,960);
    int w=MulDiv(clamp(VALUE("w",320),100,32000),n->dpi,prev);
    int h=MulDiv(clamp(VALUE("h",320),100,32000),n->dpi,prev);
    n->rect=fit(box(p.x,p.y,max(px(PAPER_MIN_W,n->dpi),w),
        max(px(PAPER_MIN_H,n->dpi),h)),workArea(p));
    n->color=clamp(VALUE("color",0),0,5);
    n->pin=VALUE("pin",0)!=0;
    n->hidden=VALUE("hidden",0)!=0;
    n->radius=clamp(VALUE("radius",-1),-1,36);
    int op=VALUE("opacity",-1);n->opacity=op<0?-1:clamp(op,45,100);
    n->face=clamp(VALUE("face",app.prefs.face),0,4);
    n->points=clamp(VALUE("points",app.prefs.points),9,36);
    #undef VALUE
}

BOOL saveText(Note *n){
    if(n->loading || n->closing)return TRUE;
    KillTimer(n->win,SAVE_TIMER);
    BOOL ok=TRUE;
    if(n->dirty){
        ok=replaceFile(n,L"rtf",NULL,0);
        if(ok){
            int len=GetWindowTextLengthW(n->edit);
            DWORD maxlen=(DWORD)(len*2+8);
            WCHAR *txt=allocate(maxlen*sizeof(WCHAR));
            if(!txt)ok=FALSE;
            if(txt){
                GETTEXTEX opts={maxlen*sizeof(WCHAR),GT_USECRLF,1200,NULL,NULL};
                LRESULT count=SendMessageW(n->edit,EM_GETTEXTEX,(WPARAM)&opts,(LPARAM)txt);
                int bytes=count>0?WideCharToMultiByte(CP_UTF8,0,txt,(int)count,NULL,0,NULL,NULL):0;
                char *buf=allocate((SIZE_T)bytes+1);
                ok=buf && (count==0 || (bytes && WideCharToMultiByte(CP_UTF8,0,txt,(int)count,buf,bytes,NULL,NULL)));
                if(ok)ok=replaceFile(n,L"txt",buf,(DWORD)bytes);
                release(buf);
                release(txt);
            }
        }
        if(ok)n->dirty=FALSE;
    }
    ok=saveState(n) && ok;
    if(!ok&&!n->saveError){
        n->saveError=TRUE;
        warn(n->win,TR(noteSaveError));
    }
    if(ok)n->saveError=FALSE;
    return ok;
}

BOOL readText(Note *n){
    WCHAR file[CAP];
    notePath(file,n,L"rtf");
    HANDLE f=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if(f==INVALID_HANDLE_VALUE)return FALSE;
    EDITSTREAM s={(DWORD_PTR)f,0,streamIn};
    char sig[5];DWORD got;
    BOOL ok=GetFileSize(f,NULL)<=16*1024*1024 &&
        ReadFile(f,sig,5,&got,NULL) && got==5 && !memcmp(sig,"{\\rtf",5);
    if(ok){
        SetFilePointer(f,0,NULL,FILE_BEGIN);
        SendMessageW(n->edit,EM_STREAMIN,SF_RTF,(LPARAM)&s);
        ok=s.dwError==0;
    }
    CloseHandle(f);
    SendMessageW(n->edit,EM_SETSEL,0,0);
    SendMessageW(n->edit,EM_EMPTYUNDOBUFFER,0,0);
    return ok;
}

BOOL moveTrash(Note *n){
    const WCHAR *ext[]={L"ini",L"txt",L"rtf"};
    WCHAR source[CAP],dest[CAP];
    int i;
    for(i=0;i<3;i++){
        notePath(source,n,ext[i]);
        wsprintfW(dest,L"%s\\trash\\%s.%s",app.root,n->id,ext[i]);
        if(!MoveFileW(source,dest))break;
    }
    if(i==3)return TRUE;
    while(i-->0){
        notePath(source,n,ext[i]);
        wsprintfW(dest,L"%s\\trash\\%s.%s",app.root,n->id,ext[i]);
        MoveFileW(dest,source);
    }
    return FALSE;
}

int loadAll(void){
    WCHAR pattern[CAP];WIN32_FIND_DATAW entry;
    wsprintfW(pattern,L"%s\\notes\\*.rtf",app.root);
    HANDLE search=FindFirstFileW(pattern,&entry);
    if(search==INVALID_HANDLE_VALUE)return 0;
    int opened=0,errors=0;
    POINT p={72,72};
    do{
        if(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
        WCHAR *dot=wcsrchr(entry.cFileName,L'.');
        if(!dot || dot-entry.cFileName>=63)continue;
        *dot=0;
        Note *q=app.notes;while(q && lstrcmpiW(q->id,entry.cFileName))q=q->next;
        if(q || makeNote(p,NULL,entry.cFileName))opened++;else errors++;
        p.x+=24;p.y+=24;
    }while(FindNextFileW(search,&entry));
    FindClose(search);
    if(errors)warn(NULL,TR(readError));
    return opened;
}
BOOL saveAll(void){
    BOOL ok=TRUE;
    for(Note *n=app.notes;n;n=n->next)if(!saveText(n))ok=FALSE;
    return ok;
}
