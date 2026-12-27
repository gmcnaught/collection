#!/bin/bash
# barhop_install.sh - the host check of Bar Hop's install rules (install.c): the plan Config makes for PortMaster's
# barhop.port unpacked into the install folder (game.droid in assets/, the runner's libraries in lib/armeabi-v7a/, the
# 64-bit ones of the same names in lib/arm64-v8a/, which stay), for the game's data alone (not complete), and for
# another version's data, which stays. The stand-in files are sparse: no game data. Status 0 when every plan is as meant.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/bhinst.XXXXXX")
trap 'rm -rf "$T"' EXIT
fail() { echo "barhop_install: FAILED: $*"; exit 1; }
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir "$T/tools"
plan() { "$T/insttest" "$T/$1" barhop barhop "$T/tools" ${2:-} > "$T/$1.out" 2>&1; }
size() { wc -c < "$1" | tr -d ' '; }
G=install/barhop
mkdir -p "$T/whole/$G/assets" "$T/whole/$G/lib/arm64-v8a" "$T/whole/$G/lib/armeabi-v7a"
truncate -s 5270619 "$T/whole/$G/assets/game.droid"
truncate -s 8568648 "$T/whole/$G/lib/arm64-v8a/libyoyo.so"
truncate -s 247880 "$T/whole/$G/lib/arm64-v8a/liboboe.so"
truncate -s 991920 "$T/whole/$G/lib/arm64-v8a/libc++_shared.so"
truncate -s 7419460 "$T/whole/$G/lib/armeabi-v7a/libyoyo.so"
truncate -s 181928 "$T/whole/$G/lib/armeabi-v7a/liboboe.so"
truncate -s 600840 "$T/whole/$G/lib/armeabi-v7a/libc++_shared.so"
plan whole install
grep -q '^plan: 4 files, .*complete 1' "$T/whole.out" || fail "whole: $(head -n 1 "$T/whole.out")"
[ "$(size "$T/whole/barhop/game.droid")" = 5270619 ] || fail "whole: game.droid"
[ "$(size "$T/whole/barhop/lib/armeabi-v7a/libyoyo.so")" = 7419460 ] || fail "whole: libyoyo.so"
[ "$(size "$T/whole/barhop/lib/armeabi-v7a/liboboe.so")" = 181928 ] || fail "whole: liboboe.so"
[ "$(size "$T/whole/barhop/lib/armeabi-v7a/libc++_shared.so")" = 600840 ] || fail "whole: libc++_shared.so"
[ -f "$T/whole/$G/lib/arm64-v8a/libyoyo.so" ] || fail "whole: a 64-bit library was taken"
mkdir -p "$T/one/install" "$T/wrong/install"
truncate -s 5270619 "$T/one/install/game.droid"
plan one
grep -q '^plan: .*complete 0' "$T/one.out" || fail "one: $(head -n 1 "$T/one.out")"
truncate -s 1000000 "$T/wrong/install/game.droid"
plan wrong install
grep -q '^plan: .*complete 0' "$T/wrong.out" || fail "wrong: $(head -n 1 "$T/wrong.out")"
[ -f "$T/wrong/install/game.droid" ] && [ ! -e "$T/wrong/barhop/game.droid" ] || fail "wrong: another version's file was taken"
echo "barhop_install: ok"
