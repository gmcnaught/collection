#!/bin/bash
# build.sh - Pinedra Collection (config.c, ui.c, scene.c, install.c, gamecfg.c, art.c, gdrom.c, storage.c, addons.c, music.c, clock.c,
# bgcheck.c, fade.c, padnames.c) for the MiSTer, drawing with the
# Pinedra GPU through the ports' runtime. Builds in the pinedra-arm docker image, on the build
# server, after the runtime in the same WORKDIR:
#
#     ports/config/build.sh WORKDIR
#
# The text: DejaVu Sans (the build server's fonts-dejavu-core, with its copyright file), rasterised
# at the window's size by stb_truetype (nothings/stb, pinned below). The logo: the start animation's
# geometry (assets/branding/splash_mesh.h). The games' pictures (art.c): read from each game's own
# files with stb_image and kept on the card as JPEG with stb_image_write (both nothings/stb, the
# same pin). The music player (music.c) opens the runtime's SDL2_mixer with dlopen when it plays:
# not linked.
# GOG's setup files: innoextract (dscharrer's,
# pinned below: newer than Debian's 1.8, for newer installers), linked statically against Boost,
# liblzma, libbz2 and zlib (the armhf -dev packages, installed into a throwaway container from the
# pinedra-arm image), so it needs only the C library; built once per commit, then kept in WORKDIR.
#
# id's shareware Quake (Get the demo) comes as an LHA archive inside a zip: lha from lhasa (Simon Howard's,
# ISC licence, pinned below), built from its sources without autotools, static like innoextract.
#
# Out: WORKDIR/config-mister/ with run.sh, pinedra-config, innoextract, lha, 7zr, cdrip and fonts/, for the device's
# /media/fat/pinedra/config/.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
[ -f "$W/runtime/lib/libGL.so.1" ] || { echo "no runtime in $W: the top-level build.sh puts it there (./build.sh WORKDIR)"; exit 1; }
STB=d14d46f6b44456eb88beac58cba833a4135d4c89
INNO=6e9e34ed0876014fdb46e684103ef8c3605e382e
LHASA=75ed83559f23e9538e0045c62f53f77ab03d03d6     # v0.6.0
SEVENZIP=d3296e39e1f1f92c7b41c0c3848e65640428d42d  # 26.06
# the text's fonts: the runtime dev bundle's (the releases' own files), else the build machine's
FONTS=$W/runtime/fonts
[ -f "$FONTS/DejaVuSans.ttf" ] || FONTS=/usr/share/fonts/truetype/dejavu
FONTLIC=$FONTS/LICENSE-DejaVu.txt
[ -f "$FONTLIC" ] || FONTLIC=/usr/share/doc/fonts-dejavu-core/copyright

if [ ! -f "$W/stb-$STB/stb_truetype.h" ] || [ ! -f "$W/stb-$STB/stb_image_write.h" ]; then
    rm -rf "$W/stb-src"
    git clone -q https://github.com/nothings/stb.git "$W/stb-src"
    git -C "$W/stb-src" checkout -q "$STB"
    mkdir -p "$W/stb-$STB"
    cp "$W/stb-src/stb_truetype.h" "$W/stb-src/stb_image.h" "$W/stb-src/stb_image_write.h" "$W/stb-$STB/"
    rm -rf "$W/stb-src"
fi

if [ ! -x "$W/innoextract-$INNO/innoextract" ]; then
    [ -d "$W/innoextract-src" ] || git clone -q https://github.com/dscharrer/innoextract.git "$W/innoextract-src"
    git -C "$W/innoextract-src" checkout -q "$INNO"
    docker run --rm -e UID_GID="$(id -u):$(id -g)" -e INNO="$INNO" -v "$W:/w" -w /w pinedra-arm bash -e -c '
apt-get -o Acquire::Check-Valid-Until=false update -qq > /dev/null 2>&1
apt-get install -y -qq --no-install-recommends libboost-iostreams-dev:armhf libboost-filesystem-dev:armhf \
    libboost-date-time-dev:armhf libboost-system-dev:armhf libboost-program-options-dev:armhf \
    liblzma-dev:armhf libbz2-dev:armhf zlib1g-dev:armhf > /tmp/apt.log 2>&1 || { tail -20 /tmp/apt.log; exit 1; }
rm -rf /w/innoextract-build && mkdir /w/innoextract-build && cd /w/innoextract-build
ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
cmake /w/innoextract-src -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=arm \
    -DCMAKE_C_COMPILER=arm-linux-gnueabihf-gcc -DCMAKE_CXX_COMPILER=arm-linux-gnueabihf-g++ \
    -DCMAKE_LIBRARY_ARCHITECTURE=arm-linux-gnueabihf -DUSE_STATIC_LIBS=ON -DUSE_LZMA=ON \
    -DCMAKE_C_FLAGS="$ARCH" -DCMAKE_CXX_FLAGS="$ARCH" > /tmp/cmake.log 2>&1 || { tail -30 /tmp/cmake.log; exit 1; }
make -j32 > /tmp/make.log 2>&1 || { grep -i -B2 -A5 error /tmp/make.log | head -40; exit 1; }
arm-linux-gnueabihf-strip innoextract
mkdir -p /w/innoextract-$INNO
cp innoextract /w/innoextract-$INNO/
cp /w/innoextract-src/LICENSE /w/innoextract-$INNO/LICENSE-innoextract.txt
chown -R "$UID_GID" /w/innoextract-build /w/innoextract-$INNO
'
fi

if [ ! -x "$W/lhasa-$LHASA/lha" ]; then
    [ -d "$W/lhasa-src" ] || git clone -q https://github.com/fragglet/lhasa.git "$W/lhasa-src"
    git -C "$W/lhasa-src" checkout -q "$LHASA"
    mkdir -p "$W/lhasa-$LHASA"
    # configure's answers for the MiSTer's C library, the only ones the sources ask for
    printf '%s\n' '#define HAVE_INTTYPES_H 1' '#define HAVE_STDINT_H 1' '#define HAVE_STDLIB_H 1' \
        '#define HAVE_STRING_H 1' '#define HAVE_SYS_STAT_H 1' '#define HAVE_SYS_TYPES_H 1' '#define HAVE_UNISTD_H 1' \
        '#define PACKAGE_NAME "Lhasa"' '#define PACKAGE_STRING "Lhasa 0.6.0"' '#define PACKAGE_TARNAME "lhasa"' \
        '#define PACKAGE_VERSION "0.6.0"' > "$W/lhasa-$LHASA/config.h"
    docker run --rm -u "$(id -u):$(id -g)" -e LHASA="$LHASA" -v "$W:/w" -w /w/lhasa-src pinedra-arm bash -e -c '
files=()
for f in crc16 ext_header lha_arch_unix lha_arch_win32 lha_decoder lha_endian lha_file_header lha_input_stream \
         lha_basic_reader lha_reader macbinary null_decoder lh1_decoder lh5_decoder lh6_decoder lh7_decoder \
         lhx_decoder lk7_decoder lz5_decoder lzs_decoder pm1_decoder pm2_decoder; do files+=("lib/$f.c"); done
for f in main filter list extract safe; do files+=("src/$f.c"); done
arm-linux-gnueabihf-gcc -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -static -DHAVE_CONFIG_H \
    -I/w/lhasa-$LHASA -I. -Ilib -Ilib/public -o /w/lhasa-$LHASA/lha "${files[@]}"
arm-linux-gnueabihf-strip /w/lhasa-$LHASA/lha
cp COPYING.md /w/lhasa-$LHASA/LICENSE-lhasa.txt
'
fi

# 7-Zip archives in the install folder (install.c, 0.21.0: a Dreamcast disc's image comes so): 7-Zip's
# own 7zr (Igor Pavlov's, github.com/ip7z/7zip, pinned above; LGPL), the 7z format alone (no RAR),
# static as innoextract
if [ ! -x "$W/7zip-$SEVENZIP/7zr" ]; then
    [ -d "$W/7zip-src" ] || git clone -q https://github.com/ip7z/7zip.git "$W/7zip-src"
    git -C "$W/7zip-src" checkout -q "$SEVENZIP"
    mkdir -p "$W/7zip-$SEVENZIP"
    docker run --rm -u "$(id -u):$(id -g)" -e SEVENZIP="$SEVENZIP" -v "$W:/w" -w /w/7zip-src/CPP/7zip/Bundles/Alone7z \
        pinedra-arm bash -e -c '
rm -rf /w/7zr-build
make -s -j32 -f makefile.gcc CC=arm-linux-gnueabihf-gcc CXX=arm-linux-gnueabihf-g++ \
    "CFLAGS_BASE_LIST=-c -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard" LDFLAGS_STATIC_3=-static O=/w/7zr-build \
    > /w/7zr-build.log 2>&1 || { tail -30 /w/7zr-build.log; exit 1; }
arm-linux-gnueabihf-strip -o /w/7zip-$SEVENZIP/7zr /w/7zr-build/7zr
cp /w/7zip-src/DOC/License.txt /w/7zip-$SEVENZIP/LICENSE-7-Zip.txt
'
fi

mkdir -p "$W/config-build"
CV=$(cat "$HERE/VERSION")              # Config's own version (SemVer), on its System page
# the titles not released yet: overlay/ beside this script (the private repository's), unless
# PND_PUBLIC=1 asks for the public build; the public repository has no overlay/
OV=
[ -d "$HERE/overlay" ] && [ "${PND_PUBLIC:-0}" != 1 ] && OV=-DPND_OVERLAY
[ -f "$W/runtime/include/pinedra_area.h" ] || { echo "no $W/runtime/include/pinedra_area.h: the runtime's (its dev bundle's) headers"; exit 1; }
docker run --rm -u "$(id -u):$(id -g)" -v "$W:/w" -v "$REPO:/repo:ro" -w /w pinedra-arm bash -e -c "
arm-linux-gnueabihf-gcc -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -Wall -Wextra -DCONFIG_VERSION=\\\"$CV\\\" $OV \
    -I/w/stb-$STB -I/repo/assets/branding -I/w/runtime/include -I/w/runtime/sdl2/include \
    -o /w/config-build/pinedra-config /repo/ports/config/config.c /repo/ports/config/ui.c /repo/ports/config/scene.c /repo/ports/config/season.c \
    /repo/ports/config/install.c /repo/ports/config/tr1psx.c /repo/ports/config/gamecfg.c /repo/ports/config/art.c /repo/ports/config/gdrom.c /repo/ports/config/storage.c \
    /repo/ports/config/addons.c /repo/ports/config/music.c /repo/ports/config/clock.c /repo/ports/config/bgcheck.c /repo/ports/config/fade.c /repo/ports/config/padnames.c -L/w/runtime/lib -lSDL2 -lGL -lm \
    -lpthread -ldl
arm-linux-gnueabihf-strip /w/config-build/pinedra-config
# cdrip: a CD image's music as Ogg Vorbis (install.c), libvorbis and libogg linked in
L=/usr/lib/arm-linux-gnueabihf
arm-linux-gnueabihf-gcc -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -Wall -Wextra \
    -o /w/config-build/cdrip /repo/ports/config/cdrip.c \$L/libvorbisenc.a \$L/libvorbis.a \$L/libogg.a -lm
arm-linux-gnueabihf-strip /w/config-build/cdrip
cp /usr/share/doc/libvorbis-dev/copyright /w/config-build/LICENSE-libvorbis.txt
cp /usr/share/doc/libogg-dev/copyright /w/config-build/LICENSE-libogg.txt
"

rm -rf "$W/config-mister" && mkdir -p "$W/config-mister/fonts"
cp "$W/config-build/pinedra-config" "$HERE/run.sh" "$W/innoextract-$INNO/innoextract" \
    "$W/innoextract-$INNO/LICENSE-innoextract.txt" "$W/config-build/cdrip" "$W/config-build/LICENSE-libvorbis.txt" \
    "$W/config-build/LICENSE-libogg.txt" "$W/lhasa-$LHASA/lha" "$W/lhasa-$LHASA/LICENSE-lhasa.txt" \
    "$W/7zip-$SEVENZIP/7zr" "$W/7zip-$SEVENZIP/LICENSE-7-Zip.txt" "$W/config-mister/"
cp "$FONTS/DejaVuSans.ttf" "$FONTS/DejaVuSans-Bold.ttf" "$W/config-mister/fonts/"
cp "$FONTLIC" "$W/config-mister/fonts/LICENSE-DejaVu.txt"
ls -la "$W/config-mister" "$W/config-mister/fonts"
