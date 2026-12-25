#!/bin/sh
# Virtua Tennis 2: the game's file from the player's set, once. The first line is "expect N", the
# number of lines to come; each later line moves the progress ring. Status 1: the last line says why.
# The set is MAME's vtennis2: vtennis2.zip and gds-0015a.chd in the data folder. port/prepare.py has
# the program read the disc's VT2.BIN out of the CHD, decrypt it and write vt2.dec (160 MB) there.
cd "$(dirname "$0")" || exit 1
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-virtuatennis2}"
D=${pnd_data:-$PWD/data}
if [ "${pnd_data_ok-1}" ] && [ -f "$D/gds-0015a.chd" ] && [ -f "$D/vtennis2.zip" ] && [ ! -f "$D/prepared" ] &&
    [ -f port/prepare.py ]; then
    echo "expect 22"
    exec python3 port/prepare.py "$D"
fi
echo "expect 0"
