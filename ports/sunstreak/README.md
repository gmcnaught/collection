# Sunstreak

sukoshi1507's own arcade racer (2026), a game for the browser, in their native port for the Pinedra GPU: eight
worlds against the clock, a Grand Tour with eight routes, rival races, sprints against a ghost and five bonus
games. The game's rules and screens stay in JavaScript, which quickjs-ng runs. The road, the sprites and the
synthesizer are C. The picture is drawn in software and handed to SDL2's renderer as a texture each frame, which
SDL2's OpenGL renderer draws with the Pinedra driver.

## Upstream

- The port: <https://github.com/sukoshi1507/sunstreak-pinedra>, commit `c38d44a8` (release v1.0.1). No licence is
  stated yet.
- quickjs-ng: <https://github.com/quickjs-ng/quickjs>, commit `f7a7f074`, MIT. `build.sh` puts its licence beside
  the programs.

No patches: the port's source is built as it is.

## This folder

| File | What |
|---|---|
| `build.sh` | Clones both at their pins and builds the two programs |
| `run.sh` | The start script |
| `title.png` | The game's title screen, for its page in Pinedra Collection (the author's own picture) |
| `VERSION` | The port's version |

## Building

```sh
./build.sh work sunstreak             # from the repository's top: the runtime, Pinedra Collection, this port
bash ports/sunstreak/build.sh work    # this port alone, once work/runtime/ is there
```

The resolution is fixed at compile time, so the same source gives two programs: `sunstreak` (320 x 200) and
`sunstreak-hd` (640 x 360). Out: `WORKDIR/sunstreak-mister/`, for `/media/fat/pinedra/sunstreak/`. They need
libc, libm, libpthread and SDL2.

## On the MiSTer

One entry in Pinedra Collection for both editions. Get the game downloads both zips from the port's release, checks
their SHA-256 and takes four files out of each (`game.js`, `game.dat.gz`, `audio.dat.gz`, `sizes.dat.gz`) into the
data folder, `/media/fat/games/pinedra/sunstreak/` unless the player moved it:

| Edition | Picture | Files | Zip |
|---|---|---|---|
| 4:3 | 320 x 200 | `sd/` | `SUNSTREAK-1.0.1-MiSTer-SD.zip` |
| 16:9 | 640 x 360 | `hd/` | `SUNSTREAK-1.0.1-MiSTer-HD.zip` |

The program and start script in those zips belong to the port's standalone package and are not used. The scores
and settings (`sunstreak.json`) and up to eight ghosts lie beside the two folders, and both editions use them.

**A new version changes the programs and the files together:** the commit in `build.sh`, `VERSION`, and the two
entries in `install.c`'s `DEMOS`.

- **Resolution** is the screen's size, 640 x 480 without a setting, and it picks the edition (`run.sh`): a 16:9
  size starts `sunstreak-hd`, any other size `sunstreak`, so the picture fills the screen either way. Pinedra
  Collection offers one size for each, 640 x 480 and 640 x 360. `SUNSTREAK_EDITION=sd` or `hd` in the
  environment names one whatever the size. Soft Display in the game's menu smooths the enlarged picture.
- **Vertical sync** is on by default. **Show FPS** is the driver's counter. There is no Textures row: the game has
  one texture, its whole picture.
- **Controller:** the left stick or the D-pad steers, A or R is the gas, B, X or L the brake, Start pauses, Select
  goes back.
- **Music Player:** not supported. The music is notes for the game's own synthesizer, not audio files.
