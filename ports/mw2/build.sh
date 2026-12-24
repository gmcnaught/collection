#!/bin/bash
# build.sh - MechWarrior 2 (Activision, 1995) through BatMahn's MW2-Port for the MiSTer, drawing with the Pinedra SPEC
# VR2 core (ports/vr2core). Builds in the pinedra-arm docker image, after the runtime, whose SDL 2 it uses, has been put
# into the same WORKDIR (the top-level build.sh does both):
#
#     ports/mw2/build.sh WORKDIR
#
# The engine is MW2-Port at commit d5483b1f, GPL 2 or later, its OpenGL 1.2 and SDL2 build. Upstream's
# repository also holds files of the game (gamedata/, pictures in packaging/): they are neither checked out nor
# used here. The patches, one concern each (README.md has the details):
#   01-gl12-fast-path      vertices the driver takes on its fast path, NEON, what can't be seen left out
#   02-simulation-bounds   the bounds of moving parts made once a pose
#   03-render-thread       the renderer and the driver on the second core
#   04-game-loop-mixer     a NEON mixer at 48 kHz, test switches read once
#   05-one-program-at-a-time   the menus give the screen and the sound back for a mission
#   06-powervr2            a renderer for the Pinedra SPEC VR2 core
#   07-import-command      the game's files taken out of the CD's image without a window (prepare.sh)
#
# The program is arranged by a compiler profile from a MiSTer (README.md), a download pinned by its SHA-256.
#
# MW2_PROFILE=DIR   another profile's .gcda files; none: a plain -O2 build; generate: the program that makes a
#                   profile, which it writes to /tmp/mw2prof on the MiSTer when it ends
# MW2_GPU=gl12      the build for the Pinedra core, through the OpenGL driver. The one for the SPEC VR2 core has no
#                   OpenGL (README.md: the runtime it needs): its access to the core is the device layer of that
#                   core's repository, two files pinned by their SHA-256
# MW2_DEV=1         upstream's development build, with the autopilot and the timing switches (MW2_AUTOPILOT, ...)
#
# Out: WORKDIR/mw2-mister/ with run.sh, prepare.sh, VERSION, mw2, the settings text's font and the licences. The game's data
# goes into its data folder on the device.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
PIN=d5483b1f22d4e4f5f9fa23492c5770d564bab360
PROF=mw2-profile-1 PROF_SHA256=340054055aaa91d9cf0948f0cdd07de7fae536ef3ef68f2d1dd1024007536440
PROF_URL=https://github.com/gmcnaught/collection/releases/download/$PROF/$PROF.tar.gz
[ -f "$W/runtime/lib/libGL.so.1" ] || { echo "no runtime in $W: the top-level build.sh puts it there (./build.sh WORKDIR TITLE)"; exit 1; }

if [ ! -d "$W/mw2-port/.git" ]; then
    rm -rf "$W/mw2-port.part"
    git clone -q --filter=blob:none --no-checkout https://github.com/BatMahn/MW2-Port.git "$W/mw2-port.part"
    git -C "$W/mw2-port.part" sparse-checkout set --no-cone '/*' '!/gamedata/' '!/packaging/'
    git -C "$W/mw2-port.part" checkout -q "$PIN"
    mv "$W/mw2-port.part" "$W/mw2-port"
fi
# the patches go onto an export, never onto a developer's checkout
D=$(mktemp -d "$W/mw2-build.XXXXXX")
trap 'rm -rf "$D"' EXIT
mkdir "$D/src" "$D/prof"
git -C "$W/mw2-port" archive "$PIN" Makefile LICENSE THIRD_PARTY.md assets src third_party tools | tar xf - -C "$D/src"
for p in "$HERE"/*.patch; do
    (cd "$D/src" && GIT_CEILING_DIRECTORIES="$D" git apply --no-index "$p")
done
if [ -z "${MW2_PROFILE:-}" ]; then
    if [ ! -f "$W/$PROF.tar.gz" ]; then
        curl -fsSL -m 600 -o "$W/$PROF.tar.gz.part" "$PROF_URL"
        mv "$W/$PROF.tar.gz.part" "$W/$PROF.tar.gz"
    fi
    echo "$PROF_SHA256  $W/$PROF.tar.gz" | sha256sum -c --quiet ||
        { echo "build.sh: $PROF.tar.gz is not the file the recipe pins"; exit 1; }
    tar xzf "$W/$PROF.tar.gz" -C "$D"
    MW2_PROFILE=$D/$PROF
fi
GPU=${MW2_GPU:-vr2}
if [ "$GPU" = vr2 ]; then
    RAW=https://raw.githubusercontent.com/pinedra-collection/pinedra-gpu-spec-vr2/6441b51d30d99d7e205154453de73832d386a2b6/driver/src
    mkdir -p "$W/vr2dev" "$D/src/src/vr2"
    while read -r sha name; do
        [ -f "$W/vr2dev/$name" ] || curl -fsSL -m 60 -o "$W/vr2dev/$name" "$RAW/$name"
        echo "$sha  $W/vr2dev/$name" | sha256sum -c --quiet
        cp "$W/vr2dev/$name" "$D/src/src/vr2/"
    done <<DEVFILES
9c470a935a7b1332524ce1f2bb4332f62cb986f06dd0777e78d2d619b7858285  dev.c
4800957a640c0d9a7f3487b05837bac510aa0c207fe7b867f004513c8ab4a2cf  dev.h
DEVFILES
elif [ "$GPU" != gl12 ]; then
    echo "MW2_GPU is gl12 or vr2"; exit 1
fi
PROFILE=
if [ "$MW2_PROFILE" = generate ]; then
    PROFILE="-flto=4 -fprofile-generate=/tmp/mw2prof -fprofile-update=atomic"
elif [ "$MW2_PROFILE" != none ]; then
    cp "$MW2_PROFILE"/*.gcda "$D/prof/"
    PROFILE="-flto=4 -fprofile-use=/prof -fprofile-correction -Wno-missing-profile -Wno-coverage-mismatch"
fi

# The source is at /b: the profile's file names have that path in them. debug_flags: what upstream's release build
# takes out of CFLAGS, here without its -fprofile%. CFLAGS given to make replace the Makefile's own additions, so
# MW2_RB_GL12 and MW2_NO_SC55 (no Roland SC-55 emulation) are repeated.
docker run --rm --network none -u "$(id -u):$(id -g)" -e HOME=/tmp -e GPU="$GPU" -e PROFILE="$PROFILE" -e JOBS="${JOBS:-4}" \
    -e RELEASE="$([ "${MW2_DEV:-0}" = 1 ] || echo 1)" \
    -v "$W/runtime:/w/runtime:ro" -v "$D/src:/b" -v "$D/prof:/prof" -w /b pinedra-arm bash -ec '
export PKG_CONFIG_LIBDIR=/w/runtime/sdl2/lib/pkgconfig
if ! make -j"$JOBS" mw2 SDL=2 RB="$GPU" UNAME_S=Linux ${RELEASE:+MW2_RELEASE=1 debug_flags=-g%} \
    CC=arm-linux-gnueabihf-gcc CXX=arm-linux-gnueabihf-g++ AR=arm-linux-gnueabihf-ar \
    CFLAGS="-std=c99 -D_DEFAULT_SOURCE -O2 $PROFILE -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ffp-contract=off \
        -fsigned-char -DMW2_RB_GL12 -DMW2_NO_SC55 -DMW2_GL12_FAST -DMW2_RB_THREAD \
        -DMW2_ONE_DEVICE $([ "$GPU" != vr2 ] || echo -DMW2_RB_VR2 -Isrc/vr2)" \
    LDFLAGS="-L/w/runtime/lib -Wl,-rpath-link,/w/runtime/lib" > build.log 2>&1
then grep -nE "error|undefined|Error " build.log | head -40; exit 1; fi
arm-linux-gnueabihf-readelf -d mw2 | grep NEEDED
v=$(arm-linux-gnueabihf-readelf -V mw2 | grep -oE "GLIBC_[0-9.]+" | sort -uV | tail -1)
echo "highest glibc symbol: $v (the MiSTer has 2.31)"
[ "$(printf "%s\nGLIBC_2.31\n" "$v" | sort -V | tail -1)" = GLIBC_2.31 ]
'

O=$W/mw2-mister
rm -rf "$O"
mkdir -p "$O/assets/fonts"
install -m 755 "$D/src/mw2" "$HERE/run.sh" "$HERE/prepare.sh" "$O/"
[ "$GPU" != vr2 ] || echo 640x480 > "$O/SIZE"       # (the only size of that core's picture: run.sh)
install -m 644 "$HERE/VERSION" "$D/src/LICENSE" "$D/src/THIRD_PARTY.md" "$O/"
install -m 644 "$D/src/third_party/mt32emu/COPYING.LESSER.txt" "$O/LICENSE.mt32emu"
install -m 644 "$D/src/assets/fonts/LiberationSans-Bold.ttf" "$D/src/assets/fonts/README.md" "$O/assets/fonts/"
ls -la "$O"
