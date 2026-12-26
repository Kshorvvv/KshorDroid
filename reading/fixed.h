// Fixed viewport, using only current native texture in the study window.
// Reflow in source pixels. The footer, keyboard and all quiz frames stay native.
#ifndef STUDY_READER_FIXED
#define STUDY_READER_FIXED
#include <math.h>
#include "reading/wordlist.h"
#include "hq/layout.h"
extern int study_extra(void);
extern void study_set_extra(int v);
static void sc_screen_render(struct sc_screen *screen, bool update_content_rect);
#define RF_W 1120
#define RF_H 1792
#define RF_END 1646
#define RF_MAX 260
struct rf_layout {
    int mode, n, end, lines, wraps;
    float offset;
    struct wl_pair items[RF_MAX];
};
static struct rf_layout rf;
static bool rd_isdetail(const AVFrame *f){
    if(!study_frame(f))return false;
    const uint8_t *p=f->data[0],*u=f->data[1];int s=f->linesize[0],t=f->linesize[1];
    if(f->width==1120){
        study_normalize(f,1184,1244);
        for(int j=598;j<=612;j++)study_small_row(small_u[j],u+study_px(j)*t,400);
        s=800;t=400;p=*small_y;u=*small_u;
    }
    int dark=0,light=0;
    for(int j=1198;j<=1222;j+=8)for(int x=315;x<=747;x+=40){
        if(x>=480&&x<584)continue;
        int y=p[j*s+x],b=u[(j/2)*t+x/2],outside=p[j*s+80];
        if(y>151&&y<213&&b>143&&b<175&&outside-y>8&&outside-y<37)light++;
        if(y>56&&y<147&&b>166&&outside-y>45)dark++;
    }
    if(light<28 && dark<28)return false;
    int text=dark>=28 ? 70*38-wl_ink(p,s,494,1190,70,38,178):wl_ink(p,s,494,1190,70,38,133);
    int ai=wl_ink(p,s,209,1186,50,46,145);
    int z=wl_ink(p,s,143,1188,52,42,156);
    return text>60&&text<1350&&ai>52&&ai<690&&z>18&&z<420&&
           p[1242*s+404]>154 && p[1195*s+110]>152;
}
static bool rf_summary(const AVFrame *f){
    const uint8_t *p=f->data[0];int s=f->linesize[0];
    return p[s*1699+990]<149 && f->data[1][849*f->linesize[1]+495]>165 &&
        wl_ink(p,s,1049,46,61,48,226)<2590 &&
        wl_ink(p,s,432,50,255,44,121)>250 && wl_ink(p,s,20,48,67,46,165)>30;
}
static bool rf_add(struct rf_layout *r,struct wl_box a,struct wl_box b){
    if(r->n>=RF_MAX||a.x<0||a.y<0||a.w<1||a.h<1||a.x+a.w>RF_W||a.y+a.h>RF_END||
       b.x<0||b.y<0||b.w<1||b.h<1||b.x+b.w>RF_W||b.y+b.h>6000)return false;
    r->items[r->n++]=(struct wl_pair){a,b};
    return true;
}
static bool rf_strip(struct rf_layout *r,int y,int height){
    if(!height)return true;
    struct wl_box a={0,y,RF_W,height},b=a;b.y=r->end;r->end+=height;
    return rf_add(r,a,b);
}
// Summary: expand both ends of a statistics row into the central whitespace.
// Require a clear surround; progress bars, headings and checkmarks must survive.
static bool rf_stats(struct rf_layout *r,const uint8_t *p,int s,int zoom){
    if(!rf_strip(r,0,RF_END))return false;
    int last=0,start=-1;
    for(int j=200;j<RF_END-20;j++){
        if(wl_ink(p,s,34,j,270,1,109)>1){
            if(start<0)start=j;
            last=j;
        }else if(start>=0 && j>last+4){
            int t=start;start=-1;
            if(last-t<12||last-t>32)continue;
            struct wl_box w=wl_bounds(p,s,30,666,t-2,last+3,167);
            struct wl_box d=wl_bounds(p,s,685,1089,t-2,last+3,168);
            if(w.x>53||w.w<12||d.w<35||d.x+d.w<1040||d.h<11||d.h>30)continue;
            w=wl_pad(w,4,3);w.w+=48;
            d=wl_pad(d,4,3);
            int z=wl_min(zoom,wl_min(5250/w.h,101800/(w.w+d.w)));
            if(z<110)continue;
            int cy=(t+last)/2-wl_min(3,(wl_min(w.h,d.h)*(z-100))/210);
            struct wl_box a=wl_place(w,w.x,cy,z),b=wl_place(d,0,cy,z);
            b.x=d.x+d.w-b.w;
            if(a.x+a.w+10>b.x || a.y<w.y-26 || a.y+a.h>RF_END ||
               a.y>w.y || a.y+a.h<w.y+w.h || b.y>d.y || b.y+b.h<d.y+d.h)continue;
            if(wl_ink(p,s,32,a.y,1056,w.y-a.y,161) ||
               wl_ink(p,s,32,w.y+w.h,1056,a.y+a.h-w.y-w.h,161))continue;
            if(!rf_add(r,w,a)||!rf_add(r,d,b))return false;
            r->lines++;
        }
    }
    return r->lines>=2;
}
// Break long examples only at a real blank column group. Prefer spaces
// between words. If no safe boundary exists, keep the entire line together.
static int rf_break(const uint8_t *p,int s,struct wl_box a,int limit){
    int lo=wl_max(a.w-limit+1,limit*2/3),end=wl_min(limit-1,a.w-4);
    for(int needed=6;needed>=2;needed-=2){
        int gap=0;
        for(int i=end;i>=lo;i--){
            if(wl_ink(p,s,a.x+i,a.y,1,a.h,185)){gap=0;continue;}
            if(++gap>=needed)return i+gap/2;
        }
    }
    return 0;
}
static bool rf_detail(struct rf_layout *r,const uint8_t *p,int s,int zoom){
    int last=0,start=-1,cursor=0;
    for(int j=100;j<RF_END-1;j++){
        if(wl_ink(p,s,30,j,1009,1,165)>=2){
            if(start<0)start=j;
            last=j;
        }else if(start>=0 && j>last+5){
            int t=start;start=-1;
            if(t<172||last-t<12||last-t>34||t-4<cursor||last+5>=RF_END)continue;
            struct wl_box ink=wl_bounds(p,s,29,1040,t-2,last+3,174);
            if(ink.x>63||ink.w<15||ink.h>35||ink.x+ink.w>1036)continue;
            // Leave colored badges, panels and images alone. Do not grow
            // clipped text at the edge of a scrollable region.
            struct wl_box a=wl_pad(ink,4,4);
            // Include a dotted definition underline, never a neighbouring baseline.
            if(ink.x<=39 && a.y<360 && a.y+a.h+9<RF_END &&
                wl_ink(p,s,a.x,a.y+a.h,a.w,6,171)>1 &&
                !wl_ink(p,s,a.x,a.y+a.h+6,a.w,3,173))a.h+=7;
            if(a.y<cursor || a.y+a.h>=RF_END ||
               wl_ink(p,s,a.x,a.y,1039-a.x,1,179) ||
               wl_ink(p,s,a.x,a.y+a.h-1,1039-a.x,1,179))continue;
            int base=p[a.y*s+1010],bottom=p[(a.y+a.h-1)*s+1010];
            if(base<183||bottom<183||abs(base-bottom)>10)continue;
            int pale=0;
            for(int i=a.x;i<a.x+a.w;i+=4)
                pale+=abs(p[a.y*s+i]-base)>13 || abs(p[(a.y+a.h-1)*s+i]-bottom)>13;
            if(pale>2)continue;
            // Keep space for the speaker control, or the root legend at right.
            int edge=1038;
            if(wl_ink(p,s,1040,a.y,60,a.h,151)>2&&a.y<600&&a.w<735)edge=952;
            int z=zoom;
            int cut=0,limit=(edge-a.x)*100/z;
            if(a.w>limit){
                if(a.w>limit+40)
                    cut=rf_break(p,s,a,limit);
                if(!cut)z=100*(edge-a.x)/a.w;
            }
            if(z<108)continue;
            int h=(a.h*z+50)/100,extra=h-a.h+(cut?h:0);
            if(!rf_strip(r,cursor,a.y-cursor))return false;
            int dy=r->end;
            // First keep the native strip (including a possible audio icon)
            // then extend its clean background. Only replace its text area.
            if(!rf_strip(r,a.y,a.h))return false;
            // Never stretch a highlight, a right margin legend, or a
            // speaker into the added space. Extend just the card edges.
            int endY=a.y+a.h-1;
            struct wl_box paper={1009,a.y,3,1};
            if(!rf_add(r,(struct wl_box){0,endY,RF_W,1},
                       (struct wl_box){0,r->end,RF_W,extra}) ||
               !rf_add(r,paper,(struct wl_box){29,r->end,1063,extra}))return false;
            r->end+=extra;
            if(cut){
                if(!rf_add(r,paper,(struct wl_box){a.x,dy,a.w,a.h}))return false;
                r->wraps++;
            }
            for(int k=0;k<1+!!cut;k++){
                struct wl_box b=a;
                if(k){b.x+=cut;b.w-=cut;}
                else if(cut)b.w=cut;
                if(!rf_add(r,b,(struct wl_box){a.x,dy+k*h,(b.w*z+50)/100,h}))return false;
            }
            cursor=a.y+a.h;r->lines++;
        }
    }
    return r->lines && rf_strip(r,cursor,RF_END-cursor);
}
static bool rf_usable(struct sc_screen *s){
    return s->orientation==SC_ORIENTATION_0&&!s->is_icon_active&&!s->disconnected&&
           s->frame_size.width==RF_W&&s->frame_size.height==RF_H;
}
static void rf_observe(struct sc_screen *s, const AVFrame *f){
    struct rf_layout next={0};
    int pct=study_extra();
    if(pct>100 && pct<=190 && rf_usable(s) && study_frame(f) && f->width==RF_W){
        if(rd_isdetail(f)){
            if(rf_detail(&next,f->data[0],f->linesize[0],pct))next.mode=1;
        }else if(rf_summary(f) && rf_stats(&next,f->data[0],f->linesize[0],pct))next.mode=2;
    }
    if(next.mode && next.mode==rf.mode)next.offset=fminf(rf.offset,next.end-RF_END);
    if(next.mode && next.mode!=rf.mode){
        LOGI("Study reading page=%d lines=%d extra=%d",next.mode,next.lines,pct);fflush(stdout);
    }
    rf=next;
}
static bool rf_render(SDL_Renderer *renderer,SDL_Texture *texture,SDL_FRect g){
    float sx=g.w/RF_W,sy=g.h/RF_H;
    int top=(int)roundf(rf.offset);
    // Native full frame first. All overlays end at the exact same pixel
    // boundary. Footer remains a 1:1 match for the unmodified renderer.
    if(!SDL_RenderTexture(renderer,texture,&(SDL_FRect){0,0,RF_W,RF_H},&g))return false;
    for(int k=0;k<rf.n;k++){
        struct wl_box a=rf.items[k].in,b=rf.items[k].out;
        int y=b.y-top,t=wl_max(0,y),z=wl_min(RF_END,y+b.h);
        if(t>=z)continue;
        float scale=(float)a.h/b.h;
        SDL_FRect src={a.x,a.y+(t-y)*scale,a.w,(z-t)*scale};
        float left=roundf(sx*b.x),right=roundf(sx*(b.x+b.w));
        SDL_FRect dst={g.x+left,g.y+roundf(t*sy),right-left,roundf(z*sy)-roundf(t*sy)};
        if(dst.h>0 && dst.w>0 && !SDL_RenderTexture(renderer,texture,&src,&dst))return false;
    }
    return true;
}
static void rf_map(int32_t *x,int32_t *y){
    if(*x<0||*x>=RF_W||*y<0||*y>=RF_END)return;
    int j=*y+(int)roundf(rf.offset);
    for(int k=rf.n-1;k>=0;k--){
        struct wl_box a=rf.items[k].in,b=rf.items[k].out;
        if(*x>=b.x && *x<b.x+b.w && j>=b.y && j<b.y+b.h){
            if(a.h==1 && a.w==3)continue;
            *x=a.x+(*x-b.x)*a.w/b.w;
            *y=a.y+(j-b.y)*a.h/b.h;
            return;
        }
    }
}
static bool rf_move(struct sc_screen *s,float dy){
    float old=rf.offset;
    rf.offset=fminf(fmaxf(0,old+dy),rf.end-RF_END);
    if(old==rf.offset)return false;
    if(roundf(old)!=roundf(rf.offset))sc_screen_render(s,false);
    return true;
}
static bool rf_event(struct sc_screen *s,const SDL_Event *e){
    if(!s->window_shown||!rf.mode||!rf_usable(s)||s->im.mouse_buttons_state||rf.end<=RF_END||s->rect.w<1)return false;
    if(e->type==SDL_EVENT_MOUSE_WHEEL && e->wheel.y!=0){
        if(e->wheel.mouse_x>=s->rect.x+s->rect.w || e->wheel.mouse_x<s->rect.x)return true;
        return rf_move(s,-e->wheel.y*(fabsf(e->wheel.y)==1?32.f:14.f)*RF_W/s->rect.w);
    }
    if((e->type==SDL_EVENT_KEY_DOWN||e->type==SDL_EVENT_KEY_UP) &&
       !(e->key.mod & (SDL_KMOD_ALT|SDL_KMOD_GUI|SDL_KMOD_CTRL|SDL_KMOD_SHIFT))){
        float v;
        switch(e->key.key){
            case SDLK_PAGEDOWN:v=RF_END*.78f;break;
            case SDLK_PAGEUP:v=-RF_END*.78f;break;
            case SDLK_HOME:v=-6000;break;
            case SDLK_END:v=6000;break;
            default:return false;
        }
        if(e->key.down)rf_move(s,v);
        return true;
    }
    return false;
}
#endif
