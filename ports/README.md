# The catalogue

Every title Pinedra Collection offers, the engine that runs it, and where its data comes from. Each
folder here holds a title's recipe: `build.sh` clones the engine's upstream at a pinned commit or tag,
applies the patches in the folder and builds it in the `pinedra-arm` container; `run.sh` starts it on the
MiSTer with the player's settings (`ports/launcher/settings.sh`). A title by someone else has only its
pin: the release and its SHA-256, which Pinedra Collection downloads from its author when a player
installs it. A title whose program is the game's own code has only its pin too, and a start script: its
program is released in a repository of its own, and Pinedra Collection unpacks that release into its own
folder for the game (`crazytaxi/README.md` describes the pattern).

| Title (Collection's id) | Folder | Engine, pinned | Game data |
|---|---|---|---|
| Pilotwings 64 (`pilotwings64`) | `pilotwings64` | [Turbochop's native port](https://github.com/Turbochop/pilotwings64-pinedra) 0.1.2 | your US Nintendo 64 cartridge dump (.z64, .v64 or .n64) |
| Quake (`quake`) | `quake` | QuakeSpasm 0.97.0 (tag `quakespasm-0.97.0`) | your copy (GOG, Steam), or the shareware episode: Get the demo downloads it |
| Quake Armagon (`armagon`) | `quake` | the same | your copy (comes with Quake on GOG and Steam) |
| Quake Dissolution (`dissolution`) | `quake` | the same | your copy (comes with Quake) |
| Quake II (`q2`) | `quake2` | Yamagi Quake II 8.60 (`QUAKE2_8_60`) | your copy, or the demo that comes with Pinedra GPU |
| Q2 Reckoning (`reckoning`) | `quake2` | the same, xatrix `XATRIX_2_17` | your copy (comes with Quake II) |
| Q2 Ground Zero (`groundzero`) | `quake2` | the same, rogue `ROGUE_2_16` | your copy (comes with Quake II) |
| Quake III Arena (`q3`) | `quake3` | ioquake3 (commit `3ef30e75`) | your copy, or the demo: Get the demo downloads it |
| Q3 Team Arena (`teamarena`) | `quake3` | the same | your copy |
| Doom (`doom`) | `doom` | PrBoom+ 2.6.66 (`v2.6.66`) | your copy, or the shareware episode: Get the demo downloads it |
| Doom II (`doom2`) | `doom` | the same | your copy |
| Doom Plutonia (`plutonia`) | `doom` | the same | your copy (Final Doom) |
| Doom TNT (`tnt`) | `doom` | the same | your copy (Final Doom) |
| Hexen (`hexen`) | `hexen` | dsda-doom 0.25.6 (`v0.25.6`) | your copy (Heretic + Hexen: the DOS version's HEXEN.WAD) |
| Hexen Deathkings (`deathkings`) | `hexen` | the same | your copy (comes with Hexen) |
| Heretic (`heretic`) | `hexen` | the same | your copy, or the shareware episode: Get the demo downloads it |
| Duke Nukem 3D (`duke3d`) | `duke3d` | EDuke32 (commit `d4bf1af2`) | your copy, or the shareware episode: Get the demo downloads it |
| Tomb Raider (`openlara`) | `openlara` | OpenLara (commit `3b268ca4`) | your copy (GOG, Steam, or the CD) |
| Cave Story (`cavestory`) | `cavestory` | NXEngine-evo (commit `decfe24`) | freeware: Get the game downloads it |
| GLExcess (`glexcess`) | `glexcess` | GLExcess 1.0 (its source release) | free: Get the game downloads its textures and soundtrack |
| Marvel vs. Capcom 2 (`mvc2`) | `mvc2` | gibletto's port, its release (`VERSION`, SHA-256 in `build.sh`) | your copy: the arcade's ROM set or the USA Dreamcast disc |
| Capcom vs. SNK 2 (`cvs2`) | `cvs2` | gibletto's port, its release | your copy: the arcade's GD-ROM or the Japanese Dreamcast disc |
| Ikaruga (`ikaruga`) | `ikaruga` | hust's port for the SPEC VR2 core, its release (`VERSION`, SHA-256 in `build.sh`) | your copy: the arcade's GD-ROM (MAME's `ikaruga` set) |
| Under Defeat (`underdefeat`) | `underdefeat` | hust's port for the SPEC VR2 core, its release | your copy: the arcade's GD-ROM (MAME's `undefeat` set) |
| Touhou 6 (`th06`) | `th06` | kimchiman52's port, its release (`VERSION`, SHA-256 in `build.sh`) | your copy: the Windows game, version 1.02h |
| Touhou 7 (`th07`) | `th07` | kimchiman52's port, its release | your copy: the Windows game, version 1.00b |
| Animal Crossing (`animalcrossing`) | `animalcrossing` | kimchiman52's port, its release | your copy: the USA GameCube disc's image |
| [Power Stone 2](powerstone2/) (`powerstone2`) | `powerstone2` | kimchiman52's port for the SPEC VR2 core, its release (`VERSION`, SHA-256 in `build.sh`) | your copy: the USA Dreamcast disc's image (T-1211N, version 1.000) |
| Super Geometry Dust (`super-geometry-dust`) | `super-geometry-dust` | Turbochop's port, its release | free: comes with the port |
| [Abuse](abuse/) (`abuse`) | `abuse` | metinc/abuse 1.0.9 (`fc0aa17`) | Get the game downloads the data from the upstream release |
| Tyrian (`tyrian`) | `tyrian` | OpenTyrian (commit `26e40a2`) | freeware: Get the game downloads Tyrian 2.1, or your copy of Tyrian 2000 (GOG) |
| Voodoo Lights (`voodoo-lights`) | `voodoo-lights` | Voodoo Lights 1997 (its sources as released), a Glide shim of ours. | the author's textures: Get the game downloads them from the CD's archive |
| [MDK](mdk/) (`mdk`) | `mdk` | [MDK SDL](https://github.com/nautilusbits/mdk-sdl) (`367cc6fc`) from [asturur's fork](https://github.com/asturur/mdk-sdl) with MiSTer patches | your copy (GOG setup or installed game folder) |
| [Dark Forces](darkforces/) (`darkforces`) | `darkforces` | [The Force Engine](https://github.com/asturur/TheForceEngine/tree/pinedra-mister) (`3b63814d`) | your installed PC game |
| [Maldita Castilla](maldita/) (`maldita`) | `maldita` | gmloader-next (commit `c1ea1c1`), the game's Android build; on the ES2 profile's core | freeware: Get the game downloads it from the game's MiSTer release (v0.4.2) |
| [Cash Cow DX](cashcowdx/) (`cashcowdx`) | `cashcowdx` | Godot 4.3 with [gmcnaught's port](https://github.com/gmcnaught/cash.cow.dx-mister)'s changes | your copy of the GOG release: `CashCowDX.pck`, one version (SHA-256 in `config/install.c`) |
| [Homeworld](homeworld/) (`homeworld`) | `homeworld` | Gardens of Kadesh (commit `0b843e9a`) | your copy (the Homeworld Remastered Collection's classic game, or a CD version at 1.05) |
| [Crazy Taxi](crazytaxi/) (`crazytaxi`) | `crazytaxi` | Pinedra's ports of the arcade game and the Dreamcast game for the SPEC VR2 core, their releases (SHA-256 in `build.sh`) | your copy: the arcade's ROM set and the NAOMI BIOS set (MAME's `crzytaxi.zip` and `naomi.zip`), or your European Dreamcast disc's image |
| [Giga Wing 2](gigawing2/) (`gigawing2`) | `gigawing2` | Tourniquet's port of the arcade game for the SPEC VR2 core, its release (SHA-256 in `build.sh`) | your copy: the arcade's ROM set (MAME's `gwing2.zip`) |
| [Chaos Field](chaosfield/) (`chaosfield`) | `chaosfield` | hust's port for the SPEC VR2 core, its release (`VERSION`, SHA-256 in `build.sh`) | your copy: the arcade's GD-ROM (MAME's `cfield` set) |
| [Virtua Tennis 2](virtuatennis2/) (`virtuatennis2`) | `virtuatennis2` | Tourniquet's port of the arcade game for the SPEC VR2 core, its release (`VERSION`, SHA-256 in `build.sh`) | your copy: the arcade's GD-ROM (MAME's `vtennis2` set) |
| [Border Down](borderdown/) (`borderdown`) | `borderdown` | hust's port for the SPEC VR2 core, its release (`VERSION`, SHA-256 in `build.sh`) | your copy: the arcade's GD-ROM (MAME's `bdrdown` set) |
| [Zero Gunner 2](zerogunner2/) (`zerogunner2`) | `zerogunner2` | Tourniquet's port of the arcade game for the SPEC VR2 core, its release (SHA-256 in `build.sh`) | your copy: the arcade's ROM set (MAME's `zerogu2.zip`) |
| [KOF Neowave](kofneowave/) (`kofneowave`) | `kofneowave` | Tourniquet's port of the arcade game for the SPEC VR2 core, its release (SHA-256 in `build.sh`) | your copy: the arcade's ROM set (MAME's `kofnw.zip`) |

The music player's visualizer is in `projectm` (projectM 2.2.1, `v2.2.1`). The core that Crazy Taxi's two versions,
Giga Wing 2, Chaos Field, Border Down, Zero Gunner 2, KOF Neowave, Virtua Tennis 2, Power Stone 2, Ikaruga and Under Defeat run on is in [`vr2core`](vr2core/) (the Pinedra SPEC VR2 core, its release pinned by SHA-256).
Maldita Castilla's is in [`es2core`](es2core/) (Pinedra GPU with the OpenGL ES 2 profile and its driver, pinned the same way).

A title on a core other than the shared one: [`CORES.md`](CORES.md) says how Pinedra Collection handles the
cores, which settings reach which of them, and what such a title needs.

"Your copy" means the game's own files from a copy you own: Pinedra Collection installs them from its
install folder (a GOG setup file, the game's folder, a disc image). Nothing of a commercial game is in
this repository or in Pinedra GPU's package.

## A folder

| File | What |
|---|---|
| `build.sh WORKDIR` | The upstream at its pin, the patches, the build; out: `WORKDIR/<title>-mister/` |
| `*.patch` | Our changes to the upstream, under the upstream's licence |
| `run.sh` | The start script on the MiSTer (the data's folder, the settings, the pad's keys) |
| `buttons.txt` | Optional: the game's own names for the pad's buttons in MiSTer's button dialog (below) |
| `VERSION` | The port's own version, which Pinedra Collection shows and compares for its updates |
| `README.md` | What the port changes and why |

## The buttons' names

A title may name the pad's buttons as the game uses them. MiSTer's button dialog (OSD, Define buttons) then
asks for those names in place of A, B, X and Y. The file is `buttons.txt` in the title's folder, and
`build.sh` puts it into the package beside `run.sh`. Cave Story's:

```
# Pinedra's button, then the game's name for it
A       Fire
B       Jump
X       Map
Y       Inventory
L       Previous weapon
R       Next weapon
Select  Enter
Start   Menu
L2      -
R2      -
L3      -
R3      -
```

- The buttons on the left are Pinedra's twelve: A, B, X, Y, L, R, Select, Start, L2, R2, L3 and R3. They are
  the buttons a game gets from the driver's SDL or from the core's input ring, under the same names.
- A name has up to 20 characters. Letters, digits, spaces and plain punctuation are fine. The characters
  `, " < > & | ;` are not.
- `-` is for a button the game doesn't use. The dialog skips it.
- A button without a line keeps its standard name.
- A line that starts with `#` is a comment.
- A file with a mistake is left out as a whole, and the daemon's log says which line is wrong. The title
  then has the standard names.

The buttons keep their places. MiSTer maps each named button to the controller's button of its standard
name, as it does without the file, and a controller map a player saved before stays valid.

What Pinedra Collection does with the file: the title's entry in the MiSTer menu becomes an entry of the
arcade kind, `Name.mra` in place of the shortcut `Name.mgl`, because that is the kind MiSTer takes button
names from. It starts the game the same way. MiSTer looks for such an entry's core in a folder `cores`
beside it, so Pinedra Collection keeps a copy of the core there. MiSTer also reads the section `[arcade]`
of `MiSTer.ini` for such an entry. A player who has that section is asked once whether Pinedra Collection
may add lines to `MiSTer.ini` that keep the title's settings as they are (`ports/config/README.md`).

Where it does not apply:

- A game that reads the controllers from Linux itself. The dialog's mapping does not reach such a game, so
  its buttons must not be named there.
- A port with its own MiSTer main program. Its shortcut stays as it is.
- A menu folder that the player put inside another of the menu's folders (Settings, General, Menu folder).
  MiSTer would look for the core in that other folder, so these titles keep their shortcuts and the
  standard names there.
