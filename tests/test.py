import sys
from pathlib import Path as P
import subprocess as sp, re,shlex,os
test='v9'
if True:
 base=P('build');dest=base/'client';p=base/'prefix'
 sdl=shlex.split(re.search('^Libs: (.*)$',(p/'lib/pkgconfig/sdl3.pc').read_text(),re.M)[1])[1:]
 objs=[str(o) for o in dest.glob('*.o') if o.name not in ('src_screen.c.o','src_main.c.o')]
 sp.run(['clang','-std=gnu11','-DNDEBUG','-O1','-fsanitize=address,undefined','-I.','-Ibuild/scrcpy-5.0/app/src','-Ibuild/client','-Ibuild/prefix/include','tests/test.c','-o','build/test-'+test,*objs,'-L'+str(p/'lib'),'-lavformat','-lavcodec','-lswresample','-lavutil','-lm','-lz','-liconv','-lpthread','-framework','CoreFoundation',*sdl],check=True)
files=[]
sp.run(['build/test-'+test,*map(str, files)],check=True)
