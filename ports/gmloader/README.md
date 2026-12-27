# gmloader-next with GameMaker's runner

The program of the GameMaker games on Pinedra GPU's core with the OpenGL ES 2 profile, [Maldita
Castilla](../maldita/), [Cursed Castilla](../cursedcastilla/) and [Bar Hop](../barhop/): one folder that they share
(`ports/launcher/shared.txt`), `/media/fat/pinedra/gmloader/` on the MiSTer. A game's own folder holds its start
script, which writes gmloader's settings for the game and starts it from here.

- gmloader-next, <https://github.com/gmcnaught/gmloader-next>, commit `c1ea1c1`, GPL 2: the loader for
  GameMaker's Android runner, with its MiSTer layer. Its own blitter is off here, so every GL call reaches Mesa.
- `gmloader-gl-dir.patch`: `GMLOADER_GL_DIR` names the folder of Mesa's libraries, the core's
  ([`es2core`](../es2core/)). Without it gmloader looks for them in its own folder.
- `gmloader-sdl-keymap.patch`: `GMLOADER_JOY_KEYMAP`, the gamepad as a game's keyboard, with SDL's gamepads.
  gmloader-next has it for its own cores' joystick words, which nothing may map on this core. Cursed Castilla sets
  it; without the variable nothing changes.
- `gmloader-egl-pace-sound.patch`, three things the run scripts of all three games switch on:
  - `GMLOADER_FRAME_SLEEP=0`: the runner's own wait for the next step's time is left out, and the driver's swap, which
    waits for the screen's refresh, paces the game. With both, the game ran at 60.00 steps a second by the clock beside
    a screen at 59.9x, and about every 2 s a picture came one refresh late. If the swap does not wait (120 pictures
    in under 15 ms each), the runner's wait is put back.
  - `GMLOADER_AL_HZ=44100`: the rate the runner's OpenAL mixes at, in place of the 22,050 Hz its Android output sets
    (one instruction of `libopenal.so`, changed after a check that it is the one expected). The games' sounds are
    44,100 Hz; at 22,050 nothing over 11 kHz is left. At 44,100 the runner's output is the sounds themselves (a
    recording of it against the files: the difference 64 to 80 dB below the signal); at 48,000 its OpenAL resamples
    by straight lines (17 to 20 dB below). SDL converts to the 48 kHz of `/dev/MrAudio`. A runner with its OpenAL
    inside `libyoyo.so`, as Bar Hop's, has the rate in a variable, which is set the same way.
  - The Android `AudioTrack`'s blocking write leaves one write's worth queued in SDL in place of waiting for an
    empty queue in a loop that never sleeps.
  `GMLOADER_EGL_STAT=1` prints the step's and the swap's time for every 600 pictures and for each one over 25 ms.
  The sound goes out through Pinedra's SDL driver for `/dev/MrAudio` (`SDL_AUDIODRIVER=mraudio` in the run scripts);
  gmloader-next's default here is ALSA.
- `gmloader-opensles.patch`: the runner of Bar Hop is newer and plays its sound through Oboe (`liboboe.so`), which
  wants OpenSL ES. JeodC wrote a layer for it over SDL; `build.sh` takes its files (`thunks/opensles`,
  `3rdparty/opensles`) from [Ganimoth's gmloader-next](https://github.com/Ganimoth/gmloader-next), commit `f3eb26f`,
  GPL 2 (Khronos' headers: MIT-style), and this patch puts them into the build. Only with `GMLOADER_OPENSLES=1`, which
  Bar Hop sets: the OpenAL of the Castillas' runner would take it too, in place of the `AudioTrack` output that both
  games were tried with.
- `gmloader-fresh-surface.patch`: `GMLOADER_FRESH_SURFACE=1` clears the first surface a picture draws into, the game's
  application surface, as it is bound, so that the core need not load the picture before. Only for a game that draws over
  its whole view and leaves its rooms' clearing off. Bar Hop sets it; without the variable nothing changes.
- `gmloader-game-file.patch`: `GMLOADER_GAME_FILE` names the file that the runner reads as `game.droid`. Bar Hop's CRT
  overlay row sets it; without the variable nothing changes.
- `runner.apk`: GameMaker's Android runner (`lib/`: `libyoyo.so`, `libopenal.so`), the file `cursedcastilla.port` of
  PortMaster's port of Cursed Castilla (Ganimoth's),
  <https://github.com/PortsMaster/PortMaster-New/tree/main/ports/cursedcastilla>, at commit `b79eda1`, pinned by its
  SHA-256 in `build.sh`. No game's data is in it.

One runner for both Castillas (Bar Hop's own comes with the game's download): Cursed Castilla's data is of GameMaker's
bytecode 15, Maldita Castilla's of 14. This runner reads both. The one in Maldita Castilla's own Android build does
not read Cursed Castilla's (it ends in `VARI_Load`), so it is not used.

```sh
bash ports/gmloader/build.sh work
```

fetches gmloader-next at its commit with its submodules, applies the patches, builds it in its own docker image
(`Dockerfile.gmloader-build`, `MISTER_BUILD=1 MISTER_NATIVE_VIDEO=1`) and downloads the runner. Out:
`work/gmloader-mister/` with `gmloader`, `runner.apk`, `lib/armeabi-v7a/libstdc++.so` (the runner's, found from the
working folder, so the Castillas' start scripts start gmloader from this folder), and the licences
`LICENSE-gmloader-next.md` and `LICENSE-opensles-headers.txt`.
