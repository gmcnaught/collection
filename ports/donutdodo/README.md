# Donut Dodo

Zapposh's arcade platformer of 2022, a Godot 3.5.2 game: the player's own copy of its RetroPie Edition, run on the
MiSTer's ARM by the Godot engine with the FRT platform and drawn by Pinedra GPU's core with the OpenGL ES 2 profile,
through Mesa with the profile's driver. The core and the driver are in [`es2core`](../es2core/), which the core's titles
share.

It follows gmcnaught's port, <https://github.com/gmcnaught/donut.dodo-mister>, which has a core of its own. Here the
engine's own OpenGL ES 2 renderer draws, so that port's core, its library that turned OpenGL calls into the core's
commands and its changes to SDL2 are not needed.

## Upstream

- Godot 3.5.2-stable, <https://github.com/godotengine/godot>, MIT: the release's source archive, by its SHA-256.
- FRT 2.1.0, <https://github.com/efornara/frt>, commit `33f739d`, MIT: a Godot platform for small computers. It has the
  window, the OpenGL ES 2.0 context, the sound and the gamepad from SDL2, here the runtime's (`pinedra/lib`).
- `frt-cortex-a9.patch`: FRT builds for ARMv7 with VFPv4 instructions, which the MiSTer's Cortex-A9 does not have. The
  program would end at the first one.
- `frt-gl-renderer.patch`: `FRT_GL_RENDERER` names what has to draw. Without the core Mesa draws on the CPU and nothing
  reaches the screen, so the engine ends then with a line that says so. It also ends, with SDL's reason, when there is no
  OpenGL context.

The engine has no 3D and only the modules the game needs: `gdscript`, `freetype`, `stb_vorbis` and `webp`, and
`navigation`, without which Godot 3.5 crashes at its start. The advanced controls stay in, the game's options use them.

## The game's data

`DonutDodo.pck` from the RetroPie Edition, <https://zapposh.itch.io/donut-dodo-retropie-edition> (in the download's
`DonutDodo/gamedata`). The port was made for version 1.39, SHA-256
`b5b9cc58ef3d767d70cc3290924b5b34ef58caa8ef033b617db6e4530ee2b78d`. Nothing of the game is in this repository or the
package.

The file is in the game's data folder (`/media/fat/games/pinedra/donutdodo` unless Pinedra Collection moved it). The
game's high scores, options and button settings are there too, in `conf/DonutDodoArcade/`. Those of gmcnaught's own
port have the same form: its `games/DonutDodo/conf/DonutDodoArcade` can be copied there.

## Building

```sh
./build.sh work donutdodo
```

`build.sh` downloads both sources at their pins, applies the patches to FRT and builds the engine in the `pinedra-arm`
container. Out: `work/donutdodo-mister/`. The sources and objects take about 1 GB. `PND_GODOT_SRC` puts them elsewhere,
into a folder or a Docker volume, and `PND_JOBS` sets how many compilers run at once.

## On the MiSTer

**Picture.** The game draws 320 x 240 into a texture, which Godot enlarges to the window with the nearest pixel:
exactly twice at 640 x 480. With a CRT visible area below 100 % the window is smaller (576 x 432 at 90 %) and the game's
pixels are not all the same size. The game makes its window fullscreen at its start, and SDL gives such a window the
desktop's size, so `run.sh` sets that to the window's own (`PND_MODE`).

**CRT layout** (Pinedra Collection's row, Off without it). A CRT hides the first and last lines, and the game uses all
240. On moves the score bar 8 lines down, over the level's top corners, and the whole picture 4 lines up, with black
below it: the numbers that suited CRTs in gmcnaught's port. Nothing is scaled, unlike with the CRT visible area. `run.sh`
reads the row (`crt_layout=`) and has Godot load `layout.gd` after the game's own scripts. `DONUT_HUD_DOWN` and
`DONUT_PICTURE_UP` in the environment set other numbers.

**Speed.** The game's logic runs 60 times a second by the clock, whatever the picture's rate, so Vertical sync and Frame
rate are the player's to choose.

**Start.** `run.sh` leaves out Godot's example sky, which the game's file names and Godot would compute at every start
though the game never shows it, by an `override.cfg` in `/tmp` beside a link to `DonutDodo.pck`.

**Threads.** The game's file asks Godot for a rendering thread. FRT has none: it draws on the main thread, the one that
has the OpenGL context, so `run.sh` needs no `--render-thread`.

**Sound.** The game's file names ALSA as its sound driver. FRT has only SDL's and takes that, which plays through the
core (`/dev/MrAudio`) at the game's own 48,000 Hz.

**Gamepad.** Godot does not know the core's pad, "MiSTer gamepad", and would take its Select and Start for the shoulder
triggers. `run.sh` describes the pad in `SDL_GAMECONTROLLERCONFIG`, by the number SDL gives it. SDL makes that number
from the pad's name, so it changes only if the runtime's name for it does. The buttons keep the places they have in
gmcnaught's port:

| Button (its name on a Super Nintendo pad) | In the game |
|---|---|
| D-pad or left stick | Moves |
| Lower button (B) | Jumps and confirms |
| Right button (A) | Goes back |
| Upper button (X) | Options, on the start screen. Pause in a level |
| Select or Start | A coin on the start screen. Pause in a level |
| Select and Start together | Quits the game |

The game's options can give the buttons other uses.

**Leaving.** Quit to Pinedra Collection ends the game as SDL's quit event does: the engine finishes its frame and closes.
The game writes its high scores as they are entered and its options when their page is closed, so what is lost is a round
being played, and a change on an options page still open.

**Errors.** Without the game's file, the core or its driver the start ends with a line that says which is missing, and
Pinedra Collection shows it.

## Not in this version

- gmcnaught's port has a mode for testing (level choice, invincibility).
- `PND_ES2_SCALER=1`, by which the core's scaler could enlarge the picture instead of drawing it, is not set. It does
  nothing with this engine: Godot's last draw is not the plain copy of a texture that the driver looks for.

## Licences

Godot's licence, its list of the libraries inside it and FRT's licence go into the package as `LICENSE-Godot.txt`,
`COPYRIGHT-Godot.txt` and `LICENSE-FRT.txt`. The game is Zapposh's.
