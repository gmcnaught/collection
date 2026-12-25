#!/bin/bash
# donutdodo_install.sh - the host check of Donut Dodo's install rule (install.c): DonutDodo.pck with the right SHA-256 is
# found in a folder and under another spelling, and goes to the top of the game's folder under its own name; one with
# another content or another size and one inside a .7z stay in the install folder, and the window's text says which version
# is needed.
# The stand-in files are made up: no game data. insttest is built twice, with the game's own sum, which no stand-in has,
# and with the stand-in's. Status 0 when every plan is as meant.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/donutdodo.XXXXXX")
trap 'rm -rf "$T"' EXIT
fail() { echo "donutdodo_install: FAILED: $*"; exit 1; }
truncate -s 32821568 "$T/good"
SUM=$(sha256sum < "$T/good" | cut -d' ' -f1)
${CC:-cc} -O1 -w -o "$T/game" tests/insttest.c tr1psx.c -lpthread
${CC:-cc} -O1 -w -DDONUTDODO_SHA256="\"$SUM\"" -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir "$T/tools"
# 7zr's listing of an archive that holds the file, whatever the archive
cat > "$T/tools/7zr" << 'EOF'
#!/bin/sh
printf 'Path = DonutDodo.pck\nSize = 32821568\n\n'
EOF
chmod +x "$T/tools/7zr"
plan() { "${3:-$T/insttest}" "$T/$1" donutdodo donutdodo "$T/tools" ${2:-} > "$T/$1.out" 2>&1; }
stays() {                               # stays CASE FILE: not in the plan, still in the install folder
    grep -q "^plan: 0 files, .*complete 0, missing 'donutdodo.pck'" "$T/$1.out" || fail "$1: $(head -n 1 "$T/$1.out")"
    [ -f "$T/$1/install/$2" ] || fail "$1: the file left the install folder"
    [ ! -e "$T/$1/donutdodo/DonutDodo.pck" ] || fail "$1: the file was installed"
}
# the right file, in the folder it comes in
mkdir -p "$T/right/install/DonutDodo/gamedata"
cp "$T/good" "$T/right/install/DonutDodo/gamedata/DonutDodo.pck"; echo x > "$T/right/install/DonutDodo/gamedata/other.txt"
plan right install
grep -q '^plan: 1 files, .*complete 1' "$T/right.out" || fail "right: $(head -n 1 "$T/right.out")"
[ "$(sha256sum < "$T/right/donutdodo/DonutDodo.pck" | cut -d' ' -f1)" = "$SUM" ] || fail "right: not installed whole"
[ ! -e "$T/right/install/DonutDodo/gamedata/DonutDodo.pck" ] || fail "right: still in the install folder"
[ -f "$T/right/install/DonutDodo/gamedata/other.txt" ] || fail "right: another file was taken"
# in place already: nothing to do
plan right
grep -q '^plan: 0 files, .*complete 1' "$T/right.out" || fail "in place: $(head -n 1 "$T/right.out")"
# in small letters: installed under the name the start script opens
mkdir -p "$T/small/install"; cp "$T/good" "$T/small/install/donutdodo.pck"
plan small install
ls "$T/small/donutdodo" | grep -qx 'DonutDodo.pck' || fail "small letters: not installed as DonutDodo.pck"
# the right file beside another version's: the right one is taken, whichever is found first
mkdir -p "$T/two/install/a" "$T/two/install/b" "$T/two/install/c"
for d in a c; do { echo other; tail -c +7 "$T/good"; } > "$T/two/install/$d/DonutDodo.pck"; done
cp "$T/good" "$T/two/install/b/DonutDodo.pck"
plan two install
[ "$(sha256sum < "$T/two/donutdodo/DonutDodo.pck" | cut -d' ' -f1)" = "$SUM" ] || fail "two versions: the wrong one was taken"
[ -f "$T/two/install/a/DonutDodo.pck" ] && [ -f "$T/two/install/c/DonutDodo.pck" ] || fail "two versions: the other one left"
# the same size, another content
mkdir -p "$T/content/install"
cp "$T/two/install/a/DonutDodo.pck" "$T/content/install/DonutDodo.pck"
plan content install
stays content DonutDodo.pck
grep -q 'Only version 1.39 works' "$T/content.out" || fail "the text does not say which version is needed"
# another size: not the rule's at all, whatever its sum
mkdir -p "$T/size/install"
truncate -s 32821567 "$T/size/install/DonutDodo.pck"
plan size install
stays size DonutDodo.pck
# the game's own sum: no stand-in has it
mkdir -p "$T/own/install"; cp "$T/good" "$T/own/install/DonutDodo.pck"
plan own install "$T/game"
stays own DonutDodo.pck
# inside an archive: not taken
mkdir -p "$T/packed/install"; echo x > "$T/packed/install/game.7z"
plan packed install
stays packed game.7z
echo "donutdodo_install: ok"
