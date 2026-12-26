#!/bin/bash
# Donut Dodo (Zapposh, 2022) on Pinedra GPU's core with the OpenGL ES 2 profile: the daemon starts this when that core
# is loaded as "p_Donut Dodo" (pinedra/cores.txt). The Godot engine with the FRT platform (donutdodo) draws through Mesa
# with the ES2 profile's driver, which is with the core (pinedra/es2core), and has the window, the sound and the gamepad
# from Pinedra's SDL2 (pinedra/lib). The player's DonutDodo.pck and the game's saves are in the game's data folder
# (settings.sh's pnd_data, /media/fat/games/pinedra/donutdodo unless Pinedra Collection moved it). Arguments go to the
# engine.
cd "$(dirname "$0")"
PKG=$PWD
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-donutdodo}"
D=${pnd_data:-/media/fat/games/pinedra/donutdodo}
[ "${pnd_data_ok-1}" ] || exit 1
[ -f "$D/DonutDodo.pck" ] || { echo "run.sh: no $D/DonutDodo.pck (it comes with Donut Dodo's RetroPie Edition)"; exit 1; }
ES2=$PKG/../es2core/lib
[ -f "$ES2/swrast_dri.so" ] || { echo "run.sh: the driver of the game's core is not installed ($ES2)"; exit 1; }
# The driver: Mesa's libraries in the core's folder. Without the core Mesa would draw in software and show nothing, so
# the engine ends then with a line that says so (FRT_GL_RENDERER, frt-gl-renderer.patch)
export LD_LIBRARY_PATH=$ES2:$PKG/../lib LIBGL_DRIVERS_PATH=$ES2 EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 \
    GALLIUM_DRIVER=pinedra
export FRT_GL_RENDERER="${FRT_GL_RENDERER-Pinedra GPU ES2}"
# The window: Resolution's size, 640 x 480 without one, twice the game's own 320 x 240. The game makes its window
# fullscreen at its start, and SDL gives such a window the desktop's size: the same one (PND_MODE)
SIZE=${pnd_w:-640}x${pnd_h:-480}
export PND_MODE=$SIZE
# Vertical sync unless the player switched it off. The game's speed does not hang on it: its logic runs on the clock
export PND_VSYNC="${PND_VSYNC-1}"
# The saves, the high scores and the options: DonutDodoArcade/ in conf/ of the data folder
mkdir -p "$D/conf"
export XDG_DATA_HOME=$D/conf XDG_CONFIG_HOME=$D/conf XDG_CACHE_HOME=$D/conf
# The game's file names Godot's example sky as its surroundings, which this 2D game never shows, and Godot would compute
# it before the first picture. Godot reads an override.cfg beside the .pck it is given: here a link in /tmp, with one that
# leaves the sky out, so that nothing is written to the player's folder. An override.cfg of the player's goes first
#
# Pinedra Collection's CRT layout (settings/donutdodo.cfg's crt_layout=, read here: the shared settings.sh knows no
# title's own rows): the score bar 8 of the game's 240 lines down and the picture 4 up, by layout.gd, which the same
# override.cfg names. DONUT_HUD_DOWN and DONUT_PICTURE_UP set other numbers
_layout=$(sed -n 's/^crt_layout=\([01]\).*$/\1/p' "/media/fat/pinedra/settings/${PND_GAME:-donutdodo}.cfg" 2> /dev/null | tail -n 1)
if [ "${_layout:-0}" = 1 ]; then
    export DONUT_HUD_DOWN="${DONUT_HUD_DOWN-8}" DONUT_PICTURE_UP="${DONUT_PICTURE_UP-4}"
fi
LAYOUT=
if [ "${DONUT_HUD_DOWN:-0}${DONUT_PICTURE_UP:-0}" != 00 ]; then
    LAYOUT="[autoload]\nPinedraLayout=\"*$PKG/layout.gd\"\n"
fi
PCK=$D/DonutDodo.pck
T=/tmp/pinedra-donutdodo
if [ ! -e "$D/override.cfg" ] && mkdir -p "$T" && ln -sfn "$PCK" "$T/DonutDodo.pck" &&
    printf '%b[rendering]\nenvironment/default_environment=""\n' "$LAYOUT" > "$T/override.cfg"; then
    PCK=$T/DonutDodo.pck
fi
# The core's gamepad for Godot, which does not know it and would take its Select and Start for other buttons. The first
# field is SDL's number for "MiSTer gamepad". Godot goes by a button's place and MiSTer by its name on a Super Nintendo
# pad, so the lower button (MiSTer's B) is Godot's a: it jumps, the right one (A) goes back
export SDL_GAMECONTROLLERCONFIG="ff00e8d74d6953546572206761007000,MiSTer gamepad,a:b1,b:b0,x:b3,y:b2,leftshoulder:b4,\
rightshoulder:b5,back:b6,start:b7,dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,leftx:a0,lefty:a1,platform:Linux"
# Every program on the MiSTer runs as root: no warning about it
export GODOT_SILENCE_ROOT_WARNING=1
# Pinedra Collection's Show FPS: the driver's overlay (the game has no counter), unless Collection's Performance
# overlay is on already: PND_HUD goes over it and would make its Detailed the compact one
if [ "${pnd_fps:-0}" = 1 ] && ! grep -q '^overlay=[12]' /media/fat/pinedra/settings/all.cfg 2> /dev/null; then
    export PND_HUD="${PND_HUD-1}"
fi
# Pinedra's start animation, which this core's driver does not play: the core's own program, before the game
[ -f "$PKG/../es2core/splash" ] && "$PKG/../es2core/splash"
exec nice -n -10 ./donutdodo --main-pack "$PCK" --video-driver GLES2 --resolution "$SIZE" "$@"
