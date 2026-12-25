#!/bin/bash
# Power Stone 2's install rules, on made-up files: the image of the USA disc, version 1.000, into disc/: a .gdi or a
# .cue whatever its name, known by the header its data track starts with (IP.BIN: the product number and version),
# with the track files it names; another release's or another game's sheet stays in the install folder with its
# tracks. A .chd is taken by its name (prepare.sh checks it after the install).
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/ps2inst.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir -p "$T/install" "$T/tools"
plan() { "$T/insttest" "$T" powerstone2 powerstone2 "$T/tools" "$@" > "$T/plan"; }
# a track whose first sector (raw, 2352 bytes: the data 16 bytes in) holds a disc header: PRODUCT, VERSION
track() {
    python3 -c '
import sys
h = b"SEGA SEGAKATANA SEGA ENTERPRISES".ljust(0x40) + sys.argv[2].encode().ljust(10) + sys.argv[3].encode()
open(sys.argv[1], "wb").write(bytes(16) + h.ljust(2048) + bytes(288))' "$1" "$2" "$3"
}
# the dump's .cue and its tracks, as the Redump set names them: taken, with its tracks
C="Power Stone 2 (USA)"
printf 'REM SINGLE-DENSITY AREA\nFILE "%s (Track 1).bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\nFILE "%s (Track 2).bin" BINARY\n  TRACK 02 AUDIO\n    INDEX 00 00:00:00\n    INDEX 01 00:02:00\nREM HIGH-DENSITY AREA\nFILE "%s (Track 3).bin" BINARY\n  TRACK 03 MODE1/2352\n    INDEX 01 00:00:00\n' "$C" "$C" "$C" > "$T/install/$C.cue"
touch "$T/install/$C (Track 1).bin" "$T/install/$C (Track 2).bin"
track "$T/install/$C (Track 3).bin" T1211N V1.000
plan install
grep -q "plan: 4 files" "$T/plan"
test -f "$T/powerstone2/disc/$C.cue" && test -f "$T/powerstone2/disc/$C (Track 3).bin" &&
    test -f "$T/powerstone2/disc/$C (Track 1).bin" && test -f "$T/powerstone2/disc/$C (Track 2).bin"
# a .gdi of any name in a folder of any name, its tracks beside it: taken by its header
rm -rf "$T/powerstone2" "$T/install"
mkdir -p "$T/install/dc/ps2"
printf '3\r\n1 0 4 2352 track01.bin 0\r\n2 450 0 2352 track02.raw 0\r\n3 45000 4 2352 track03.bin 0\r\n' > "$T/install/dc/ps2/disc.gdi"
touch "$T/install/dc/ps2/track01.bin" "$T/install/dc/ps2/track02.raw"
track "$T/install/dc/ps2/track03.bin" T1211N V1.000
plan install
grep -q "plan: 4 files" "$T/plan"
test -f "$T/powerstone2/disc/disc.gdi" && test -f "$T/powerstone2/disc/track03.bin"
# another release (the Japanese disc) and another game's disc: nothing is taken, the files stay where they are
rm -rf "$T/powerstone2" "$T/install"
mkdir -p "$T/install/jp" "$T/install/other"
printf '3\n1 0 4 2352 track01.bin 0\n2 450 0 2352 track02.raw 0\n3 45000 4 2352 track03.bin 0\n' > "$T/install/jp/disc.gdi"
touch "$T/install/jp/track01.bin" "$T/install/jp/track02.raw"
track "$T/install/jp/track03.bin" T1218M V1.000
printf '3\n1 0 4 2352 track01.bin 0\n2 450 0 2352 track02.raw 0\n3 45000 4 2352 track03.bin 0\n' > "$T/install/other/disc.gdi"
touch "$T/install/other/track01.bin" "$T/install/other/track02.raw"
track "$T/install/other/track03.bin" MK-51000 V1.005
plan install
grep -q "plan: 0 files" "$T/plan"
test ! -e "$T/powerstone2/disc/disc.gdi"
test -f "$T/install/jp/disc.gdi" && test -f "$T/install/jp/track03.bin" && test -f "$T/install/other/track03.bin"
# the same release at another version, and a sheet whose track is not there
track "$T/install/jp/track03.bin" T1211N V1.001
rm -f "$T/install/other/track03.bin"
plan
grep -q "plan: 0 files" "$T/plan"
# a .chd: by its name, at the install folder's top or in a folder of it; another game's stays
rm -rf "$T/powerstone2" "$T/install"
mkdir -p "$T/install/discs"
touch "$T/install/discs/Power Stone 2 (USA).chd" "$T/install/discs/Power Stone (USA).chd"
plan install
grep -q "plan: 1 files" "$T/plan"
test -f "$T/powerstone2/disc/Power Stone 2 (USA).chd"
test -f "$T/install/discs/Power Stone (USA).chd"
