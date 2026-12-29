// Private rendering routines for note.c. Pixels are premultiplied BGRA.
#pragma once

typedef struct {
    HDC dc;
    HBITMAP image;
    HGDIOBJ old;
    uint32_t *pixels;
    int w,h;
} SheetBitmap;

static void freeBitmap(SheetBitmap *b){
    if(b->old)SelectObject(b->dc,b->old);
    if(b->image)DeleteObject(b->image);
    if(b->dc)DeleteDC(b->dc);
    *b=(SheetBitmap){0};
}

static BOOL newBitmap(SheetBitmap *b,int w,int h){
    if(w<1||h<1||(uint64_t)w*h>67108864)return FALSE;
    BITMAPINFO bi={0};
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;
    bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
    b->w=w;b->h=h;
    b->dc=CreateCompatibleDC(NULL);
    if(b->dc)b->image=CreateDIBSection(b->dc,&bi,DIB_RGB_COLORS,(void**)&b->pixels,NULL,0);
    if(b->image)b->old=SelectObject(b->dc,b->image);
    if(!b->old){freeBitmap(b);return FALSE;}
    return TRUE;
}

static uint32_t asPixel(COLORREF c){
    return 0xff000000u|(GetRValue(c)<<16)|(GetGValue(c)<<8)|GetBValue(c);
}
static uint32_t withAlpha(uint32_t c,int a){
    uint32_t r=(((c>>16)&255)*a+127)/255,g=(((c>>8)&255)*a+127)/255,b=((c&255)*a+127)/255;
    return ((uint32_t)a<<24)|(r<<16)|(g<<8)|b;
}

// Fully covered pixels cost a pair of distance comparisons. Sample just the
// pixels crossed by the arc on an 8x8 grid, mirrored into all four corners.
static int coverage(int x,int y,int radius){
    int dx=radius-x,dy=radius-y,rr=radius*radius;
    if(dx*dx+dy*dy<=rr)return 255;
    if((dx-1)*(dx-1)+(dy-1)*(dy-1)>=rr)return 0;
    int count=0;
    for(int row=1;row<16;row+=2)for(int col=1;col<16;col+=2){
        int a=dx*16-col,b=dy*16-row;
        count+=a*a+b*b<=rr*256;
    }
    return (count*255+32)/64;
}
static void smoothEdges(SheetBitmap *s,int radius){
    int w=s->w,h=s->h,r=min(radius,min(w,h)/2);
    for(int y=0;y<r;y++)for(int x=0;x<r;x++){
        int a=coverage(x,y,r);
        if(a==255)break;
        int left=y*w+x,right=y*w+w-1-x,below=(h-1-2*y)*w;
        uint32_t *p=s->pixels;
        p[left]=withAlpha(p[left],a);p[right]=withAlpha(p[right],a);
        p[left+below]=withAlpha(p[left+below],a);
        p[right+below]=withAlpha(p[right+below],a);
    }
}

static BYTE sheetAlpha(const Note *n){
    return (BYTE)MulDiv(n->opacity<0?app.prefs.opacity:n->opacity,255,100);
}

static COLORREF sheetColor(COLORREF bg,int pad,int y,BOOL visible){
    if(y>=pad)return bg;
    return mix(bg,RGB(142,100,26),(visible?22:9)*(pad-y)/pad);
}

// Render only the small buttons at 4x. The native RichEdit keeps its original
// resolution, selection, caret, IME handling and text metrics.
#define BUTTON_SCALE 4
static uint32_t sampleButton(const uint32_t *p,int stride){
    uint32_t rb=0x080008,g=0x000800;
    for(int y=0;y<BUTTON_SCALE;y++,p+=stride)for(int x=0;x<BUTTON_SCALE;x++){
        rb+=p[x]&0xff00ff;g+=p[x]&0x00ff00;
    }
    return 0xff000000u|((rb>>4)&0xff00ff)|((g>>4)&0xff00);
}
static void gripDot(SheetBitmap *s,int x,int y,int d,COLORREF c){
    for(int j=0;j<d;j++)for(int i=0;i<d;i++){
        if(x+i<0||y+j<0||x+i>=s->w||y+j>=s->h)continue;
        int hits=0;
        for(int v=1;v<16;v+=2)for(int u=1;u<16;u+=2){
            int dx=i*16+u-8*d,dy=j*16+v-8*d;
            hits+=dx*dx+dy*dy<=64*d*d;
        }
        uint32_t *p=&s->pixels[(y+j)*s->w+x+i];
        COLORREF prev=RGB((*p>>16)&255,(*p>>8)&255,*p&255);
        *p=asPixel(mix(prev,c,(255*hits+32)/64));
    }
}
