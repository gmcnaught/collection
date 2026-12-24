#!/bin/sh
# prepare.sh - MechWarrior 2: the game's folders made from the player's CD image, where they are not yet. Pinedra
# Collection runs it right after it has installed the game's files and its program (pinedra_engine.py, which shows the
# lines below as its progress), so that no start of the game has to; run.sh runs it for a folder that was filled by hand.
#
# The work is the program's own (`mw2 --import`, upstream's src/discimport.c): it takes the DOS CD's files out of the image
# in disc/ (a .cue with its .bin files, or an .iso) into cd/, about 210 MB, and makes install/ with the game's settings as
# the CD has them. Pilots and saves are written there. The image stays: the CD's music is played from it.
# First a line "expect N", the lines to come; the last line says what is wrong when the status is 1.
cd "$(dirname "$0")" || exit 1
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-mw2}"
PKG=$PWD
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 0
if { [ -d "$D/cd" ] && [ -d "$D/install" ]; } || [ ! -d "$D/disc" ] || [ ! -x "$PKG/mw2" ]; then
    echo "expect 0"
    exit 0
fi
echo "expect 2"
T=$D/.import
why="There is no .cue or .iso file in $D/disc"
for f in "$D"/disc/*.[cC][uU][eE] "$D"/disc/*.[iI][sS][oO]; do
    [ -f "$f" ] || continue
    echo "Taking the game's files out of ${f##*/}"
    rm -rf "$T"
    mkdir "$T" || exit 1
    # (the folder made is the output's last line, or why there is none)
    out=$(LD_LIBRARY_PATH="${LD_LIBRARY_PATH:-/media/fat/pinedra/lib}" "$PKG/mw2" --import "$f" "$T" 2>&1)
    s=$?
    out=$(echo "$out" | tail -n 1)
    if [ "$s" = 0 ] && [ -d "$out/cd" ] && [ -d "$out/install" ]; then
        # a folder that is there is the player's and stays; install/ last: with it the game is whole
        { [ -d "$D/cd" ] || mv "$out/cd" "$D/cd"; } && { [ -d "$D/install" ] || mv "$out/install" "$D/install"; } || exit 1
        rm -rf "$T"
        echo "The game's files are ready"
        exit 0
    fi
    why="${f##*/}: $out"
done
rm -rf "$T"
echo "$why"
exit 1
