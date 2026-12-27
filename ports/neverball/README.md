# Neverball

Neverball 1.6.0 (GPL 2): tilt the floor to roll a ball through a level to its goal, collecting coins
before the time runs out. It runs on Pinedra GPU's core with the OpenGL ES 2 profile, not on the shared
GL core: the game's own OpenGL ES 1.1 build, through Mesa with the ES2 profile's driver.

## Upstream

- Neverball, <https://github.com/Neverball/neverball>, tag `neverball-1.6.0` (commit `16945b8`), with two patches:
  - `es1-context.patch`: the build for OpenGL ES 1.1 asks SDL for an OpenGL ES 1.1 context. Without it SDL makes a
    desktop OpenGL one, where `glOrthof` and `glClipPlanef` do nothing: no menus, and reflections not cut at the floor.
  - `dpad.patch`: the D-pad is the left stick, all the way. The game reads a gamepad's sticks and buttons only, so a
    pad without a stick could not choose anything in the menus.
- Licence: GPL 2 or later for the code; the data's pieces under their free licences (`LICENSE.md` and
  `doc/legal/` of the upstream, copied into the package as `LICENSE-Neverball.md` and `licenses-Neverball/`).

## Building

```sh
bash ports/neverball/build.sh work    # once work/runtime/ is there (./build.sh work neverball)
```

Besides the patches, `build.sh` needs three things for OpenGL ES 1.1:

- `include/GL/gl.h` includes `<GLES/gl.h>`: the game includes `<GL/gl.h>` on Linux and switches to its
  ES code when the header defines `GL_VERSION_ES_CM_1_0` (`share/glext.h`).
- `-DglPointParameterf_=glPointParameterf`: 1.6.0's ES mapping lacks that one name.
- `-DGL_GENERATE_MIPMAP_SGIS=GL_GENERATE_MIPMAP`: the game asks for mipmaps only when that name is
  defined, which ES 1.1's headers do not do. Without mipmaps a level's picture took 25 % longer on the ES2
  core (texture cache misses).

SDL2_ttf, FreeType and libjpeg are linked in; SDL2 comes from Pinedra's runtime (`pinedra/lib`), OpenGL ES 1.1 from
the core's folder (`pinedra/es2core/lib`), libvorbisfile and libpng from the MiSTer. The levels (`.sol`) are compiled from the maps by the game's `mapc`,
built for the build machine. The package holds the data less the maps' sources and Neverputt's courses
(118 MB).

## On the MiSTer

The game is free and its data is in the package, so Pinedra Collection offers it without any files of the player's.
`run.sh` takes the driver from the core's folder ([`es2core`](../es2core/)), runs the driver in a thread on the second
CPU (`PND_ES2_THREAD=1`) and writes Pinedra Collection's settings into the game's `neverballrc`: Resolution (640 x 480
by default), Vertical sync and Show FPS (the game's own counter). Settings, replays and high scores are in the game's
data folder, in `.neverball/`.

The gamepad, by the names on a Super Nintendo pad: the left stick or the D-pad tilts the floor, the right stick or L
and R turn the camera, X changes the camera's view, B confirms, A goes back, Start pauses. The first start asks for a
player's name.

Measured on a DE10-Nano on 2026-12-27 with the ES2 core's release of 2026-12-26 and its driver, 640 x 480, vertical
sync on: level 1 of Neverball Easy, 10 s of play, 59.8 pictures a second (99 % of them within 17.9 ms). The title
screen's fly-by goes at 28 to 38 a second.
