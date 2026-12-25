# MechWarrior 2

Activision's 1995 game, *31st Century Combat*, through [BatMahn's MW2-Port](https://github.com/BatMahn/MW2-Port)
(GPL 2 or later), a C version of the DOS game that also draws the looks of the 3D card editions. Here it draws the
**PowerVR edition's look** on the Pinedra SPEC VR2 core, at 640 x 480 and 60 frames a second.

**State: not ready to release.** The title is in Pinedra Collection's tables, and its package was tried on a MiSTer. Two things
have to come first: a runtime whose SDL opens on this core
([pinedra-gpu #52](https://github.com/catallo/pinedra-gpu/pull/52)), without which the game ends at its start, and a licence
for one file ("Licences"). What has not been tried is at the end.

## The player's files

In the game's data folder, `/media/fat/games/pinedra/mw2/`. Nothing of the game is in this repository or in the build.

| Folder | What |
|---|---|
| `disc/` | the player's image of the DOS CD, a `.cue` with its `.bin` files. The CD's music is played from it. An `.iso` does without the music |
| `3d/pvr/` | the PowerVR edition's `MW2.PRJ` (47,688,466 bytes) and `skygnd.par` (5,456 bytes) |
| `cd/` | made by `prepare.sh`: the DOS CD's files, folders and all (`cd/MECH2/MW2.PRJ`) |
| `install/` | made by `prepare.sh`: the game's folder on the hard disk, `C:\MECH2`. Pilots, settings and saves are written here |
| `music/` | optional: the CD's music as `Track02` to `Track27` (FLAC, MP3 or WAV), used before the image's |
| `mt32/` or `ultrasnd/` | optional: Roland MT-32 ROMs or the Gravis UltraSound files, for the menus' music |

Upstream's repository holds the 3D editions' files in `gamedata/`. They are Activision's: `build.sh` doesn't fetch that
folder, and a sources tarball must not have it either.

Pinedra Collection installs the first two (`ports/config/install.c`) and then runs `prepare.sh`, which has the program take
the CD's files out of the image (`mw2 --import`, upstream's importer). On a MiSTer that took 2 min 42 s. The 830 files were the
same as those copied from the CD by hand. A folder filled by hand works too: `run.sh` runs `prepare.sh` before the game.

The PowerVR files are needed. Without them the engine would draw its DOS look, which this renderer doesn't do right: wrong
colours in the sky and on the polygons, at 19 to 35 frames a second in the three missions tried.

`run.sh` makes the port's settings file, `mw2port.cfg`, in the data folder at the first start.

## The patches

Upstream at commit `d5483b1f`. On the MiSTer's ARM it ran at 9 frames a second in a busy mission (YELLSCN1).

- `01-gl12-fast-path.patch` (`MW2_GL12_FAST`): 36-byte vertices with two texture coordinates where the driver would
  otherwise leave its fast path, the PowerVR fog worked out at the corners where that is within 4 steps of 256 of the
  fog a pixel at a time, indexed polygons, NEON for culling and lighting, parts of units out of view not built.
  Polygons that face away are skipped, as the original 3D engine does.
- `02-simulation-bounds.patch`: the bounds of moving parts made once a pose, the corners that a shot is tested against turned
  once an object and not once a polygon, cheaper rounding and name tests.
- `03-render-thread.patch` (`MW2_RB_THREAD`): the renderer and the driver on a thread of their own on the second core,
  at most one frame behind. It sets `PND_THREAD=0` unless that is set. `MW2_RB_THREAD=0` turns it off.
- `04-game-loop-mixer.patch`: a NEON mixer at the core's 48 kHz, test switches read once, cheaper scans of the world.
- `05-one-program-at-a-time.patch` (`MW2_ONE_DEVICE`): upstream's menus start a mission as a second program and stay open
  behind it. On Pinedra the last program that opens the core has it: the menus were ended after the first mission, and
  their silence was mixed into its sound. Now they close the screen and the sound for a mission and open them again. When
  the core is taken away in a mission, both end with status 75.
- `06-powervr2.patch`: a second renderer, for the SPEC VR2 core (below). In the menus a request to end the program stands
  until it has ended. Upstream's movies take it as the key that skips them.
- `07-import-command.patch`: `mw2 --import IMAGE FOLDER`, upstream's import of a CD image without its window.

The simulation's state is the same as the unpatched build's in the five cases compared. The pictures differ in 3 to 24
pixels by more than 4 of 255, and in 179 in the view from outside, where the lit backs of flying debris no longer show.

## The OpenGL build's speed

`MW2_GPU=gl12 ./build.sh WORKDIR mw2` builds the game for the Pinedra core and its OpenGL driver, as it was first ported.
MiSTer at 800 MHz, Pinedra's core 1.6.3 at 100 MHz, driver 0.5.83, 640 x 480, vertical sync on, 8 s of the autopilot
walking and firing, simulation steps of 1/60 s:

| Mission | Mean | Frames on time | Longest frame |
|---|---|---|---|
| CYANSCN1 | 60.0 fps | 99.8 % | 30 ms |
| GREESCN1 | 59.2 fps | 99.8 % | 26 ms |
| YELLSCN1 | 60.0 fps | 100 % | 18 ms |
| SILVSCN1 | 59.6 fps | 99.8 % | 68 ms, once |

There is little to spare: without vertical sync a frame takes about 16 ms on average in the first two.

These are of a development build (`MW2_DEV=1`). The release build, played from the menus with a virtual keyboard (two starts
of a Trial of Grievance, walking and a few shots, little fighting, driver 0.5.81), had 99.4 % and 98.7 % of its frames on time,
the longest 71 and 77 ms.

**The compiler profile.** GCC arranges the program by counts of what ran on a MiSTer in three missions (YELLSCN1, GREESCN1,
SILVSCN1). With an earlier state of the patches that took about 10 % off a frame, in CYANSCN1 too. Its 36 `.gcda` files
are binaries, so `build.sh` downloads them from a
[release](https://github.com/gmcnaught/collection/releases/tag/mw2-profile-1) and checks the SHA-256.
`MW2_PROFILE=none` builds without them. After larger changes to the patches it is worth making again:

    MW2_DEV=1 MW2_PROFILE=generate ./build.sh WORKDIR mw2   # run missions with it: it writes /tmp/mw2prof
    MW2_PROFILE=DIR ./build.sh WORKDIR mw2                  # DIR: a copy of that folder, to try it

## The PowerVR2 renderer

`./build.sh WORKDIR mw2` builds the game for the [SPEC VR2 core](https://github.com/pinedra-collection/pinedra-gpu-spec-vr2),
which takes the native commands of the Dreamcast's and NAOMI's graphics chip. `src/rb_vr2.c` takes `rb_gl12.c`'s place and
writes tile accelerator parameters, twiddled 16-bit textures, the chip's fog table and its registers straight into the
core's memory. There is no OpenGL in that build.

**It needs a newer runtime:** the SDL 2 of Pinedra's runtime (0.5.84 at the time of writing) opens on the GL core and the ES2 core alone. The change is
[pinedra-gpu #52](https://github.com/catallo/pinedra-gpu/pull/52); until a runtime has it, the game ends at its start.

**When the core goes away** the program ends with 75, the daemon's code for that. When the core is there and has had a frame
for 3 s, it ends with 6 and a last line for the player, as the core's own ports do. A development build shows that end with
`MW2_VR2_STOP_TEST=N`: the core is taken as stopped after N frames.

**The menus.** SDL's 2D renderer has no backend for the core. Its software renderer draws the menus into a 640 x 480 picture in
memory, which goes to the core as a 16-bit texture on one rectangle. The art has 6 bits a colour: green keeps them, red and
blue show the sixth as a fine pattern. A still screen differed from the OpenGL build's by at most 10 of 255. The title screen
runs at about 58 pictures a second. The window is there for the keys and the mouse only. MiSTer's screenshots don't work
on this core: Pinedra's script for them knows the GL core alone.

- On the core (0.2.2, 133 MHz), five frames read back were the same as the core's software model draws, pixel for pixel.
- Against the OpenGL build's picture of the same frame, nine scenes differed by 0.4 to 1.1 of 255 on average, and in at
  most 0.13 % of the pixels by more than 32: 16-bit textures, and edges.
- Speed, both development builds with the compiler profile, sound off, 8 s of the autopilot firing, 1/60 s steps:

| Mission | OpenGL core, no vertical sync | SPEC VR2 core, no vertical sync | SPEC VR2 core, vertical sync |
|---|---|---|---|
| CYANSCN1 | 77.9 fps | 107.9 fps | 59.9 fps, 99.6 % on time |
| GREESCN1 | 80.9 fps | 113.0 fps | 59.9 fps, 99.8 % |
| YELLSCN1 | 83.5 fps | 116.1 fps | 59.9 fps, 99.8 % |
| SILVSCN1 | 72.4 fps | 105.6 fps | 59.7 fps, 99.6 % |

With the sound on (weapons and steps, not listened to) the SPEC VR2 build ran at 104 to 114 fps without vertical sync, and
with it at 59.7 to 59.9 fps, 99.6 to 100 % of the frames on time.

Longer runs with the sound on, 30 s of a fight against three 'Mechs in JACKSCN1: 59.3 fps, 99.1 % of the frames on time, 16
late ones, the longest 41 ms. 40 s in YELLSCN1: 60.0 fps, 100 %.

CPU time a frame, all threads, vertical sync on:

| Mission | OpenGL core, sound off | SPEC VR2 core, sound off | SPEC VR2 core, sound on |
|---|---|---|---|
| YELLSCN1 | 13.4 ms | 8.9 ms | 9.7 ms |
| SILVSCN1 | 17.1 ms | 12.5 ms | 13.7 ms |

The core doesn't draw into textures. In the PowerVR look at 640 x 480 that leaves out one thing: the shrinking and growing
view of the "dorcs" cheat (the programmers' page). The damaged satellite map needs it too, but only the DOS look has that.
The picture is 640 x 480. There is no statistics overlay.

## Checks

`tests/run.sh` compiles two functions out of the patches and checks them on any computer: the bound of the fog at the
corners, and the CD music's change from 44.1 to 48 kHz.

## Tried, not tried, not done

- Tried on a MiSTer (core 1.6.3 at 100 MHz, driver 0.5.81), with a virtual keyboard and mouse: `run.sh` and the release build, the
  start animation on and off, skipping the intro, the main menu, Trials of Grievance, a mission from there, leaving it with
  Ctrl+Q, a second one, and the core taken away in a mission.
- The SPEC VR2 build (core 0.2.2, an SDL with the change above), with a virtual keyboard and mouse: the intro, the title, a
  new pilot's name typed and saved, the menu over the screens, Trials of Grievance, a mission from there, leaving it with
  Ctrl+Q, a second one, and the core taken away in the menus and in a mission (status 75, nothing left running).
- The same build in the campaign: Clan Wolf's hall, the ready room, briefing, situation, a mission and its debriefing, the Mech
  Lab, the star's configuration, the training menu with a mission from it, and the archive.
- The release package with a data folder made by `prepare.sh`: the core's start animation, a mission and back, the CD's music
  read from the image during it, the processor's clock set for the game and put back, a start with each of the files missing.
- The release package played by hand for about 20 minutes with a keyboard and a mouse: sound by ear, Clan Jade Falcon's hall
  and its history texts, 480p and 640x480, and MiSTer's menu core loaded while the game ran (status 75, nothing left running).
- Not tried: the install in Pinedra Collection's window and a start by its daemon, a controller, changes to a 'Mech in the
  Mech Lab, Quit to Pinedra Collection from the OSD itself, an image with a file a track.

## Licences

MW2-Port and the patches: GPL 2 or later. The SPEC VR2 build also has that core's `dev.c`, whose repository names no
licence; the same file's other copy, in pinedra-gpu's driver, is under the LGPL 3. To be settled before that build is given out. In it: mt32emu (LGPL 2.1 or later), miniaudio and stb_truetype (public
domain or MIT), Liberation Sans Bold (SIL Open Font License 1.1). `THIRD_PARTY.md` in the build lists them.
