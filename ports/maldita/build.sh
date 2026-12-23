#!/bin/bash
# build.sh - Maldita Castilla (Locomalito's 2012 freeware platformer, a GameMaker game) for the MiSTer, on Pinedra
# GPU's core with the OpenGL ES 2 profile: gmloader-next, the loader that runs the game's Android build on the ARM,
# built at its pinned commit in its own docker image (its Dockerfile.gmloader-build):
#
#     ports/maldita/build.sh WORKDIR
#
# gmloader-next draws with GMLOADER_PRESENT=egl (its pbuffer shown by eglSwapBuffers) and its blitter off, so every
# GL call reaches Mesa. gmloader-gl-dir.patch lets it load Mesa's libraries from the core's folder (ports/es2core),
# which the core's games share. The game's files are not in the package: Pinedra Collection's Get the game takes them
# from the game's MiSTer release (install.c).
# Out: WORKDIR/maldita-mister/ with run.sh, VERSION, gmloader, lib/armeabi-v7a/libstdc++.so (the runner's) and
# gmloader-next's licence.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
REV=c1ea1c1cd85887914e641849559b9f33b1f5318c       # gmloader-next with GMLOADER_PRESENT=egl (pull request #49)
URL=https://github.com/gmcnaught/gmloader-next.git
S=$W/gmloader-next-src

if [ "$(git -C "$S" rev-parse HEAD 2> /dev/null)" != $REV ]; then
    rm -rf "$S"
    git init -q "$S"
    git -C "$S" fetch -q --depth=1 $URL $REV
    git -C "$S" checkout -q FETCH_HEAD
fi
# the submodules at the commit's pins (the blitter's is named by its SSH address: fetched over HTTPS)
git -C "$S" -c url."https://github.com/".insteadOf=git@github.com: submodule update -q --init --depth=1 2> /dev/null \
    || git -C "$S" -c url."https://github.com/".insteadOf=git@github.com: submodule update -q --init
git -C "$S" checkout -q -- gmloader
git -C "$S" apply "$HERE/gmloader-gl-dir.patch"

IMAGE=gmloader-armhf-build:bullseye
docker image inspect $IMAGE > /dev/null 2>&1 || docker build -q -f "$S/Dockerfile.gmloader-build" -t $IMAGE "$S"
docker run --rm -v "$S:/src" -w /src $IMAGE bash -e -c '
make -f Makefile.gmloader ARCH=arm-linux-gnueabihf MISTER_BUILD=1 MISTER_NATIVE_VIDEO=1 \
    "LLVM_INC=/usr/arm-linux-gnueabihf/include /usr/arm-linux-gnueabihf/include/c++/10/arm-linux-gnueabihf" \
    -j"$(nproc)" > /tmp/gm.log 2>&1 || { grep -E -B2 -A3 "error|\*\*\*" /tmp/gm.log | head -40; exit 1; }
arm-linux-gnueabihf-strip -o build/maldita-gmloader build/arm-linux-gnueabihf/gmloader/gmloadernext.armhf'

O=$W/maldita-mister
rm -rf "$O"
mkdir -p "$O/lib/armeabi-v7a"
cp "$S/build/maldita-gmloader" "$O/gmloader"
cp "$S/lib/armeabi-v7a/libstdc++.so" "$O/lib/armeabi-v7a/"
cp "$S/LICENSE.md" "$O/LICENSE-gmloader-next.md"
cp "$HERE/run.sh" "$HERE/VERSION" "$O/"
chmod +x "$O/run.sh" "$O/gmloader"
du -sh "$O"
