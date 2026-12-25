#!/bin/bash
# build.sh - Border Down for Pinedra's package: hust's port of G.rev's NAOMI game for the Pinedra SPEC VR2 core,
# as its author releases it. Nothing of it is built or carried here. The program is the game's own code built for
# the ARM, which this repository does not hold and its CI could not build without the game: the package's
# borderdown/ names the release's package for Pinedra Collection by its address on the port's archive.org item and
# the SHA-256 pinned below, and Pinedra Collection downloads it from there when a player installs the game
# (pinedra_engine.py install) and unpacks it into pinedra/borderdown itself, as Crazy Taxi's (ports/crazytaxi). No
# setup script of the port's runs: this folder's run.sh starts the program.
#
#     ports/borderdown/build.sh WORKDIR
#
# Out: WORKDIR/borderdown-mister/ with run.sh, prepare.sh, VERSION and source.txt ("URL SHA256 SIZE unpack": the
# word says that the package is unpacked into pinedra/borderdown), the pin checked against the release: the package
# downloaded from the item and its SHA-256 compared. The package itself stays in WORKDIR, outside that folder.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
V=$(cat "$HERE/VERSION")
SHA=03679c9d0671a0c9eb6b8081a0c1ddc223fa0ad2ef303504b29b3fd0cab8fd6f      # borderdown-collection-0.1.tar.gz
PKG=borderdown-collection-$V.tar.gz
URL=https://archive.org/download/borderdown-mister/$PKG
[ -f "$W/$PKG" ] || curl -fsSL -m 300 -o "$W/$PKG" "$URL"
echo "$SHA  $W/$PKG" | sha256sum -c --quiet
O=$W/borderdown-mister
rm -rf "$O"
mkdir -p "$O"
echo "$URL $SHA $(wc -c < "$W/$PKG") unpack" > "$O/source.txt"
cp "$HERE/VERSION" "$O/VERSION"
install -m 755 "$HERE/run.sh" "$O/run.sh"
install -m 755 "$HERE/prepare.sh" "$O/prepare.sh"
cat "$O/source.txt"
