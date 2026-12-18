#!/bin/bash
# celeste_install.sh - the host check of Celeste's install rules (install.c): the plans Config makes for
# itch.io's Linux download's game folder (Celeste.exe of 2572800 bytes beside FNA.dll, taken whole, in
# its own layout), for Steam's Linux build (its Celeste.exe of 2573824 bytes: not taken, it starts only
# with the Steam client), for the Windows version (no FNA.dll: XNA's build, which Mono does not run), for
# the game's files loose in the install folder (not complete: the folder is taken whole, and the install
# folder, which other games share, never is) and for a game directory that has the game; then the itch.io
# folder's plan runs as Config runs it. The stand-in files are empty or sparse: no game data. Status 0
# when every plan is as meant.
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d "${TMPDIR:-/tmp}/celinst.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread || { echo "celeste_install: insttest does not build"; exit 1; }
mkdir "$T/tools"
bad=0
plan() { "$T/insttest" "$T/$1" celeste celeste "$T/tools" $2 > "$T/$1.out" 2>&1; }
# complete NAME 0|1: the plan's head says whether the full game is there
complete() {
    head -1 "$T/$1.out" | grep -q "complete $2," && echo "$1: complete $2" || { echo "FAILED: $1: $(head -1 "$T/$1.out")"; bad=1; }
}
# has NAME SRC DST: the plan moves SRC (below the install folder) to DST (below the game's directory)
has() { grep -qxF "  /install/$2 -> /celeste/$3" "$T/$1.out" || { echo "FAILED: $1: no $2 -> $3"; bad=1; }; }
# missing NAME WHAT: the plan names WHAT as missing
missing() { head -1 "$T/$1.out" | grep -q "missing '$2'," || { echo "FAILED: $1: not missing $2: $(head -1 "$T/$1.out")"; bad=1; }; }
# none NAME: the plan takes no file
none() { ! grep -q "^  /install/.* -> " "$T/$1.out" || { echo "FAILED: $1: takes files"; bad=1; }; }
# the game folder of a Linux build, its Celeste.exe of SIZE bytes
game_folder() {
    mkdir -p "$1/Content/Dialog" "$1/lib64"
    truncate -s "$2" "$1/Celeste.exe"
    for f in FNA.dll Celeste.bin.x86_64 Content/Dialog/English.txt lib64/libFNA3D.so.0; do echo x > "$1/$f"; done
}

# 1 itch.io's Linux download's folder: taken whole, in its own layout, into the game's directory
mkdir -p "$T/itch/celeste"; game_folder "$T/itch/install/Celeste" 2572800
plan itch; complete itch 1
has itch Celeste/Celeste.exe Celeste.exe; has itch Celeste/FNA.dll FNA.dll
has itch Celeste/Content/Dialog/English.txt Content/Dialog/English.txt
# 2 Steam's Linux build: not complete, missing Celeste.exe (Config installs only a complete plan)
mkdir -p "$T/steam/celeste"; game_folder "$T/steam/install/Celeste" 2573824
plan steam; complete steam 0; missing steam "Celeste.exe"
# 3 the Windows version: Celeste.exe of the right size, no FNA.dll beside it: not complete
mkdir -p "$T/windows/celeste" "$T/windows/install/Celeste/Content"
truncate -s 2572800 "$T/windows/install/Celeste/Celeste.exe"; echo x > "$T/windows/install/Celeste/Content/x.xnb"
plan windows; complete windows 0; missing windows "Celeste.exe"
# 4 the game folder's files loose in the install folder (which other games share, so not taken whole): not
#   complete, missing Content, rather than Celeste.exe alone
mkdir -p "$T/loose/celeste"; game_folder "$T/loose/install" 2572800
plan loose; complete loose 0; missing loose "Content"
# 5 a game directory that has the game: complete, nothing to do
mkdir -p "$T/there/celeste/Content" "$T/there/install"; truncate -s 2572800 "$T/there/celeste/Celeste.exe"
plan there; complete there 1; none there
# 6 the first plan run as Config runs it: the files in their places, Celeste.exe's size kept
plan itch install
tail -1 "$T/itch.out" | grep -qx "state 2, error ''" || { echo "FAILED: the install: $(tail -1 "$T/itch.out")"; bad=1; }
[ "$(stat -c %s "$T/itch/celeste/Celeste.exe" 2> /dev/null)" = 2572800 ] || { echo "FAILED: the install: Celeste.exe"; bad=1; }
[ -f "$T/itch/celeste/Content/Dialog/English.txt" ] || { echo "FAILED: the install: Content/"; bad=1; }
echo "install: $(tail -1 "$T/itch.out")"
[ $bad = 0 ] && echo "celeste_install: ok" || echo "celeste_install: FAILED"
exit $bad
