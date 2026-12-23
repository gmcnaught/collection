#!/bin/bash
# build.sh - MechWarrior 2 (Activision, 1995) through BatMahn's MW2-Port for the MiSTer, drawing with the
# Pinedra GPU through the ports' runtime. Builds in the pinedra-arm docker image, after the runtime has been
# put into the same WORKDIR (the top-level build.sh does both):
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
#
# The program is arranged by a compiler profile from a MiSTer (README.md), a download pinned by its SHA-256.
#
# MW2_PROFILE=DIR   another profile's .gcda files; none: a plain -O2 build; generate: the program that makes a
#                   profile, which it writes to /tmp/mw2prof on the MiSTer when it ends
# MW2_DEV=1         upstream's development build, with the autopilot and the timing switches (MW2_AUTOPILOT, ...)
#
# Out: WORKDIR/mw2-mister/ with run.sh, VERSION, mw2, the settings text's font and the licences. The game's data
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
docker run --rm --network none -u "$(id -u):$(id -g)" -e HOME=/tmp -e PROFILE="$PROFILE" -e JOBS="${JOBS:-4}" \
    -e RELEASE="$([ "${MW2_DEV:-0}" = 1 ] || echo 1)" \
    -v "$W/runtime:/w/runtime:ro" -v "$D/src:/b" -v "$D/prof:/prof" -w /b pinedra-arm bash -ec '
export PKG_CONFIG_LIBDIR=/w/runtime/sdl2/lib/pkgconfig
if ! make -j"$JOBS" mw2 SDL=2 RB=gl12 UNAME_S=Linux ${RELEASE:+MW2_RELEASE=1 debug_flags=-g%} \
    CC=arm-linux-gnueabihf-gcc CXX=arm-linux-gnueabihf-g++ AR=arm-linux-gnueabihf-ar \
    CFLAGS="-std=c99 -D_DEFAULT_SOURCE -O2 $PROFILE -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ffp-contract=off \
        -fsigned-char -DMW2_RB_GL12 -DMW2_NO_SC55 -DMW2_GL12_FAST -DMW2_RB_THREAD \
        -DMW2_ONE_DEVICE" \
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
install -m 755 "$D/src/mw2" "$HERE/run.sh" "$O/"
install -m 644 "$HERE/VERSION" "$D/src/LICENSE" "$D/src/THIRD_PARTY.md" "$O/"
install -m 644 "$D/src/third_party/mt32emu/COPYING.LESSER.txt" "$O/LICENSE.mt32emu"
install -m 644 "$D/src/assets/fonts/LiberationSans-Bold.ttf" "$D/src/assets/fonts/README.md" "$O/assets/fonts/"
ls -la "$O"
