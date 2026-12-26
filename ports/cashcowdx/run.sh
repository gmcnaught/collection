#!/bin/bash
# Sebastian Kostka's Cash Cow DX, produced by Pixel Games, on Pinedra GPU's core: the daemon starts this when the core
# is loaded as "p_Cash Cow DX" (pinedra/cores.txt). The game's own file, CashCowDX.pck from the player's GOG copy, and
# its saves are in the game's data folder (settings.sh's pnd_data, /media/fat/games/pinedra/cashcowdx unless Pinedra
# Collection moved it). Arguments go to the engine.
cd "$(dirname "$0")"
PKG=$PWD
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-cashcowdx}"
D=${pnd_data:-/media/fat/games/pinedra/cashcowdx}
[ "${pnd_data_ok-1}" ] || exit 1
[ -f "$D/CashCowDX.pck" ] || { echo "run.sh: no $D/CashCowDX.pck (copy it there from the game's GOG version)"; exit 1; }
[ "$(head -c 4 "$D/CashCowDX.pck")" = GDPC ] || { echo "run.sh: $D/CashCowDX.pck is not a Godot game file"; exit 1; }
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
# Godot keeps the game's settings and high scores below XDG_DATA_HOME
export HOME=$D/data XDG_DATA_HOME=$D/data XDG_CONFIG_HOME=$D/data XDG_CACHE_HOME=$D/data
mkdir -p "$D/data"
export GODOT_SILENCE_ROOT_WARNING=1
# The runtime patches (patches/): fewer nodes and calls in the game's busiest scripts. godot.patch loads them from here;
# "disco" is a patch this renderer has no use for, and it is not in the package
export MISTER_PATCHES_DIR=$PKG/patches MISTER_PATCHES_SKIP=${MISTER_PATCHES_SKIP-disco}
# The game's 320 x 240 picture is made of hard-edged pixels, turned sprites' too, and goes to the window whole:
# multisampling would only cost memory bandwidth
export PND_MSAA=0
# The picture follows the screen's refresh. Without vertical sync, with VRR or at another refresh rate the engine lets no
# more than 60 pictures a second through: some of the patches' display effects run once a picture
export PND_VSYNC=${PND_VSYNC:-1}
FPS=0
if [ "$PND_VSYNC" = 0 ] || [ "${PND_VRR:-0}" = 1 ]; then FPS=60; fi
case ${PND_HZ:-0} in 0 | 60) ;; *) FPS=60 ;; esac
# The main thread needs most of a core. The driver gives it core 0 and has core 1 for its own thread; SDL's sound thread
# and the engine's workers (godot.patch) go there too
export PND_AUDIO_CORE=${PND_AUDIO_CORE-1}
# One picture ahead of the driver. For a game that waits for the screen the driver keeps none, for the shortest way from a
# button to the picture, and then two pictures of 20 ms in a row show as a stop in the scrolling
export PND_FRAMES_AHEAD=${PND_FRAMES_AHEAD-1}
# Pinedra Collection's Show FPS: the driver's overlay (the game has no counter), unless Collection's Performance
# overlay is on already: PND_HUD goes over it and would make its Detailed the compact one
if [ "${pnd_fps:-0}" = 1 ] && ! grep -q '^overlay=[12]' /media/fat/pinedra/settings/all.cfg 2> /dev/null; then
    export PND_HUD="${PND_HUD-1}"
fi
exec nice -n -10 ./cashcowdx --display-driver pinedra --rendering-driver opengl3_es --audio-driver Pinedra \
    --resolution "${pnd_w:-640}x${pnd_h:-480}" --max-fps $FPS --main-pack "$D/CashCowDX.pck" "$@"
