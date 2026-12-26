# Lumines II (Tourniquet's port)

Q Entertainment's puzzle game for the PSP, Lumines II (ULUS10183), decompiled to C++ and built for the ARM. The port:
<https://gitlab.com/DecompRecomp/lumines-recomp>. The release Pinedra Collection installs is its program-only package,
`lumines2-collection-<version>.tar.gz`, of the release `VERSION` names, pinned by its SHA-256 in `build.sh`. It holds the program
(`lumines2`) and the licences. Nothing of the disc's music and pictures is in it.

| File | What |
|---|---|
| `VERSION` | The port's release that is pinned, which Pinedra Collection shows |
| `build.sh` | Downloads the pinned package, checks its SHA-256 and writes `source.txt` |
| `run.sh` | Pinedra's start script, which passes the player's settings on |
| `osd.txt` | The game's own lines in MiSTer's OSD |

## How Pinedra Collection installs and starts it

- **Install game files** takes the player's disc image, `.iso` or `.cso`, by the disc's own number (ULUS10183), whatever its name.
- **The program** is downloaded with the game's engine step, checked by its SHA-256 and unpacked into `pinedra/lumines2/port`.
- **The core** is the shared one, Pinedra GPU's; the game draws through its OpenGL driver.
- **Unlocks**: the OSD's page of that name gives all skins, stages or characters, or everything. The page Lock everything again
  takes them back. The game asks the driver once a picture (`pnd_gl_osd_pressed`); what was chosen before there is a player
  waits for one. On a core without such lines the game runs and the pages are missing.
- **Saves** are in the game's data folder, `save/`.
- **Leaving.** The OSD's Quit to Pinedra Collection.

## Building

`build.sh WORKDIR` (or `./build.sh work lumines2` from the repository's top) downloads the package and checks it. Out:
`WORKDIR/lumines2-mister/`, for `/media/fat/pinedra/lumines2/`. The package stays outside that folder.
