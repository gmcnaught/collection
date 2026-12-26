# Maldita Castilla

Locomalito's arcade platformer of 2012 (music by Gryzor87), freeware: the game's own GameMaker build for Android,
run on the MiSTer's ARM by gmloader-next and drawn by Pinedra GPU's core with the OpenGL ES 2 profile, through Mesa
with the profile's driver. The core and the driver are in [`es2core`](../es2core/), which the core's titles share.

## Upstream

- gmloader-next with GameMaker's Android runner, in [`gmloader`](../gmloader/), the folder the GameMaker games share:
  its commit, its patches and where the runner comes from are described there. Since 0.2.0 the game runs on that
  runner and not on the one of its own Android build: one program and one runner for Maldita Castilla and Cursed
  Castilla.
- The game: <https://www.locomalito.com>, under Creative Commons BY-NC-ND 4.0. Nothing of it is in this repository
  or the package.

## The game's data

Get the game downloads the game's MiSTer release, maldita.castilla-mister v0.4.2 from GitHub (64 MB, pinned by its
SHA-256 in `ports/config/install.c`), and takes only the game's own files out of it, as they are: `mygame.apk`,
`game.droid` (the release's `saves/game.droid`), the licence and the author's readme. They go into the game's data
folder (`/media/fat/games/pinedra/maldita` unless Pinedra Collection moved it), where the game also keeps its saves
and options (the game's options include its own CRT effect). The game's data is `game.droid`; `mygame.apk` is not
run any more, and Pinedra Collection takes the game's picture from it.

## Building

```sh
bash ports/gmloader/build.sh work
bash ports/maldita/build.sh work
```

The first builds the shared program (`work/gmloader-mister/`), the second lays out this game's start script:
`work/maldita-mister/`.

## On the MiSTer

`run.sh` writes `gmloader.json` into the data folder (the game and its saves there; a long path reaches the runner
through `/tmp/s`, gmloader-next #45) and starts gmloader with `GMLOADER_PRESENT=egl`: its picture shown by
`eglSwapBuffers` at the screen's refresh, its sound through Pinedra's SDL (MiSTer's `/dev/MrAudio`), mixed at 44.1 kHz.
The screen paces the game: the runner's own wait for the next step is off (`GMLOADER_FRAME_SLEEP=0`).

The game's own picture is 320 x 240, drawn here at 640 x 480 for its CRT overlay, whose scanlines are too fine for 240
lines: they turn into broad dark bands there. Resolution's 640 x 240 is for a CRT, which has scanlines of its own, so
`run.sh` switches the overlay off when Resolution changes to it and back to what it was when Resolution changes back
(`overlay` in the game's `config.ini`). In between the game's own menu decides.

The game's logic takes one step a picture, so vertical sync is always on and there is no other frame rate: Pinedra
Collection's page shows neither row for it, and `run.sh` sets both.

The gamepad comes through Pinedra's SDL (`pinedra/lib`): MiSTer's main program holds the pads themselves
(`EVIOCGRAB`), so the system's SDL sees a pad that sends nothing; Pinedra's gives the core's, "MiSTer gamepad".
gmloader's window is one of SDL's dummy driver, which never has the keyboard's focus, and SDL drops a pad's presses
without it: `run.sh` sets `SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1`. The left stick or the d-pad moves, A attacks, B
jumps, Start opens the game's menu (its options, among them another set of buttons, and Quit).

Without the core, its driver or the game's files the start ends with a line that says which is missing, and Pinedra
Collection shows it.

## Licences

gmloader-next's licence is in the shared folder. The game is Locomalito's, under CC BY-NC-ND 4.0, whose text Get the
game installs with it.
