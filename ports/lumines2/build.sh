#!/bin/bash
# Lumines II for Pinedra Collection: the pin of the program's release.
#
#   build.sh WORKDIR     ->  WORKDIR/lumines2-mister/ (run.sh, osd.txt, VERSION, source.txt)
#
# The program is the PSP game's own code, built for the ARM in its own repository,
# https://gitlab.com/DecompRecomp/lumines-recomp. None of it goes into Pinedra Collection's package; Pinedra Collection
# downloads the release below when a player installs the game, into pinedra/lumines2/port.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
O=$W/lumines2-mister
V=$(cat "$HERE/VERSION")
PKG=lumines2-collection-$V.tar.gz
URL=https://gitlab.com/DecompRecomp/lumines-recomp/-/releases/$V/downloads/$PKG
SHA=c55133dc3b9e861f61127f87eaf248fb10f5b4e3d76f7b425c18b9c562e7e8f1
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
