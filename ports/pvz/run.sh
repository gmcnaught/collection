#!/bin/bash
# Plants vs. Zombies (PopCap, 2009) through PvZ-Portable on Pinedra GPU's core with the OpenGL ES 2 profile: the daemon
# starts this when that core is loaded as "p_Plants vs Zombies" (pinedra/cores.txt). The program (pvz) draws through
# Mesa with the ES2 profile's driver, which is with the core (pinedra/es2core), and has the window, the sound and the
# gamepad from Pinedra's SDL2 (pinedra/lib). The player's main.pak and properties/ and the saved games are in the
# game's data folder (settings.sh's pnd_data, /media/fat/games/pinedra/pvz unless Pinedra Collection moved it).
# Arguments go to the program.
cd "$(dirname "$0")"
PKG=$PWD
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-pvz}"
D=${pnd_data:-/media/fat/games/pinedra/pvz}
[ "${pnd_data_ok-1}" ] || exit 1
[ -f "$D/main.pak" ] || { echo "run.sh: no $D/main.pak (it comes with Plants vs. Zombies Game of the Year Edition)"; exit 1; }
ES2=$PKG/../es2core/lib
[ -f "$ES2/swrast_dri.so" ] || { echo "run.sh: the driver of the game's core is not installed ($ES2)"; exit 1; }
# Steam's release names some of its texts otherwise than the one PvZ-Portable knows: its own script writes a table of
# them once, from the player's main.pak. It ends with an error for a release without such texts, which needs no table
if [ ! -e "$D/properties/pvz-portable.xml" ] && [ ! -e "$D/properties/.pinedra-no-overrides" ]; then
    mkdir -p "$D/properties"
    python3 -I "$PKG/make-compat-overrides.py" "$D/main.pak" || : > "$D/properties/.pinedra-no-overrides"
fi
# The driver: Mesa's libraries in the core's folder. Without the core Mesa would draw in software and show nothing, so
# the program ends then with a line that says so (PVZ_GL_RENDERER, sdl/p3.cpp)
export LD_LIBRARY_PATH=$ES2:$PKG/../lib LIBGL_DRIVERS_PATH=$ES2 EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 \
    GALLIUM_DRIVER=pinedra
export PVZ_GL_RENDERER="${PVZ_GL_RENDERER-Pinedra GPU ES2}"
# The picture: Resolution's size, 640 x 480 without one; the game's own 800 x 600 is scaled to it
export PVZ_SIZE=${pnd_w:-640}x${pnd_h:-480}
export PND_MODE=$PVZ_SIZE
export PND_VSYNC="${PND_VSYNC-1}"
# The driver in a thread of its own, on the second CPU
export PND_ES2_THREAD="${PND_ES2_THREAD-1}"
# The program hides SDL's pointer while the gamepad's own is shown
export IS_PORTMASTER=1
# Pinedra Collection's Show FPS: the driver's overlay, unless Collection's Performance overlay is on already
if [ "${pnd_fps:-0}" = 1 ] && ! grep -q '^overlay=[12]' /media/fat/pinedra/settings/all.cfg 2> /dev/null; then
    export PND_HUD="${PND_HUD-1}"
fi
# Pinedra's start animation, which this core's driver does not play: the core's own program, before the game
[ -f "$PKG/../es2core/splash" ] && "$PKG/../es2core/splash"
mkdir -p "$D/conf"
# The game's own thread fills the first CPU: the USB controller's interrupt (dwc2, some 9,000 a second) goes to the
# second. Pinedra's daemon writes the system's mask again at the next load (pinedrad.sh, usb_irq_home)
IRQ=$(awk -F: '/dwc2/ { gsub(/ /, "", $1); print $1; exit }' /proc/interrupts 2> /dev/null)
[ "${PVZ_USB_IRQ-1}" = 1 ] && [ -n "$IRQ" ] && echo 2 > "/proc/irq/$IRQ/smp_affinity" 2> /dev/null
exec nice -n -10 ./pvz -resdir="$D/" -savedir="$D/conf/" "$@"
