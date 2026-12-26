#!/bin/bash
# cursedcastilla_install.sh - the host check of Cursed Castilla's install rules (install.c): the plan Config makes for
# the folder Steam's console downloads (data.win with Cursed_Castilla.exe beside it: data.win alone goes to the game's
# folder), for game.droid made already (by its size), for another GameMaker game's data.win (no Cursed_Castilla.exe
# beside it), for another build's (another size) and for Maldita Castilla's game.droid (another size), which both stay in the install folder. The stand-in
# files are sparse: no game data. Status 0 when every plan is as meant.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/ccinst.XXXXXX")
trap 'rm -rf "$T"' EXIT
fail() { echo "cursedcastilla_install: FAILED: $*"; exit 1; }
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir "$T/tools"
plan() { "$T/insttest" "$T/$1" cursedcastilla cursedcastilla "$T/tools" ${2:-} > "$T/$1.out" 2>&1; }
# Steam's download: data.win is taken, the program and the rest stay
S=install/depot_534291
mkdir -p "$T/steam/$S"
truncate -s 103818127 "$T/steam/$S/data.win"
echo x > "$T/steam/$S/Cursed_Castilla.exe"; echo x > "$T/steam/$S/options.ini"
plan steam install
grep -q '^plan: 1 files, .*complete 1' "$T/steam.out" || fail "steam: $(head -n 1 "$T/steam.out")"
grep -qxF "  /$S/data.win -> /cursedcastilla/data.win" "$T/steam.out" || fail "steam: data.win not in the plan"
[ -f "$T/steam/cursedcastilla/data.win" ] || fail "steam: data.win not installed"
[ -f "$T/steam/$S/Cursed_Castilla.exe" ] || fail "steam: the program was taken"
# in place already: nothing to do, complete
plan steam
grep -q '^plan: 0 files, .*complete 1' "$T/steam.out" || fail "in place: $(head -n 1 "$T/steam.out")"
# game.droid made already
mkdir -p "$T/droid/install"
truncate -s 103818255 "$T/droid/install/game.droid"
plan droid install
grep -q '^plan: 1 files, .*complete 1' "$T/droid.out" || fail "droid: $(head -n 1 "$T/droid.out")"
[ -f "$T/droid/cursedcastilla/game.droid" ] || fail "droid: game.droid not installed"
# another GameMaker game's data.win, another build's beside the program, and Maldita Castilla's game.droid: not this
# game's
mkdir -p "$T/other/install/am2r" "$T/other/install/steamapps"
truncate -s 103818127 "$T/other/install/am2r/data.win"
truncate -s 104000000 "$T/other/install/steamapps/data.win"; echo x > "$T/other/install/steamapps/Cursed_Castilla.exe"
truncate -s 49439338 "$T/other/install/game.droid"
plan other install
grep -q '^plan: 0 files, .*complete 0' "$T/other.out" || fail "other: $(head -n 1 "$T/other.out")"
[ -f "$T/other/install/am2r/data.win" ] && [ -f "$T/other/install/game.droid" ] || fail "other: a file left the install folder"
[ ! -e "$T/other/cursedcastilla/data.win" ] && [ ! -e "$T/other/cursedcastilla/game.droid" ] || fail "other: a file was installed"
grep -q 'download_depot 534290 534291 8142126060031850682' "$T/other.out" || fail "the text does not name the build"
echo "cursedcastilla_install: ok"
