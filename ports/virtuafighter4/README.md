# Virtua Fighter 4 - Final Tuned (Pinedra Edition) (Tourniquet's port)

Virtua Fighter 4 - Final Tuned (Pinedra Edition): Sega's 2004 fighting game for the NAOMI 2 board, the last version of
Virtua Fighter 4. Originally decompiled by djanice1980
(https://github.com/djanice1980/VF4-Final-Tuned-Rev-B-Decomp-Source). Optimised for the DE10-Nano and the Pinedra SPEC
VR2 core. This was achieved by having a locked 30fps mode, carefully reducing the detail of the character models,
scenes, lighting and deformation (snow, sand) to fit a strict polygon budget. See
https://gitlab.com/DecompRecomp/vf4ft-recomp. The install process will take a few minutes. It needs the Processor clock
at 1000 MHz (Settings, General).

## Upstream

- The port: <https://gitlab.com/DecompRecomp/vf4ft-recomp>. Its README says what differs from the arcade and
  `docs/performance.md` what was measured.
- The release Pinedra Collection installs: the port's program-only package, `virtuafighter4-collection-<version>.tar.gz`,
  of the release `VERSION` names, pinned by its SHA-256 in `build.sh`. It holds the program (`vf4`), the libraries it
  runs with (`lib/`), `prepare.py` with the two programs it runs (`vf4image`, `vf4less`) and their table (`models.tab`),
  and the MiSTer main program (`MiSTer_VIRTUAFIGHTER4`). Nothing of the set is in it.

## This folder

| File | What |
|---|---|
| `VERSION` | The port's release that is pinned, which Pinedra Collection shows |
| `build.sh` | Downloads the pinned package, checks its SHA-256 and writes `source.txt` |
| `run.sh` | Pinedra's start script, which passes the game's options on |
| `prepare.sh` | Makes the game's files with the port's `prepare.py`: Pinedra Collection runs it after the install, `run.sh` for a folder filled by hand |
| `main.sh` | Puts the MiSTer main program on the card and its section in `MiSTer.ini`; `main.sh --remove` takes both away |

## Building

`build.sh WORKDIR` (or `./build.sh work virtuafighter4` from the repository's top) downloads the package and checks it
against the pinned SHA-256. Out: `WORKDIR/virtuafighter4-mister/` with the scripts, `VERSION` and `source.txt`, for
`/media/fat/pinedra/virtuafighter4/` on the MiSTer. The package stays outside that folder.

## How Pinedra Collection installs and starts it

- **Install game files** takes `gds-0036f.chd` and `vf4tuned.zip` from the install folder into the game's data folder,
  `games/pinedra/virtuafighter4`. Both are needed; no BIOS set is.
- **The question.** Before the first install Pinedra Collection asks whether the section
  `[p_Virtua Fighter 4 FT]` with `main=MiSTer_VIRTUAFIGHTER4` may go into `MiSTer.ini`, as for the ports with a MiSTer main of
  their own. `main.sh` adds it after a dated copy of the file.
- **The program** comes with the game's engine step: Pinedra Collection downloads the package `source.txt` names,
  checks its SHA-256 and unpacks it into `pinedra/virtuafighter4/port`. The MiSTer has to be online for this step.
- **Unpacking the game's disc** (`prepare.sh`): the disc's `VF41_S.BIN` is read out of the CHD, decrypted with the key
  in `vf4tuned.zip`'s PIC and checked by its CRC-32: `vf41_s.dec`, 240 MB, in the data folder.
- **Repacking the game's models**, a step of its own with the ring from the start again: `vf4less` makes
  `models.less` (2.7 MB) from that file, fighters and stages with fewer triangles by the port's table. A release with
  another table makes it again; the disc is not read again.
- **The core** is `pinedra/vr2core/Pinedra SPEC VR2.rbf` (`ports/vr2core`), shared with the other SPEC VR2 titles.
- **Launch.** The shortcut loads the core as "p_Virtua Fighter 4 FT" (`cores.txt`'s fourth field). MiSTer changes to the
  port's main program, which adds the options' page and a page for each player's card to the OSD; the daemon starts `run.sh`. The game
  runs with the processor at the clock chosen in Settings. Fights are drawn at 30 frames a second and need 1000 MHz.
- **Settings.** The OSD's page has Detail, Refresh rate, Reverb and Free play; the game's page in Pinedra
  Collection has Detail too, and VF.NET. All are lines of `settings/virtuafighter4.cfg`, which `run.sh` reads at the start.
- **VF.NET** is off until the player turns it on. Then the program reports the cards' records and matches to
  `vfnet.cloud-ip.cc`, over HTTPS, or to the server a `server.txt` in the data folder names. The OSD's card pages show
  the login for its site. The program shares `/tmp/vf4_nvram` with the MiSTer main program for these pages.
- **Leaving.** The OSD's Quit to Pinedra Collection.
- **Delete** removes the data folder, with the scores and cards in its `nvram.bin`, and the unpacked program. `MiSTer_VIRTUAFIGHTER4` and its section stay until
  `main.sh --remove`.

## The game data

The player's own: MAME's `vf4tuned` set, `gds-0036f.chd` and `vf4tuned.zip`. No music is offered to the Music Player.
