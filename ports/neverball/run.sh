#!/bin/bash
# Neverball 1.6.0 on Pinedra GPU's core with the OpenGL ES 2 profile: the daemon starts this when that core is loaded as
# "p_Neverball" (pinedra/cores.txt). The program (neverball) draws with OpenGL ES 1.1 through Mesa with the ES2
# profile's driver, which is with the core (pinedra/es2core), and has the window, the sound and the gamepad from
# Pinedra's SDL2 (pinedra/lib). The game is free: its data lies beside the program (data/). Its settings, replays and
# high scores are in the game's data folder (settings.sh's pnd_data, /media/fat/games/pinedra/neverball unless Pinedra
# Collection moved it), in .neverball/ (HOME). Arguments go to the game.
cd "$(dirname "$0")"
PKG=$PWD
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-neverball}"
D=${pnd_data:-/media/fat/games/pinedra/neverball}
[ "${pnd_data_ok-1}" ] || exit 1
ES2=$PKG/../es2core/lib
[ -f "$ES2/swrast_dri.so" ] || { echo "run.sh: the driver of the game's core is not installed ($ES2)"; exit 1; }
export LD_LIBRARY_PATH=$ES2:$PKG/../lib LIBGL_DRIVERS_PATH=$ES2 EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 \
    GALLIUM_DRIVER=pinedra
# The driver in a thread of its own, on the second CPU: the game's vertices are lit on the CPU
export PND_ES2_THREAD="${PND_ES2_THREAD-1}"
export HOME="$D"
R=$HOME/.neverball/neverballrc
mkdir -p "$HOME/.neverball"
setrc() { if grep -q "^$1 " "$R" 2> /dev/null; then sed -i "s/^$1 .*/$1 $2/" "$R"; else echo "$1 $2" >> "$R"; fi; }
# The size: Pinedra Collection's Resolution, 640 x 480 without one, full screen, which SDL gives the desktop's size
# (PND_MODE): the same one
W=${pnd_w:-640} H=${pnd_h:-480}
export PND_MODE=${W}x${H}
setrc fullscreen 1
setrc width "$W"
setrc height "$H"
# Vertical sync as Pinedra Collection has it, on without a setting; with "Game's choice" the game's own option counts
[ -n "$PND_VSYNC" ] && setrc vsync "$PND_VSYNC"
# Show FPS: the game's own counter
setrc fps "${pnd_fps:-0}"
# The gamepad ("MiSTer gamepad": 0 A, 1 B, 2 X, 3 Y, 4 L, 5 R, 6 Select, 7 Start, 8 L2, 9 R2, by their names on a Super
# Nintendo pad: B at the bottom, A on the right). The bottom button confirms and the right one goes back, as in Pinedra's
# other games of this core; the game's own numbers have them the other way round, and its Start (8) is L2 here
setrc joystick_button_a 1
setrc joystick_button_b 0
setrc joystick_button_x 2
setrc joystick_button_y 3
setrc joystick_button_l1 4
setrc joystick_button_r1 5
setrc joystick_button_l2 8
setrc joystick_button_r2 9
setrc joystick_button_start 7
# Pinedra's start animation, which this core's driver does not play: the core's own program, before the game
[ -f "$PKG/../es2core/splash" ] && "$PKG/../es2core/splash"
exec "$PKG/neverball" --data "$PKG/data" "$@"
