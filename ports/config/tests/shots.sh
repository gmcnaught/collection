#!/bin/bash
# shots.sh - which screenshots of MiSTer's main program the daemon replaces with the core's picture, and where they go
# (ports/launcher/pinedrad.sh: ours, shot_one, taken out of the daemon's file). A made up pinedra_shot.py stands in for
# the copy of the core's memory. Status 0 when every case ends as expected.
set -u
D=$(cd "$(dirname "$0")/../../launcher" && pwd)
T=$(mktemp -d "${TMPDIR:-/tmp}/shots.XXXXXX")
trap 'rm -rf "$T"' EXIT
for f in lookup ours shot_one; do
    eval "$(sed -n "/^$f() {\$/,/^}\$/p" "$D/pinedrad.sh")"
    declare -F $f > /dev/null || { echo "$f: not found in pinedrad.sh"; exit 1; }
done
PND=$T/pnd TABLE=$T/pnd/cores.txt USERS=$T/pnd/cores.d SHOTS=$T/shots
mkdir -p "$USERS" "$PND/maldita"
printf 'p_Game|maldita|run|pinedra/es2core/Pinedra ES2\n' > "$TABLE"
printf '#!/bin/sh\n' > "$PND/maldita/run.sh"; chmod +x "$PND/maldita/run.sh"
printf 'p_Mine|games/mine/run.sh\n' > "$USERS/mine.txt"
printf 'import sys\nopen(sys.argv[1], "w").write("core")\n' > "$PND/pinedra_shot.py"
corename() { echo "$NAME"; }
log() { :; }
fail=0
shot() {                                # shot CORENAME FOLDER EXPECTED-FOLDER EXPECTED-CONTENT TEXT
    local got
    NAME=$1
    rm -rf "$SHOTS"; mkdir -p "$SHOTS/$2"; echo main > "$SHOTS/$2/a.png"
    shot_one "$SHOTS/$2/a.png"
    got=$(cat "$SHOTS/$3/a.png" 2> /dev/null)
    if [ "$got" = "$4" ]; then echo "ok      $5"; else echo "FAILED  $5: '$got' in $3, expected '$4'"; fail=1; fi
}
shot "p_Game" "p_Game" "Game" core                      "a game: the core's picture, in the game's folder"
shot "p_Mine" "p_Mine" "Mine" core                      "a program of cores.d"
shot "Pinedra ES2" "Pinedra ES2" "Pinedra ES2" core     "the ES2 profile's core under its own name"
shot "Pinedra" "Pinedra" "Pinedra" core                 "the GL core under its own name"
shot "SNES" "SNES" "SNES" main                          "another core: main's picture stays"
exit $fail
