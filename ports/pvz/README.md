# Plants vs. Zombies

PopCap's tower defence game of 2009: the player's own copy of its Game of the Year Edition, run on the MiSTer's ARM by
PvZ-Portable and drawn by Pinedra GPU's core with the OpenGL ES 2 profile, through Mesa with the profile's driver. The
core and the driver are in [`es2core`](../es2core/), which the core's titles share.

## Upstream

- [PvZ-Portable](https://github.com/wszqkzqk/PvZ-Portable) 0.2.7, a new implementation of the game's program, LGPL 3,
  over PopCap's published framework (PopCap Games Framework License 1.1), in
  [nullptr97j's fork for PortMaster](https://github.com/nullptr97j/PvZ-PortMaster), commit `0aace1e`. The fork brings
  the gamepad's handling (a free cursor in the menus, one that goes by squares on the lawn), its own Controller
  Settings, and caches for the game's slower searches.
- libopenmpt 0.7.13 (BSD 3-Clause) plays the music, fmt 11.2.0 (MIT) is used by the source.

This product includes portions of the PopCap Games Framework, © 2005-2009 PopCap Games, Inc. All rights reserved.
(http://popcapframework.sourceforge.net/).

## The game's data

`main.pak` of the Game of the Year Edition, in any language. Pinedra Collection knows it by what it holds
(`config/install.c`, `pvz_pak`). The port was made with Steam's (45,453,180 bytes). It is in the game's data folder
(`/media/fat/games/pinedra/pvz` unless Pinedra Collection moved it), and the saves and settings are in `conf/` there.
PvZ-Portable's saves of players, coins and the Zen Garden (`conf/userdata`) have the original game's form.

Steam's release and those in other languages name some of the game's texts otherwise than PvZ-Portable does. The first
start writes a table for them, `properties/pvz-portable.xml`, with the project's own script.

## What is here

- `sdl/`: the part of SDL3 and SDL3_mixer the source uses, over the runtime's SDL2, which knows the MiSTer's screen,
  sound and pads. The mixer decodes a sound when it is first played, on the second CPU, not all of them at the start.
- `pvz-pinedra.patch`: the changes to the fork, below.
- `Makefile`, `build.sh`: the build in the `pinedra-arm` container, with GCC 10, from the sources at their pins.

The patch, by what it is for:

- **GCC 10**: no calendar in `<chrono>`, no `std::bit_cast`.
- **Pictures**: each in one texture of its own size, the small ones together on shared textures. The program cut them
  into squares of powers of two, 64 pixels and less, so one picture took dozens of draws. A picture that changes gets a
  new texture: written into one the GPU still reads, the driver waits for the GPU. Blending is off for pictures without
  transparent pixels, and the shader's check of a part's edges only runs where the part has a neighbour in its texture.
  The draws are indexed, which saves the driver its search for equal corners.
- **The light at a level's end**: the new card has some 80 rays and 18 glows around it, enlarged up to 25 times and added
  up over the whole screen, 107 ms a picture for the GPU. Where such light covers more than one and a half screens it
  is added up in a picture of 160 x 120, and that is added to the screen once (`GfxLayer`). The same pictures drawn both
  ways differ by 5 of 255 at most.
- **The processor**: no measuring of every function (`PVZP_PROFILE` brings it back), the pool's light computed with NEON
  and 33 times a second, letters' widths kept for the common letters.
- **The shop's logo**: the one picture that is not in `main.pak`. The title screen goes without it.
- **A name for the player**: a gamepad has no letters, so "Player" stands in the window for a new one.
- **The end**: the program ends when the level, the player and the settings are saved. Freeing its memory took longer
  than the 3 seconds it has when the core is changed.

## On the MiSTer

**Buttons.** The left stick or the D-pad moves the cursor. B clicks and plants, A takes or puts back the shovel, L and R
choose a seed packet, Y hits with the hammer (Whack a Zombie) and pulls the slot machine's lever, Start opens the menu,
Select pauses. The options have a page for the gamepad (its button has a gamepad on it): the cursor's speed, a smooth
D-pad, and L3 for double speed.

**Picture.** The game is made for 800 x 600 and scaled to the Resolution's size: 640 x 480, 800 x 600 or 960 x 720. At
320 x 240 the smaller texts can't be read, so Pinedra Collection does not offer less than 640 x 480.

**Speed** (640 x 480, processor at its standard clock, Pinedra GPU ES2). 60 pictures a second in play on the pool, in
the storm level and at the last boss's talk, the main thread busy for 4 to 7 ms of each 16.7. The menu 57 to 60, a new
card at a level's end 52 to 61, the lawn of the introduction's film, the heaviest scene for the processor, 58. At
800 x 600 and 960 x 720 the night pool level ran at 56 to 57, measured before the last changes to the drawing. The
game's logic goes by the clock (100 steps a second), whatever the picture's rate.

**Threads.** The game's own thread is on the first CPU, the driver's, the sound's and MiSTer's program on the second. The
USB controller's interrupt is on the first, where it takes a part of the game's time: `run.sh` moves it to the
second, and the daemon puts it back at the next load. `PVZ_USB_IRQ=0` leaves it.

**Start.** 19 seconds to the end of the loading bar, about 30 at the first start.

## Tried, and not

Tried on a MiSTer with an injected gamepad: a new player, the adventure (3-8, 3-10, 4-10, 5-10 to their first minutes),
planting, the shovel, pause, the menu, leaving in a level and continuing it. A virtual mouse, and changing between it and
the gamepad. `main.pak` alone, without the folder `properties` beside it.

By hand: the first level to its end, with a build before the change to the light there.

Not tried: the minigames, the puzzles, the Zen Garden and the shop, a CRT, releases other than Steam's.
