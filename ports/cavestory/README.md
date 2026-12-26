# Cave Story (NXEngine-evo)

Studio Pixel's Cave Story (Doukutsu Monogatari, 2004, freeware) through NXEngine-evo, a rewrite of the
game that reads the original's files. The engine draws with SDL2's renderer, whose OpenGL renderer in
the runtime hands its rectangles and sprites to the Pinedra driver as triangles.

## Upstream

- NXEngine-evo, <https://github.com/nxengine/nxengine-evo>, commit `decfe24` (2.6.5 and 77 commits after it)
- Licence: GPL 3. `nxengine-evo-pinedra.patch` is under the same licence.

## Building

```sh
./build.sh work cavestory             # from the repository's top: the runtime, Pinedra Collection, this port
bash ports/cavestory/build.sh work    # this port alone, once work/runtime/ is there
```

`build.sh WORKDIR` clones NXEngine-evo into `WORKDIR`, applies the patch and builds with CMake
(`PORTABLE=ON`) in the `pinedra-arm` container (the runtime dev bundle's `toolchain/Dockerfile`). Out:
`WORKDIR/cavestory-mister/` with `nxengine-evo`, `nxextract`, `run.sh`, `VERSION` and the engine's own
`data/` (its fonts, menu texts, widescreen backgrounds), for `/media/fat/pinedra/cavestory/`.

- SDL2, SDL2_mixer and SDL2_image from the runtime; libpng from the container, the MiSTer's own
  `/usr/lib/libpng16.so.16` at run time.
- `nxextract` takes the music, the sounds and the stages out of the original's `Doukutsu.exe`.

## What the patch changes

- **The size Pinedra Collection sets** (`NXE_W` x `NXE_H`) where the engine's table of sizes has it,
  with two sizes of the MiSTer's screens added at the table's end (so saved indices stay): 960 x 540
  and 960 x 720. The options menu shows the size that runs.
- **The game's data folder** from `NXE_HOME`: the engine's user folder, searched before its own data
  beside the program, where its settings and saved games go too.
- **Show FPS** (`NXE_FPS`) as the engine's frame counter option.
- **libjpeg left out** of the build (the engine asks for it and does not use it).
- **Sound at 48 kHz**, the MiSTer's rate. The engine makes its Organya music and Pixtone effects at its
  `SAMPLE_RATE` and hands them to SDL_mixer unconverted; at 44.1 kHz on the 48 kHz device they played
  8.8 % fast and 1.5 semitones high. The audio device is now opened with no change allowed (by
  SDL_mixer's version, 2.0.2 and later), so SDL converts for any other device.

## On the MiSTer

The game's data folder is `/media/fat/games/pinedra/cavestory/` unless it is on a USB drive or the
network share, or the player moved it in Pinedra Collection (`settings.sh` finds it). It holds the
freeware's files (`Doukutsu.exe`, `data/`, `Manual/`), or the folder `CaveStory` itself. Pinedra
Collection's Get the game downloads the freeware with Aeon Genesis' English translation
(`cavestoryen.zip`) from the Cave Story Tribute Site, checks its SHA-256 and unpacks it there; a
player's own copy of the freeware can be copied in by hand. The engine plays the 2004 freeware's files,
not those of Cave Story+.

At the first start `run.sh` runs `nxextract` in the data folder. The engine keeps its settings
(`settings.dat`) and saved games (`profile*.dat`) there; its own data stays beside the program, and the
game's files of the same name win.

- **Resolution**: Pinedra Collection offers the sizes of the engine's table that whole pixels fill:
  640 x 480 (the default, 320 x 240 twice over), 960 x 720, 960 x 540 and 1280 x 720. Any other size
  (a CRT's reduced visible area) runs at 640 x 480, which the driver draws reduced into the area.
- **Show FPS**: the engine's frame counter (`NXE_FPS`).
- The game runs at 50 frames a second by its own timer.

## The gamepad

NXEngine-evo has no gamepad mapping on Linux, so the runtime's SDL presses the keys it has for each
function (`PND_PAD_KEYS`).

| Button | Function (key) |
|---|---|
| B | jump (Z) |
| A | fire (X) |
| Y | inventory (Q) |
| X | map (W) |
| L, R | previous, next weapon (A, S) |
| Start | the menu (Escape) |
| Select | Enter |
| D-pad, left stick | move, look up and down, the menus |

MiSTer's button dialog (OSD, Define buttons) asks for these functions by name, "Fire" and "Jump" in place
of A and B (0.1.3: `buttons.txt`, see `ports/README.md`). The buttons are where they were.
