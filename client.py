from pathlib import Path as P
import re,shlex,subprocess as sp,os
here=P.cwd()
d=here/'build'
base=d/'scrcpy-5.0/app'
p=d/'prefix'
dest=d/'client'
dest.mkdir(exist_ok=True)
os.chdir(base)
scr=P('src/screen.c')
orig=dest/'screen.c.orig'
if not orig.exists():orig.write_bytes(scr.read_bytes())
code=orig.read_text().replace('#define DISPLAY_MARGINS 96','''#include "study_guard.h"
static struct guard_state guard;
static void guard_report(void) {
    LOGI("Study display frames=%u candidates=%u blank=%u held=%u neutral=%u longest=%u boxed=%u protected=%u",guard.seen,guard.candidate,guard.blank,guard.held,guard.soft,guard.longest,guard.located,guard.adaptive_hits); fflush(stdout);
}
#define DISPLAY_MARGINS 96''')
code=code.replace('    bool ok = sc_texture_update(&screen->tex, frame);','''    if (frame->format==AV_PIX_FMT_YUV420P) {
        bool hold=guard_frame(&guard,frame->data[0],frame->linesize[0],frame->width,frame->height,SDL_GetTicks());
        if (guard.last_action && av_frame_make_writable(frame)>=0) {
            guard_replace(&guard,frame->data,frame->linesize,frame->width,frame->height);
            ++guard.soft;
        }
        if ((guard.seen%500)==0 || (guard.blank<=5 && (hold || guard.last_action))) guard_report();
        if (hold) return true;
    }
    bool ok = sc_texture_update(&screen->tex, frame);''')
code=code.replace('sc_screen_destroy(struct sc_screen *screen) {','sc_screen_destroy(struct sc_screen *screen) {\n    guard_report();')
code=code.replace('        case SDL_EVENT_WINDOW_RESTORED:', '''        case SDL_EVENT_WINDOW_MINIMIZED:
            LOGI("Study window minimized"); fflush(stdout);
            return;
        case SDL_EVENT_WINDOW_RESTORED:
            LOGI("Study window restored"); fflush(stdout);''')
code=code.replace('        case SC_EVENT_OPEN_WINDOW: {','''        case SDL_EVENT_DROP_FILE: return;
        case SC_EVENT_OPEN_WINDOW: {
            LOGI("Study display ready"); fflush(stdout);''')
from rail_hooks import patch
from reading.wordlist_ui import patch as words_patch
scr.write_text("/* Modified by KshorDroid: study window layout, input, reading and frame guard. */\n" + words_patch(patch(code)))
(dest/'config.h').write_text('''#define HAVE_STRDUP 1
#define HAVE_ASPRINTF 1
#define HAVE_VASPRINTF 1
#define HAVE_NRAND48 1
#define HAVE_JRAND48 1
#define SCRCPY_VERSION "5.0"
#define PREFIX "/usr/local"
#define PORTABLE 1
#define DEFAULT_LOCAL_PORT_RANGE_FIRST 27183
#define DEFAULT_LOCAL_PORT_RANGE_LAST 27199
''')
src=re.findall(r"'(src/[^']+\.c)'",P('meson.build').read_text().split('feature_test_macros =')[0])+['src/sys/unix/file.c','src/sys/unix/process.c']
flags=['clang','-std=gnu11','-O2','-DNDEBUG','-D_DARWIN_C_SOURCE','-D_GNU_SOURCE','-D_POSIX_C_SOURCE=200809L','-D_XOPEN_SOURCE=700','-Isrc','-I'+str(dest),'-I'+str(here),'-I'+str(p/'include')]
rail=dest/'rail.o'
sp.run(['clang','-O2','-fobjc-arc','-I'+str(p/'include'),'-c',str(here/'study_bar.m'),'-o',str(rail)],check=True)
objs=[str(rail)]
for c in src:
    o=dest/(c.replace('/','_')+'.o')
    if not o.exists() or P(c).stat().st_mtime>o.stat().st_mtime:
        sp.run(flags+['-c',c,'-o',str(o)],check=True)
    objs.append(str(o))
sdl=shlex.split(re.search('^Libs: (.*)$',(p/'lib/pkgconfig/sdl3.pc').read_text(),re.M)[1])[1:]
sp.run(['clang','-o',str(dest/'study-display'),*objs,'-L'+str(p/'lib'),'-lavformat','-lavcodec','-lswresample','-lavutil','-lm','-lz','-liconv','-lpthread','-framework','CoreFoundation',*sdl],check=True)
sp.run([str(dest/'study-display'),'--version'],check=True)
