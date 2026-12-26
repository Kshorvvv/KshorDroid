#include "util/sdl.h"
#define sc_sdl_render_present(x) SDL_FlushRenderer(x)
#include "screen.c"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

static void check_size(int ww,int wh,int ax,int ay) {
    struct sc_screen st={0};
    st.window=SDL_CreateWindow("Offline geometry",ww,wh,SDL_WINDOW_HIDDEN|SDL_WINDOW_HIGH_PIXEL_DENSITY);
    assert(st.window);
    st.renderer=SDL_CreateRenderer(st.window,"metal");assert(st.renderer);
    st.window_shown=true;st.video=true;st.render_fit=SC_RENDER_FIT_LETTERBOX;
    st.frame_size=st.content_size=(struct sc_size){ax,ay};
    assert(sc_texture_init(&st.tex,st.renderer,false,SC_HWDEC_MODE_DISABLED));
    AVFrame *f=st.frame=av_frame_alloc();assert(f);
    f->width=ax;f->height=ay;f->format=AV_PIX_FMT_YUV420P;f->colorspace=AVCOL_SPC_BT470BG;f->color_range=AVCOL_RANGE_MPEG;
    assert(!av_frame_get_buffer(f,64));
    for(int i=0;i<3;i++)for(int j=0;j<(ay>>!!i);j++)
        memset(f->data[i]+j*f->linesize[i],i?128:203,ax>>!!i);
    SDL_SyncWindow(st.window);
    sc_screen_update_content_rect(&st);
    float scale=SDL_GetWindowPixelDensity(st.window);
    int w=roundf(ww*scale),h=roundf(wh*scale);
    int boundary=roundf((ww-study_dynamic_rail)*scale);
    printf("Window %dx%d @%.1f content %.1f,%.1f %.1fx%.1f rail %d:\n",ww,wh,scale,st.rect.x,st.rect.y,st.rect.w,st.rect.h,study_dynamic_rail);
    assert(st.rect.x==0&&st.rect.y==0&&st.rect.w==ww-study_dynamic_rail&&st.rect.h==wh);
    assert(fabs(st.rect.w-st.rect.h*(double)ax/ay)<=.501);
    if(ax<ay)assert(study_dynamic_rail==56);
    SDL_Texture *target=SDL_CreateTexture(st.renderer,SDL_PIXELFORMAT_BGRA8888,SDL_TEXTUREACCESS_TARGET,w,h);
    assert(target && SDL_SetRenderTarget(st.renderer,target));
    assert(sc_screen_apply_frame(&st,true));
    SDL_Surface *u=SDL_RenderReadPixels(st.renderer,NULL);assert(u);
    SDL_Surface *a=SDL_ConvertSurface(u,SDL_PIXELFORMAT_RGB24);assert(a);
    for(int j=0;j<h;j++){
        uint8_t *row=(uint8_t *)a->pixels+j*a->pitch;
        assert(row[0]>180 && row[3*(boundary-1)]>180 && row[3*boundary]<80);
    }
    for(int x=0;x<=st.rect.w;x+=17){
        struct sc_point p=sc_screen_convert_window_to_frame_coords(&st,x,wh/2);
        assert(fabsf(p.x-roundf(ax*x/st.rect.w))<=1&&abs(p.y-ay/2)<=2);
    }
    puts("Metal left/right gutters zero; input and rail boundary OK");
    SDL_DestroySurface(u);SDL_DestroySurface(a);av_frame_free(&f);sc_texture_destroy(&st.tex);
    SDL_SetRenderTarget(st.renderer,NULL);SDL_DestroyTexture(target);SDL_DestroyRenderer(st.renderer);SDL_DestroyWindow(st.window);
}
int main(){
    setbuf(stdout,NULL);SDL_SetHint(SDL_HINT_RENDER_DRIVER,"metal");
    assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS));
    check_size(1361,807,1792,1120);
    check_size(1080,640,1792,1120);
    check_size(879,521,1792,1120);
    check_size(1323,784,1792,1120);
    check_size(546,784,1120,1792);
    SDL_Quit();
    return 0;
}
