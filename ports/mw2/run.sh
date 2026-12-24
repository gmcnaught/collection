#!/bin/bash
# MechWarrior 2 (MW2-Port) on the Pinedra GPU (the Pinedra core loaded). The player's files are in the game's data
# folder (settings.sh's pnd_data, /media/fat/games/pinedra/mw2 unless Pinedra Collection moved it): cd/ (the DOS
# CD's files), install/ (C:\MECH2 after the game's INSTALL; pilots and saves are written there), 3d/pvr/ (the PowerVR
# edition's MW2.PRJ and skygnd.par). The port's own settings file, mw2port.cfg, is there too.
cd "$(dirname "$0")" || exit 1
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
. /media/fat/pinedra/settings.sh "${PND_GAME:-mw2}" mw2port.cfg '^resolution=[0-9]*x[0-9]*'
[ "$pnd_data_ok" ] || exit 1
D=$pnd_data
# (the disc's and DOS's names come in upper or lower case)
if [ -z "$(find "$D/cd/" -maxdepth 2 -iname mw2.prj 2> /dev/null)" ]; then
    echo "MechWarrior 2 needs the DOS CD's files in $D/cd (cd/MECH2/MW2.PRJ is not there)" >&2
    exit 1
fi
if [ ! -d "$D/install" ]; then
    echo "MechWarrior 2 needs the installed game's folder (C:\\MECH2) as $D/install" >&2
    exit 1
fi

# The settings file: made at the first start, then the game's. The folder is written at every start (the player may
# have moved it), the size unless the file has one.
C=$D/mw2port.cfg
if [ ! -f "$C" ]; then
    printf 'aa=0\nvsync=1\nrender=native\nrenderer=pvr\n' > "$C" || { echo "Can't write $C" >&2; exit 1; }
fi
size=
[ -n "$pnd_keep" ] || size=${pnd_w:-640}x${pnd_h:-480}
[ ! -f SIZE ] || size=$(cat SIZE)       # (the build for the SPEC VR2 core has one)
{
    echo "game=$D"
    [ -z "$size" ] || echo "resolution=$size"
    grep -v -e '^game=' ${size:+-e '^resolution='} "$C"
} > "$C.new" && mv "$C.new" "$C" || { echo "Can't write $C" >&2; exit 1; }
size=$(sed -n 's/^resolution=\([0-9]*x[0-9]*\).*/\1/p' "$C" | tail -n 1)
export MW2_CONFIG=$C PND_MODE=$size PND_MSAA=${PND_MSAA:-0}

# As it was measured (README.md): on the first core and ahead of MiSTer's main program. The renderer's thread puts
# itself on the second one.
renice -n -5 $$ > /dev/null 2>&1
taskset -p 1 $$ > /dev/null 2>&1
exec "$PWD/mw2" "$@"
