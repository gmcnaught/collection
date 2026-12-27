# Bar Hop

Hypnotic Owl's free rhythm game of 2022, inspired by Frogger: to the bar and back home on seven days, in time with the
music. The game's own GameMaker data, run on the MiSTer's ARM by gmloader-next and drawn by Pinedra GPU's core with the
OpenGL ES 2 profile, through Mesa with the profile's driver. The core and the driver are in [`es2core`](../es2core/),
which the core's titles share.

## Upstream

- gmloader-next, the loader for GameMaker's Android runner, with the patches in [`gmloader`](../gmloader/), which the
  GameMaker games share. Of them this game needs `GMLOADER_JOY_KEYMAP` (it reads the keyboard alone),
  `GMLOADER_FRAME_SLEEP=0` and `GMLOADER_AL_HZ=44100` (pace and sound), `GMLOADER_OPENSLES=1` (its runner is newer
  than the other games' and plays through Oboe), `GMLOADER_FRESH_SURFACE=1` and `GMLOADER_GAME_FILE` (below).
- PortMaster's port of the game, by tabreturn: <https://portmaster.games/port/?name=barhop>. The pad's keys are its.
- The game: <https://hypnoticowl.itch.io/bar-hop>. Neither the game nor GameMaker's runner is in this repository or the
  package.

## The game's data

Get the game downloads `barhop.port`, the zip of PortMaster's port (17 MB, at a commit of PortMaster-New, pinned by its
SHA-256 in `ports/config/install.c`). PortMaster has the author's permission to pass the game on
(`ports/barhop/barhop/licences/LICENSE.barhop.png` there). Out of it come

- `game.droid`, the game's data (GameMaker's bytecode 17),
- `lib/armeabi-v7a/`: GameMaker's Android runner for 32-bit ARM, `libyoyo.so`, with `liboboe.so` and
  `libc++_shared.so`. PortMaster's port is for 64-bit handhelds, but its zip has both.

They go into the game's data folder (`/media/fat/games/pinedra/barhop` unless Pinedra Collection moved it), where the
game also keeps its high scores (`save.ini`). The Music Player reads the seven days' tunes out of `game.droid`.

## Building

```sh
bash ports/barhop/build.sh work
```

Out: `work/barhop-mister/`, `run.sh`, `buttons.txt` and `stub.apk`, a zip with one line of text: the runner ends
without a package file that it can open, and takes the game from the data folder when the package has none. The
program is built by `ports/gmloader/build.sh`.

## On the MiSTer

`run.sh` writes `gmloader.json` into the data folder (a long path reaches the runner through `/tmp/s`, gmloader-next
#45) and starts the shared gmloader there with `GMLOADER_PRESENT=egl`: its picture shown by `eglSwapBuffers` at the
screen's refresh, its sound through Pinedra's SDL (MiSTer's `/dev/MrAudio`).

The game draws in 640 x 520, which its runner shrinks to 590 x 480 in the middle of the screen's 640 x 480, and it draws a
CRT over the picture: scanlines, dark edges and rounded corners. **CRT overlay** (Pinedra Collection's row, On without
it) leaves that out, for a real CRT; at 640 x 240 it is always left out, because its lines turn into dark bands there. The
game has no option for it: `run.sh` gives the runner a copy of `game.droid` in `/tmp` in which the overlay's object is not
visible, one byte. The dotted lines between the tiles are the level's own and stay.

The GPU's time for a picture is what limits the game: 18.0 ms on the walk home at first, over the 16.7 of a refresh, so
pictures came late there. Without a depth buffer for the game's surface (`disable_depth`) and without loading the picture
before (`GMLOADER_FRESH_SURFACE`) it is 12.3 ms.

On the way to the bar the player hops when the D-pad says so. On the way home the game hops by itself, one tile down on
every beat, and only left and right count, one step a beat. Logs and crocodiles do not carry the player: they move on
under the player, who has to hop along or falls in. Both are the game's own rules.

The game takes one step a picture, so vertical sync is always on and there is no other frame rate:
Pinedra Collection's page shows neither row for it, and `run.sh` sets both.

The D-pad or the left stick hops, A, B or Start confirms, and Select goes from a game back to the title and from the
title out of the program. `buttons.txt` gives these names to MiSTer's button dialog.

Without the core, its driver or the game's files the start ends with a line that says which is missing, and Pinedra
Collection shows it.

Tried on a MiSTer (2026-12-26, the ES2 core of 2026-12-26, 800 MHz): the title, a game, the bar, the night, home, the
second day, and leaving with Select, with buttons pressed through the core's input ring. 60 pictures a second with
single repeated ones; a room's start takes 0.2 s. The sound that goes to the driver is the game's music sample for
sample, without gaps. Get the game's download and unpacking were run on a PC. Played through on a second MiSTer on a
CRT, with the CRT overlay off. Not tried: Resolution's 640 x 240 on a CRT, and the install and the start from Pinedra
Collection's page.

## Licences

gmloader-next's licence and that of Khronos' OpenSL ES headers are in the shared folder. The game is Hypnotic
Owl's, the runner YoYo Games'.
