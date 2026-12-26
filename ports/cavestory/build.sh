#!/bin/bash
# build.sh - Cave Story through NXEngine-evo for the MiSTer, drawing with the Pinedra GPU through the
# ports' runtime. Builds in the pinedra-arm docker image (the build container), on the build server,
# after the runtime has been built in the same WORKDIR:
#
#     ports/cavestory/build.sh WORKDIR
#
# The engine is NXEngine-evo (github.com/nxengine/nxengine-evo, GPL-3.0) at commit decfe24 (2.6.5
# and 77 commits after it): a rewrite of Studio Pixel's 2004 game that reads the original's data. It
# draws through SDL2's renderer, which SDL2's OpenGL renderer turns into GL calls for the Pinedra
# driver (the first game on that path). With the runtime's SDL2, SDL2_mixer and SDL2_image, and the
# image's libpng (the MiSTer has libpng16 in /usr/lib); without libjpeg, which the engine asks for
# and doesn't use. The patch (nxengine-evo-pinedra.patch): the size Pinedra Collection sets (NXE_W x
# NXE_H) where the engine's table of sizes has it, with two sizes of the MiSTer's screens added to
# the table (960 x 540, 960 x 720); the game's data folder from NXE_HOME (the start script's),
# searched before the engine's own data beside the program, and the saved games there; Pinedra
# Collection's Show FPS (NXE_FPS) as the engine's frame counter; libjpeg left out; the sound made
# at 48 kHz, the MiSTer's (at 44.1 the music and the effects played 1.5 semitones high, README.md).
#
# Out: WORKDIR/cavestory-mister/ with run.sh, nxengine-evo, nxextract (takes the music, the sounds and
# the stages out of the original's program, Doukutsu.exe, at the game's first start) and data/, the
# engine's own (its fonts, widescreen backgrounds, menus' texts). The game itself (the freeware with
# Aeon Genesis' English translation, which Pinedra Collection downloads) goes into the game's data
# folder on the device.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
[ -f "$W/runtime/lib/libSDL2.so" ] || { echo "no runtime in $W: the top-level build.sh puts it there (./build.sh WORKDIR TITLE)"; exit 1; }

[ -d "$W/nxengine-evo" ] || git clone -q --filter=blob:none https://github.com/nxengine/nxengine-evo.git "$W/nxengine-evo"
(cd "$W/nxengine-evo" && git checkout -q -- . && git checkout -q decfe24 && git apply "$HERE/nxengine-evo-pinedra.patch")

docker run --rm -u "$(id -u):$(id -g)" -v "$W:/w" -w /w/nxengine-evo pinedra-arm bash -e -c '
A="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
S=/w/runtime/sdl2
L=/usr/lib/arm-linux-gnueabihf
rm -rf build-arm
cmake -S . -B build-arm -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=arm \
    -DCMAKE_C_COMPILER=arm-linux-gnueabihf-gcc -DCMAKE_CXX_COMPILER=arm-linux-gnueabihf-g++ \
    -DCMAKE_CXX_FLAGS="$A" -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER -DPORTABLE=ON \
    -DSDL2_INCLUDE_DIR=$S/include/SDL2 -DSDL2_LIBRARY=/w/runtime/lib/libSDL2.so -DSDL2MAIN_LIBRARY=$S/lib/libSDL2main.a \
    -DSDL2_MIXER_INCLUDE_DIR=$S/include/SDL2 -DSDL2_MIXER_LIBRARY=/w/runtime/lib/libSDL2_mixer.so \
    -DSDL2_IMAGE_INCLUDE_DIR=$S/include/SDL2 -DSDL2_IMAGE_LIBRARY=/w/runtime/lib/libSDL2_image.so \
    -DPNG_LIBRARY=$L/libpng16.so -DPNG_PNG_INCLUDE_DIR=/usr/include -DZLIB_LIBRARY=$L/libz.so -DZLIB_INCLUDE_DIR=/usr/include \
    -DCMAKE_EXE_LINKER_FLAGS="-Wl,-rpath-link,/w/runtime/lib" > build-arm.cmake.log 2>&1 || { tail -30 build-arm.cmake.log; exit 1; }
cmake --build build-arm -j32 > build-arm.make.log 2>&1 || { grep -E "error|undefined" build-arm.make.log | head -30; exit 1; }
arm-linux-gnueabihf-strip -o build-arm/nxengine-evo.stripped build-arm/nxengine-evo
arm-linux-gnueabihf-strip -o build-arm/nxextract.stripped build-arm/nxextract
'

rm -rf "$W/cavestory-mister" && mkdir -p "$W/cavestory-mister"
cp "$W/nxengine-evo/build-arm/nxengine-evo.stripped" "$W/cavestory-mister/nxengine-evo"
cp "$W/nxengine-evo/build-arm/nxextract.stripped" "$W/cavestory-mister/nxextract"
cp -a "$W/nxengine-evo/data" "$W/cavestory-mister/data"
cp "$HERE/run.sh" "$HERE/buttons.txt" "$HERE/VERSION" "$W/cavestory-mister/"
chmod +x "$W/cavestory-mister/run.sh" "$W/cavestory-mister/nxengine-evo" "$W/cavestory-mister/nxextract"
echo "$W/cavestory-mister: $(du -sh "$W/cavestory-mister" | cut -f1)"
