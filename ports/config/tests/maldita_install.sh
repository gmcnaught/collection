#!/bin/bash
# maldita_install.sh - the host check of Maldita Castilla's install rules (install.c): the plan Config makes for
# the game's folder of its MiSTer release copied whole (mygame.apk, and game.droid in saves/), for one file of the
# two alone (not complete), and for a file of another size, which stays in the install folder. The stand-in files are
# sparse: no game data. Status 0 when every plan is as meant.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/mcinst.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir "$T/tools"
plan() { "$T/insttest" "$T/$1" maldita maldita "$T/tools" ${2:-} > "$T/$1.out" 2>&1; }
G=install/gmloader
mkdir -p "$T/whole/$G/saves" "$T/one/install" "$T/wrong/install"
truncate -s 2219310 "$T/whole/$G/mygame.apk"
truncate -s 49439338 "$T/whole/$G/saves/game.droid"
echo x > "$T/whole/$G/gmloader"
plan whole install
grep -q '^plan: 2 files, .*complete 1' "$T/whole.out"
grep -qxF "  /$G/mygame.apk -> /maldita/mygame.apk" "$T/whole.out"
grep -qxF "  /$G/saves/game.droid -> /maldita/game.droid" "$T/whole.out"
test -f "$T/whole/maldita/mygame.apk"
test -f "$T/whole/maldita/game.droid"
truncate -s 49439338 "$T/one/install/game.droid"
plan one
grep -q '^plan: .*complete 0' "$T/one.out"
truncate -s 2219310 "$T/wrong/install/mygame.apk"
truncate -s 1000000 "$T/wrong/install/game.droid"
plan wrong install
grep -q '^plan: .*complete 0' "$T/wrong.out"
test -f "$T/wrong/install/game.droid"
test ! -f "$T/wrong/maldita/game.droid"
echo "maldita_install: ok"
