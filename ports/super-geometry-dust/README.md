# Super Geometry Dust (Turbochop's port)

wermy's twin-stick shooter for the OpenPandora handheld, ported to the Pinedra GPU by Turbochop: his
shim, the patched Pandora program, and an offline installer with the original PND (which the Pandora
repository marks as free to redistribute). Turbochop maintains the port in his own repository, and
Pinedra Collection offers his release as he publishes it, at his request. Nothing of his is built,
changed or carried here.

## Upstream

- <https://github.com/Turbochop/super-geometry-dust-pinedra>, by Turbochop, porting wermy's game.
  Licence: as stated there.
- The release Pinedra Collection installs: the tag in `VERSION` (his tags are dates), its ZIP
  `Super-Geometry-Dust-Pinedra-VERSION.zip` from the release's assets, pinned by its SHA-256 in
  `build.sh`.

## This folder

| File | What |
|---|---|
| `VERSION` | The tag of his release that the catalogue names |
| `build.sh` | Checks the pinned SHA-256 against his release and writes `source.txt` |
| `run.sh` | Pinedra's start script: runs his own `run.sh` where his setup installed the game |

## Building

`build.sh WORKDIR` (or `./build.sh work super-geometry-dust` from the repository's top) asks GitHub's
API for the release named in `VERSION`: the API names each asset's SHA-256 and size, so nothing is
downloaded at build time, and the build stops when GitHub names another SHA-256. Out:
`WORKDIR/super-geometry-dust-mister/` with `run.sh`, `VERSION` and `source.txt`
(`URL SHA256 SIZE SETUP FATVAR`: the ZIP, his setup script inside it, and the variable that tells the
setup where the SD card's top is), for `/media/fat/pinedra/super-geometry-dust/` on the MiSTer.

## How Pinedra Collection installs and starts it

- **Get the game** checks the downloaded ZIP against the pin and unpacks it in `/tmp`.
  Collection runs `Scripts/install_super_geometry_dust.sh` with `SGD_FAT` set to the SD card's top
  and `SGD_DATA` set to the selected game folder. The original SD installation is still found if the
  default drive has changed. Updates use the same folder and keep scores and settings. The previous
  installation goes to `games/pinedra/backups` on that drive. The version note moves with the game.
- **Move** transfers the folder with the scores and settings. **Delete** removes it after confirmation,
  including scores and settings, and removes the installer's two shortcuts if unchanged. The package,
  backups, controller mappings and Pinedra settings stay. The port's standalone uninstall script
  is available separately for players who want to keep scores.
- **Launch.** The core is loaded as "p_Super Geometry Dust" (his setname). `cores.txt` names it with
  this folder's `run.sh`, and the daemon looks there before `cores.d`, so his shortcut and Pinedra
  Collection's launch both get Pinedra's handling: the display settings and the OSD's Quit to Pinedra
  Collection.
- **`run.sh`** uses the original launcher on SD. For a moved installation it reads `settings.sh`
  and runs a verified copy of the program and two libraries from temporary memory. The game reads
  assets and writes scores on the selected drive. This also works on a drive mounted with `noexec`.
  When updating the ZIP pin, verify the installed program and library digests in `run.sh` as well.
- **Settings.** Analog video, Vertical sync (on by default) and Frame rate; no Resolution row, since
  his game picks its own window.

## The game data

None of the player's: the game comes with his release.

## Credits

The game is wermy's; the Pinedra port and its installer are Turbochop's work. Report problems with the
game itself in his repository.
