#!/bin/bash
# pins.sh - the daemon's wait before a game's start (ports/launcher/pinedrad.sh, pins_wait): for the engine while it
# downloads and unpacks that game's pinned programs, by the engine's lock. And its wait before any program's start
# while the engine updates Pinedra (update_wait), by that lock. The functions are taken out of the daemon's file
# and run with a log made up here. Status 0 when every case does what is expected.
set -u
D=$(cd "$(dirname "$0")/../../launcher" && pwd)
eval "$(sed -n '/^pins_wait() {/,/^}$/p' "$D/pinedrad.sh")"
declare -F pins_wait > /dev/null || { echo "pins_wait: not found in pinedrad.sh"; exit 1; }
eval "$(sed -n '/^update_wait() {/,/^}$/p' "$D/pinedrad.sh")"
declare -F update_wait > /dev/null || { echo "update_wait: not found in pinedrad.sh"; exit 1; }
T=$(mktemp -d "${TMPDIR:-/tmp}/pins.XXXXXX")
L=/tmp/pinedra_pinned.pinstest.lock
trap 'rm -rf "$T"; rm -f "$L"' EXIT
LOGF=$T/log
log() { echo "$*" >> "$LOGF"; }
fail=0
ok() { echo "ok    $1"; }
bad() { echo "FAIL  $1"; fail=1; }
is() { if [ "$2" = "$3" ]; then ok "$1"; else bad "$1: \"$2\", expected \"$3\""; fi; }
ms() { echo $(( ($2 - $1) / 1000000 )); }

rm -f "$L"; : > "$LOGF"
t0=$(date +%s%N); pins_wait pinstest; t1=$(date +%s%N)
is "the engine never ran for the folder: no wait, no line" "$(( $(ms $t0 $t1) < 300 )) $(wc -c < "$LOGF" | tr -d ' ')" "1 0"
: > "$L"
t0=$(date +%s%N); pins_wait pinstest; t1=$(date +%s%N)
is "a lock nobody holds: no wait, no line" "$(( $(ms $t0 $t1) < 300 )) $(wc -c < "$LOGF" | tr -d ' ')" "1 0"
( flock 8; sleep 1.2 ) 8> "$L" &
sleep 0.3
t0=$(date +%s%N); pins_wait pinstest; t1=$(date +%s%N)
wait
is "the engine at work: the start waits for its end" "$(( $(ms $t0 $t1) >= 600 ))" 1
grep -q "pinstest: its programs are being unpacked, the start waits" "$LOGF" && ok "and the log says so" || bad "the log: $(cat "$LOGF")"
grep -q "still being unpacked" "$LOGF" && bad "a wait that ended in time was logged as too long" || ok "no line about a wait too long"
# the engine's own lock is the one waited for: its program holds it while it works (pinedra_engine.py, pinned)
grep -q 'open("/tmp/pinedra_pinned.%s.lock" % d, "w")' "$D/pinedra_engine.py" && ok "the engine's lock has this name" \
    || bad "pinedra_engine.py does not open /tmp/pinedra_pinned.DIR.lock"
grep -q '^        pins_wait "\$dir"$' "$D/pinedrad.sh" && ok "run_game waits before the program" || bad "run_game does not call pins_wait"

# Pinedra's own update: the engine's lock (/tmp/pinedra_update.lock on the MiSTer, one of this test's here)
U=$T/update.lock
: > "$LOGF"
t0=$(date +%s%N); update_wait "$U"; t1=$(date +%s%N)
is "no update ever ran: no wait, no line" "$(( $(ms $t0 $t1) < 300 )) $(wc -c < "$LOGF" | tr -d ' ')" "1 0"
( flock 8; sleep 1.2 ) 8> "$U" &
sleep 0.3
t0=$(date +%s%N); update_wait "$U"; t1=$(date +%s%N)
wait
is "the engine updates Pinedra: the start waits for its end" "$(( $(ms $t0 $t1) >= 600 ))" 1
grep -q "Pinedra is being updated, the start waits" "$LOGF" && ok "and the log says so" || bad "the log: $(cat "$LOGF")"
: > "$LOGF"
t0=$(date +%s%N); update_wait "$U"; t1=$(date +%s%N)
is "the lock an update left: no wait, no line" "$(( $(ms $t0 $t1) < 300 )) $(wc -c < "$LOGF" | tr -d ' ')" "1 0"
grep -q '"/tmp/pinedra_update.lock", "w")' "$D/pinedra_engine.py" && ok "the engine's lock has this name" \
    || bad "pinedra_engine.py does not open /tmp/pinedra_update.lock"
grep -q '^        update_wait$' "$D/pinedrad.sh" && ok "run_game waits before the program" || bad "run_game does not call update_wait"
exit $fail
