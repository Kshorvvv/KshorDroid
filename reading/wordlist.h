/* Study window only. Copy visible glyphs from this frame, with no OCR,
 * cross-frame data, accessibility access, timer, or change to the guest. */
#ifndef WORDLIST_H
#define WORDLIST_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#define WL_CAP 19
struct wl_box { int x,y,w,h; };
struct wl_pair { struct wl_box in,out; };
struct wl_row { struct wl_pair word,detail; int y0,y1,bgx; bool stats; };
struct wl_page { struct wl_row rows[WL_CAP]; int n; bool hd; };
static inline int wl_min(int a,int b){return a<b?a:b;}
static inline int wl_max(int a,int b){return a>b?a:b;}
static int wl_ink(const uint8_t *p,int stride,int x,int y,int w,int h,int threshold){
    int n=0;
    for(int j=y;j<y+h;j++)
        for(int i=x;i<x+w;i++) n+=p[j*stride+i]<threshold;
    return n;
}
static struct wl_box wl_bounds(const uint8_t *p,int stride,int a,int b,int t,int z,int cut){
    int x0=b,x1=a-1,y0=z,y1=t-1;
    for(int j=t;j<z;j++){
        const uint8_t *line=p+j*stride;
        for(int i=a;i<b;i++) if(line[i]<cut){
            x0=wl_min(i,x0); x1=wl_max(i,x1); y0=wl_min(j,y0); y1=wl_max(j,y1);
        }
    }
    if(x0>x1)return (struct wl_box){0};
    return (struct wl_box){x0,y0,x1-x0+1,y1-y0+1};
}
static struct wl_box wl_pad(struct wl_box b,int lr,int tb){
    b.x-=lr;b.w+=2*lr;b.y-=tb;b.h+=2*tb;return b;
}
static struct wl_box wl_place(struct wl_box b,int x,int cy,int percent){
    int w=(b.w*percent+50)/100,h=(b.h*percent+50)/100;
    return (struct wl_box){x,cy-h/2,w,h};
}
// Inputs are the native 800 x 1280 portrait video only. Locate a dark English
// baseline at the left. The pale secondary row is either the definition below
// or statistics at right. Never make room by cutting off a line.
static bool wl_line(struct wl_row *r,const uint8_t *p,int s,int c){
    if(c<160||c>1116)return false;
    bool stats=wl_ink(p,s,608,c-8,166,17,154)>19;
    int bottom=stats?c+11:c+12;
    struct wl_box w=wl_bounds(p,s,24,stats?585:778,c-12,bottom,175);
    if(w.w<4 || w.x>38 || w.h<7 || w.h>20 || w.x+w.w>405)return false;
    // Reserve the colored check, cross or light hourglass, even if their
    // chroma is sparse and they do not show up in the luma threshold.
    w.w+=28;
    struct wl_box d=stats?wl_bounds(p,s,588,778,c-10,c+11,167):
                          wl_bounds(p,s,24,778,c+13,c+40,173);
    if(d.w<7 || d.h<7 || d.h>21 || (stats?(d.x<600||d.x+d.w<740):d.x>42))return false;
    if(!stats && wl_ink(p,s,24,c+40,754,9,170)>0)return false;
    if(wl_ink(p,s,24,c-15,754,3,168)>0)return false;
    w=wl_pad(w,3,2);
    d=wl_pad(d,3,2);
    if(w.y+w.h>=(stats?c+17:d.y+1)||d.y+d.h>=(stats?c+17:c+45))return false;
    // Static center clears when the row has too little free width. In that
    // case leave the original row alone, including multi-line explanations.
    int bg=stats?520:wl_max(w.x+w.w,d.x+d.w)+9;
    if(bg>755)return false;
    int cy=stats?c-1:c+12;
    int t=stats?c-20:c-12;
    int b=stats?c+17:c+37;
    int left=25;
    int wp=wl_min(stats?167:176,100*(stats?36:47)/w.h);
    int dp=wl_min(stats?162:180,100*(stats?34:47)/d.h);
    if(stats) {
        wp=wl_min(wp,100*475/w.w);
    } else if((wp*w.w+dp*d.w)>71700) {
        wp=dp=wl_min(wl_min(wp,dp),71700/(w.w+d.w));
    }
    if(wp<120||dp<120)return false;
    struct wl_box a=wl_place(w,left,cy,wp);
    int right=stats?775-(d.w*dp+50)/100:wl_min(wl_max(324,a.x+a.w+20),775-(d.w*dp+50)/100);
    struct wl_box e=wl_place(d,right,cy,dp);
    if(a.x+a.w+12>e.x || e.x+e.w>778 || a.y<t-1 || a.y+a.h>b+1 ||
       e.y<t-1||e.y+e.h>b+1)return false;
    int y0=wl_min(wl_min(w.y,d.y),wl_min(a.y,e.y));
    int y1=wl_max(wl_max(w.y+w.h,d.y+d.h),wl_max(a.y+a.h,e.y+e.h));
    // Leave card headings, individual proficiency bars and surrounding
    // controls untouched, even on a clipped row or a layout in transition.
    if(y0<135||y1>1166||y1-y0>58)return false;
    if(wl_ink(p,s,bg-2,y0,5,y1-y0,174)>0 ||
       wl_ink(p,s,24,y0,750,1,170)>0 || wl_ink(p,s,24,y1-1,750,1,170)>0)return false;
    *r=(struct wl_row){{w,a},{d,e},y0,y1,bg,stats};
    return true;
}
static void wl_scan(struct wl_page *pg,const uint8_t *p,int s,const uint8_t *u,int us,int w,int h){
    pg->n=0;pg->hd=false;
    if(w!=800||h!=1280||!p||!u||s<800||us<400||s>65536||us>65536)return;
    // Check the footer's blue button, top dismiss circle, centered heading
    // and eye. No guessing based on a word or the previous page.
    int blue=0;
    for(int x=672;x<748;x+=8)blue+=u[608*us+x/2]>165 && p[1216*s+x]<149;
    if(blue<8||wl_ink(p,s,749,33,44,34,226)>1290||
       wl_ink(p,s,310,36,180,31,121)<130||wl_ink(p,s,14,34,48,32,165)<15)return;
    int last=-1,start=-1;
    for(int j=142;j<=1140;j++){
        if(wl_ink(p,s,25,j,175,1,91)>0){
            if(start<0)start=j;
            last=j;
        }else if(start>=0&&j>last+3){
            if(last-start>=6 && last-start<=20){
                struct wl_row r;
                if(wl_line(&r,p,s,(last+start)/2) &&
                   (!pg->n || pg->rows[pg->n-1].y1+3<=r.y0)){
                    pg->rows[pg->n++]=r;
                    if(pg->n==WL_CAP)break;
                }
            }
            start=-1;
        }
    }
}
static inline int wl_coord(int x,int len,int src){
    int v=(((x*2+1)*src)<<7)/len-128;
    return wl_min(wl_max(0,v),((src-1)<<8)-1);
}
static void wl_zoom(uint8_t *dst,int ds,const uint8_t *src,int ss,struct wl_pair pair,
                    int shift,bool detail,int bgx){
    struct wl_box a=pair.in,b=pair.out;
    if(shift){
        a.x/=2;a.y/=2;a.w=(a.w+1)/2;a.h=(a.h+1)/2;
        b.x/=2;b.y/=2;b.w=(b.w+1)/2;b.h=(b.h+1)/2;bgx/=2;
    }
    int tab[1120];
    for(int i=0;i<b.w;i++)tab[i]=wl_coord(i,b.w,a.w);
    for(int j=0;j<b.h;j++){
        int v=wl_coord(j,b.h,a.h);
        const uint8_t *row=src+(a.y+(v>>8))*ss+a.x;
        uint8_t *out=dst+(b.y+j)*ds+b.x;
        int fy=v&255;
        int bg=src[(a.y+(v>>8))*ss+bgx];
        for(int i=0;i<b.w;i++){
            int x=tab[i]>>8,fx=tab[i]&255;
            int p=row[x]*(256-fx)+row[x+1]*fx,q=row[x+ss]*(256-fx)+row[x+ss+1]*fx;
            int z=(p*(256-fy)+q*fy+32768)>>16;
            // Darken the pale definition strokes, leaving a neutral background.
            if(!shift&&detail&&z<bg-6)z=wl_max(36,z-((bg-z-6)*5)/12);
            out[i]=(uint8_t)z;
        }
    }
}
// Separate source/destination. Caller has already copied the original frame.
static void wl_draw(const struct wl_page *pg,uint8_t *const dst[3],const int ds[3],
                    uint8_t *const src[3],const int ss[3]){
    for(int i=0;i<pg->n;i++){
        const struct wl_row *r=pg->rows+i;
        for(int k=0;k<3;k++){
            int shift=k!=0;
            int left=(pg->hd?32:23)>>shift, end=((pg->hd?1089:778)+shift)>>shift;
            for(int j=r->y0>>shift;j<((r->y1+shift)>>shift);j++)
                memset(dst[k]+j*ds[k]+left,src[k][j*ss[k]+(r->bgx>>shift)],end-left);
            wl_zoom(dst[k],ds[k],src[k],ss[k],r->word,shift,false,r->bgx);
            wl_zoom(dst[k],ds[k],src[k],ss[k],r->detail,shift,true,r->bgx);
        }
    }
}
static bool wl_map_one(struct wl_pair a,int *x,int *y){
    struct wl_box d=a.out;
    if(*x<d.x||*x>=d.x+d.w||*y<d.y||*y>=d.y+d.h)return false;
    *x=a.in.x+(*x-d.x)*a.in.w/d.w;
    *y=a.in.y+(*y-d.y)*a.in.h/d.h;
    return true;
}
static void wl_map(const struct wl_page *pg,int *x,int *y){
    for(int i=0;i<pg->n;i++)
        if(wl_map_one(pg->rows[i].word,x,y)||wl_map_one(pg->rows[i].detail,x,y))return;
}
#endif
