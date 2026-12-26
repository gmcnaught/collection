#!/bin/bash
# build.sh - Cursed Castilla (Maldita Castilla EX: Locomalito's and Abylight's 2016 game, a GameMaker game) for the
# MiSTer, on Pinedra GPU's core with the OpenGL ES 2 profile:
#
#     ports/cursedcastilla/build.sh WORKDIR
#
# The program is gmloader-next with GameMaker's Android runner, in the folder the GameMaker games share
# (ports/gmloader, built by its own build.sh). The game is sold: none of it is in the package. Here is what makes the
# runner's game.droid from the Steam version's data.win on the MiSTer, at the first start (run.sh): patch.xdelta of
# PortMaster's port of the game, pinned by its SHA-256, and xdelta3, built static in the pinedra-arm docker image with
# Debian's liblzma (the patch is packed with LZMA; the armhf -dev package, installed into a throwaway container).
# Out: WORKDIR/cursedcastilla-mister/ with run.sh, VERSION, patch.xdelta, xdelta3 and xdelta's licence.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
# PortMaster's port of the game (Ganimoth's), its patch at this commit of PortMaster-New
PATCH=https://raw.githubusercontent.com/PortsMaster/PortMaster-New/b79eda1d61c1f2b3f3d3904fb2ced4a152b0a7bc/ports/cursedcastilla/cursedcastilla/tools/patch.xdelta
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
D=$W/cursedcastilla-build
mkdir -p "$D"
get "$PATCH" "$D/patch.xdelta" $PATCH_SHA
get "$XD_URL" "$D/xdelta.tar.gz" $XD_SHA
rm -rf "$D/xdelta"
mkdir -p "$D/xdelta"
tar -xzf "$D/xdelta.tar.gz" -C "$D/xdelta" --strip-components=1
# xdelta3: one source file
docker run --rm -v "$D:/w" -w /w/xdelta/xdelta3 pinedra-arm bash -e -c '
apt-get -o Acquire::Check-Valid-Until=false update -qq > /dev/null 2>&1
apt-get install -y -qq --no-install-recommends liblzma-dev:armhf > /tmp/apt.log 2>&1 || { tail -5 /tmp/apt.log; exit 1; }
arm-linux-gnueabihf-gcc -O2 -static -w -DXD3_MAIN=1 -DXD3_POSIX=1 -DXD3_USE_LARGEFILE64=1 -DXD3_ENCODER=1 \
    -DSECONDARY_DJW=1 -DSECONDARY_FGK=1 -DSECONDARY_LZMA=1 -DREGRESSION_TEST=0 -DXD3_DEBUG=0 \
    -DSIZEOF_SIZE_T=4 -DSIZEOF_UNSIGNED_INT=4 -DSIZEOF_UNSIGNED_LONG=4 -DSIZEOF_UNSIGNED_LONG_LONG=8 \
    -o /w/xdelta3 xdelta3.c -llzma -lm
arm-linux-gnueabihf-strip /w/xdelta3'

O=$W/cursedcastilla-mister
rm -rf "$O"
mkdir -p "$O"
cp "$D/xdelta3" "$D/patch.xdelta" "$O/"
cp "$D/xdelta/xdelta3/COPYING" "$O/LICENSE-xdelta3.txt"
cp "$HERE/run.sh" "$HERE/VERSION" "$O/"
chmod +x "$O/run.sh" "$O/xdelta3"
du -sh "$O"
