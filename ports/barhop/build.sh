#!/bin/bash
# build.sh - Bar Hop (Hypnotic Owl's free rhythm game of 2022, a GameMaker game) for the MiSTer, on Pinedra GPU's core
# with the OpenGL ES 2 profile:
#
#     ports/barhop/build.sh WORKDIR
#
# The program is gmloader-next, in the folder the GameMaker games share (ports/gmloader, built by its own build.sh). The
# game's data and its GameMaker runner are not in the package: Pinedra Collection's Get the game takes both from
# PortMaster's port (install.c).
# Out: WORKDIR/barhop-mister/ with run.sh, buttons.txt, VERSION and stub.apk, a zip with one line of text: the runner
# ends without a package file that it can open, and takes the game from the data folder when the package has none.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
O=$W/barhop-mister
rm -rf "$O"
mkdir -p "$O"
cp "$HERE/run.sh" "$HERE/buttons.txt" "$HERE/VERSION" "$O/"
python3 - "$O/stub.apk" << 'EOF'
import sys, zipfile
with zipfile.ZipFile(sys.argv[1], "w") as z:
    z.writestr(zipfile.ZipInfo("assets/readme.txt"), "The game's files are in its data folder (ports/barhop/run.sh).\n")
EOF
chmod +x "$O/run.sh"
du -sh "$O"
