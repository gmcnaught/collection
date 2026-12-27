#!/bin/bash
# pvz_install.sh - the host check of Plants vs. Zombies' install rule (install.c): the main.pak of the Game of the Year
# Edition is known by what it holds, in a folder and under another spelling, and goes to the top of the game's folder.
# The first edition's, another game's, one that is cut off and one inside a .7z stay in the install folder.
# The stand-in files are made up: no game data. Status 0 when every plan is as meant.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/pvz.XXXXXX")
trap 'rm -rf "$T"' EXIT
fail() { echo "pvz_install: FAILED: $*"; exit 1; }
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread
mkdir "$T/tools"
# 7zr's listing of an archive that holds the file, whatever the archive
printf '#!/bin/sh\nprintf "Path = main.pak\\nSize = 45453180\\n\\n"\n' > "$T/tools/7zr"
chmod +x "$T/tools/7zr"
# pak FILE NAME...: a main.pak with these files of 4 bytes, every byte XORed with F7h
pak() {
    python3 - "$@" << 'EOF'
import struct, sys
names = [n.encode() for n in sys.argv[2:]]
b = b"\xc0\x4a\xc0\xba" + bytes(4)
for n in names:
    b += bytes([0, len(n)]) + n + struct.pack("<IQ", 4, 0)
b += b"\x80" + b"data" * len(names)
open(sys.argv[1], "wb").write(bytes(c ^ 0xF7 for c in b))
EOF
}
pak "$T/good.pak" 'images\titlescreen.jpg' 'properties\LawnStrings.txt' 'images\Zombatar_bg.jpg'
pak "$T/first.pak" 'images\titlescreen.jpg' 'properties\LawnStrings.txt'
pak "$T/other.pak" 'images\achievements.jpg' 'properties\resources.xml'
plan() { "$T/insttest" "$T/$1" pvz pvz "$T/tools" ${2:-} > "$T/$1.out" 2>&1; }
stays() {                               # stays CASE FILE: not in the plan, still in the install folder
    plan "$1" install
    grep -q "^plan: 0 files, .*complete 0, missing 'main.pak'" "$T/$1.out" || fail "$1: $(head -n 1 "$T/$1.out")"
    [ -f "$T/$1/install/$2" ] || fail "$1: the file left the install folder"
    [ ! -e "$T/$1/pvz/main.pak" ] || fail "$1: the file was installed"
}
# the right file, in the game's folder, beside others
mkdir -p "$T/right/install/Plants Vs Zombies/properties"
cp "$T/good.pak" "$T/right/install/Plants Vs Zombies/main.pak"
echo x > "$T/right/install/Plants Vs Zombies/PlantsVsZombies.exe"
plan right install
grep -q '^plan: 1 files, .*complete 1' "$T/right.out" || fail "right: $(head -n 1 "$T/right.out")"
cmp "$T/good.pak" "$T/right/pvz/main.pak" || fail "right: not installed whole"
[ -f "$T/right/install/Plants Vs Zombies/PlantsVsZombies.exe" ] || fail "right: another file was taken"
# in place already: nothing to do
plan right
grep -q '^plan: 0 files, .*complete 1' "$T/right.out" || fail "in place: $(head -n 1 "$T/right.out")"
# in capitals: installed under the name the program opens
mkdir -p "$T/capitals/install"; cp "$T/good.pak" "$T/capitals/install/MAIN.PAK"
plan capitals install
ls "$T/capitals/pvz" | grep -qx main.pak || fail "capitals: not installed as main.pak"
# beside another game's: the right one is taken, whichever is found first
mkdir -p "$T/two/install/a" "$T/two/install/b" "$T/two/install/c"
cp "$T/other.pak" "$T/two/install/a/main.pak"; cp "$T/good.pak" "$T/two/install/b/main.pak"; cp "$T/first.pak" "$T/two/install/c/main.pak"
plan two install
cmp "$T/good.pak" "$T/two/pvz/main.pak" || fail "two games: the wrong one was taken"
[ -f "$T/two/install/a/main.pak" ] && [ -f "$T/two/install/c/main.pak" ] || fail "two games: another one left"
# the first edition's, another game's, one cut off in its list of files, an empty one, one that is no such file
for c in first other cut empty text; do mkdir -p "$T/$c/install"; done
cp "$T/first.pak" "$T/first/install/main.pak"
cp "$T/other.pak" "$T/other/install/main.pak"
head -c 60 "$T/good.pak" > "$T/cut/install/main.pak"
: > "$T/empty/install/main.pak"
echo "not a pak" > "$T/text/install/main.pak"
for c in first other cut empty text; do stays $c main.pak; done
grep -q 'Game of the Year' "$T/first.out" || fail "the text does not say which edition is needed"
# inside an archive: not taken
mkdir -p "$T/packed/install"; echo x > "$T/packed/install/game.7z"
stays packed game.7z
echo "pvz_install: ok"
