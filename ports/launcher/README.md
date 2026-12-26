# The launcher's scripts

MiSTer's main program loads cores but starts no programs. These scripts start Pinedra Collection and
its games when their core loads, hand each game the player's settings, set Pinedra Collection up after
update_all, install the games' engines on demand, and collect bug reports and screenshots.

| File | On the MiSTer | Role |
|---|---|---|
| `pinedrad.sh` | `/media/fat/pinedra/pinedrad.sh` | The daemon: starts a program when its core loads |
| `settings.sh` | `/media/fat/pinedra/settings.sh` | Sourced by every game's `run.sh`: the player's settings and the game's data folder |
| `pinedra_setup.sh` | `/media/fat/Scripts/pinedra_setup.sh` | The one-time setup after update_all |
| `pinedra_engine.py` | `/media/fat/pinedra/pinedra_engine.py` | A game's engine installed with its game; the MIDI instruments; update_all's filter |
| `bugreport.sh` | `/media/fat/pinedra/bugreport.sh` | One text file with what a bug report needs |
| `pinedra_shot.py` | `/media/fat/pinedra/pinedra_shot.py` | MiSTer's screenshot replaced by the core's own picture |
| `pinedra_idle.py` | `/media/fat/pinedra/pinedra_idle.py` | Every other program at the lowest priority while a game runs, and back |
| `pinedra_osd.py` | `/media/fat/pinedra/pinedra_osd.py` | A title's own lines in MiSTer's OSD: the Pinedra SDK's tool (`standalone/pinedra_osd.py` there), copied as it is |
| `cacert.pem` | `/media/fat/pinedra/cacert.pem` | The certificate list for HTTPS when update_all's (`Scripts/.config/downloader/cacert.pem`) is not there: the MiSTer's Linux has none of its own. Mozilla's list as the curl project extracts it (https://curl.se/ca/cacert.pem, checked against its `.sha256`), MPL 2.0; renewed with a release |
| `loading.bgra.gz` | `/media/fat/pinedra/loading.bgra.gz` | The picture a core shows while its program starts (640 x 480, 0xAARRGGBB words, gzip): `assets/branding/png/pinedra-banner.png` trimmed, 400 wide, centred on black (ImageMagick: `convert -size 640x480 xc:black \( pinedra-banner.png -trim +repage -resize 400x \) -gravity center -composite -alpha off -depth 8 bgra:loading.bgra`, then `gzip -9`) |
| `cores.txt` | `/media/fat/pinedra/cores.txt` | Which core name starts which script |
| `shared.txt` | (packing) | Folders below `/media/fat/pinedra` that several games share |

## pinedrad.sh: the daemon

The boot starts it from MiSTer's `linux/user-startup.sh`. It watches `/tmp/CORENAME` with inotify (no
polling); at every core load it looks the core's name up in `cores.txt` and starts `DIR/SCRIPT.sh`.

- **How a game ends decides what comes next.** Status 0 (the player quit) goes back to Pinedra
  Collection when Collection launched it, else to MiSTer's menu. Status 75 means the core went away
  (another core loaded from the OSD): the daemon leaves that load alone. Any other status shows
  Collection's error screen (`config/run.sh --error`: how it ended, the log's last lines, a bug report)
  before going back the same way. The screen draws through the GL driver. For a game on another core
  the daemon keeps the log's end, loads Pinedra Collection's core and shows the screen there first
  (`failed_keep`, `failed_show`).
- **Launch from Pinedra Collection.** Collection's Play writes `/tmp/pinedra_next` (`DIR SCRIPT`, or
  `mgl PATH` for a shortcut to load as it is) and leaves; the daemon loads that game's shortcut, which
  loads Collection's core (`pinedra/config/Pinedra Collection.rbf`) under the game's core name.
- **One program on the core at a time.** At a core load a program still running gets 5 s to leave,
  then it is stopped.
- **The core's settings at every load.** The daemon writes the analog picture's position and flicker
  filter (`crt_hpos`, `crt_vpos`, `crt_mix` in `settings/all.cfg`), hides the OSD's analog video lines
  and holds Collection's values in the core (`analog`, `crt_lines`, `crt_50hz`, `vsync_analog`,
  `hdmi_fill`), applies a game's own Analog video row (`analog_scan`, `crt_240p` in its settings file)
  and arms the OSD's Quit to Pinedra Collection.
- **A title's own lines in the OSD.** A title's folder may hold `osd.txt` (`ports/README.md`, "A title's
  own lines in the OSD"). Right before the title's start script, the daemon has `pinedra_osd.py` write the
  menu's text into the core: the title's lines, then what the core's own text has there for Pinedra's
  titles, which is the Video page with the two lines that say where its settings are, the pad's button
  names and the core's version (`osd_lines`, `osd_rest`). MiSTer's main program does not draw the last
  three, and it finds a chosen line's item by counting every item that begins with a letter, so they stand
  at the text's end. The tool prints the player's choices, and the start script gets them as
  `PND_OSD_<NAME>` with `PND_OSD_MAP` and `PND_OSD_PULSED` for the driver's calls. Only lines of that
  form are taken into the environment. The lines need interface level 22. On a core before it nothing is
  written and every option is 0. A file with a mistake means no lines and a line in the log, and the
  title starts all the same.
- **What it asks a core for** is the core's interface level alone (`core_interface`): the level of what
  every core of Pinedra's shares, the control block's words, the OSD's lines and the framework, counted
  as the GL core counts its levels. The level a core shows at 0x14 belongs to its driver, and a variant
  such as the OpenGL ES 2 profile's core counts its own from 1. A core says its interface level in a
  word of its own (0xC0). For the cores that do not, the tag decides: the GL core's level, 21 for the
  ES2 profile's core, 0 for a core the daemon does not know. Quit to Pinedra Collection needs 17. The
  rule is Pinedra GPU's (`doc/CORE.md`, section 6, "Levels"), and a start script or a tool that looks at
  a core follows it too.
- **At its start** it marks the package's scripts and engines executable where the card's file system
  keeps that bit (files from update_all can arrive without it, and on exFAT and FAT every file has it),
  starts the program of the core that is loaded already, and then runs Pinedra Collection's
  `--sync-menu` (update_all's files alone put nothing into MiSTer's menu). The program comes first so
  that a core chosen right after switching on does not show black while the shortcuts are looked at.
  `--sync-menu` runs in the background while no program is on the core, at once or at the first core
  load that leaves the core without one, and a core load waits for it to end.
- **Screenshots.** Pinedra's framework keeps no scaler buffer for MiSTer's main program to read, so a
  screenshot saved under one of Pinedra's cores is replaced by the core's own picture (`pinedra_shot.py`).
- **Programs of other projects.** A file `/media/fat/pinedra/cores.d/*.txt` with lines `NAME|PROGRAM`
  (an absolute path, or one below `/media/fat`) starts `PROGRAM` when Collection's core is loaded under
  `NAME`, with the same handling, except that the analog video lines and their saved values stay the
  program's own. A name in `cores.txt` wins.
- **Other daemons held during a game.** Some other projects' daemons keep working on a timer while a
  core that is not theirs runs, and a game on the same ARM core loses that time: the hybrid ports'
  launcher (`danik_hybrid_ports.sh`), Zaparoo's service, MisterZine's launcher watcher, MiSTer
  Frontier's `Master_Daemon.sh` (found by its command line: it keeps no pid file) and mrext's Remote
  (`remote.sh`, which at times reads every arcade file on the card for minutes: kernel work that the
  lowest priority below does not hold back). While one
  of Pinedra's games runs, the daemon holds each daemon listed in `HOLD_DAEMONS` (SIGSTOP, together
  with its process group when it leads one). They go on (SIGCONT) at the next load of Pinedra
  Collection or of another core, and when the daemon ends. Until then Zaparoo's cards and
  MisterZine's exit chord do nothing, Remote's page does not answer, and the OSD leaves the game. Pinedra Collection's Settings,
  CPU Activity has a switch for each (`all.cfg`'s `hold_hybrid=`, `pause_zaparoo=`, `hold_misterzine=`,
  `hold_frontier=`, `hold_remote=`: 0 keeps it running). Zaparoo keeps running without a line, so that its cards switch
  games: with **Other programs** at **Lowest priority in games** its threads take only the time the game
  leaves. Its key before, `hold_zaparoo=`, was written while its pid file went unread and the switch did
  nothing: Pinedra Collection drops the line. A pid file is read with or without a line end (Zaparoo's
  has none).
- **Every other program at the lowest priority during a game.** At a game's load the daemon starts
  `pinedra_idle.py hold` in the background, which puts the threads of every other program into Linux's
  `SCHED_IDLE` class: they get a processor core only when the game leaves one, and keep working. Each
  thread is looked at on its own: one in a normal class goes to `SCHED_IDLE`, one already idle or
  real-time stays as it is (Zaparoo's service has had an idle main thread and busy workers). Left
  as they are: the daemon and what it started, MiSTer's main programs and what they started, init, the
  kernel's threads, programs whose main thread is real-time, FUSE file systems' servers, and udev,
  bluetoothd, wpa_supplicant and dhcpcd (controllers plugged in or connecting, the network). At the
  next load of Pinedra Collection or another core, and at the daemon's end, `pinedra_idle.py go` puts
  them back, each thread it changed into its own class, with the threads and programs they started
  meanwhile. `all.cfg`'s `bg_idle=0` (Settings, CPU Activity, Other programs) leaves them as they are. In the benchmark of a game that keeps both cores busy, with a shell daemon
  that takes 15 to 19 % of a core, the frames over 33 ms in 30 seconds went from 138 to 1.
- **The USB interrupt back on its core.** The MiSTer's USB controller interrupts the processor about
  8,200 times a second while an input device is plugged in, all on core 0, where a game's own thread
  runs. The driver (0.5.82 on) moves the interrupt to core 1 while that thread fills core 0, and puts it
  back when the game ends. A game that is killed cannot, so at the next load of Pinedra Collection or
  another core, and at its own end, the daemon writes the system's setting again
  (`/proc/irq/N/smp_affinity`, both cores) when it finds another.
- **Updates.** When update_all replaces the daemon, the new one takes over at the next core load with
  no program running.
- **The boot line.** `--startup add|repair` puts the daemon's line first in `user-startup.sh`, right
  below the `#!` line, and makes the file plain (Windows line endings and a byte order mark taken out);
  the file before the first change is kept as `user-startup.sh.before-pinedra`.
  The line waits for the daemon's file in the background, a look each second for ten minutes at most: Pinedra's
  folder on a network drive is mounted only after the network is up, later than the boot runs the line, and
  the line that only tested for the file started nothing then (a Pinedra core loaded from the menu stayed black).
  A daemon that starts repairs an older line into this one (`tests/startup_line.sh` in `ports/config`).

```
pinedrad.sh                         start it detached (one instance; log /tmp/pinedrad.log)
pinedrad.sh --stop                  end it
pinedrad.sh --startup add|repair    the daemon's line in linux/user-startup.sh
```

The programs' output goes to `/tmp/pinedra_launch.log`. `PND_CORES` names another shortcut folder and
`PND_STARTUP` another startup file, for tests. A downstream build that adds engines of its own can name
them in an optional `/media/fat/pinedra/overlay/executables` (names separated by blanks or lines), which
the daemon marks executable as well; this repository has no overlay.

## settings.sh

```sh
. /media/fat/pinedra/settings.sh GAME [CONFIG PATTERN]
```

Sourced by a game's `run.sh` with the game's id (`PND_GAME` overrides it in the scripts). It reads
`/media/fat/pinedra/settings/GAME.cfg` and `settings/all.cfg` (`key=value` lines, Windows line endings
and a missing last line end accepted) and sets the driver's variables and some shell variables for
`run.sh`. A variable the caller has set already stays as it is. The keys of a game's file:

| Key | Gives |
|---|---|
| `res=WxH` | `pnd_w`, `pnd_h`: the window's size (640 x 480 without the line) |
| `vsync=game\|0\|1` | `PND_VSYNC`; without the line on for Doom's and Hexen's games, Tomb Raider, Duke Nukem 3D and Super Geometry Dust, the game's own choice for the others |
| `fps=0\|1` | `pnd_fps`, the game's FPS counter; without the line on for Quake's and Quake II's games, Tomb Raider, Duke Nukem 3D and Doom's games |
| `dl=0\|1` | `pnd_dl`, Quake III's automatic downloads (on without the line) |
| `tex16=0\|1\|2` | `PND_TEX16`: 32-bit textures, Smart 16 bit, 16 bit for all |
| `mipmaps=0\|1\|2` | `PND_MIPMAPS`: off, Fast, Smooth (Tomb Raider: Fast without the line) |
| `hz=N` | `PND_HZ`, a fixed HDMI frame rate, 25 to 100 in fives |
| `addon=NAME` | `pnd_addon`, an entry of `addons/` in the data folder (a name with a slash is ignored) |
| `crt_240p=1` | `PND_240P`: the game's 640 x 480 drawn as 640 x 240 for a 15 kHz CRT |
| `msaa=0` | `PND_MSAA=0`, no multisampling (no row in Collection; written by hand) |
| `vrr=1` | `PND_VRR`, frames shown when finished, for FreeSync TVs (no row; for trials) |
| `cpu_mhz=800\|1000\|1200` | `PND_CPU_FORCE`, this game's own clock (written by hand; `all.cfg`'s is the player's choice, which the driver reads itself) |
| `audio_ms=N` | `PND_AUDIO_MS`, the sound SDL2 keeps queued in ms (no row) |

From `all.cfg`: `splash=0` gives `PND_SPLASH=0` (no start animation), `tv_game=0` gives `PND_TV_GAME=0`
(the TV is not asked for its game mode), and `crt_area=N` (80 to 99) gives `PND_SAFE` and reduces a
640 x 480 window to N percent each way, which the driver shows unscaled in the middle. The CRT position,
flicker filter and analog video keys are the daemon's to apply. The id `bench` (benchmarks) gets no
FPS counter, add-on, visible area or 240p, and runs at the clock `PND_CPU_MHZ` names or as it is.

Beyond the settings:

- **The data folder** (`pnd_data`): `games/pinedra/DIR` on the first USB drive that has it
  (`/media/usb0` to `usb7`), then on the network share (`/media/fat/cifs`); else `paths.cfg`'s
  `data.DIR=`; else the default games folder (`games=`, `/media/fat/games/pinedra` without one) and
  DIR. DIR is the caller's folder name (`PND_DIR` names another). `pnd_data_ok=1` when the folder is
  there and writable; a folder on a drive that is not mounted is not created, and `run.sh` then starts
  nothing.
- **The size the game keeps** (`pnd_keep`): when CONFIG (a path in the data folder) has a line matching
  PATTERN and the caller set no `pnd_w`, `run.sh` passes no size and the game keeps its own.
  `pnd_keep_by CONFIG PATTERN` runs the same check later, for a script that knows its configuration
  file only after choosing a game directory.
- **MIDI instruments**: `TIMIDITY_CFG` names `eawpats.cfg` (once downloaded) or the package's FreePats
  `timidity.cfg` in `/media/fat/pinedra/timidity/`, unless set already.

## pinedra_setup.sh

Run once from MiSTer's Scripts menu after update_all has brought Pinedra Collection's files (with Pinedra's
database, `downloader_pinedra_gpu.ini`, on the card). It does what a database cannot: puts the daemon's
line into `linux/user-startup.sh` (repairing a file the shell cannot run), starts the daemon (or
restarts it), and makes MiSTer's menu folder "_Pinedra Collection" with Collection's shortcut and one for each
game whose files are there (`--sync-menu`). Running it again changes nothing that is in place. The
offline installer does the same itself.

`pinedra_setup.sh --off` takes the daemon's line out, stops the daemon and removes Pinedra's shortcuts
and the empty folder from the menu, before Pinedra Collection is removed from update_all.

## pinedra_engine.py

```
pinedra_engine.py install DIR      a game folder's files (engine, libraries, scripts) into /media/fat/pinedra/DIR,
                                   with the shared folders it needs (shared.txt)
pinedra_engine.py instruments      the MIDI instruments (EAWPats), when a game with MIDI music is there
pinedra_engine.py filter DIR ...   update_all's filter for Pinedra's database: "pinedra" and the game folders named
```

A game's engine is installed when its game is (the full game's data or a demo). `install` takes the
files from the package an offline install kept (`pinedra/package.tar.gz`) when it is the release
installed (its `VERSIONS` names the same release) or no ini file of the Downloader names Pinedra's
database, else from update_all's database: an offline install that update_all has updated since keeps
its first package, which lacks the games added after it. The database's address, and the place of the
filter, is the section `[pinedra_gpu]` in the file the Downloader takes it from: `downloader.ini`, a
file of the folder `downloader/`, or a file `downloader_*.ini`, in the Downloader's own order. Pinedra
gives out `downloader_pinedra_gpu.ini`, but a player may have put the section elsewhere. Each file is checked (the manifest's SHA-256, the database's MD5 and size), and a file the
player keeps is left alone. `instruments` downloads EAWPats 12 (all 128 General MIDI instruments and
the drum kits) from Gentoo's mirrors and checks its SHA-256; Pinedra does not host it. Pinedra
Collection runs it, in sight, the first time a game with MIDI music or a MIDI tune plays.

Progress goes to standard output, one line each: `files DONE TOTAL BYTES_DONE BYTES_TOTAL`, then `ok`,
or `error MESSAGE` with exit status 1. `PND_FAT` names another top folder, `PND_DB_URL` another
database, `PND_EAW_URL` another address for EAWPats (tests).

## bugreport.sh

Writes one text file to `/media/fat/pinedra/bugreports/` and prints its path below `/media/fat`: the
versions (Pinedra's package, the loaded core, the driver, MiSTer's main program, Linux), which main
program runs and what the ini files say about Pinedra's cores, the sound device, the games' settings,
`MiSTer.ini` without its comments, the free space, the processes, and the last lines of the logs and the
kernel's. Pinedra Collection runs it from its System page and from the error screen after a game stopped.

## pinedra_shot.py

```
pinedra_shot.py FILE.png      take the picture now; once MiSTer's main program has finished writing FILE.png,
                              replace it with that picture
pinedra_shot.py - OUT.png     take the picture now and write it to OUT.png (a check)
```

The picture is the core's framebuffer on the screen, read through `/dev/mem`, as the game drew it: its
own size, and a 640 x 240 frame with every line twice. Exit status 0 when the file was written, 1 when
no Pinedra core is there or it has shown nothing yet (main's file stays), 3 when another run has the
file in hand. The daemon runs it for every new file in `/media/fat/screenshots/` while one of Pinedra's
cores is loaded.

## cores.txt

One line per core name, `#` starts a comment:

```
NAME|DIR|SCRIPT
p_Quake II|q2|run
p_Q2 Reckoning|q2|reckoning
MVC2 Pinedra|mvc2|main
```

- `NAME`: the core's name as MiSTer writes it to `/tmp/CORENAME`, the `<setname>` of the game's
  shortcut. Pinedra's games are `p_` and the game's name; `Pinedra Collection` is Collection itself.
- `DIR`: the folder below `/media/fat/pinedra`.
- `SCRIPT`: the script in it, without `.sh`. `main` means the game's own MiSTer main program starts it
  (gibletto's ports): the daemon starts nothing for that name.
- A fourth field: the core file the name is loaded with, below `/media/fat` and without `.rbf`, for a game on
  a core of its own.
- A line need not be a game. `p_SPEC VR2 picture|vr2core|adjust|...` is the Pinedra SPEC VR2 core's adjust
  program, `pinedra/vr2core/adjust.sh`: Pinedra Collection's Settings start it on that core to set the width
  of its picture on a CRT, and it ends back in Pinedra Collection. It writes `settings/all.cfg`'s
  `vr2_width=` (80 to 100, percent), which the daemon puts into the core's analog word (the control block's
  0x48, bits 24:20: 100 less the value) at every load of a core whose tag is "PVR2". Another core is not
  given those bits.

## shared.txt

`FOLDER GAME ...`: folders below `/media/fat/pinedra` that some games share, and those games (folders as
in `cores.txt`). The release's update_all database tags such a folder's files with its games, and
`pinedra_engine.py` brings it with each of them. Today one line: the MIDI instruments,
`timidity doom duke3d hexen`.
