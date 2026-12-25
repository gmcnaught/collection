#!/bin/bash
# build.sh - GLExcess (Paolo Martella's OpenGL demo, 2001; its source of 2003, GPL v2) for the
# MiSTer, drawing with the Pinedra GPU through the ports' runtime: GLUT from glut.c on SDL2, the
# solid shapes from freeglut 2.8.1's freeglut_geometry.c (compiled against glut.c's header and a
# stand-in for freeglut's internals, compat/), GLU from the runtime's libGLU.so.1. Builds in the
# pinedra-arm docker image (the build container), on the build server, after the runtime has been
# built in the same WORKDIR:
#
#     ports/glexcess/build.sh WORKDIR
#
# The demo from glexcess.com with glexcess-pinedra.patch: its steps follow the clock where the
# frame rate falls below 60 (the Linux release takes one step a frame, whatever the rate, so a slow
# scene took minutes longer), the original soundtrack through the runtime's SDL2_mixer where its MP3s
# are there (GLXS_MUSIC: the scenes then follow the tracks), and switches for measurements (GLXS_SCENE,
# GLXS_PERSCENE, GLXS_LAST, GLXS_REALTIME, GLXS_LOG). freeglut 2.8.1 as Debian packages it (the census ran with that one).
# Out: WORKDIR/glexcess-mister/ with run.sh, VERSION and glexcess: the program alone; its textures and
# soundtrack Pinedra Collection's Get the game downloads from glexcess.com into its data folder.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
[ -f "$W/runtime/lib/libGL.so.1" ] || { echo "no runtime in $W: the top-level build.sh puts it there (./build.sh WORKDIR TITLE)"; exit 1; }

fetch() {   # URL FILE SHA256 [URL2: tried when the first does not answer]
    [ -f "$W/$2" ] || curl -fsSL --connect-timeout 20 -m 300 -o "$W/$2" "$1" ||
        { [ -n "${4:-}" ] && curl -fsSL --connect-timeout 20 -m 300 -o "$W/$2" "$4"; }
    echo "$3  $W/$2" | sha256sum -c --quiet
}
# glexcess.com does not always answer: the Internet Archive's copy of the same file then (the sum is the same)
fetch http://www.glexcess.com/files/glexcess.tar.gz glexcess.tar.gz \
    4110e721ca394aa28bc09fe398153bc6a42167d1089d7e910131299bd2da05fa \
    http://web.archive.org/web/20260506110922id_/https://www.glexcess.com/files/glexcess.tar.gz
fetch http://deb.debian.org/debian/pool/main/f/freeglut/freeglut_2.8.1.orig.tar.gz freeglut_2.8.1.orig.tar.gz \
    dde46626a62a1cd9cf48a11951cdd592e7067c345cffe193a149dfd47aef999a
rm -rf "$W/glexcess-src" "$W/freeglut-2.8.1"
mkdir -p "$W/glexcess-src"
tar -xzf "$W/glexcess.tar.gz" -C "$W/glexcess-src"
(cd "$W/glexcess-src" && patch -s -p1 < "$HERE/glexcess-pinedra.patch")
tar -xzf "$W/freeglut_2.8.1.orig.tar.gz" -C "$W" freeglut-2.8.1/src/freeglut_geometry.c freeglut-2.8.1/COPYING

docker run --rm -u "$(id -u):$(id -g)" -v "$W:/w" -v "$REPO:/repo:ro" -w /w/glexcess-src/glexcess pinedra-arm bash -e -c '
ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
INC="-I/repo/ports/glexcess/include -I/w/runtime/sdl2/include"
arm-linux-gnueabihf-gcc -O2 $ARCH $INC -c -o glut.o /repo/ports/glexcess/glut.c
arm-linux-gnueabihf-gcc -O2 -w $ARCH -I/repo/ports/glexcess/compat $INC -c -o geometry.o \
    /w/freeglut-2.8.1/src/freeglut_geometry.c
arm-linux-gnueabihf-g++ -O2 -w $ARCH $INC -o glexcess glxsglut.cpp scene*.cpp Texture.cpp utils.cpp \
    glut.o geometry.o -L/w/runtime/lib -lSDL2_mixer -lSDL2 -lGLU -lGL -lm
arm-linux-gnueabihf-strip glexcess
rm -rf /w/glexcess-mister
mkdir -p /w/glexcess-mister
cp glexcess /w/glexcess-mister/
'
cp "$HERE/run.sh" "$HERE/VERSION" "$W/glexcess-mister/"
ls -la "$W/glexcess-mister"
