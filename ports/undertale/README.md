# Undertale

Toby Fox's role-playing game of 2015, a GameMaker game that is sold. The player's own data of the Windows or the
Linux version, run on the MiSTer's ARM by gmloader-next with a GameMaker Android runner and drawn by Pinedra GPU's
core with the OpenGL ES 2 profile, through Mesa with the profile's driver. The core and the driver are in
[`es2core`](../es2core/), which the core's titles share. The port follows PortMaster's
(<https://portmaster.games/port/?name=undertale>) and [Cursed Castilla's](../cursedcastilla/).

## Upstream

- gmloader-next, in [`gmloader`](../gmloader/), the folder the GameMaker games share: its commit and its patches are
  described there.
- `runner.apk`: the GameMaker Android runner (`lib/`: `libyoyo.so`) of PortMaster's port of Undertale
  (krishenriksen, Jeod, Ganimoth, curious_idiot), the file `undertale.port` of
  <https://github.com/PortsMaster/PortMaster-New/tree/main/ports/undertale>, at commit `bb31680`, pinned by its
  SHA-256 in `build.sh`. No game's data is in it. The shared runner in `gmloader` (Cursed Castilla's) loads
  Undertale's data and ends before the first picture, so this game has its own.
- The game: <https://undertale.com>, on Steam (<https://store.steampowered.com/app/391540/>) and GOG. Nothing of it
  is in this repository or the package.

## The game's data

The player's own copy, the Windows or the Linux version, from Steam or GOG: `data.win` (the Linux version's
`game.unx`, in its `assets` folder) and the music, the 212 `*.ogg` files beside it. Pinedra Collection takes them out
of the installed game's folder in the install folder (known by `mus_zz_megalovania.ogg` beside them) into the game's
data folder (`/media/fat/games/pinedra/undertale` unless Pinedra Collection moved it). Checked with Steam's Windows
build of depot 391541, manifest 3413030246586915448 (`data.win` 62,921,978 bytes, SHA-256
`b718f8223a5bb31979ffeed10be6140c857b882fc0d0462b89d6287ae38c81c7`).

The first start names the data `game.droid`, unchanged, and packs the music with the runner's library into
`undertale.apk` in the data folder (stored, not compressed; `zip` and `unzip` of MiSTer's Linux): the runner reads
the music from inside its own file alone. The file is put together in `/tmp`, in memory, and written to the card in
one piece (zip straight onto the card, which is mounted with synchronous writes, took 80 seconds); the music files go
when it is whole. Measured on a MiSTer: 32 seconds from the core's load to the game's program at the first start, 15
at a later one. It is done again when the package's runner is newer or `*.ogg` files lie in the data folder again. The game keeps its saves (`undertale.ini`, `file0`) in the same folder.

## Building

```sh
bash ports/gmloader/build.sh work
bash ports/undertale/build.sh work
```

The first builds the shared program (`work/gmloader-mister/`). The second downloads the runner:
`work/undertale-mister/`.

## On the MiSTer

`run.sh` makes `game.droid` and `undertale.apk` if they are not there yet, writes `gmloader.json` into the data folder
and starts gmloader with `GMLOADER_PRESENT=egl`: its picture, 640 x 480, shown by `eglSwapBuffers`, its sound through
Pinedra's SDL (MiSTer's `/dev/MrAudio`), mixed at the sounds' and the music's own 44.1 kHz (`GMLOADER_AL_HZ`; this
runner's OpenAL is inside `libyoyo.so`, and its rate is a variable there, 22,050 Hz as it comes). The runner is told
it runs on Linux (`force_platform`), as in PortMaster's port.

The game's logic takes 30 steps a second, one a picture. The screen paces it: vertical sync on, the driver's frame
rate of 30 and the runner's own wait for the next step off (`GMLOADER_FRAME_SLEEP=0`). Pinedra Collection's page
shows neither row for it, and `run.sh` sets both. Measured on a MiSTer on
the name screen, 1,199 pictures each: 29.99 a second and none longer than two refreshes; with the runner's wait in
place of the frame rate about one in a hundred stayed for three.

On a 15 kHz CRT the game can change its lines as it goes, as consoles did: Pinedra Collection's row **15 kHz lines**
at "240p and 480i" (`crt_switch=1` in `settings/undertale.cfg`, off without it). Walking around, the menus and the
dialogue boxes are a 320 x 240 view doubled, so 240 steady lines show them whole. The battles, the dates, the end's
rooms and the credits are drawn at all 480 lines, and the small letters of the speech bubbles lose half of their rows
at 240, so there the lines are interlaced. `run.sh` hands gmloader these rooms by name (`GMLOADER_480I_ROOMS`, see
[`gmloader`](../gmloader/)). In the 240-line rooms a few effects are finer than that and lose lines: slanted lasers
and webs, falling specks, the edge of a darkness. It needs the size of 640 x 480 and Settings' 15 kHz lines on Auto.
HDMI: with `vsync_adjust` in `MiSTer.ini` MiSTer sets the HDMI mode again at each change, so leave it off there.

The gamepad comes through Pinedra's SDL (`pinedra/lib`) and plays the game's keyboard, as in PortMaster's port
(`GMLOADER_JOY_KEYMAP`), and the game sees no gamepad. The buttons go by their places, as the game's console versions
have them: the left stick or the d-pad moves, the lower button (Pinedra's B) confirms (Z), the right one (A) cancels
(X), the upper or the left one (X, Y) opens the game's menu (C), Start confirms too (Enter), Select is Esc (held, the
game quits). The game's own instruction screen names the keyboard's keys. MiSTer's button dialog (OSD, Define
buttons) asks for these functions by name, "Confirm" and "Cancel" in place of B and A (`buttons.txt`, see
`ports/README.md`).

Without the core, its driver, the runner or the game's data the start ends with a line that says which is missing,
and Pinedra Collection shows it.

## Licences

gmloader-next's licence is in the shared folder. The runner is YoYo Games', as PortMaster distributes it. The game
is Toby Fox's; the player brings it.
