#!/bin/bash
# build.sh - Giga Wing 2 for Pinedra's package: the port of the arcade game for the Pinedra SPEC VR2 core, as its
# repository releases it. Nothing of it is built or carried here. The program is the game's own code built for the
# ARM, which this repository does not hold and its CI could not build without the game: the package's gigawing2/
# names the release's package by its address and the SHA-256 pinned below, and Pinedra Collection downloads it from
# there when a player installs the game (pinedra_engine.py install) and unpacks it into pinedra/gigawing2/port. No
# setup script of the port's runs: this folder's run.sh starts the game.
#
#     ports/gigawing2/build.sh WORKDIR
#
# Out: WORKDIR/gigawing2-mister/ with run.sh, prepare.sh, VERSION and source.txt (a line a package, "URL SHA256 SIZE
# unpack FOLDER"), the pin checked against the release: the package downloaded and its SHA-256 compared. The package
# itself stays in WORKDIR, outside that folder.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
O=$W/gigawing2-mister
rm -rf "$O"
mkdir -p "$O"
# the folder it goes into, the port's release, the package, its SHA-256
pin() {
    local url=https://gitlab.com/DecompRecomp/gigawing2-recomp/-/releases/$2/downloads/$3
    [ -f "$W/$3" ] || curl -fsSL -m 300 -o "$W/$3" "$url"
    echo "$4  $W/$3" | sha256sum -c --quiet
    echo "$url $4 $(wc -c < "$W/$3") unpack $1" >> "$O/source.txt"
}
pin port 1.0.1 gigawing2-collection-1.0.1.tar.gz \
    b6fa550be8bf8cf94642cf078abecf9b22a4487fb7bca57b78697e77f1335bb4
cp "$HERE/VERSION" "$O/VERSION"
install -m 755 "$HERE/run.sh" "$O/run.sh"
install -m 755 "$HERE/prepare.sh" "$O/prepare.sh"
cat "$O/source.txt"
