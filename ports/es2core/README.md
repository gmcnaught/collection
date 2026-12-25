# Pinedra GPU's core with the OpenGL ES 2 profile

The core for programs that draw with OpenGL ES 2.0 or 1.1, or desktop OpenGL 2.1, and the driver they draw
through: Mesa 21.3.9 with the profile's own Gallium driver. Pinedra GPU's shared core draws OpenGL 1's fixed
pipeline; this one runs fragment shaders. In MiSTer's menu and OSD it is "Pinedra ES2".

- Its source: <https://github.com/catallo/pinedra-gpu>, the core with the macro `PND_ES2` (`doc/SPEC_ES2.md`), the
  driver in `driver/es2`.
- The release this folder pins: `build.sh`'s tag and the SHA-256 of its zip. `VERSION` is the release's date. The
  zip's `SOURCE.txt` names the commits, the compiler and the timing of the core file, and the CI run that built the
  driver.

`build.sh WORKDIR` downloads that zip, checks it and lays its files into `WORKDIR/es2core-mister/`, for
`/media/fat/pinedra/es2core/` on the MiSTer. Nothing is compiled here.

| File | What |
|---|---|
| `Pinedra ES2.rbf` | The core, at 125 MHz |
| `Pinedra ES2 100 MHz.rbf` | The same core at 100 MHz, for a MiSTer that shows wrong pixels or freezes at 125: loaded with Pinedra Collection's GPU clock at 100 MHz |
| `lib/` | Mesa's `libEGL`, `libGLESv2`, `libGLESv1_CM`, `libglapi` and `libdrm`, and `swrast_dri.so`, the driver |
| `splash` | Pinedra's start animation, drawn by this core: a program that a title's start script runs before its own |
| `SOURCE.txt`, `COPYING`, `COPYING.LESSER`, `NOTICE.md`, `licenses/` | What they were built from; GPL 3 (the core), LGPL 3 (the driver), and the licences of Mesa and libdrm |

The folder is shared by the core's titles (`ports/launcher/shared.txt`): the core and its driver reach a player with
the first of them and not before, and once. A title names the core in `ports/launcher/cores.txt`'s fourth field and in
Pinedra Collection's `CORE_FILES`.

## A title's start script

The libraries are found by these variables (`ports/maldita/run.sh`):

```sh
ES2=$PKG/../es2core/lib
export LD_LIBRARY_PATH=$ES2:$PKG/../lib LIBGL_DRIVERS_PATH=$ES2 GALLIUM_DRIVER=pinedra
export EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1
```

Without the core Mesa falls back to drawing in software and shows nothing, so a program should look at `GL_RENDERER`:
it is "Pinedra GPU ES2" on the core. Which of Pinedra Collection's settings the driver reads: `ports/CORES.md`.

The start animation is a program here, because this core's driver plays none. The start script runs it before the
title's own program, after the variables above are set. It takes about 7 seconds, a gamepad's button ends it early,
and with `PND_SPLASH=0`, which `settings.sh` sets when the player turned the animation off, it returns at once:

```sh
[ -f "$PKG/../es2core/splash" ] && "$PKG/../es2core/splash"
```
