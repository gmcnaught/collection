#!/bin/bash
# Cursed Castilla (Maldita Castilla EX; Locomalito and Abylight, 2016) on Pinedra GPU's core with the OpenGL ES 2
# profile: the daemon starts this when that core is loaded as "p_Cursed Castilla" (pinedra/cores.txt). The game's
# data, run by gmloader-next with GameMaker's Android runner (both in pinedra/gmloader, which the GameMaker games
# share), draws through Mesa with the ES2
# profile's driver, which is with the core (pinedra/es2core). The game is sold: its data is the player's own, in the
# game's data folder (settings.sh's pnd_data, /media/fat/games/pinedra/cursedcastilla unless Pinedra Collection moved
# it), where its saves are too: game.droid, or the Steam version's data.win, which the first start makes game.droid
# from. Arguments go to gmloader.
cd "$(dirname "$0")"
PKG=$PWD
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-cursedcastilla}"
D=${pnd_data:-/media/fat/games/pinedra/cursedcastilla}
[ "${pnd_data_ok-1}" ] || exit 1
# The runner reads the game as game.droid, in PortMaster's form of it: the Steam version's data.win (the build of
# depot 534291, manifest 8142126060031850682) with patch.xdelta applied, which fits the picture to a screen that is
# not a PC's window. Made here once, some 15 seconds, and known by its SHA-256: xdelta3 itself refuses a data.win
# of another build. data.win goes when game.droid is there
SUM=dd6f6403e66b3433ecd9ee6cfffe93b8f85a3078fd37e75f1a6364340fdff744
if [ ! -f "$D/game.droid" ] && [ -f "$D/data.win" ]; then
    echo "run.sh: making game.droid from data.win (once)"
    rm -f "$D/game.droid.part"
    if ./xdelta3 -d -f -s "$D/data.win" patch.xdelta "$D/game.droid.part" 2> /tmp/cursedcastilla-xdelta.log &&
        [ "$(sha256sum < "$D/game.droid.part" | cut -d' ' -f1)" = $SUM ]; then
        mv "$D/game.droid.part" "$D/game.droid" && rm -f "$D/data.win"
    else
        rm -f "$D/game.droid.part"
        echo "run.sh: $D/data.win is not the Steam build this port needs (depot 534291, manifest 8142126060031850682)"
        exit 1
    fi
fi
[ -f "$D/game.droid" ] || { echo "run.sh: no $D/game.droid or data.win (your own copy of the game: Pinedra Collection's Get the game says which)"; exit 1; }
GM=$PKG/../gmloader
[ -f "$GM/gmloader" ] && [ -f "$GM/runner.apk" ] || { echo "run.sh: the game's program is not installed ($GM)"; exit 1; }
ES2=$PKG/../es2core/lib
[ -f "$ES2/swrast_dri.so" ] || { echo "run.sh: the driver of the game's core is not installed ($ES2)"; exit 1; }
# gmloader's settings, written at every start: the shared runner, the game and its saves in the data folder (the runner
# reads game.droid from its save folder; a long path is taken through /tmp/s, gmloader-next #45), no blitter (the GL
# driver draws everything). The game's data is the Windows version's, so the runner is told it runs on Windows; the
# game sees no gamepad (GMLOADER_JOY_KEYMAP below)
J=$D/gmloader.json
cat > "$J" << EOF2
{
    "save_dir" : "$D",
    "apk_path" : "$GM/runner.apk",
    "blitter" : 0,
    "show_cursor" : false,
    "disable_controller" : false,
    "disable_depth" : true,
    "disable_extensions" : false,
    "disable_joystick" : true,
    "disable_rumble" : false,
    "rumble_scale" : 1.0,
    "force_platform" : "os_windows"
}
EOF2
# The driver: Mesa's libraries in the core's folder (GMLOADER_GL_DIR, Maldita Castilla's gmloader-gl-dir.patch);
# without the core Mesa would draw in software and show nothing, so gmloader ends then with a line that says so
# (GMLOADER_EGL_RENDERER). Frames by eglSwapBuffers, which the driver shows at the screen's refresh
# (GMLOADER_PRESENT=egl); sound through Pinedra's SDL to MiSTer's /dev/MrAudio; the gamepad through Pinedra's SDL in pinedra/lib
# (the core's "MiSTer gamepad": MiSTer's main program holds the pads themselves). lib/armeabi-v7a/ (the runner's
# libstdc++.so) is found from the working folder, gmloader's.
export GMLOADER_PRESENT=egl GMLOADER_BLITTER=0 GMLOADER_RENDER_W=640 GMLOADER_RENDER_H=480
export GMLOADER_GL_DIR=$ES2 GMLOADER_EGL_RENDERER=${GMLOADER_EGL_RENDERER-Pinedra GPU ES2}
export LD_LIBRARY_PATH=$ES2:$PKG/../lib LIBGL_DRIVERS_PATH=$ES2 EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 \
    GALLIUM_DRIVER=pinedra
# The game's own gamepad handling takes the d-pad for its buttons (up jumps, left attacks), so the pad plays the
# game's keyboard instead, as in PortMaster's port (gmloader-sdl-keymap.patch): the d-pad or the left stick the
# arrows, A and Y z (attack), B and X x (jump), Start Esc (the game's menu). Bits: 0-3 right, left, down, up, 4 A,
# 5 B, 6 X, 7 Y, 8 Start
export GMLOADER_JOY_KEYMAP=${GMLOADER_JOY_KEYMAP-0=right,1=left,2=down,3=up,4=z,5=x,6=x,7=z,8=esc}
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
