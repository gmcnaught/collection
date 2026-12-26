#!/bin/bash
# Virtua Fighter 4 FT's install rule, on made-up files: the GD-ROM's dump and the set's zip, both needed, into the game's
# folder as they are.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/vf4inst.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir -p "$T/install" "$T/tools"
plan() { "$T/insttest" "$T" "$1" "$1" "$T/tools" "${@:2}" > "$T/plan"; }
touch "$T/install/gds-0036f.chd"
plan virtuafighter4
grep -q "complete 0, missing 'vf4tuned.zip'" "$T/plan"
touch "$T/install/vf4tuned.zip"
plan virtuafighter4 install
grep -q "complete 1, missing ''" "$T/plan"
test -f "$T/virtuafighter4/gds-0036f.chd"
test -f "$T/virtuafighter4/vf4tuned.zip"
# another game's GD-ROM is not taken for it
rm -rf "$T/virtuafighter4" "$T/install"/*
touch "$T/install/gds-0011.chd" "$T/install/vf4tuned.zip"
plan virtuafighter4
grep -q "complete 0, missing 'gds-0036f.chd'" "$T/plan"
