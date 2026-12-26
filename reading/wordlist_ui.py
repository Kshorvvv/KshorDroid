"""v9: native quiz font plus optional fixed-window reading overlay."""
def patch(code):
    def edit(a,b):
        nonlocal code
        assert code.count(a)==1,a
        code=code.replace(a,b)
    edit('#include "study_guard.h"', '#include "study_guard.h"\n#include "reading/fixed.h"')
    edit('    bool ok = sc_texture_update(&screen->tex, frame);','''    bool ok = sc_texture_update(&screen->tex, frame);
    if (ok) rf_observe(screen,frame);''')
    edit('    if (key==0) { // save', '''    if (key==SDLK_L || key==SDLK_D || (key>=-190 && key<=-100)) {
        study_set_extra(key==SDLK_L ? 0 : (key==SDLK_D ? -1 : -key));
        rf_observe(screen,screen->frame);
        sc_screen_render(screen,false);
        return;
    }
    if (key==0) { // save''')
    edit('if(event->key.key==SDLK_R && (event->key.mod', '''if((event->key.key==SDLK_R || ((event->key.key==SDLK_L ||
                 event->key.key==SDLK_D) && (event->key.mod & SDL_KMOD_LALT))) && (event->key.mod''')
    edit('study_action(screen,SDLK_R);','study_action(screen,event->key.key);')
    edit('    struct sc_point result;\n    switch (orientation)', '''    if (rf.mode && rf_usable(screen) && w==RF_W && h==RF_H) rf_map(&x,&y);
    struct sc_point result;
    switch (orientation)''')
    edit('        // frame dimension changed', '        rf=(struct rf_layout){0};\n        // frame dimension changed')
    edit('    screen->orientation = orientation;', '    rf=(struct rf_layout){0};\n    screen->orientation = orientation;')
    edit('        ok = SDL_RenderTexture(renderer, texture, srcrect, &geometry);', '''        if (rf.mode && rf_usable(screen)) {
            ok=rf_render(renderer,texture,geometry);
        } else ok = SDL_RenderTexture(renderer, texture, srcrect, &geometry);''')
    edit('sc_screen_handle_event(struct sc_screen *screen, const SDL_Event *event) {', '''sc_screen_handle_event(struct sc_screen *screen, const SDL_Event *event) {
    if(rf_event(screen,event))return;''')
    edit('    LOGI("Study display ready");', '''    LOGI("Study display v9 fixed viewport reading %d",study_extra());
            LOGI("Study display ready");''')
    return code
