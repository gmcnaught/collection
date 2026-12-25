# The Pinedra SPEC VR2 core

The core for the games of the Dreamcast and the NAOMI arcade board whose own program runs on the MiSTer's ARM:
it takes the command words of those machines' graphics chip, the PowerVR2, where Pinedra GPU's core takes OpenGL's.
Such a game needs this core and no driver. In MiSTer's menu and OSD it is "Pinedra SPEC VR2".

- Its repository: <https://github.com/pinedra-collection/pinedra-gpu-spec-vr2>, with the specification, the RTL
  and a self-test for any board.
- The release this folder pins: `build.sh`'s tag and the SHA-256 of its zip. `VERSION` is the core's own version,
  which its OSD shows.

`build.sh WORKDIR` downloads that zip, checks it and takes the core file out as `WORKDIR/vr2core-mister/Pinedra SPEC
VR2.rbf`, for `/media/fat/pinedra/vr2core/` on the MiSTer. The core is not compiled here.

Beside the core it lays the core's adjust program, `adjust.sh` and `adjust.py`: two files of the same repository
(`tools/vr2/`) at a tag of their own, each pinned by its SHA-256 in `build.sh`. A change to the program is a new
tag and a new pin here.

`splash` is the core's start animation for a title whose program has none: the same one Crazy Taxi's ports play. A
title's `run.sh` runs it right before the program, after its own checks, as `ports/gigawing2/run.sh` does. It plays
once after the core was loaded, not with Start animation off in Pinedra Collection, and a button ends it. The game
loads after it, so the start takes about four seconds longer. `splash.c` here is its main program. The animation and
the access to the core are files of [Pinedra's port of the arcade's Crazy Taxi](https://gitlab.com/catallo/crazy-taxi-naomi-port),
pinned in `build.sh` by commit and SHA-256. A port that plays the animation itself needs no line in its `run.sh`.

The folder is shared by the core's titles (`ports/launcher/shared.txt`): the core reaches a player with the first
of them and not before. A title names it in `ports/launcher/cores.txt`'s fourth field and in Pinedra Collection's
`CORE_FILES`. The daemon asks the core for its interface level as it asks every core (the core says 20), writes the
picture's position and the held OSD lines into it and arms Quit to Pinedra Collection. It runs no GPU clock trial.

The core's own clock is an option in its OSD, 133 MHz without a saved choice, then 120, 109 and 100 MHz. For
Pinedra Collection's titles it is set in Settings, General, as GPU clock (SPEC VR2): Pinedra Collection writes the
choice into the titles' settings files (`config/NAME.CFG`, the option word's bits 67:66), which MiSTer's main
program gives the core at its load. Under those titles the OSD does not show the line (from core 0.2.2 on): the
daemon's word that hides the analog video lines takes it out too, so that the clock has one place.

From core 0.2.3 on, with `vga_mode=subcarrier` in `MiSTer.ini` the core puts the colour carrier on the vertical
sync pin, for a board that makes composite and S-Video with an encoder chip of its own (the SuperStation One, where
that is the default): the picture there was black and white before. With every other `vga_mode` the pins are as
they were.

## The picture's width on a CRT

Pinedra Collection's CRT visible area is made by the driver, which this core's games do not draw through: they
fill the whole analog picture. The core narrows its picture itself instead, by its video clock: the width alone,
with all 640 pixels kept, 100 down to 80 percent.

- The value is `vr2_width=` in `settings/all.cfg` (80 to 100, none: the full width). The daemon writes it into the
  core's analog word at every load of this core (the control block's 0x48, bits 24:20: 100 less the value) and
  gives those bits to no other core.
- It is set on the core itself, where its own picture shows it: the row CRT picture width (SPEC VR2) in Pinedra
  Collection's Settings, Display, is there once this folder is on the card. A on it ends Pinedra Collection, and
  the daemon loads the core as "p_SPEC VR2 picture" and starts `adjust.sh` (`ports/launcher/cores.txt`). The
  program draws a test picture with the outermost pixels marked. Left and right change the width, A saves it, B
  leaves it as it was, and Pinedra Collection comes back.
