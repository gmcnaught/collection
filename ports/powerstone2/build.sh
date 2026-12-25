#!/bin/bash
# build.sh - Power Stone 2, kimchiman52's port for the Pinedra SPEC VR2 core: its release's package pinned by
# SHA-256. Nothing of it is built or carried here: the program is the game's own code built for the ARM, which this
# repository does not hold and its CI could not build without the game. Pinedra Collection downloads the package
# from the port's GitHub release when a player installs the game (pinedra_engine.py install) and unpacks it into
# pinedra/powerstone2, as Chaos Field's (ports/chaosfield). No setup script of the port's runs: this folder's run.sh
# starts the program.
#
#     ports/powerstone2/build.sh WORKDIR
#
# Out: WORKDIR/powerstone2-mister/ with run.sh, prepare.sh, VERSION and source.txt ("URL SHA256 SIZE unpack"), the
# pin checked against the release: the package downloaded and its SHA-256 compared. The package itself stays in
# WORKDIR, outside that folder.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
V=$(cat "$HERE/VERSION")
REPO=kimchiman52/powerstone2-mister
SHA=e4eee3a4df613e252dff87e6baf04d985927b2b1e42f295891d0bb32434eb6c1     # powerstone2-pinedra-collection-0.1.0.tar.gz
PKG=powerstone2-pinedra-collection-$V.tar.gz
URL=https://github.com/$REPO/releases/download/$V/$PKG
[ -f "$W/$PKG" ] || curl -fsSL -m 300 -o "$W/$PKG" "$URL"
echo "$SHA  $W/$PKG" | sha256sum -c --quiet
O=$W/powerstone2-mister
rm -rf "$O"
mkdir -p "$O"
echo "$URL $SHA $(wc -c < "$W/$PKG") unpack" > "$O/source.txt"
cp "$HERE/VERSION" "$O/VERSION"
install -m 755 "$HERE/run.sh" "$O/run.sh"
install -m 755 "$HERE/prepare.sh" "$O/prepare.sh"
cat "$O/source.txt"
