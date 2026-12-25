#!/bin/bash
# Virtua Tennis 2's install rule, on made-up files: the GD-ROM's dump and the set's zip, both needed, into the game's
# folder as they are.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/vt2inst.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir -p "$T/install" "$T/tools"
plan() { "$T/insttest" "$T" "$1" "$1" "$T/tools" "${@:2}" > "$T/plan"; }
touch "$T/install/gds-0015a.chd"
plan virtuatennis2
grep -q "complete 0, missing 'vtennis2.zip'" "$T/plan"
touch "$T/install/vtennis2.zip"
plan virtuatennis2 install
grep -q "complete 1, missing ''" "$T/plan"
test -f "$T/virtuatennis2/gds-0015a.chd"
test -f "$T/virtuatennis2/vtennis2.zip"
# another game's GD-ROM is not taken for it
rm -rf "$T/virtuatennis2" "$T/install"/*
touch "$T/install/gds-0011.chd" "$T/install/vtennis2.zip"
plan virtuatennis2
grep -q "complete 0, missing 'gds-0015a.chd'" "$T/plan"
