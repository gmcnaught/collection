#!/bin/bash
# Bar Hop (Hypnotic Owl, 2022; free) on Pinedra GPU's core with the OpenGL ES 2 profile: the daemon starts this when
# that core is loaded as "p_Bar Hop" (pinedra/cores.txt). The game's data, run by gmloader-next (pinedra/gmloader,
# which the GameMaker games share) with GameMaker's Android runner, draws through Mesa with the ES2 profile's driver,
# which is with the core (pinedra/es2core). The data, game.droid, the runner's libraries in lib/armeabi-v7a/ (Get the
# game puts both there) and the high scores (save.ini) are in the game's data folder (settings.sh's pnd_data,
# /media/fat/games/pinedra/barhop unless Pinedra Collection moved it). Arguments go to gmloader.
cd "$(dirname "$0")"
PKG=$PWD
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-barhop}"
D=${pnd_data:-/media/fat/games/pinedra/barhop}
[ "${pnd_data_ok-1}" ] || exit 1
for f in game.droid lib/armeabi-v7a/libyoyo.so lib/armeabi-v7a/liboboe.so lib/armeabi-v7a/libc++_shared.so; do
    [ -f "$D/$f" ] || { echo "run.sh: no $D/$f (Pinedra Collection's Get the game puts it there)"; exit 1; }
done
GM=$PKG/../gmloader
[ -f "$GM/gmloader" ] || { echo "run.sh: the game's program is not installed ($GM)"; exit 1; }
ES2=${PND_ES2_LIB:-$PKG/../es2core/lib}
[ -f "$ES2/swrast_dri.so" ] || { echo "run.sh: the driver of the game's core is not installed ($ES2)"; exit 1; }
# gmloader's settings, written at every start: the game and its saves in the data folder (the runner reads game.droid
# from its save folder; a long path is taken through /tmp/s, gmloader-next #45). The runner ends without a package file
# to open, so it gets stub.apk, which holds nothing of the game. No blitter (the GL driver draws everything), and no
# gamepad for the game, which reads the keyboard alone (GMLOADER_JOY_KEYMAP below)
J=$D/gmloader.json
cat > "$J" << EOF
{
    "save_dir" : "$D",
    "apk_path" : "$PKG/stub.apk",
    "blitter" : 0,
    "show_cursor" : false,
    "disable_controller" : false,
    "disable_depth" : true,
    "disable_extensions" : false,
    "disable_joystick" : true,
    "disable_rumble" : false,
    "rumble_scale" : 1.0,
    "force_platform" : "os_android"
}
EOF
# The driver: Mesa's libraries in the core's folder (GMLOADER_GL_DIR, gmloader-gl-dir.patch); without the core Mesa
# would draw in software and show nothing, so gmloader ends then with a line that says so (GMLOADER_EGL_RENDERER).
# Frames by eglSwapBuffers, which the driver shows at the screen's refresh (GMLOADER_PRESENT=egl); the gamepad through
# Pinedra's SDL in pinedra/lib (the core's "MiSTer gamepad": MiSTer's main program holds the pads themselves).
# The game draws in 640 x 520, which the runner shrinks to the screen's 640 x 480.
# Its picture takes nearly all of the GPU's time for a refresh, so two things it has no use for are left out: a depth
# buffer for its surface (disable_depth above) and the picture before, which would be loaded and then drawn over
# (GMLOADER_FRESH_SURFACE, gmloader-fresh-surface.patch: the sky and the ground cover the view everywhere)
export GMLOADER_FRESH_SURFACE=${GMLOADER_FRESH_SURFACE-1}
export GMLOADER_PRESENT=egl GMLOADER_BLITTER=0 GMLOADER_RENDER_W=640 GMLOADER_RENDER_H=480
export GMLOADER_GL_DIR=$ES2 GMLOADER_EGL_RENDERER=${GMLOADER_EGL_RENDERER-Pinedra GPU ES2}
export LD_LIBRARY_PATH=$ES2:${PND_SDL_LIB:-$PKG/../lib} LIBGL_DRIVERS_PATH=$ES2 EGL_PLATFORM=surfaceless \
    LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=pinedra
# The game draws a CRT over its picture: scanlines, dark edges, rounded corners. Off with Pinedra Collection's CRT overlay
# (settings/barhop.cfg's crt_overlay=, read here: the shared settings.sh knows no title's own rows) and always at 240p,
# where its lines turn into dark bands. The game has no option for it, so it gets a copy of its data in /tmp in which the
# overlay's object is not visible, one byte (GMLOADER_GAME_FILE, gmloader-game-file.patch). The player's file stays as
# it is, and a game.droid other than the known one keeps the overlay
_overlay=$(sed -n 's/^crt_overlay=\([01]\).*$/\1/p' "/media/fat/pinedra/settings/${PND_GAME:-barhop}.cfg" 2> /dev/null | tail -n 1)
[ "${PND_240P:-0}" = 1 ] && _overlay=0
rm -f /tmp/barhop.droid
if [ "${BARHOP_OVERLAY-${_overlay:-1}}" = 0 ]; then
    if [ "$(md5sum < "$D/game.droid")" = "228871d5223030a684186e6cdef4180a  -" ] \
            && cp "$D/game.droid" /tmp/barhop.droid \
            && printf '\0' | dd of=/tmp/barhop.droid bs=1 seek=868552 conv=notrunc 2> /dev/null; then
        export GMLOADER_GAME_FILE=/tmp/barhop.droid
    else
        echo "run.sh: the CRT overlay stays (another version of game.droid, or no room in /tmp)"
    fi
fi
# The pad plays the game's keyboard, as in PortMaster's port (gmloader-sdl-keymap.patch): the d-pad or the left stick
# the arrows, A and B Space and Start Enter (both confirm), Select Esc (from a game to the title, from the title out of
# the program). Bits: 0-3 right, left, down, up, 4 A, 5 B, 8 Start, 9 Back (Select)
export GMLOADER_JOY_KEYMAP=${GMLOADER_JOY_KEYMAP-0=right,1=left,2=down,3=up,4=space,5=space,8=enter,9=esc}
# gmloader opens a window of SDL's dummy driver, which never has the keyboard's focus: SDL drops a gamepad's presses
# then, unless told to take them in the background too
export SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1
# The game takes one step a picture, 60 a second, and the screen paces it: always with vertical sync, no other frame
# rate, and without the runner's own wait for the next step's time (GMLOADER_FRAME_SLEEP=0), which beside a screen at
# 59.9x brings a picture one refresh late every few seconds
unset PND_HZ PND_VRR
export PND_VSYNC=1 GMLOADER_FRAME_SLEEP=${GMLOADER_FRAME_SLEEP-0}
# Sound: Pinedra's SDL driver for /dev/MrAudio, which the core paces (gmloader's default is ALSA, a second resampler),
# and the runner's OpenAL mixing at the sounds' own 44,100 Hz in place of its 22,050. The runner plays through Oboe,
# which gets gmloader's OpenSL ES (GMLOADER_OPENSLES, gmloader-opensles.patch)
export SDL_AUDIODRIVER=${SDL_AUDIODRIVER-mraudio} GMLOADER_AL_HZ=${GMLOADER_AL_HZ-44100} GMLOADER_OPENSLES=1
# Pinedra Collection's Show FPS: the driver's overlay (the game has no counter), unless Collection's Performance
# overlay is on already: PND_HUD goes over it and would make its Detailed the compact one
if [ "${pnd_fps:-0}" = 1 ] && ! grep -q '^overlay=[12]' /media/fat/pinedra/settings/all.cfg 2> /dev/null; then
    export PND_HUD="${PND_HUD-1}"
fi
# Pinedra's start animation, which this core's driver does not play: the core's own program, before the game
[ -f "$ES2/../splash" ] && "$ES2/../splash"
# gmloader finds the runner's libraries, lib/armeabi-v7a/, from the working folder: the data folder
cd "$D"
exec nice -n -10 "$GM/gmloader" -c "$J" "$@"
