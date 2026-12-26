#!/bin/bash
# build.sh - Maldita Castilla (Locomalito's 2012 freeware platformer, a GameMaker game) for the MiSTer, on Pinedra
# GPU's core with the OpenGL ES 2 profile:
#
#     ports/maldita/build.sh WORKDIR
#
# The program is gmloader-next with GameMaker's Android runner, in the folder the GameMaker games share
# (ports/gmloader, built by its own build.sh). The game's files are not in the package: Pinedra Collection's Get the
# game takes them from the game's MiSTer release (install.c).
# Out: WORKDIR/maldita-mister/ with run.sh and VERSION.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
O=$W/maldita-mister
rm -rf "$O"
mkdir -p "$O"
cp "$HERE/run.sh" "$HERE/VERSION" "$O/"
chmod +x "$O/run.sh"
du -sh "$O"
