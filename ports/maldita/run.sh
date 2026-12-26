#!/bin/bash
# Maldita Castilla (Locomalito, 2012; freeware) on Pinedra GPU's core with the OpenGL ES 2 profile: the daemon starts
# this when that core is loaded as "p_Maldita Castilla" (pinedra/cores.txt). The game's data, run by gmloader-next
# with GameMaker's Android runner (both in pinedra/gmloader, which the GameMaker games share), draws through Mesa
# with the ES2 profile's driver, which is with the core (pinedra/es2core). Its data, game.droid (Get the game puts it
# there, and mygame.apk, the game's own Android build, which Pinedra Collection takes the game's picture from), and
# its saves are in the game's data folder (settings.sh's pnd_data, /media/fat/games/pinedra/maldita unless Pinedra
# Collection moved it). Arguments go to gmloader.
cd "$(dirname "$0")"
PKG=$PWD
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-maldita}"
D=${pnd_data:-/media/fat/games/pinedra/maldita}
[ "${pnd_data_ok-1}" ] || exit 1
[ -f "$D/game.droid" ] || { echo "run.sh: no $D/game.droid (Pinedra Collection's Get the game puts it there)"; exit 1; }
GM=$PKG/../gmloader
[ -f "$GM/gmloader" ] && [ -f "$GM/runner.apk" ] || { echo "run.sh: the game's program is not installed ($GM)"; exit 1; }
ES2=$PKG/../es2core/lib
[ -f "$ES2/swrast_dri.so" ] || { echo "run.sh: the driver of the game's core is not installed ($ES2)"; exit 1; }
# gmloader's settings, written at every start: the shared runner, the game and its saves in the data folder (the runner reads
# game.droid from its save folder; a long path is taken through /tmp/s, gmloader-next #45), no blitter (the
# GL driver draws everything)
J=$D/gmloader.json
cat > "$J" << EOF
{
    "save_dir" : "$D",
    "apk_path" : "$GM/runner.apk",
    "blitter" : 0,
    "show_cursor" : false,
    "disable_controller" : false,
    "disable_depth" : false,
    "disable_extensions" : false,
    "disable_joystick" : false,
    "disable_rumble" : false,
    "rumble_scale" : 1.0,
    "force_platform" : "os_android"
}
EOF
# The game's CRT overlay at 240p (Resolution, 640 x 240): off, because a CRT has scanlines of its own and the overlay's
# turn into dark bands at 240 lines. Done once, at the first start after Resolution changed to it, and undone at the
# first start after it changed back (overlay.480p keeps the value), so what the player sets in the game's menu stays.
# The game reads config.ini at its start and writes it at its end
C=$D/config.ini O=$D/overlay.480p
if [ "${PND_240P:-0}" = 1 ]; then
    if [ ! -f "$O" ]; then
        v=$(sed -n 's/^overlay="\([0-9.]*\)".*/\1/p' "$C" 2> /dev/null)
        echo "${v:-1.000000}" > "$O"
        [ -f "$C" ] || printf '[DISPLAY]\noverlay="1.000000"\n' > "$C"
        sed -i 's/^overlay="[0-9.]*"/overlay="0.000000"/' "$C"
    fi
elif [ -f "$O" ]; then
    sed -i "s/^overlay=\"[0-9.]*\"/overlay=\"$(tr -cd 0-9. < "$O")\"/" "$C"
    rm -f "$O"
fi
# The driver: Mesa's libraries in the core's folder (GMLOADER_GL_DIR, gmloader-gl-dir.patch); without the core Mesa
# would draw in software and show nothing, so gmloader ends then with a line that says so (GMLOADER_EGL_RENDERER).
# Frames by eglSwapBuffers, which the driver shows at the screen's refresh (GMLOADER_PRESENT=egl); sound through Pinedra's
# SDL to MiSTer's /dev/MrAudio; the gamepad through Pinedra's SDL in pinedra/lib (the core's "MiSTer gamepad": MiSTer's main
# program holds the pads themselves). The game's 320 x 240 picture is drawn at 640 x 480: its CRT overlay has scanlines
# too fine for 240 lines, where they turn into broad dark bands. lib/armeabi-v7a/ (the runner's libstdc++.so) is found
# from the working folder, gmloader's.
export GMLOADER_PRESENT=egl GMLOADER_BLITTER=0 GMLOADER_RENDER_W=640 GMLOADER_RENDER_H=480
export GMLOADER_GL_DIR=$ES2 GMLOADER_EGL_RENDERER=${GMLOADER_EGL_RENDERER-Pinedra GPU ES2}
export LD_LIBRARY_PATH=$ES2:$PKG/../lib LIBGL_DRIVERS_PATH=$ES2 EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 \
    GALLIUM_DRIVER=pinedra
# gmloader opens a window of SDL's dummy driver, which never has the keyboard's focus: SDL drops a gamepad's presses
# then, unless told to take them in the background too
export SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1
# The game takes one step a picture, and the screen paces it: always with vertical sync, no other frame rate, and
# without the runner's own wait for the next step's time (GMLOADER_FRAME_SLEEP=0, gmloader-egl-pace-sound.patch).
# With both waits a picture came one refresh late about every 2 s: 60.00 steps a second by the clock, a screen at 59.9x
unset PND_HZ PND_VRR
export PND_VSYNC=1 GMLOADER_FRAME_SLEEP=${GMLOADER_FRAME_SLEEP-0}
# Sound: Pinedra's SDL driver for /dev/MrAudio, which the core paces (gmloader's default is ALSA, a second resampler
# paced by a dummy card), and the runner's OpenAL mixing at the sounds' own 44,100 Hz in place of its 22,050 Hz,
# which sounds muffled (at 48,000 it would resample them itself, by straight lines; SDL does it better)
export SDL_AUDIODRIVER=${SDL_AUDIODRIVER-mraudio} GMLOADER_AL_HZ=${GMLOADER_AL_HZ-44100}
# Pinedra Collection's Show FPS: the driver's overlay (the game has no counter), unless Collection's Performance
# overlay is on already: PND_HUD goes over it and would make its Detailed the compact one
if [ "${pnd_fps:-0}" = 1 ] && ! grep -q '^overlay=[12]' /media/fat/pinedra/settings/all.cfg 2> /dev/null; then
    export PND_HUD="${PND_HUD-1}"
fi
# Pinedra's start animation, which this core's driver does not play: the core's own program, before the game
[ -f "$PKG/../es2core/splash" ] && "$PKG/../es2core/splash"
cd "$GM"
exec nice -n -10 ./gmloader -c "$J" "$@"
