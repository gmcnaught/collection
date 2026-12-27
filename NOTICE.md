# Third-party notices

Pinedra Collection's own code in this repository is under the Mozilla Public License 2.0 (`LICENSE`).
This file lists what comes from elsewhere. The licence texts travel with the builds: each recipe copies
its upstream's licence next to the program, and every Pinedra Collection release carries them in
`/media/fat/pinedra/licenses/` together with a sources tarball of everything it was built from.

## The engines (built by the recipes in `ports/`)

Each recipe clones the upstream project at the commit or tag it pins and applies the patches in its
folder. The patches are changes to those projects and are under the same licence as the project.

| Title | Engine | Upstream | Licence |
|---|---|---|---|
| Quake and its mission packs | QuakeSpasm 0.97.0 | github.com/sezero/quakespasm | GPL 2 |
| Quake II and its mission packs | Yamagi Quake II 8.60 | github.com/yquake2 | GPL 2 |
| Quake III Arena, Team Arena | ioquake3 | github.com/ioquake/ioq3 | GPL 2 |
| Doom, Doom II, Final Doom | PrBoom+ 2.6.66 | github.com/coelckers/prboom-plus | GPL 2 |
| Hexen, Deathkings, Heretic | dsda-doom 0.25.6 | github.com/kraflab/dsda-doom | GPL 2 |
| Duke Nukem 3D | EDuke32 | voidpoint.io/terminx/eduke32 | GPL 2, and the Build engine's licence (BUILDLIC.TXT, Ken Silverman: free copies only) |
| Tomb Raider | OpenLara | github.com/XProger/OpenLara | BSD 2-Clause |
| Abuse | Abuse 1.0.9 | github.com/metinc/abuse | Mixed per upstream COPYING, including GPL 2 or later, WTFPL and public domain code. toml11 under MIT. |
| Maldita Castilla, Cursed Castilla | gmloader-next | github.com/gmcnaught/gmloader-next | GPL 2. GameMaker's Android runner beside it comes from PortMaster's port of Cursed Castilla (github.com/PortsMaster/PortMaster-New), as it distributes it |
| Cursed Castilla's data patch | xdelta 3.0.11, and PortMaster's patch.xdelta | github.com/jmacd/xdelta, github.com/PortsMaster/PortMaster-New | xdelta: GPL 2, its liblzma: public domain. The patch as PortMaster distributes it |
| Donut Dodo | Godot 3.5.2 with FRT 2.1.0 | github.com/godotengine/godot, github.com/efornara/frt | MIT |
| Cash Cow DX | Godot 4.3 with gmcnaught's port | github.com/godotengine/godot, github.com/gmcnaught/cash.cow.dx-mister | MIT (Godot, and the port's code here: `ports/cashcowdx/LICENSE`); GPL 3 (the port's script patches, which `build.sh` downloads) |
| Plants vs. Zombies | PvZ-Portable 0.2.7 in nullptr97j's fork, with libopenmpt 0.7.13, fmt 11.2.0, miniz and stb_image | github.com/wszqkzqk/PvZ-Portable, github.com/nullptr97j/PvZ-PortMaster, github.com/OpenMPT/openmpt, github.com/fmtlib/fmt | LGPL 3; its framework: PopCap Games Framework License 1.1. libopenmpt: BSD 3-Clause; fmt, miniz and stb_image: MIT. This product includes portions of the PopCap Games Framework, © 2005-2009 PopCap Games, Inc. All rights reserved. (http://popcapframework.sourceforge.net/) |
| Cave Story | NXEngine-evo | github.com/nxengine/nxengine-evo | GPL 3 |
| GLExcess | GLExcess 1.0, with freeglut 2.8.1's shapes | glexcess.com | GPL 2; freeglut: X11 licence |
| Voodoo Lights | Sérgio Duarte's screensaver of 1997, its sources as released | discmaster.textfiles.com (the CD "The Best of Down Under Games") | as stated there |
| Sunstreak | sukoshi1507's port of their own game, with quickjs-ng | github.com/sukoshi1507/sunstreak-pinedra, github.com/quickjs-ng/quickjs | none stated yet for the game and its port; quickjs-ng: MIT |
| MDK | MDK SDL with the MiSTer port | github.com/nautilusbits/mdk-sdl (built from the github.com/asturur/mdk-sdl fork) | GPL 3 |
| Dark Forces | The Force Engine with the MiSTer port | github.com/asturur/TheForceEngine (pinedra-mister) | GPL 2. Droid Sans, Droid Sans Mono and Open Sans fonts under Apache 2.0. Noto Sans under SIL OFL 1.1. |
| Homeworld | Gardens of Kadesh, the HomeworldSDL fork of Relic's source | gitlab.com/gardens-of-kadesh/gardens-of-kadesh | Relic End-User License Agreement (non-commercial use only), MIT on top for contributed code |
| Homeworld's cutscenes | FFmpeg 7.1.1 (Bink's demuxer and decoders, libswscale; shared libraries in the package's lib/) | ffmpeg.org | LGPL 2.1 or later |
| The music player's visualizer | projectM 2.2.1 and its presets | github.com/projectM-visualizer/projectm | LGPL 2.1 (the presets come with projectM; their individual authors' terms are not all stated) |

The engines link against the Pinedra driver's OpenGL library (`libGL.so.1`), the platform's system
library, under the GNU Lesser General Public License, version 3 (github.com/catallo/pinedra-gpu).

## Ports by others (referenced, not included)

| Title | Port | Where | Licence |
|---|---|---|---|
| Marvel vs. Capcom 2 | gibletto's | github.com/gibletto/mvc2-naomi-dc | AGPL 3 |
| Capcom vs. SNK 2 | gibletto's | github.com/gibletto/cvs2-naomi-dc | AGPL 3 |
| Super Geometry Dust | Turbochop's port of wermy's game | github.com/Turbochop/super-geometry-dust-pinedra | as stated there |
| Pilotwings 64 | Turbochop's port, on the pw64 decompilation by Garrett Smith and contributors | github.com/Turbochop/pilotwings64-pinedra | MIT for the decompilation |
| Lumines and Lumines II | Tourniquet's ports of the PSP games, decompiled | gitlab.com/DecompRecomp/lumines-recomp | as stated there |
| Crazy Taxi, the arcade game | Pinedra's port for the SPEC VR2 core | gitlab.com/catallo/crazy-taxi-naomi-port | as stated there |
| Giga Wing 2 | Tourniquet's port for the SPEC VR2 core | gitlab.com/DecompRecomp/gigawing2-recomp | as stated there |
| Zero Gunner 2 | Tourniquet's port for the SPEC VR2 core | gitlab.com/DecompRecomp/zerogunner2-recomp | as stated there |
| KOF Neowave | Tourniquet's port for the SPEC VR2 core | gitlab.com/DecompRecomp/kofnw-recomp | as stated there |
| Virtua Tennis 2 | Tourniquet's port for the SPEC VR2 core | gitlab.com/DecompRecomp/vtennis2-recomp | as stated there |
| Chaos Field | hust's port for the SPEC VR2 core | archive.org/details/chaosfield-mister | AGPL 3 |
| Virtua Fighter 4 - Final Tuned (Pinedra Edition) | Tourniquet's port for the SPEC VR2 core | gitlab.com/DecompRecomp/vf4ft-recomp | as stated there |
| Border Down | hust's port for the SPEC VR2 core | archive.org/details/borderdown-mister | AGPL 3 |
| Crazy Taxi, the Dreamcast game | Pinedra's port for the SPEC VR2 core, on the crazy-taxi-decomp project's decompilation | gitlab.com/catallo/crazy-taxi-dreamcast-port | as stated there |
| Power Stone 2 | kimchiman52's port for the SPEC VR2 core, on Subarasheese's powerstone2-decomp and its native port; it holds the Sonic Adventure decompilation's SH-4 maths library (used with its author's permission to that project) and code made from the game's program file | github.com/kimchiman52/powerstone2-mister | no licence stated (the decompilation, the SPEC VR2 port kit it builds on) |

The catalogue pins each tested release by its SHA-256. Pinedra Collection downloads it from its author's
repository when a player installs the game.

The Pinedra SPEC VR2 core, which Crazy Taxi's two versions, Giga Wing 2, Zero Gunner 2, KOF Neowave, Virtua Tennis 2, Virtua Fighter 4 FT, Chaos Field, Border Down, Ikaruga, Under Defeat and Power Stone 2 run on, comes with Pinedra Collection's release as its own
repository releases it (github.com/pinedra-collection/pinedra-gpu-spec-vr2, the core file pinned by SHA-256 in
`ports/vr2core`), under that repository's terms.

Pinedra GPU's core with the OpenGL ES 2 profile, which Maldita Castilla, Cursed Castilla, Donut Dodo and Plants vs. Zombies run on, comes
with its driver as a release of its own (pinned by SHA-256 in `ports/es2core`): the core under GPL 3, the driver under
LGPL 3, Mesa 21.3.9 around it mostly under MIT. Source: github.com/catallo/pinedra-gpu.

## Pinedra Collection's own components

| Component | Licence |
|---|---|
| innoextract (GOG's setup files) | zlib |
| lhasa (LHA archives) | ISC |
| 7-Zip's 7zr (7z archives) | LGPL 2.1 |
| stb_image, stb_image_write, stb_truetype | MIT or public domain |
| DejaVu fonts | Bitstream Vera licence, public domain changes |
| libogg, libvorbis (Abuse music cache and cdrip, a CD image's music as Ogg) | BSD 3-Clause |
| Mozilla's CA certificate list, as the curl project extracts it (`pinedra/cacert.pem`) | MPL 2.0 |

## The runtime dev bundle (`runtime.lock`)

SDL2 2.30.9 (with Pinedra's video, input and audio drivers), SDL2_image, SDL2_mixer (with minimp3 and
stb_vorbis), sdl12-compat, SDL_mixer 1.2, OpenAL Soft, Mesa GLU's tessellator, libogg and libvorbis, under
their licences (zlib, LGPL 2 for OpenAL Soft, SGI Free Software License B for GLU, BSD for the rest); the
texts are in the bundle's `licenses/`. The bundle's libGL.so.1 is a link stub of the Pinedra driver.

## What Pinedra Collection downloads for a player

- **Shareware and freeware game data**, from the hosts the catalogue names (id Software's archives on
  a mirror, the Internet Archive, the games' own sites), each checked by SHA-256 and kept with its own
  licence file: the shareware episodes of Quake, Doom, Heretic and Duke Nukem 3D, the Quake III Arena
  demo, Cave Story (freeware), Maldita Castilla (freeware, Locomalito's, CC BY-NC-ND 4.0), GLExcess's textures and
  soundtrack.
- **The EAWPats instrument set** for MIDI music (Doom's games, Duke Nukem 3D), from Gentoo's mirrors, the
  first time a MIDI game or tune plays. EAWPats is free to use and pass on but not to sell; some of its
  instruments are derived from Gravis patches, whose own terms are unclear. Pinedra does not host it.
- **Quake II's demo** comes with Pinedra GPU's package (id Software's demo licence: free copies with
  its licence beside them).
- **Voodoo Lights' five textures** (the draft above), from discmaster.textfiles.com's archive of the CD
  it came on, each checked by SHA-256. They are the author's, license as stated there.
- **Sunstreak's files** (its rules, pictures, music and sounds), from its author's release on GitHub, checked by
  SHA-256.
Commercial game data is never included or downloaded: it comes from the player's own copy.

## The logo and the name

The Pinedra logo, its palette and the name are not under the code's licence: `assets/branding/BRAND.md`.
