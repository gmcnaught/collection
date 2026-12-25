# KOF Neowave (Tourniquet's port)

The King of Fighters Neowave, Sammy's and SNK Playmore's fighting game of 2004 for the Atomiswave board, as a program
of its own on the MiSTer's ARM: the game's program turned back into C and built to run natively, without emulating the
machine. The [Pinedra SPEC VR2 core](https://github.com/pinedra-collection/pinedra-gpu-spec-vr2) draws for it as the
board's graphics chip did. The port has a repository of its own, and Pinedra Collection offers its MiSTer package as
released there. Nothing of it is built or carried here. It is laid out as [Zero Gunner 2](../zerogunner2/) is.

## Upstream

- The port: <https://gitlab.com/DecompRecomp/kofnw-recomp>. Its `docs/STATUS.md` and `docs/MISTER.md` say how it is
  made and what has been checked.
- The release Pinedra Collection installs: the port's program-only package, `kofneowave-collection-<version>.tar.gz`,
  pinned by its SHA-256 in `build.sh`. It holds the program and `prepare.py`, which checks the player's ROM set.
  Nothing of the ROM set is in it, and no core, driver or library: it runs with Pinedra Collection's.

## This folder

| File | What |
|---|---|
| `VERSION` | The entry's own version, which Pinedra Collection shows |
| `build.sh` | Downloads the pinned package, checks its SHA-256 and writes `source.txt` |
| `run.sh` | Pinedra's start script |
| `prepare.sh` | Checks the player's ROM set with the port's `prepare.py`: Pinedra Collection runs it after the install, `run.sh` for a folder filled by hand |

## Building

`build.sh WORKDIR` (or `./build.sh work kofneowave` from the repository's top) downloads the package and checks it
against the pinned SHA-256. Out: `WORKDIR/kofneowave-mister/` with `run.sh`, `prepare.sh`, `VERSION` and `source.txt`,
for `/media/fat/pinedra/kofneowave/` on the MiSTer. The package stays outside that folder.

## How Pinedra Collection installs and starts it

- **Install game files** takes `kofnw.zip` from the install folder into the game's data folder,
  `games/pinedra/kofneowave`. No BIOS set is needed.
- **The program** comes with the game's engine step: Pinedra Collection downloads the package `source.txt` names,
  checks its SHA-256 and unpacks it into `pinedra/kofneowave/port`. The MiSTer has to be online for this step.
- **The ROM set is checked** right after that (`prepare.sh`): each ROM by its CRC-32, so a set with other file names
  is taken too, written out under MAME's names as `roms/kofnw.zip`. A missing file, one of another revision or the
  Japanese version alone (`kofnwj`) is told there.
- **The core** is `pinedra/vr2core/Pinedra SPEC VR2.rbf` (`ports/vr2core`), shared with the other SPEC VR2 titles.
- **Launch.** The shortcut loads the core as "p_KOF Neowave" (`cores.txt`'s fourth field), and the daemon starts
  `run.sh`. The game runs with the processor at the clock chosen in Settings. It ends with its own status for a core
  that stops answering (6) and one that did not start (7), with the log's last line saying so, and 75 when another
  core was loaded.
- **The port's settings** are in `kofnw.ini` in the data folder, written at the first start; the game's own are in the
  board's test menu (L, R and Strong Punch held for a second).
- **Leaving.** The OSD's Quit to Pinedra Collection, or Start and Select held for two seconds.
- **Delete** removes the data folder and the unpacked program.

## The game data

The player's own: MAME's `kofnw.zip`. The game keeps its settings in the data folder (`kofnw.nvram`).
