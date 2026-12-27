#!/bin/bash
# build.sh - Donut Dodo (Zapposh's arcade platformer, a Godot 3.5.2 game) for the MiSTer, on Pinedra GPU's core with
# the OpenGL ES 2 profile: the Godot engine 3.5.2 with FRT 2.1.0, the platform that runs it over SDL2, both from their
# upstreams at a pin, built in the pinedra-arm container:
#
#     ports/donutdodo/build.sh WORKDIR
#
# FRT opens its window, its OpenGL ES 2.0 context, the sound and the gamepad through the runtime's SDL2, so nothing in
# the engine knows the MiSTer. frt-cortex-a9.patch has it built for the MiSTer's processor, frt-gl-renderer.patch lets
# a start without the core end with a line that says so. The game is not in the package: its one file, DonutDodo.pck,
# is the player's.
#
# The engine's sources and objects take 1 GB. PND_GODOT_SRC names another place for them than WORKDIR/donutdodo-src, a
# folder or a Docker volume, and PND_JOBS the compilers to run at once (each takes up to 1 GB; without it one a CPU).
# Out: WORKDIR/donutdodo-mister/ with run.sh, layout.gd (the CRT layout), VERSION, donutdodo (the engine) and the licences.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
GODOT=godot-3.5.2-stable
GODOT_URL=https://github.com/godotengine/godot/releases/download/3.5.2-stable/$GODOT.tar.xz
GODOT_SHA=b43a1d6b29ea25bcbafbcebf7ba0843261aa1237e2739494538a2200d8c7be62
FRT_URL=https://github.com/efornara/frt.git
FRT=33f739d999ade8b3b8d57876f99cb3522bee7697       # 2.1.0
SRC=${PND_GODOT_SRC:-$W/donutdodo-src}

if [ ! -f "$W/$GODOT.tar.xz" ]; then
    curl -fL -o "$W/$GODOT.tar.xz.part" "$GODOT_URL"
    mv "$W/$GODOT.tar.xz.part" "$W/$GODOT.tar.xz"
fi
echo "$GODOT_SHA  $W/$GODOT.tar.xz" | sha256sum -c --quiet || { echo "build.sh: $W/$GODOT.tar.xz is not the release pinned here"; exit 1; }
F=$W/donutdodo-frt
if [ "$(git -C "$F" rev-parse HEAD 2> /dev/null)" != $FRT ]; then
    rm -rf "$F"
    git init -q "$F"
    git -C "$F" fetch -q --depth=1 $FRT_URL $FRT
    git -C "$F" checkout -q FETCH_HEAD
fi
git -C "$F" checkout -q -- .
git -C "$F" apply "$HERE/frt-cortex-a9.patch" "$HERE/frt-gl-renderer.patch"

O=$W/donutdodo-mister
rm -rf "$O"
mkdir -p "$O"
case $SRC in /*) mkdir -p "$SRC" ;; esac
# What the game needs of Godot's modules, from its files' types: gdscript (its scripts), freetype (its fonts), stb_vorbis
# (its music), webp (its pictures). And navigation: Godot 3.5's 2D navigation server does not start without it, and
# the engine with it. No 3D. The advanced controls stay in, the game's options use them.
docker run --rm -v "$W:/w:ro" -v "$SRC:/src" -v "$O:/out" -e GODOT=$GODOT -e SHA=$GODOT_SHA -e REV=${FRT:0:7} \
    -e JOBS="${PND_JOBS:-}" pinedra-arm bash -e -c '
cd /src
if [ "$(cat $GODOT.sha256 2> /dev/null)" != $SHA ]; then
    rm -rf $GODOT
    tar xJf /w/$GODOT.tar.xz
    echo $SHA > $GODOT.sha256
fi
cd $GODOT
rm -rf platform/frt
mkdir platform/frt
tar cf - -C /w/donutdodo-frt --exclude=.git . | tar xf - --no-same-owner -C platform/frt
sed -i "s/nogit/$REV/" platform/frt/commit_id_nogit.cc

# the runtime SDL2 for FRT, by the name it asks for; without the path of this container in the program
printf "%s\n" "#!/bin/sh" "export PKG_CONFIG_LIBDIR=/w/runtime/sdl2/lib/pkgconfig" \
    "/usr/bin/pkg-config --define-variable=prefix=/w/runtime/sdl2 \"\$@\" | sed \"s/-Wl,-rpath,[^ ]*//g\"" \
    > /usr/local/bin/arm-linux-gnueabihf-pkg-config
chmod +x /usr/local/bin/arm-linux-gnueabihf-pkg-config

off=
for m in bmp bullet camera csg cvtt dds denoise enet etc fbx gdnative gltf gridmap hdr jpg jsonrpc lightmapper_cpu \
    mbedtls minimp3 mobile_vr mono ogg opensimplex opus pvr raycast regex squish svg tga theora tinyexr upnp vhacd \
    visual_script vorbis webm webrtc websocket webxr xatlas_unwrap; do
    off="$off module_${m}_enabled=no"
done
scons -j"${JOBS:-$(nproc)}" platform=frt frt_arch=arm32v7 frt_cross=auto target=release tools=no disable_3d=yes $off \
    > /src/build.log 2>&1 || { grep -E -B2 -A3 "error|\*\*\*" /src/build.log | head -40; exit 1; }
arm-linux-gnueabihf-strip -o /out/donutdodo bin/godot.frt.opt.arm32v7
chmod 755 /out/donutdodo # in here: on a Linux host the file belongs to root
cp LICENSE.txt /out/LICENSE-Godot.txt
cp COPYRIGHT.txt /out/COPYRIGHT-Godot.txt
cp platform/frt/LICENSE /out/LICENSE-FRT.txt
# the MiSTer processor has no VFPv4: a program with it ends at its first such instruction
! arm-linux-gnueabihf-readelf -A /out/donutdodo | grep -i "vfpv4\|v8"'
cp "$HERE/run.sh" "$HERE/layout.gd" "$HERE/VERSION" "$O/"
chmod +x "$O/run.sh"
du -sh "$O"
