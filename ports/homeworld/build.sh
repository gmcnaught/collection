#!/bin/bash
# build.sh - Homeworld (Relic, 1999) through Gardens of Kadesh, the HomeworldSDL fork, for the MiSTer,
# drawing with the Pinedra GPU through the ports' runtime. Builds in the pinedra-arm docker image (the
# build container), on the build server, after the runtime has been built in the same WORKDIR:
#
#     ports/homeworld/build.sh WORKDIR
#
# The engine is Gardens of Kadesh at commit 0b843e9a (2026-11-26), from gitlab.com, under Relic's
# source licence (REULA, non-commercial) with MIT on top for contributed code. It builds with meson, which
# the container has not: meson's source release and ninja, built from its source in the container, both
# pinned by SHA-256 and kept in WORKDIR. Without X11. The cutscenes (the CD's Bink videos) play through
# FFmpeg 7.1.1, built here from its source release (pinned by SHA-256) as shared libraries under the LGPL
# 2.1 or later, with only Bink's demuxer and decoders, the file protocol and libswscale; they go into the
# package's lib/ (run.sh puts it first on the library path), where a player can replace them. The
# patches, one concern each:
#   gl14-mipmaps     mipmaps with GL 1.4's GL_GENERATE_MIPMAP (the driver has no glGenerateMipmap)
#   x11-optional     X11 an option (off here), its lock-key events only on an X11 window
#   kas2c-cross      the mission-script compiler, a tool of the build machine, takes only SDL's headers
#   particles-fbo    effects' alternate textures read back through an FBO (no glGetTexImage in the driver)
#   pinedra-modes    640 x 480, 800 x 600 and 1024 x 768 in the video menu on the "pinedra" SDL driver
#   perf-log         HW_PERF_LOG=N: frame rate, frame times and the fleet's size in the log every N s
#   stream-sleep     the speech and music stream thread sleeps 5 ms a pass (it spun: a fifth of a core)
#   gamepad          an SDL game controller as the cursor, camera, clicks and hotkeys (HW_PAD=0 off)
#   ship-arrays      ships drawn as vertex arrays, one glDrawArrays a material run (was 5 calls a vertex)
#   loading-screen   the loading screen drawn whole every frame (it went black in places otherwise)
#   widescreen       848 x 480 and 960 x 540 (16:9) and 960 x 600 (16:10) as well, /848x480 /960x540 /960x600
#   sim-timer        the world update's time in the HW_PERF_LOG line ("sim X ms/s")
#   settings-path    Homeworld.cfg read from /settingspath, where it is written (it was read from $HOME,
#                    so the options went back to the defaults at every start)
# homeworld-music.c: the game's music for Pinedra Collection's Music Player, the engine's own decoder
# (fquant.c, fqcodec.c, dct.c, mixfft.c) on the streams of HW_Music.wxd.
#
# Out: WORKDIR/homeworld-mister/ with run.sh, VERSION, homeworld, homeworld-music, lib/ (FFmpeg's four libraries under
# their sonames), the upstream's licence files and FFmpeg's (its LGPL text and how it was built). The game
# data (Homeworld.big, HW_Comp.vce, HW_Music.wxd: the English game, the Homeworld Remastered Collection's
# classic one or a CD version at 1.05 with its Update.big; Movies/, the Bink videos, for the cutscenes) go
# into its data folder on the device.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
[ -f "$W/runtime/lib/libGL.so.1" ] || { echo "no runtime in $W: the top-level build.sh puts it there (./build.sh WORKDIR TITLE)"; exit 1; }

GOK_PIN=0b843e9a64b59d294063b809e218948ebd71cb66
MESON=meson-1.11.2 MESON_SHA256=698feae069cef3ecd4d7aaf281d7df359bdfcf555a9a1564383d3b913fa8a736
NINJA=ninja-1.12.1 NINJA_SHA256=821bdff48a3f683bc4bb3b6f0b5fe7b2d647cf65d52aeb63328c91a6c6df285a
FFMPEG=ffmpeg-7.1.1 FFMPEG_SHA256=733984395e0dbbe5c046abda2dc49a5544e7e0e1e2366bba849222ae9e3a03b1
FFMPEG_CONFIG="--prefix=/w/homeworld-ffmpeg --enable-cross-compile --cross-prefix=arm-linux-gnueabihf-
    --arch=arm --cpu=cortex-a9 --target-os=linux --extra-cflags=-mfpu=neon --extra-cflags=-mfloat-abi=hard
    --enable-shared --disable-static --disable-programs --disable-doc --disable-debug --disable-everything
    --disable-avdevice --disable-avfilter --disable-swresample --disable-network --disable-autodetect
    --enable-demuxer=bink --enable-decoder=bink,binkaudio_rdft,binkaudio_dct --enable-protocol=file
    --enable-swscale"
FFMPEG_CONFIG=$(echo $FFMPEG_CONFIG)     # one line, for the container's script
PATCHES="gl14-mipmaps x11-optional kas2c-cross particles-fbo pinedra-modes perf-log stream-sleep gamepad
         ship-arrays loading-screen widescreen
         sim-timer settings-path"

# the build tools, their sources checked
get() {     # get FILE URL SHA256
    if [ ! -f "$W/$1" ]; then
        curl -fsSL -m 600 -o "$W/$1.part" "$2"
        mv "$W/$1.part" "$W/$1"
    fi
    echo "$3  $W/$1" | sha256sum -c --quiet || { echo "build.sh: $1 is not the file the recipe pins"; exit 1; }
}
get "$MESON.tar.gz" "https://github.com/mesonbuild/meson/releases/download/${MESON#meson-}/$MESON.tar.gz" "$MESON_SHA256"
get "$NINJA.tar.gz" "https://github.com/ninja-build/ninja/archive/refs/tags/v${NINJA#ninja-}.tar.gz" "$NINJA_SHA256"
get "$FFMPEG.tar.xz" "https://ffmpeg.org/releases/$FFMPEG.tar.xz" "$FFMPEG_SHA256"
[ -d "$W/$MESON" ] || tar xzf "$W/$MESON.tar.gz" -C "$W"
[ -d "$W/$FFMPEG" ] || tar xJf "$W/$FFMPEG.tar.xz" -C "$W"
[ -d "$W/$NINJA" ] || tar xzf "$W/$NINJA.tar.gz" -C "$W"

# the engine at its pinned commit, with the patches
if [ ! -d "$W/gardens-of-kadesh" ]; then
    git -c http.lowSpeedLimit=1000 -c http.lowSpeedTime=60 clone -q --filter=blob:none \
        https://gitlab.com/gardens-of-kadesh/gardens-of-kadesh.git "$W/gardens-of-kadesh"
fi
(cd "$W/gardens-of-kadesh" && git checkout -q -- . && git clean -qfd && git checkout -q "$GOK_PIN" &&
    for p in $PATCHES; do git apply "$HERE/homeworld-$p.patch"; done)

# meson's view of the runtime: its SDL2's pkg-config file, and one for its libGL (the bundle has none)
mkdir -p "$W/homeworld-pkgconfig"
cat > "$W/homeworld-pkgconfig/gl.pc" << 'EOF'
prefix=/w/runtime
libdir=${prefix}/lib
includedir=${prefix}/include

Name: gl
Description: the Pinedra driver's OpenGL (the runtime's libGL.so.1)
Version: 1.4
Libs: -L${libdir} -lGL
Cflags: -I${includedir}
EOF

docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$W:/w" -v "$HERE:/recipe:ro" -w /w pinedra-arm bash -e -c "
[ -x /w/$NINJA/ninja ] || (cd /w/$NINJA && python3 configure.py --bootstrap > /dev/null)
export PATH=/w/$NINJA:\$PATH
if [ \"\$(cat /w/homeworld-ffmpeg/.config 2> /dev/null)\" != \"$FFMPEG $FFMPEG_CONFIG\" ]; then
    rm -rf /w/homeworld-ffmpeg
    (cd /w/$FFMPEG && make distclean > /dev/null 2>&1 || true
     ./configure $FFMPEG_CONFIG > /w/homeworld-ffmpeg-configure.log
     make -j\$(nproc) > /w/homeworld-ffmpeg-make.log 2>&1 && make install > /dev/null)
    echo \"$FFMPEG $FFMPEG_CONFIG\" > /w/homeworld-ffmpeg/.config
fi
# a new build folder when the cross file changed (a reconfigure keeps the options it had)
if [ \"\$(cat /w/homeworld-build/.armhf.ini 2> /dev/null)\" != \"\$(sha256sum < /recipe/armhf.ini)\" ]; then
    rm -rf /w/homeworld-build
    python3 /w/$MESON/meson.py setup --cross-file /recipe/armhf.ini /w/homeworld-build /w/gardens-of-kadesh
    sha256sum < /recipe/armhf.ini > /w/homeworld-build/.armhf.ini
fi
python3 /w/$MESON/meson.py compile -C /w/homeworld-build homeworld
arm-linux-gnueabihf-strip -o /w/homeworld-build/homeworld.stripped /w/homeworld-build/homeworld
# the game's music for Pinedra Collection's Music Player: the engine's decoder on the game's music file
arm-linux-gnueabihf-gcc -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -D_FILE_OFFSET_BITS=64 -Wall \\
    -I/w/gardens-of-kadesh/src/SDL -I/w/gardens-of-kadesh/src/Game -I/w/runtime/sdl2/include \\
    -o /w/homeworld-build/homeworld-music /recipe/homeworld-music.c /w/gardens-of-kadesh/src/SDL/fquant.c \\
    /w/gardens-of-kadesh/src/SDL/fqcodec.c /w/gardens-of-kadesh/src/SDL/dct.c /w/gardens-of-kadesh/src/SDL/mixfft.c -lm
arm-linux-gnueabihf-strip /w/homeworld-build/homeworld-music
"

rm -rf "$W/homeworld-mister" && mkdir -p "$W/homeworld-mister"
cp "$W/homeworld-build/homeworld.stripped" "$W/homeworld-mister/homeworld"
cp "$W/homeworld-build/homeworld-music" "$W/homeworld-mister/homeworld-music"
cp "$HERE/run.sh" "$HERE/VERSION" "$W/homeworld-mister/"
cp "$W/gardens-of-kadesh/COPYING.REULA" "$W/gardens-of-kadesh/COPYING.MIT" \
    "$W/gardens-of-kadesh/THIRD_PARTY_NOTICES.md" "$W/homeworld-mister/"
# FFmpeg: the libraries as files under their sonames (FAT has no links), its licence, how it was built
mkdir -p "$W/homeworld-mister/lib"
for l in libavcodec.so.61 libavformat.so.61 libavutil.so.59 libswscale.so.8; do
    cp "$(readlink -f "$W/homeworld-ffmpeg/lib/$l")" "$W/homeworld-mister/lib/$l"
done
cp "$W/$FFMPEG/COPYING.LGPLv2.1" "$W/homeworld-mister/lib/FFMPEG-COPYING.LGPLv2.1"
{ echo "FFmpeg ${FFMPEG#ffmpeg-}, from https://ffmpeg.org/releases/$FFMPEG.tar.xz (SHA-256 $FFMPEG_SHA256),"
  echo "LGPL 2.1 or later, built for the MiSTer by Pinedra Collection's ports/homeworld/build.sh with:"
  echo "./configure $FFMPEG_CONFIG" | tr -s ' \n' ' '; echo; } > "$W/homeworld-mister/lib/FFMPEG-BUILD.txt"
ls -la "$W/homeworld-mister"
