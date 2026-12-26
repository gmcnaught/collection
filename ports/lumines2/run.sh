#!/bin/sh
# Lumines II on the Pinedra GPU, started by pinedrad.sh when the core "p_Lumines II" loads. The program (port/lumines2, from the
# release pinned in build.sh) is the PSP game itself, built for the ARM; it draws with OpenGL through Pinedra's driver.
# The game's data folder (settings.sh's pnd_data, /media/fat/games/pinedra/lumines2 unless Pinedra Collection moved it) has
# the player's disc image, lumines2.iso or lumines2.cso, and the saves in save/.
cd "$(dirname "$0")" || exit 1
PKG=$PWD
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-lumines2}"
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 1
[ -x "$PKG/port/lumines2" ] || { echo "run.sh: the program is not installed ($PKG/port/lumines2)"; exit 1; }
disc=
for f in "$D"/*.iso "$D"/*.cso; do [ -f "$f" ] && { disc=$f; break; }; done
[ -n "$disc" ] || { echo "run.sh: no disc image of Lumines II (ULUS10183), .iso or .cso, in $D"; exit 1; }
# Show FPS: the driver's counter, the game has none
[ "${pnd_fps:-0}" = 1 ] && export PND_HUD="${PND_HUD-1}"
cd "$D" || exit 1
# the picture is 4:3, the largest that fits into the size chosen
exec "$PKG/port/lumines2" "$disc" --size "${pnd_w:-640}x${pnd_h:-480}" --save "$D/save" "$@"
