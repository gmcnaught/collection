#!/bin/sh
# Sunstreak on the Pinedra GPU (the Pinedra core loaded). The game is two programs of the same source, their
# picture's size fixed when they are compiled: sunstreak draws 320 x 200 in 4:3, sunstreak-hd 640 x 360 in 16:9.
# The screen's size picks the program (Pinedra Collection's Resolution): a 16:9 size the wide one, any other
# the 4:3 one, so the picture fills the screen either way. The game's files lie in the game's data folder
# (settings.sh's pnd_data, /media/fat/games/pinedra/sunstreak unless Pinedra Collection moved it), each
# edition's in a folder of its own, sd/ and hd/, where Pinedra Collection's Get the game puts them. The scores,
# the settings and the ghosts lie beside these folders: both editions share them.
cd "$(dirname "$0")" || exit 1
PKG=$PWD
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-sunstreak}"
D=${pnd_data:-$PWD}
[ "${pnd_data_ok-1}" ] || exit 1
# the size of the screen the picture is enlarged to: Pinedra Collection's, 640 x 480 without
export PND_MODE="${PND_MODE:-${pnd_w:-640}x${pnd_h:-480}}"
# the edition: by the screen's shape (16:9 within one percent: the wide one), unless SUNSTREAK_EDITION names it
E=sd
mw=${PND_MODE%x*} mh=${PND_MODE#*x}
case ${SUNSTREAK_EDITION:-} in
sd | hd) E=$SUNSTREAK_EDITION ;;
*)
    case $mw$mh in
    *[!0-9]* | '') ;;
    *)
        d=$((mw * 9 - mh * 16))
        [ "$mh" -gt 0 ] && [ "${d#-}" -le $((mh * 16 / 100)) ] && E=hd
        ;;
    esac
    ;;
esac
have() {
    for f in game.js game.dat.gz audio.dat.gz sizes.dat.gz; do
        [ -f "$D/$1/$f" ] || return 1
    done
}
# an edition whose files are not there: the other one, if its files are
if ! have "$E"; then
    [ "$E" = hd ] && O=sd || O=hd
    have "$O" || { echo "Sunstreak: no $E/ with the game's files in $D (Pinedra Collection's Get the game)" >&2; exit 1; }
    E=$O
fi
[ "$E" = hd ] && PROG=sunstreak-hd || PROG=sunstreak
export SUNSTREAK_SAVE="$D/sunstreak.json"
# Pinedra Collection's Show FPS: the driver's counter (the game has none)
[ "${pnd_fps:-0}" = 1 ] && export PND_HUD="${PND_HUD-1}"
# the program reads its files from the folder it starts in
cd "$D/$E" || exit 1
exec "$PKG/$PROG" "$@"
