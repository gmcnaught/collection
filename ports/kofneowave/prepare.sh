#!/bin/sh
# prepare.sh - KOF Neowave: the player's ROM set checked, where that is not done yet. Pinedra Collection runs it right
# after it has installed the game's files and program (pinedra_engine.py, which shows the lines below as its
# progress), so that no start of the game has to; run.sh runs it for a folder that was filled by hand.
#
# The work is the port's own prepare.py (its package, in port/ here): it finds each ROM of kofnw.zip by its CRC-32
# and says which one is missing or of another revision; a set with other file names is written out under MAME's names
# as roms/kofnw.zip. It writes a file `prepared` last. First a line "expect N", the lines to come; a line of
# prepare.py that says what is wrong is the last one, and the status is 1.
cd "$(dirname "$0")"
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-kofneowave}"
PKG=$PWD
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 0
[ -f "$D/kofnw.zip" ] && [ ! -f "$D/prepared" ] && [ -f "$PKG/port/prepare.py" ] || { echo "expect 0"; exit 0; }
echo "expect 8"
python3 "$PKG/port/prepare.py" "$D/kofnw.zip" "$D" || exit 1
exit 0
