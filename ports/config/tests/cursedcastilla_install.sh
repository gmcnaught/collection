#!/bin/bash
# cursedcastilla_install.sh - the host check of Cursed Castilla's install rules (install.c): the plan Config makes for
# the folder Steam's console downloads (data.win goes to the game's folder, the program beside it stays), for data.win
# by itself, for game.droid made already (by its size), and for what is not this game's and stays in the install
# folder: another GameMaker game's data.win of the same size (another game's number in its header, or none), another
# build's (another size) and Maldita Castilla's game.droid (another size). The stand-in files are sparse, with the few
# bytes of the header the rule reads: no game data. Status 0 when every plan is as meant.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/ccinst.XXXXXX")
trap 'rm -rf "$T"' EXIT
fail() { echo "cursedcastilla_install: FAILED: $*"; exit 1; }
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir "$T/tools"
plan() { "$T/insttest" "$T/$1" cursedcastilla cursedcastilla "$T/tools" ${2:-} > "$T/$1.out" 2>&1; }
at() { dd of="$1" bs=1 seek="$2" conv=notrunc 2> /dev/null; }
# win FILE SIZE [NUMBER]: a stand-in data.win of that size whose header says "FORM", "GEN8", the game's number (the
# build's own unless another is given) and the time the build was made
win() {
    truncate -s "$2" "$1"
    printf 'FORM' | at "$1" 0
    printf 'GEN8' | at "$1" 8
    printf "${3:-\213\303\130\054}" | at "$1" 36
    printf '\066\016\001\130' | at "$1" 108
}
# Steam's download: data.win is taken, the program and the rest stay
S=install/depot_534291
mkdir -p "$T/steam/$S"
win "$T/steam/$S/data.win" 103818127
echo x > "$T/steam/$S/Cursed_Castilla.exe"; echo x > "$T/steam/$S/options.ini"
plan steam install
grep -q '^plan: 1 files, .*complete 1' "$T/steam.out" || fail "steam: $(head -n 1 "$T/steam.out")"
grep -qxF "  /$S/data.win -> /cursedcastilla/data.win" "$T/steam.out" || fail "steam: data.win not in the plan"
[ -f "$T/steam/cursedcastilla/data.win" ] || fail "steam: data.win not installed"
[ -f "$T/steam/$S/Cursed_Castilla.exe" ] || fail "steam: the program was taken"
# in place already: nothing to do, complete
plan steam
grep -q '^plan: 0 files, .*complete 1' "$T/steam.out" || fail "in place: $(head -n 1 "$T/steam.out")"
# data.win by itself, without the program beside it
mkdir -p "$T/alone/install"
win "$T/alone/install/data.win" 103818127
plan alone install
grep -q '^plan: 1 files, .*complete 1' "$T/alone.out" || fail "alone: $(head -n 1 "$T/alone.out")"
[ -f "$T/alone/cursedcastilla/data.win" ] || fail "alone: data.win not installed"
# game.droid made already
mkdir -p "$T/droid/install"
truncate -s 103818255 "$T/droid/install/game.droid"
plan droid install
grep -q '^plan: 1 files, .*complete 1' "$T/droid.out" || fail "droid: $(head -n 1 "$T/droid.out")"
[ -f "$T/droid/cursedcastilla/game.droid" ] || fail "droid: game.droid not installed"
# another GameMaker game's data.win of the same size (its own number, with the program's name beside it even), a file
# of the name and size that is no GameMaker data, another build's beside the program, and Maldita Castilla's
# game.droid: not this game's
mkdir -p "$T/other/install/am2r" "$T/other/install/zero" "$T/other/install/steamapps"
win "$T/other/install/am2r/data.win" 103818127 '\001\002\003\004'; echo x > "$T/other/install/am2r/Cursed_Castilla.exe"
truncate -s 103818127 "$T/other/install/zero/data.win"
win "$T/other/install/steamapps/data.win" 104000000; echo x > "$T/other/install/steamapps/Cursed_Castilla.exe"
truncate -s 49439338 "$T/other/install/game.droid"
plan other install
grep -q '^plan: 0 files, .*complete 0' "$T/other.out" || fail "other: $(head -n 1 "$T/other.out")"
[ -f "$T/other/install/am2r/data.win" ] && [ -f "$T/other/install/zero/data.win" ] && [ -f "$T/other/install/game.droid" ] ||
    fail "other: a file left the install folder"
[ ! -e "$T/other/cursedcastilla/data.win" ] && [ ! -e "$T/other/cursedcastilla/game.droid" ] || fail "other: a file was installed"
grep -q 'download_depot 534290 534291 8142126060031850682' "$T/other.out" || fail "the text does not name the build"
echo "cursedcastilla_install: ok"
