# Cores

How Pinedra Collection handles a game on a core other than its shared one, and what a title on such a
core needs. Read it before adding a title that does not draw through the GL driver, or a core.

## The cores

| Core | Tag | Its file on the card | What draws through it | Titles |
|---|---|---|---|---|
| Pinedra GPU, the GL core | `PNDR` | `pinedra/config/Pinedra Collection.rbf`, and `config/cores/Pinedra Collection 125 MHz.rbf` | Programs through the GL driver, `libGL.so.1` | Every title but the ones below |
| Pinedra GPU with the OpenGL ES 2 profile | `PES2` | `pinedra/es2core/Pinedra ES2.rbf`, and `Pinedra ES2 100 MHz.rbf` beside it | Programs through Mesa with the profile's driver, `pinedra/es2core/lib`: OpenGL ES 2.0 and 1.1, desktop OpenGL 2.1 | Maldita Castilla, Donut Dodo, Cursed Castilla, Undertale |
| Pinedra SPEC VR2 | `PVR2` | `pinedra/vr2core/Pinedra SPEC VR2.rbf` | A game's own program that writes the Dreamcast's and NAOMI's graphics chip's commands. No driver | Crazy Taxi, Giga Wing 2, Zero Gunner 2, KOF Neowave, Virtua Tennis 2, Virtua Fighter 4 FT, Chaos Field, Border Down, Power Stone 2, and Ikaruga and Under Defeat, which have a MiSTer main program of their own |

The GL core is shared: every game on it loads the same file under the game's own name, the shortcut's
`<setname>`, `p_` and the game's name. A title on another core loads that core's file under its own name
the same way.

All three are cores of Pinedra's: built with the same shared parts, which are the control block at
0x31000000, the OSD's lines and the framework. That is what lets one daemon and one set of settings
serve them. A core says which one it is by its tag at 0x10, and how far its shared parts go by its
interface level. The rule is Pinedra GPU's: `doc/CORE.md`, section 6, "Levels". A new core takes a tag
of its own and writes its interface level's word at 0xC0.

## What names a title's core

Three places, and all three are needed:

1. **`ports/launcher/cores.txt`, the fourth field**: the core's file below `/media/fat`, without
   `.rbf`. The daemon loads the title with that file and runs no GPU clock trial on it.

   ```
   p_Crazy Taxi|crazytaxi|run|pinedra/vr2core/Pinedra SPEC VR2
   ```

   The field is a path, not a short name for a core.
2. **`ports/config/config.c`, `CORE_FILES`**: the title's id and the core's file below `pinedra/`.
   Pinedra Collection writes the title's shortcut with that file, and lists the title in MiSTer's menu
   only while the file is there.
3. **`ports/launcher/shared.txt`**: the core's folder and the titles that use it (next section).

## A core's folder

A core other than the shared one has a folder of its own below `/media/fat/pinedra`, shared by its
titles. `ports/vr2core` is the one to copy.

- **It comes with its first title, not before.** `shared.txt` has a line `FOLDER TITLE ...`. The
  release's update_all database tags the folder's files with those titles, so a player who has none of
  them never downloads the core. A file in `pinedra/config` goes to every player.
- **A recipe pins a release.** `ports/FOLDER/build.sh WORKDIR` downloads the core's release from the
  core's own repository by its address and SHA-256 and lays the core file into
  `WORKDIR/FOLDER-mister/`. Nothing is compiled here. `VERSION` is the core's own version.
- **It may hold what the core brings for itself.** The SPEC VR2 core's folder also holds its adjust
  program (below, "A setting that is a core's own"), pinned in the same recipe. The ES2 profile's folder also holds
  its driver, Mesa's libraries, which every title on that core draws through, and its start animation's program.

## What the daemon does at a core load

For the name MiSTer loaded the core under, `pinedrad.sh` finds the line in `cores.txt` and then:

| Step | Which cores |
|---|---|
| Reads the core's interface level: its word at 0xC0, else by its tag | Every core |
| Says hello to the core (0x34) | Every core |
| Writes the analog word (0x48): the picture's position and the flicker filter | Every core |
| Writes the picture's width into the same word (bits 24:20) | The SPEC VR2 core alone |
| Hides the OSD's analog video lines (0x60) and holds Pinedra Collection's values (0x68) | Every core |
| Arms the OSD's Quit to Pinedra Collection | Every core of interface level 17 or more |
| Chooses the 100 or the 125 MHz core file | The shared GL core, and the ES2 profile's |
| Runs the first 125 MHz game as a trial | The shared GL core alone |
| Starts `DIR/SCRIPT.sh`. When it ends: back to Pinedra Collection, or to MiSTer's menu | Every core |
| Shows Pinedra Collection's error screen after a start that failed | Every core. For a game on another core than the shared one, on Pinedra Collection's core, which is loaded for it |

A program ends with status 75 when its core was taken away, and the daemon then starts nothing and
loads nothing. The device layer that the GL driver and the ES2 profile's driver share does this for a
program that draws through either of them. A program without a driver has to notice it itself, as
Crazy Taxi's does.

When MiSTer's menu is loaded, the daemon sets the tag at 0x10 to 0. The memory keeps what a core wrote,
so without this a core that does not come up at its load leaves the tag of an earlier load to read. A
program should still not take the tag alone for a core that runs: a load straight from one of Pinedra's
cores to another does not pass the menu, and the daemon leaves the word alone when it sees the menu's
name later than 0.3 s after it was written.

## Which settings reach which core

Pinedra Collection's settings reach a game by two routes. The daemon writes into the core, which works
for every core. The start script hands variables to a driver (`ports/launcher/settings.sh`), which
works only for a program that draws through that driver.

| Setting | How it travels | GL core | ES2 profile's core | SPEC VR2 core |
|---|---|---|---|---|
| CRT picture left / right, up / down | Daemon, 0x48 | Yes | Yes | Yes |
| CRT flicker filter | Daemon, 0x48 | Yes | Yes | Yes |
| Analog video, 15 kHz lines, 15 kHz refresh, VSync follows, Aspect ratio | Daemon, 0x68 | Yes | Yes | Yes |
| A game's own Analog video row | Daemon, 0x68 | Yes | Yes | Yes |
| Quit to Pinedra Collection in the OSD | Daemon | Yes | Yes | Yes |
| CRT visible area | `PND_SAFE` and a reduced window size, made by the driver | Yes | Yes: its driver puts the window in the middle of a framebuffer | No. The core narrows its own picture: CRT picture width (SPEC VR2) |
| Resolution, 640 x 240 | `pnd_w`, `pnd_h`, `PND_240P` | Yes | `PND_240P` yes. The window's size is the start script's to pass on | No: the game's own 640 x 480 |
| Vertical sync, Frame rate | `PND_VSYNC`, `PND_HZ` | Yes | Yes | No |
| Textures, Mipmaps | `PND_TEX16`, `PND_MIPMAPS` | Yes | No | No |
| Performance overlay | The driver reads `all.cfg`'s `overlay=` | Yes | Yes | A port's own, where it has one: both versions of Crazy Taxi, Giga Wing 2, Zero Gunner 2, KOF Neowave and Virtua Tennis 2 read the setting themselves. Chaos Field and Border Down show none |
| Start animation | The driver plays it. `PND_SPLASH=0` turns it off | Yes | The core's program, `es2core/splash`, which the start script runs before the title's own. Off with the setting | The core's, off with the setting: Crazy Taxi's ports play it themselves, for a port without it the start script runs `vr2core/splash` before the program |
| TV game mode | The driver reads `all.cfg`'s `tv_game=` | Yes | Yes | No |
| Processor clock | The GL driver reads `all.cfg`'s `cpu_mhz=` | Yes | Yes: its driver reads it too | The start script sets it (`crazytaxi/run.sh`) |
| GPU clock | Which core file the shortcut loads | Yes | Yes, without the trial | No. The core has a clock of its own: GPU clock (SPEC VR2) |

Seen on a MiSTer: every row on the GL core. On the SPEC VR2 core the daemon's words taken by the core,
Quit and the width. On the ES2 profile's core Quit, vertical sync on, and the performance overlay as Show FPS
turns it on (`PND_HUD`). The other cells are from the code.

A setting that does not reach a title's core must not look as if it did: see the next section.

## A game's page

`config.c` decides a game's settings rows by its kind (`nset`, `set_at`). A game on the shared core
gets the common rows, Resolution, Vertical sync, Show FPS and Frame rate, then its own. A game on the
SPEC VR2 core gets its Version row where it has two versions, Analog video and the rows its own
program reads (Chaos Field's and Border Down's NAOMI BIOS, Virtua Fighter 4 FT's Detail), nothing else (`vr2_game`), because none of the common rows
reach it. Ikaruga and Under Defeat, on the same core with a main program of their own, have the rows
of `main_rows`.

A title on another core needs such a rule too: the rows its driver honours, and no others. Without one
it is taken for a game on the shared core and shows rows that do nothing.

## A setting that is a core's own

Some settings belong to one core and can only be judged on that core's picture. The SPEC VR2 core's
picture width on a CRT is the first.

- **The value** is one line of `settings/all.cfg` (`vr2_width=`).
- **The daemon delivers it** at every load of that core, and to no other core (`position()`).
- **It is set on the core itself.** The core's folder brings a small program, and `cores.txt` has a line
  for it that is not a game: `p_SPEC VR2 picture|vr2core|adjust|pinedra/vr2core/Pinedra SPEC VR2`.
- **A row in Settings starts it.** The row is there once the core and the program are on the card. A on
  it ends Pinedra Collection as a Launch does. The daemon loads the core with the program, and loads
  Pinedra Collection again when the program ends.

Another core's own setting goes the same way: a key in `all.cfg`, the daemon's write for that core's
tag, a program in the core's folder with its `cores.txt` line, and the row.

A setting that needs no look at the picture is a plain list in Settings. The SPEC VR2 core's clock is
one: **GPU clock (SPEC VR2)**, `vr2_mhz=` in `all.cfg`, 133, 120, 109 or 100 MHz. The core takes its
clock from its option word, bits 67:66, which MiSTer's main program keeps in the title's settings file
(`config/NAME.CFG`) and gives the core at its load. Pinedra Collection writes the choice into those
files of the core's titles with the Display page's bits (`osd_files`), so no word of the daemon's and
nothing in the core is needed. The core's OSD has the same line when the core is loaded by itself. Under
Pinedra Collection's titles it is not shown (from core 0.2.2 on): the daemon's word that hides the analog
video lines takes it out too.

## Adding a title on another core

1. **The core's folder**, if the core has none yet: `ports/FOLDER` with `build.sh` (the pinned release),
   `VERSION` and `README.md`, and its line in `shared.txt`.
2. **The title's folder** as for any title (`README.md`, "A folder"): `build.sh`, `run.sh`, `VERSION`,
   `README.md`. Its build folder is `WORKDIR/TITLE-mister`.
3. **The three names**: the `cores.txt` line with its fourth field, the `CORE_FILES` row, the title in
   the core's `shared.txt` line.
4. **The catalogue**: the `GAMES` row, the description, the install rules and their test, as for any
   title.
5. **The page's rule**: the settings rows the title's driver honours (above, "A game's page").
6. **`run.sh`**: source `settings.sh` for the data folder and the settings. Put the driver's libraries
   first in the library path where the core has a driver of its own. Set the processor clock where the
   driver does not. A program without a driver ends with status 75 when its core was taken away. Any
   other status than 0 brings the error screen with the log's last lines, so the last line a failing
   start prints should say why.
7. **Say what was tried.** Which of the settings above were seen working on a MiSTer with the title,
   and which were not.

## The ES2 profile's core: where it stands

Its titles are Maldita Castilla (`ports/maldita`), the first, Donut Dodo (`ports/donutdodo`), Cursed Castilla
(`ports/cursedcastilla`) and Undertale (`ports/undertale`). The core and its driver are a pinned release in
`ports/es2core`.

- A title on it gets the shared core's common rows (Resolution, Analog video, Vertical sync, Show FPS, Frame rate),
  which its driver honours, but no Textures row (`config.c`, `set_own`). Maldita Castilla and Cursed Castilla have no
  Vertical sync and Frame rate rows either (`paced_game`): their logic takes one step a picture, so both would change
  their speed. Undertale the same, at 30 steps a second: its `run.sh` sets the driver's frame rate to 30.
  Donut Dodo has all five: Godot steps its physics 60 times a second whatever the picture's rate.
- The driver has no start animation. The core's folder has it as a program, `splash`, which a title's start script
  runs before its own (`ports/maldita/run.sh`).
- The runtime's SDL2 makes a program's context through EGL when this core is loaded. Maldita Castilla makes its own
  and takes only the gamepad and the sound from SDL.
