# Virtua Tennis 2 (Tourniquet's port)

Sega's tennis game of 2001 for the NAOMI board (GD-ROM; Power Smash 2 in Japan), as a program of its own on the
MiSTer's ARM: the game's program turned back into C and built to run natively, without emulating the machine. The
[Pinedra SPEC VR2 core](https://github.com/pinedra-collection/pinedra-gpu-spec-vr2) draws for it as the board's
graphics chip did. The port has a repository of its own, and Pinedra Collection offers its program as released
there. Nothing of it is built or carried here. It is laid out as [Giga Wing 2](../gigawing2/) and
[Zero Gunner 2](../zerogunner2/), Tourniquet's other ports, are.

## Upstream

- The port: <https://gitlab.com/DecompRecomp/vtennis2-recomp>. Its `docs/STATUS.md` says how it is made and what
  has been checked.
- The release Pinedra Collection installs: the port's program-only package,
  `virtuatennis2-collection-<version>.tar.gz`, of the release `VERSION` names, pinned by its SHA-256 in `build.sh`.
  It holds the program (`vt2`), the Pinedra SDK's libraries it runs with (`lib/`), and `prepare.py`, which has the
  program make the game's file from the player's set. Nothing of the set is in it.

## This folder

| File | What |
|---|---|
| `VERSION` | The port's release that is pinned, which Pinedra Collection shows |
| `build.sh` | Downloads the pinned package, checks its SHA-256 and writes `source.txt` |
| `run.sh` | Pinedra's start script |
| `prepare.sh` | Makes the game's file with the port's `prepare.py`: Pinedra Collection runs it after the install, `run.sh` for a folder filled by hand |

## Building

`build.sh WORKDIR` (or `./build.sh work virtuatennis2` from the repository's top) downloads the package and checks
it against the pinned SHA-256. Out: `WORKDIR/virtuatennis2-mister/` with `run.sh`, `prepare.sh`, `VERSION` and
`source.txt`, for `/media/fat/pinedra/virtuatennis2/` on the MiSTer. The package stays outside that folder.

## How Pinedra Collection installs and starts it

- **Install game files** takes `gds-0015a.chd` and `vtennis2.zip` from the install folder into the game's data
  folder, `games/pinedra/virtuatennis2`. Both are needed; no BIOS set is.
- **The program** comes with the game's engine step: Pinedra Collection downloads the package `source.txt` names,
  checks its SHA-256 and unpacks it into `pinedra/virtuatennis2/port`. The MiSTer has to be online for this step.
- **The game's file is made** right after that (`prepare.sh`): the program reads the disc's `VT2.BIN` out of the
  CHD, decrypts it with the key in `vtennis2.zip`'s PIC, checks the result's CRC-32 and writes `vt2.dec` (160 MB)
  in the data folder, then a file `prepared`. The set is not read after that. A set that is missing a file or is
  not this revision is told there.
- **The core** is `pinedra/vr2core/Pinedra SPEC VR2.rbf` (`ports/vr2core`), shared with the other SPEC VR2 titles.
- **Launch.** The shortcut loads the core as "p_Virtua Tennis 2" (`cores.txt`'s fourth field), and the daemon
  starts `run.sh`. The game runs with the processor at the clock chosen in Settings: its own `cpu_mhz` (1000 MHz
  in `vt2.ini`) counts only for a start without Pinedra Collection. A match needs 1000 MHz for 60 frames a second:
  on the board it was timed on, about 5 % of a match's frames came late at 1000 MHz and more than half at 800 MHz.
  It ends with its own status for a core that stops answering (6) and one that did not start (7), with the log's
  last line saying so, and 75 when another core was loaded.
- **The port's settings** are in `vt2.ini` in the data folder, written at the first start.
- **Leaving.** The OSD's Quit to Pinedra Collection.
- **Delete** removes the data folder and the unpacked program.

## The game data

The player's own: MAME's `vtennis2` set, `gds-0015a.chd` and `vtennis2.zip`. The game keeps its settings and
scores in the data folder (`vt2.sram`, `vt2.eeprom`). No music is offered to the Music Player.
