#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

#define NC 16
#define NT 256
typedef struct {wchar_t *id,*title,name[32];int vis,size,scroll;RECT r;HWND hwnd;} Card;
typedef struct {wchar_t *name,*path,*image;int group,hidden,selected,iconSide,thumb;RECT hit;uint32_t *icon;} Tile;
static Card cards[NC];
static Tile tiles[NT];
static int count,apps,font=17,align;
static wchar_t cacheBase[MAX_PATH*2];
static HFONT heading;
static int split_tint;
static RECT marquee;static int marqueeOn;
static int marquee_hits(const Card *c,RECT a){RECT clip;return IntersectRect(&clip,&c->r,&a)!=0;}
static void writeproof(const wchar_t *file,const char *msg){
 HANDLE h=CreateFileW(file,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 if(h!=INVALID_HANDLE_VALUE){DWORD done;WriteFile(h,msg,(DWORD)strlen(msg),&done,0);CloseHandle(h);}
}
static DWORD readfile(const wchar_t *p,void *out,DWORD cap){
 HANDLE h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
 if(h==INVALID_HANDLE_VALUE)return 0;
 DWORD n=0;if(!ReadFile(h,out,cap,&n,0))n=0;CloseHandle(h);return n;
}
static uint32_t *icon_read(const wchar_t *path,int *side){
 unsigned char raw[64*64*4+1];DWORD n=readfile(path,raw,sizeof(raw));
 if(n!=48*48*4&&n!=64*64*4)return 0;
 uint32_t *p=malloc(n);if(p){memcpy(p,raw,n);*side=n==64*64*4?64:48;}return p;
}
static wchar_t *readutf(const wchar_t *f){
 HANDLE h=CreateFileW(f,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
 if(h==INVALID_HANDLE_VALUE)return 0;
 LARGE_INTEGER len;
 if(!GetFileSizeEx(h,&len)||len.QuadPart<1||len.QuadPart>=1048576){CloseHandle(h);return 0;}
 DWORD n=0,expected=(DWORD)len.QuadPart;
 char *b=malloc((size_t)expected+1);if(!b){CloseHandle(h);return 0;}
 BOOL ok=ReadFile(h,b,expected,&n,0);CloseHandle(h);
 if(!ok||n!=expected){free(b);return 0;}b[n]=0;
 int skip=n>=3&&(unsigned char)b[0]==239&&(unsigned char)b[1]==187&&(unsigned char)b[2]==191?3:0;
 int k=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,b+skip,(int)n-skip,0,0);
 if(k<1){free(b);return 0;}
 wchar_t *s=calloc((size_t)k+1,sizeof(wchar_t));if(!s){free(b);return 0;}
 MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,b+skip,(int)n-skip,s,k);free(b);return s;
}
static int split(wchar_t *line,wchar_t **a,int cap){
 int k=1;a[0]=line;
 for(;*line;line++)if(*line==L'\t'){*line=0;if(k==cap)return k;a[k++]=line+1;}
 return k;
}
static wchar_t *linepart(wchar_t **next){
 wchar_t *r=*next;if(!r||!*r)return 0;
 wchar_t *n=wcschr(r,L'\n');
 if(n){*n=0;*next=n+1;}else *next=0;
 size_t k=wcslen(r);if(k&&r[k-1]==L'\r')r[k-1]=0;return r;
}
static int find(const wchar_t *id){for(int i=0;i<count;i++)if(CompareStringOrdinal(cards[i].id,-1,id,-1,TRUE)==CSTR_EQUAL)return i;return -1;}
static int present(const wchar_t *p){DWORD a=GetFileAttributesW(p);return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY);}
static int clamp(int n,int l,int h){return n<l?l:n>h?h:n;}
static int load(const wchar_t *asset,const wchar_t *state,const wchar_t *manifest){
 wchar_t *a=readutf(asset);if(!a)return 0;
 wchar_t *b=readutf(state);if(!b)b=readutf(asset);if(!b){free(a);return 0;}
 wchar_t *cur=a,*q,*p[10];
 while((q=linepart(&cur)))if(split(q,p,10)>=6&&p[0][0]==L'G'&&count<NC&&find(p[1])<0){
   cards[count].id=p[1];cards[count].title=p[2];cards[count].size=40;count++;
 }
 cur=b;
 while((q=linepart(&cur))){
  int parts=split(q,p,10);if(parts<6)continue;int k=find(p[1]);if(k<0)continue;
  if(p[0][0]==L'G'){cards[k].title=*p[2]?p[2]:p[1];cards[k].vis=*p[3]==L'1';cards[k].size=clamp(_wtoi(p[4]),20,60);font=clamp(_wtoi(p[5]),12,28);align=parts>6?clamp(_wtoi(p[6]),0,2):0;}
  if(p[0][0]==L'T'&&apps<NT&&present(p[3])){
   Tile *t=&tiles[apps++];t->name=p[2];t->path=p[3];t->image=p[4];t->group=k;t->hidden=*p[5]==L'1';
  }
 }
 wchar_t *mf=readutf(manifest);
 if(mf){
  wchar_t *r=mf;
  wchar_t *slash=wcsrchr(manifest,L'\\');
  if(slash&&(size_t)(slash-manifest)<_countof(cacheBase)-40){
   wmemcpy(cacheBase,manifest,(size_t)(slash-manifest));
   cacheBase[slash-manifest]=0;
   while((q=linepart(&r)))if(split(q,p,10)==4&&wcsncmp(p[2],L"c-",2)==0&&!wcspbrk(p[2],L"\\/")&&wcslen(p[2])<32){
    for(int i=0;i<apps;i++)if(CompareStringOrdinal(tiles[i].path,-1,p[0],-1,TRUE)==CSTR_EQUAL&&!wcscmp(tiles[i].image,p[1])){
     wchar_t icon[1024];_snwprintf(icon,_countof(icon),L"%ls\\icons\\%ls",cacheBase,p[2]);
     int side=0;uint32_t *pix=icon_read(icon,&side);
     if(pix){free(tiles[i].icon);tiles[i].icon=pix;tiles[i].iconSide=side;}
    }
   }
  }
  free(mf);
 }
 for(int i=0;i<apps;i++)if(!tiles[i].icon&&wcsstr(tiles[i].path,L"\\Stored-App-Drops\\")&&wcslen(tiles[i].path)<2000){
  wchar_t disk[2100];_snwprintf(disk,_countof(disk),L"%ls.dzpx",tiles[i].path);
  tiles[i].icon=icon_read(disk,&tiles[i].iconSide);
 }
 return count==NC;
}
static uint32_t over(uint32_t dst,uint32_t src){
 unsigned int a=src>>24,inv=255-a;
 unsigned int A=a+(((dst>>24)*inv+127)/255),
 R=((src>>16)&255)+((((dst>>16)&255)*inv+127)/255),
 G=((src>>8)&255)+((((dst>>8)&255)*inv+127)/255),
 B=(src&255)+(((dst&255)*inv+127)/255);
 return (A<<24)|(R<<16)|(G<<8)|B;
}
static uint32_t color(uint32_t rgb,unsigned a){return (a<<24)|((((rgb>>16)&255)*a/255)<<16)|((((rgb>>8)&255)*a/255)<<8)|((rgb&255)*a/255);}
static void roundbox(uint32_t *buf,int w,int h,int x,int y,int dx,int dy,int rad,uint32_t c){
 if(dx<1||dy<1)return;
 int maxr=(dx<dy?dx:dy)/2;if(rad>maxr)rad=maxr;
 int l=clamp(x,0,w),r=clamp(x+dx,0,w),t=clamp(y,0,h),b=clamp(y+dy,0,h);
 for(int py=t;py<b;py++){int yy=py<y+rad?y+rad-py:py>=y+dy-rad?py-(y+dy-rad-1):0;
  uint32_t *row=buf+py*w;
  for(int px=l;px<r;px++){int xx=px<x+rad?x+rad-px:px>=x+dx-rad?px-(x+dx-rad-1):0;
   if(!xx||!yy||xx*xx+yy*yy<=rad*rad)row[px]=over(row[px],c);
  }
 }
}
static uint32_t icon_sample(const uint32_t *p,int src,int out,int x,int y){
 if(src==out)return p[y*src+x];
 int l=x*src,t=y*src,r=l+src,b=t+src;
 unsigned sums[4]={0}, den=src*src;
 for(int j=t/out;j<=(b-1)/out;j++)for(int i=l/out;i<=(r-1)/out;i++){
  unsigned weight=(unsigned)(min(r,(i+1)*out)-max(l,i*out))*(min(b,(j+1)*out)-max(t,j*out));
  uint32_t q=p[j*src+i];
  for(unsigned z=0;z<4;z++)sums[z]+=((q>>(z*8))&255)*weight;
 }
 uint32_t q=0;for(unsigned z=0;z<4;z++)q|=((sums[z]+den/2)/den)<<(z*8);return q;
}
static void puticon(uint32_t *buf,int w,int h,int x,int y,int size,const uint32_t *pix,int side){
 if(!pix||size<1||(side!=48&&side!=64))return;
 for(int a=0;a<size;a++){int yy=y+a;if(yy<0||yy>=h)continue;
  for(int b=0;b<size;b++){int xx=x+b;if(xx>=0&&xx<w)buf[yy*w+xx]=over(buf[yy*w+xx],icon_sample(pix,side,size,b,a));}
 }
}
// Fonts are drawn by GDI to a reusable glyph mask, then composed into the layered window.
typedef struct {HDC dc;HBITMAP bmp;HGDIOBJ old;uint32_t *mask;int width,height;} Glyph;
static int glyphcreate(Glyph *g,HDC dc,int width,int height){
 BITMAPINFO b={0};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);b.bmiHeader.biWidth=width;b.bmiHeader.biHeight=-height;b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;
 g->dc=CreateCompatibleDC(dc);if(!g->dc)return 0;
 g->bmp=CreateDIBSection(g->dc,&b,DIB_RGB_COLORS,(void**)&g->mask,0,0);
 if(!g->bmp||!g->mask){if(g->bmp)DeleteObject(g->bmp);DeleteDC(g->dc);return 0;}
 g->old=SelectObject(g->dc,g->bmp);g->width=width;g->height=height;
 SetTextColor(g->dc,RGB(255,255,255));SetBkMode(g->dc,TRANSPARENT);return 1;
}
static void glyphfree(Glyph *g){SelectObject(g->dc,g->old);DeleteObject(g->bmp);DeleteDC(g->dc);}
static void text(Glyph *g,uint32_t *buf,int w,int h,int x,int y,int tw,int th,const wchar_t *s,int how,HFONT f){
 if(tw<1||tw>g->width||th<1||th>g->height)return;
 memset(g->mask,0,(size_t)g->width*th*4);
 HGDIOBJ old=SelectObject(g->dc,f);RECT r={0,0,tw,th};
 DrawTextW(g->dc,s,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|(how==1?DT_CENTER:how==2?DT_RIGHT:DT_LEFT));
 GdiFlush();SelectObject(g->dc,old);
 for(int a=0;a<th;a++){int yy=y+a;if(yy<0||yy>=h)continue;for(int b=0;b<tw;b++){
  int xx=x+b;unsigned alpha=g->mask[a*g->width+b]&255;if(alpha&&xx>=0&&xx<w)buf[yy*w+xx]=over(buf[yy*w+xx],color(0xebf0f9,alpha));
 }}
}
static HFONT makefont(int p){return CreateFontW(-p,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");}
typedef struct {HWND win[100];int used,reuse;} Pieces;
static Pieces pieces[NC];
static int tight,parts;
static unsigned long pixelArea,painted;
static RECT ink(uint32_t *buf,int w,int h,RECT clip){
 RECT a={clip.right,clip.bottom,clip.left,clip.top};
 for(int y=clip.top;y<clip.bottom&&y<h;y++)for(int x=clip.left;x<clip.right&&x<w;x++)if(buf[y*w+x]>>24){
  if(x<a.left)a.left=x;if(y<a.top)a.top=y;if(x>=a.right)a.right=x+1;if(y>=a.bottom)a.bottom=y+1;
 }
 return a;
}
static int offline;
// Show desktop surfaces in one nonactivating operation below application windows.
static HWND desktop_anchor(void){
 HWND shell=GetShellWindow(),desktop=0;DWORD ours=GetCurrentProcessId();
 for(HWND p=GetTopWindow(0);p;p=GetWindow(p,GW_HWNDNEXT))
  if(IsWindowVisible(p)&&(p==shell||FindWindowExW(p,0,L"SHELLDLL_DefView",0))){desktop=p;break;}
 if(!desktop)desktop=shell;
 if(desktop){
  for(HWND p=GetWindow(desktop,GW_HWNDPREV);p;p=GetWindow(p,GW_HWNDPREV)){
   DWORD pid=0;GetWindowThreadProcessId(p,&pid);if(pid==ours)continue;
   if(!(GetWindowLongPtrW(p,GWL_EXSTYLE)&WS_EX_TOPMOST))return p;
   break;
  }
 }
 HWND fg=GetForegroundWindow();DWORD pid=0;if(fg)GetWindowThreadProcessId(fg,&pid);
 if(fg&&fg!=desktop&&fg!=shell&&pid!=ours&&!(GetWindowLongPtrW(fg,GWL_EXSTYLE)&WS_EX_TOPMOST))return fg;
 return HWND_TOP;
}
static BOOL desktop_reveal(HWND h){
 if(offline){ShowWindow(h,SW_SHOWNOACTIVATE);return IsWindowVisible(h);}
 return SetWindowPos(h,desktop_anchor(),0,0,0,0,SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER);
}
static BOOL push_piece(Card *c,HDC screen,HDC dc,RECT a){
 int ww=a.right-a.left,hh=a.bottom-a.top;
 if(ww<1||hh<1)return TRUE;
 Pieces *p=&pieces[c-cards];
 if(p->reuse>=100)return FALSE;
 HWND win;
 if(p->reuse<p->used){win=p->win[p->reuse++];}
 else{win=CreateWindowExW(WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT,L"DZPureNativeMemoryProbe",L"Desktop group ink",WS_POPUP,c->r.left+a.left,c->r.top+a.top,ww,hh,c->hwnd,0,GetModuleHandleW(0),0);
  if(!win)return FALSE;p->win[p->used++]=win;p->reuse++;
 }
 POINT pt={c->r.left+a.left,c->r.top+a.top},src={a.left,a.top};SIZE z={ww,hh};BLENDFUNCTION f={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 if(!UpdateLayeredWindow(win,screen,&pt,&z,dc,&src,0,&f,ULW_ALPHA))return FALSE;
 if(!IsWindowVisible(win)&&!desktop_reveal(win))return FALSE;
 pixelArea+=(unsigned long)ww*hh;parts++;
 return TRUE;
}
static BOOL piece_render(Card *c,HDC screen,HDC dc,uint32_t *bits,int w,int h){
 int a=w-78,id=(int)(c-cards),col=clamp((w-40)/(c->size+74),2,9),row=c->size+47,num=0;
 RECT head=ink(bits,w,h,(RECT){0,0,a,48}),ops=ink(bits,w,h,(RECT){a,0,w,48});
 for(int i=0;i<apps;i++)if(tiles[i].group==id&&!tiles[i].hidden)num++;
 Pieces *pieceset=&pieces[id];pieceset->reuse=0;
 if(marqueeOn&&marquee_hits(c,marquee)){
  if(!push_piece(c,screen,dc,ink(bits,w,h,(RECT){0,0,w,h})))return FALSE;
  while(pieceset->used>pieceset->reuse)DestroyWindow(pieceset->win[--pieceset->used]);
  return TRUE;
 }
 if(!push_piece(c,screen,dc,head)||!push_piece(c,screen,dc,ops))return FALSE;
 if(tight==1){
  for(int z=c->scroll*col,y=56;y<h&&z<num;y+=row,z+=col){
   RECT box=ink(bits,w,h,(RECT){0,y,w,clamp(y+row,0,h)});
   if(!push_piece(c,screen,dc,box))return FALSE;
  }
 }else if(tight==2){
  for(int z=0;z<num;z++){
   int x=18+(z%col)*(w-29)/col,y=56+(z/col)*row,cw=(w-29)/col-6;
   if(y>=h-6)continue;
   RECT box=ink(bits,w,h,(RECT){x,y,clamp(x+cw,0,w),clamp(y+row,0,h)});
   if(!push_piece(c,screen,dc,box))return FALSE;
  }
 }else{
  RECT box=ink(bits,w,h,(RECT){0,48,w,h});
  if(!push_piece(c,screen,dc,box))return FALSE;
 }
 while(pieceset->used>pieceset->reuse)DestroyWindow(pieceset->win[--pieceset->used]);
 return TRUE;
}

static int render(Card *c){
 int w=c->r.right-c->r.left,h=c->r.bottom-c->r.top;
 if(w<80||h<55||w>7680||h>4320)return 0;
 HDC screen=GetDC(0);if(!screen)return 0;HDC dc=CreateCompatibleDC(screen);
 if(!dc){ReleaseDC(0,screen);return 0;}
 BITMAPINFO b={0};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);b.bmiHeader.biWidth=w;b.bmiHeader.biHeight=-h;b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;
 uint32_t *bits=0;HBITMAP bmp=CreateDIBSection(dc,&b,DIB_RGB_COLORS,(void**)&bits,0,0);
 if(!bmp||!bits){if(bmp)DeleteObject(bmp);DeleteDC(dc);ReleaseDC(0,screen);return 0;}
 HGDIOBJ prev=SelectObject(dc,bmp);
 Glyph g={0};
 int ok=glyphcreate(&g,screen,w,50);
 if(ok){
  memset(bits,0,(size_t)w*h*4);if(!split_tint)roundbox(bits,w,h,0,0,w,h,14,color(0x101823,57));
  int left=align==1&&w>=245?78:16;
  text(&g,bits,w,h,left,0,w-78-left,48,c->title,align,heading);
  const wchar_t *op[2]={L"\x2212",L"+"};
  for(int i=0;i<2;i++){int x=w-77+34*i;roundbox(bits,w,h,x,11,28,26,13,color(0xffffff,38));text(&g,bits,w,h,x,11,28,26,op[i],1,heading);}
  int id=(int)(c-cards),col=clamp((w-40)/(c->size+74),2,9),num=0,row=c->size+47;
  HFONT label=makefont(clamp(11+(c->size-28)/5,10,15));
  int total=0;
  for(int i=0;i<apps;i++)if(tiles[i].group==id){SetRectEmpty(&tiles[i].hit);if(!tiles[i].hidden)total++;}
  int maxScroll=(total+col-1)/col-clamp((h-56)/row,1,999);
  c->scroll=clamp(c->scroll,0,clamp(maxScroll,0,999));
  for(int i=0;i<apps;i++)if(tiles[i].group==id&&!tiles[i].hidden){
   int index=num++-c->scroll*col;if(index<0)continue;
   int x=18+(index%col)*(w-29)/col,y=56+(index/col)*row,cw=(w-29)/col-6;
   if(y>=h-6)continue;
   tiles[i].hit=(RECT){x,y,clamp(x+cw,0,w),clamp(y+c->size+41,0,h-6)};
   roundbox(bits,w,h,x,y,cw,clamp(c->size+41,0,h-y-6),13,tiles[i].selected?color(0x81afff,97):color(0xffffff,18));
   puticon(bits,w,h,x+(cw-c->size)/2,y+9,c->size,tiles[i].icon,tiles[i].iconSide);
   if(!tiles[i].icon)text(&g,bits,w,h,x+(cw-c->size)/2,y+9,c->size,c->size,L"\x25a6",1,heading);
   text(&g,bits,w,h,x+6,y+c->size+12,cw-12,24,tiles[i].name,1,label);
  }
  if(marqueeOn&&marquee_hits(c,marquee)){
   RECT r={(LONG)(marquee.left-c->r.left),(LONG)(marquee.top-c->r.top),(LONG)(marquee.right-c->r.left),(LONG)(marquee.bottom-c->r.top)};
   int dx=r.right-r.left,dy=r.bottom-r.top;uint32_t outline=color(0x91c8ff,177);
   if(dx>0&&dy>0){roundbox(bits,w,h,r.left,r.top,dx,dy,0,color(0x7cb6ff,38));roundbox(bits,w,h,r.left,r.top,dx,1,0,outline);roundbox(bits,w,h,r.left,r.bottom-1,dx,1,0,outline);roundbox(bits,w,h,r.left,r.top,1,dy,0,outline);roundbox(bits,w,h,r.right-1,r.top,1,dy,0,outline);}
  }
  DeleteObject(label);glyphfree(&g);
  POINT pt={c->r.left,c->r.top},o={0,0};SIZE z={w,h};BLENDFUNCTION f={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
  if(tight)ok=piece_render(c,screen,dc,bits,w,h);
  else {ok=UpdateLayeredWindow(c->hwnd,screen,&pt,&z,dc,&o,0,&f,ULW_ALPHA)!=0;if(ok){pixelArea+=(unsigned long)w*h;parts++;}}
 }
 SelectObject(dc,prev);DeleteObject(bmp);DeleteDC(dc);ReleaseDC(0,screen);return ok;
}

#define REEDIT (WM_APP+47)
#define REGRID (WM_APP+48)
#define WIDTH(x) ((x).right-(x).left)
#define HEIGHT(x) ((x).bottom-(x).top)
static int offline,doTest,idleTest,onDemand,wantResident;
static UINT_PTR idleTimer;
static const wchar_t *layoutSignal;
static DWORD idleDelay=300000;
static int exit_requested;
static void arm_idle(void){if(!onDemand&&!idleTest)return;if(idleTimer)KillTimer(0,idleTimer);idleTimer=SetTimer(0,0,idleDelay,0);}
static void request_park(void){exit_requested=1;PostQuitMessage(0);}
static const wchar_t *statefile;
static RECT work;
static HWND edit, menu;
static Card *editCard,*menuCard;static int editCount,ime,menuMode,menuHot,menuTile=-1;
static WNDPROC originalEDIT;static HFONT editFont;
static int menuX,menuY,menuH;
#define MENU_TICK 0x7617
static HWND menuForeground;
static ULONGLONG menuOpened;
static int menuButtons;


static LRESULT CALLBACK windowproc(HWND,UINT,WPARAM,LPARAM);
static void draw(Card *c);
static void retile(int);
static void end_edit(int);
static void context(Card*,int,POINT);
static int shown(void){int n=0;for(int i=0;i<count;i++)n+=cards[i].vis!=0;return n;}
static int equal(const wchar_t*a,const wchar_t*b){return CompareStringOrdinal(a,-1,b,-1,TRUE)==CSTR_EQUAL;}
static int validRect(RECT r){return WIDTH(r)>0&&HEIGHT(r)>0;}
static int test_mode;


static int writefield(HANDLE h,const wchar_t *s){
 int cb=WideCharToMultiByte(CP_UTF8,0,s,-1,0,0,0,0);
 if(cb<1||cb>262144)return 0;
 char *b=malloc((size_t)cb);if(!b)return 0;
 WideCharToMultiByte(CP_UTF8,0,s,-1,b,cb,0,0);
 for(int i=0;i<cb-1;i++)if(b[i]=='\t'||b[i]=='\r'||b[i]=='\n')b[i]=' ';
 DWORD n;int ok=WriteFile(h,b,(DWORD)cb-1,&n,0)&&n==(DWORD)cb-1;free(b);return ok;
}
static int packet(HANDLE h,const wchar_t **p,int count){
 DWORD n;
 for(int k=0;k<count;k++){if(k&&!WriteFile(h,"\t",1,&n,0))return 0;if(!writefield(h,p[k]))return 0;}
 return WriteFile(h,"\r\n",2,&n,0);
}
static int save_state(void){
 if(offline&&!test_mode)return 1;
 size_t z=wcslen(statefile);if(z>32000)return 0;
 wchar_t *tmp=malloc((z+5)*sizeof(*tmp));if(!tmp)return 0;wcscpy(tmp,statefile);wcscat(tmp,L".tmp");
 HANDLE h=CreateFileW(tmp,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 if(h==INVALID_HANDLE_VALUE){free(tmp);return 0;}
 static const unsigned char bom[3]={239,187,191};DWORD nb;int ok=WriteFile(h,bom,3,&nb,0)&&nb==3;
 wchar_t f[12],a[12],k[12];_snwprintf(f,12,L"%d",font);_snwprintf(a,12,L"%d",align);
 for(int i=0;i<count&&ok;i++){Card *c=&cards[i];_snwprintf(k,12,L"%d",c->size);
  const wchar_t *r[]={L"G",c->id,c->title,c->vis?L"1":L"0",k,f,a};ok=packet(h,r,7);
  for(int j=0;j<apps&&ok;j++)if(tiles[j].group==i){Tile*t=&tiles[j];const wchar_t *p[]={L"T",c->id,t->name,t->path,t->image,t->hidden?L"1":L"0"};ok=packet(h,p,6);}
 }
 if(ok)ok=FlushFileBuffers(h);CloseHandle(h);
 if(ok)ok=MoveFileExW(tmp,statefile,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
 if(!ok)DeleteFileW(tmp);free(tmp);return ok;
}

static int save_layout(const wchar_t *signal){
 size_t n=wcslen(signal);if(n>30000)return 0;
 wchar_t *target=malloc((n+13)*sizeof(*target)),*tmp=malloc((n+17)*sizeof(*tmp));if(!target||!tmp){free(target);free(tmp);return 0;}
 wcscpy(target,signal);wcscat(target,L".bounds.tsv");wcscpy(tmp,target);wcscat(tmp,L".tmp");
 HANDLE f=CreateFileW(tmp,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 if(f==INVALID_HANDLE_VALUE){free(target);free(tmp);return 0;}
 wchar_t x[16],y[16],w[16],h[16];
 const wchar_t *row[]={L"WORK",x,y,w,h};
 RECT q=work;
 if(!validRect(q)&&!SystemParametersInfoW(SPI_GETWORKAREA,0,&q,0)){CloseHandle(f);DeleteFileW(tmp);free(target);free(tmp);return 0;}
 _snwprintf(x,16,L"%ld",q.left);_snwprintf(y,16,L"%ld",q.top);_snwprintf(w,16,L"%ld",WIDTH(q));_snwprintf(h,16,L"%ld",HEIGHT(q));
 int ok=packet(f,row,5);
 for(int i=0;i<count&&ok;i++)if(cards[i].vis){
  q=cards[i].r;
  _snwprintf(x,16,L"%ld",q.left);_snwprintf(y,16,L"%ld",q.top);_snwprintf(w,16,L"%ld",WIDTH(q));_snwprintf(h,16,L"%ld",HEIGHT(q));
  row[0]=cards[i].id;ok=packet(f,row,5);
 }
 if(ok)ok=FlushFileBuffers(f);CloseHandle(f);
 if(ok)ok=MoveFileExW(tmp,target,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
 if(!ok)DeleteFileW(tmp);free(target);free(tmp);return ok;
}

static void warn_save(void){if(!offline)MessageBoxW(0,L"\u65e0\u6cd5\u4fdd\u5b58\u5206\u533a\u8bbe\u7f6e\u3002",L"\u684c\u9762\u5e94\u7528\u5206\u533a",MB_OK|MB_ICONWARNING);}
static void save_notice(void){if(!save_state())warn_save();}
static int number(const wchar_t *s,int *v){wchar_t *end;long n=wcstol(s,&end,10);if(end==s||*end||n<1||n>NC)return 0;*v=(int)n;return 1;}
static int set_name(Card*c,const wchar_t *s){
 while(*s==L' '||*s==L'\t'||*s==L'\r'||*s==L'\n')s++;
 size_t n=wcslen(s);if(n>24)n=24;
 while(n&&(s[n-1]==L' '||s[n-1]==L'\r'||s[n-1]==L'\n'||s[n-1]==L'\t'))n--;
 if(!n)return 0;wmemcpy(c->name,s,n);c->name[n]=0;
 for(size_t i=0;i<n;i++)if(c->name[i]==L'\r'||c->name[i]==L'\n'||c->name[i]==L'\t')c->name[i]=L' ';
 c->title=c->name;save_notice();return 1;
}
static int set_count(int n){
 if(n<1||n>count||n==shown())return 0;int had=shown();
 if(n<had){for(int i=count-1;i>=0&&had>n;i--)if(cards[i].vis){cards[i].vis=0;had--;}}
 else{for(int i=0;i<count&&had<n;i++)if(!cards[i].vis){cards[i].vis=1;had++;}}
 retile(0);save_notice();return 1;
}
static void set_align(int n){if(n<0||n>2||n==align)return;align=n;for(int i=0;i<count;i++)if(cards[i].vis)draw(&cards[i]);save_notice();}
static void set_font(int n){if(n<12||n>28||n==font)return;font=n;HFONT old=heading;heading=makefont(font);if(old)DeleteObject(old);for(int i=0;i<count;i++)if(cards[i].vis)draw(&cards[i]);save_notice();}
static int under(Card *c,POINT p){int id=(int)(c-cards);p.x-=c->r.left;p.y-=c->r.top;for(int i=0;i<apps;i++)if(tiles[i].group==id&&!tiles[i].hidden&&PtInRect(&tiles[i].hit,p))return i;return -1;}
static Card *card_at(POINT p){for(int i=0;i<count;i++)if(cards[i].vis&&PtInRect(&cards[i].r,p))return &cards[i];return 0;}
typedef HINSTANCE (WINAPI *ShellFn)(HWND,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR,INT);
typedef UINT (WINAPI *DropQuery)(HANDLE,UINT,LPWSTR,UINT);
typedef VOID (WINAPI *DropFinish)(HANDLE);
typedef DWORD_PTR (WINAPI *IconFn)(LPCWSTR,DWORD,SHFILEINFOW*,UINT,UINT);
static HMODULE shell(void){return LoadLibraryExW(L"shell32.dll",0,LOAD_LIBRARY_SEARCH_SYSTEM32);}
static int launch(const wchar_t *p,const wchar_t *args){
 if(offline)return 0;
 HMODULE m=shell();if(!m)return 0;ShellFn open=(ShellFn)(void*)GetProcAddress(m,"ShellExecuteW");
 int ok=open&&(INT_PTR)open(0,L"open",p,args,0,SW_SHOWNORMAL)>32;
 FreeLibrary(m);
 if(!ok)MessageBoxW(0,L"\u65e0\u6cd5\u6253\u5f00\u8fd9\u4e2a\u5e94\u7528\u3002",L"\u684c\u9762\u5e94\u7528\u5206\u533a",MB_OK|MB_ICONWARNING);return ok;
}
static int resolve_shortcut(const wchar_t*p,wchar_t*out,int cap){
 HMODULE ole=LoadLibraryExW(L"ole32.dll",0,LOAD_LIBRARY_SEARCH_SYSTEM32);if(!ole)return 0;
 HRESULT(WINAPI*init)(LPVOID,DWORD)=(void*)GetProcAddress(ole,"CoInitializeEx");
 void(WINAPI*uninit)(void)=(void*)GetProcAddress(ole,"CoUninitialize");
 HRESULT(WINAPI*create)(REFCLSID,LPUNKNOWN,DWORD,REFIID,LPVOID*)=(void*)GetProcAddress(ole,"CoCreateInstance");
 const GUID cls={0x00021401,0,0,{0xc0,0,0,0,0,0,0,0x46}},iid={0x000214f9,0,0,{0xc0,0,0,0,0,0,0,0x46}},ip={0x0000010b,0,0,{0xc0,0,0,0,0,0,0,0x46}};
 HRESULT hr=init?init(0,COINIT_APARTMENTTHREADED):E_FAIL;int ok=0;IShellLinkW*link=0;IPersistFile*file=0;
 if(SUCCEEDED(hr)&&create&&SUCCEEDED(create(&cls,0,CLSCTX_INPROC_SERVER,&iid,(void**)&link))){
  if(SUCCEEDED(IShellLinkW_QueryInterface(link,&ip,(void**)&file))){
   if(SUCCEEDED(IPersistFile_Load(file,p,STGM_READ))&&SUCCEEDED(IShellLinkW_GetPath(link,out,cap,0,SLGP_RAWPATH))&&*out)ok=1;
   IPersistFile_Release(file);
  }
  IShellLinkW_Release(link);
 }
 if(SUCCEEDED(hr)&&uninit)uninit();FreeLibrary(ole);return ok;
}
static void where_tile(int i){
 if(i<0||i>=apps||offline)return;
 const wchar_t *path=tiles[i].path,*ext=wcsrchr(path,L'.');
 wchar_t raw[2048]={0},out[2048]={0},msg[2230],arg[2100],expl[MAX_PATH];
 if(ext&&equal(ext,L".lnk")&&resolve_shortcut(path,raw,_countof(raw))&&ExpandEnvironmentStringsW(raw,out,_countof(out))<_countof(out)&&present(out))path=out;
 _snwprintf(msg,_countof(msg),L"%ls\n\n\u6253\u5f00\u6240\u5728\u4f4d\u7f6e\uff1f",path);
 if(MessageBoxW(0,msg,L"\u5e94\u7528\u4f4d\u7f6e",MB_YESNO|MB_ICONINFORMATION)==IDYES){
  UINT n=GetWindowsDirectoryW(expl,_countof(expl));if(n&&n<_countof(expl)-15){wcscat(expl,L"\\explorer.exe");_snwprintf(arg,_countof(arg),L"/select,\"%ls\"",path);launch(expl,arg);}
 }
}
// Use Windows' existing icon resource, not an application thumbnail.
static uint32_t *shell_large_icon(const wchar_t *path,PCIDLIST_ABSOLUTE id){
 static const GUID imageIID={0xbcc18b79,0xba16,0x442f,{0x80,0xc4,0x8a,0x59,0xc3,0x0c,0x46,0x3b}};
 HMODULE shellmod=shell();if(!shellmod)return 0;
 typedef HRESULT(WINAPI *ByName)(PCWSTR,IBindCtx*,REFIID,void**);
 typedef HRESULT(WINAPI *ById)(PCIDLIST_ABSOLUTE,REFIID,void**);
 ByName byName=(void*)GetProcAddress(shellmod,"SHCreateItemFromParsingName");
 ById byId=(void*)GetProcAddress(shellmod,"SHCreateItemFromIDList");
 IShellItemImageFactory *factory=0;
 HRESULT hr=id?(byId?byId(id,&imageIID,(void**)&factory):E_FAIL):(byName?byName(path,0,&imageIID,(void**)&factory):E_FAIL);
 HBITMAP h=0;uint32_t *out=0;
 if(SUCCEEDED(hr)&&factory){
  SIZE wanted={96,96};hr=IShellItemImageFactory_GetImage(factory,wanted,SIIGBF_ICONONLY|SIIGBF_BIGGERSIZEOK,&h);
  IShellItemImageFactory_Release(factory);
  DIBSECTION d={0};
  if(SUCCEEDED(hr)&&h&&GetObjectW(h,sizeof(d),&d)==sizeof(d)&&d.dsBm.bmBits&&d.dsBm.bmBitsPixel==32){
   int w=d.dsBm.bmWidth,n=d.dsBm.bmHeight,stride=d.dsBm.bmWidthBytes,bottom=d.dsBmih.biHeight>0;
   // Only accept a sufficiently large, square BGRA icon; preserve old fallback otherwise.
   if(w>=64&&w<=512&&n==w&&stride>=4*w&&stride<=4096){
    int has_alpha=0,straight=0;
    for(int y=0;y<n;y++)for(int x=0;x<w;x++){
     const BYTE *p=(BYTE*)d.dsBm.bmBits+y*stride+x*4;unsigned a=p[3];
     if(a){has_alpha=1;if(p[0]>a||p[1]>a||p[2]>a)straight=1;}
    }
    if(has_alpha&&(out=malloc(64*64*4))){
     for(int y=0;y<64;y++)for(int x=0;x<64;x++){
      int l=x*w,t=y*n,r=l+w,b=t+n;unsigned sum[4]={0},den=(unsigned)(w*n);
      for(int yy=t/64;yy<=(b-1)/64;yy++)for(int xx=l/64;xx<=(r-1)/64;xx++){
       unsigned f=(unsigned)(min(r,(xx+1)*64)-max(l,xx*64))*(min(b,(yy+1)*64)-max(t,yy*64));
       const BYTE *p=(BYTE*)d.dsBm.bmBits+(bottom?n-1-yy:yy)*stride+xx*4;unsigned a=p[3];
       for(int z=0;z<3;z++)sum[z]+=f*(straight?(p[z]*a+127)/255:(a?p[z]:0));sum[3]+=f*a;
      }
      uint32_t q=0;for(unsigned z=0;z<4;z++)q|=((sum[z]+den/2)/den)<<(8*z);out[y*64+x]=q;
     }
    }
   }
  }
 }
 if(h)DeleteObject(h);FreeLibrary(shellmod);return out;
}
static int cached_path_kind(const wchar_t *p,wchar_t *buf,int capacity,int thumb){
 WIN32_FILE_ATTRIBUTE_DATA f;
 if(!statefile||!GetFileAttributesExW(p,GetFileExInfoStandard,&f)||wcslen(statefile)>1700)return 0;
 wchar_t base[1800];wcscpy(base,statefile);wchar_t *tail=wcsrchr(base,L'\\');if(!tail)return 0;
 wcscpy(tail+1,L"ShellIcons64");
 if(!CreateDirectoryW(base,0)&&GetLastError()!=ERROR_ALREADY_EXISTS)return 0;
 uint64_t key=14695981039346656037ULL;
 for(const wchar_t *q=p;*q;q++){key^=(uint16_t)*q;key*=1099511628211ULL;}
 return _snwprintf(buf,capacity,L"%ls\\%ls%016llx-%08lx%08lx.dzpx",base,thumb?L"thumb64-":L"",(unsigned long long)key,(unsigned long)f.ftLastWriteTime.dwHighDateTime,(unsigned long)f.ftLastWriteTime.dwLowDateTime)>0;
}
static int cached_path(const wchar_t *p,wchar_t *buf,int capacity){return cached_path_kind(p,buf,capacity,0);}
static int image_entry(const wchar_t *p){
 const wchar_t *x=wcsrchr(p,L'.');if(!x)return 0;
 const wchar_t *e[]={L".png",L".jpg",L".jpeg",L".bmp",L".gif",L".tif",L".tiff",L".ico",L".webp",L".heic",L".avif",L".tga",L".dds"};
 for(int i=0;i<(int)_countof(e);i++)if(equal(x,e[i]))return 1;return 0;
}
static uint32_t *read_thumbnail(const wchar_t *path,int *side){
 wchar_t dest[2200];return image_entry(path)&&cached_path_kind(path,dest,_countof(dest),1)?icon_read(dest,side):0;
}
static uint32_t *wic_thumbnail(const wchar_t *p){
 static const GUID cls={0xcacaf262,0x9370,0x4615,{0xa1,0x3b,0x9f,0x55,0x39,0xda,0x4c,0x0a}};
 static const GUID iid={0xec5ec8a9,0xc395,0x4314,{0x9c,0x77,0x54,0xd7,0xa9,0x35,0xff,0x70}};
 static const GUID bgra={0x6fddc324,0x4e03,0x4bfe,{0xb1,0x85,0x3d,0x77,0x76,0x8d,0xc9,0x10}};
 IWICImagingFactory*f=0;IWICBitmapDecoder*d=0;IWICBitmapFrameDecode*b=0;IWICBitmapScaler*k=0;IWICFormatConverter*c=0;
 UINT w=0,h=0,x=0,y=0;uint32_t *res=0;
 if(FAILED(CoCreateInstance(&cls,0,CLSCTX_INPROC_SERVER,&iid,(void**)&f))||!f)goto done;
 if(FAILED(IWICImagingFactory_CreateDecoderFromFilename(f,p,0,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d))||!d)goto done;
 if(FAILED(IWICBitmapDecoder_GetFrame(d,0,&b))||!b||FAILED(IWICBitmapFrameDecode_GetSize(b,&w,&h))||!w||!h||(uint64_t)w*h>128000000ULL)goto done;
 UINT m=w>h?w:h;
 x=(UINT)(((uint64_t)w*64+m/2)/m);y=(UINT)(((uint64_t)h*64+m/2)/m);if(!x)x=1;if(!y)y=1;
 if(FAILED(IWICImagingFactory_CreateBitmapScaler(f,&k))||!k||
    FAILED(IWICBitmapScaler_Initialize(k,(IWICBitmapSource*)b,x,y,WICBitmapInterpolationModeFant))||
    FAILED(IWICImagingFactory_CreateFormatConverter(f,&c))||!c||
    FAILED(IWICFormatConverter_Initialize(c,(IWICBitmapSource*)k,&bgra,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom)))goto done;
 uint32_t raw[64*64];
 if(SUCCEEDED(IWICFormatConverter_CopyPixels(c,0,x*4,x*y*4,(BYTE*)raw))&&(res=calloc(64*64,4))){
  for(UINT j=0;j<y;j++)memcpy(res+((64-y)/2+j)*64+(64-x)/2,raw+j*x,x*4);
 }
 done:
 if(c)IWICFormatConverter_Release(c);if(k)IWICBitmapScaler_Release(k);if(b)IWICBitmapFrameDecode_Release(b);if(d)IWICBitmapDecoder_Release(d);if(f)IWICImagingFactory_Release(f);
 return res;
}
static void save_icon(const wchar_t *path,const uint32_t *p,int side){
 if(!p||(side!=48&&side!=64))return;DWORD size=(DWORD)(side*side*4),n=0;
 HANDLE f=CreateFileW(path,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 if(f!=INVALID_HANDLE_VALUE){BOOL ok=WriteFile(f,p,size,&n,0);CloseHandle(f);if(!ok||n!=size)DeleteFileW(path);}
}
static uint32_t *uncached_icon(const wchar_t*p){
 HMODULE m=shell();if(!m)return 0;IconFn fn=(IconFn)(void*)GetProcAddress(m,"SHGetFileInfoW");SHFILEINFOW fi={0};
 if(!fn||!fn(p,0,&fi,sizeof(fi),SHGFI_ICON)||!fi.hIcon){FreeLibrary(m);return 0;}
 HDC dc=CreateCompatibleDC(0);BITMAPINFO b={0};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);b.bmiHeader.biWidth=48;b.bmiHeader.biHeight=-48;b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;uint32_t *bits=0,*data=0;
 HBITMAP h=dc?CreateDIBSection(dc,&b,DIB_RGB_COLORS,(void**)&bits,0,0):0;
 if(h&&bits){HGDIOBJ old=SelectObject(dc,h);memset(bits,0,9216);if(DrawIconEx(dc,0,0,fi.hIcon,48,48,0,0,DI_NORMAL)){
  GdiFlush();data=malloc(9216);if(data){memcpy(data,bits,9216);int alpha=0;for(int i=0;i<2304;i++)alpha|=data[i]>>24;if(!alpha)for(int i=0;i<2304;i++)if(data[i]&0xffffff)data[i]|=0xff000000U;}
 }SelectObject(dc,old);}
 if(h)DeleteObject(h);if(dc)DeleteDC(dc);DestroyIcon(fi.hIcon);FreeLibrary(m);return data;
}
static uint32_t *generate_thumbnail(const wchar_t *path,int *side){
 if(!image_entry(path))return 0;
 wchar_t dest[2200];int has=cached_path_kind(path,dest,_countof(dest),1);
 if(has&&present(dest))return icon_read(dest,side);
 uint32_t *p=wic_thumbnail(path);
 if(p){*side=64;if(has)save_icon(dest,p,64);}
 else if(has)writeproof(dest,"unsupported");
 return p;
}
static int refresh_thumbnails(const wchar_t *path){
 statefile=path;wchar_t *all=readutf(path);if(!all)return 0;
 if(FAILED(OleInitialize(0))){free(all);return 90;}
 wchar_t *next=all,*line,*p[10];
 int n=0;
 while(n<NT&&(line=linepart(&next)))if(split(line,p,10)>=6&&p[0][0]==L'T'&&*p[5]!=L'1'&&image_entry(p[3])&&present(p[3])){
  int side=0;uint32_t *pixels=generate_thumbnail(p[3],&side);free(pixels);n++;
 }
 free(all);OleUninitialize();return 0;
}
static HANDLE thumbWorker;static UINT_PTR thumbTimer;
static void start_thumbnail_refresh(void){
 if(offline||thumbWorker)return;
 int needed=0;
 for(int i=0;i<apps&&!needed;i++)if(!tiles[i].thumb&&!tiles[i].hidden&&image_entry(tiles[i].path)){
  wchar_t out[2200];needed=cached_path_kind(tiles[i].path,out,_countof(out),1)&&!present(out);
 }
 if(!needed)return;
 wchar_t exe[2048],cmd[4600];DWORD n=GetModuleFileNameW(0,exe,_countof(exe));
 if(!n||n>=_countof(exe)||wcslen(statefile)>1800)return;
 if(_snwprintf(cmd,_countof(cmd),L"\"%ls\" thumb-refresh \"%ls\"",exe,statefile)<1)return;
 STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi={0};
 if(CreateProcessW(exe,cmd,0,0,FALSE,CREATE_NO_WINDOW,0,0,&si,&pi)){
  CloseHandle(pi.hThread);thumbWorker=pi.hProcess;thumbTimer=SetTimer(0,0,300,0);
  if(!thumbTimer){CloseHandle(thumbWorker);thumbWorker=0;}
 }
}
static void finish_thumbnails(void){
 if(!thumbWorker||WaitForSingleObject(thumbWorker,0)==WAIT_TIMEOUT)return;
 KillTimer(0,thumbTimer);thumbTimer=0;CloseHandle(thumbWorker);thumbWorker=0;unsigned changed=0;
 for(int i=0;i<apps;i++)if(!tiles[i].thumb&&image_entry(tiles[i].path)){
  int side=0;uint32_t *pix=read_thumbnail(tiles[i].path,&side);
  if(pix){free(tiles[i].icon);tiles[i].icon=pix;tiles[i].iconSide=side;tiles[i].thumb=1;changed|=1u<<tiles[i].group;}
 }
 for(int j=0;j<count;j++)if(changed&(1u<<j))draw(&cards[j]);
}
static void tile_icon(Tile *t,PCIDLIST_ABSOLUTE id){
 if(!id&&image_entry(t->path)){
  uint32_t *img=generate_thumbnail(t->path,&t->iconSide);
  if(img){t->icon=img;t->thumb=1;return;}
 }
 wchar_t disk[2200];int haveCache=cached_path(t->path,disk,_countof(disk));
 if(haveCache&&!id)t->icon=icon_read(disk,&t->iconSide);
 if(t->icon)return;
 t->icon=shell_large_icon(t->path,id);t->iconSide=t->icon?64:0;
 if(!t->icon){t->icon=uncached_icon(t->path);t->iconSide=t->icon?48:0;}
 if(t->icon&&haveCache)save_icon(disk,t->icon,t->iconSide);
}
static int supported_entry(const wchar_t *p){
 if(!p||wcslen(p)>=2048||wcspbrk(p,L"\t\r\n")||!present(p))return 0;
 const wchar_t *last=wcsrchr(p,L'\\'),*ext=wcsrchr(p,L'.');if(!ext||(last&&ext<last))return 0;
 static const wchar_t *types[]={
  L".lnk",L".exe",
  L".png",L".jpg",L".jpeg",L".webp",L".bmp",L".gif",L".tif",L".tiff",L".ico",L".avif",L".heic",L".svg",L".exr",L".hdr",L".tga",L".dds",
  L".txt",L".md",L".pdf",L".doc",L".docx",L".xls",L".xlsx",L".ppt",L".pptx",L".rtf",L".csv",L".tsv",L".odt",L".ods",L".odp",
  L".mp4",L".mov",L".mkv",L".webm",L".mp3",L".wav",L".flac",L".m4a",L".ogg",L".zip",L".7z",L".rar",
  L".blend",L".ma",L".mb",L".max",L".fbx",L".obj",L".glb",L".gltf",L".usd",L".usda",L".usdc",L".usdz",L".abc",L".stl",L".psd",L".spp",L".sbs",L".sbsar",
  L".uproject",L".unity",L".asset",L".sln",L".dwg",L".dxf",L".kra",L".xcf",L".spm"
 };
 for(size_t i=0;i<_countof(types);i++)if(equal(ext,types[i]))return 1;
 return 0;
}
#define IMPORT_MSG 0x443A26
#define IMPORT_TIMEOUT 0x7628
typedef struct {wchar_t path[2048],label[128];int side,thumb;uint32_t rgba[64*64];} ImportMessage;
static HANDLE helperProcess;
static DWORD helperPid;
static HWND helperWindow,importTarget;
static HWND helperDest;
static int helperAccepted;static ULONGLONG importDeadline;
static int verifySplit;
static void open_import(Card*c);
static int send_import(const wchar_t *path,const wchar_t *label,PCIDLIST_ABSOLUTE pidl){
 if(!importTarget||!helperWindow||!supported_entry(path))return 0;
 ImportMessage*m=calloc(1,sizeof(*m));if(!m)return 0;
 wcscpy(m->path,path);if(label){wcsncpy(m->label,label,127);m->label[127]=0;}
 Tile t={0};t.path=m->path;tile_icon(&t,pidl);m->side=t.iconSide;m->thumb=t.thumb;
 if(t.icon){memcpy(m->rgba,t.icon,4*t.iconSide*t.iconSide);free(t.icon);}
 COPYDATASTRUCT q={(ULONG_PTR)IMPORT_MSG,sizeof(*m),m};DWORD_PTR accepted=0;
 LRESULT ok=SendMessageTimeoutW(importTarget,WM_COPYDATA,(WPARAM)helperWindow,(LPARAM)&q,SMTO_ABORTIFHUNG|SMTO_BLOCK,3500,&accepted);
 free(m);if(ok&&accepted){helperAccepted++;apps++;return 1;}return 0;
}
static uint32_t *load_local_icon(Tile *t){
 wchar_t cache[2200];if(!cached_path(t->path,cache,_countof(cache)))return 0;
 return icon_read(cache,&t->iconSide);
}
static int add_core(Card*c,const wchar_t *p,int icon,const ImportMessage *msg){
 if(!c||!supported_entry(p))return 0;
 int id=(int)(c-cards);
 for(int i=0;i<apps;i++)if(equal(tiles[i].path,p)){if(tiles[i].group==id&&!tiles[i].hidden)return 0;int old=tiles[i].group;tiles[i].group=id;tiles[i].hidden=0;if(cards[old].vis)draw(&cards[old]);draw(c);save_notice();return 1;}
 if(apps>=NT)return 0;const wchar_t *base=wcsrchr(p,L'\\');base=base?base+1:p;
 Tile *t=&tiles[apps];t->path=_wcsdup(p);if(!t->path)return 0;t->name=_wcsdup(base);if(!t->name){free(t->path);return 0;}
 wchar_t *stop=wcsrchr(t->name,L'.');if(stop&&(equal(stop,L".lnk")||equal(stop,L".exe")))*stop=0;
 if(msg&&*msg->label){wchar_t *n=_wcsdup(msg->label);if(n){for(wchar_t*q=n;*q;q++)if(*q==L'\t'||*q==L'\r'||*q==L'\n')*q=L' ';free(t->name);t->name=n;}}
 if(msg&&(msg->side==48||msg->side==64)){
  size_t cb=(size_t)msg->side*msg->side*4;
  t->icon=malloc(cb);if(t->icon){memcpy(t->icon,msg->rgba,cb);t->iconSide=msg->side;t->thumb=msg->thumb&&image_entry(p);}
 }
 t->group=id;t->image=L"";if(icon)tile_icon(t,0);apps++;draw(c);save_notice();return 1;
}
static int add(Card*c,const wchar_t *p,int icon){
 if(importTarget)return send_import(p,0,0);
 return add_core(c,p,icon,0);
}
static int receive_import(Card*c,HWND from,const COPYDATASTRUCT *q){
 DWORD pid=0,exitcode=0;if(from)GetWindowThreadProcessId(from,&pid);
 if(!q||!q->lpData||q->dwData!=IMPORT_MSG||q->cbData!=sizeof(ImportMessage)||!helperProcess||
    !pid||pid!=helperPid||c->hwnd!=helperDest||!GetExitCodeProcess(helperProcess,&exitcode)||exitcode!=STILL_ACTIVE)return 0;
 const ImportMessage*m=q->lpData;
 if(!wmemchr(m->path,0,_countof(m->path))||!wmemchr(m->label,0,_countof(m->label))||
    (m->side!=0&&m->side!=48&&m->side!=64))return 0;
 return add_core(c,m->path,0,m);
}
static void receive(Card*c,HANDLE drop){
 HMODULE m=shell();if(!m)return;
 DropQuery q=(DropQuery)(void*)GetProcAddress(m,"DragQueryFileW");DropFinish f=(DropFinish)(void*)GetProcAddress(m,"DragFinish");
 if(q)for(UINT j=0,count=q(drop,0xffffffff,0,0);j<count;j++){wchar_t p[2048];UINT len=q(drop,j,p,_countof(p));if(len&&len<_countof(p)-1)add(c,p,1);}
 if(f)f(drop);FreeLibrary(m);
}
static void move_tile(int k,Card*c){if(k<0||k>=apps||!c)return;Tile*t=&tiles[k];int id=(int)(c-cards),old=t->group;if(old==id)return;t->group=id;draw(&cards[old]);draw(c);save_notice();}

static int left_title(Card*c){return align==1&&WIDTH(c->r)>=245?78:16;}
static LRESULT CALLBACK edit_proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_KEYDOWN||m==WM_CHAR||m==WM_IME_STARTCOMPOSITION)arm_idle();
 if(m==WM_IME_STARTCOMPOSITION)ime=1;if(m==WM_IME_ENDCOMPOSITION)ime=0;
 if(m==WM_KEYDOWN&&(w==VK_RETURN||w==VK_ESCAPE)&&!ime){end_edit(w==VK_RETURN);return 0;}
 if(m==WM_CHAR&&(w==VK_RETURN||w==VK_ESCAPE))return 0;
 if(m==WM_KILLFOCUS){
  LRESULT r=CallWindowProcW(originalEDIT,h,m,w,l);if(edit==h)PostMessageW(h,REEDIT,(WPARAM)ime,0);return r;
 }
 if(m==REEDIT){if(GetFocus()!=h)end_edit(!w);return 0;}
 return CallWindowProcW(originalEDIT,h,m,w,l);
}
static void end_edit(int save){
 if(!edit)return;HWND h=edit;Card*c=editCard;int numeric=editCount;wchar_t s[64]={0};if(save)GetWindowTextW(h,s,_countof(s));
 edit=0;editCard=0;SetWindowLongPtrW(h,GWLP_WNDPROC,(LONG_PTR)originalEDIT);DestroyWindow(h);
 if(editFont){DeleteObject(editFont);editFont=0;}ime=0;
 if(save){int n;if(numeric){if(number(s,&n))set_count(n);}else if(set_name(c,s))draw(c);}
}
static void begin_edit(Card*c,int numeric,POINT pt){
 end_edit(1);if(!c||!c->hwnd)return;
 int x=numeric?pt.x:c->r.left+left_title(c),y=numeric?pt.y:c->r.top+8;
 int w=numeric?74:WIDTH(c->r)-78-left_title(c),h=clamp(font+10,29,38);
 wchar_t n[12];_snwprintf(n,_countof(n),L"%d",shown());
 edit=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_CLIENTEDGE,L"EDIT",numeric?n:c->title,WS_POPUP|WS_BORDER|ES_AUTOHSCROLL|(numeric?ES_NUMBER:(DWORD)align),x,y,w,h,c->hwnd,0,GetModuleHandleW(0),0);
 if(!edit)return;
 editCard=c;editCount=numeric;originalEDIT=(WNDPROC)SetWindowLongPtrW(edit,GWLP_WNDPROC,(LONG_PTR)edit_proc);
 if(!originalEDIT){DestroyWindow(edit);edit=0;editCard=0;return;}
 editFont=makefont(numeric?14:font);SendMessageW(edit,WM_SETFONT,(WPARAM)editFont,TRUE);SendMessageW(edit,EM_LIMITTEXT,numeric?2:24,0);
 ShowWindow(edit,offline?SW_SHOWNOACTIVATE:SW_SHOW);if(!offline){SetForegroundWindow(edit);SetFocus(edit);}SendMessageW(edit,EM_SETSEL,0,-1);
}
static void paintlabel(HDC dc,int x,int y,int ww,int hh,const wchar_t*s,int center){
 RECT r={x,y,x+ww,y+hh};SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(232,240,249));
 DrawTextW(dc,s,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|(center?DT_CENTER:DT_LEFT));
}
static void solid(HDC dc,RECT r,COLORREF rgb){HBRUSH b=CreateSolidBrush(rgb);FillRect(dc,&r,b);DeleteObject(b);}
static const int fontPick[]={12,14,16,17,18,20,22,24,26,28};

static void menu_badge(HDC dc,int dx,int dy,const uint32_t *icon,int side){
 const int size=24;
 uint32_t bits[24*24],bg=0xff242c39;
 for(int y=0;y<size;y++) for(int x=0;x<size;x++)bits[y*size+x]=icon?over(bg,icon_sample(icon,side,size,x,y)):bg;
 BITMAPINFO b={0};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);b.bmiHeader.biWidth=size;b.bmiHeader.biHeight=-size;b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;
 StretchDIBits(dc,dx,dy,size,size,0,0,size,size,bits,&b,DIB_RGB_COLORS,SRCCOPY);
}
static int normal_menu_header(void){return menuTile>=0?36:0;}

static int menurow(POINT p){
 if(p.x<menuX||p.x>=menuX+235||p.y<menuY||p.y>=menuY+menuH)return -1;
 int y=p.y-menuY;
 if(menuMode==1)return y>=6&&y<256?(y-6)/25:-1;
 if(menuMode==2)return y>=6&&y<93?(y-6)/29:-1;
 y-=normal_menu_header();if(y<0)return -1;if(y<38)return 0;if(y<75)return 1;return 2+(y-75)/30;
}

static void menu_draw(HDC dc){
 solid(dc,(RECT){0,0,235,menuH},RGB(36,44,57));HFONT f=makefont(14);HGDIOBJ old=SelectObject(dc,f);
 if(menuMode){
  const wchar_t* names[]={L"\u5de6\u5bf9\u9f50",L"\u5c45\u4e2d\u5bf9\u9f50",L"\u53f3\u5bf9\u9f50"};int h=menuMode==1?25:29;
  for(int i=0;i<(menuMode==1?10:3);i++){
   if(menuHot==i)solid(dc,(RECT){5,6+i*h,230,6+(i+1)*h},RGB(75,97,123));
   wchar_t val[64];
   if(menuMode==1)_snwprintf(val,64,L"%ls%d",font==fontPick[i]?L"\x2713  ":L"    ",fontPick[i]);
   else _snwprintf(val,64,L"%ls%ls",align==i?L"\x2713  ":L"    ",names[i]);
   paintlabel(dc,13,6+i*h,210,h,val,0);
  }
 }else{
  int a=normal_menu_header();
  if(a){
   if(tiles[menuTile].icon)menu_badge(dc,12,6,tiles[menuTile].icon,tiles[menuTile].iconSide);
   else paintlabel(dc,12,5,24,27,L"\x25a6",1);
   RECT t={43,0,224,35};SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(232,240,249));DrawTextW(dc,tiles[menuTile].name,-1,&t,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
   solid(dc,(RECT){10,34,225,35},RGB(68,77,91));
  }
  if(menuHot==0)solid(dc,(RECT){5,a+4,230,a+36},RGB(75,97,123));
  if(menuHot>=2)solid(dc,(RECT){5,a+75+(menuHot-2)*30,230,a+105+(menuHot-2)*30},RGB(75,97,123));
  paintlabel(dc,13,a+4,209,32,L"\u91cd\u547d\u540d\u5206\u533a",0);
  solid(dc,(RECT){14,a+40,52,a+68},RGB(65,80,104));solid(dc,(RECT){57,a+40,102,a+68},RGB(65,80,104));solid(dc,(RECT){107,a+40,145,a+68},RGB(65,80,104));
  wchar_t n[12];_snwprintf(n,12,L"%d",shown());
  paintlabel(dc,14,a+40,38,28,L"\x2212",1);paintlabel(dc,57,a+40,45,28,n,1);paintlabel(dc,107,a+40,38,28,L"+",1);
  paintlabel(dc,13,a+75,209,30,L"\u6807\u9898\u5b57\u53f7  \x203a",0);
  paintlabel(dc,13,a+105,209,30,L"\u6807\u9898\u5bf9\u9f50  \x203a",0);
  paintlabel(dc,13,a+135,209,30,menuTile<0?L"\u81ea\u52a8\u94fa\u6ee1\u53ef\u7528\u684c\u9762":L"\u67e5\u770b\u5e94\u7528\u4f4d\u7f6e",0);
  if(menuTile>=0)paintlabel(dc,13,a+165,209,30,L"\u5220\u9664",0);
  paintlabel(dc,13,a+(menuTile<0?165:195),209,30,L"\u5bfc\u5165\u5e94\u7528",0);

 }
 SelectObject(dc,old);DeleteObject(f);
}
static void menu_paint(HWND hw){
 PAINTSTRUCT p;HDC dc=BeginPaint(hw,&p);if(!dc)return;
 menu_draw(dc);EndPaint(hw,&p);
}

static void menuclose(void){if(menu){HWND m=menu;menu=0;KillTimer(m,MENU_TICK);DestroyWindow(m);}}
static void menupos(void){
 int x=offline?-18000:work.left,y=offline?-9000:work.top;
 menuX=clamp(menuX,x,x+WIDTH(work)-235);menuY=clamp(menuY,y,y+HEIGHT(work)-menuH);
}
static int menu_button_bits(void){return ((GetAsyncKeyState(VK_LBUTTON)&0x8000)?1:0)|((GetAsyncKeyState(VK_RBUTTON)&0x8000)?2:0);}
static int menu_local_focus(HWND h){
 if(!h)return 1;
 DWORD pid=0;GetWindowThreadProcessId(h,&pid);
 if(pid==GetCurrentProcessId()||h==GetShellWindow()||h==GetDesktopWindow())return 1;
 wchar_t cls[64]={0};GetClassNameW(h,cls,_countof(cls));
 return !wcscmp(cls,L"Progman")||!wcscmp(cls,L"WorkerW")||!wcscmp(cls,L"SHELLDLL_DefView");
}
static int menu_external_change(ULONGLONG elapsed,HWND before,HWND active,int local){
 return elapsed>=300&&before&&active&&before!=active&&!local;
}
/* The same decision path is used by real WM_TIMER and the regression fixtures. */
static void menu_tick_state(HWND h,HWND active,ULONGLONG elapsed,int local,int state,POINT p,int escape){
 if(h!=menu)return;
 if(escape||menu_external_change(elapsed,menuForeground,active,local)){menuclose();return;}
 if(active&&(elapsed<300||local||!menuForeground))menuForeground=active;
 int pressed=state&~menuButtons;menuButtons=state;
 if(pressed&&(p.x<menuX||p.x>=menuX+235||p.y<menuY||p.y>=menuY+menuH))menuclose();
}
static void menu_tick(HWND h){
 if(h!=menu)return;
 HWND active=GetForegroundWindow();POINT p;GetCursorPos(&p);
 menu_tick_state(h,active,GetTickCount64()-menuOpened,menu_local_focus(active),menu_button_bits(),p,(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0);
}
// Keep the popup between the desktop artwork and normal application windows.
static int desktop_surface(HWND w){
 DWORD pid=0;GetWindowThreadProcessId(w,&pid);
 LONG_PTR ex=GetWindowLongPtrW(w,GWL_EXSTYLE);
 return pid==GetCurrentProcessId()&&IsWindowVisible(w)&&(ex&WS_EX_LAYERED)&&!(ex&WS_EX_TOPMOST);
}
static BOOL reveal_context(HWND popup){
 HWND first=0,above=0;
 for(HWND p=GetTopWindow(0);p;p=GetWindow(p,GW_HWNDNEXT))if(desktop_surface(p)){first=p;break;}
 if(!first)return desktop_reveal(popup);
 above=GetWindow(first,GW_HWNDPREV);
 if(above==popup)above=GetWindow(above,GW_HWNDPREV);
 if(above&&(GetWindowLongPtrW(above,GWL_EXSTYLE)&WS_EX_TOPMOST))above=HWND_TOP;
 UINT flags=SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER;
 if(!SetWindowPos(popup,above,0,0,0,0,flags))return FALSE;
 // If Windows changed the stacking order, keep the menu above all desktop artwork.
 for(HWND p=GetWindow(popup,GW_HWNDPREV);p;p=GetWindow(p,GW_HWNDPREV))
  if(desktop_surface(p))return SetWindowPos(popup,HWND_TOP,0,0,0,0,flags);
 return IsWindowVisible(popup);
}
static void context(Card*c,int tile,POINT p){
 arm_idle();menuclose();end_edit(1);menuCard=c;menuTile=tile;menuX=p.x;menuY=p.y;menuH=tile<0?200:266;menuHot=-1;menuMode=0;menupos();
 menu=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"DZPureNativeMemoryProbe",L"\u684c\u9762\u5206\u533a\u83dc\u5355",WS_POPUP,menuX,menuY,235,menuH,0,0,GetModuleHandleW(0),0);
 if(menu){
  menuForeground=GetForegroundWindow();menuOpened=GetTickCount64();menuButtons=menu_button_bits()|2;
  if(!reveal_context(menu)){menuclose();return;}InvalidateRect(menu,0,FALSE);UpdateWindow(menu);
  if(!offline)SetTimer(menu,MENU_TICK,40,0);
 }
}
static int tile_removable(int k){
 return k>=0&&k<apps&&!tiles[k].hidden&&cards[tiles[k].group].vis;
}
#define UNDO_DELETES 16
typedef struct {int n;const wchar_t *path[];} Deleted;
static Deleted *history[UNDO_DELETES];
static int historyCount;
static void redraw_changed(const unsigned char changed[NC]){
 for(int i=0;i<count;i++)if(changed[i]&&cards[i].vis)draw(&cards[i]);
}
static void remove_tiles(int k){
 if(k>=0&&!tile_removable(k))return;
 int batch=k<0||tiles[k].selected,n=0;
 int list[NT];unsigned char changed[NC]={0};
 for(int i=0;i<apps;i++)if(tile_removable(i)&&(i==k||(batch&&tiles[i].selected)))list[n++]=i;
 if(!n)return;
 Deleted*r=malloc(sizeof(*r)+n*sizeof(*r->path));if(!r)return;
 r->n=n;
 for(int j=0;j<n;j++){Tile*t=&tiles[list[j]];r->path[j]=t->path;t->hidden=1;}
 if(!save_state()){
  for(int j=0;j<n;j++)tiles[list[j]].hidden=0;
  free(r);warn_save();return;
 }
 if(historyCount==UNDO_DELETES){free(history[0]);memmove(history,history+1,(UNDO_DELETES-1)*sizeof(*history));historyCount--;}
 history[historyCount++]=r;
 for(int j=0;j<n;j++){Tile*t=&tiles[list[j]];t->selected=0;changed[t->group]=1;}
 redraw_changed(changed);
}
static void undo_delete(void){
 while(historyCount){
  Deleted*r=history[historyCount-1];int list[NT],n=0;
  unsigned char changed[NC]={0};
  for(int j=0;j<r->n;j++)for(int i=0;i<apps;i++)if(tiles[i].path==r->path[j]){
   if(tiles[i].hidden){list[n++]=i;tiles[i].hidden=0;changed[tiles[i].group]=1;}break;
  }
  if(n&&!save_state()){
   for(int j=0;j<n;j++)tiles[list[j]].hidden=1;
   warn_save();return;
  }
  free(r);historyCount--;
  if(n){redraw_changed(changed);return;}
 }
}
static void focus_card(Card *c){
 if(offline||!c||!c->hwnd||GetForegroundWindow()==c->hwnd||!SetForegroundWindow(c->hwnd))return;
 SetFocus(c->hwnd);desktop_reveal(c->hwnd);
 for(int i=0;i<pieces[c-cards].used;i++)desktop_reveal(pieces[c-cards].win[i]);
}
static void menu_action(POINT p){
 arm_idle();int row=menurow(p);if(row<0){if(menuMode||p.x<menuX||p.x>=menuX+235||p.y<menuY||p.y>=menuY+menuH)menuclose();return;}
 Card*c=menuCard;int k=menuTile;
 if(menuMode==1){menuclose();set_font(fontPick[row]);return;}
 if(menuMode==2){menuclose();set_align(row);return;}
 if(row==0){menuclose();begin_edit(c,0,p);}
 else if(row==1){
  int x=p.x-menuX;
  if(x>=14&&x<52)set_count(shown()-1);
  else if(x>=107&&x<145)set_count(shown()+1);
  else if(x>=57&&x<102){p=(POINT){menuX+57,menuY+40+normal_menu_header()};menuclose();begin_edit(c,1,p);return;}
  if(menu)InvalidateRect(menu,0,FALSE);
 }else if(row==2||row==3){
  menuMode=row-1;menuH=row==2?266:99;menuHot=-1;menupos();SetWindowPos(menu,0,menuX,menuY,235,menuH,SWP_NOACTIVATE|SWP_NOZORDER);InvalidateRect(menu,0,FALSE);
 }else if(row==4){menuclose();if(k<0)retile(0);else where_tile(k);}
 else if(row==5&&k>=0){menuclose();focus_card(c);remove_tiles(k);}
 else if((row==5&&k<0)||(row==6&&k>=0)){menuclose();open_import(c);}
}
typedef struct {Card *c;int tile,mode,edge,moved,ctrl;POINT p;RECT initial;unsigned char seed[NT];} Drag;
static Drag drag;
#define DRAG_TICK 0xD270

typedef struct {Card*c;int anchor,after;POINT marker;int barHeight;} DropSpot;
static HWND dragIcon,insertBar;
static POINT lastDragPosition;
static int same_point(POINT a,POINT b){return a.x==b.x&&a.y==b.y;}
static void clear_feedback(void){
 if(dragIcon){DestroyWindow(dragIcon);dragIcon=0;}
 if(insertBar){DestroyWindow(insertBar);insertBar=0;}
}
static DropSpot drop_spot(POINT p,int moving){
 DropSpot d={0,-1,1,{0,0},25};
 d.c=card_at(p);if(!d.c)return d;
 if(!offline){
  HWND h=WindowFromPoint(p);DWORD pid=0;if(h)GetWindowThreadProcessId(h,&pid);
  if(h&&pid!=GetCurrentProcessId()){d.c=0;return d;}
 }
 Card *c=d.c;int group=(int)(c-cards),slot=under(c,p);
 if(slot>=0&&slot!=moving){
  RECT r=tiles[slot].hit;d.anchor=slot;
  d.after=p.x>=c->r.left+(r.left+r.right)/2;
  d.marker=(POINT){c->r.left+(d.after?r.right:r.left)+(d.after?1:-3),c->r.top+r.top+5};
  d.barHeight=clamp(HEIGHT(r)-10,18,45);
  return d;
 }
 if(slot==moving&&slot>=0){d.anchor=moving;return d;}
 int last=-1;for(int i=0;i<apps;i++)if(i!=moving&&tiles[i].group==group&&!tiles[i].hidden&&validRect(tiles[i].hit))last=i;
 if(last>=0){RECT r=tiles[last].hit;d.marker=(POINT){c->r.left+r.right+1,c->r.top+r.top+5};d.barHeight=clamp(HEIGHT(r)-10,18,45);}
 else d.marker=(POINT){c->r.left+14,c->r.top+61};
 return d;
}
static int reorder_tile(int source,DropSpot d){
 if(source<0||source>=apps||!d.c||d.anchor==source)return 0;
 int target=(int)(d.c-cards),old=tiles[source].group,slot;
 if(d.anchor>=0){
  if(d.anchor>=apps||tiles[d.anchor].group!=target||tiles[d.anchor].hidden)return 0;
  slot=d.anchor+d.after;
 }else{
  slot=apps;
  for(int j=apps-1;j>=0;j--)if(j!=source&&tiles[j].group==target){slot=j+1;break;}
  if(slot==apps&&old==target){
   int later=0;for(int j=source+1;j<apps;j++)if(tiles[j].group==target)later=1;
   if(!later)return 0;
  }
 }
 if(slot>source)slot--;
 if(slot==source&&target==old)return 0;
 Tile item=tiles[source];item.group=target;
 if(slot<source)memmove(tiles+slot+1,tiles+slot,(size_t)(source-slot)*sizeof(Tile));
 else if(slot>source)memmove(tiles+source,tiles+source+1,(size_t)(slot-source)*sizeof(Tile));
 tiles[slot]=item;
 draw(&cards[old]);if(target!=old)draw(d.c);
 save_notice();return 1;
}
static int paint_drag_bitmap(HWND h,POINT at,int width,int height,const uint32_t *icon,int side,int kind){
 HDC dc=CreateCompatibleDC(0);if(!dc)return 0;
 BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
 uint32_t *buf=0;HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&buf,0,0);
 if(!bmp||!buf){if(bmp)DeleteObject(bmp);DeleteDC(dc);return 0;}
 HGDIOBJ old=SelectObject(dc,bmp);memset(buf,0,(size_t)width*height*4);
 roundbox(buf,width,height,0,0,width,height,kind?2:9,kind?color(0x8bc6ff,246):color(0x243044,212));
 if(!kind)puticon(buf,width,height,8,8,width-16,icon,side);
 POINT origin={0,0};SIZE s={width,height};BLENDFUNCTION f={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 int ok=UpdateLayeredWindow(h,0,&at,&s,dc,&origin,0,&f,ULW_ALPHA)!=0;
 SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);return ok;
}
static HWND feedback_window(const wchar_t *name){
 return CreateWindowExW(WS_EX_TRANSPARENT|WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"DZPureNativeMemoryProbe",name,WS_POPUP,0,0,1,1,0,0,GetModuleHandleW(0),0);
}
static void drag_feedback(POINT p,int tile){
 if(offline||tile<0||tile>=apps)return;
 if(!dragIcon){
  dragIcon=feedback_window(L"Desktop drag indicator");
  if(dragIcon){if(!paint_drag_bitmap(dragIcon,(POINT){p.x+13,p.y+14},54,54,tiles[tile].icon,tiles[tile].iconSide,0)){DestroyWindow(dragIcon);dragIcon=0;}else ShowWindow(dragIcon,SW_SHOWNOACTIVATE);}
 }else SetWindowPos(dragIcon,0,p.x+13,p.y+14,0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);
 DropSpot d=drop_spot(p,tile);
 if(!d.c||d.anchor==tile){if(insertBar)ShowWindow(insertBar,SW_HIDE);return;}
 if(!insertBar)insertBar=feedback_window(L"Desktop drop insert marker");
 if(insertBar){
  RECT r;if(!IsWindowVisible(insertBar)||!GetWindowRect(insertBar,&r)||r.left!=d.marker.x||r.top!=d.marker.y||HEIGHT(r)!=d.barHeight){
   if(paint_drag_bitmap(insertBar,d.marker,3,d.barHeight,0,0,1))ShowWindow(insertBar,SW_SHOWNOACTIVATE);
  }
 }
}

static int sides(Card*c,POINT p){
 int w=WIDTH(c->r),h=HEIGHT(c->r);p.x-=c->r.left;p.y-=c->r.top;
 return (p.x<7?1:p.x>=w-7?2:0)|(p.y<7?4:p.y>=h-7?8:0);
}
static void icons(Card*c,int delta){int n=clamp(c->size+delta,20,60);if(c->size!=n){c->size=n;draw(c);save_notice();}}
static void shift_windows(Card*c,int dx,int dy){
 OffsetRect(&c->r,dx,dy);SetWindowPos(c->hwnd,0,c->r.left,c->r.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
 Pieces*p=&pieces[c-cards];for(int i=0;i<p->used;i++){RECT r;GetWindowRect(p->win[i],&r);SetWindowPos(p->win[i],0,r.left+dx,r.top+dy,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOOWNERZORDER);}
}
static int snap(Card*c,int n,int axis){
 int b=n,d=11,x=axis?work.top+8:work.left+8,y=axis?work.bottom-8:work.right-8;
 if(abs(n-x)<d){b=x;d=abs(n-x);}if(abs(n-y)<d){b=y;d=abs(n-y);}
 for(int i=0;i<count;i++)if(&cards[i]!=c&&cards[i].vis){
  RECT r=cards[i].r;int a=axis?r.top:r.left,k=axis?r.bottom:r.right;
  int v[4]={a,k,a-10,k+10};
  for(int j=0;j<4;j++)if(abs(n-v[j])<d){d=abs(n-v[j]);b=v[j];}
 }return b;
}
static void begin_drag(Card*c,POINT pt){
 end_edit(1);menuclose();drag=(Drag){0};drag.tile=-1;
 int lx=pt.x-c->r.left,ly=pt.y-c->r.top,w=WIDTH(c->r);
 if(ly>=9&&ly<=37&&lx>=w-77){icons(c,lx>=w-43?4:-4);return;}
 drag.c=c;drag.p=pt;drag.initial=c->r;drag.edge=sides(c,pt);
 drag.tile=under(c,pt);drag.mode=drag.edge?1:drag.tile>=0?2:ly<48?3:4;drag.ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
 if(drag.mode==4)for(int i=0;i<apps;i++)drag.seed[i]=(unsigned char)(drag.ctrl&&tiles[i].selected);
 lastDragPosition=pt;
 arm_idle();
 if(!offline){SetCapture(c->hwnd);if(drag.mode==2)SetTimer(c->hwnd,DRAG_TICK,20,0);}
}
static void drag_motion(POINT p){
 Card*c=drag.c;if(!c)return;int dx=p.x-drag.p.x,dy=p.y-drag.p.y;
 if(!drag.moved&&abs(dx)<5&&abs(dy)<5)return;drag.moved=1;
 if(drag.mode==2)drag_feedback(p,drag.tile);
 else if(drag.mode==3){
  int w=WIDTH(c->r),h=HEIGHT(c->r),x=drag.initial.left+dx,y=drag.initial.top+dy;
  int l=snap(c,x,0),r=snap(c,x+w,0)-w,t=snap(c,y,1),b=snap(c,y+h,1)-h;
  x=abs(l-x)<=abs(r-x)&&l!=x?l:r;y=abs(t-y)<=abs(b-y)&&t!=y?t:b;
  x=clamp(x,work.left,work.right-w);y=clamp(y,work.top,work.bottom-h);shift_windows(c,x-c->r.left,y-c->r.top);
 }else if(drag.mode==1){
  RECT r=drag.initial;
  if(drag.edge&1)r.left=clamp(snap(c,r.left+dx,0),work.left,r.right-clamp(WIDTH(drag.initial),80,225));
  if(drag.edge&2)r.right=clamp(snap(c,r.right+dx,0),r.left+clamp(WIDTH(drag.initial),80,225),work.right);
  if(drag.edge&4)r.top=clamp(snap(c,r.top+dy,1),work.top,r.bottom-clamp(HEIGHT(drag.initial),55,125));
  if(drag.edge&8)r.bottom=clamp(snap(c,r.bottom+dy,1),r.top+clamp(HEIGHT(drag.initial),55,125),work.bottom);
  if(!EqualRect(&r,&c->r)){c->r=r;draw(c);}
 }else if(drag.mode==4){
  RECT prior=marquee;int had=marqueeOn;unsigned char changed[NC]={0};
  marquee=(RECT){min(p.x,drag.p.x),min(p.y,drag.p.y),max(p.x,drag.p.x),max(p.y,drag.p.y)};marqueeOn=1;
  if(had&&EqualRect(&prior,&marquee))return;
  for(int i=0;i<count;i++)if(cards[i].vis&&(marquee_hits(&cards[i],marquee)||(had&&marquee_hits(&cards[i],prior))))changed[i]=1;
  for(int i=0;i<apps;i++){
   Tile*t=&tiles[i];Card*g=&cards[t->group];RECT q=t->hit,hit;OffsetRect(&q,g->r.left,g->r.top);
   int next=drag.seed[i]||(g->vis&&!t->hidden&&IntersectRect(&hit,&q,&marquee));
   if(next!=t->selected){t->selected=next;changed[t->group]=1;}
  }
  redraw_changed(changed);
 }
}
static void finish_drag(POINT p,int cancel){
 if(!drag.c)return;Drag m=drag;drag.c=0;
 if(m.c->hwnd)KillTimer(m.c->hwnd,DRAG_TICK);
 clear_feedback();
 if(m.c->hwnd&&GetCapture()==m.c->hwnd)ReleaseCapture();
 unsigned char changed[NC]={0};
 if(m.mode==2&&!cancel){
  if(m.moved)reorder_tile(m.tile,drop_spot(p,m.tile));
  else if(m.tile>=0){
   if(!m.ctrl)for(int i=0;i<apps;i++)if(i!=m.tile&&tiles[i].selected){tiles[i].selected=0;changed[tiles[i].group]=1;}
   Tile*t=&tiles[m.tile];int next=m.ctrl?!t->selected:1;
   if(t->selected!=next){t->selected=next;changed[t->group]=1;}
  }
 }
 if(m.mode==4){
  if(marqueeOn)for(int i=0;i<count;i++)if(marquee_hits(&cards[i],marquee))changed[i]=1;
  marqueeOn=0;
  if(!m.moved&&!m.ctrl)for(int i=0;i<apps;i++)if(tiles[i].selected){tiles[i].selected=0;changed[tiles[i].group]=1;}
 }
 redraw_changed(changed);
}


typedef struct {IDropTarget iface; LONG refs; Card*c; int eligible,registered;} ZoneDrop;
static ZoneDrop zoneDrop[NC];
static UINT cidaFormat;
static int oleReady,fileDropTest,packagedDropTest;
static const GUID dropIID={0x00000122,0,0,{0xc0,0,0,0,0,0,0,0x46}},
 unknownIID={0,0,0,{0xc0,0,0,0,0,0,0,0x46}},
 slinkCLSID={0x00021401,0,0,{0xc0,0,0,0,0,0,0,0x46}},
 slinkIID={0x000214f9,0,0,{0xc0,0,0,0,0,0,0,0x46}},
 persistIID={0x0000010b,0,0,{0xc0,0,0,0,0,0,0,0x46}},
 dataIID={0x0000010e,0,0,{0xc0,0,0,0,0,0,0,0x46}};
typedef HRESULT(WINAPI *PidlName)(PCIDLIST_ABSOLUTE,SIGDN,PWSTR*);
typedef HRESULT(WINAPI *PidlParse)(PCWSTR,IBindCtx*,PIDLIST_ABSOLUTE*,SFGAOF,SFGAOF*);
typedef PIDLIST_ABSOLUTE(WINAPI *PidlCombine)(PCIDLIST_ABSOLUTE,PCUIDLIST_RELATIVE);
typedef BOOL(WINAPI *PidlParent)(PCIDLIST_ABSOLUTE,PCIDLIST_ABSOLUTE,BOOL);
typedef HRESULT(WINAPI *PidlData)(PCIDLIST_ABSOLUTE,UINT,PCUITEMID_CHILD_ARRAY,IDataObject*,REFIID,void**);
static FORMATETC format_item(UINT cf){FORMATETC f={(CLIPFORMAT)cf,0,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};return f;}
static int candidate_data(IDataObject *d){
 if(!d)return 0;FORMATETC f=format_item(CF_HDROP);
 if(IDataObject_QueryGetData(d,&f)==S_OK)return 1;
 f=format_item(cidaFormat);
 return cidaFormat&&IDataObject_QueryGetData(d,&f)==S_OK;
}
static DWORD link_or_copy(DWORD flags){return flags&DROPEFFECT_LINK?DROPEFFECT_LINK:flags&DROPEFFECT_COPY?DROPEFFECT_COPY:DROPEFFECT_NONE;}
static int sane_pidl(const BYTE *p,SIZE_T size,UINT offset){
 if(offset>size||size-offset<2)return 0;
 SIZE_T done=offset;
 for(int depth=0;depth<384&&done+2<=size;depth++){
  USHORT cb=0;memcpy(&cb,p+done,2);
  if(!cb)return 1;
  if(cb<2||cb>size-done)return 0;
  done+=cb;
 }return 0;
}
static int package_link(Card *c,PCIDLIST_ABSOLUTE id,const wchar_t *label,const wchar_t *identity){
 if(!c||!id||!label||!*label||!identity||!*identity)return 0;
 size_t n=wcslen(statefile);if(n>1700)return 0;
 wchar_t folder[2048],path[2170];
 wcscpy(folder,statefile);wchar_t *tail=wcsrchr(folder,L'\\');if(!tail)return 0;
 wcscpy(tail+1,L"Stored-App-Drops");if(!CreateDirectoryW(folder,0)&&GetLastError()!=ERROR_ALREADY_EXISTS)return 0;
 uint64_t hash=14695981039346656037ULL;
 for(const wchar_t*q=identity;*q;q++){hash^=(uint16_t)*q;hash*=1099511628211ULL;}
 _snwprintf(path,_countof(path),L"%ls\\%016llx.lnk",folder,(unsigned long long)hash);
 if(!present(path)){
  IShellLinkW*link=0;IPersistFile*store=0;
  HRESULT rc=CoCreateInstance(&slinkCLSID,0,CLSCTX_INPROC_SERVER,&slinkIID,(void**)&link);
  if(FAILED(rc))return 0;
  rc=IShellLinkW_SetIDList(link,id);
  if(SUCCEEDED(rc))rc=IShellLinkW_SetDescription(link,label);
  if(SUCCEEDED(rc))rc=IShellLinkW_QueryInterface(link,&persistIID,(void**)&store);
  if(SUCCEEDED(rc)){rc=IPersistFile_Save(store,path,TRUE);IPersistFile_Release(store);}
  IShellLinkW_Release(link);if(FAILED(rc)||!present(path))return 0;
 }
 if(importTarget)return send_import(path,label,id);
 int old=apps;
 if(!add(c,path,0))return 0;
 if(apps>old){
  Tile*t=&tiles[apps-1];tile_icon(t,id);wchar_t*p=_wcsdup(label);
  if(p){for(wchar_t*q=p;*q;q++)if(*q==L'\r'||*q==L'\n'||*q==L'\t')*q=L' ';free(t->name);t->name=p;draw(c);save_notice();}
  if(t->icon){
   wchar_t pix[2200];_snwprintf(pix,_countof(pix),L"%ls.dzpx",path);
   save_icon(pix,t->icon,t->iconSide);
  }
 }
 return 1;
}
static int import_idlist(Card*c,HGLOBAL mem){
 int changed=0;HMODULE m=shell();if(!m)return 0;
 PidlName naming=(PidlName)(void*)GetProcAddress(m,"SHGetNameFromIDList");
 PidlParse parse=(PidlParse)(void*)GetProcAddress(m,"SHParseDisplayName");
 PidlCombine combine=(PidlCombine)(void*)GetProcAddress(m,"ILCombine");
 PidlParent parent=(PidlParent)(void*)GetProcAddress(m,"ILIsParent");
 SIZE_T size=GlobalSize(mem);const BYTE *data=GlobalLock(mem);
 PIDLIST_ABSOLUTE vf=0;
 if(data&&naming&&combine&&size>=12&&size<=1048576){
  UINT n;memcpy(&n,data,4);
  if(n>0&&n<=64&&size>=(SIZE_T)(n+2)*4){
   UINT baseOff;memcpy(&baseOff,data+4,4);
   if(baseOff>=(n+2)*4&&sane_pidl(data,size,baseOff)){
    if(parse&&parent)parse(L"shell:AppsFolder",0,&vf,0,0);
    for(UINT j=0;j<n;j++){
     UINT off;memcpy(&off,data+8+j*4,4);if(off<(n+2)*4||!sane_pidl(data,size,off))continue;
     PIDLIST_ABSOLUTE id=combine((PCIDLIST_ABSOLUTE)(data+baseOff),(PCUIDLIST_RELATIVE)(data+off));
     if(!id)continue;
     PWSTR fs=0,ident=0,label=0;
     if(SUCCEEDED(naming(id,SIGDN_FILESYSPATH,&fs))&&fs)changed+=add(c,fs,1);
     else if(SUCCEEDED(naming(id,SIGDN_DESKTOPABSOLUTEPARSING,&ident))&&ident&&
        ((vf&&parent&&parent(vf,id,TRUE))||_wcsnicmp(ident,L"::{4234d49b-0245-4df3-b780-3893943456e1}\\",41)==0||_wcsnicmp(ident,L"shell:AppsFolder\\",17)==0)&&
        SUCCEEDED(naming(id,SIGDN_NORMALDISPLAY,&label))&&label)changed+=package_link(c,id,label,ident);
     CoTaskMemFree(fs);CoTaskMemFree(ident);CoTaskMemFree(label);CoTaskMemFree(id);
    }
   }
  }
 }
 if(vf)CoTaskMemFree(vf);if(data)GlobalUnlock(mem);FreeLibrary(m);return changed;
}
static int import_filenames(Card*c,HGLOBAL mem){
 HMODULE m=shell();if(!m)return 0;int changes=0;
 DropQuery q=(DropQuery)(void*)GetProcAddress(m,"DragQueryFileW");
 if(q)for(UINT j=0,n=q(mem,0xffffffff,0,0);j<n&&j<64;j++){wchar_t p[2048];UINT len=q(mem,j,p,_countof(p));if(len&&len<_countof(p)-1)changes+=add(c,p,1);}
 FreeLibrary(m);return changes;
}
static HRESULT STDMETHODCALLTYPE drop_query(IDropTarget*self,REFIID riid,void**out){
 if(!out)return E_POINTER;*out=0;
 if(memcmp(riid,&dropIID,sizeof(GUID))&&memcmp(riid,&unknownIID,sizeof(GUID)))return E_NOINTERFACE;
 *out=self;InterlockedIncrement(&((ZoneDrop*)self)->refs);return S_OK;
}
static ULONG STDMETHODCALLTYPE drop_ref(IDropTarget*self){return (ULONG)InterlockedIncrement(&((ZoneDrop*)self)->refs);}
static ULONG STDMETHODCALLTYPE drop_release(IDropTarget*self){return (ULONG)InterlockedDecrement(&((ZoneDrop*)self)->refs);}
static HRESULT STDMETHODCALLTYPE drop_enter(IDropTarget*self,IDataObject*d,DWORD keys,POINTL pos,DWORD*effect){
 (void)keys;(void)pos;ZoneDrop*q=(ZoneDrop*)self;q->eligible=candidate_data(d);
 if(effect)*effect=q->eligible?link_or_copy(*effect):DROPEFFECT_NONE;return S_OK;
}
static HRESULT STDMETHODCALLTYPE drop_over(IDropTarget*self,DWORD keys,POINTL pos,DWORD*effect){
 (void)keys;(void)pos;if(effect)*effect=((ZoneDrop*)self)->eligible?link_or_copy(*effect):DROPEFFECT_NONE;return S_OK;
}
static HRESULT STDMETHODCALLTYPE drop_leave(IDropTarget*self){((ZoneDrop*)self)->eligible=0;return S_OK;}
static HRESULT STDMETHODCALLTYPE drop_accept(IDropTarget*self,IDataObject*d,DWORD keys,POINTL pos,DWORD*effect){
 (void)keys;(void)pos;ZoneDrop*q=(ZoneDrop*)self;q->eligible=0;DWORD accepted=effect?link_or_copy(*effect):DROPEFFECT_NONE;
 if(effect)*effect=DROPEFFECT_NONE;if(!d||!accepted)return S_OK;
 int added=0;STGMEDIUM m={0};FORMATETC f=format_item(CF_HDROP);
 if(SUCCEEDED(IDataObject_GetData(d,&f,&m))){if(m.tymed==TYMED_HGLOBAL&&m.hGlobal)added=import_filenames(q->c,m.hGlobal);ReleaseStgMedium(&m);}
 if(!added&&cidaFormat){
  ZeroMemory(&m,sizeof(m));f=format_item(cidaFormat);
  if(SUCCEEDED(IDataObject_GetData(d,&f,&m))){if(m.tymed==TYMED_HGLOBAL&&m.hGlobal)added=import_idlist(q->c,m.hGlobal);ReleaseStgMedium(&m);}
 }
 if(added&&effect)*effect=accepted;
 if(importTarget&&!verifySplit){
  if(added)PostMessageW(helperWindow,WM_CLOSE,0,0);
  else PostMessageW(helperWindow,WM_APP+85,0,0);
 }
 arm_idle();return S_OK;
}
static IDropTargetVtbl targetVtbl={drop_query,drop_ref,drop_release,drop_enter,drop_over,drop_leave,drop_accept};
static int attach_drop(Card*c){
 if(!oleReady)return 0;ZoneDrop *z=&zoneDrop[c-cards];
 if(z->registered)return 1;z->iface.lpVtbl=&targetVtbl;z->refs=1;z->c=c;z->eligible=0;
 HRESULT rc=RegisterDragDrop(c->hwnd,&z->iface);z->registered=SUCCEEDED(rc);
 return z->registered;
}
static void detach_drop(Card*c){ZoneDrop *z=&zoneDrop[c-cards];if(z->registered){RevokeDragDrop(c->hwnd);z->registered=0;}}
static int test_shell_drop(Card *c,const wchar_t *parseName,int package){
 HMODULE m=shell();if(!m)return -1;
 PidlParse parse=(PidlParse)(void*)GetProcAddress(m,"SHParseDisplayName");
 PidlData make=(PidlData)(void*)GetProcAddress(m,"SHCreateDataObject");
 typedef BOOL(WINAPI *RemoveLast)(PUIDLIST_RELATIVE);
 typedef PCUITEMID_CHILD(WINAPI *FindLast)(PCUIDLIST_RELATIVE);
 RemoveLast remove=(RemoveLast)(void*)GetProcAddress(m,"ILRemoveLastID");
 FindLast last=(FindLast)(void*)GetProcAddress(m,"ILFindLastID");
 PIDLIST_ABSOLUTE id=0,parent=0;IDataObject*d=0;int success=-1;
 if(parse&&make&&remove&&last&&SUCCEEDED(parse(parseName,0,&id,0,0))&&id&&SUCCEEDED(parse(parseName,0,&parent,0,0))&&parent&&remove((PUIDLIST_RELATIVE)parent)){
  PCUITEMID_CHILD kids[]={last((PCUIDLIST_RELATIVE)id)};
  if(kids[0]&&SUCCEEDED(make(parent,1,kids,0,&dataIID,(void**)&d))){
   DWORD tests=DROPEFFECT_LINK|DROPEFFECT_COPY;
   int before=apps;
   ZoneDrop*z=&zoneDrop[c-cards];
   if(!z->registered)success=0;
   else{
    POINTL point={c->r.left+50,c->r.top+85};
    drop_enter(&z->iface,d,0,point,&tests);
    if(tests){
     drop_accept(&z->iface,d,0,point,&tests);
     success=tests&&(apps==before+1||(!package&&apps==before));
    }else success=0;
   }
   IDataObject_Release(d);
  }
 }
 CoTaskMemFree(parent);CoTaskMemFree(id);FreeLibrary(m);return success;
}

static void pieces_clear(Card*c){Pieces*p=&pieces[c-cards];for(int i=0;i<p->used;i++)DestroyWindow(p->win[i]);p->used=0;}
static int paint_fault;
static void draw(Card*c){
 if(!c->vis||!validRect(c->r))return;
 int cw=WIDTH(c->r),ch=HEIGHT(c->r);int first=!c->hwnd;
 if(first){
  c->hwnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_ACCEPTFILES,L"DZPureNativeMemoryProbe",c->id,WS_POPUP,c->r.left,c->r.top,cw,ch,0,0,GetModuleHandleW(0),0);
  if(!c->hwnd){paint_fault=1;return;}
  SetWindowLongPtrW(c->hwnd,GWLP_USERDATA,2+(c-cards));
  if(!SetLayeredWindowAttributes(c->hwnd,0,57,LWA_ALPHA)){paint_fault=2;return;}
  if(oleReady&&!attach_drop(c)){paint_fault=8;return;}
 }
 RECT previous;GetWindowRect(c->hwnd,&previous);
 if(first||!EqualRect(&previous,&c->r)){
  SetWindowPos(c->hwnd,0,c->r.left,c->r.top,cw,ch,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOOWNERZORDER);
  HRGN r=CreateRoundRectRgn(0,0,cw+1,ch+1,28,28);
  if(r&&!SetWindowRgn(c->hwnd,r,FALSE))DeleteObject(r);
 }
 if(first&&!desktop_reveal(c->hwnd)){paint_fault=9;return;}
 if(first||WIDTH(previous)!=cw||HEIGHT(previous)!=ch){InvalidateRect(c->hwnd,0,TRUE);UpdateWindow(c->hwnd);}
 if(!render(c))paint_fault=3;
}
static void retile(int retain){
 if(!SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0))return;
 int w=WIDTH(work),h=HEIGHT(work),n=shown();if(w<300||h<200)return;
 if(n==0){cards[0].vis=1;n=1;}if(!retain)end_edit(0);
 int cols=clamp((int)nearbyint(sqrt(n*(double)w/h*0.60)),1,n);
 cols=clamp(cols,1,clamp((w-16+10)/(210+10),1,n));
 int rows=(n+cols-1)/cols,slot=0,hs=h-16-(rows-1)*10;
 for(int i=0;i<count;i++){
  Card*c=&cards[i];if(!c->vis){pieces_clear(c);if(c->hwnd){detach_drop(c);DestroyWindow(c->hwnd);c->hwnd=0;}continue;}
  int row=slot/cols,j=slot%cols,m=clamp(n-row*cols,1,cols),ws=w-16-(m-1)*10;slot++;
  int ox=offline?-18000:work.left,oy=offline?-9000:work.top;
  if(!retain||!validRect(c->r))c->r=(RECT){ox+8+10*j+(int)nearbyint(j*ws/(double)m),oy+8+10*row+(int)nearbyint(row*hs/(double)rows),ox+8+10*j+(int)nearbyint((j+1)*ws/(double)m),oy+8+10*row+(int)nearbyint((row+1)*hs/(double)rows)};
  draw(c);
 }
}
static int snapshot(const wchar_t *signal){
 size_t n=wcslen(signal);if(n>30000)return 0;
 wchar_t *file=malloc((n+13)*sizeof(*file));if(!file)return 0;wcscpy(file,signal);wcscat(file,L".bounds.tsv");
 wchar_t *data=readutf(file);free(file);if(!data)return 0;
 wchar_t *cur=data,*s,*p[7];RECT r[NC]={{0}};int seen=0;int ok=0;
 if(!SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0))goto done;
 s=linepart(&cur);if(!s||split(s,p,7)!=5||wcscmp(p[0],L"WORK")||_wtoi(p[1])!=work.left||_wtoi(p[2])!=work.top||_wtoi(p[3])!=WIDTH(work)||_wtoi(p[4])!=HEIGHT(work))goto done;
 while((s=linepart(&cur))){
  if(split(s,p,7)!=5)goto done;int i=find(p[0]);if(i<0||!cards[i].vis||validRect(r[i]))goto done;
  int x=_wtoi(p[1]),y=_wtoi(p[2]),w=_wtoi(p[3]),h=_wtoi(p[4]);
  RECT q={x,y,x+w,y+h},intersection;if(x<-32000||x>32000||y<-32000||y>32000||w<80||w>7680||h<55||h>4320||!IntersectRect(&intersection,&q,&work))goto done;
  r[i]=q;seen++;
 }
 if(seen==shown()){for(int i=0;i<count;i++)if(cards[i].vis)cards[i].r=r[i];ok=1;}
 done:free(data);return ok;
}
static LRESULT CALLBACK windowproc(HWND hw,UINT m,WPARAM w,LPARAM l){
 if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
 if(hw==menu){
  POINT p;
  if(m==WM_PAINT){menu_paint(hw);return 0;}
  if(m==WM_MOUSEMOVE){GetCursorPos(&p);int k=menurow(p);if(menuHot!=k){menuHot=k;InvalidateRect(hw,0,FALSE);}return 0;}
  if(m==WM_LBUTTONDOWN){p=(POINT){(SHORT)LOWORD(l),(SHORT)HIWORD(l)};if(!ClientToScreen(hw,&p))GetCursorPos(&p);menu_action(p);return 0;}
  if(m==WM_RBUTTONUP){menuButtons&=~2;return 0;}
  if(m==WM_TIMER&&w==MENU_TICK){menu_tick(hw);return 0;}
 }
 LONG_PTR index=GetWindowLongPtrW(hw,GWLP_USERDATA)-2;
 if(index>=0&&index<count){
  Card*c=&cards[index];POINT p;
  switch(m){
  case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(hw,&ps);if(dc){solid(dc,ps.rcPaint,RGB(16,24,35));if(ps.rcPaint.right>ps.rcPaint.left)painted++;EndPaint(hw,&ps);}return 0;}
  case WM_NCHITTEST:return HTCLIENT;
  case WM_COPYDATA:return receive_import(c,(HWND)w,(const COPYDATASTRUCT*)l);
  case WM_SETCURSOR:{
   GetCursorPos(&p);int e=sides(c,p);LPCWSTR which=IDC_ARROW;
   if(e==1||e==2)which=IDC_SIZEWE;else if(e==4||e==8)which=IDC_SIZENS;else if(e==5||e==10)which=IDC_SIZENWSE;else if(e==6||e==9)which=IDC_SIZENESW;
   SetCursor(LoadCursorW(0,which));return TRUE;}
  case WM_LBUTTONDOWN:
   focus_card(c);
   GetCursorPos(&p);begin_drag(c,p);return 0;
 case WM_KEYDOWN:
   if((w=='D'||w=='Z')&&(GetKeyState(VK_CONTROL)&0x8000)&&
      !((GetKeyState(VK_MENU)|GetKeyState(VK_SHIFT))&0x8000)){
    if(!(l&(1L<<30))&&!edit&&!drag.c){menuclose();if(w=='D')remove_tiles(-1);else undo_delete();}
    return 0;
   }break;
  case WM_LBUTTONUP:GetCursorPos(&p);finish_drag(p,0);return 0;
  case WM_CAPTURECHANGED:if(drag.c==c){
    if(drag.mode!=2){GetCursorPos(&p);finish_drag(p,1);}
   }return 0;
  case WM_TIMER:if(w==DRAG_TICK&&drag.c==c&&drag.mode==2){
    GetCursorPos(&p);
    if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000)){
     if(!same_point(p,lastDragPosition))drag_motion(p);
     finish_drag(p,0);
    }else if(!same_point(p,lastDragPosition)){lastDragPosition=p;drag_motion(p);}
    return 0;
   }break;
  case WM_CANCELMODE:if(drag.c==c){GetCursorPos(&p);finish_drag(p,1);}return 0;
  case WM_MOUSEMOVE:if(drag.c==c){GetCursorPos(&p);if(!same_point(p,lastDragPosition)){lastDragPosition=p;drag_motion(p);}}return 0;
  case WM_LBUTTONDBLCLK:{
   GetCursorPos(&p);finish_drag(p,1);int k=under(c,p);
   if(k>=0)launch(tiles[k].path,0);else if(p.y>=c->r.top+7&&p.y<c->r.top+48&&p.x<c->r.right-78)begin_edit(c,0,p);return 0;}
  case WM_RBUTTONDOWN:
   p=(POINT){(SHORT)LOWORD(l),(SHORT)HIWORD(l)};
   if(!ClientToScreen(hw,&p))GetCursorPos(&p);
   finish_drag(p,1);context(c,under(c,p),p);return 0;
  case WM_RBUTTONUP:
   if(menu)menuButtons&=~2;
   return 0;
  case WM_CONTEXTMENU:
   if(menu)return 0;
   if((SHORT)LOWORD(l)==-1&&(SHORT)HIWORD(l)==-1)p=(POINT){c->r.left+16,c->r.top+24};
   else p=(POINT){(SHORT)LOWORD(l),(SHORT)HIWORD(l)};
   context(c,under(c,p),p);return 0;
  case WM_QUERYENDSESSION:if(wantResident&&!offline)save_layout(layoutSignal);return TRUE;
  case WM_CLOSE:request_park();return 0;
  case WM_MOUSEWHEEL:{arm_idle();int delta=(short)HIWORD(w);if(GetKeyState(VK_CONTROL)&0x8000)icons(c,delta>0?4:-4);
   else{c->scroll=clamp(c->scroll+(delta>0?-1:1),0,100);draw(c);}return 0;}
  case WM_DROPFILES:arm_idle();receive(c,(HANDLE)w);return 0;
  case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:{RECT q;if(!offline&&SystemParametersInfoW(SPI_GETWORKAREA,0,&q,0)&&!EqualRect(&q,&work)){
    PostMessageW(hw,REGRID,0,0);
   }break;}
  case REGRID:{RECT q;if(SystemParametersInfoW(SPI_GETWORKAREA,0,&q,0)&&!EqualRect(&q,&work))retile(0);return 0;}
  }
 }
 return DefWindowProcW(hw,m,w,l);
}
/* Exercise every group and the actual timer decision logic without global input injection. */
static int verify_menu_lifecycle(void){
 HWND fakeA=(HWND)(UINT_PTR)1,fakeB=(HWND)(UINT_PTR)2;
 if(menu_external_change(40,fakeA,fakeB,0)||menu_external_change(350,fakeA,fakeB,1)||menu_external_change(350,fakeA,fakeA,0)||!menu_external_change(350,fakeA,fakeB,0))return 99;
 for(int i=0;i<count;i++)if(cards[i].vis){
  Card*c=&cards[i];LPARAM at=MAKELPARAM(30,20);
  SendMessageW(c->hwnd,WM_RBUTTONDOWN,MK_RBUTTON,at);
  if(!menu||menuCard!=c||menuTile!=-1||!IsWindowVisible(menu))return 100;
  HWND hold=menu;
  for(HWND w=GetWindow(hold,GW_HWNDPREV);w;w=GetWindow(w,GW_HWNDPREV))if(desktop_surface(w))return 101;
  POINT inside={menuX+20,menuY+20},outside={menuX-2,menuY-2};
  SendMessageW(hold,WM_RBUTTONUP,0,0);menuButtons=0;menuForeground=fakeA;
  menu_tick_state(hold,fakeB,40,0,0,inside,0);if(menu!=hold)return 102;
  menu_tick_state(hold,fakeA,350,1,0,inside,0);if(menu!=hold)return 103;
  menu_tick_state(hold,fakeA,400,1,1,inside,0);if(menu!=hold)return 104;
  menu_tick_state(hold,fakeA,440,1,0,inside,0);if(menu!=hold)return 105;
  menu_tick_state(hold,fakeA,500,1,1,outside,0);if(menu)return 106;
  SendMessageW(c->hwnd,WM_RBUTTONDOWN,MK_RBUTTON,at);if(!menu)return 107;
  hold=menu;menuButtons=0;menuForeground=fakeA;
  menu_tick_state(hold,fakeB,500,0,0,inside,0);if(menu)return 108;
  SendMessageW(c->hwnd,WM_CONTEXTMENU,(WPARAM)c->hwnd,MAKELPARAM(-1,-1));if(!menu)return 109;
  hold=menu;menu_tick_state(hold,fakeA,500,1,0,inside,1);if(menu)return 110;
  for(int k=0;k<apps;k++)if(tiles[k].group==i&&!tiles[k].hidden&&validRect(tiles[k].hit)){
   RECT r=tiles[k].hit;SendMessageW(c->hwnd,WM_RBUTTONDOWN,MK_RBUTTON,MAKELPARAM((r.left+r.right)/2,(r.top+r.bottom)/2));
   if(!menu||menuTile!=k||!IsWindowVisible(menu))return 111;
   hold=menu;menuButtons=0;menuForeground=fakeA;
   POINT q={menuX+20,menuY+20};menu_tick_state(hold,fakeA,500,1,0,q,0);
   if(menu!=hold)return 112;menuclose();break;
  }
 }
 return 0;
}
static int verify(void){
 uint32_t test[64*64];for(int i=0;i<64*64;i++)test[i]=0xff0066aa;
 if(icon_sample(test,64,60,59,59)!=0xff0066aa||icon_sample(test,64,20,0,0)!=0xff0066aa||icon_sample(test,48,60,59,59)!=0xff0066aa)return 53;
 const int original=shown();
 for(int n=1;n<=16;n++){
  if(shown()!=n)set_count(n);
  if(shown()!=n||paint_fault)return 20;
  for(int i=0;i<count;i++)if(cards[i].vis){RECT r;Pieces*p=&pieces[i];
   if(!IsWindowVisible(cards[i].hwnd)||!GetWindowRect(cards[i].hwnd,&r)||!EqualRect(&r,&cards[i].r)||p->used<1)return 21;
   for(int j=0;j<p->used;j++)if(!IsWindowVisible(p->win[j])||(GetWindowLongPtrW(p->win[j],GWL_EXSTYLE)&WS_EX_TRANSPARENT)==0||GetWindow(p->win[j],GW_OWNER)!=cards[i].hwnd)return 22;
  }
 }
 int menuRegression=verify_menu_lifecycle();if(menuRegression)return menuRegression;
 Card*c=&cards[0];POINT q={c->r.left+16,c->r.top+8};
 wchar_t before[96];_snwprintf(before,_countof(before),L"%ls",c->title);test_mode=1;
 begin_edit(c,0,q);if(!edit)return 23;
 SetWindowTextW(edit,L"\u6d4b\u8bd5");SendMessageW(edit,WM_IME_STARTCOMPOSITION,0,0);SendMessageW(edit,WM_KEYDOWN,VK_RETURN,0);if(!edit)return 24;
 SendMessageW(edit,WM_IME_ENDCOMPOSITION,0,0);SendMessageW(edit,WM_KEYDOWN,VK_RETURN,0);if(edit||wcscmp(c->title,L"\u6d4b\u8bd5"))return 25;
 begin_edit(c,0,q);SetWindowTextW(edit,L"cancel");SendMessageW(edit,WM_KEYDOWN,VK_ESCAPE,0);if(edit||!wcscmp(c->title,L"cancel"))return 26;
 begin_edit(c,0,q);SetWindowTextW(edit,L"blur");SendMessageW(edit,REEDIT,0,0);if(edit||wcscmp(c->title,L"blur"))return 27;
 set_name(c,before);

 int a=-1,b=-1,t=-1;
 for(int i=0;i<apps;i++)if(!tiles[i].hidden&&tiles[i].group==0){if(a<0)a=i;else if(b<0)b=i;}
 for(int i=0;i<apps;i++)if(!tiles[i].hidden&&tiles[i].group==1){t=i;break;}
 if(a<0||b<0||t<0)return 28;
 const wchar_t* first=tiles[a].path;const wchar_t* second=tiles[b].path;const wchar_t* dest=tiles[t].path;
 RECT ia=tiles[a].hit,ib=tiles[b].hit;
 POINT from={c->r.left+(ia.left+ia.right)/2,c->r.top+(ia.top+ia.bottom)/2};
 POINT after={c->r.left+ib.right-2,c->r.top+(ib.top+ib.bottom)/2};
 begin_drag(c,from);if(drag.mode!=2||drag.tile!=a)return 34;drag_motion(after);finish_drag(after,0);
 a=b=t=-1;for(int i=0;i<apps;i++){if(equal(tiles[i].path,first))a=i;if(equal(tiles[i].path,second))b=i;if(equal(tiles[i].path,dest))t=i;}
 if(a<=b||tiles[a].group!=0)return 35;
 Card*c2=&cards[1];ia=tiles[a].hit;RECT it=tiles[t].hit;
 from=(POINT){c->r.left+(ia.left+ia.right)/2,c->r.top+(ia.top+ia.bottom)/2};
 POINT beforeTile={c2->r.left+it.left+2,c2->r.top+(it.top+it.bottom)/2};
 begin_drag(c,from);drag_motion(beforeTile);finish_drag(beforeTile,0);
 a=t=-1;for(int i=0;i<apps;i++){if(equal(tiles[i].path,first))a=i;if(equal(tiles[i].path,dest))t=i;}
 if(a<0||t<=a||tiles[a].group!=1||tiles[t].group!=1)return 36;
 wchar_t *roundtrip=readutf(statefile);if(!roundtrip)return 37;
 wchar_t *cursor=roundtrip,*line,*record[10];int row=0,srcrow=-1,destrow=-1;
 while((line=linepart(&cursor))){if(split(line,record,10)>=6&&record[0][0]==L'T'&&equal(record[1],c2->id)){
  if(equal(record[3],first))srcrow=row;if(equal(record[3],dest))destrow=row;
 }row++;}
 free(roundtrip);if(srcrow<0||destrow<=srcrow)return 38;

 if(shown()!=original)set_count(original);
 for(int z=0;z<3;z++){set_align(z);if(align!=z)return 30;}
 wchar_t exe[260];UINT nx=GetSystemDirectoryW(exe,_countof(exe));if(nx&&nx<_countof(exe)-14){wcscat(exe,L"\\notepad.exe");int n=apps;
 if(present(exe)){if(!add(c,exe,0)||add(c,exe,0)||apps!=n+1)return 31;}}
 wchar_t *saved=readutf(statefile);if(!saved||!wcsstr(saved,L"\t2\r\n")){free(saved);return 32;}free(saved);


 // Send the actual button messages to a real offscreen HWND, rather than calling the menu directly.
 int rclick=-1;Card *rc=0;
 for(int i=0;i<apps;i++)if(cards[tiles[i].group].vis&&validRect(tiles[i].hit)&&!tiles[i].hidden&&tiles[i].icon){rclick=i;rc=&cards[tiles[i].group];break;}
 if(rclick<0)return 44;
 RECT rh=tiles[rclick].hit;
 LPARAM point=MAKELPARAM((rh.left+rh.right)/2,(rh.top+rh.bottom)/2);
 ULONGLONG begin=GetTickCount64();SendMessageW(rc->hwnd,WM_RBUTTONDOWN,MK_RBUTTON,point);
 if(!menu||menuTile!=rclick||!IsWindowVisible(menu)||GetTickCount64()-begin>450)return 45;
 HWND hold=menu;for(HWND p=GetWindow(hold,GW_HWNDPREV);p;p=GetWindow(p,GW_HWNDPREV))if(desktop_surface(p))return 55;SendMessageW(hold,WM_RBUTTONUP,0,0);
 if(menu!=hold||!IsWindowVisible(menu))return 46;
 SendMessageW(hold,WM_CAPTURECHANGED,0,(LPARAM)rc->hwnd);
 if(menu!=hold||!IsWindowVisible(menu))return 47;
 menuclose();
 SendMessageW(rc->hwnd,WM_RBUTTONDOWN,MK_RBUTTON,point);hold=menu;
 SendMessageW(rc->hwnd,WM_RBUTTONUP,0,point);
 if(!hold||menu!=hold||menuTile!=rclick)return 48;
 menuclose();

 // Use the actual window-message path on a fixture; never delete source files.
 for(int i=0;i<apps;i++)if(equal(tiles[i].path,second)){b=i;break;}
 if(a==b||!tile_removable(a)||!tile_removable(b))return 60;
 if(a==rclick||b==rclick){
  rclick=t;rc=&cards[tiles[t].group];rh=tiles[t].hit;
  point=MAKELPARAM((rh.left+rh.right)/2,(rh.top+rh.bottom)/2);
 }
 for(int i=0;i<apps;i++)tiles[i].selected=0;
 int targets[]={a,b};
 for(int j=0;j<2;j++){
  int k=targets[j];Card*g=&cards[tiles[k].group];RECT h=tiles[k].hit;
  POINT q={g->r.left+(h.left+h.right)/2,g->r.top+(h.top+h.bottom)/2};
  begin_drag(g,q);if(drag.mode!=2||drag.tile!=k)return 61;
  drag.ctrl=1;finish_drag(q,0);
 }
 if(!tiles[a].selected||!tiles[b].selected)return 62;
 SendMessageW(rc->hwnd,WM_RBUTTONDOWN,MK_RBUTTON,point);
 if(!menu||menuTile!=rclick)return 63;
 SendMessageW(menu,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(30,36+178));
 if(menu||!tiles[rclick].hidden||tiles[a].hidden||tiles[b].hidden)return 64;
 Card*g=&cards[tiles[a].group];RECT h=tiles[a].hit;
 SendMessageW(g->hwnd,WM_RBUTTONDOWN,MK_RBUTTON,MAKELPARAM((h.left+h.right)/2,(h.top+h.bottom)/2));
 if(!menu||menuTile!=a)return 65;
 SendMessageW(menu,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(30,36+178));
 if(menu||!tiles[a].hidden||!tiles[b].hidden||tiles[a].selected||tiles[b].selected||!present(first)||!present(second))return 66;
 wchar_t *deleted=readutf(statefile);if(!deleted)return 67;
 wchar_t *dp=deleted,*dl,*f[10];int persisted=0;
 while((dl=linepart(&dp)))if(split(dl,f,10)>=6&&f[0][0]==L'T'&&equal(f[5],L"1")&&(equal(f[3],first)||equal(f[3],second)))persisted++;
 free(deleted);if(persisted!=2)return 68;
 BYTE priorKeys[256],keys[256]={0};if(!GetKeyboardState(priorKeys))return 90;
 keys[VK_CONTROL]=0x80;if(!SetKeyboardState(keys))return 91;
 SendMessageW(g->hwnd,WM_KEYDOWN,'Z',1);
 if(tiles[a].hidden||tiles[b].hidden||!tiles[rclick].hidden||historyCount!=1)return 92;
 SendMessageW(g->hwnd,WM_KEYDOWN,'Z',1|(1L<<30));if(!tiles[rclick].hidden)return 93;
 SendMessageW(g->hwnd,WM_KEYDOWN,'Z',1);
 if(tiles[rclick].hidden||historyCount)return 94;
 tiles[a].selected=tiles[b].selected=1;
 SendMessageW(g->hwnd,WM_KEYDOWN,'D',1);
 if(!tiles[a].hidden||!tiles[b].hidden||tiles[rclick].hidden||historyCount!=1)return 95;
 SendMessageW(g->hwnd,WM_KEYDOWN,'Z',1);SetKeyboardState(priorKeys);
 if(tiles[a].hidden||tiles[b].hidden||historyCount||!present(first)||!present(second))return 96;
 // Selecting an already selected icon should not redraw; one Ctrl toggle redraws one group.
 h=tiles[a].hit;
 POINT sel={g->r.left+(h.left+h.right)/2,g->r.top+(h.top+h.bottom)/2};
 unsigned long oldArea=pixelArea;
 begin_drag(g,sel);drag.ctrl=1;finish_drag(sel,0);
 if(!tiles[a].selected||pixelArea<=oldArea||pixelArea-oldArea>(unsigned long)WIDTH(g->r)*HEIGHT(g->r))return 97;
 oldArea=pixelArea;
 begin_drag(g,sel);drag.ctrl=0;finish_drag(sel,0);
 if(!tiles[a].selected||pixelArea!=oldArea)return 98;

 menuTile=t;menuMode=0;menuHot=-1;menuX=0;menuY=0;menuH=240;

 if(menurow((POINT){24,12})!=-1||menurow((POINT){20,53})!=0||menurow((POINT){20,215})!=5||menurow((POINT){20,241})!=-1)return 39;
 if(!tiles[menuTile].icon)return 40;
 HDC sampleDC=CreateCompatibleDC(0);BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=235;info.bmiHeader.biHeight=-270;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
 uint32_t *rgb=0;HBITMAP sampleBmp=CreateDIBSection(sampleDC,&info,DIB_RGB_COLORS,(void**)&rgb,0,0);
 if(!sampleBmp||!rgb)return 41;HGDIOBJ samplePrev=SelectObject(sampleDC,sampleBmp);menu_draw(sampleDC);GdiFlush();
 int iconPixels=0;for(int y=6;y<30;y++)for(int x=12;x<36;x++)if((rgb[y*235+x]&0xffffff)!=0x242c39)iconPixels++;
 SelectObject(sampleDC,samplePrev);DeleteObject(sampleBmp);DeleteDC(sampleDC);
 if(iconPixels<20)return 42;
 menuTile=-1;menuH=174;
 if(menurow((POINT){20,190})!=-1)return 43;
 wchar_t known[2048];DWORD ln=GetEnvironmentVariableW(L"DZ_START_TEST_PATH",known,_countof(known));
 if(!ln||ln>=_countof(known))return 49;
 fileDropTest=test_shell_drop(c,known,0);
 if(fileDropTest!=1)return 50;
 packagedDropTest=test_shell_drop(c,L"shell:AppsFolder\\Microsoft.WindowsCalculator_8wekyb3d8bbwe!App",1);
 if(packagedDropTest==0)return 51;
 if(packagedDropTest==1&&(!tiles[apps-1].icon||tiles[apps-1].iconSide!=64))return 54;
 return paint_fault?33:0;

}
#define FIND_INPUT 131
#define FOUND_LIST 132
#define ADD_FOUND 133
#define APP_DISCOVER (WM_APP+83)
typedef struct {PIDLIST_ABSOLUTE pidl;PWSTR title,key;uint32_t *icon;int side,wanted,attempted;} FoundApp;
static FoundApp found[1024];static int foundCount;
static HWND findInput,foundList,foundStatus,foundAdd,dropBox;static int boxRegistered;
static HBRUSH pickerBg,pickerField;
static HFONT pickerFont,pickerTitle,pickerSmall;
#define ICON_TICK 0x7635
#define FILE_DROP_BOX 134
static int matches_name(const wchar_t *name,const wchar_t *filter){
 int n=(int)wcslen(filter);if(!n)return 1;
 for(const wchar_t *s=name;wcslen(s)>=(size_t)n;s++)
  if(CompareStringOrdinal(s,n,filter,n,TRUE)==CSTR_EQUAL)return 1;
 return 0;
}
static void search_apps(void){
 if(!foundList)return;
 wchar_t filter[128],s[100];GetWindowTextW(findInput,filter,_countof(filter));
 SendMessageW(foundList,WM_SETREDRAW,FALSE,0);SendMessageW(foundList,LB_RESETCONTENT,0,0);
 int n=0;
 for(int i=0;i<foundCount;i++)if(matches_name(found[i].title,filter)){
  LRESULT row=SendMessageW(foundList,LB_ADDSTRING,0,(LPARAM)found[i].title);
  if(row>=0){SendMessageW(foundList,LB_SETITEMDATA,row,i);n++;}
 }
 if(n)SendMessageW(foundList,LB_SETCURSEL,0,0);
 EnableWindow(foundAdd,n>0);
 SendMessageW(foundList,WM_SETREDRAW,TRUE,0);InvalidateRect(foundList,0,TRUE);
 _snwprintf(s,_countof(s),L"\u5df2\u8bc6\u522b %d \u4e2a\u5e94\u7528\uff0c\u663e\u793a %d \u4e2a",foundCount,n);SetWindowTextW(foundStatus,s);
}
// Hide operating-system entry points, documentation URLs, and uninstaller helpers.
static int show_installed_entry(const wchar_t *key,const wchar_t *target){
 static const wchar_t *skip[]={
  L"Microsoft.Windows.Explorer",L"Microsoft.Windows.ControlPanel",L"Microsoft.Windows.AdministrativeTools",
  L"Microsoft.Windows.Shell.",L"windows.immersivecontrolpanel",L"Microsoft.Windows.SecHealthUI",
  L"Microsoft.Windows.ShellExperienceHost",L"Microsoft.Windows.StartMenuExperienceHost",
  L"Microsoft.Windows.Search",L"Microsoft.Windows.CloudExperienceHost",L"Windows.CBSPreview",
  L"1AC14E77-02E7-4E5D-B744-2EB1AE5198B7",L"F38BF404-1D43-42F2-9305-67DE0B28FC23"
 };
 for(size_t i=0;i<_countof(skip);i++)if(matches_name(key,skip[i]))return 0;
 const wchar_t *route=target&&*target?target:key;
 if(matches_name(route,L"https:")||matches_name(route,L"http:")||matches_name(route,L"ms-settings:"))return 0;
 if(target&&*target){
  wchar_t sys[512],expanded[1800];UINT n=GetWindowsDirectoryW(sys,_countof(sys));
  DWORD ex=ExpandEnvironmentStringsW(target,expanded,_countof(expanded));
  if(ex&&ex<=_countof(expanded))route=expanded;
  if(n>0&&n<_countof(sys)&&wcslen(route)>n&&route[n]==L'\\'&&CompareStringOrdinal(route,n,sys,n,TRUE)==CSTR_EQUAL)return 0;
  if(wcsncmp(route,L"::{",3)==0)return 0;
 }
 const wchar_t *leaf=wcsrchr(route,L'\\');leaf=leaf?leaf+1:route;
 const wchar_t *ext=wcsrchr(leaf,L'.');
 if(ext&&(equal(ext,L".cpl")||equal(ext,L".msc")||equal(ext,L".url")||equal(ext,L".chm")))return 0;
 if(_wcsnicmp(leaf,L"unins",5)==0||_wcsnicmp(leaf,L"setup",5)==0||matches_name(leaf,L"BugReporter"))return 0;
 return 1;
}
typedef HRESULT(WINAPI *PickerItem)(PCIDLIST_ABSOLUTE,REFIID,void**);
static PWSTR picker_target(PickerItem get,PCIDLIST_ABSOLUTE item){
 static const GUID item2={0x7e9fb0d3,0x919f,0x4307,{0xab,0x2e,0x9b,0x18,0x60,0x31,0x0c,0x93}};
 static const PROPERTYKEY parsingTarget={{0xb9b4b3fc,0x2b51,0x4a42,{0xb5,0xd8,0x32,0x41,0x46,0xaf,0xcf,0x25}},2};
 PWSTR val=0;IShellItem2 *o=0;
 if(get&&SUCCEEDED(get(item,&item2,(void**)&o))&&o){
  if(FAILED(IShellItem2_GetString(o,&parsingTarget,&val))){CoTaskMemFree(val);val=0;}
  IShellItem2_Release(o);
 }return val;
}
static void discover_apps(HWND parent){
 if(!foundList)return;HMODULE dll=shell();if(!dll){search_apps();return;}
 PidlParse parse=(void*)GetProcAddress(dll,"SHParseDisplayName");
 PidlCombine join=(void*)GetProcAddress(dll,"ILCombine");
 PidlName name=(void*)GetProcAddress(dll,"SHGetNameFromIDList");
 typedef HRESULT(WINAPI *Desk)(IShellFolder**);
 Desk desk=(void*)GetProcAddress(dll,"SHGetDesktopFolder");
 PickerItem itemSource=(void*)GetProcAddress(dll,"SHCreateItemFromIDList");
 static const GUID folderIID={0x000214e6,0,0,{0xc0,0,0,0,0,0,0,0x46}};
 PIDLIST_ABSOLUTE root=0;IShellFolder *desktop=0,*folder=0;IEnumIDList *it=0;
 if(parse&&join&&name&&desk&&SUCCEEDED(parse(L"shell:AppsFolder",0,&root,0,0))&&root&&
    SUCCEEDED(desk(&desktop))&&desktop&&
    SUCCEEDED(IShellFolder_BindToObject(desktop,root,0,&folderIID,(void**)&folder))&&folder&&
    SUCCEEDED(IShellFolder_EnumObjects(folder,parent,SHCONTF_FOLDERS|SHCONTF_NONFOLDERS,&it))&&it){
  for(int k=0;k<2048&&foundCount<(int)_countof(found);k++){
   PITEMID_CHILD child=0;ULONG got=0;
   if(IEnumIDList_Next(it,1,&child,&got)!=S_OK||got!=1||!child)break;
   PIDLIST_ABSOLUTE item=join(root,child);CoTaskMemFree(child);if(!item)continue;
   PWSTR title=0,key=0;
   if(SUCCEEDED(name(item,SIGDN_NORMALDISPLAY,&title))&&title&&*title&&
      SUCCEEDED(name(item,SIGDN_DESKTOPABSOLUTEPARSING,&key))&&key&&*key){
    int duplicate=0;for(int j=0;j<foundCount;j++)if(equal(found[j].key,key)){duplicate=1;break;}
    PWSTR target=picker_target(itemSource,item);int show=show_installed_entry(key,target);CoTaskMemFree(target);
    if(!duplicate&&show){found[foundCount++]=(FoundApp){item,title,key};continue;}
   }
   CoTaskMemFree(title);CoTaskMemFree(key);CoTaskMemFree(item);
  }
 }
 if(it)IEnumIDList_Release(it);if(folder)IShellFolder_Release(folder);if(desktop)IShellFolder_Release(desktop);CoTaskMemFree(root);FreeLibrary(dll);
 search_apps();
}
static int choose_app(void){
 LRESULT row=SendMessageW(foundList,LB_GETCURSEL,0,0);if(row==LB_ERR)return 0;
 LRESULT i=SendMessageW(foundList,LB_GETITEMDATA,row,0);if(i<0||i>=foundCount)return 0;
 FoundApp *item=&found[i];int ok=package_link(&cards[0],item->pidl,item->title,item->key);
 if(!ok)SetWindowTextW(foundStatus,L"\u672a\u6dfb\u52a0\uff1a\u53ef\u80fd\u5df2\u5728\u672c\u5206\u533a\uff0c\u6216\u8be5\u5165\u53e3\u4e0d\u53ef\u7528");
 return ok;
}
static int get_picker_icon(FoundApp *a){
 if(!a||a->attempted)return a&&a->icon!=0;
 a->attempted=1;a->wanted=0;
 a->icon=shell_large_icon(0,a->pidl);a->side=a->icon?64:0;
 if(!a->icon){
  HMODULE m=shell();PickerItem pi=m?(void*)GetProcAddress(m,"SHCreateItemFromIDList"):0;PWSTR target=picker_target(pi,a->pidl);
  if(target&&*target){
   a->icon=shell_large_icon(target,0);a->side=a->icon?64:0;
   if(!a->icon){a->icon=uncached_icon(target);a->side=a->icon?48:0;}
  }
  CoTaskMemFree(target);if(m)FreeLibrary(m);
 }
 return a->icon!=0;
}
static void picker_text(HDC dc,RECT r,const wchar_t *s,HFONT font,COLORREF rgb,UINT format){
 HGDIOBJ was=SelectObject(dc,font);SetTextColor(dc,rgb);SetBkMode(dc,TRANSPARENT);
 DrawTextW(dc,s,-1,&r,format|DT_NOPREFIX);SelectObject(dc,was);
}
static void picker_icon(HDC dc,int x,int y,const FoundApp*a,uint32_t bg){
 if(!a->icon||!a->side)return;
 uint32_t px[32*32];
 for(int j=0;j<32;j++)for(int i=0;i<32;i++)px[j*32+i]=over(bg,icon_sample(a->icon,a->side,32,i,j));
 BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=32;bi.bmiHeader.biHeight=-32;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
 StretchDIBits(dc,x,y,32,32,0,0,32,32,px,&bi,DIB_RGB_COLORS,SRCCOPY);
}
static BOOL picker_draw(const DRAWITEMSTRUCT *d){
 if(!d)return FALSE;
 RECT r=d->rcItem;HDC dc=d->hDC;
 if(d->CtlID==FOUND_LIST){
  uint32_t bg=d->itemState&ODS_SELECTED?0xff304e72:d->itemID%2?0xff1d2836:0xff202d3c;
  solid(dc,r,RGB((bg>>16)&255,(bg>>8)&255,bg&255));
  if(d->itemID!=(UINT)-1&&d->itemData<(ULONG_PTR)foundCount){
   FoundApp*a=&found[d->itemData];int x=r.left+12,y=r.top+(r.bottom-r.top-32)/2;
   if(a->icon)picker_icon(dc,x,y,a,bg);
   else {
    if(!a->attempted&&!a->wanted){a->wanted=1;SetTimer(helperWindow,ICON_TICK,18,0);}
    solid(dc,(RECT){x+2,y+2,x+30,y+30},RGB(50,67,86));
    wchar_t initial[2]={a->title[0],0};
    picker_text(dc,(RECT){x,y,x+32,y+32},initial,pickerFont,RGB(215,226,238),DT_CENTER|DT_SINGLELINE|DT_VCENTER);
   }
   picker_text(dc,(RECT){r.left+56,r.top,r.right-10,r.bottom},a->title,pickerFont,RGB(239,245,252),DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
  }return TRUE;
 }
 if(d->CtlID==ADD_FOUND){
  int dis=(d->itemState&ODS_DISABLED)!=0;
  solid(dc,r,dis?RGB(45,56,68):(d->itemState&ODS_SELECTED?RGB(44,112,211):RGB(72,139,231)));
  picker_text(dc,r,L"\u6dfb\u52a0\u6240\u9009",pickerFont,dis?RGB(159,172,186):RGB(255,255,255),DT_CENTER|DT_SINGLELINE|DT_VCENTER);
  if(d->itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);}
  return TRUE;
 }
 if(d->CtlID==FILE_DROP_BOX){
  solid(dc,r,RGB(37,53,70));FrameRect(dc,&r,pickerField);
  picker_text(dc,r,L"\u62d6\u653e\u533a \u00b7 \u5e94\u7528\u3001\u6587\u4ef6\u6216\u56fe\u7247",pickerFont,RGB(199,220,243),DT_CENTER|DT_SINGLELINE|DT_VCENTER);
  return TRUE;
 }
 return FALSE;
}
static void picker_icon_tick(HWND w){
 int loaded=0,more=0;
 for(int i=0;i<foundCount;i++)if(found[i].wanted){
  if(loaded<2){get_picker_icon(&found[i]);loaded++;}
  else{more=1;break;}
 }
 if(loaded)InvalidateRect(foundList,0,FALSE);
 if(!more)KillTimer(w,ICON_TICK);
}
static void importer_controls(HWND w){
 HINSTANCE h=GetModuleHandleW(0);
 pickerBg=CreateSolidBrush(RGB(23,30,41));pickerField=CreateSolidBrush(RGB(43,59,77));
 pickerFont=makefont(16);pickerTitle=CreateFontW(-23,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
 pickerSmall=makefont(13);
 HWND headingLabel=CreateWindowExW(0,L"STATIC",L"\u5bfc\u5165\u5230\u5f53\u524d\u5206\u533a",WS_CHILD|WS_VISIBLE,18,14,488,32,w,0,h,0);
 HWND a=CreateWindowExW(0,L"STATIC",L"\u641c\u7d22\u5df2\u5b89\u88c5\u5e94\u7528",WS_CHILD|WS_VISIBLE|SS_CENTERIMAGE,18,54,114,32,w,0,h,0);
 findInput=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,136,54,366,30,w,(HMENU)FIND_INPUT,h,0);
 foundList=CreateWindowExW(WS_EX_CLIENTEDGE,L"LISTBOX",0,WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL|LBS_NOTIFY|LBS_SORT|LBS_NOINTEGRALHEIGHT|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS,18,99,484,308,w,(HMENU)FOUND_LIST,h,0);
 foundAdd=CreateWindowExW(0,L"BUTTON",L"\u6dfb\u52a0\u6240\u9009",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,376,422,126,35,w,(HMENU)ADD_FOUND,h,0);
 foundStatus=CreateWindowExW(0,L"STATIC",L"\u6b63\u5728\u8bfb\u53d6\u672c\u673a\u5e94\u7528\u2026",WS_CHILD|WS_VISIBLE|SS_LEFT|SS_CENTERIMAGE,18,422,342,35,w,0,h,0);
 dropBox=CreateWindowExW(0,L"STATIC",L"\u5e94\u7528\u3001\u6587\u4ef6\u6216\u56fe\u7247\u62d6\u5230\u8fd9\u91cc",WS_CHILD|WS_VISIBLE|SS_OWNERDRAW,18,470,484,39,w,(HMENU)FILE_DROP_BOX,h,0);
 HWND all[]={a,findInput,foundList,foundAdd,foundStatus,dropBox};
 for(int i=0;i<6;i++)if(all[i])SendMessageW(all[i],WM_SETFONT,(WPARAM)(i==0||i==4?pickerSmall:pickerFont),TRUE);
 if(headingLabel)SendMessageW(headingLabel,WM_SETFONT,(WPARAM)pickerTitle,TRUE);
 EnableWindow(foundAdd,FALSE);
}
static LRESULT CALLBACK importer(HWND w,UINT m,WPARAM a,LPARAM b){
 switch(m){
 case WM_ERASEBKGND:{RECT r;GetClientRect(w,&r);if(pickerBg)FillRect((HDC)a,&r,pickerBg);return 1;}
 case WM_CTLCOLORSTATIC:
  SetTextColor((HDC)a,(HWND)b==foundStatus?RGB(171,190,211):RGB(237,243,251));SetBkMode((HDC)a,TRANSPARENT);
  return (LRESULT)(pickerBg?pickerBg:(HBRUSH)(COLOR_WINDOW+1));
 case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:
  SetTextColor((HDC)a,RGB(239,245,252));SetBkColor((HDC)a,RGB(43,59,77));
  return (LRESULT)(pickerField?pickerField:(HBRUSH)(COLOR_WINDOW+1));
 case WM_MEASUREITEM:if(a==FOUND_LIST&&b){((MEASUREITEMSTRUCT*)b)->itemHeight=42;return TRUE;}break;
 case WM_DRAWITEM:if(picker_draw((const DRAWITEMSTRUCT*)b))return TRUE;break;
 case APP_DISCOVER:discover_apps(w);return 0;
 case WM_APP+85:SetWindowTextW(foundStatus,L"\u672a\u5bfc\u5165\uff1a\u8bf7\u4ece\u8d44\u6e90\u7ba1\u7406\u5668\u62d6\u5165\u672c\u5730\u6587\u4ef6");return 0;
 case WM_COMMAND:
  if(LOWORD(a)==FIND_INPUT&&HIWORD(a)==EN_CHANGE){search_apps();return 0;}
  if((LOWORD(a)==ADD_FOUND&&HIWORD(a)==BN_CLICKED)||(LOWORD(a)==FOUND_LIST&&HIWORD(a)==LBN_DBLCLK)){
   if(choose_app()&&!verifySplit)PostMessageW(w,WM_CLOSE,0,0);return 0;
  }break;
 case WM_DROPFILES:receive(&cards[0],(HANDLE)a);if(helperAccepted)PostMessageW(w,WM_CLOSE,0,0);return 0;
 case WM_KEYDOWN:if(a==VK_ESCAPE){DestroyWindow(w);return 0;}break;
 case WM_TIMER:if(a==ICON_TICK){picker_icon_tick(w);return 0;}if(a==IMPORT_TIMEOUT){if(!IsWindow(importTarget)||GetTickCount64()>importDeadline){DestroyWindow(w);return 0;}return 0;}break;

 case WM_APP+81:
  if(IsIconic(w))ShowWindow(w,SW_RESTORE);
  SetWindowPos(w,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
  SetForegroundWindow(w);return 0;
 case WM_CLOSE:if(boxRegistered){RevokeDragDrop(dropBox);boxRegistered=0;}DestroyWindow(w);return 0;
 case WM_DESTROY:
  if(boxRegistered){RevokeDragDrop(dropBox);boxRegistered=0;}
  for(int i=0;i<foundCount;i++){CoTaskMemFree(found[i].pidl);CoTaskMemFree(found[i].title);CoTaskMemFree(found[i].key);free(found[i].icon);}foundCount=0;
  if(pickerBg)DeleteObject(pickerBg);if(pickerField)DeleteObject(pickerField);if(pickerFont)DeleteObject(pickerFont);if(pickerSmall)DeleteObject(pickerSmall);if(pickerTitle)DeleteObject(pickerTitle);
  detach_drop(&cards[0]);PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(w,m,a,b);
}
static int importer_main(HWND dest,const wchar_t *store,int test){
 if(!IsWindow(dest)||!store||!*store)return 70;
 importTarget=dest;statefile=store;verifySplit=test;
 if(FAILED(OleInitialize(0)))return 71;
 oleReady=1;cidaFormat=RegisterClipboardFormatW(L"Shell IDList Array");
 WNDCLASSW wc={0};wc.lpszClassName=L"DZImporterLocalOnly";wc.hInstance=GetModuleHandleW(0);wc.lpfnWndProc=importer;wc.hCursor=LoadCursorW(0,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
 if(!RegisterClassW(&wc)){OleUninitialize();return 72;}
 RECT r;MONITORINFO mi={sizeof(mi)};HMONITOR monitor=MonitorFromWindow(dest,MONITOR_DEFAULTTONEAREST);
 if(monitor&&GetMonitorInfoW(monitor,&mi))r=mi.rcWork;
 else if(!SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0))r=(RECT){0,0,900,650};
 helperWindow=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_ACCEPTFILES|WS_EX_TOPMOST,L"DZImporterLocalOnly",L"\u5bfc\u5165\u5e94\u7528\u5230\u5206\u533a",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,max(r.left,r.right-551),r.top+45,536,558,0,0,wc.hInstance,0);
 if(!helperWindow){OleUninitialize();return 73;}
 cards[0].hwnd=helperWindow;GetWindowRect(helperWindow,&cards[0].r);importer_controls(helperWindow);
 if(!attach_drop(&cards[0])){DestroyWindow(helperWindow);OleUninitialize();return 74;}
 if(dropBox)boxRegistered=SUCCEEDED(RegisterDragDrop(dropBox,&zoneDrop[0].iface));
 if(test){
  wchar_t shortcut[2048];DWORD n=GetEnvironmentVariableW(L"DZ_START_TEST_PATH",shortcut,_countof(shortcut));
  // The caller must enter its message loop before the first synchronous handoff.
  Sleep(350);
  int a=n&&n<_countof(shortcut)?test_shell_drop(&cards[0],shortcut,0):0;
  discover_apps(helperWindow);
  if(show_installed_entry(L"Microsoft.Windows.ControlPanel",0)||
     show_installed_entry(L"Microsoft.Windows.Explorer",0)||
     show_installed_entry(L"windows.immersivecontrolpanel_cw5n1h2txyewy!microsoft.windows.immersivecontrolpanel",0)){SendMessageW(helperWindow,WM_CLOSE,0,0);OleUninitialize();return 84;}
  int b=0;
  for(int i=0;i<foundCount;i++)if(wcsstr(found[i].key,L"Microsoft.WindowsCalculator")){
   if(!get_picker_icon(&found[i])||found[i].side!=64||SendMessageW(foundList,LB_GETITEMHEIGHT,0,0)!=42){SendMessageW(helperWindow,WM_CLOSE,0,0);OleUninitialize();return 86;}
   SetWindowTextW(findInput,found[i].title);
   LRESULT n=SendMessageW(foundList,LB_GETCOUNT,0,0);
   for(LRESULT j=0;j<n;j++)if(SendMessageW(foundList,LB_GETITEMDATA,j,0)==i){
    SendMessageW(foundList,LB_SETCURSEL,j,0);int before=helperAccepted;
    SendMessageW(helperWindow,WM_COMMAND,MAKEWPARAM(ADD_FOUND,BN_CLICKED),(LPARAM)foundAdd);
    b=helperAccepted-before;break;
   }break;
  }
  int c=0,d=0;
  wchar_t sample[2048];DWORD n1=GetEnvironmentVariableW(L"DZ_FILE_TEST_PATH",sample,_countof(sample));
  if(n1&&n1<_countof(sample))c=test_shell_drop(&cards[0],sample,0);
  DWORD n2=GetEnvironmentVariableW(L"DZ_PNG_TEST_PATH",sample,_countof(sample));
  if(n2&&n2<_countof(sample))d=test_shell_drop(&cards[0],sample,0);
  int expected=(n1?1:0)+(n2?1:0)+2;
  int result=a==1&&b==1&&(!n1||c==1)&&(!n2||d==1)&&helperAccepted==expected&&boxRegistered?0:75;
  SendMessageW(helperWindow,WM_CLOSE,0,0);OleUninitialize();return result;
 }
 importDeadline=GetTickCount64()+120000;
 if(!SetTimer(helperWindow,IMPORT_TIMEOUT,500,0)){DestroyWindow(helperWindow);OleUninitialize();return 77;}
 SendMessageW(helperWindow,WM_APP+81,0,0);UpdateWindow(helperWindow);SetFocus(findInput);PostMessageW(helperWindow,APP_DISCOVER,0,0);
 MSG msg;while(GetMessageW(&msg,0,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 OleUninitialize();return 0;
}
static void open_import(Card*c){
 if(!c||!c->hwnd||(!verifySplit&&offline))return;
 if(helperProcess){
  if(WaitForSingleObject(helperProcess,0)==WAIT_TIMEOUT){
   for(HWND p=FindWindowExW(0,0,L"DZImporterLocalOnly",0);p;p=FindWindowExW(0,p,L"DZImporterLocalOnly",0)){
    DWORD pid=0;GetWindowThreadProcessId(p,&pid);
    if(pid==helperPid){PostMessageW(p,WM_APP+81,0,0);break;}
   }return;
  }
  CloseHandle(helperProcess);helperProcess=0;helperPid=0;
 }
 wchar_t exe[2048],cmd[5500];DWORD n=GetModuleFileNameW(0,exe,_countof(exe));if(!n||n>=_countof(exe)||wcslen(statefile)>1800)return;
 int cb=_snwprintf(cmd,_countof(cmd),L"\"%ls\" %ls %llu \"%ls\"",exe,verifySplit?L"import-test":L"import-app",(unsigned long long)(UINT_PTR)c->hwnd,statefile);
 if(cb<1||cb>=_countof(cmd))return;
 STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi={0};
 if(CreateProcessW(exe,cmd,0,0,FALSE,0,0,0,&si,&pi)){
  CloseHandle(pi.hThread);helperPid=pi.dwProcessId;helperProcess=pi.hProcess;helperDest=c->hwnd;
 }else if(!verifySplit)MessageBoxW(0,L"\u6253\u4e0d\u5f00\u5bfc\u5165\u7a97\u53e3\uff0c\u8bf7\u91cd\u8bd5\u3002",L"\u5bfc\u5165\u5e94\u7528",MB_OK|MB_ICONWARNING);
}
static int verify_split_flow(const wchar_t *log){
 int before=apps;verifySplit=1;test_mode=1;open_import(&cards[0]);if(!helperProcess)return 80;
 DWORD wait=0;ULONGLONG end=GetTickCount64()+15000;
 while((wait=MsgWaitForMultipleObjects(1,&helperProcess,FALSE,250,QS_ALLINPUT))!=WAIT_OBJECT_0&&GetTickCount64()<end){
  if(wait==WAIT_OBJECT_0+1){MSG m;while(PeekMessageW(&m,0,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}}
 }
 DWORD code=0;GetExitCodeProcess(helperProcess,&code);CloseHandle(helperProcess);helperProcess=0;
 int got64=0;
 for(int i=before;i<apps;i++)if(tiles[i].icon&&tiles[i].iconSide==64)got64++;
 char proof[180];snprintf(proof,sizeof(proof),"helper_exit=%lu imports=%d HD=%d resident_ole=%d\n",(unsigned long)code,apps-before,got64,oleReady);
 writeproof(log,proof);DWORD expected=2+(GetEnvironmentVariableW(L"DZ_FILE_TEST_PATH",0,0)>0)+(GetEnvironmentVariableW(L"DZ_PNG_TEST_PATH",0,0)>0);
 return wait==WAIT_OBJECT_0&&code==0&&apps-before==(int)expected&&got64>=2&&!oleReady?0:81;
}
int wmain(int argc,wchar_t**argv){
 if(argc==3&&equal(argv[1],L"thumb-refresh"))return refresh_thumbnails(argv[2]);
 if(argc==4&&(equal(argv[1],L"import-app")||equal(argv[1],L"import-test")))
  return importer_main((HWND)(UINT_PTR)_wcstoui64(argv[2],0,10),argv[3],equal(argv[1],L"import-test"));
 if(argc!=6)return 2;
 int splitTest=equal(argv[5],L"split-test");
 int withOle=equal(argv[5],L"test");
 doTest=equal(argv[5],L"test");idleTest=equal(argv[5],L"idle-test");
 onDemand=equal(argv[5],L"on-demand");wantResident=equal(argv[5],L"live-restore")||equal(argv[5],L"live");
 int restore=onDemand||wantResident;offline=!restore;
 if(idleTest)idleDelay=1400;
 layoutSignal=argv[4];
 statefile=argv[2];HANDLE lock=0;
 if(!offline){lock=CreateMutexW(0,TRUE,L"Local\\NativeDesktopGlassCards");if(!lock||GetLastError()==ERROR_ALREADY_EXISTS)return 13;}
 if(!load(argv[1],argv[2],argv[3])){writeproof(argv[4],"ERROR input");return 3;}
 HMODULE user=GetModuleHandleW(L"user32.dll");typedef BOOL(WINAPI *Dp)(HANDLE);
 Dp dpi=(Dp)(void*)GetProcAddress(user,"SetProcessDpiAwarenessContext");if(dpi)dpi((HANDLE)(INT_PTR)-4);
 WNDCLASSW wc={0};wc.style=CS_DBLCLKS;wc.lpfnWndProc=windowproc;wc.hInstance=GetModuleHandleW(0);wc.lpszClassName=L"DZPureNativeMemoryProbe";wc.hCursor=LoadCursorW(0,IDC_ARROW);
 if(!RegisterClassW(&wc)){writeproof(argv[4],"ERROR class");return 4;}
 if(withOle){HRESULT init=OleInitialize(0);oleReady=SUCCEEDED(init);if(!oleReady){writeproof(argv[4],"ERROR OLE init");return 14;}cidaFormat=RegisterClipboardFormatW(L"Shell IDList Array");}
 for(int i=0;i<apps;i++)if(!tiles[i].hidden){
  int side=0;uint32_t *thumb=read_thumbnail(tiles[i].path,&side);
  if(thumb){free(tiles[i].icon);tiles[i].icon=thumb;tiles[i].iconSide=side;tiles[i].thumb=1;}
  else if(!tiles[i].icon){if(withOle)tile_icon(&tiles[i],0);else tiles[i].icon=load_local_icon(&tiles[i]);}
 }
 split_tint=1;tight=1;heading=makefont(font);
 if(equal(argv[5],L"16"))for(int i=0;i<count;i++)cards[i].vis=1;
 retile(restore&&snapshot(argv[4]));
 if(paint_fault){char e[50];snprintf(e,50,"ERROR render %d",paint_fault);writeproof(argv[4],e);return 6;}
 if(splitTest)return verify_split_flow(argv[4]);
 if(doTest){int n=verify();char e[400];if(n)snprintf(e,sizeof(e),"ERROR regression %d fileDrop=%d packagedDrop=%d",n,fileDropTest,packagedDropTest);
 else snprintf(e,sizeof(e),"PASS geometry 1-16, all-group menu lifecycle, focus grace, outside click, Escape, rename, drag reorder and persistence, icon right-click, Ctrl+D/Ctrl+Z, targeted redraw, Shell drop file=%d package=%d",fileDropTest,packagedDropTest);writeproof(argv[4],e);return n;}
 start_thumbnail_refresh();
 char report[160];snprintf(report,sizeof(report),"READY visible=%d total=%d apps=%d PID=%lu",shown(),count,apps,(unsigned long)GetCurrentProcessId());writeproof(argv[4],report);
 if((onDemand||idleTest)){arm_idle();if(!idleTimer)return 7;}
 else if(offline&&!SetTimer(0,0,35000,0))return 7;
 MSG m;while(GetMessageW(&m,0,0,0)>0){
  if(m.message==WM_TIMER&&!m.hwnd&&thumbTimer&&m.wParam==thumbTimer){finish_thumbnails();continue;}
  if(m.message==WM_TIMER&&m.hwnd==0&&idleTimer&&m.wParam==idleTimer){
   if(edit||drag.c){arm_idle();continue;}
   if(menu)menuclose();
   exit_requested=1;break;
  }
  if(offline&&!idleTest&&m.message==WM_TIMER&&m.hwnd==0)break;
  TranslateMessage(&m);DispatchMessageW(&m);
 }
 if(idleTimer)KillTimer(0,idleTimer);
 if(helperProcess)CloseHandle(helperProcess);if(thumbTimer)KillTimer(0,thumbTimer);if(thumbWorker)CloseHandle(thumbWorker);
 end_edit(0);menuclose();
 if(exit_requested&&(onDemand||idleTest||wantResident)&&!save_layout(layoutSignal)&&!offline)
  MessageBoxW(0,L"\u672c\u6b21\u7a97\u53e3\u4f4d\u7f6e\u672a\u80fd\u4fdd\u5b58\u3002",L"\u684c\u9762\u5e94\u7528\u5206\u533a",MB_OK|MB_ICONWARNING);for(int i=0;i<count;i++){pieces_clear(&cards[i]);if(cards[i].hwnd){detach_drop(&cards[i]);DestroyWindow(cards[i].hwnd);}}
 for(int i=0;i<historyCount;i++)free(history[i]);
 for(int i=0;i<apps;i++)free(tiles[i].icon);DeleteObject(heading);if(oleReady)OleUninitialize();if(lock)CloseHandle(lock);return 0;
}

