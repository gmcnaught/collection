#!/bin/bash
# KOF Neowave's install rule, on made-up files: the arcade game's ROM set as MAME names it, into the data folder as
# it is; nothing else of the install folder.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/kofnwinst.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir -p "$T/install" "$T/tools"
plan() { "$T/insttest" "$T" kofneowave kofneowave "$T/tools" "$@" > "$T/plan"; }
# the Japanese version's set alone, and another game's: nothing to take
touch "$T/install/kofnwj.zip" "$T/install/kofxi.zip"
plan
grep -q "plan: 0 files" "$T/plan"
# the set, in another case
touch "$T/install/KOFNW.ZIP"
plan install
grep -q "plan: 1 files" "$T/plan"
test -f "$T/kofneowave/kofnw.zip"
test ! -e "$T/kofneowave/kofnwj.zip"
