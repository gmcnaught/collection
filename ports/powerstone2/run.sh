#!/bin/sh
# Power Stone 2 (Capcom's Dreamcast game of 2000) on the Pinedra SPEC VR2 core: the daemon starts this when that core
# is loaded as "p_Power Stone 2" (pinedra/cores.txt). The program is kimchiman52's port of the game; the core draws
# for it. Nothing of the game is in Pinedra's
# package: the program comes from its author's release when the game is installed (source.txt), beside this script.
#
# The data folder (settings.sh's pnd_data, /media/fat/games/pinedra/powerstone2 unless Pinedra Collection moved it):
#   disc/      the player's own disc image: the USA release (T-1211N, version 1.000), a .gdi or a .cue with its
#              tracks, or a .chd
#   data/      the disc's files, taken out of the image by prepare.sh (the port's prepare.py)
#   vmu/       the memory card: the game's saves and its options
#   env.txt    not needed: the port's own settings, NAME=value a line (its README names them)
cd "$(dirname "$0")"
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-powerstone2}"
PKG=$PWD
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 1
[ -x "$PKG/powerstone2" ] && [ -x "$PKG/ps2-mister.sh" ] ||
    { echo "run.sh: the game's program is not installed ($PKG/powerstone2)"; exit 1; }
# The disc's files, where they are not made yet: Pinedra Collection does this right after its install (prepare.sh,
# with its progress on the screen). Here for a folder filled by hand: a minute or two, with the core's screen black
sh "$PKG/prepare.sh" || exit 1
# The core's start animation, which this program has none of: once after the core was loaded, not with Start
# animation off in Pinedra Collection (ports/vr2core/splash.c). 3 and 75: another core was loaded meanwhile
if [ -x "$PKG/../vr2core/splash" ]; then
    "$PKG/../vr2core/splash"
    case $? in 3 | 75) exit 75 ;; esac
fi
# The processor's clock: the player's choice in Pinedra Collection (all.cfg's cpu_mhz=, this game's own line wins:
# settings.sh's PND_CPU_FORCE), set by the port's script and put back when the game ends, however it ends. Without
# a choice the clock stays as it is
mhz=${PND_CPU_FORCE-$(sed -n 's/^cpu_mhz=\([0-9]*\).*/\1/p' /media/fat/pinedra/settings/all.cfg 2> /dev/null | tail -n 1)}
case $mhz in 800 | 1000 | 1200) PS2_CPU_KHZ=${mhz}000 ;; *) PS2_CPU_KHZ=0 ;; esac
# The port's script sets the board up for the game and puts it back after it (its header). The game runs until its
# core is taken away (the OSD's Quit to Pinedra Collection): it then ends with 75, the daemon's status for that.
# Each save is on the card as soon as the game has made it
PS2_HOME=$D PS2_CPU_KHZ=$PS2_CPU_KHZ exec "$PKG/ps2-mister.sh"
