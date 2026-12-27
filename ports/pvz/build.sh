#!/bin/bash
# build.sh - Plants vs. Zombies (Game of the Year Edition) for the MiSTer, on Pinedra GPU's core with the OpenGL ES 2
# profile: PvZ-Portable in nullptr97j's fork for handhelds, with our changes (pvz-pinedra.patch), built in the
# pinedra-arm container from the upstreams at their pins:
#
#     ports/pvz/build.sh WORKDIR
#
# The source uses SDL3 and SDL3_mixer; sdl/ here gives it the part of both it calls, over the runtime's SDL2
# (WORKDIR/runtime), which knows the MiSTer's screen, sound and pads. libopenmpt plays the game's music (.mo3).
# The game is not in the package: main.pak and properties/ are the player's.
#
# PND_JOBS: the compilers to run at once (without it one a CPU).
# Out: WORKDIR/pvz-mister/ with run.sh, VERSION, pvz, make-compat-overrides.py and the licences.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
S=$W/pvz-src
fetch() {                       # fetch FOLDER URL COMMIT: the source at its pin, without anything changed in it before
    if [ "$(git -C "$S/$1" rev-parse HEAD 2> /dev/null)" != "$3" ]; then
        rm -rf "${S:?}/$1"
        mkdir -p "$S/$1"
        git init -q "$S/$1"
        git -C "$S/$1" fetch -q --depth=1 "$2" "$3"
        git -C "$S/$1" -c advice.detachedHead=false checkout -q FETCH_HEAD
    fi
    git -C "$S/$1" checkout -q -- .
}
fetch pvz https://github.com/nullptr97j/PvZ-PortMaster.git 0aace1ee3b08e4ff04b4894ceec5e15f0c81b7b7     # 2026-12-17
fetch fmt https://github.com/fmtlib/fmt.git 40626af88bd7df9a5fb80be7b25ac85b122d6c21                # 11.2.0
fetch openmpt https://github.com/OpenMPT/openmpt.git a41c449f453853657e4899be04dbdbbe001ebd2b       # libopenmpt 0.7.13
git -C "$S/pvz" apply "$HERE/pvz-pinedra.patch"
# GCC 10 takes no names for some of an entry's members in this table
sed -i.orig 's/{ \.mKeyName = \(.*\), \.mKeyCode = \(.*\) }/{ \1, \2 }/' "$S/pvz/src/SexyAppFramework/misc/KeyCodes.cpp"
rm "$S/pvz/src/SexyAppFramework/misc/KeyCodes.cpp.orig"

O=$W/pvz-mister
rm -rf "$O"
mkdir -p "$O" "$S/build"
# what CMake makes of ProjectVersion.h.in: the version and the date of the pin
printf '#pragma once\n#define PVZP_VERSION "0.2.7"\n#define PVZP_BUILD_NUMBER 1\n#define PVZP_COMMIT_DATE "2026-12-17"\n' \
    > "$S/build/ProjectVersion.h"
docker run --rm -v "$W/runtime:/rt:ro" -v "$S:/src" -v "$HERE:/port:ro" -v "$O:/out" -e JOBS="${PND_JOBS:-}" \
    pinedra-arm bash -e -c '
J=${JOBS:-$(nproc)}
cd /src/openmpt
[ -f bin/libopenmpt.a ] || PKG_CONFIG_LIBDIR=/usr/lib/arm-linux-gnueabihf/pkgconfig \
    CPPFLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard" \
    make -j"$J" CONFIG=gcc TOOLCHAIN_PREFIX=arm-linux-gnueabihf- STATIC_LIB=1 SHARED_LIB=0 EXAMPLES=0 OPENMPT123=0 TEST=0 \
    NO_MPG123=1 NO_PORTAUDIO=1 NO_PORTAUDIOCPP=1 NO_PULSEAUDIO=1 NO_SDL2=1 NO_FLAC=1 NO_SNDFILE=1 bin/libopenmpt.a \
    > /src/build/openmpt.log 2>&1 || { grep -E "error|\*\*\*" /src/build/openmpt.log | head -20; exit 1; }
cd /src/build
make -j"$J" -f /port/Makefile SRC=/src/pvz SDL=/rt/sdl2 LIB=/rt/lib MPT=/src/openmpt FMT=/src/fmt P3=/port/sdl \
    LTO=-flto="$J" > build.log 2>&1 || { grep -E "error|undefined|No rule" build.log | head -40; exit 1; }
arm-linux-gnueabihf-strip -o /out/pvz pvz
chmod 755 /out/pvz              # in here: on a Linux host the file belongs to root
# the MiSTer processor has no VFPv4: a program with it ends at its first such instruction
! arm-linux-gnueabihf-readelf -A /out/pvz | grep -i "vfpv4\|v8"'
cp "$HERE/run.sh" "$HERE/VERSION" "$S/pvz/scripts/make-compat-overrides.py" "$O/"
chmod +x "$O/run.sh"
# LGPL 3 with GPL 3, which it adds to; the PopCap Games Framework's licence with the acknowledgement it asks for
cp "$S/pvz/LICENSE" "$O/LICENSE-PvZ-Portable.txt"
cp "$S/pvz/COPYING" "$O/COPYING-GPL3.txt"
{
    printf 'This product includes portions of the PopCap Games Framework, (c) 2005-2009 PopCap Games, Inc.  All rights\n'
    printf 'reserved. (http://popcapframework.sourceforge.net/).\n\n'
    cat "$S/pvz/src/SexyAppFramework/LICENSE"
} > "$O/LICENSE-Framework.txt"
cp "$S/pvz/src/SexyAppFramework/fcaseopen/LICENSE.txt" "$O/LICENSE-fcaseopen.txt"
cp "$S/pvz/portmaster/pvz_portable/licenses/LICENSE.miniz" "$O/LICENSE-miniz.txt"
cp "$S/fmt/LICENSE" "$O/LICENSE-fmt.txt"
cp "$S/openmpt/LICENSE" "$O/LICENSE-OpenMPT.txt"
du -sh "$O"
