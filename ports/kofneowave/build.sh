#!/bin/bash
# build.sh - KOF Neowave for Pinedra's package: the port of the arcade game for the Pinedra SPEC VR2 core, as its
# repository releases it. Nothing of it is built or carried here. The program is the game's own code built for the
# ARM, which this repository does not hold and its CI could not build without the game: the package's kofneowave/
# names the release's package by its address and the SHA-256 pinned below, and Pinedra Collection downloads it from
# there when a player installs the game (pinedra_engine.py install) and unpacks it into pinedra/kofneowave/port. No
# setup script of the port's runs: this folder's run.sh starts the game.
#
#     ports/kofneowave/build.sh WORKDIR
#
# Out: WORKDIR/kofneowave-mister/ with run.sh, prepare.sh, VERSION and source.txt (a line a package, "URL SHA256 SIZE
# unpack FOLDER"), the pin checked against the release: the package downloaded and its SHA-256 compared. The package
# itself stays in WORKDIR, outside that folder.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
O=$W/kofneowave-mister
rm -rf "$O"
mkdir -p "$O"
# the folder it goes into, the port's release, the package, its SHA-256
pin() {
    local url=https://gitlab.com/DecompRecomp/kofnw-recomp/-/releases/$2/downloads/$3
    [ -f "$W/$3" ] || curl -fsSL -m 300 -o "$W/$3" "$url"
    echo "$4  $W/$3" | sha256sum -c --quiet
    echo "$url $4 $(wc -c < "$W/$3") unpack $1" >> "$O/source.txt"
}
pin port 0.9.1 kofneowave-collection-0.9.1.tar.gz \
    a0d7f4b4cbf78bbb5b3366258430f29731fececba8041dfd2d895fcc62e953a9
cp "$HERE/VERSION" "$O/VERSION"
install -m 755 "$HERE/run.sh" "$O/run.sh"
install -m 755 "$HERE/prepare.sh" "$O/prepare.sh"
cat "$O/source.txt"
