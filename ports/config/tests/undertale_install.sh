#!/bin/bash
# undertale_install.sh - the host check of Undertale's install rules (install.c): the plan Config makes for the
# installed Windows game (data.win and the music beside it: both go to the game's folder, the program stays), for the
# Linux version's assets folder (game.unx), for the pair the first start makes (game.droid and undertale.apk), which
# also counts as in place, and for another GameMaker game's data.win and another game's music, which stay in the
# install folder. The stand-in files are empty: no game data. Status 0 when every plan is as meant.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/utinst.XXXXXX")
trap 'rm -rf "$T"' EXIT
fail() { echo "undertale_install: FAILED: $*"; exit 1; }
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir "$T/tools"
plan() { "$T/insttest" "$T/$1" undertale undertale "$T/tools" ${2:-} > "$T/$1.out" 2>&1; }
music() { for f in mus_story mus_zz_megalovania snd_ballchime; do echo x > "$1/$f.ogg"; done; }
# the installed Windows game: data.win and the music are taken, the program and the rest stay
S=install/Undertale
mkdir -p "$T/win/$S"
echo x > "$T/win/$S/data.win"; echo x > "$T/win/$S/UNDERTALE.exe"; echo x > "$T/win/$S/options.ini"
music "$T/win/$S"
plan win install
grep -q '^plan: 4 files, .*complete 1' "$T/win.out" || fail "win: $(head -n 1 "$T/win.out")"
grep -qxF "  /$S/data.win -> /undertale/data.win" "$T/win.out" || fail "win: data.win not in the plan"
grep -qxF "  /$S/mus_story.ogg -> /undertale/mus_story.ogg" "$T/win.out" || fail "win: the music not in the plan"
[ -f "$T/win/undertale/data.win" ] && [ -f "$T/win/undertale/mus_zz_megalovania.ogg" ] || fail "win: not installed"
[ -f "$T/win/$S/UNDERTALE.exe" ] || fail "win: the program was taken"
# in place already: nothing to do, complete
plan win
grep -q '^plan: 0 files, .*complete 1' "$T/win.out" || fail "in place: $(head -n 1 "$T/win.out")"
# the Linux version: game.unx in its assets folder
S=install/UNDERTALE/assets
mkdir -p "$T/linux/$S"
echo x > "$T/linux/$S/game.unx"
music "$T/linux/$S"
plan linux install
grep -q '^plan: 4 files, .*complete 1' "$T/linux.out" || fail "linux: $(head -n 1 "$T/linux.out")"
[ -f "$T/linux/undertale/game.unx" ] && [ -f "$T/linux/undertale/mus_story.ogg" ] || fail "linux: not installed"
# what the first start makes, copied from another card, and in place
mkdir -p "$T/made/install"
echo x > "$T/made/install/game.droid"; echo x > "$T/made/install/undertale.apk"
plan made install
grep -q '^plan: 2 files, .*complete 1' "$T/made.out" || fail "made: $(head -n 1 "$T/made.out")"
[ -f "$T/made/undertale/game.droid" ] && [ -f "$T/made/undertale/undertale.apk" ] || fail "made: not installed"
plan made
grep -q '^plan: 0 files, .*complete 1' "$T/made.out" || fail "made, in place: $(head -n 1 "$T/made.out")"
# another GameMaker game's data.win and game.droid, and another game's music: not this game's
mkdir -p "$T/other/install/am2r" "$T/other/install/music"
echo x > "$T/other/install/am2r/data.win"; echo x > "$T/other/install/am2r/song.ogg"
echo x > "$T/other/install/game.droid"; echo x > "$T/other/install/music/track02.ogg"
plan other install
grep -q '^plan: 0 files, .*complete 0' "$T/other.out" || fail "other: $(head -n 1 "$T/other.out")"
[ -f "$T/other/install/am2r/data.win" ] && [ -f "$T/other/install/game.droid" ] || fail "other: a file left the install folder"
[ ! -e "$T/other/undertale/data.win" ] && [ ! -e "$T/other/undertale/game.droid" ] || fail "other: a file was installed"
echo "undertale_install: ok"
