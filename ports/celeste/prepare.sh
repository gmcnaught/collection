#!/bin/bash
# prepare.sh - Celeste's sound made light for the MiSTer, once, after its game files are installed (Pinedra
# Collection runs it after the engine's files are in place, and after an install of the game's files when they
# are already there; by hand: pinedra/celeste/prepare.sh).
#
# The game's FMOD banks (Content/FMOD/Desktop/*.bank in its data folder: settings.sh's pnd_data) hold Vorbis,
# which FMOD decodes on a thread of its own as the music and the rooms' ambience play: a quarter of a core on
# the MiSTer, measured. fsbfad (this folder's bin/) re-encodes each bank's samples as FMOD's FADPCM, 48 kHz
# samples at 24 kHz, the rate Celeste's sound is mixed at here (FMOD_SDL's PND_FMOD_RATE): about 2 % of that
# core, and the frames 4 to 5 ms shorter in the heavy rooms. The bank's events, names and markers stay as they
# are. Each bank is written beside itself (BANK.fad), then put in its place (the original removed first: a
# rename over a file leaks space on exFAT); a bank that is FADPCM already is left. About half an hour for the
# whole game, on both cores; room for the largest bank's copy is needed (about 370 MB).
#
# Progress on stdout, as pinedra_engine.py's: "files DONE TOTAL BYTES_DONE BYTES_TOTAL" (banks, and the
# samples' frames times channels for the bytes), then "ok", or "error MESSAGE" and exit status 1.
cd "$(dirname "$0")"
PKG=$PWD
# CEL_DATA names another data folder (tests)
if [ -n "$CEL_DATA" ]; then
    D=$CEL_DATA
else
    [ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-celeste}"
    D=${pnd_data:-$PKG}
fi
B=$D/Content/FMOD/Desktop
export LD_LIBRARY_PATH="$PKG/lib"
FSBFAD=$PKG/bin/fsbfad
fail() { echo "error $*"; exit 1; }
[ -d "$B" ] || fail "no Content/FMOD/Desktop in $D"
[ -x "$FSBFAD" ] || fail "no $FSBFAD"
rm -f "$B"/*.bank.fad "$B"/*.bank.fad.part*      # a conversion stopped before its end

# the banks still Vorbis, and the work they hold
banks=() weights=() total=0 largest=0
for b in "$B"/*.bank; do
    read -r codec w < <("$FSBFAD" weight "$b" 2> /dev/null)
    [ "$codec" = vorbis ] || continue
    banks+=("$b") weights+=("$w")
    total=$((total + w))
    sz=$(stat -c %s "$b")
    [ "$sz" -gt "$largest" ] && largest=$sz
done
n=${#banks[@]}
[ "$n" -gt 0 ] || { echo "files 0 0 0 0"; echo ok; exit 0; }
free=$(df -k "$B" 2> /dev/null | awk 'NR == 2 { print $4 }')
[ -n "$free" ] && [ $((free * 1024)) -lt $((largest + (32 << 20))) ] &&
    fail "not enough room on the drive: $(( (largest >> 20) + 32 )) MB needed beside the largest bank, $((free >> 10)) MB free"

base=0
echo "files 0 $n 0 $total"
for ((i = 0; i < n; i++)); do
    b=${banks[i]}
    # the converter's own lines ("progress DONE TOTAL") into Pinedra's
    "$FSBFAD" convert "$b" "$b.fad" 2 2> "$B/.fsbfad.log" | while read -r what d t; do
        [ "$what" = progress ] && echo "files $i $n $((base + d)) $total"
    done
    rc=${PIPESTATUS[0]}
    if [ "$rc" = 3 ]; then rm -f "$b.fad"; base=$((base + weights[i])); continue; fi
    if [ "$rc" != 0 ] || [ ! -s "$b.fad" ]; then
        rm -f "$b.fad" "$b.fad".part*
        fail "couldn't convert $(basename "$b"): $(tail -n 1 "$B/.fsbfad.log")"
    fi
    rm -f "$b" && mv "$b.fad" "$b" || fail "couldn't put $(basename "$b") in place"
    base=$((base + weights[i]))
    echo "files $((i + 1)) $n $base $total"
done
rm -f "$B/.fsbfad.log"
sync
echo ok
