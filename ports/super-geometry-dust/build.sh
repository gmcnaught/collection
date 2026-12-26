#!/bin/bash
# build.sh - Super Geometry Dust, Turbochop's port of wermy's OpenPandora game, for Pinedra's package as
# he releases it (in Pinedra Collection at his request). Nothing of his is built or carried here, as
# for gibletto's games (ports/mvc2): the package's super-geometry-dust/ names his release of VERSION,
# by its address on his GitHub and the SHA-256 pinned below, and Pinedra Collection downloads it from
# there when a player gets the game and runs his setup with it (his downloads count). The package's
# run.sh starts his game where his setup put it.
#
#     ports/super-geometry-dust/build.sh WORKDIR
#
# Out: WORKDIR/super-geometry-dust-mister/ with run.sh, VERSION and source.txt ("URL SHA256 SIZE SETUP
# FATVAR": his setup inside the ZIP and the variable that names the card's top to it), the pin checked
# against his release on GitHub (its API names each file's SHA-256 and size: nothing is downloaded)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
REPO=Turbochop/super-geometry-dust-pinedra
V=$(cat "$HERE/VERSION")
SHA=1efe185f45f6014cc0f6306717f9042ca62efd44f2cb298d864cde7175ea8942      # Super-Geometry-Dust-Pinedra-20261224.zip
PKG=Super-Geometry-Dust-Pinedra-$V.zip
URL=https://github.com/$REPO/releases/download/$V/$PKG
O=$W/super-geometry-dust-mister
rm -rf "$O"
mkdir -p "$O"
# GitHub's API: with a token when there is one (GITHUB_TOKEN; CI has its own), whose limit is far above the
# 60 calls an hour GitHub allows an address without one (shared runners run out of those)
API=(curl -fsSL -H "Accept: application/vnd.github+json")
[ -z "${GITHUB_TOKEN:-}" ] || API+=(-H "Authorization: Bearer $GITHUB_TOKEN")
REL=$("${API[@]}" "https://api.github.com/repos/$REPO/releases/tags/$V") ||
    { echo "$PKG: GitHub's API gave no answer for $REPO's release $V (its limit without a token? GITHUB_TOKEN=...)"; exit 1; }
read -r DIGEST SIZE < <(printf '%s' "$REL" | python3 -c '
import json, sys
for a in json.load(sys.stdin)["assets"]:
    if a["name"] == sys.argv[1]:
        print(a.get("digest") or "none", a["size"])' "$PKG")
[ "$DIGEST" = "sha256:$SHA" ] || { echo "$PKG: GitHub names ${DIGEST:-no file}, not the SHA-256 this build pins"; exit 1; }
echo "$URL $SHA $SIZE Scripts/install_super_geometry_dust.sh SGD_FAT" > "$O/source.txt"
cp "$HERE/VERSION" "$O/VERSION"
install -m 755 "$HERE/run.sh" "$O/run.sh"
cat "$O/source.txt"
