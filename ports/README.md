# The catalogue

Every title Pinedra Collection offers, the engine that runs it, and where its data comes from. Each
folder here holds a title's recipe: `build.sh` clones the engine's upstream at a pinned commit or tag,
applies the patches in the folder and builds it in the `pinedra-arm` container; `run.sh` starts it on the
MiSTer with the player's settings (`ports/launcher/settings.sh`). A title by someone else has only its
pin: the release and its SHA-256, which Pinedra Collection downloads from its author when a player
installs it.

| Title (Collection's id) | Folder | Engine, pinned | Game data |
|---|---|---|---|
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
| Ikaruga (`ikaruga`) | `ikaruga` | hust's port, its release (`VERSION`, SHA-256 in `build.sh`) | your copy: the arcade's GD-ROM (MAME's `ikaruga` set) |
| Under Defeat (`underdefeat`) | `underdefeat` | hust's port, its release | your copy: the arcade's GD-ROM (MAME's `undefeat` set) |
| Super Geometry Dust (`super-geometry-dust`) | `super-geometry-dust` | Turbochop's port, its release | free: comes with the port |
| [Abuse](abuse/) (`abuse`) | `abuse` | metinc/abuse 1.0.9 (`fc0aa17`) | Get the game downloads the data from the upstream release |
| Tyrian (`tyrian`) | `tyrian` | OpenTyrian (commit `26e40a2`) | freeware: Get the game downloads Tyrian 2.1, or your copy of Tyrian 2000 (GOG) |
| Voodoo Lights (`voodoo-lights`) | `voodoo-lights` | Voodoo Lights 1997 (its sources as released), a Glide shim of ours. | the author's textures: Get the game downloads them from the CD's archive |
| [Homeworld](homeworld/) (`homeworld`) | `homeworld` | Gardens of Kadesh (commit `0b843e9a`) | your copy (the Homeworld Remastered Collection's classic game, or a CD version at 1.05) |
| [Celeste](celeste/) (`celeste`) | `celeste` | the game's own FNA build on Mono 6.12 (`6.12.0.200`), FNA3D 21.03, FAudio 21.03.05, FMOD 1.10.14; on the ES2 profile's core. Built by hand, not in the CI | your copy: itch.io's Linux download |

The music player's visualizer is in `projectm` (projectM 2.2.1, `v2.2.1`).

"Your copy" means the game's own files from a copy you own: Pinedra Collection installs them from its
install folder (a GOG setup file, the game's folder, a disc image). Nothing of a commercial game is in
this repository or in Pinedra GPU's package.

## A folder

| File | What |
|---|---|
| `build.sh WORKDIR` | The upstream at its pin, the patches, the build; out: `WORKDIR/<title>-mister/` |
| `*.patch` | Our changes to the upstream, under the upstream's licence |
| `run.sh` | The start script on the MiSTer (the data's folder, the settings, the pad's keys) |
| `VERSION` | The port's own version, which Pinedra Collection shows and compares for its updates |
| `README.md` | What the port changes and why |
