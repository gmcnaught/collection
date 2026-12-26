# Cursed Castilla

Maldita Castilla EX: Locomalito's and Abylight's extended version of 2016 of the arcade platformer (music by
Gryzor87), a GameMaker game that is sold. The Steam version's data, run on the MiSTer's ARM by gmloader-next with
GameMaker's Android runner and drawn by Pinedra GPU's core with the OpenGL ES 2 profile, through Mesa with the
profile's driver. The core and the driver are in [`es2core`](../es2core/), which the core's titles share. The port
follows [Maldita Castilla's](../maldita/).

## Upstream

- gmloader-next, <https://github.com/gmcnaught/gmloader-next>, commit `c1ea1c1`, GPL 2: the loader for
  GameMaker's Android runner, with its MiSTer layer. Its own blitter is off here, so every GL call reaches Mesa.
- `../maldita/gmloader-gl-dir.patch`: `GMLOADER_GL_DIR` names the folder of Mesa's libraries.
- `gmloader-sdl-keymap.patch`: `GMLOADER_JOY_KEYMAP`, the gamepad as the game's keyboard, with SDL's gamepads.
  gmloader-next has it for its own cores' joystick words, which nothing may map on this core.
- PortMaster's port of the game (Ganimoth's),
  <https://github.com/PortsMaster/PortMaster-New/tree/main/ports/cursedcastilla>, two files at commit `b79eda1`,
  pinned by their SHA-256 in `build.sh`: `cursedcastilla.port`, a zip with GameMaker's Android runner alone
  (`lib/`: `libyoyo.so`, `libopenal.so`), in the package as `mygame.apk`; and `tools/patch.xdelta`, which makes the
  runner's `game.droid` from the Steam version's `data.win` (it fits the game's picture to a screen that is not a PC's
  window).
- xdelta 3.0.11, <https://github.com/jmacd/xdelta>, GPL 2: applies the patch on the MiSTer. Built static, with
  Debian's liblzma (the patch is packed with LZMA).
- The game: <https://store.steampowered.com/app/534290/>. Nothing of it is in this repository or the package.

## The game's data

The player's own Steam copy, and of it one build, the one PortMaster's patch was made from: in Steam's console
(`steam://open/console`), `download_depot 534290 534291 8142126060031850682`. Pinedra Collection takes `data.win`
out of the folder Steam downloaded (known by its size, 103,818,127 bytes, and `Cursed_Castilla.exe` beside it;
SHA-256 `cb34b4e2d5867e2e9f22330e184b6ba4f2263d6ec64980d293b47a11618b5038`) into the game's data folder
(`/media/fat/games/pinedra/cursedcastilla` unless Pinedra Collection moved it). The first start makes `game.droid`
from it with xdelta3, some 15 seconds, checks the result's SHA-256 and removes `data.win`. xdelta3 refuses the
`data.win` of another build. A `game.droid` made already (103,818,255 bytes) is taken as it is. The game keeps its
saves (`mcex.sav`) in the same folder.

## Building

```sh
bash ports/cursedcastilla/build.sh work
```

`build.sh` fetches gmloader-next at its commit with its submodules, applies the two patches and builds it in its own
docker image (`Dockerfile.gmloader-build`, `MISTER_BUILD=1 MISTER_NATIVE_VIDEO=1`), builds xdelta3 there and
downloads PortMaster's two files. Out: `work/cursedcastilla-mister/`.

## On the MiSTer

`run.sh` makes `game.droid` if there is none yet, writes `gmloader.json` into the data folder and starts gmloader with
`GMLOADER_PRESENT=egl`: its picture shown by `eglSwapBuffers` at the screen's refresh, its sound through ALSA
(MiSTer's `/dev/MrAudio`). The data is the Windows version's, so the runner is told it runs on Windows
(`force_platform`).

The game's logic takes one step a picture, so vertical sync is always on and there is no other frame rate: Pinedra
Collection's page shows neither row for it, and `run.sh` sets both.

The gamepad comes through Pinedra's SDL (`pinedra/lib`), as Maldita Castilla's. The game's own gamepad handling takes
the d-pad for its buttons (up jumps, left attacks), so the pad plays the game's keyboard instead, as in PortMaster's
port, and the game sees no gamepad: the left stick or the d-pad moves, A or Y attacks, B or X jumps, Start opens the
game's menu (its options and Quit).

Without the core, its driver or the game's data the start ends with a line that says which is missing, and Pinedra
Collection shows it.

## Licences

gmloader-next's licence goes into the package as `LICENSE-gmloader-next.md`, xdelta's as `LICENSE-xdelta3.txt`. The
game is Locomalito's and Abylight's; the player brings it.
