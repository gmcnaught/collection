# Pinedra Collection

Pinedra Collection is the launcher that runs on the Pinedra core: a grid of the games, their installs
and settings, the system's settings, a music player, over a 3D scene in the logo's linework. It is C99
with SDL2 and OpenGL 1.x, drawn by the Pinedra GPU like the games, at 640 x 480 by default (a 15 kHz
CRT shows it whole) or at 1280 x 720 on HDMI.

## What it does

- **Games.** The games' pictures in a grid, each made from the game's own files on the card (a title
  screen, a menu background, a logo); nothing of a game comes with Pinedra. A game whose own files give
  no picture shows its title screen from libretro-thumbnails, downloaded once while Check for updates is
  On (`art_thumb`). For MDK and Dark Forces that title screen goes first (0.49.1, `art_thumb_first`):
  their own files give a credits screen and a loading screen, which show until the title screen is
  there, and on a MiSTer that cannot download it. A game that cannot start yet
  shows its state (NO DATA, DEMO, INSTALL, NEEDS GAME, MISSING). A game's page has Launch (or Install
  game files, Get the demo, Get the game), its settings, a description, its data, size and drive.
- **Install game files** from the player's own copy, put into `/media/fat/pinedra/install/` in any
  layout: a folder copied from a GOG or Steam installation, the game's folders alone, a CD's files, a
  GOG setup file (listed and unpacked with innoextract), a `.7z` archive (7-Zip's `7zr`), a CD image
  (its audio tracks encoded to Ogg Vorbis by `cdrip`). Rules per game find the files by name and place;
  they are moved (a rename on the same drive), never written over a file that is there.
  A GOG setup file that holds the game's files once per language (MDK's texts come in six) gets a
  Language row in the install window: English until Left or Right picks another.
- **Themes.** Settings, Themes lists them, each with a small picture in its own colours and a few words:
  going up and down the list takes one at once. A theme is an accent colour (the line at the top, the focus,
  the main button), a background, a colour for the value boxes, and a scene behind the pages (`ui.c`,
  `UI_THEMES`). Pinedra is the look as it always was, with the polyhedra over the moving grid. Christmas has
  four candles, one more burning each Sunday of Advent, and a snow of polygons, some of it falling in front
  of the pages. A season's theme comes by itself (`season.c`): Christmas at the first start on or after the
  first Sunday of Advent, once, and a theme that no list shows at the turn of the year. A theme the player
  picks then stays, and after the season the theme from before is back (`settings/season`). A MiSTer
  without the date has no seasons. `PND_DATE=YYYY-MM-DD` (or `YYYY-MM-DDTHH:MM`) pretends a date and
  `PND_THEME=ID` takes a theme whatever the setting says, both for a look and for tests.
- **Free downloads.** Get the demo and Get the game download shareware and freeware from their original
  hosts and check each file's SHA-256 (the shareware episodes of Quake, Doom, Heretic and Duke Nukem 3D,
  the Quake III Arena demo, Cave Story, GLExcess's textures and soundtrack). Ports by others are
  downloaded from their authors' releases at the pinned version and installed by the author's own setup.
- **The ports' new releases.** At its start Collection asks GitHub's API for the latest release of
  each port it installs from its author's release, gibletto's two and kimchiman52's three
  (`ghrel.h`, a tag may start with a "v", which it reads without; in the background, a call each, only with a certificate list:
  update_all's, else the one Pinedra ships, `pinedra/cacert.pem`). Without an answer (a MiSTer just
  switched on may have no network or no clock yet) it asks again every minute until GitHub answers, then
  every 15 minutes while it runs; the launch log says why a question failed. The repository's address
  comes from Pinedra's folder for the port (`pinedra/DIR/source.txt`). A port set up by his own setup on
  a card without that folder (an offline install keeps a game's files in its package until Collection
  installs the game) gets the folder first (`pinedra_engine.py install DIR`, from that package or
  update_all's database); a port not set up is asked about once its folder is there. Settings, General,
  Check for updates Off asks GitHub nothing and shows no UPDATE (`settings/config.cfg`'s `update_check=0`);
  turned On again, it asks at once. A newer one than the version installed puts UPDATE on the game's picture and an
  Update button between Launch and Settings, which downloads it, checks it against the SHA-256 GitHub
  names for it and installs it with his own setup, without a new Pinedra release. A popup then says
  so, with Launch and Release Notes (his notes for that version from GitHub, in What's new's sheet).
  Launch on the page stays as it was, for a player who keeps a netplay partner's version. An install, and the update a newer pinned
  version brings, take the latest release too when it is newer than the pinned one. That update (the
  page's first button, "Update to X", when the version set up is older than the pinned one) ends with
  the same popup, not with the game started.
- **Engines with their games.** A game's engine is installed when its data is, from the offline
  package or update_all's database (`pinedra_engine.py`, `ports/launcher`).
- **Pinedra's own update (0.53.0).** update_all updates Pinedra, and a player who does not run it never learns
  that a release is out. At its start, unless Check for updates is Off, Pinedra Collection asks update_all's
  database (`su_check_thread`, `pinedra_engine.py check`: the database, the release's `VERSIONS` and its
  changelog, nothing written; five tries a minute apart where the network is not up yet). A release newer than
  the installed one, by its name, gets a notice with the top of its changelog, **Update now** and **Later**
  (`su_notice`): once for a release (`settings/update_seen`), after What's new and the clocks' questions, and
  not in its first 0.7 s for a button that was meant for the page under it. From then on a mark stands at the
  Settings tab (`su_badge`) and Settings has a category **Update**, the last one, with the same button
  (`su_panel`). In both, the changelog's lines scroll where they do not all fit (Up and Down, a bar at the
  right as What's new has it: `su_items_view`), which at 640x480 is nearly always. The update is
  `pinedra_engine.py update` in a window of its own (`su_window`): the install
  window's ring, the steps Check, Download, Install and Restart in a line, B cancels until the files are put in
  place. The engine takes the files update_all would bring to this card (the drop-in's filter, a file the
  player keeps left alone), compares them with the card's, downloads those that differ beside the old ones and
  puts them in place only when all are there, `VERSIONS` last: an update cut short changed nothing or is taken
  up by the next. Then Pinedra Collection leaves and has the daemon load its core again
  (`/tmp/pinedra_next`: `mgl ROOT/config/Pinedra Collection.rbf`), which starts the new program on the new core
  and driver, and a new daemon takes over at that load. What's new opens there as after any update. The engine
  ends with nothing changed when Pinedra Collection's core is taken away, and the daemon waits for its last
  step before it starts a program (`update_wait`). Files the new release no longer has stay until the next
  update_all, which finds the others as its database has them, whatever its own record says, and downloads
  none of them again (MiSTer's Downloader hashes a file whose recorded hash differs: "No changes"). It counts
  them as installed, though, so it restarts the MiSTer once at its end when the release brought a new daemon,
  whose entry carries the database's reboot mark. **An offline install** has no entry of update_all's for
  Pinedra, which is where the database's address is read from. There the check asks Pinedra's public database
  (the engine's `noentry`, `PUBLIC_DB`), and the notice and the category say that Update now also adds Pinedra
  to update_all: the update is `pinedra_engine.py update --entry DIR ...` with the games whose files are there
  (`filter_dirs`), and once its files are in place it writes the entry, `downloader_pinedra_gpu.ini` in the
  card's top folder with the filter line. The card is one like any other from then on: the next releases come
  from the entry's database, a game installed later too (the kept package is the old release's, `from_package`),
  and update_all, where the player runs it, updates Pinedra as well. Nothing is written when the update fails
  or is stopped, and Later leaves the card as it is. A MiSTer that is not online gets no answer and no notice.
  Host test:
  `tests/self_update.sh`. Pictures: the demo's tokens `update` (the notice, once the check has an answer) and
  `updating1`, `updating2`, `updating3`, `updatingf` (the window at a step, and after a failure).
- **A title's own button names (0.54.0).** MiSTer's button dialog names the buttons after the core, A, B, X
  and Y for every game. A title with a file `buttons.txt` in its folder (`ports/README.md`, "The buttons'
  names") gets an entry of the arcade kind in the menu folder, `Name.mra` in place of `Name.mgl`: MiSTer's
  main program takes the dialog's names from such an entry (`padnames.c`: `pad_parse`, `pad_mra`). The
  entry starts the game as the shortcut does, by its set name, and Launch loads it too. Main looks for the
  entry's core in a folder `cores` beside the entry, so `cores_sync` keeps a copy of the core file the
  entry names there (the shared core, the 125 MHz one, a title's own core) and takes away the copies no
  entry needs. A new core file is copied at Collection's next start or the MiSTer's. Not for a port with
  its own MiSTer main, and not while the menu folder is inside another of the menu's folders, where main
  would look for the core in that other folder. Such an entry also makes main read `MiSTer.ini`'s section
  `[arcade]` for the title. For a player who has that section, Collection works out the lines that give
  each title back the settings it has without it, as main reads the file (`ini_block`: sections by the
  core's own name and the set name, `+` lines, the last value counts). It asks once whether it may add them
  at the end of `MiSTer.ini`, between two comment lines that mark them as its own. After a yes it keeps its
  lines up to date by itself and takes them out when no title needs them. After "Not now" it does not ask
  again, and Settings, General has a row, Arcade settings, that opens the question. The file as it was
  before Collection's last change is kept as `settings/MiSTer.ini.before`. Only `MiSTer.ini` is handled,
  not the alternative ini files, and the few settings that are lists in main cannot be taken back.
- **A title's own lines in MiSTer's OSD (0.55.0).** A title with a file `osd.txt` in its folder
  (`ports/README.md`, "A title's own lines in the OSD") gets options, actions and pages of its own in the
  OSD, under Quit to Pinedra Collection. This is the daemon's work, not the program's: right before a
  title's start script, `pinedrad.sh` (`osd_lines`) has `pinedra_osd.py`, the Pinedra SDK's tool beside
  it, write the menu's text into the core and gives the start script the player's choices as
  `PND_OSD_<NAME>`. The lines need a core of interface level 22 (Pinedra GPU's core 1.7.0). On an older
  core, or with a mistake in the file, the title starts with every option at its first choice, and the
  daemon's log says why. Host test: `tests/osd_lines.sh`.
- **A game's new program, in the background (0.49.0).** A title whose program is its own repository's
  release (`pinedra/DIR/source.txt`'s `unpack` lines) gets a new pin's programs while Pinedra Collection runs,
  by itself, one game after the other (`bgu_next`, `pinedra_engine.py pinned DIR`). A line at the footer's right
  end says which game and how far. The pages work as ever and every other game starts. The game itself waits:
  its picture says UPDATING and its button does nothing until its programs are there. Leaving Pinedra Collection
  (a game's start, a setting's own core, Quit) ends the fetch first, so nothing is downloaded or written to the
  card under a game: the engine gets SIGTERM, drops a download, finishes a package it is unpacking, and the rest
  comes at the next start. Check for updates Off fetches nothing: the games start with the programs they have,
  and such a game's page says that a newer version waits. A fetch that fails says so in the line and on the
  game's page, and its reason goes to the log (`update of DIR: ...`). Until 0.49.0 this was a window over
  everything, once for each game.
- **Per-game settings**, saved at once into `settings/GAME.cfg`: Resolution (480 x 360 to 1920 x 1080,
  and 640 x 240 for a 15 kHz CRT), Vertical sync, Show FPS, Frame rate (fixed HDMI rates from 25 to
  100), Textures (32 bit, Smart 16 bit, 16 bit), Mipmaps, Analog video, and where a game has them Auto
  download, Selected Add-on and Version. The shooters have Invert look (`invert_look=`, the gamepad's right
  stick looking up and down, never the mouse), which settings.sh hands their run.sh as `pnd_invert_set`:
  Quake's `joy_invert`, Quake II's negative `joy_pitchspeed`, Quake III's two right-stick binds swapped, Duke
  Nukem 3D's negative `JoystickAnalogScale3`, Doom's and Hexen's negative look rate for the runtime's
  right-stick mouse. Off undoes it only where Pinedra had inverted it (`settings/GAME.invert`). Game files shows where the data folder is, with Move and
  Delete. The resolution goes into the game's own configuration file once it has one (`gamecfg.c`).
- **Settings** in categories. General: Size warning, Menu folder, Processor clock (tested before it is
  kept), GPU clock (the games' shortcuts load `config/cores/Pinedra Collection 125 MHz.rbf` or, at 100 MHz,
  `config/Pinedra Collection.rbf`, which Collection itself always loads: `all.cfg`'s `gpu_mhz=`; the daemon's
  trial of the first game at 125 MHz, `settings/gpu125.trial`, `.ok`, `.froze`, and the notices about it), with the Pinedra SPEC VR2 core on the card that core's own clock (GPU clock (SPEC VR2), `all.cfg`'s `vr2_mhz=`, written into its titles' settings files `config/NAME.CFG` as the option word's bits 67:66), Performance overlay, Start animation, Check for updates (gibletto's releases on GitHub). Display: Collection's own screen, the analog video
  settings (Analog video, 15 kHz lines, 15 kHz refresh, VSync follows), Full screen, TV game mode (the
  TV's low-latency mode asked for over HDMI, `all.cfg`'s `tv_game=`, which the driver reads for every
  program), the CRT's visible area, picture position and flicker filter, and with the Pinedra SPEC VR2 core on the card that core's picture width on a CRT (`all.cfg`'s `vr2_width=`): a setting of a core's own, which is not chosen from a list but made on that core, so A ends Collection and has the daemon load the core with its adjust program (`cores.txt`'s line `vr2core adjust`), which ends back in Collection. Storage: Default games folder. Music Player.
  CPU Activity: Other programs (every other program at the lowest priority while one of Pinedra's games
  runs, `pinedra_idle.py`, `all.cfg`'s `bg_idle=`), and a switch for each of the other projects' daemons
  that `pinedrad.sh` holds while one of Pinedra's games runs (the hybrid ports' launcher, Zaparoo, MisterZine, MiSTer Frontier, Remote: `all.cfg`'s
  `hold_hybrid=`, `pause_zaparoo=`, `hold_misterzine=`, `hold_frontier=`, `hold_remote=`, 0 keeps it running, Zaparoo's
  default. `hold_zaparoo=`, its key while the switch did nothing, is dropped).
- **A screen on its side** (0.47.0). Settings, Display, Screen orientation: Auto, Normal, CW, CCW (`all.cfg`'s
  `turn=`: `auto`, `0`, `cw`, `ccw`). CW and CCW say how the screen is turned as its viewer sees it, the words
  MiSTer's arcade cores use for a cabinet's monitor. Auto, the default, reads `osd_rotate` from `MiSTer.ini`, the
  setting that turns MiSTer's own menu: 1 is CW, 2 is CCW. Collection then draws itself turned the other way in
  the same signal (`ui.h`'s `ui_turn`, the turn on the projection in `ui_begin` and in the scene's camera, clip
  boxes through `ui_scissor`), in a space 600 units wide, so every resolution works as before. `turn.h` has the
  parts without drawing and `tests/turntest.c` checks them against the drawing's transform. The layout for the
  narrow screen is `config.c`'s `tate`: the pages' names in a line under the title, a game's page with the
  picture and the name on top, the buttons and then the description across the screen, the settings'
  categories in a line (left and right choose, down or A goes into the rows), dialogs as wide as the screen
  allows. The themes' scenes draw what they spread over the width closer to the middle (`scene.c`, `narrow`),
  so the four candles and the snow stay in sight. The CRT picture's two position rows change names there and
  their values say the way as seen (`pos_options`): the signal's left is the top of a screen turned clockwise.
  Not turned: the games and the music player's visualizer. The OSD is turned by the core, not by Collection:
  MiSTer's main program hands `osd_rotate` over with the OSD's show command, and Pinedra GPU's core takes it
  from 1.7.0 on (its `doc/FRAMEWORK_INTERFACE.md`, section 31). The Pinedra ES2 and Pinedra SPEC VR2 cores
  as released do not take it yet.
- **Background check** (`bgcheck.c`). A thread reads `/proc` every 2 seconds and keeps the last 30
  seconds: each other program's time on a processor core (its threads' `schedstat`, and the programs it
  started and waited for, `cutime` and `cstime`, so a shell loop's short programs count as its own) and
  how often a second it got a core. Not counted: Collection and what it starts, MiSTer's main program,
  the kernel's threads. A script run as `bash FILE` is named by its file. CPU Activity's button Processes
  shows the busiest as top does, with what happens to each in games (Paused, Lowest priority or Normal,
  from CPU Activity's settings), and `/tmp/pinedra_background.txt` (written after each sample) goes
  into the bug report.
- **Music player.** The installed games' own music from their files: folders of Ogg Vorbis, MP3 or WAV,
  the music in Quake III's `.pk3` archives, the Doom engine's MUS and MIDI lumps (MUS turned into MIDI),
  Duke Nukem 3D's MIDI files, Heretic's and Hexen's music through their OPL player (`ports/hexen`). MIDI
  plays through the runtime's SDL2_mixer and Timidity with the instruments in
  `/media/fat/pinedra/timidity/`. Formats of single games are read in `music.c` too (0.50.0): the CRI ADX songs of
  a Dreamcast disc and of its AFS archives (Crazy Taxi, Chaos Field), the ADX files among a disc's unpacked files
  (0.52.0: Border Down's `data/romfs`, an arcade disc's, which `gd_files` opens as `gd_open` opens a Dreamcast
  disc's by its `1ST_READ.BIN`; Power Stone 2's `data`, where the titles' table leaves the voices and sounds out),
  the Ogg Vorbis songs inside
  GameMaker's `game.droid` (Maldita Castilla, Bar Hop), Touhou 7's `thbgm.dat` with its loop points from
  `th07.dat`, and Cave Story's Organya songs, which `organya.h` plays with the game's wave table and
  drums as its engine does. Ikaruga's, Under Defeat's, Tyrian's and Homeworld's pieces are played by a
  program of their ports. The Visualizer button opens projectM (`ports/projectm`).
- **A Godot game's music** (0.56.0: Donut Dodo, Cash Cow DX). The game's `.pck` holds no `.ogg` file but what the
  engine's import made of each, and `godotpck.h` reads both forms. Godot 3 keeps the file whole inside a resource:
  the track is that range of the `.pck`. Godot 4 keeps only the Vorbis packets, page by page, with each page's
  position: `gdp_ogg` puts them back into Ogg pages with their checksums when a track is opened, and the mixer
  plays the result as any Ogg file. The titles' tables name the levels' music by the soundtracks' titles and leave
  the jingles and sounds out. Donut Dodo's levels start with a few seconds of their own before the piece the game
  repeats: the list has the piece (`tests/godottest.c`).
- **One `naomi.zip` for every game that takes it** (0.52.0). The install moved the NAOMI's BIOS set into the first
  game installed with it, and the next one found none: Chaos Field or Border Down first, and Crazy Taxi's arcade
  version had nothing to install. A rule can now say that its file is shared (`RC` in `install.c`, `inst_file`'s
  `keep`): the file is copied and the install folder's stays. Crazy Taxi's, Chaos Field's and Border Down's
  `naomi.zip` rules say so (`tests/crazytaxi_install.sh`).
- **Homeworld's music** (0.51.0). The game's `HW_Music.wxd` holds its music in a format of the engine's own, so
  its port's `homeworld-music` plays it (`ports/homeworld/homeworld-music.c`: the engine's decoder, built with the
  engine's sources, Homeworld 0.1.2), as Tyrian's `tyrian-music` plays Tyrian's: its list by `-l`, a piece as
  16-bit stereo on its output. The pieces' tag is WXD.
- **The tracks' titles** (0.50.0). Where a game's files say only a number, a map or a short file name, the list
  shows the title the piece has on the game's soundtrack or in its composer's own list: `music.c`'s
  titles' tables, one a game, by the track's own name (a file's, a WAD's lump, an archive's entry). A
  piece without a title keeps what its file says. Each table's comment says where its titles come from.
- **Data folders.** Each game's own files and everything it writes (configuration, saves, screenshots)
  live in `games/pinedra/<dir>/` on the SD card, a USB drive or the network share (`/media/fat/cifs`);
  the package's files (engine, scripts) stay in `/media/fat/pinedra/<dir>/`. Default games folder says
  where new installs go; Move takes one game's folder elsewhere. A game whose files the update to
  data folders left in Pinedra's folder (they are renamed on their own drive only, so with the games
  folder on a USB drive they stayed) moves its own files from there, the package's staying.
- **MiSTer's menu.** A folder "_Pinedra Collection" (shown as "Pinedra Collection", "_Pinedra GPU" before 0.32.0, renamed at its first start; at the menu's top, or inside one of the menu's own folders:
  General, Menu folder) with Collection's shortcut and one `.mgl` shortcut per game whose data is there.
  Every game runs on Collection's core, loaded under the game's own core name (the shortcut's
  `<setname>`: `p_` and the game's name; gibletto's ports keep his names), so MiSTer keeps its per-core
  settings apart. The games' shortcuts name it without `same_dir="1"`, so MiSTer also sends the game's
  name over HDMI (the SPD InfoFrame, also with Direct Video, by which a RetroTINK 4K picks a profile per
  game, up to 14 characters of it there) and puts its screenshots in a folder of that name. gibletto's and
  hust's ports too: their main programs find the game in their own folders.
- **The OSD.** For Collection and its games the core's analog video lines are Collection's settings
  (Settings, Display), held in the core at every load; a game's OSD offers Quit to Pinedra Collection.
- **Guide, What's new, System, About.** The player's guide and the changelog as the package installs
  them (`pinedra/README.md`, `pinedra/CHANGELOG.txt`); What's new opens by itself after an update. System
  shows the versions, the free space, the CPU and its clock, the uptime (read again every two seconds
  while the page shows), and saves a bug report (`bugreport.sh`).

Controls: the arrows or the d-pad move, Enter or A chooses, Escape or B goes back, Page Up/Down, Q/E or
the shoulder buttons change the page, P or Start plays the chosen game, F or Y switches the grid between
all games and the installed ones.

## Source files

| File | What |
|---|---|
| `config.c` | The program: the games, their settings, the pages, input, the menu's shortcuts, the OSD settings, the error screen |
| `ui.c`, `ui.h` | The drawing: one vertex batch for shapes and text, DejaVu Sans rasterised at the window's pixel size by stb_truetype |
| `scene.c`, `scene.h` | The 3D scene behind the menus, by the theme: a grid floor, wireframe polyhedra in yellow and white lines and dust; candles and a snow of polygons; fireworks |
| `season.c`, `season.h` | The dates that bring a theme by themselves: Advent's Sundays, the year's last day, the new year's first hour |
| `install.c`, `install.h` | Install game files: the rules per game, GOG setup files, 7z archives, CD images, the downloads, the moving and unpacking in a thread of its own |
| `art.c`, `art.h` | The games' pictures from their own files: Quake's PAK, Doom's WAD, Build's GRP, Relic's BIG (stored entries), ZIP; PCX, LMP, Doom patches, Build ART tiles, JPEG, PNG, TGA, BMP (stb_image); kept as JPEG |
| `gamecfg.c`, `gamecfg.h` | A game's window size in the game's own configuration file, as each engine writes it |
| `music.c`, `music.h` | The music player: where each game keeps its music, MUS as MIDI, playing through SDL2_mixer (opened with `dlopen`) |
| `godotpck.h` | The Ogg Vorbis pieces inside a Godot game's `.pck` for the music player: Godot 3's files, Godot 4's packets as an Ogg file again |
| `addons.c`, `addons.h` | The add-ons of the Doom-engine games: which WADs, folders and DeHackEd patches in `addons/` fit which game, read from the WAD's directory |
| `storage.c`, `storage.h` | The MiSTer's drives: the SD card, USB drives `/media/usb0` to `usb7`, the network share; names and free space |
| `gdrom.c`, `gdrom.h` | A Dreamcast GD-ROM's files from a `.cue`, `.gdi` or `.iso` image or a copied disc, read-only (for gibletto's ports) |
| `clock.c`, `clock.h` | The processor clock's test: two workers whose results must match the board's own clock's |
| `padnames.c`, `padnames.h` | A title's own button names: its `buttons.txt`, the menu entry made from it, and the lines for `MiSTer.ini` that keep its section `[arcade]` from such a title |
| `cdrip.c` | `cdrip [-j JOBS] CUE OUTDIR [QUALITY]`: a CD image's audio tracks as Ogg Vorbis files |
| `res.h`, `hz.h` | The Resolution menu's places and which Frame rate options a TV is offered |
| `ghrel.h` | GitHub's answer for a latest release: its tag, its notes, and of one file the SHA-256, size and address |
| `build.sh`, `run.sh`, `VERSION` | The build, the start on the MiSTer, Collection's own version (SemVer) |
| `tests/` | The host tests |

## The per-title tables

Each title has entries in tables across the sources: `config.c` (`GAMES`: id, name, folders, start
script, engine, data files; the core names, descriptions and settings defaults), `install.c` (the
install rules, the downloads, the CD music, the sizes), `art.c` (the picture recipes), `gamecfg.c`
(the configuration file and its size lines) and `music.c` (where the music lies). `CONTRIBUTING.md`
lists what a new title needs.

Each table ends with a hook:

```c
#ifdef PND_OVERLAY
#include "overlay/config_games.inc"
#endif
```

A downstream build can add titles there from files of its own (`overlay/*.inc` beside the sources)
without changing the public tables. A public build never defines `PND_OVERLAY`.

## Where it keeps things

| Path | What |
|---|---|
| `/media/fat/pinedra/settings/GAME.cfg` | A game's settings, `key=value` lines, read by its `run.sh` through `settings.sh` |
| `/media/fat/pinedra/settings/all.cfg` | What holds for every game and Collection (the CRT and analog video settings, the clock, the start animation) |
| `/media/fat/pinedra/settings/config.cfg` | Collection's own (its screen size) |
| `/media/fat/pinedra/settings/paths.cfg` | `menu=` the menu folder's place, `games=` the default games folder, `data.DIR=` each game's data folder |
| `/media/fat/pinedra/settings/last`, `news`, `view.cfg`, `input.cfg`, `art/` | The game that ran last, the changelog seen, the grid's view, the input hints, the pictures kept |
| `/media/fat/games/pinedra/<dir>/` | A game's data folder by default (a USB drive's or the share's `games/pinedra/<dir>` comes first) |
| `/media/fat/pinedra/install/` | The install folder |
| `/media/fat/pinedra/meta/pnd_titles.json`, `meta/tiles/ID.png` | The games ready to play and their pictures, for other programs (below) |

### `pnd_titles.json`, for other programs

A launcher, a card reader or a frontend that wants to list or start Pinedra's games reads
`/media/fat/pinedra/meta/pnd_titles.json`. It names every game that has a shortcut in MiSTer's menu, which is
every game ready to play:

```json
{
  "format": 1,
  "collection": "0.40.0",
  "release": "20261217b",
  "titles": [
    { "id": "quake", "name": "Quake", "setname": "p_Quake",
      "shortcut": "/media/fat/_Pinedra Collection/Quake.mgl",
      "description": "id Software's 1996 shooter ...",
      "tile": "/media/fat/pinedra/meta/tiles/quake.png" }
  ]
}
```

| Field | What |
|---|---|
| `id` | Pinedra's own short name of the game. It stays the same from release to release |
| `name` | The name as Pinedra Collection shows it |
| `setname` | The core's name while the game runs, as `/tmp/CORENAME` has it |
| `shortcut` | The file that starts the game, in the menu folder the player chose: `Name.mgl`, or `Name.mra` for a title with its own button names. MiSTer's `load_core` takes either |
| `description` | The text of the game's page |
| `tile` | The game's picture as the Games page shows it, a PNG of 512 x 384, or `null` while Pinedra Collection has not made it yet |

Pinedra Collection writes the file whenever it brings the menu's shortcuts up to date: at each of its starts,
at the MiSTer's start, and after a game is installed or removed. It writes the tiles after its own pictures,
so a game's `tile` can be `null` until Pinedra Collection has run once with the game installed. Only the
titles of the list have a tile, and a title's tile goes when it leaves the list. The file is
replaced as a whole, never written in place, and only when something in it changed. Fields may be added
later, and `format` goes up when one changes its meaning.

## Building

```sh
./build.sh work                    # from the repository's top: the runtime, then Pinedra Collection
bash ports/config/build.sh work    # Collection alone, once work/runtime/ is there
```

`build.sh WORKDIR` builds in the `pinedra-arm` container (the runtime dev bundle's
`toolchain/Dockerfile`) against the runtime's SDL2, `libGL.so.1` and headers. It fetches its
components at pinned commits: stb (stb_truetype, stb_image, stb_image_write), innoextract (linked
statically against Boost, liblzma, libbz2 and zlib), lhasa 0.6.0's `lha` (the Quake shareware's LHA
archive) and 7-Zip 26.06's `7zr` (the 7z format alone); `cdrip` links libvorbis and libogg. Out:
`WORKDIR/config-mister/` with `pinedra-config`, `run.sh`, `innoextract`, `lha`, `7zr`, `cdrip`, `fonts/`
(DejaVu Sans) and the components' licences, for `/media/fat/pinedra/config/`.

## Running

`run.sh` starts `pinedra-config` with the runtime's libraries, the start animation off and its own
processor clock (`PND_CPU_FORCE=0`); `hud=1` (2 or 3) written by hand into `settings/config.cfg` gives
Collection the driver's performance overlay.

```
pinedra-config [--size WxH] [--root DIR] [--demo KEYS --capture DIR]
pinedra-config --sync-menu [--root DIR]
pinedra-config --error NAME STATUS LOG
```

- `--size WxH`: a window of that size, whatever the Screen setting says. `--root DIR`: another tree in
  place of `/media/fat/pinedra` (its parent then stands for `/media/fat`).
- `--sync-menu`: the menu folder and each game's shortcut in or out by its data, without a window; the
  daemon, `pinedra_setup.sh` and the offline installer run it.
- `--error NAME STATUS LOG`: the daemon's error screen after a game ended with a status other than 0:
  how it ended, the log's last lines, Back to the menu and Save a bug report.
- `--demo KEYS --capture DIR`: plays a comma-separated list of keys (`up`, `down`, `left`, `right`,
  `ok`, `back`, `prev`, `next`, `play`, `view`, `wait`, `shot`, `fshot`, `frame`, `sleep`, `pad`,
  `keys`) at a fixed pace and writes a PPM picture into `DIR` at each `shot` and `fshot`. On a PC with
  Mesa it runs without a window under `SDL_VIDEODRIVER=offscreen`. A `--demo` run saves settings and
  the games' own configuration files as the player would, so point `--root` at a copy when that
  matters. `PND_CONFIG_NOSCENE=1` leaves the 3D scene out.

## Testing

```sh
cd ports/config && bash tests/run.sh
```

The host tests build with a plain C compiler and include the source they test:

| Test | Checks |
|---|---|
| `padtest.c` | A title's `buttons.txt` and the menu entry made from it, the folder main takes the entry's core from, and the lines for `MiSTer.ini` on files laid out as players' are |
| `entry_mra.sh` | Which file the daemon loads for a game Collection launches: the entry of a title with its own button names only while its core's copy is there |
| `insttest.c` | The install rules: `insttest ROOT GAME DIR TOOLS [install]` prints a game's plan and runs it |
| `hh_install.sh` | Hexen's, Deathkings' and Heretic's install plans against the real listing of GOG's setup file (`hh-gog-setup.list`, through a stand-in innoextract) |
| `gog_language.sh` | The languages of a GOG setup file that holds a file once per language: both of innoextract's calls name the language, the plan lists the languages and takes English, the one asked for, or the first there is (a stand-in innoextract) |
| `addontest.c`, `addons_test.sh` | Which `addons/` entries each Doom-engine game is offered, and the arguments the Doom and Hexen ports' `run.sh` give their engines (`doom-gog-setup.list`; `ADDON_WADS=DIR` adds real add-ons) |
| `artfmt.c` | The picture containers and formats on files made by the test |
| `hztest.c` | The Frame rate options offered for each kind of TV |
| `restest.c` | The Resolution menu with its 640 x 240 entry |
| `ghreltest.c` | GitHub's answers for a latest release, read by `ghrel.h`: the package among the files, and what it refuses |
| `musictest.c` | The music lists and the MUS to MIDI converter (`list`, `mid`, `wav`; `play` on a MiSTer) |
| `arttest.c`, `gdtest.c` | Tools on real files: the pictures from a tree of Pinedra's files, a disc folder's files |
