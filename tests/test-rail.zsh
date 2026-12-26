set -e
python3 - <<'PY'
from pathlib import Path
import subprocess as sp,shlex,re
libs=shlex.split(re.search('^Libs: (.*)$',Path('build/prefix/lib/pkgconfig/sdl3.pc').read_text(),re.M)[1])[1:]
sp.run(['clang','-fobjc-arc','-O2','-Ibuild/prefix/include','-Lbuild/prefix/lib','-I.','tests/test-rail.m','-o','build/test-rail-size',*libs],check=True)
PY
build/test-rail-size
