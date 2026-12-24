#!/bin/bash
# MechWarrior 2 (MW2-Port) on the Pinedra SPEC VR2 core: the daemon starts this when that core is loaded as
# "p_MechWarrior 2" (pinedra/cores.txt). The program is the game's engine, which draws through that core itself. (A build
# with MW2_GPU=gl12 draws through the driver on the Pinedra core: it has no SIZE file here.)
#
# The data folder (settings.sh's pnd_data, /media/fat/games/pinedra/mw2 unless Pinedra Collection moved it):
#   disc/          the player's own image of the DOS CD, a .cue with its .bin files (or an .iso, without the music)
#   cd/, install/  made from it by prepare.sh: the CD's files, and the game's folder on the hard disk (C:\MECH2), where
#                  pilots and saves are written. A player's own two folders do as well, without an image
#   3d/pvr/        the PowerVR edition's MW2.PRJ and skygnd.par
#   music/         not needed: the CD's music as files (Track02 to Track27), which goes before the image's
#   mw2port.cfg    the port's own settings file
cd "$(dirname "$0")" || exit 1
PKG=$PWD
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
. /media/fat/pinedra/settings.sh "${PND_GAME:-mw2}" mw2port.cfg '^resolution=[0-9]*x[0-9]*'
[ "$pnd_data_ok" ] || exit 1
D=$pnd_data
# The CD's files taken out of the image, where they are not yet: Pinedra Collection does this right after its install.
# Here for a folder filled by hand: the core shows black meanwhile
out=$(sh "$PKG/prepare.sh") || { echo "$out" | tail -n 1; exit 1; }
# (the disc's and DOS's names come in upper or lower case)
if [ -z "$(find "$D/cd/" -maxdepth 2 -iname mw2.prj 2> /dev/null)" ] || [ ! -d "$D/install" ]; then
    echo "MechWarrior 2 needs the image of the DOS CD in $D/disc (a .cue with its .bin files, or an .iso)"
    exit 1
fi
for f in MW2.PRJ skygnd.par; do
    [ -z "$(find "$D/3d/pvr/" -maxdepth 1 -iname "$f" 2> /dev/null)" ] || continue
    echo "MechWarrior 2 needs the PowerVR edition's $f in $D/3d/pvr"
    exit 1
done

# The settings file: made at the first start, then the game's. The folder is written at every start (the player may
# have moved it), the size unless the file has one, and the CD's image as the music where there is no music/.
C=$D/mw2port.cfg
if [ ! -f "$C" ]; then
    printf 'aa=0\nvsync=1\nrender=native\nrenderer=pvr\n' > "$C" || { echo "Can't write $C"; exit 1; }
fi
size=
[ -n "$pnd_keep" ] || size=${pnd_w:-640}x${pnd_h:-480}
[ ! -f SIZE ] || size=$(cat SIZE)       # (the SPEC VR2 core's one size)
{
    echo "game=$D"
    [ -z "$size" ] || echo "resolution=$size"
    grep -v -e '^game=' -e '^music=.*/disc$' ${size:+-e '^resolution='} "$C"
    [ -d "$D/music" ] || [ ! -d "$D/disc" ] || grep '^music=' "$C" | grep -q -v '/disc$' || echo "music=$D/disc"
} > "$C.new" && mv "$C.new" "$C" || { echo "Can't write $C"; exit 1; }
size=$(sed -n 's/^resolution=\([0-9]*x[0-9]*\).*/\1/p' "$C" | tail -n 1)
export MW2_CONFIG=$C PND_MODE=$size PND_MSAA=${PND_MSAA:-0}

# As it was measured (README.md): on the first processor core and ahead of MiSTer's main program. The renderer's thread
# puts itself on the second one.
renice -n -5 $$ > /dev/null 2>&1
taskset -p 1 $$ > /dev/null 2>&1
[ -f SIZE ] || exec "$PKG/mw2"

# What the driver does for the games that draw through it, for a program on this core (as crazytaxi/run.sh): the
# processor's clock while the game runs, the player's choice in Pinedra Collection (settings/all.cfg's cpu_mhz=; this
# game's own line wins, settings.sh's PND_CPU_FORCE), put back when the game ends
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
# The core's start animation: once after the core was loaded, not with Start animation off in Pinedra Collection
# (ports/vr2core/splash.c). 3 and 75: another core was loaded meanwhile
if [ -x "$PKG/../vr2core/splash" ]; then
    "$PKG/../vr2core/splash"
    case $? in 3 | 75) back; exit 75 ;; esac
fi
"$PKG/mw2"
s=$?
back
# 75: another core was loaded, the daemon's own code for that
exit "$s"
