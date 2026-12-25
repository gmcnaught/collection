#!/bin/bash
# build.sh - Pinedra GPU's core with the OpenGL ES 2 profile, and its driver, for Pinedra's package: the core for
# programs that draw with OpenGL ES 2.0 or 1.1 or desktop OpenGL 2.1 through Mesa (ports/maldita). Neither is
# compiled here: the release's zip is downloaded by its address and the SHA-256 pinned below, and its files are taken
# out as they are. The folder is one that the core's games share (ports/launcher/shared.txt), so the core reaches a
# player with the first of them and not before.
#
#     ports/es2core/build.sh WORKDIR
#
# Out: WORKDIR/es2core-mister/ for /media/fat/pinedra/es2core/ on the MiSTer: "Pinedra ES2.rbf" (125 MHz) and
# "Pinedra ES2 100 MHz.rbf", lib/ (Mesa's libraries with the profile's driver, swrast_dri.so), splash (Pinedra's
# start animation for this core, a program that a title's start script runs before its own), SOURCE.txt (what
# they were built from) and their licences.
# VERSION here is the release's date.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
TAG=es2-20261224
ZIP=Pinedra_ES2_20261224.zip
SHA=fb716e464d2e5173d3f7daf772d4ac19a4721495177cd573e28603e51b5c9504      # that zip
URL=https://github.com/catallo/pinedra-gpu/releases/download/$TAG/$ZIP
[ -f "$W/$ZIP" ] || curl -fsSL -m 300 -o "$W/$ZIP" "$URL"
echo "$SHA  $W/$ZIP" | sha256sum -c --quiet
O=$W/es2core-mister
rm -rf "$O"
mkdir -p "$O"
unzip -q "$W/$ZIP" -d "$O"
for f in "Pinedra ES2.rbf" "Pinedra ES2 100 MHz.rbf" lib/libEGL.so.1 lib/libGLESv2.so.2 lib/libGLESv1_CM.so.1 \
    lib/libglapi.so.0 lib/libdrm.so.2 lib/swrast_dri.so splash SOURCE.txt COPYING COPYING.LESSER NOTICE.md \
    licenses/LICENSE-Mesa.txt licenses/LICENSE-libdrm.txt; do
    [ -s "$O/$f" ] || { echo "$ZIP holds no $f"; exit 1; }
done
cp "$HERE/VERSION" "$O/"
ls -lR "$O"
