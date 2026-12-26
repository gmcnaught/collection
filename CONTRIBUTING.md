# Contributing

Thank you for helping. Bug reports, fixes, new titles and better patches are all welcome.

Nobody here is paid. We all do this in our free time, because it is fun to see these games run on a
MiSTer. The rules below are not there to make your work harder. Each one comes from something that went
wrong once, or that would spoil the fun for players or for you, and we say why it is there. If one of
them makes no sense for your game, tell us. Nothing has to be perfect in the first pull request either:
open it when it runs, and we sort out the rest together.

## How changes get in

- Every change, ours included, comes in as a pull request against `main`. A pull request needs the CI to
  pass ("CI result"): the host tests, the secret scan and the ARM builds of what it changes, Pinedra
  Collection or the titles whose folders it touches, all of them when it changes what the builds share
  (`runtime.lock`, `build.sh`, `tools/`, the workflows), none for text alone (`tools/ci_plan.sh`).
- A pull request that changes a title's engine or patch is built and tested on a MiSTer before it is
  merged. Say what you tested and on which release of Pinedra GPU.
- Contributions are under the repository's licences (GitHub's terms: what you contribute is under the
  licence of the files you change, the Mozilla Public License 2.0 for our own files, the upstream
  project's licence for a patch to it).

## Ground rules

- **No game data in the repository**, not even small pieces: no PAKs, WADs, GRPs, disc images, ROM sets,
  music or pictures from games. Pinedra Collection installs a player's own files and downloads free ones
  from their original hosts. The games belong to their makers. One picture too many could take down the
  whole repository, with everybody's work in it.
- **No source trees of engines.** A title's folder holds its recipe (`build.sh`, which clones the upstream
  at a pinned commit), the patches, its start script (`run.sh`) and a README. That way it stays visible
  what is the upstream's work and what is ours, and a new upstream version is easy to take in.
- **Binaries go into release artifacts**, never into Git. Git keeps every version forever, and everybody
  who clones the repository would download them all.
- Keep patches small and focused, one concern each where possible, so they can be sent upstream.

## A new title

1. A folder `ports/<id>/` with `build.sh` (upstream, pinned commit, patches, the build in the
   `pinedra-arm` container), `run.sh` (reads the player's settings through `settings.sh`), `VERSION`
   and a README.
2. Its entries in Pinedra Collection's per-title tables (`ports/config/`): the game itself (`config.c`
   GAMES), its install rules (`install.c`), its picture (`art.c`), its configuration file (`gamecfg.c`),
   its music (`music.c`), and a line in `ports/launcher/cores.txt`.
   The install rules get a test of their own, `ports/config/tests/<id>_install.sh`, with a line in
   `tests/run.sh`.
3. A line in the catalogue, `ports/README.md`.
4. The game in the player's guide, `release/README.md`: a line in the list of games, and a paragraph
   that names the exact files a player needs, the versions that work and the ones that don't.
5. A line in `NOTICE.md`: the engine or the port, where it comes from and its licence.
6. The program's file name in two lists, `_pnd_x` in `ports/launcher/pinedrad.sh` and `GAMES` in
   `release/install.sh`. They make the program executable on cards whose file system keeps that bit.

If you can't do one of these, say so in the pull request and we add it.

### A port with a repository of its own

A program that can't be built here, for example because the build needs the player's own game files, is
released in its author's repository. The folder here then holds only the pin:

- `build.sh` downloads the release, checks its SHA-256 and writes `source.txt`, one line a package:
  `URL SHA256 SIZE unpack`. Nothing of the program goes into Pinedra Collection's package.
- Pinedra Collection downloads the program when a player installs the game, so the guide says that the
  MiSTer has to be online for it.
- `prepare.sh`, if there is one, turns the player's files into what the program reads. Its first line of
  output is `expect N`, the number of lines to come, and each line after that moves the progress ring.
- The release holds no game data.

**Why a pin, and not simply your latest release?** A MiSTer runs every program with full rights, so
players trust us with their whole machine. If Pinedra Collection took whatever is newest, one stolen
password would be enough to reach every player before anybody noticed, and it would happen under your
name. With a pin, a changed file is refused. It protects you as much as the players. It also means that
every version was tried together with the core and the driver a player has at that moment.

So please don't set up a title to fetch its author's latest version, and leave a published release as it
is. A fix is a new version: open a pull request with the new version number and checksum, or just tell us
and we do it. It is a change of two lines, and we try to be quick with it.

`ports/pilotwings64/` is a short example, `ports/crazytaxi/README.md` describes the pattern in full.

### How a game behaves

Somebody who installs a few games should not have to learn each one anew. They set things once in Pinedra
Collection, and every game follows. The start script gets these settings by reading
`/media/fat/pinedra/settings.sh` with the game's id, before it starts the program.

- **The start animation is the player's choice.** Some like it, some want to be in the game right away.
  They switch it on or off once (Settings, General), and a game that ignores that looks like a fault. So
  the start script never sets `PND_SPLASH` itself. The Pinedra driver plays the animation. A game on the
  SPEC VR2 core plays it itself, or its start script runs `vr2core/splash` before the program
  (`ports/CORES.md`).
- **Vertical sync is on by default**, because a torn picture is the first thing people notice. The player
  can turn it off. A game that can't run without it says so in its README.
- **Every default works on a 15 kHz CRT.** Many players use one, and with a size it can't show they get
  no picture at all, and so no menu to change it in. The game starts at 640 x 480 or smaller. Higher
  sizes are for the player to pick.
- **Quit to Pinedra Collection works** from the OSD, at any moment, and the game's saves are written by
  then. Nobody should lose their progress for leaving the way every other game is left. A program without
  the Pinedra driver ends with status 75 when its core was taken away.
- **The last line before an error says why.** When a start fails, Pinedra Collection shows the log's last
  lines. A clear sentence there lets players help themselves, and saves you the same question many times.
- **The wrong file is refused before it is moved.** There are many versions of these games around, and
  most people don't know which one they have. Check the file by its size or checksum where only one
  version works, leave the wrong one in the install folder, and say which version is needed.
- **A setting that does nothing is not shown.** Otherwise players try it, see no change and think that
  something is broken. If the game has one fixed size, its page leaves that row out (`config.c`).
- **The description** on the game's page says what the game is, who ported it, the controls a player has
  to know and the port's address. It is your work, and players should know whom to thank and where to ask.

Four things are nice to have. A game without them is just as welcome:

- **The game's settings in Pinedra Collection.** Many players sit on a sofa with a controller, and there
  the options are easy to find, on the game's page next to Resolution and Vertical sync. A row is an entry
  in `config.c`, and the start script passes the choice on to the game. Settings in the game's own menu
  are fine too. The description then says how to open it.
- **The game's music in the Music Player.** It plays the music of the installed games from the player's
  own files, and it is a nice way to remember a game. If the music lies there as Ogg Vorbis, MP3 or WAV
  files, one line in `music.c` (`SRC`) with the folder is enough. MIDI and the formats of several games
  work too, the table lists them. For a format of the game's own, tell us where the music is and how it is
  stored. If the files have no titles of their own (`track02`, a map's name), the pieces' real titles go
  into the titles' table in the same file, with a line that says where they come from.
- **The game's own names for the buttons.** MiSTer's button dialog (OSD, Define buttons) asks every game
  for A, B, X and Y, and the player has to find out which one is the kick. With a file `buttons.txt` in
  the title's folder the dialog asks for "Light kick" instead. A line holds Pinedra's button and the
  game's name for it, and `-` stands for a button the game doesn't use (`ports/README.md`, "The buttons'
  names"). The buttons keep their places, so a controller that works today works the same with the names.
  This is only for a game that gets its controller through Pinedra, from the driver's SDL or the core's
  input ring. A program that reads the controllers from Linux itself never sees what that dialog maps, and
  names there would promise something that doesn't happen.
- **The game's own lines in MiSTer's OSD.** A coin, a service button or a switch the player wants during
  the game can stand in the OSD, under Quit to Pinedra Collection. A file `osd.txt` in the title's folder
  lists them, a line each, and the game reads the choices from its environment or asks the driver while
  it runs (`ports/README.md`, "A title's own lines in the OSD"). MiSTer's standard main program shows
  them, so a port needs no main program of its own for it.

### Where a game's files go

Everything stays in Pinedra's own folders. A game writes nothing anywhere else on the card. The card is
the player's, with years of other cores, saves and settings on it. This way they can try a game without
worry, move it to a USB drive, back it up, or delete it again with nothing left behind.

| Folder on the MiSTer | What belongs there |
|---|---|
| `/media/fat/pinedra/<id>/` | The program, its scripts and what comes with it |
| `/media/fat/games/pinedra/<id>/` | The player's game files, what is made from them, the saves and the game's own settings file. The player can move this folder to a USB drive or the network: `settings.sh` gives its place as `pnd_data` |

- No files in the card's top folder, in `Scripts`, in MiSTer's own folders or in another core's folder.
  Short-lived files can go to `/tmp`, which is the MiSTer's memory and small.
- The core, the driver and the libraries are the ones Pinedra Collection installs. A game brings no copy
  of its own, because an old copy misses later fixes and is the first thing to break with a new core. If
  it needs something newer, say so in the pull request.
- Pinedra Collection makes the game's entry in the MiSTer menu, from its line in `cores.txt`.

### A standalone version

It is your game port, and you are free to release it on its own as well, for players without Pinedra
Collection. Please make that a separate version with a package of its own. The two need different things:
one has to bring everything along, the other must not get in the way of what is there already.

- It ships with everything it needs: the core, and the driver or runtime.
- It has its own folder and doesn't read, change or replace anything in Pinedra's folders. A player can
  have both versions on one card.
- The version for Pinedra Collection has neither the core nor the driver in it and follows the rules
  above.

### What to write in the pull request

- What you tried on a MiSTer, on which release of Pinedra GPU, and what you could not try.
- At least: an install from the player's files through Pinedra Collection, a start with the start
  animation on and one with it off, sound, the controller, and Quit to Pinedra Collection.
- Which file a tester needs, with its exact name, version and checksum.

This is what we would otherwise ask you, so it saves us both a round of questions. "I could not try this"
is a perfectly good answer.

We try every new title on a MiSTer before it is merged. The "Folders" check stays red until then: it
waits for a maintainer's approval and is nothing you have to fix.

### The tables

The per-title tables end with `#ifdef PND_OVERLAY` hooks: a downstream build can add titles there
from files of its own without changing the public ones. A public build never defines `PND_OVERLAY`.

## Style

C99 with GNU extensions, four spaces, lines up to about 120 columns. Comments say what and why in plain
English. Shell scripts run under the MiSTer's bash and busybox tools: test them there, not only on a PC
(busybox awk, for example, reads a name followed by a parenthesis as a function call).
