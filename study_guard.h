/* Local modification to scrcpy 5.0, 2026-12-23. Discard only brief
 * texture dropouts in portrait and landscape word cards, on the UI thread.
 * No frame is written out. Keep using the existing SDL texture. */
#ifndef STUDY_GUARD_H
#define STUDY_GUARD_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
struct guard_state {
    int width,height,good_bg,top,previous_top;
    int left,right,bottom;
    unsigned located,adaptive_hits;
    uint8_t nearby[120];
    uint64_t last_good, blank_since;
    unsigned seen, candidate, blank, held, run, longest, soft, last_action;
};
#include <stdlib.h>

// Look inward from the plain margins for the two white edges of a rounded
// image. Scan at several heights so we do not depend on the text layout.
// All edges are exclusive on the right and bottom.
static int guard_center(int *a,int n){
    for(int k=1;k<n;k++){
        int v=a[k],j=k;
        while(j && a[j-1]>v){a[j]=a[j-1];j--;}
        a[j]=v;
    }
    int have=0;
    for(int k=0;k<n;k++)have+=(a[k]>=a[n/2]-2 && a[k]<=a[n/2]+2);
    return have>=3?a[n/2]:0;
}
static int guard_edge(const uint8_t *p,int begin,int end,int step,int cut){
    for(int i=begin;i<end-1;i++)
        if(p[(size_t)i*step]>=cut && p[(size_t)(i+1)*step]>=cut)return i;
    return 0;
}
static bool guard_box(const uint8_t *p,int pitch,int w,int h,int bg,
                      int *left,int *top,int *right,int *bottom){
    bool tall=h>w;
    int cut=bg+12;
    int xs[5]={0},xe[5]={0},ys[5]={0},ye[5]={0};
    int x0=w*(tall?148:370)/1000, x1=w*468/1000;
    for(int k=0;k<5;k++){
        const uint8_t *line=p+(size_t)((243+k*22)*h/1000)*pitch;
        xs[k]=guard_edge(line,x0,x1,1,cut);
        for(int x=w-1-x0;x>w-x1;x--){
            if(line[x]>=cut && line[x-1]>=cut){xe[k]=x+1;break;}
        }
    }
    int l=guard_center(xs,5),r=guard_center(xe,5);
    if(!l || !r || r-l<w/13 || abs(l+r-w)>w/90)return false;
    for(int k=0;k<5;k++){
        int x=l+(r-l)*(25+12*k)/100;
        const uint8_t *col=p+x;
        ys[k]=guard_edge(col,h*(tall?126:151)/1000,h*250/1000,pitch,cut);
        for(int j=h*(tall?461:446)/1000;j>h*329/1000;j--){
            if(col[(size_t)j*pitch]>=cut && col[(size_t)(j-1)*pitch]>=cut){ye[k]=j+1;break;}
        }
    }
    int t=guard_center(ys,5),b=guard_center(ye,5);
    if(!t || !b || b-t<h*130/1000 || b-t>h*280/1000)return false;
    *left=l;*right=r;*top=t;*bottom=b;
    return true;
}
static bool guard_located(struct guard_state *s,const uint8_t *p,int pitch,int w,int h,
                          int bg,uint64_t ms,int l,int t,int r,int b){
    int cw=r-l,ch=b-t;
    bool same=w==s->width && h==s->height && abs(bg-s->good_bg)<=9 &&
              abs(s->left-l)<=3 && abs(s->right-r)<=3 &&
              abs(s->top-t)<=3 && abs(s->bottom-b)<=3;
    // Only cache a few intensity samples outside the movie. A new prompt
    // must never inherit the last card just because their frames match.
    uint8_t now[120];int changed=0;
    for(int i=0;i<120;i++){
        int x=w*(365+(i%20)*14)/1000;
        int y0=b+h*(15+i/20*8)/1000;
        now[i]=p[(size_t)y0*pitch+x];
        if(abs(now[i]-s->nearby[i])>34)changed++;
    }
    same= same && changed<=3;
    s->left=l;s->right=r;s->top=t;s->bottom=b;
    unsigned nblack=0,sum=0,max=0;
    for(int row=0;row<16;row++){
        const uint8_t *line=p+(size_t)(t+ch*(9+row*54/10)/100)*pitch;
        for(int col=0;col<24;col++){
            unsigned val=line[l+cw*(70+col*37)/1000];
            sum+=val;nblack+=val<=25;
            if(val>max)max=val;
        }
    }
    s->candidate++;s->located++;
    if(nblack>=380 && sum<=384*22 && max<53){
        ++s->blank;
        if(!s->run)s->blank_since=ms;
        bool brief=(ms-s->blank_since<260 && s->run<7);
        if(brief && same && ms-s->last_good<420){
            ++s->held;
            if(++s->run>s->longest)s->longest=s->run;
            return true;
        }
        s->width=0;
        if(brief && bg>=175 && bg<=228){s->run++;s->last_action=2;}
        else s->run=8;
        return false;
    }
    s->run=0;
    if(max>45 && sum>=384*24 && !(abs((int)max-bg)<6 && sum/384>bg-4)){
        s->width=w;s->height=h;s->good_bg=bg;s->last_good=ms;
        memcpy(s->nearby,now,sizeof(now));
    } else s->width=0;
    return false;
}

static bool guard_frame(struct guard_state *s,const uint8_t *y, int stride,
                        int w,int h, uint64_t ms) {
    ++s->seen; s->last_action=0;
    bool portrait = w>=300 && h>=480 && (h*100>=w*155 && h*100<=w*165);
    if (!y || stride < w || (!portrait && (w<480 || h<300 || w*100 < h*155 || w*100 > h*165))) {
        s->width=0; s->run=0; return false;
    }
    // Sample both margins just outside the image. Reject scene transitions.
    int bg=0,lo=255,hi=0;
    for(int k=0;k<16;k++) {
        int x=portrait?(k<8?145:855):(k<8?363:637);
        int a=y[(((portrait?200:238)+(k%8)*(portrait?26:23))*h/1000)*stride+x*w/1000];
        bg+=a; if(a<lo)lo=a; if(a>hi)hi=a;
    }
    bg/=16;
    if (bg<130 || hi-lo>22) {s->width=0; s->run=0;return false;}
    int x0,y0,x1,y1;
    if(guard_box(y,stride,w,h,bg,&x0,&y0,&x1,&y1)){
        bool held=guard_located(s,y,stride,w,h,bg,ms,x0,y0,x1,y1);
        if(held || s->last_action)++s->adaptive_hits;
        return held;
    }
    if(s->right){s->width=0;s->run=0;s->left=0;s->right=0;}
    // At 800 x 1280 the inner video spans x145..655 and y228..522.
    // Confirm a contrasting white rim on both sides for portrait cards.
    if (portrait) {
        int rim=0;
        for(int row=0;row<5;row++){
            const uint8_t *line=y+((218+row*38)*h/1000)*stride;
            rim += line[w*176/1000]>bg+9;
            rim += line[w*824/1000]>bg+9;
        }
        if(rim<7){s->width=0;s->run=0;return false;}
    }
    // The vertical placement differs between card types. Locate the white
    // top and bottom rails in a narrow band, falling back to the sample's
    // nominal position. Never reuse a card across a layout change.
    s->top=0;
    if (portrait) {
        s->top=h*178/1000;
        int best=0;
        for(int v=h*132/1000;v<=h*230/1000;v+=2){
            int count=0;
            const uint8_t *t=y+v*stride;
            const uint8_t *b=t+(h*236/1000)*stride;
            for(int k=0;k<5;k++) {
                int x=(251+123*k)*w/1000;
                count+=(t[x]>bg+10 && b[x]>bg+10);
            }
            if(count>best){best=count;s->top=v+h*4/1000;}
            if(count==5)break;
        }
        if(best<4)s->top=h*178/1000;
        if(s->previous_top-s->top>h/100 || s->top-s->previous_top>h/100) {
            s->width=0;s->run=0;
        }
        s->previous_top=s->top;
    }
    // In landscape the image is at 39..61%, 21.6..41.5%. An actual dark
    // picture has detail; the bug yields a uniform Y=16 (or full-range 0).
    int max_y=0, sum=0,black=0;
    for(int row=0;row<12;row++) {
        const uint8_t *line=y+(s->top+((portrait?22:230)+row*(portrait?17:15))*h/1000)*stride;
        for(int col=0;col<22;col++) {
            int a=line[((portrait?202:405)+col*(portrait?28:9))*w/1000];
            sum+=a; if(a>max_y)max_y=a;
            black+=a<=25;
        }
    }
    ++s->candidate;
    if (black>=260 && sum<=264*22 && max_y<55) {
        ++s->blank;
        if (!s->run) s->blank_since=ms;
        if (w==s->width && h==s->height && bg-s->good_bg<=9 &&
                s->good_bg-bg<=9 && ms-s->last_good<420 && ms-s->blank_since<260 && s->run<7) {
            ++s->held;
            if (++s->run>s->longest)s->longest=s->run;
            return true;
        }
        // No preceding image (first frame, slow decoding, or scene change):
        // allow a brief neutral placeholder only on this specific layout.
        if (ms-s->blank_since<260 && s->run<7 && bg>=175 && bg<=228 &&
            y[(portrait?s->top-h*18/1000:h*185/1000)*stride+w/2]>150 && y[(portrait?s->top+h*245/1000:h*424/1000)*stride+w/2]>150) {
            ++s->run; s->width=0; s->last_action=1;
        } else {s->run=8;s->width=0;}
        return false;
    } else if (sum>=264*31 && max_y>=55 && !(max_y-bg<6 && bg-max_y<6 && sum/264>bg-4)) {
        s->width=w; s->height=h; s->good_bg=bg; s->last_good=ms;
    } else {
        s->width=0;
    }
    s->run=0;
    return false;
}
// Only run on a writable yuv420p frame. Match the card background;
// do not change words, controls or timing.
static void guard_fill(uint8_t **data,const int *pitch,int w,int h,int top){
    for(int i=0;i<3;i++){
        const int pw=w>>(i!=0), ph=h>>(i!=0);
        bool portrait=h>w;
        int x0=pw*(portrait?181:391)/1000, x1=(pw*(portrait?820:609)+999)/1000;
        int begin=portrait?(top>>(i!=0)):ph*214/1000;
        int end=portrait?(begin+(ph*232+999)/1000):(ph*415+999)/1000;
        if(begin<0 || end>ph)continue;
        for(int j=begin;j<end;j++){
            uint8_t *row=data[i]+j*pitch[i];
            uint8_t bg=row[pw*(portrait?145:363)/1000];
            memset(row+x0,bg,x1-x0);
        }
    }
}
// No image is copied from a different word. A first blank frame gets the
// adjacent background, confined to this one card. Preserve all other pixels.
static void guard_replace(const struct guard_state *s,uint8_t **data,const int *pitch,int w,int h){
    if(s->last_action!=2){guard_fill(data,pitch,w,h,s->top);return;}
    for(int k=0;k<3;k++){
        int shift=k!=0;
        int x0=s->left>>shift,x1=(s->right+shift)>>shift;
        int y0=s->top>>shift,y1=(s->bottom+shift)>>shift;
        if(x0<5||x1>(w>>shift)||y0<0||y1>(h>>shift))continue;
        for(int j=y0;j<y1;j++){
            uint8_t *row=data[k]+(size_t)j*pitch[k];
            memset(row+x0,row[x0-5],x1-x0);
        }
    }
}
#endif
