#!/bin/bash
# build.sh - gmloader-next, the loader that runs GameMaker's Android runner on the MiSTer's ARM, for the GameMaker
# games on Pinedra GPU's core with the OpenGL ES 2 profile, Maldita Castilla, Cursed Castilla and Undertale
# (ports/maldita, ports/cursedcastilla, ports/undertale), which share this folder (ports/launcher/shared.txt): built at its pinned commit in its own
# docker image (its Dockerfile.gmloader-build):
#
#     ports/gmloader/build.sh WORKDIR
#
# gmloader-next draws with GMLOADER_PRESENT=egl (its pbuffer shown by eglSwapBuffers) and its blitter off, so every
# GL call reaches Mesa. Four patches: gmloader-gl-dir.patch (Mesa's libraries from the core's folder, ports/es2core,
# which the core's games share), gmloader-sdl-keymap.patch (the gamepad as a game's keyboard,
# GMLOADER_JOY_KEYMAP, with SDL's gamepads: Cursed Castilla's), gmloader-egl-pace-sound.patch (the screen paces
# the game, GMLOADER_FRAME_SLEEP=0; the runner's sound mixed at the sounds' 44.1 kHz, GMLOADER_AL_HZ) and
# gmloader-crt-lines.patch (480i in the rooms named, 240p in the others, GMLOADER_480I_ROOMS: Undertale's).
# The runner, for the two Castilla games (Undertale brings its own): GameMaker's Android runner of PortMaster's port of Cursed Castilla
# (cursedcastilla.port, a zip with lib/ alone: here runner.apk), pinned by its SHA-256. It reads Maldita Castilla's
# older data too; the runner in Maldita Castilla's own Android build does not read Cursed Castilla's.
# Out: WORKDIR/gmloader-mister/ for /media/fat/pinedra/gmloader/ on the MiSTer, with gmloader, runner.apk, VERSION,
# lib/armeabi-v7a/libstdc++.so (the runner's) and gmloader-next's licence.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
REV=c1ea1c1cd85887914e641849559b9f33b1f5318c       # gmloader-next with GMLOADER_PRESENT=egl (pull request #49)
URL=https://github.com/gmcnaught/gmloader-next.git
S=$W/gmloader-next-src
# PortMaster's port of Cursed Castilla (Ganimoth's), its runner at this commit of PortMaster-New
RUNNER=https://raw.githubusercontent.com/PortsMaster/PortMaster-New/b79eda1d61c1f2b3f3d3904fb2ced4a152b0a7bc/ports/cursedcastilla/cursedcastilla/cursedcastilla.port
RUNNER_SHA=65a1f01904f2b1c3cc77ee98ba3f50e7a22be53f107e67cd3abf9188a9fb76bf

sha() { if command -v sha256sum > /dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }
if [ ! -f "$W/gmloader-runner.apk" ] || [ "$(sha "$W/gmloader-runner.apk")" != $RUNNER_SHA ]; then
    curl -fsSL --retry 3 -o "$W/gmloader-runner.apk.part" "$RUNNER"
    [ "$(sha "$W/gmloader-runner.apk.part")" = $RUNNER_SHA ] || { echo "build.sh: $RUNNER is not the pinned file"; exit 1; }
    mv "$W/gmloader-runner.apk.part" "$W/gmloader-runner.apk"
fi

if [ "$(git -C "$S" rev-parse HEAD 2> /dev/null)" != $REV ]; then
    rm -rf "$S"
    git init -q "$S"
    git -C "$S" fetch -q --depth=1 $URL $REV
    git -C "$S" checkout -q FETCH_HEAD
fi
# the submodules at the commit's pins (the blitter's is named by its SSH address: fetched over HTTPS)
git -C "$S" -c url."https://github.com/".insteadOf=git@github.com: submodule update -q --init --depth=1 2> /dev/null \
    || git -C "$S" -c url."https://github.com/".insteadOf=git@github.com: submodule update -q --init
git -C "$S" checkout -q -- gmloader jni
git -C "$S" apply "$HERE/gmloader-gl-dir.patch"
git -C "$S" apply "$HERE/gmloader-sdl-keymap.patch"
git -C "$S" apply "$HERE/gmloader-egl-pace-sound.patch"
git -C "$S" apply "$HERE/gmloader-crt-lines.patch"

IMAGE=gmloader-armhf-build:bullseye
docker image inspect $IMAGE > /dev/null 2>&1 || docker build -q -f "$S/Dockerfile.gmloader-build" -t $IMAGE "$S"
docker run --rm -v "$S:/src" -w /src $IMAGE bash -e -c '
make -f Makefile.gmloader ARCH=arm-linux-gnueabihf MISTER_BUILD=1 MISTER_NATIVE_VIDEO=1 \
    "LLVM_INC=/usr/arm-linux-gnueabihf/include /usr/arm-linux-gnueabihf/include/c++/10/arm-linux-gnueabihf" \
    -j"$(nproc)" > /tmp/gm.log 2>&1 || { grep -E -B2 -A3 "error|\*\*\*" /tmp/gm.log | head -40; exit 1; }
arm-linux-gnueabihf-strip -o build/pinedra-gmloader build/arm-linux-gnueabihf/gmloader/gmloadernext.armhf'

O=$W/gmloader-mister
rm -rf "$O"
mkdir -p "$O/lib/armeabi-v7a"
cp "$S/build/pinedra-gmloader" "$O/gmloader"
cp "$S/lib/armeabi-v7a/libstdc++.so" "$O/lib/armeabi-v7a/"
cp "$S/LICENSE.md" "$O/LICENSE-gmloader-next.md"
cp "$W/gmloader-runner.apk" "$O/runner.apk"
cp "$HERE/VERSION" "$O/"
chmod +x "$O/gmloader"
du -sh "$O"
