#!/bin/bash
# gpu_trial.sh - the daemon's trial of the 125 MHz core (ports/launcher/pinedrad.sh: gpu_trial_due, gpu_trial,
# gpu_back, and gpu_trial_main for a game that its own MiSTer main starts) against a core made up here. The
# functions are taken out of the daemon's file. Time does not pass: sleep counts seconds, and devmem
# answers the core's frame count and clock word for that second. Status 0 when every case ends as expected.
set -u
D=$(cd "$(dirname "$0")/../../launcher" && pwd)
T=$(mktemp -d "${TMPDIR:-/tmp}/gpu-trial.XXXXXX")
trap 'rm -rf "$T"' EXIT
eval "$(grep '^gpu_stamp() {' "$D/pinedrad.sh")"
for f in gpu_back gpu_trial_due gpu_trial gpu_trial_main own_core own_core_now; do
    eval "$(sed -n "/^$f() {\$/,/^}\$/p" "$D/pinedrad.sh")"
    declare -F $f > /dev/null || { echo "$f: not found in pinedrad.sh"; exit 1; }
done

sync() { :; }
disown() { :; }                         # the trial stays a job here, to be waited for
log() { echo "$*" >> "$T/log"; }
mister_cmd() { echo "$1" >> "$T/cmd"; }
now() { cat "$T/now"; }
sleep() {                               # no waiting: the second counted; an end to a loop that never ends
    echo $(( $(now) + ${1%.*} )) > "$T/now"
    [ "$(now)" -lt 400 ]
}
corename() { if [ "$(now)" -ge "$LEAVES" ]; then echo MENU; else echo "$NAME"; fi; }
devmem() {                              # 0x5C: the core's clock; 0x08: 60 frames a second from FIRST until STOPS
    local t
    t=$(now)
    case $(( $1 )) in
    $(( 0x3100005C ))) printf '0x%08X\n' $(( CLOCK << 16 )) ;;
    $(( 0x31000008 )))
        [ "$t" -gt "$STOPS" ] && t=$STOPS
        if [ "$t" -lt "$FIRST" ]; then echo 0x00000000; else printf '0x%08X\n' $(( (t - FIRST + 1) * 60 )); fi ;;
    *) return 1 ;;
    esac
}

fail=0
fresh() {                               # a card: the 125 MHz core file, no verdict yet, a game of each kind
    rm -rf "$T/pnd" "$T/log" "$T/cmd"
    mkdir -p "$T/pnd/settings"
    PND=$T/pnd G125=$T/pnd/core125.rbf TABLE=$T/pnd/cores.txt
    GPU_TRIAL=$PND/settings/gpu125.trial GPU_OK=$PND/settings/gpu125.ok GPU_FROZE=$PND/settings/gpu125.froze
    echo core > "$G125"
    printf 'Own Main|game|main\nOwn Core|other|main|pinedra/config/Other\n' > "$TABLE"
    echo 'analog=0' > "$PND/settings/all.cfg"
    echo 0 > "$T/now"
    : > "$T/log"; : > "$T/cmd"
    NAME="Own Main" CLOCK=125 FIRST=3 STOPS=100000 LEAVES=100000 gpu_trial_pid=
}
state() {                               # what the card holds after a case, in one word each
    local s=
    [ -f "$GPU_OK" ] && [ "$(cat "$GPU_OK")" = "$(gpu_stamp)" ] && s="$s kept"
    [ -f "$GPU_FROZE" ] && s="$s froze"
    [ -f "$GPU_TRIAL" ] && s="$s trial-file"
    grep -q '^gpu_mhz=100$' "$PND/settings/all.cfg" && s="$s 100"
    grep -q 'load_core .*Pinedra Collection.rbf' "$T/cmd" && s="$s to-collection"
    echo "trials=$(grep -c 'is its trial' "$T/log")${s}"
}
want() {                                # want EXPECTED TEXT
    local got
    got=$(state)
    if [ "$got" = "$1" ]; then echo "ok    $2: $got (second $(now))"; else echo "FAIL  $2: $got, expected $1"; fail=1; fi
}
run() { gpu_trial_main "$NAME"; [ -n "$gpu_trial_pid" ] && wait "$gpu_trial_pid" 2> /dev/null; }

fresh; run;                             want "trials=1 kept" "frames for 30 seconds"
fresh; FIRST=40; run;                   want "trials=1 kept" "a first frame after 40 seconds"
fresh; STOPS=12; run;                   want "trials=1 froze 100 to-collection" "frames that stop after 10 seconds"
fresh; FIRST=100000; run;               want "trials=1 froze 100 to-collection" "never a frame"
fresh; LEAVES=12; run;                  want "trials=1" "the game left after 10 seconds of frames: no verdict"
fresh; STOPS=8; LEAVES=15; run;         want "trials=1 froze 100" "the game left with its frames stopped"
fresh; CLOCK=100; run;                  want "trials=0" "the core at 100 MHz"
fresh; gpu_stamp > "$GPU_OK"; run;      want "trials=0 kept" "125 MHz kept before"
fresh; NAME="Own Core"; run;            want "trials=0" "a game on a core of its own"
fresh; rm "$G125"; run;                 want "trials=0" "no 125 MHz core file"
fresh; LEAVES=1; run;                   want "trials=0" "another core two seconds after the load"
fresh; gpu_trial_main "$NAME"; gpu_trial_main "$NAME"; wait "$gpu_trial_pid" 2> /dev/null
                                        want "trials=1 kept" "the core's name written twice a load"
fresh; echo 'gpu_mhz=125' >> "$PND/settings/all.cfg"; STOPS=12; run
                                        want "trials=1 froze 100 to-collection" "a gpu_mhz line there already"
[ "$(grep -c '^gpu_mhz=' "$PND/settings/all.cfg")" = 1 ] || { echo "FAIL  two gpu_mhz lines"; fail=1; }
# the core file of a game on a core of its own (own_core_now): with GPU clock at 100 MHz the one of that name beside it
core_now() {                            # core_now EXPECTED GPU_MHZ TEXT
    local got
    sed -i.bak '/^gpu_mhz=/d' "$PND/settings/all.cfg"
    [ -n "$2" ] && echo "gpu_mhz=$2" >> "$PND/settings/all.cfg"
    got=$(own_core_now "$NAME")
    if [ "$got" = "$1" ]; then echo "ok    $3: ${got:-none}"; else echo "FAIL  $3: ${got:-none}, expected ${1:-none}"; fail=1; fi
}
fresh; FAT=$T/fat; mkdir -p "$FAT/pinedra/config"; NAME="Own Core"
core_now "pinedra/config/Other" 100     "100 MHz chosen, the core has one file"
touch "$FAT/pinedra/config/Other 100 MHz.rbf"
core_now "pinedra/config/Other 100 MHz" 100     "100 MHz chosen, the core has a file for it"
core_now "pinedra/config/Other" 125     "125 MHz chosen"
core_now "pinedra/config/Other" ""      "nothing chosen"
NAME="Own Main"
core_now "" 100                         "a game on the shared core"
exit $fail
