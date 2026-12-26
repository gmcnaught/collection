#!/bin/bash
# build.sh - Sunstreak for the MiSTer, drawing with the Pinedra GPU through the ports' runtime. Builds in the
# pinedra-arm docker image (the build container), after the runtime has been put into the same WORKDIR:
#
#     ports/sunstreak/build.sh WORKDIR
#
# The program is sukoshi1507's native port of their own browser game (github.com/sukoshi1507/sunstreak-pinedra)
# at its release v1.0.1: the game's rules in JavaScript, run by quickjs-ng (MIT), and C for the road, the
# sprites, the synthesizer and SDL2. The resolution is fixed when it is compiled, so there are two programs of
# the same source: sunstreak (320 x 200) and sunstreak-hd (640 x 360).
#
# Out: WORKDIR/sunstreak-mister/ with both programs, run.sh, VERSION and quickjs-ng's licence. The game's
# files (game.js and three data files an edition) come from the same release: Pinedra Collection downloads
# them into the game's data folder (install.c's DEMOS).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
[ -f "$W/runtime/lib/libSDL2.so" ] || { echo "no runtime in $W: the top-level build.sh puts it there (./build.sh WORKDIR TITLE)"; exit 1; }
PORT=c38d44a82f4d0c973fd52ddf2a47f903f5c7c2c8       # sunstreak-pinedra, v1.0.1
QUICKJS=f7a7f0748a4a9fa05e6efc3a2c9e5c6eaefaba7a    # quickjs-ng

# checkout FOLDER URL COMMIT
checkout() {
    [ -d "$W/$1/.git" ] || git init -q "$W/$1"
    git -C "$W/$1" cat-file -e "$3^{commit}" 2> /dev/null || git -C "$W/$1" fetch -q --depth 1 "$2" "$3"
    git -C "$W/$1" checkout -q -f "$3"
}
checkout sunstreak https://github.com/sukoshi1507/sunstreak-pinedra.git "$PORT"
checkout sunstreak-quickjs https://github.com/quickjs-ng/quickjs.git "$QUICKJS"

rm -rf "$W/sunstreak-obj" && mkdir "$W/sunstreak-obj"
docker run --rm -u "$(id -u):$(id -g)" -v "$W:/w" -w /w/sunstreak-obj pinedra-arm bash -e -c '
Q=/w/sunstreak-quickjs
CC="arm-linux-gnueabihf-gcc -std=gnu11 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -w -D_GNU_SOURCE -I$Q"
p=
for f in quickjs libregexp libunicode dtoa; do $CC -O2 -c $Q/$f.c & p="$p $!"; done
for hd in 0 1; do
    mkdir $hd
    for f in main render synth; do
        $CC -O3 -fno-math-errno -DSUNSTREAK_HD=$hd -I/w/runtime/sdl2/include -I/w/runtime/sdl2/include/SDL2 \
            -o $hd/$f.o -c /w/sunstreak/src/$f.c & p="$p $!"
    done
done
for i in $p; do wait $i; done
link() {
    arm-linux-gnueabihf-gcc -o $1 $2/*.o *.o -L/w/runtime/lib -Wl,-rpath-link,/w/runtime/lib -lSDL2 -l:libz.a \
        -lm -ldl -lpthread -static-libgcc
    arm-linux-gnueabihf-strip $1
}
link sunstreak 0
link sunstreak-hd 1
'

O=$W/sunstreak-mister
rm -rf "$O" && mkdir -p "$O"
cp "$W/sunstreak-obj/sunstreak" "$W/sunstreak-obj/sunstreak-hd" "$HERE/run.sh" "$HERE/VERSION" "$O/"
cp "$W/sunstreak-quickjs/LICENSE" "$O/LICENSE-quickjs-ng.txt"
chmod +x "$O/run.sh" "$O/sunstreak" "$O/sunstreak-hd"
echo "$O: $(du -sh "$O" | cut -f1)"
