#!/bin/bash
# Crazy Taxi's install rules, on made-up files: one entry for the arcade game and the Dreamcast game. The arcade
# game's two zip files are taken only together, into arcade/ as they are; a Dreamcast disc image's folder (a .gdi
# with its tracks) or a sheet with its tracks goes into dc/disc; either version is enough. A sheet at the install
# folder's top brings the files it names, and one taken without them before gets them.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/ctinst.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir -p "$T/install" "$T/tools"
plan() { "$T/insttest" "$T" crazytaxi crazytaxi "$T/tools" "$@" > "$T/plan"; }
# the ROM set without the BIOS set: nothing to take
touch "$T/install/crzytaxi.zip"
plan
grep -q "plan: 0 files" "$T/plan"
touch "$T/install/naomi.zip"
plan install
grep -q "plan: 2 files" "$T/plan"
test -f "$T/crazytaxi/arcade/crzytaxi.zip"
test -f "$T/crazytaxi/arcade/naomi.zip"
# the Dreamcast disc beside it, later: a folder with the image
D="$T/install/Crazy Taxi (Europe) (En,Ja)"
mkdir -p "$D"
touch "$D/Crazy Taxi (Europe) (En,Ja).gdi" "$D/track01.bin" "$D/track02.raw" "$D/track03.bin"
plan install
grep -q "plan: 4 files" "$T/plan"
test -f "$T/crazytaxi/dc/disc/Crazy Taxi (Europe) (En,Ja).gdi"
test -f "$T/crazytaxi/dc/disc/track03.bin"
test -f "$T/crazytaxi/arcade/crzytaxi.zip"
# a sheet with its tracks at the install folder's top, as the dumps name them
C="Crazy Taxi (Europe) (En,Ja)"
rm -rf "$T/crazytaxi/dc"
touch "$T/install/$C.cue" "$T/install/$C (Track 1).bin" "$T/install/$C (Track 3).bin"
plan install
test -f "$T/crazytaxi/dc/disc/$C.cue"
test -f "$T/crazytaxi/dc/disc/$C (Track 3).bin"
# the image's files put straight into the install folder, its tracks named as most dumps name them: the sheet
# brings the files it names. A file of the kind that it does not name stays
rm -rf "$T/crazytaxi/dc" "$T/install"
mkdir -p "$T/install"
G="Crazy Taxi v1.000 (2000)(Sega)(PAL)[!].gdi"
printf '3\r\n1 0 4 2352 track01.bin 0\r\n2 756 0 2352 track02.raw 0\r\n3 45000 4 2352 track03.bin 0\r\n' > "$T/install/$G"
touch "$T/install/track01.bin" "$T/install/track02.raw" "$T/install/track03.bin" "$T/install/track04.bin"
plan
grep -q "plan: 4 files" "$T/plan"
plan install
test -f "$T/crazytaxi/dc/disc/$G"
test -f "$T/crazytaxi/dc/disc/track01.bin" && test -f "$T/crazytaxi/dc/disc/track02.raw" && test -f "$T/crazytaxi/dc/disc/track03.bin"
test -f "$T/install/track04.bin" && test ! -e "$T/crazytaxi/dc/disc/track04.bin"
# a sheet that was taken without its tracks, which lie in the install folder still: they follow it
rm -f "$T/crazytaxi/dc/disc"/track0* "$T/install"/*
touch "$T/install/TRACK01.BIN" "$T/install/track02.raw" "$T/install/track03.bin"
plan
grep -q "plan: 3 files" "$T/plan"
plan install
test -f "$T/crazytaxi/dc/disc/TRACK01.BIN" && test -f "$T/crazytaxi/dc/disc/track03.bin"
plan
grep -q "plan: 0 files" "$T/plan"              # whole now: nothing more to take
# ... from a folder below it too when the name is there once, not when it is there twice
rm -f "$T/crazytaxi/dc/disc"/track0* "$T/crazytaxi/dc/disc"/TRACK0*
mkdir -p "$T/install/a" "$T/install/b"
touch "$T/install/a/track01.bin" "$T/install/a/track03.bin" "$T/install/b/track03.bin"
plan
grep -q "plan: 1 files" "$T/plan" && grep -q "a/track01.bin" "$T/plan"
touch "$T/install/track03.bin"                 # the install folder's own comes first
plan
grep -q "plan: 2 files" "$T/plan" && grep -q " /install/track03.bin" "$T/plan"
# a .cue with names that do not say the game, one of them in quotes with spaces; a path is not followed
rm -rf "$T/crazytaxi/dc" "$T/install"
mkdir -p "$T/install"
printf 'FILE "disc (Track 1).bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\nFILE data3.bin BINARY\n  TRACK 03 MODE1/2352\n    INDEX 01 00:00:00\nFILE "../other.bin" BINARY\n' > "$T/install/Crazy Taxi.cue"
touch "$T/install/disc (Track 1).bin" "$T/install/data3.bin" "$T/other.bin"
plan install
test -f "$T/crazytaxi/dc/disc/Crazy Taxi.cue" && test -f "$T/crazytaxi/dc/disc/disc (Track 1).bin" && test -f "$T/crazytaxi/dc/disc/data3.bin"
test -f "$T/other.bin"
# the disc as a .chd, one file: taken by its name, at the install folder's top or in a folder of it. Another game's
# .chd beside it stays
rm -rf "$T/crazytaxi/dc" "$T/install"
mkdir -p "$T/install/discs"
touch "$T/install/Crazy Taxi (Europe).chd" "$T/install/discs/Sonic Adventure (Europe).chd"
plan
grep -q "plan: 1 files" "$T/plan"
plan install
test -f "$T/crazytaxi/dc/disc/Crazy Taxi (Europe).chd"
test -f "$T/install/discs/Sonic Adventure (Europe).chd"
rm -rf "$T/crazytaxi/dc"
touch "$T/install/discs/crazy taxi.CHD"
plan install
test -f "$T/crazytaxi/dc/disc/crazy taxi.CHD"
test -f "$T/install/discs/Sonic Adventure (Europe).chd"
# the NAOMI's BIOS set serves every game that takes it: it is copied and the install folder's stays, so that Chaos
# Field or Border Down installed first leave it there for Crazy Taxi
rm -rf "$T/crazytaxi" "$T/chaosfield" "$T/borderdown" "$T/install"
mkdir -p "$T/install"
echo bios > "$T/install/naomi.zip"
touch "$T/install/crzytaxi.zip" "$T/install/gdl-0025.chd" "$T/install/cfield.zip" "$T/install/gdl-0023a.chd" \
      "$T/install/bdrdown.zip"
other() { "$T/insttest" "$T" "$1" "$1" "$T/tools" install > "$T/plan"; }
other chaosfield
cmp -s "$T/install/naomi.zip" "$T/chaosfield/naomi.zip"
other borderdown
cmp -s "$T/install/naomi.zip" "$T/borderdown/naomi.zip"
plan install
grep -q "plan: 2 files" "$T/plan"
cmp -s "$T/install/naomi.zip" "$T/crazytaxi/arcade/naomi.zip"
test ! -e "$T/install/crzytaxi.zip"             # its own file is moved as before
plan
grep -q "plan: 0 files" "$T/plan"               # the set that stayed is not taken a second time
