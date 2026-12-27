#!/bin/bash
# build.sh - Neverball 1.6.0 (Robert Kooima's and the Neverball team's tilt-the-floor ball game, GPL 2) for
# the MiSTer, on Pinedra GPU's core with the OpenGL ES 2 profile: the game's own OpenGL ES 1.1 build
# (Mesa's ES 1.1 over the profile's driver), in the pinedra-arm docker image, after the runtime has been
# built in the same WORKDIR:
#
#     ports/neverball/build.sh WORKDIR
#
# The upstream at the release's commit with es1-context.patch (the build for OpenGL ES 1.1 asks SDL for an ES 1.1
# context; without it SDL makes a desktop OpenGL one, where the ES calls glOrthof and glClipPlanef do nothing:
# no menus, reflections not cut at the floor) and dpad.patch (the game reads a gamepad's sticks and buttons and
# no D-pad: here it is the left stick, all the way); built with -DGL_GENERATE_MIPMAP_SGIS=GL_GENERATE_MIPMAP
# (the game asks for mipmaps only when that name is defined, which ES 1.1's headers do not do; without
# them a level's picture takes a quarter longer on the ES2 core). SDL2_ttf, FreeType and libjpeg are
# linked in (the MiSTer has none of them); libvorbisfile and libpng16 come from the MiSTer, SDL2 from Pinedra's
# runtime (pinedra/lib), OpenGL ES 1.1 from the core's folder (pinedra/es2core/lib). The levels (.sol) are compiled from the maps by the game's
# own mapc, built for the build machine.
# Out: WORKDIR/neverball-mister/ with run.sh, VERSION, neverball, the licences and data/: the game's
# data whole (GPL 2 and the free licences of its pieces: the upstream's LICENSE.md and doc/legal/), less the
# maps' sources and Neverputt's courses.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
[ -f "$W/runtime/lib/libSDL2-2.0.so.0" ] || { echo "no runtime in $W: the top-level build.sh puts it there (./build.sh WORKDIR TITLE)"; exit 1; }
REV=16945b8abe77fdaf0d3b6728f7cd25819bb0a707       # tag neverball-1.6.0

if [ "$(git -C "$W/neverball-src" rev-parse HEAD 2> /dev/null)" != $REV ]; then
    rm -rf "$W/neverball-src"
    git init -q "$W/neverball-src"
    git -C "$W/neverball-src" fetch -q --depth=1 https://github.com/Neverball/neverball.git $REV
    git -C "$W/neverball-src" checkout -q FETCH_HEAD
fi
rm -rf "$W/neverball-build" "$W/neverball-mister"
mkdir -p "$W/neverball-build"
git -C "$W/neverball-src" archive HEAD | tar -x -C "$W/neverball-build"
patch -s -d "$W/neverball-build" -p1 < "$HERE/es1-context.patch"
patch -s -d "$W/neverball-build" -p1 < "$HERE/dpad.patch"

docker run --rm -e UID_GID="$(id -u):$(id -g)" -v "$W:/w" -v "$HERE:/port:ro" -w /w pinedra-arm bash -e -c '
apt-get -o Acquire::Check-Valid-Until=false update -qq > /dev/null 2>&1
apt-get install -y -qq --no-install-recommends libsdl2-ttf-dev:armhf libjpeg62-turbo-dev:armhf \
    libjpeg62-turbo-dev libpng-dev > /tmp/apt.log 2>&1 || { tail -20 /tmp/apt.log; exit 1; }
L=/usr/lib/arm-linux-gnueabihf
cd /w/neverball-build
# mapc for the build machine, then the levels
make -j"$(nproc)" mapc BUILD=release ENABLE_NLS=0 ENABLE_FS=stdio CFLAGS="-O2 -std=gnu99 -fcommon -w" SDL_CPPFLAGS="-I/w/runtime/sdl2/include/SDL2" \
    PNG_CPPFLAGS= PNG_LIBS=-lpng16 > /tmp/mapc.log 2>&1 || { tail -30 /tmp/mapc.log; exit 1; }
make -j"$(nproc)" sols BUILD=release ENABLE_NLS=0 ENABLE_FS=stdio > /tmp/sols.log 2>&1 || { tail -30 /tmp/sols.log; exit 1; }
make clean-src > /dev/null
find . -name "*.o" -o -name "*.d" | xargs rm -f
# the game
ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
make -j"$(nproc)" neverball BUILD=release CC=arm-linux-gnueabihf-gcc ENABLE_NLS=0 ENABLE_FS=stdio \
    CFLAGS="-O2 -std=gnu99 -fcommon -w $ARCH -DGL_GENERATE_MIPMAP_SGIS=GL_GENERATE_MIPMAP -DglPointParameterf_=glPointParameterf" \
    SDL_CPPFLAGS="-I/port/include -I/w/runtime/sdl2/include/SDL2 -idirafter /usr/include/SDL2 -D_REENTRANT" PNG_CPPFLAGS="-I/usr/include/libpng16" \
    SDL_LIBS="-L/w/runtime/lib -lSDL2" PNG_LIBS="-lpng16 -lz" OGL_LIBS="-lGLESv1_CM" \
    TTF_LIBS="$L/libSDL2_ttf.a $L/libfreetype.a $L/libbrotlidec.a $L/libbrotlicommon.a $L/libpng16.a $L/libz.a" \
    BASE_LIBS="$L/libjpeg.a -lpng16 -lm" > /tmp/ball.log 2>&1 || { grep -E -B2 -A3 "error|undefined" /tmp/ball.log | head -40; exit 1; }
arm-linux-gnueabihf-strip neverball
mkdir -p /w/neverball-mister
cp neverball /w/neverball-mister/
# the data: less the maps sources, Neverputt'"'"'s courses (holes-*.txt and their maps), the editors'"'"' files
cp -r data /w/neverball-mister/data
cd /w/neverball-mister/data
find . -name "*.map" -delete
rm -rf map-putt map-easyputt map-ckk map-paxed map-paxed2 map-paxed3 map-slippi map-vidski holes-*.txt courses.txt
find . -type d -empty -delete
cd /w/neverball-build
cp LICENSE.md /w/neverball-mister/LICENSE-Neverball.md
cp -r doc/legal /w/neverball-mister/licenses-Neverball
cp doc/authors.txt /w/neverball-mister/AUTHORS-Neverball.txt
cp /usr/share/doc/libsdl2-ttf-2.0-0/copyright /w/neverball-mister/LICENSE-SDL2_ttf.txt
cp /usr/share/doc/libfreetype6/copyright /w/neverball-mister/LICENSE-FreeType.txt
cp /usr/share/doc/libjpeg62-turbo/copyright /w/neverball-mister/LICENSE-libjpeg-turbo.txt
chown -R "$UID_GID" /w/neverball-build /w/neverball-mister
'
cp "$HERE/run.sh" "$HERE/VERSION" "$W/neverball-mister/"
chmod +x "$W/neverball-mister/run.sh"
du -sh "$W/neverball-mister"
