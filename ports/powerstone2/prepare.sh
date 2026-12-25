#!/bin/sh
# prepare.sh - Power Stone 2: the disc's files taken out of the player's own image, where they are not yet. Pinedra
# Collection runs it right after it has installed the game's files and its program (pinedra_engine.py, which shows
# the lines below as its progress), so that no start of the game has to; run.sh runs it for a folder filled by hand.
#
# The work is the port's prepare.py: it reads the image in disc/ (a .gdi or a .cue with its tracks, or a .chd),
# checks that it is the USA release 1.000 (1ST_READ.BIN's SHA-1) and writes the disc's files into data/, about
# 320 MB, a minute or two. Another release's image is told and nothing is written.
# First a line "expect N", the lines to come; a line that says what is wrong is the last one, and the status is 1.
cd "$(dirname "$0")"
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-powerstone2}"
PKG=$PWD
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 0
[ -f "$PKG/prepare.py" ] || exit 0
if python3 "$PKG/prepare.py" --check "$D/data"; then
    echo "expect 0"
    exit 0
fi
# step 1, step 2, a line each hundred of the disc's 497 files, done
echo "expect 8"
python3 "$PKG/prepare.py" "$D/disc" "$D/data" 2>&1
