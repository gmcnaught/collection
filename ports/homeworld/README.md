# Homeworld

Relic Entertainment's real-time strategy game of 1999, through
[Gardens of Kadesh](https://gitlab.com/gardens-of-kadesh/gardens-of-kadesh), the HomeworldSDL fork of
Relic's released source, drawing with the Pinedra GPU.

## The game's data

Your own copy of the English game: the classic game in the Homeworld Remastered Collection (GOG,
Steam), or an original CD version patched to 1.05. The port needs three files of it, in the game's data
folder (`/media/fat/games/pinedra/homeworld` unless Pinedra Collection moved it):

| File | What it is |
|---|---|
| `Homeworld.big` | the game's data |
| `HW_Comp.vce` | speech |
| `HW_Music.wxd` | music |
| `Update.big` | the 1.05 patch's data: a CD version's. The Remastered Collection has none and needs none |
| `Movies/` | the cutscenes, `.bik` files (not needed to play): the Remastered Collection's `Movies` folder with 17, the CD's `MOVIES` folder with 19 |

In the Remastered Collection they are in `Homeworld1Classic/Data`. Pinedra Collection's Install game
files takes them from its install folder, loose or in their folders. The engine stops at its start
when the game's data, the speech or the music is missing ("Unable to open file"), so all three are
needed. A CD version's `Homeworld.big` is the game as first released: copy `Update.big`, the 1.05
patch's data, with it. It finds the speech and the music in any case, but opens `Homeworld.big` and `Update.big` by
these spellings alone. The Remastered Collection's file is `homeworld.big`: Install game files puts
it in place as `Homeworld.big`, which matters on a drive that tells the cases apart (ext4).

Tested with the Remastered Collection's classic game from GOG (setup 2.1) and with the Sold Out
reissue's CD, installed on a PC and patched to 1.05. Gardens of Kadesh's documentation lists the CD
files' checksums. Other languages are not tested.

## Playing

- Keyboard and mouse, or the gamepad, or both. The gamepad: left stick the cursor, right stick the
  camera, L2/R2 zoom out/in, A left click (held: a selection box), B right click, X move (M), Y focus
  (F), L1 the sensors manager (Space), R1 Shift held (a move order up and down), the d-pad build, launch,
  research and dock (B, L, R, D), Select the tactical overlay (Caps Lock), Start the menu (Escape), L3
  the mothership (Home), R3 select all visible (E).
- The size follows the shape of Pinedra Collection's: 960 x 540 for 16:9 (848 x 480 if that does not
  fit), 960 x 600 for 16:10, else the largest of the 4:3 sizes 640 x 480, 800 x 600 and 1024 x 768 that
  fits. The 3D view widens with the screen; the menus stay 640 x 480, centred. The game's video menu
  offers all six for one session.
- The game world updates 64 times a second (the engine's default), so ships move smoothly between
  frames. `HW_VANILLA=1` brings back the original's 16 (`/vanilla`, with its gun aiming): about a third
  of the simulation's time, for 800 MHz or the largest battles.
- Settings, saved games and screenshots: `settings/` in the game's data folder.
- The cutscenes: the animatics between the missions play from `Movies/`, through FFmpeg (the package's
  `lib/`). The Sierra and Relic intros at the start are off, as the game ships: `PlayIntros 1` in
  `settings/Homeworld.cfg` (with the game closed: it writes the file when it quits) turns them on. On wide screens a few light scenes run under the subtitles: the picture is
  kept as large as the screen allows.

## Measured

On a DE10-Nano at 1000 MHz, 640 x 480, with the patches: 60 frames a second in a battle of up to 67
ships, the driver's time a frame 13.8 ms over the session. Before the ship-arrays patch the same board
held 49 with 50 to 75 ships. The 800 x 600 and 1024 x 768 sizes slow the first mission's scripted
opening to about 30.

The update rate, at 1000 MHz and 848 x 480 in a skirmish (`HW_PERF_LOG=5`; the slowest tenth of the
5-second intervals, frames over 20 ms per interval, the simulation's milliseconds a second):

| Ships | 16 updates/s (`/vanilla`) | 64 updates/s (default) |
|---|---|---|
| 1 to 49 | 60 fps, under 1, 13 to 14 ms | 60 fps, under 1, 43 to 54 ms |
| 50 to 74 | 60 fps, 1, 21 ms | 55 fps, 11, 79 ms |
| 75 to 99 | 43 fps, 49, 28 ms (to 104 ships) | 58 fps, 8, 86 ms (to 80 ships only) |
| 100 and more | 31 fps, 72, 45 ms | not measured |

Above about 75 ships the drawing limits the frame rate in both; the faster updates add about 1 ms a
frame at 50 to 74 ships. 800 MHz is not measured with them.

## The folder

| File | What it is |
|---|---|
| `build.sh` | the recipe: Gardens of Kadesh at commit `0b843e9a`, the patches, meson and ninja from source, the build in the pinedra-arm container |
| `armhf.ini` | meson's cross file for the MiSTer's ARM and the runtime |
| `homeworld-*.patch` | our changes to Gardens of Kadesh, one concern each (`build.sh` lists them), under its licence |
| `run.sh` | the start script |
| `homeworld-music.c` | the game's music for Pinedra Collection's Music Player: the engine's decoder on the streams of `HW_Music.wxd` (0.1.2). `build.sh` builds it with the engine's sources as `homeworld-music`, beside the game's program |

The package's `lib/` holds FFmpeg 7.1.1's libavcodec, libavformat, libavutil and libswscale, built by
`build.sh` from FFmpeg's source release with only what Bink needs, as shared libraries under the LGPL 2.1
or later, with FFmpeg's licence text and the build's options (`FFMPEG-BUILD.txt`): a player may replace
them with their own build.

## Licence

Gardens of Kadesh is under the Relic End-User License Agreement (non-commercial use), with MIT on top for
contributed code; the patches are under the same terms, and so is `homeworld-music`, which is built with the
engine's decoder. The build copies `COPYING.REULA`, `COPYING.MIT`
and `THIRD_PARTY_NOTICES.md` next to the program.
