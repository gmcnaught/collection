#!/bin/bash
# build.sh - Cursed Castilla (Maldita Castilla EX: Locomalito's and Abylight's 2016 game, a GameMaker game) for the
# MiSTer, on Pinedra GPU's core with the OpenGL ES 2 profile: gmloader-next, the loader that runs GameMaker's Android
# runner on the ARM, built at its pinned commit in its own docker image (its Dockerfile.gmloader-build), as Maldita
# Castilla's (ports/maldita):
#
#     ports/cursedcastilla/build.sh WORKDIR
#
# gmloader-next draws with GMLOADER_PRESENT=egl (its pbuffer shown by eglSwapBuffers) and its blitter off, so every
# GL call reaches Mesa. Two patches: Maldita Castilla's gmloader-gl-dir.patch (Mesa's libraries from the core's
# folder, ports/es2core) and gmloader-sdl-keymap.patch (the gamepad as the game's keyboard, GMLOADER_JOY_KEYMAP, with
# SDL's gamepads).
# The game is sold: none of it is in the package. Two files of PortMaster's port of the game come with it, pinned
# by their SHA-256: GameMaker's Android runner (cursedcastilla.port, a zip with lib/ only: here mygame.apk) and
# patch.xdelta, which makes the runner's game.droid from the Steam version's data.win. xdelta3, which applies it on
# the MiSTer at the first start (run.sh), is built here, static.
# Out: WORKDIR/cursedcastilla-mister/ with run.sh, VERSION, gmloader, mygame.apk, patch.xdelta, xdelta3,
# lib/armeabi-v7a/libstdc++.so (the runner's) and the licences.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
REV=c1ea1c1cd85887914e641849559b9f33b1f5318c       # gmloader-next with GMLOADER_PRESENT=egl (pull request #49)
URL=https://github.com/gmcnaught/gmloader-next.git
S=$W/gmloader-next-src
# PortMaster's port of the game (Ganimoth's), its two files at this commit of PortMaster-New
PM=https://raw.githubusercontent.com/PortsMaster/PortMaster-New/b79eda1d61c1f2b3f3d3904fb2ced4a152b0a7bc/ports/cursedcastilla/cursedcastilla
RUNNER_SHA=65a1f01904f2b1c3cc77ee98ba3f50e7a22be53f107e67cd3abf9188a9fb76bf
PATCH_SHA=daba55226cc154d630322247df49eeb943215f614e10528d770809691e9681dd
# xdelta 3.0.11 (GPL 2), the version Debian has
XD_URL=https://github.com/jmacd/xdelta/archive/refs/tags/v3.0.11.tar.gz
XD_SHA=28278a4d73127f3d2b00bbde179f8ee1f289ccd3f7f2ac7cd837f6580f90a7b7

sha() { if command -v sha256sum > /dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }
# get URL FILE SHA256: downloaded once, checked every time
get() {
    [ -f "$2" ] && [ "$(sha "$2")" = "$3" ] && return 0
    curl -fsSL --retry 3 -o "$2.part" "$1"
    [ "$(sha "$2.part")" = "$3" ] || { echo "build.sh: $1 is not the pinned file"; rm -f "$2.part"; exit 1; }
    mv "$2.part" "$2"
}
D=$W/cursedcastilla-dl
mkdir -p "$D"
get "$PM/cursedcastilla.port" "$D/cursedcastilla.port" $RUNNER_SHA
get "$PM/tools/patch.xdelta" "$D/patch.xdelta" $PATCH_SHA
get "$XD_URL" "$D/xdelta.tar.gz" $XD_SHA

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
git -C "$S" apply "$HERE/../maldita/gmloader-gl-dir.patch"
git -C "$S" apply "$HERE/gmloader-sdl-keymap.patch"

IMAGE=gmloader-armhf-build:bullseye
docker image inspect $IMAGE > /dev/null 2>&1 || docker build -q -f "$S/Dockerfile.gmloader-build" -t $IMAGE "$S"
rm -rf "$S/build/xdelta"
mkdir -p "$S/build/xdelta"
tar -xzf "$D/xdelta.tar.gz" -C "$S/build/xdelta" --strip-components=1
docker run --rm -v "$S:/src" -w /src $IMAGE bash -e -c '
make -f Makefile.gmloader ARCH=arm-linux-gnueabihf MISTER_BUILD=1 MISTER_NATIVE_VIDEO=1 \
    "LLVM_INC=/usr/arm-linux-gnueabihf/include /usr/arm-linux-gnueabihf/include/c++/10/arm-linux-gnueabihf" \
    -j"$(nproc)" > /tmp/gm.log 2>&1 || { grep -E -B2 -A3 "error|\*\*\*" /tmp/gm.log | head -40; exit 1; }
arm-linux-gnueabihf-strip -o build/cursedcastilla-gmloader build/arm-linux-gnueabihf/gmloader/gmloadernext.armhf
# xdelta3: one source file, static, with the LZMA the patch is packed with (liblzma from the image'"'"'s Debian)
(apt-get update -qq && apt-get install -y -qq --no-install-recommends liblzma-dev:armhf) > /tmp/apt.log 2>&1 \
    || { tail -5 /tmp/apt.log; exit 1; }
cd build/xdelta/xdelta3
arm-linux-gnueabihf-gcc -O2 -static -w -DXD3_MAIN=1 -DXD3_POSIX=1 -DXD3_USE_LARGEFILE64=1 -DXD3_ENCODER=1 \
    -DSECONDARY_DJW=1 -DSECONDARY_FGK=1 -DSECONDARY_LZMA=1 -DREGRESSION_TEST=0 -DXD3_DEBUG=0 \
    -DSIZEOF_SIZE_T=4 -DSIZEOF_UNSIGNED_INT=4 -DSIZEOF_UNSIGNED_LONG=4 -DSIZEOF_UNSIGNED_LONG_LONG=8 \
    -o ../../cursedcastilla-xdelta3 xdelta3.c -llzma -lm
arm-linux-gnueabihf-strip ../../cursedcastilla-xdelta3'

O=$W/cursedcastilla-mister
rm -rf "$O"
mkdir -p "$O/lib/armeabi-v7a"
cp "$S/build/cursedcastilla-gmloader" "$O/gmloader"
cp "$S/build/cursedcastilla-xdelta3" "$O/xdelta3"
cp "$S/lib/armeabi-v7a/libstdc++.so" "$O/lib/armeabi-v7a/"
cp "$S/LICENSE.md" "$O/LICENSE-gmloader-next.md"
cp "$S/build/xdelta/xdelta3/COPYING" "$O/LICENSE-xdelta3.txt" 2> /dev/null || cp "$S/build/xdelta/COPYING" "$O/LICENSE-xdelta3.txt"
cp "$D/cursedcastilla.port" "$O/mygame.apk"
cp "$D/patch.xdelta" "$O/"
cp "$HERE/run.sh" "$HERE/VERSION" "$O/"
chmod +x "$O/run.sh" "$O/gmloader" "$O/xdelta3"
du -sh "$O"
