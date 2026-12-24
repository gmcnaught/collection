#!/bin/bash
# MechWarrior 2's install rules, on made-up files: the CD image's sheet with the files it names, whatever their names, and
# the PowerVR edition's two files, told from the other editions' by their sizes.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/mw2inst.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir -p "$T/install" "$T/tools"
plan() { "$T/insttest" "$T" mw2 mw2 "$T/tools" "$@" > "$T/plan"; }
sized() { dd if=/dev/zero of="$2" bs=1 count=0 seek="$1" 2> /dev/null; }    # (a sparse file)
# the CD's image alone: not whole
printf 'FILE "MECH2.BIN" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n' > "$T/install/MECH2.CUE"
touch "$T/install/MECH2.BIN"
plan
grep -q "complete 0, missing '" "$T/plan"
# the DOS CD's own MW2.PRJ is not the PowerVR edition's
sized 21893380 "$T/install/MW2.PRJ"
plan
grep -q "complete 0, missing '" "$T/plan"
# all of them, the edition's files in a folder of their own and in other cases
rm "$T/install/MW2.PRJ"
mkdir "$T/install/PowerVR"
sized 47688466 "$T/install/PowerVR/mw2.prj"
sized 5456 "$T/install/PowerVR/SKYGND.PAR"
plan install
grep -q "complete 1, missing ''" "$T/plan"
test -f "$T/mw2/disc/MECH2.CUE"
test -f "$T/mw2/disc/MECH2.BIN"
ls "$T/mw2/3d/pvr" | grep -qx MW2.PRJ
ls "$T/mw2/3d/pvr" | grep -qx skygnd.par
# a dump with a file a track, under names that don't say the game
rm -rf "$T/mw2" "$T/install"/*
printf 'FILE "track01.bin" BINARY\n  TRACK 01 MODE1/2352\nFILE "track02.bin" BINARY\n  TRACK 02 AUDIO\n' \
    > "$T/install/MechWarrior 2 - 31st Century Combat (USA).cue"
touch "$T/install/track01.bin" "$T/install/track02.bin"
sized 47688466 "$T/install/MW2.PRJ"
sized 5456 "$T/install/skygnd.par"
plan install
grep -q "complete 1, missing ''" "$T/plan"
test -f "$T/mw2/disc/track01.bin"
test -f "$T/mw2/disc/track02.bin"
# another game's image is not taken for it
rm -rf "$T/mw2" "$T/install"/*
printf 'FILE "QUAKE.BIN" BINARY\n  TRACK 01 MODE1/2352\n' > "$T/install/QUAKE.CUE"
touch "$T/install/QUAKE.BIN"
plan install
test ! -e "$T/mw2/disc"
