#!/bin/bash
# cashcowdx_install.sh - the host check of Cash Cow DX's install rule (install.c): CashCowDX.pck with the right SHA-256 is
# found in a folder and under another spelling, and goes to the top of the game's folder under its own name; one with
# another content or another size and one inside a .7z stay in the install folder, and the window's text says which version is needed.
# The Steam release's file, of its own size and sum, is taken as GOG's is; each size goes with its own sum alone.
# The stand-in files are made up: no game data. insttest is built twice, with the game's own sums, which no stand-in has,
# and with the stand-ins'. Status 0 when every plan is as meant.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/cashcowdx.XXXXXX")
trap 'rm -rf "$T"' EXIT
fail() { echo "cashcowdx_install: FAILED: $*"; exit 1; }
truncate -s 24861488 "$T/good"
SUM=$(sha256sum < "$T/good" | cut -d' ' -f1)
{ echo steam; tail -c +7 "$T/good"; truncate -s 64 "$T/pad"; cat "$T/pad"; } > "$T/steam"       # 64 bytes longer
[ "$(wc -c < "$T/steam")" = 24861552 ] || fail "the Steam stand-in's size"
SSUM=$(sha256sum < "$T/steam" | cut -d' ' -f1)
${CC:-cc} -O1 -w -o "$T/game" tests/insttest.c tr1psx.c -lpthread
${CC:-cc} -O1 -w -DCASHCOWDX_SHA256="\"$SUM\"" -DCASHCOWDX_STEAM_SHA256="\"$SSUM\"" -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
# each size with the other's sum: neither stand-in may pass
${CC:-cc} -O1 -w -DCASHCOWDX_SHA256="\"$SSUM\"" -DCASHCOWDX_STEAM_SHA256="\"$SUM\"" -o "$T/crossed" tests/insttest.c tr1psx.c -lpthread
mkdir "$T/tools"
# 7zr's listing of an archive that holds the file, whatever the archive
cat > "$T/tools/7zr" << 'EOF'
#!/bin/sh
printf 'Path = CashCowDX.pck\nSize = 24861488\n\n'
EOF
chmod +x "$T/tools/7zr"
plan() { "${3:-$T/insttest}" "$T/$1" cashcowdx cashcowdx "$T/tools" ${2:-} > "$T/$1.out" 2>&1; }
stays() {                               # stays CASE FILE: not in the plan, still in the install folder
    grep -q "^plan: 0 files, .*complete 0, missing 'cashcowdx.pck'" "$T/$1.out" || fail "$1: $(head -n 1 "$T/$1.out")"
    [ -f "$T/$1/install/$2" ] || fail "$1: the file left the install folder"
    [ ! -e "$T/$1/cashcowdx/CashCowDX.pck" ] || fail "$1: the file was installed"
}
# the right file, in the folder it comes in
mkdir -p "$T/right/install/data/noarch/game"
cp "$T/good" "$T/right/install/data/noarch/game/CashCowDX.pck"; echo x > "$T/right/install/data/noarch/game/other.txt"
plan right install
grep -q '^plan: 1 files, .*complete 1' "$T/right.out" || fail "right: $(head -n 1 "$T/right.out")"
[ "$(sha256sum < "$T/right/cashcowdx/CashCowDX.pck" | cut -d' ' -f1)" = "$SUM" ] || fail "right: not installed whole"
[ ! -e "$T/right/install/data/noarch/game/CashCowDX.pck" ] || fail "right: still in the install folder"
[ -f "$T/right/install/data/noarch/game/other.txt" ] || fail "right: another file was taken"
# in place already: nothing to do
plan right
grep -q '^plan: 0 files, .*complete 1' "$T/right.out" || fail "in place: $(head -n 1 "$T/right.out")"
# in small letters: installed under the name the start script opens
mkdir -p "$T/small/install"; cp "$T/good" "$T/small/install/cashcowdx.pck"
plan small install
ls "$T/small/cashcowdx" | grep -qx 'CashCowDX.pck' || fail "small letters: not installed as CashCowDX.pck"
# the right file beside another version's: the right one is taken, whichever is found first
mkdir -p "$T/two/install/a" "$T/two/install/b" "$T/two/install/c"
for d in a c; do { echo other; tail -c +7 "$T/good"; } > "$T/two/install/$d/CashCowDX.pck"; done
cp "$T/good" "$T/two/install/b/CashCowDX.pck"
plan two install
[ "$(sha256sum < "$T/two/cashcowdx/CashCowDX.pck" | cut -d' ' -f1)" = "$SUM" ] || fail "two versions: the wrong one was taken"
[ -f "$T/two/install/a/CashCowDX.pck" ] && [ -f "$T/two/install/c/CashCowDX.pck" ] || fail "two versions: the other one left"
# the same size, another content
mkdir -p "$T/content/install"
cp "$T/two/install/a/CashCowDX.pck" "$T/content/install/CashCowDX.pck"
plan content install
stays content CashCowDX.pck
grep -q 'Only the version this port was made' "$T/content.out" || fail "the text does not say which version is needed"
# another size: not the rule's at all, whatever its sum
mkdir -p "$T/size/install"
truncate -s 24861487 "$T/size/install/CashCowDX.pck"
plan size install
stays size CashCowDX.pck
# the game's own sum: no stand-in has it
mkdir -p "$T/own/install"; cp "$T/good" "$T/own/install/CashCowDX.pck"
plan own install "$T/game"
stays own CashCowDX.pck
# the Steam release's file: taken as GOG's is, under the same name
mkdir -p "$T/steamok/install/Cash Cow DX"
cp "$T/steam" "$T/steamok/install/Cash Cow DX/CashCowDX.pck"; echo x > "$T/steamok/install/Cash Cow DX/CashCowDX.exe"
plan steamok install
grep -q '^plan: 1 files, .*complete 1' "$T/steamok.out" || fail "steam: $(head -n 1 "$T/steamok.out")"
[ "$(sha256sum < "$T/steamok/cashcowdx/CashCowDX.pck" | cut -d' ' -f1)" = "$SSUM" ] || fail "steam: not installed whole"
[ ! -e "$T/steamok/install/Cash Cow DX/CashCowDX.pck" ] || fail "steam: still in the install folder"
[ -f "$T/steamok/install/Cash Cow DX/CashCowDX.exe" ] || fail "steam: another file was taken"
plan steamok
grep -q '^plan: 0 files, .*complete 1' "$T/steamok.out" || fail "steam, in place: $(head -n 1 "$T/steamok.out")"
# Steam's size, another content
mkdir -p "$T/steamother/install"
{ echo other; tail -c +7 "$T/steam"; } > "$T/steamother/install/CashCowDX.pck"
plan steamother install
stays steamother CashCowDX.pck
# Steam's size with the game's own sums
mkdir -p "$T/steamown/install"; cp "$T/steam" "$T/steamown/install/CashCowDX.pck"
plan steamown install "$T/game"
stays steamown CashCowDX.pck
# each size goes with its own sum alone
for c in good steam; do
    mkdir -p "$T/x$c/install"; cp "$T/$c" "$T/x$c/install/CashCowDX.pck"
    plan "x$c" install "$T/crossed"
    stays "x$c" CashCowDX.pck
done
# both releases' files: one is installed, the other stays
mkdir -p "$T/both/install/gog" "$T/both/install/steam"
cp "$T/good" "$T/both/install/gog/CashCowDX.pck"; cp "$T/steam" "$T/both/install/steam/CashCowDX.pck"
plan both install
grep -q '^plan: 1 files, .*complete 1' "$T/both.out" || fail "both: $(head -n 1 "$T/both.out")"
B=$(sha256sum < "$T/both/cashcowdx/CashCowDX.pck" | cut -d' ' -f1)
[ "$B" = "$SUM" ] || [ "$B" = "$SSUM" ] || fail "both: neither file was installed whole"
[ "$(ls "$T/both/install/gog" "$T/both/install/steam" | grep -c 'CashCowDX.pck')" = 1 ] || fail "both: not one of the two left"
# inside an archive: not taken
mkdir -p "$T/packed/install"; echo x > "$T/packed/install/game.7z"
plan packed install
stays packed game.7z
echo "cashcowdx_install: ok"
