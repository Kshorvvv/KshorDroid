// Keep recognition in dp units. At 224 dpi sample only the controls
// needed for classification. Transfer boxes back to the native YUV
// frame before drawing; never render the small analysis image.
#ifndef STUDY_LAYOUT_H
#define STUDY_LAYOUT_H
static inline bool study_res(int w,int h){
    return (w==800 && h==1280)||(w==1120 && h==1792);
}
static inline bool study_frame(const AVFrame *f){
    return f && f->format==AV_PIX_FMT_YUV420P && study_res(f->width,f->height)
        && f->data[0] && f->data[1] && f->data[2]
        && f->linesize[0]>=f->width && f->linesize[1]>=f->width/2 && f->linesize[2]>=f->width/2
        && f->linesize[0]<=65536 && f->linesize[1]<=65536 && f->linesize[2]<=65536;
}
static inline int study_px(int x) {return (x*7+2)/5;}
static inline void study_small_row(uint8_t *dst,const uint8_t *src,int n) {
    for(int i=0;i<n;i+=5,src+=7){
        dst[i]=src[0];dst[i+1]=src[2];dst[i+2]=src[3];dst[i+3]=src[4];dst[i+4]=src[6];
    }
}
static uint8_t small_y[1280][800],small_u[640][400];
// Do not retain the original frame or use stale rows across screen changes.
static void study_normalize(const AVFrame *f,int first,int last){
    for(int j=first;j<last;j++)
        study_small_row(small_y[j],f->data[0]+study_px(j)*f->linesize[0],800);
}
static struct wl_box study_box(struct wl_box r) {
    int x=study_px(r.x),y=study_px(r.y);
    return (struct wl_box){x,y,study_px(r.x+r.w)-x,study_px(r.y+r.h)-y};
}
static void study_scan(struct wl_page *pg,const AVFrame *f){
    pg->n=0;
    if(!study_frame(f))return;
    if(f->width==800){
        wl_scan(pg,f->data[0],f->linesize[0],f->data[1],f->linesize[1],800,1280);return;
    }
    const uint8_t *u=f->data[1]+study_px(608)*f->linesize[1];
    int n=0;
    for(int i=336;i<374;i+=4)n+=u[study_px(i)]>165;
    if(n<8)return;
    study_small_row(small_u[608],u,400);
    study_normalize(f,30,69);
    if(wl_ink(*small_y,800,749,33,44,34,226)>1290 ||
       wl_ink(*small_y,800,310,36,180,31,121)<130 ||
       wl_ink(*small_y,800,14,34,48,32,165)<15)return;
    study_normalize(f,135,1167);
    study_normalize(f,1216,1217);
    wl_scan(pg,*small_y,800,*small_u,400,800,1280);
    for(int i=0;i<pg->n;i++){
        struct wl_row *r=&pg->rows[i];
        r->y0=study_px(r->y0);r->y1=study_px(r->y1);r->bgx=study_px(r->bgx);
        r->word.in=study_box(r->word.in);r->word.out=study_box(r->word.out);
        r->detail.in=study_box(r->detail.in);r->detail.out=study_box(r->detail.out);
    }
    pg->hd=true;
}
#endif
