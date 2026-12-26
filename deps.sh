#!/bin/bash
set -eu
export PATH="$HOME/.local/bin:$PWD/py/bin:$PATH"
P="$PWD/prefix"
mkdir -p "$P"
curl --retry 1 -fsSL --max-time 300 https://codeload.github.com/Genymobile/scrcpy/tar.gz/refs/tags/v5.0 -o src.tgz
echo "a431f6ed9e63629938464bbfe92b022d6dddf09d7e1d52758b3fc5b52d4c4b03  src.tgz" | shasum -a 256 -c -
tar xf src.tgz
curl --retry 1 --max-time 600 -fsSL 'https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-3.4.18' -o sdl.tgz
echo "c4b08b950bd29d83caae0ab8d884298d27046a9d30700fb42841c50992665c90  sdl.tgz" | shasum -a 256 -c -
curl --retry 1 -fsSL --max-time 600 'https://ffmpeg.org/releases/ffmpeg-9.0.2.tar.xz' -o ff.txz
echo "8c3850283eb25fa026482078a04051e0be17347b09ef81a0849bec15a96e002e  ff.txz" | shasum -a 256 -c -
uv venv py --python "$(which python3)"
uv pip install --python py/bin/python ninja==1.13.2
tar xf sdl.tgz
tar xf ff.txz
cmake -S SDL-release-3.4.18 -B sdl -G Ninja -DCMAKE_INSTALL_PREFIX="$P" -DCMAKE_BUILD_TYPE=Release -DSDL_TESTS=OFF -DSDL_TEST_LIBRARY=OFF -DBUILD_SHARED_LIBS=OFF >cmake.log 2>&1
cmake --build sdl -j3 >sdl.log 2>&1
cmake --install sdl >>sdl.log 2>&1
cd ffmpeg-9.0.2
./configure --prefix="$P" --disable-programs --disable-debug --disable-doc --disable-swscale --disable-avdevice --disable-avfilter --disable-network --disable-everything --disable-vulkan --disable-vdpau --enable-swresample --enable-decoder=h264,pcm_s16le,opus,aac,png --enable-parser=h264,png --enable-protocol=file --enable-demuxer=image2,h264 --enable-zlib --enable-muxer=matroska,mp4,wav --disable-vaapi --disable-videotoolbox >../configure.log 2>&1
make -j3 >../make.log 2>&1
make install >>../make.log 2>&1
