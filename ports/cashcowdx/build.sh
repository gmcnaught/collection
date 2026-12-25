#!/bin/bash
# build.sh - Sebastian Kostka's Cash Cow DX, produced by Pixel Games (a Godot 4.3 game), for the MiSTer, on Pinedra
# GPU's core: Godot 4.3 with a 2D renderer on OpenGL 1.x and Pinedra's SDL2, built in the pinedra-arm docker image:
#
#     ports/cashcowdx/build.sh WORKDIR
#
# Godot's source and its Linux editor are the project's own release files, checked by their SHA-256. godot.patch and
# godot/ (new files, copied over the source) are the port, README.md says what they do. The editor only turns the
# runtime patches (GDScript, from the game's earlier MiSTer port at a pinned commit) into Godot's binary tokens; it
# runs without a screen. The game isn't in the package: the player's own CashCowDX.pck goes into the data folder.
#
# Settings for a local build (none of them needed):
#   CASHCOWDX_TREE   a docker volume or folder for the source and the object files (1.5 GB), instead of
#                    WORKDIR/cashcowdx-build
#   CASHCOWDX_JOBS   compiler processes, instead of one per processor
#   CASHCOWDX_LTO=0  without link-time optimization: the link needs less memory, the program is slower
#
# Out: WORKDIR/cashcowdx-mister/ with run.sh, VERSION, the program cashcowdx, patches/ and the licences.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
[ -f "$W/runtime/lib/libSDL2.so" ] || { echo "no runtime in $W: the top-level build.sh puts it there (./build.sh WORKDIR TITLE)"; exit 1; }

GODOT=https://github.com/godotengine/godot/releases/download/4.3-stable
PATCHES=https://github.com/gmcnaught/cash.cow.dx-mister.git
PATCHES_REV=18e88b9a2ca641de0729be1b25191a6e12bfb0a4

fetch() { # FILE SHA256
    [ -f "$W/$1" ] || { curl -fsSL -o "$W/$1.part" "$GODOT/$1" && mv "$W/$1.part" "$W/$1"; }
    echo "$2  $W/$1" | sha256sum -c --quiet || { echo "build.sh: $W/$1 is not the pinned file"; exit 1; }
}
fetch godot-4.3-stable.tar.xz 751e55bfad8e04b846f9cf7b6eb80e058986a2cb1b103fc0fe6a4d8526a20e56
case $(docker run --rm pinedra-arm uname -m) in
aarch64) EDITOR=Godot_v4.3-stable_linux.arm64 SUM=baaf0b753b86ef52e10c11cc7f65c0bc4696ec793ee052ea88360b31ef5462a2 ;;
*) EDITOR=Godot_v4.3-stable_linux.x86_64 SUM=7de56444b130b10af84d19c7e0cf63cf9e9937ee4ba94364c3b7dd114253ca21 ;;
esac
fetch $EDITOR.zip $SUM

S=$W/cashcowdx-patches
if [ "$(git -C "$S" rev-parse HEAD 2> /dev/null)" != $PATCHES_REV ]; then
    rm -rf "$S"
    git init -q "$S"
    git -C "$S" fetch -q --depth=1 --filter=blob:none $PATCHES $PATCHES_REV
    git -C "$S" -c remote.origin.url=$PATCHES -c remote.origin.promisor=true -c remote.origin.partialclonefilter=blob:none \
        checkout -q FETCH_HEAD -- src/patches LICENSE
    git -C "$S" update-ref --no-deref HEAD $PATCHES_REV
fi

O=$W/cashcowdx-mister
rm -rf "$O"
mkdir -p "$O/patches"
TREE=${CASHCOWDX_TREE:-$W/cashcowdx-build}
case $TREE in
/*) mkdir -p "$TREE"; USER_ARGS=(-u "$(id -u):$(id -g)") ;;
*) USER_ARGS=() ;; # a volume belongs to root
esac
docker run --rm "${USER_ARGS[@]}" -e HOME=/tmp -e JOBS="${CASHCOWDX_JOBS:-}" -e LTO="${CASHCOWDX_LTO:-1}" -e EDITOR=$EDITOR \
    -v "$TREE:/b" -v "$W:/w" -v "$HERE:/p:ro" -w /b pinedra-arm bash -e -c '
# the source, new at every start; the object files of the last build stay, and scons compares contents
T=/b/godot-4.3-stable
tar xJf /w/godot-4.3-stable.tar.xz -C /b
patch -s -p1 -d $T < /p/godot.patch
cp -r /p/godot/. $T/

# for link-time optimization Godot asks for gcc-ar and gcc-ranlib by these names: the cross compiler'"'"'s
mkdir -p /tmp/bin
for t in ar ranlib nm strip objcopy; do
    ln -s "$(command -v arm-linux-gnueabihf-$t)" /tmp/bin/$t
    [ $t = strip ] || [ $t = objcopy ] || ln -s "$(command -v arm-linux-gnueabihf-gcc-$t)" /tmp/bin/gcc-$t
done
A="-march=armv7-a -marm -mfpu=neon -mfloat-abi=hard -mtune=cortex-a9"
[ "$LTO" = 1 ] && MODE="production=yes" || MODE="production=no use_static_cpp=yes lto=none"
cd $T
PATH=/tmp/bin:$PATH scons -j"${JOBS:-$(nproc)}" platform=linuxbsd arch=arm32 target=template_release $MODE \
    x11=no wayland=no vulkan=no alsa=no pulseaudio=no dbus=no speechd=no fontconfig=no udev=no module_openxr_enabled=no disable_3d=yes \
    modules_enabled_by_default=no module_gdscript_enabled=yes module_vorbis_enabled=yes module_ogg_enabled=yes \
    module_webp_enabled=yes module_freetype_enabled=yes module_text_server_fb_enabled=yes module_svg_enabled=yes \
    module_mbedtls_enabled=yes CC=arm-linux-gnueabihf-gcc CXX=arm-linux-gnueabihf-g++ \
    ccflags="$A -I/w/runtime/sdl2/include" linkflags="$A -L/w/runtime/lib -Wl,-rpath-link,/w/runtime/lib" \
    > /b/build.log 2>&1 || { grep -E -A3 "error|undefined|Killed|scons: \*\*\*" /b/build.log | head -40; exit 1; }
arm-linux-gnueabihf-strip -o /w/cashcowdx-mister/cashcowdx $T/bin/godot.linuxbsd.template_release.arm32
cp $T/LICENSE.txt /w/cashcowdx-mister/LICENSE-godot.txt
cp $T/COPYRIGHT.txt /w/cashcowdx-mister/COPYRIGHT-godot.txt

# the runtime patches as binary tokens (compressed, as the game itself has its scripts): an export of a project that
# holds nothing else. The disco lights'"'"' two stay out: they went around a limit of the earlier port'"'"'s renderer
mkdir -p /tmp/project/patches
cd /tmp/project
cp /w/cashcowdx-patches/src/patches/*.gd patches/
rm patches/disco_lights_*.gd
cat > project.godot << "EOF"
config_version=5
[application]
config/name="patches"
config/features=PackedStringArray("4.3")
EOF
cat > export_presets.cfg << "EOF"
[preset.0]
name="patches"
platform="Linux"
runnable=false
export_filter="all_resources"
export_path=""
script_export_mode=2
[preset.0.options]
EOF
unzip -q /w/$EDITOR.zip -d /tmp
timeout 300 /tmp/$EDITOR --headless --path . --export-pack patches /tmp/patches.zip > /tmp/tokens.log 2>&1 || { tail -20 /tmp/tokens.log; exit 1; }
unzip -q -j /tmp/patches.zip "patches/*.gdc" -d /w/cashcowdx-mister/patches
[ "$(ls patches/*.gd | wc -l)" = "$(ls /w/cashcowdx-mister/patches/*.gdc | wc -l)" ] || { echo "build.sh: not every patch became tokens"; exit 1; }
'
cp "$S/LICENSE" "$O/patches/LICENSE"
cp "$HERE/LICENSE" "$O/LICENSE-port.txt"
touch "$O"/patches/*.gdc # Godot's export dates them 1980
cp "$HERE/run.sh" "$HERE/VERSION" "$O/"
chmod +x "$O/run.sh" "$O/cashcowdx"
du -sh "$O"
