#!/bin/zsh
# Assemble a new ad-hoc signed app. Never replace an installed copy or start an AVD.
set -euo pipefail
cd "${0:A:h:h}"
umask 077
dst=build/KshorDroid.app
if [[ -e "$dst" || -L "$dst" ]]; then
    print -u2 "Move the existing $dst aside before packaging again."
    exit 1
fi
server=build/scrcpy-server-v5.0
if [[ ! -f "$server" ]]; then
    curl --retry 2 --max-time 180 -fsSL https://github.com/Genymobile/scrcpy/releases/download/v5.0/scrcpy-server-v5.0 -o "$server.part"
    mv "$server.part" "$server"
fi
echo "26cbc9ad0aced6c2282455bef4fb43462605c1f8758c74b4ab1dbf818c229daa  $server" | shasum -a 256 -c -
stage=$(mktemp -d "$PWD/build/package.XXXXXX")
contents="$stage/KshorDroid.app/Contents"
res="$contents/Resources"
mkdir -p "$contents/MacOS" "$res"
cp bundle/Info.plist "$contents/"
install -m 755 bundle/launch "$contents/MacOS/launch"
install -m 755 build/client/study-display "$res/study-display"
cp "$server" "$res/scrcpy-server"
cp launcher.py NOTICE LICENSE "$res/"
cp build/scrcpy-5.0/LICENSE "$res/scrcpy-LICENSE.txt"
cp build/SDL-release-3.4.18/LICENSE.txt "$res/SDL-LICENSE.txt"
cp build/ffmpeg-9.0.2/COPYING.LGPLv2.1 "$res/FFmpeg-LGPL.txt"
cp build/scrcpy-5.0/app/data/{disconnected,scrcpy}.png "$res/"
codesign --force --sign - "$res/study-display"
codesign --force --sign - "$stage/KshorDroid.app"
codesign --verify --deep --strict "$stage/KshorDroid.app"
mv -n "$stage/KshorDroid.app" "$dst"
rmdir "$stage"
print "Local package verified at $dst"
