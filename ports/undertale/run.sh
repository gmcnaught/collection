#!/bin/bash
# Undertale (Toby Fox, 2015) on Pinedra GPU's core with the OpenGL ES 2 profile: the daemon starts this when that
# core is loaded as "p_Undertale" (pinedra/cores.txt). The game's data, run by gmloader-next (in pinedra/gmloader,
# which the GameMaker games share) with the GameMaker Android runner of the game's own version (runner.apk here),
# draws through Mesa with the ES2 profile's driver, which is with the core (pinedra/es2core). The game is sold: its data is the player's own, in the game's
# data folder (settings.sh's pnd_data, /media/fat/games/pinedra/undertale unless Pinedra Collection moved it), where
# its saves are too: the Windows version's data.win (or the Linux version's game.unx) with the music files (*.ogg)
# beside it. Arguments go to gmloader.
cd "$(dirname "$0")"
PKG=$PWD
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-undertale}"
D=${pnd_data:-/media/fat/games/pinedra/undertale}
[ "${pnd_data_ok-1}" ] || exit 1
# The runner reads the game as game.droid: the Windows version's data.win or the Linux version's game.unx under that
# name, unchanged (as in PortMaster's port)
if [ ! -f "$D/game.droid" ]; then
    for f in data.win game.unx; do
        [ -f "$D/$f" ] && mv "$D/$f" "$D/game.droid" && break
    done
fi
[ -f "$D/game.droid" ] || { echo "run.sh: no $D/game.droid, data.win or game.unx (your own copy of the game: Pinedra Collection's Get the game says which files)"; exit 1; }
GM=$PKG/../gmloader
[ -f "$GM/gmloader" ] || { echo "run.sh: the game's program is not installed ($GM)"; exit 1; }
[ -f "$PKG/runner.apk" ] || { echo "run.sh: the game's runner is not installed ($PKG/runner.apk)"; exit 1; }
# The runner: the one of PortMaster's port of Undertale, in this folder (the shared one in pinedra/gmloader loads this
# game's data and ends before its first picture). It reads the music, the *.ogg files, from inside its own file
# alone, under assets/, so the game's runner file is made in the data folder: the runner's library and the music,
# stored unpacked (as PortMaster's port does). Once, some 20 seconds, and again when the package's runner is newer
# (the music comes out of the old file first) or music files lie in the data folder again. It is put together in
# /tmp, which is memory (the music by links, the file some 100 MB), and written to the card in one piece: the card
# takes small writes slowly (zip straight onto it took 80 seconds). The music files go when the runner's file is
# whole, so a start that was cut off begins again
A=$D/undertale.apk T=/tmp/undertale-apk
if [ -f "$A" ] && [ "$PKG/runner.apk" -nt "$A" ]; then
    echo "run.sh: a newer runner: taking the music out of undertale.apk"
    unzip -q -j -o "$A" 'assets/*' -d "$D" && rm -f "$A" || { echo "run.sh: could not unpack $A"; exit 1; }
fi
if [ ! -f "$A" ] || ls "$D"/*.ogg > /dev/null 2>&1; then
    command -v zip > /dev/null && command -v unzip > /dev/null || { echo "run.sh: zip and unzip are needed to pack the game's music"; exit 1; }
    echo "run.sh: packing the game's music into undertale.apk (once)"
    rm -rf "$T" "$T.apk" "$D/undertale.new.apk"
    mkdir -p "$T/assets"
    # music packed before and music that came later (a translation's): the files in the data folder count
    if [ -f "$A" ]; then unzip -q -j -o "$A" 'assets/*' -d "$T/assets" || exit 1; fi
    ln -sf "$D"/*.ogg "$T/assets/"
    [ -f "$T/assets/mus_story.ogg" ] || { rm -rf "$T"; echo "run.sh: the game's music (the *.ogg files beside data.win) is not in $D"; exit 1; }
    if unzip -q -o "$PKG/runner.apk" 'lib/armeabi-v7a/*' -d "$T" && (cd "$T" && zip -q -0 -r "$T.apk" lib assets); then
        dd if="$T.apk" of="$D/undertale.new.apk" bs=1M 2> /dev/null
    else            # no room in /tmp: straight onto the card
        rm -f "$T.apk"
        (cd "$T" && zip -q -0 -r "$D/undertale.new.apk" lib assets)
    fi && unzip -tq "$D/undertale.new.apk" > /dev/null && mv -f "$D/undertale.new.apk" "$A" && rm -f "$D"/*.ogg
    ok=$?
    rm -rf "$T" "$T.apk" "$D/undertale.new.apk"
    [ $ok = 0 ] || { echo "run.sh: could not write $A"; exit 1; }
fi
ES2=$PKG/../es2core/lib
[ -f "$ES2/swrast_dri.so" ] || { echo "run.sh: the driver of the game's core is not installed ($ES2)"; exit 1; }
# gmloader's settings, written at every start: the game's runner file, the game and its saves in the data folder (the
# runner reads game.droid from its save folder; a long path is taken through /tmp/s, gmloader-next #45), no blitter (the GL
# driver draws everything). The runner is told it runs on Linux, as in PortMaster's port; the game sees no gamepad
# (GMLOADER_JOY_KEYMAP below)
J=$D/gmloader.json
cat > "$J" << EOF2
{
    "save_dir" : "$D",
    "apk_path" : "$A",
    "blitter" : 0,
    "show_cursor" : false,
    "disable_controller" : false,
    "disable_depth" : false,
    "disable_extensions" : false,
    "disable_joystick" : true,
    "disable_rumble" : false,
    "rumble_scale" : 1.0,
    "force_platform" : "os_linux"
}
EOF2
# The driver: Mesa's libraries in the core's folder (GMLOADER_GL_DIR, gmloader-gl-dir.patch); without the core Mesa
# would draw in software and show nothing, so gmloader ends then with a line that says so (GMLOADER_EGL_RENDERER).
# Frames by eglSwapBuffers, which the driver shows at the screen's refresh (GMLOADER_PRESENT=egl); sound through
# Pinedra's SDL to MiSTer's /dev/MrAudio; the gamepad through Pinedra's SDL in pinedra/lib (the core's "MiSTer
# gamepad": MiSTer's main program holds the pads themselves). The game's picture is 640 x 480.
# lib/armeabi-v7a/ (the runner's libstdc++.so) is found from the working folder, gmloader's.
export GMLOADER_PRESENT=egl GMLOADER_BLITTER=0 GMLOADER_RENDER_W=640 GMLOADER_RENDER_H=480
export GMLOADER_GL_DIR=$ES2 GMLOADER_EGL_RENDERER=${GMLOADER_EGL_RENDERER-Pinedra GPU ES2}
export LD_LIBRARY_PATH=$ES2:$PKG/../lib LIBGL_DRIVERS_PATH=$ES2 EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 \
    GALLIUM_DRIVER=pinedra
# The pad plays the game's keyboard, as in PortMaster's port (gmloader-sdl-keymap.patch), by the buttons' places as
# the game's console versions have them: the d-pad or the left stick the arrows, the lower button (Pinedra's B) z
# (confirm), the right one (A) x (cancel), the upper and the left one (X, Y) c (the game's menu), Start Enter
# (confirm), Select Esc (held: the game quits). buttons.txt says the same to MiSTer's button dialog.
# Bits: 0-3 right, left, down, up, 4 A, 5 B, 6 X, 7 Y, 8 Start, 9 Back (Select)
export GMLOADER_JOY_KEYMAP=${GMLOADER_JOY_KEYMAP-0=right,1=left,2=down,3=up,4=x,5=z,6=c,7=c,8=enter,9=esc}
# gmloader opens a window of SDL's dummy driver, which never has the keyboard's focus: SDL drops a gamepad's presses
# then, unless told to take them in the background too
export SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1
# The game takes 30 steps a second, one a picture, and the screen paces it: vertical sync on and the driver's frame
# rate of 30 (every second refresh of a 60 Hz screen), without the runner's own wait for the next step's time
# (GMLOADER_FRAME_SLEEP=0, gmloader-egl-pace-sound.patch). With the runner's wait alone, 30.00 steps a second by the
# clock beside a screen at 59.9x, about one picture in a hundred stayed for three refreshes (50 ms). Without a frame
# rate the game runs at twice its speed
unset PND_VRR
export PND_VSYNC=1 PND_HZ=30 GMLOADER_FRAME_SLEEP=${GMLOADER_FRAME_SLEEP-0}
# Pinedra Collection's 15 kHz lines (settings/undertale.cfg's crt_switch=, read here: the shared settings.sh knows no
# title's own rows): 240p, and 480i in the rooms that the game draws at all 480 lines (gmloader-crt-lines.patch), by
# the game's names for them. In the others its view is 320 x 240, doubled, so every second line shows it whole. Not with
# Collection's 640 x 240, which is 240 lines throughout
_switch=$(sed -n 's/^crt_switch=\([01]\).*$/\1/p' "/media/fat/pinedra/settings/${PND_GAME:-undertale}.cfg" 2> /dev/null | tail -n 1)
if [ "${_switch:-0}" = 1 ] && [ "${PND_240P:-0}" != 1 ]; then
    _rooms=room_start,room_battle,room_floweybattle,room_fastbattle,room_storybattle,room_gameover,room_papdate,room_adate
    _rooms=$_rooms,room_quizholder,room_friendtest,room_floweyx,room_f_phrase,room_flowey_endchoice,room_asrielappears
    _rooms=$_rooms,room_asrielmemory,room_asrieltest,room_afinaltest,room_end_castroll,room_end_mtebott,room_end_theend
    export GMLOADER_480I_ROOMS="${GMLOADER_480I_ROOMS-$_rooms,room_creditsdodger}"
fi
# Sound: Pinedra's SDL driver for /dev/MrAudio, which the core paces (gmloader's default is ALSA, a second resampler
# paced by a dummy card), and the runner's OpenAL mixing at the sounds' and the music's own 44,100 Hz in place of
# its 22,050 Hz, which leaves nothing over 11 kHz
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
