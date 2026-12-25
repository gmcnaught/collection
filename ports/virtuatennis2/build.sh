#!/bin/bash
# Virtua Tennis 2 for Pinedra Collection: the pin of the program's release.
#
#   build.sh WORKDIR     ->  WORKDIR/virtuatennis2-mister/ (run.sh, prepare.sh, VERSION, source.txt)
#
# The program is built in its own repository, https://gitlab.com/DecompRecomp/vtennis2-recomp: its
# build needs the game's files. None of it goes into Pinedra Collection's package; Pinedra Collection
# downloads the release below when a player installs the game, into pinedra/virtuatennis2/port.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
O=$W/virtuatennis2-mister
V=$(cat "$HERE/VERSION")
PKG=virtuatennis2-collection-$V.tar.gz
URL=https://gitlab.com/DecompRecomp/vtennis2-recomp/-/releases/$V/downloads/$PKG
SHA=b42714279ee71f54f6663eeb389380a6134b847f11e5e7ca4d715cb09b0040a0
if [ ! -f "$W/$PKG" ]; then
    curl -fsSL --retry 2 -m 300 -o "$W/$PKG.part" "$URL"
    echo "$SHA  $W/$PKG.part" | sha256sum -c --quiet
    mv "$W/$PKG.part" "$W/$PKG"
fi
echo "$SHA  $W/$PKG" | sha256sum -c --quiet
mkdir -p "$O"
install -m 755 "$HERE/run.sh" "$HERE/prepare.sh" "$O/"
cp "$HERE/VERSION" "$O/"
echo "$URL $SHA $(wc -c < "$W/$PKG") unpack port" > "$O/source.txt"
cat "$O/source.txt"
