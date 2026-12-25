#!/bin/bash
# Border Down's install rule, on made-up files: the GD-ROM's dump and the set's zip, both needed, into the game's
# folder as they are.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/bdinst.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir -p "$T/install" "$T/tools"
plan() { "$T/insttest" "$T" "$1" "$1" "$T/tools" "${@:2}" > "$T/plan"; }
touch "$T/install/gdl-0023a.chd"
plan borderdown
grep -q "complete 0, missing 'bdrdown.zip'" "$T/plan"
touch "$T/install/bdrdown.zip"
plan borderdown install
grep -q "complete 1, missing ''" "$T/plan"
test -f "$T/borderdown/gdl-0023a.chd"
test -f "$T/borderdown/bdrdown.zip"
test ! -e "$T/borderdown/naomi.zip"
# the BIOS set comes along when it is there
rm -rf "$T/borderdown"
touch "$T/install/gdl-0023a.chd" "$T/install/bdrdown.zip" "$T/install/naomi.zip"
plan borderdown install
grep -q "complete 1, missing ''" "$T/plan"
test -f "$T/borderdown/naomi.zip"
# another game's GD-ROM is not taken for it
rm -rf "$T/borderdown" "$T/install"/*
touch "$T/install/gdl-0025.chd" "$T/install/bdrdown.zip"
plan borderdown
grep -q "complete 0, missing 'gdl-0023a.chd'" "$T/plan"
