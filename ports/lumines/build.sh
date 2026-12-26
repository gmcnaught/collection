#!/bin/bash
# Lumines for Pinedra Collection: the pin of the program's release.
#
#   build.sh WORKDIR     ->  WORKDIR/lumines-mister/ (run.sh, osd.txt, VERSION, source.txt)
#
# The program is the PSP game's own code, built for the ARM in its own repository,
# https://gitlab.com/DecompRecomp/lumines-recomp. None of it goes into Pinedra Collection's package; Pinedra Collection
# downloads the release below when a player installs the game, into pinedra/lumines/port.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
O=$W/lumines-mister
V=$(cat "$HERE/VERSION")
PKG=lumines-collection-$V.tar.gz
URL=https://gitlab.com/DecompRecomp/lumines-recomp/-/releases/$V/downloads/$PKG
SHA=25d62318aa472a05b7a4dfb55a8497b2d95bd715369b356638cb0fcb90ab639c
if [ ! -f "$W/$PKG" ]; then
    curl -fsSL --retry 2 -m 300 -o "$W/$PKG.part" "$URL"
    echo "$SHA  $W/$PKG.part" | sha256sum -c --quiet
    mv "$W/$PKG.part" "$W/$PKG"
fi
echo "$SHA  $W/$PKG" | sha256sum -c --quiet
mkdir -p "$O"
install -m 755 "$HERE/run.sh" "$O/"
cp "$HERE/osd.txt" "$HERE/VERSION" "$O/"
echo "$URL $SHA $(wc -c < "$W/$PKG") unpack port" > "$O/source.txt"
cat "$O/source.txt"
