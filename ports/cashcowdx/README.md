# Cash Cow DX

Sebastian Kostka's arcade platformer of 2024, produced by Pixel Games, a Godot 4.3 game: Godot itself, built for the
MiSTer's ARM, with a 2D renderer on the OpenGL 1.x that Pinedra GPU's core has. The player brings the game's own file
from the GOG release.

## Upstream

- Godot 4.3-stable, <https://github.com/godotengine/godot>, MIT: the release's source file, pinned by its SHA-256.
- cash.cow.dx-mister, <https://github.com/gmcnaught/cash.cow.dx-mister>, commit `18e88b9`: the game's earlier MiSTer port,
  for another core, under GPL 3. `null_gl`, parts of `canvas_gl1` and the processor's part of `godot.patch` began there;
  its author gives them here under MIT. `build.sh` takes the script patches (`src/patches`) from there.

## The game's data

`CashCowDX.pck` from the GOG version, copied into the game's data folder (`/media/fat/games/pinedra/cashcowdx` unless
Pinedra Collection moved it). Settings and high scores go below `data/` there.

Pinedra Collection takes the Steam version's file too (24,861,552 bytes, 64 more than GOG's). In that file the
GodotSteam add-on has no library for this processor, and the one script that uses it, `managers/steam_manager.gd`,
does not load. The log says so at every start ("No GDExtension library found", "Identifier "Steam" not declared").
No other script of the 160 in the file names that one: achievements and scores go out as signals, which nobody hears
then, and the rest only ask which platform the build is for. Tried on a MiSTer with the script patches: the attract
mode and play.

## How it draws

Godot's Compatibility renderer needs OpenGL ES 3 and shaders. Here it runs with OpenGL calls that do nothing
(`null_gl`), for its work on the processor: what is visible, in which order and where. Each canvas command then becomes
triangles.

- `godot/drivers/gles3/canvas_gl1`: rectangles, polygons and primitives by the arithmetic of Godot's canvas shader,
  with its blend modes, clipping and the game's one shader for sprites, the white hit flash. Lights, meshes,
  nine-patches, thin lines and other shaders are not drawn, because the game has none; the log names one that turns up.
- `godot/drivers/gles3/gl1_draw`: the OpenGL 1.x calls, without Godot. Triangles with the same texture, blending and
  clipping go out as one `glDrawArrays`. The picture is drawn at 320 x 240 into a texture and goes from there to the
  window with nearest filtering, at 4:3. The flash is `GL_COMBINE`'s interpolation. A texture taller than 2048 (the
  title's logo, 320 x 3072) is kept in two pieces; one wider than 2048 (the bezel, which the game leaves off at 4:3) is
  not kept.
- `godot/platform/linuxbsd/pinedra`: the window, the gamepad, the keyboard and the sound through Pinedra's SDL2.

Everything that calls OpenGL is on the main thread. The driver keeps that thread on core 0; its own thread, SDL's sound
thread (`PND_AUDIO_CORE=1`) and Godot's workers, which decode the sound effects at the start, are on core 1.

`godot.patch` has the changes to Godot's own files: the hooks for the above, and less work for the processor in the
places where the game spends its time (scripts parsed once, short sounds decoded once at the start, sorted lists that
stay sorted, setters that return when nothing changes, no 64-bit divisions in hash tables).

## The script patches

`patches/` in the package holds scripts that replace a few of the game's while it runs, with fewer nodes and calls a
frame. They follow the game's own scripts, so they are not in this repository. `build.sh` fetches them from the earlier
port at its pinned commit and has Godot's Linux editor turn them into binary tokens. The engine loads
`mister_patches.gdc` as the last autoload when `MISTER_PATCHES_DIR` names their folder, and `MISTER_PATCHES=0` runs the
game without them. The two for the disco lights stay out: they avoided soft edges that the earlier core could not draw.

What they are worth, on a DE10-Nano in the first level, the same buttons at the same times:

| Processor | Script patches | Late pictures in the level's first 5.5 s | A level's start stands still for |
|---|---|---|---|
| 800 MHz | yes | none | 0.4 s |
| 800 MHz | no | 16 to 27, single ones 50 to 120 ms long, where the player runs through a row of gold | 1.05 s |
| 1000 MHz | no | none in two runs; 11 in the 8 s after in one of them | 0.15 s |

## Building

```sh
PND_NO_COLLECTION=1 ./build.sh work cashcowdx
```

Out: `work/cashcowdx-mister/`. The settings for a local build are at the top of `ports/cashcowdx/build.sh`.
`test/gl1_test.cpp` checks `gl1_draw` on a PC with Mesa; its first lines say how.

## On the MiSTer

Vertical sync is on unless Collection says otherwise. Without it, or at another refresh rate, the engine holds 60
pictures a second itself, because some of the script patches' display effects run once a picture. The game itself goes by
the clock, so it keeps its speed at a lower refresh rate too. When the core goes or the menu ends the game, SDL's quit
event closes it the way a window's close button would.

Two things keep the scrolling even, where every picture has to show one more step of the game:

- Godot takes a screen of 59.95 Hz for one of 60. The difference adds up to a second step in one picture every 16 s.
  `godot.patch` lets it go little by little (`main_timer_sync.cpp`).
- `run.sh` lets the game be one picture ahead of the driver (`PND_FRAMES_AHEAD=1`). A game that waits for the screen has
  none otherwise, and two pictures of 20 ms in a row then showed one picture twice. A button may take up to one picture
  longer to the screen.

The game itself stands still for one step when a jump starts, turns into a fall or ends.

The d-pad or the left stick moves, B (the lower button) jumps and confirms, A (the right one) goes back, Start or Select
pauses. Godot goes by a button's place and Pinedra's SDL by its name on a Super Nintendo pad, so
`display_server_pinedra.cpp` swaps A with B and X with Y (`button_by_place`).

## Licences

The engine code here (`godot/`, `godot.patch`, `test/`) is under the MIT license, as Godot is: `LICENSE`. `build.sh` and
`run.sh` are under the Collection's licence. The port's licence, Godot's and its list of others' work go into the package
(`LICENSE-port.txt`, `LICENSE-godot.txt`, `COPYRIGHT-godot.txt`), and so does the GPL 3 that the script patches come under
(`patches/LICENSE`).
