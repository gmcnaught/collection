#!/bin/sh
# Virtua Fighter 4 FT: the game's files from the player's set, once. port/prepare.py says "expect N" before
# the N lines of the disc's image, then "repack N" before the N lines of the models with fewer triangles: two steps,
# each with the progress ring to itself. Status 1: the last line says why. The set is MAME's vf4tuned: gds-0036f.chd and vf4tuned.zip in the
# data folder. What is made already is kept, so another release of the port makes only what it needs.
cd "$(dirname "$0")" || exit 1
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-virtuafighter4}"
D=${pnd_data:-$PWD/data}
# the options on the OSD (main.sh): what it says is wrong is the last line, as for the rest
sh ./main.sh || exit 1
if [ "${pnd_data_ok-1}" ] && [ -f port/prepare.py ] &&
    { [ -f "$D/vf41_s.dec" ] || { [ -f "$D/gds-0036f.chd" ] && [ -f "$D/vf4tuned.zip" ]; }; }; then
    exec python3 port/prepare.py "$D"
fi
echo "expect 0"
