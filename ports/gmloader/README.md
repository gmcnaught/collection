# gmloader-next with GameMaker's runner

The program of the GameMaker games on Pinedra GPU's core with the OpenGL ES 2 profile,
[Maldita Castilla](../maldita/) and [Cursed Castilla](../cursedcastilla/): one folder that both share
(`ports/launcher/shared.txt`), `/media/fat/pinedra/gmloader/` on the MiSTer. A game's own folder holds its start
script, which writes gmloader's settings for the game and starts it from here.

- gmloader-next, <https://github.com/gmcnaught/gmloader-next>, commit `c1ea1c1`, GPL 2: the loader for
  GameMaker's Android runner, with its MiSTer layer. Its own blitter is off here, so every GL call reaches Mesa.
- `gmloader-gl-dir.patch`: `GMLOADER_GL_DIR` names the folder of Mesa's libraries, the core's
  ([`es2core`](../es2core/)). Without it gmloader looks for them in its own folder.
- `gmloader-sdl-keymap.patch`: `GMLOADER_JOY_KEYMAP`, the gamepad as a game's keyboard, with SDL's gamepads.
  gmloader-next has it for its own cores' joystick words, which nothing may map on this core. Cursed Castilla sets
  it; without the variable nothing changes.
- `runner.apk`: GameMaker's Android runner (`lib/`: `libyoyo.so`, `libopenal.so`), the file `cursedcastilla.port` of
  PortMaster's port of Cursed Castilla (Ganimoth's),
  <https://github.com/PortsMaster/PortMaster-New/tree/main/ports/cursedcastilla>, at commit `b79eda1`, pinned by its
  SHA-256 in `build.sh`. No game's data is in it.

One runner for both games: Cursed Castilla's data is of GameMaker's bytecode 15, Maldita Castilla's of 14. This
runner reads both. The one in Maldita Castilla's own Android build does not read Cursed Castilla's (it ends in
`VARI_Load`), so it is not used.

```sh
bash ports/gmloader/build.sh work
```

fetches gmloader-next at its commit with its submodules, applies the patches, builds it in its own docker image
(`Dockerfile.gmloader-build`, `MISTER_BUILD=1 MISTER_NATIVE_VIDEO=1`) and downloads the runner. Out:
`work/gmloader-mister/` with `gmloader`, `runner.apk`, `lib/armeabi-v7a/libstdc++.so` (the runner's, found from the
working folder, so a start script starts gmloader from this folder) and gmloader-next's licence,
`LICENSE-gmloader-next.md`.
