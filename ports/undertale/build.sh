#!/bin/bash
# build.sh - Undertale (Toby Fox, 2015, a GameMaker game) for the MiSTer, on Pinedra GPU's core with the OpenGL ES 2
# profile:
#
#     ports/undertale/build.sh WORKDIR
#
# The program is gmloader-next, in the folder the GameMaker games share (ports/gmloader, built by its own build.sh).
# The runner is not the shared one, which loads this game's data and ends before its first picture: it is the
# GameMaker Android runner of PortMaster's port of Undertale (undertale.port, a zip with lib/ and a splash picture:
# here runner.apk), pinned by its SHA-256. The game is sold: none of it is in the package. run.sh makes the game's
# runner file on the MiSTer at the first start, from this runner and the player's music files.
# Out: WORKDIR/undertale-mister/ with run.sh, buttons.txt, VERSION and runner.apk.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
# PortMaster's port of the game (krishenriksen, Jeod, Ganimoth, curious_idiot), its runner at this commit of
# PortMaster-New
RUNNER=https://raw.githubusercontent.com/PortsMaster/PortMaster-New/bb316802350f706b835417b9e22a6956b577346c/ports/undertale/undertale/undertale.port
RUNNER_SHA=7c70a255612de4703c0b4f9c44711674b7251a03677eee3288c378fd248fd11e

sha() { if command -v sha256sum > /dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }
if [ ! -f "$W/undertale-runner.apk" ] || [ "$(sha "$W/undertale-runner.apk")" != $RUNNER_SHA ]; then
    curl -fsSL --retry 3 -o "$W/undertale-runner.apk.part" "$RUNNER"
    [ "$(sha "$W/undertale-runner.apk.part")" = $RUNNER_SHA ] || { echo "build.sh: $RUNNER is not the pinned file"; exit 1; }
    mv "$W/undertale-runner.apk.part" "$W/undertale-runner.apk"
fi

O=$W/undertale-mister
rm -rf "$O"
mkdir -p "$O"
cp "$W/undertale-runner.apk" "$O/runner.apk"
cp "$HERE/run.sh" "$HERE/buttons.txt" "$HERE/VERSION" "$O/"
chmod +x "$O/run.sh"
du -sh "$O"
