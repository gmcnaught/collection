# Celeste

Maddy Makes Games' platformer of 2018, its own Linux build (C# on FNA) running on Mono 6.12 on the
MiSTer's ARM, drawing with Pinedra GPU's core of the OpenGL ES 2 profile (`config/Pinedra ES2.rbf`, a core
of its own: the shared core has no programmable shaders). Its shortcut loads that core; the shared core's
games are unaffected.

## The game's data

Your own copy of **itch.io's Linux download** (DRM-free): its game folder, with `Celeste.exe`, `FNA.dll`
and `Content/`, in the game's data folder (`/media/fat/games/pinedra/celeste` unless Pinedra Collection
moved it). Pinedra Collection's Install game files takes it from the install folder and checks
`Celeste.exe`'s size (2572800 bytes). Steam's Linux build is not supported: it exits at its start
without the Steam client running.

The first install converts the game's sound once (`prepare.sh`, about half an hour): FMOD's banks hold
Vorbis, which FMOD decodes on a thread of its own, a quarter of a core on the MiSTer. `bin/fsbfad`
re-encodes them as FMOD's FADPCM at 24 kHz, the rate the game's sound is mixed at here; the frames of
the heavy rooms get 4 to 5 ms shorter. The banks' events and markers stay as they are.

## Playing

The game's own menus and controls; the gamepad as the game maps it. Saves and settings are in
`home/Celeste/Saves` of the data folder. Pinedra's graphics presets are in the game's options
(CelestePatches): distortion, bloom, lighting and particles start off, which the measurements below
assume.

- **Size**: Pinedra Collection's Resolution, the whole screen. The game letterboxes its 16:9 picture in
  a 4:3 window, so a 4:3 CRT shows it unstretched. 640 x 480, the default, is drawn at 320 x 240 and
  enlarged by the core (the game's world is 320 x 180 pixels anyway; its menus' text is coarser).
  `CEL_FULL=1` draws 640 x 480 itself, at about 30 % more time in the menus.
- **CRT**: Pinedra Collection's CRT visible area shrinks the picture into the middle of the screen
  (90 %: 288 x 216 in 320 x 240, the ES2 driver's frame, black around it; no cost measured). 320 x 240
  is 240p on a 15 kHz CRT; with `CEL_FULL=1` the 240p setting shows the 640 x 480 picture as 640 x 240.
  HDMI fits the 4:3 framebuffer by its size, so the shape holds there too, unless the core's OSD has
  "Full screen" on.
- **Frame times** on a MiSTer at 320 x 240 (ES2 driver of pinedra-gpu's main at 7631283): 10/j-19
  15.5 ms, 6/00 13.0 ms (60 frames a second in the levels); title 42 ms, chapter select 46 ms. The
  menus' 3D mountain is the GPU's limit there (about 27 ms of its time a frame alone).

## What the port changes

| Part | Change |
|---|---|
| `src/CelestePatches.cs` | JohnnyonFlame's fnapatches (MIT, `src/LICENSE.fnapatches`): the graphics presets, loaded through Harmony |
| `src/Fast.cs`, `src/Fast2.cs` | Pinedra's: the levels' entities, tiles and backgrounds drawn with fewer draws and less overdraw; culling that keeps the picture the same |
| `src/Mtn.cs` | The overworld's models drawn indexed and culled by mesh (pixel-identical); the buildings (33,418 triangles) from a coarse copy, vertices merged on a 0.03 grid where their texture coordinates agree (20,307 triangles; chapter select 69 to 46 ms). `CEL_MTNLOD=0` draws them in full |
| `src/Trail.cs` | The trails (TrailManager), above all those of the chasers in Old Site (each leaves a copy every 0.1 s that lasts a second): each copy drawn only where its 64 x 64 cell has something, the target whitened only where it was drawn into. The cells hold what the game's own pass leaves (`CEL_TRAILCHECK=1` reads the target back and checks); the smaller quads sample the same texels, but where a copy sits exactly half a pixel off the GPU's rounding may pick a neighbouring one. 2/10, five chasers: about 0.8 ms a frame |
| `src/Chase.cs` | The chasers find the player's state of a moment ago by halving instead of walking 4 s of states from the oldest (0.8 ms a frame with five); the same state (`CEL_CHASECHECK=1` asks the game's walk too and counts differences) |
| `src/Irq.cs` | The CPUs by the scene. In the levels, where the game's thread (CPU0) limits the frame, the USB controller's interrupt (dwc2, ~9,000 a second) and every other program (`PND_CPU_ISOLATE=1`, as Maldita Castilla's launcher does) go to CPU1: 10/j-19 21.0 to 15.5 ms together. In the menus, where the driver's thread (CPU1) limits it, they go back. `run.sh` notes the masks and puts them back when the game ends. `PND_USB_IRQ=0`, `PND_CPU_ISOLATE=0` leave them |
| `src/Pace.cs` | One update and one picture per refresh, on the core's own refresh counter instead of FNA's clock (1/60 s steps in a level; elsewhere a step per refresh gone by, at most four), and the core's "in order" flag, which no SDL game had (our SDL turns the driver's vertical sync off): a picture finished before the screen took the one before waits instead of replacing it. Chase room 2/10, 20 s, counted from the framebuffers the screen took: 137 refreshes repeating the picture before and 123 pictures never shown, then 6 and 8 (with the driver's thread at nice -20, `run.sh`). `PND_PACE=0`: FNA's own step |
| `src/Gc.cs` | The game's full garbage collection at every room transition and respawn (`Level.TransitionRoutine`, `Level.Reload`) only the nursery's: on the MiSTer, with a heap of ~115 MB, each full one was a frame of 175 to 265 ms; chapter 2's chase, rooms 3 to 2: transitions 19 to 69 ms, no major collection in 190 s. `PND_GC_FULL=1`: the game's own |
| `src/PndCeleste.cs` | The agent (`mono --agent`) that loads CelestePatches on the game's thread and removes the overlay's full-size buffer |
| `fna3d-celeste.patch` | FNA3D 21.03 without Vulkan; the game's effects from `shaders/` (our GLSL, `CEL_SHADERS`) in place of MojoShader's translation |
| `fmod_sdl-rate.patch` | FMOD_SDL: FMOD mixes at `PND_FMOD_RATE` (24000; 0: FMOD's 48000), which takes a fifth of a core less |
| `src/fsbfad.c` | The banks' converter (`prepare.sh`) |
| `src/gssapi_stub.c` | `libgssapi_krb5.so.2`, which Mono's `libmono-native.so` needs and the MiSTer has not |

Diagnostics (environment): `CEL_PLAIN=1` the game's own drawing, `CEL_FAST=N` a mask of Fast's parts,
`CEL_PATCH=0` no CelestePatches, `CEL_COST=1` the entities' costs in the log (`CEL_COSTSTEPS="Type.Method ..."`: more of
the game's methods timed).

## Building

Not in the CI: it compiles against the game's own assemblies and needs FMOD's SDK, neither free to
download. A release is built by hand:

```sh
CELESTE_DIR=.../Celeste FMOD_SDK=.../fmodstudioapi11014linux.tar.gz PND_ES2_LIBS=DIR ./build.sh WORKDIR celeste
```

`PND_ES2_LIBS` holds the ES2 profile's Mesa libraries (pinedra-gpu's `driver/es2/build.sh` at 7631283, its main with #37: the CRT area, 16:9 and 240p) and the
runtime's SDL2 of the same commit (`ports/runtime`), which makes its context through EGL on that core;
the package carries them in `lib/es2/` until Pinedra GPU's runtime does. `build.sh` lists every pin.

## Licences

The game is Maddy Makes Games'; nothing of it is in this repository or the package. The package's
`LICENSES/`: Mono's (its packages' copyright file), FNA3D, MojoShader, FAudio and FMOD_SDL (zlib),
Harmony and fnapatches (MIT), and FMOD's licence for the FMOD Studio 1.10.14 libraries the package
includes (`libfmod.so.10`, `libfmodstudio.so.10`). Our code here is under this repository's licence.
