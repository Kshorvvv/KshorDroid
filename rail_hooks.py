# Build time additions to scrcpy's UI. Local to the study display only.
def patch(code):
    def edit(a,b):
        nonlocal code
        assert code.count(a)==1,a
        code=code.replace(a,b)
    edit('#define DISPLAY_MARGINS 96','''#define DISPLAY_MARGINS 96
#define STUDY_ACTION (SDL_EVENT_USER+98)
#include "study_geometry.h"
extern void study_rail_place(int width);
static int study_dynamic_rail=STUDY_RAIL;
extern void study_fit(SDL_Window *,int,int,int);
extern void study_detach(void);
extern void study_rail_orientation(bool);
static Uint64 requested;
static bool changing;
static bool pending_fit;
static void study_action(struct sc_screen *screen,int key) {
    if (!screen->window_shown || screen->disconnected) return;
    if (key==0) { // save in Android Screenshots via the system key
        if (!screen->controller || screen->paused) return;
        for(int i=0;i<2;i++){
            struct sc_control_msg msg = {.type=SC_CONTROL_MSG_TYPE_INJECT_KEYCODE};
            msg.inject_keycode.keycode=AKEYCODE_SYSRQ;
            msg.inject_keycode.action=i ? AKEY_EVENT_ACTION_UP : AKEY_EVENT_ACTION_DOWN;
            if (!sc_controller_push_msg(screen->controller,&msg)) break;
        }
        return;
    }
    if (key==SDLK_R) {
        Uint64 now=SDL_GetTicks();
        if (!screen->controller || screen->paused || !screen->frame_size.width ||
            (requested && now-requested<1200)) return;
        requested=now;
        LOGI("Study request lock %d",screen->frame_size.width>screen->frame_size.height ? 1 : 0);
        fflush(stdout);
        return;
    }
    for(int i=0;i<2;i++){
        SDL_Event e={0};
        e.type=i ? SDL_EVENT_KEY_UP : SDL_EVENT_KEY_DOWN;
        e.key.down=!i; e.key.key=key; e.key.mod=SDL_KMOD_LALT;
        sc_input_manager_handle_event(&screen->im,&e);
    }
}
static void study_layout(struct sc_screen *s,struct sc_size size,bool first) {
    if (changing) return;
    if(!first && (SDL_GetWindowFlags(s->window)&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_MINIMIZED))) {
        study_rail_orientation(size.width<size.height);
        pending_fit=true;
        return;
    }
    pending_fit=false;
    changing=true;
    study_fit(s->window,size.width,size.height,first);
    changing=false;
}''')
    edit('    compute_content_rect(window_size, screen->content_size,','''    int fw=screen->content_size.width,fh=screen->content_size.height;
    int rail=study_rail_width(window_size.width,window_size.height,fw,fh);
    study_dynamic_rail=rail;
    study_rail_place(rail);
    window_size.width=window_size.width>rail ? window_size.width-rail : 1;
    if(!screen->is_icon_active && fw>fh && fh>0 && window_size.height>0 &&
       screen->render_fit==SC_RENDER_FIT_LETTERBOX &&
       window_size.width==(int)(((long long)window_size.height*fw+fh/2)/fh)){
        screen->rect=(SDL_FRect){0,0,window_size.width,window_size.height};
        return;
    }
    compute_content_rect(window_size, screen->content_size,''')
    edit('    if (!screen->window_shown) {\n        return;\n    }\n\n    if (event->type', '    if (!screen->window_shown || changing) {\n        return;\n    }\n\n    if (event->type')
    a=code.index('    int x = screen->req.x')
    b=code.index('    if (screen->req.fullscreen)',a)
    code=code[:a]+'''    study_layout(screen,screen->content_size,true);
'''+code[b:]
    edit('    set_content_size(screen, new_content_size, can_resize);','''    // A portrait window near the screen height may be reported as
        // zoomed by Cocoa. Always size it on a device orientation change.
        screen->content_size=new_content_size;
        screen->resize_pending=false;
        study_layout(screen,new_content_size,false);
        guard.width=0; guard.run=0;''')
    edit('    sc_screen_render(screen, false);\n    return true;', '''    sc_screen_render(screen, false);
    if (requested && guard_had_change) {
        struct sc_size size=sc_sdl_get_window_size(screen->window);
        LOGI("Study turn %dx%d after %llu ms viewport=%dx%d window=%dx%d",
             frame->width,frame->height,(unsigned long long)(SDL_GetTicks()-requested),
             (int)screen->rect.w,(int)screen->rect.h,size.width,size.height);
        fflush(stdout); requested=0;
    }
    return true;''')
    edit('        // frame dimension changed','        guard_had_change=true;\n        // frame dimension changed')
    edit('    struct sc_size new_frame_size = {frame->width, frame->height};','    bool guard_had_change=false;\n    struct sc_size new_frame_size = {frame->width, frame->height};')
    edit('    guard_report();\n#ifndef NDEBUG','    study_detach();\n    guard_report();\n#ifndef NDEBUG')
    edit('        case SDL_EVENT_DROP_FILE: return;', '''        case SDL_EVENT_DROP_FILE: return;
        case STUDY_ACTION: study_action(screen,event->user.code); return;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if(event->key.key==SDLK_R && (event->key.mod & (SDL_KMOD_LALT|SDL_KMOD_LGUI))
                    && !(event->key.mod & (SDL_KMOD_CTRL|SDL_KMOD_SHIFT))) {
                if(event->key.down && !event->key.repeat) study_action(screen,SDLK_R);
                return;
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if(screen->window_shown && event->button.x>=sc_sdl_get_window_size(screen->window).width-study_dynamic_rail
                   && (event->button.down || !screen->im.mouse_buttons_state)) return;
            break;''')
    edit('            LOGI("Study window restored"); fflush(stdout);','''            LOGI("Study window restored"); fflush(stdout);
            if (pending_fit) study_layout(screen,screen->content_size,false);''')
    edit('            LOGD("Switched to windowed mode");','''            LOGD("Switched to windowed mode");
            if (pending_fit) study_layout(screen,screen->content_size,false);''')
    a=code.index('    assert(screen->video);',code.index('sc_screen_resize_to_fit(struct'))
    b=code.index('static void\nsc_screen_interrupt_disconnect',a) if 'static void\nsc_screen_interrupt_disconnect' in code[a:] else code.index('\n}',code.index('sc_screen_resize_to_pixel_perfect(struct',a))+2
    b=code.index('\n}',code.index('sc_screen_resize_to_pixel_perfect(struct',a))+2
    code=code[:a]+'''    if (screen->window_shown) {
        study_layout(screen,screen->content_size,false);
        sc_screen_render(screen,true);
    }
}

void
sc_screen_resize_to_pixel_perfect(struct sc_screen *screen) {
    if (!is_windowed(screen)) return;
    struct sc_size size=screen->content_size;
    size.width+=STUDY_RAIL;
    set_aspect_ratio(screen,size);
    sc_sdl_set_window_size(screen->window,size);
}'''+code[b:]
    return code
