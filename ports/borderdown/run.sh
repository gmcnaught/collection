#!/bin/sh
# Border Down (G.rev's NAOMI game of 2003) on the Pinedra SPEC VR2 core: the daemon starts this when that core is
# loaded as "p_Border Down" (pinedra/cores.txt). The program is the game itself, its machine code turned back into
# C and built to run on the ARM (hust's port); the core draws for it. Nothing of the game is in Pinedra's package:
# the program comes from its author's release when the game is installed (source.txt), beside this script.
#
# The data folder (settings.sh's pnd_data, /media/fat/games/pinedra/borderdown unless Pinedra Collection moved it):
#   gdl-0023a.chd, bdrdown.zip   the player's own dump of the arcade's GD-ROM, as MAME's bdrdown set has it
#   naomi.zip                  not needed: the NAOMI's BIOS, where bdrdown.zip does not have it
#   data/                      what the programs read, made from them by prepare.sh: the game's program image
#                              (main.bin), the disc's files (romfs/), its test program (test.bin, which 0.1 has no
#                              use for) and the BIOS (naomi_bios.bin, naomi_ram.bin)
#   saves/                     the game's backup memory (backup.bin: the scores and the settings)
#   env.txt                    not needed. The port's own settings for those who want them, NAME=value a line
#                              (the port's README names them: IKA_VR2_FIELD=0 draws whole frames on every screen)
cd "$(dirname "$0")"
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-borderdown}"
PKG=$PWD
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 1
[ -x "$PKG/borderdown-vr2" ] || { echo "run.sh: the game's program is not installed ($PKG/borderdown-vr2)"; exit 1; }
# The game's files made from the player's, where they are not yet: Pinedra Collection does this right after its
# install (prepare.sh, with its progress on the screen). Here for a folder filled by hand: a few minutes before the
# game appears, and the core shows black meanwhile
sh "$PKG/prepare.sh" || exit 1
[ -f "$D/data/main.bin" ] || { echo "run.sh: no game files in $D (gdl-0023a.chd and bdrdown.zip, as MAME names them)"; exit 1; }
mkdir -p "$D/saves"
# The processor's clock while the game runs: the player's choice in Pinedra Collection (settings/all.cfg's cpu_mhz=;
# this game's own line wins, settings.sh's PND_CPU_FORCE), set through Pinedra's library, which knows the kernel's
# order for it, and put back when the game ends (as ports/crazytaxi does: a program on this core has no driver to
# do it)
pnd_clock() {
    python3 - "$1" 2> /dev/null << 'PY'
import ctypes, sys
try:
    lib = ctypes.CDLL("/media/fat/pinedra/lib/libGL.so.1")
    was = lib.pnd_gl_cpu_mhz()
    want = int(sys.argv[1] or 0) if sys.argv[1].isdigit() else 0
    if want in (800, 1000, 1200) and want != was:
        lib.pnd_gl_cpu_set(want)
    print(was)
except Exception:
    pass
PY
}
want=${PND_CPU_FORCE-$(sed -n 's/^cpu_mhz=\([0-9]*\).*/\1/p' /media/fat/pinedra/settings/all.cfg 2> /dev/null | tail -n 1)}
was=$(pnd_clock "$want")
back() { [ -z "$was" ] || pnd_clock "$was" > /dev/null; was=; }
trap 'back; exit 143' TERM HUP INT
# The core's start animation, which this program has none of: once after the core was loaded, not with Start animation
# off in Pinedra Collection (ports/vr2core/splash.c). 3 and 75: another core was loaded meanwhile
if [ -x "$PKG/../vr2core/splash" ]; then
    "$PKG/../vr2core/splash"
    case $? in 3 | 75) back; exit 75 ;; esac
fi
# The program's own names for its files. It runs until it is quit (Start and Select held for two seconds, or the
# OSD's Quit to Pinedra Collection, which takes its core away: the program then ends with 75, the daemon's status
# for that) and writes the backup memory when the game changes its scene and at its end
export IKA_MAIN_BIN="$D/data/main.bin" IKA_DISC="$D/data/romfs" IKA_SAVE_DIR="$D/saves" IKA_SAVE_MODE=scene
export IKA_FRAMES=0 IKA_TIMEOUT=0
# The boot through the NAOMI's BIOS
export IKA_NAOMI_BIOS="$D/data/naomi_bios.bin" IKA_NAOMI_RAM="$D/data/naomi_ram.bin" IKA_CART="$D/data/cart.bin"
export IKA_EEPROM_DEFAULT="$D/data/bdrdown-default-eeprom.bin"
if [ -f "$D/env.txt" ]; then
    set -a
    . "$D/env.txt"
    set +a
fi
cd "$D" || exit 1
# NAOMI BIOS On (the game's page): the same game started by the BIOS. Without the BIOS's files the game starts
# directly
prog=$PKG/borderdown-vr2
if [ "$(sed -n 's/^naomi_bios=\([01]\).*/\1/p' /media/fat/pinedra/settings/borderdown.cfg 2> /dev/null | tail -n 1)" = 1 ]; then
    if [ -x "$PKG/borderdown-naomi-vr2" ] && [ -f "$IKA_NAOMI_BIOS" ] && [ -f "$IKA_NAOMI_RAM" ]; then
        prog=$PKG/borderdown-naomi-vr2
    else
        echo "run.sh: NAOMI BIOS is on, but there is no BIOS in $D (bdrdown.zip or naomi.zip): the game starts directly"
    fi
fi
"$prog"
s=$?
back
exit "$s"
