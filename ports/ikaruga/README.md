# Ikaruga (hust's port)

hust's port of Treasure's 2001 NAOMI shooter: the arcade version's program turned back from its machine code
into C and built to run natively, without emulating the arcade board. On the MiSTer it runs on the ARM, and
the [Pinedra SPEC VR2 core](https://github.com/pinedra-collection/pinedra-gpu-spec-vr2) draws for it. hust maintains it and releases it on archive.org, and Pinedra Collection
offers its MiSTer package as released. Nothing of it is built, changed or carried here.

## Upstream

- <https://archive.org/details/ikaruga-mister>, by hust. Licence: AGPL 3.
- The release Pinedra Collection installs: `VERSION` here (0.5), its MiSTer package
  `ikaruga-mister-VERSION.tar.gz` from that item, pinned by its SHA-256 in `build.sh`.
- From 0.2.2 the package also installs `games/ikaruga/bin/ikaruga-music`, which plays the game's music without
  the game: the Music Player runs it for Ikaruga's pieces (`ports/config/music.c`, `scan_ika`).

## This folder

| File | What |
|---|---|
| `VERSION` | The version of the release that the catalogue names |
| `build.sh` | The SHA-256 pinned for the release's MiSTer package |

## Building

`build.sh WORKDIR` (or `./build.sh work ikaruga` from the repository's top) downloads the release's package
from the archive.org item and checks it against the pinned SHA-256, as `ports/glexcess` fetches its files; a
different file stops the build. Out: `WORKDIR/ikaruga-mister/` with `VERSION` and
`source.txt` (`URL SHA256 SIZE`), for `/media/fat/pinedra/ikaruga/` on the MiSTer.

## How Pinedra Collection installs and starts it

As gibletto's ports (`ports/mvc2/README.md`):

- **Install.** Pinedra Collection downloads the package `source.txt` names into `/tmp`, checks its SHA-256
  and runs the setup inside it (`Scripts/ikaruga_setup.sh`, `IKARUGA_FAT` for test trees). Before the
  first run it asks the player whether the setup may add its section to `MiSTer.ini`.
- **The setup** installs the port's MiSTer main program (`/media/fat/MiSTer_IKARUGA`), the game in
  `/media/fat/games/ikaruga`, a menu entry under `_Other`, and the sections `[Ikaruga VR2]` and
  `[Ikaruga Pinedra]` with `main=MiSTer_IKARUGA` in `MiSTer.ini`, of which it keeps a dated copy. It writes only the files its
  package lists (`games/ikaruga/MANIFEST`) and never touches the game data, `env.txt` or the saves.
- **Updates.** The pinned release alone: Pinedra Collection does not look for a newer one. A new pin here reaches a
  player with Pinedra's update. The game's page then says Update, which downloads the pinned package, checks its
  SHA-256 and runs its setup.
- **Launch.** Pinedra Collection hands the daemon the game's shortcut, which loads the SPEC VR2 core
  that Pinedra Collection installs (`pinedra/vr2core/Pinedra SPEC VR2.rbf`) as "Ikaruga VR2"; the port's main program
  starts the game, after the core's start animation if the player has it on. `cores.txt` names it with the script
  `main`. A set-up release from before the port ran on this core has no `[Ikaruga VR2]` section: Pinedra Collection
  shows it as not set up, and runs the pinned release's setup.
- **The other core.** The package also holds the port's program for the GL core, under `_Other` as "Ikaruga
  (Pinedra)". Pinedra Collection does not start it.
- **Settings.** One version (the arcade game), so no Version row: the page has Analog video, Rotate, Flip, HDMI integer scale
  and NAOMI BIOS (the file `games/ikaruga/naomi.on`, which the OSD's NAOMI BIOS writes too): the start through the
  board's BIOS, with its system menu. The buttons are in the core's OSD, and so is the disc's test menu. Its folder has no Move or
  Delete: the program and the saves stay in `games/ikaruga` on the SD card.

## The game data

The player's own: the arcade game's GD-ROM as MAME's `ikaruga` set has it, `gdl-0010.chd` and `ikaruga.zip`
(which holds the DIMM board's PIC, `317-5081-jpn.pic`, whose key decrypts the disc), in
`games/ikaruga/roms/ikaruga/` on the SD card, a USB drive or the network share. Pinedra Collection's Install
game files puts them there from its install folder. The game's first start unpacks the GD-ROM into
`games/ikaruga/data/` beside it (under a minute, with a bar on the OSD).

## Credits

The port and its MiSTer package are hust's work; report problems with the game itself in its repository.
