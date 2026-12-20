#!/bin/bash
# build.sh - Celeste (Maddy Makes Games, 2018) for the MiSTer: the game's own FNA build, its Linux version from
# itch.io, on Mono 6.12, drawing with the core of Pinedra GPU's OpenGL ES 2 profile. Builds in the pinedra-arm docker
# image, after the runtime has been built in the same WORKDIR, on a machine that has the game and FMOD's SDK:
#
#     CELESTE_DIR=GAME FMOD_SDK=fmodstudioapi11014linux.tar.gz PND_ES2_LIBS=DIR ports/celeste/build.sh WORKDIR
#
#   CELESTE_DIR   itch.io's Linux download of Celeste, its game folder (Celeste.exe of 2572800 bytes, FNA.dll):
#                 the patches compile against it. Nothing of it goes into the package
#   FMOD_SDK      FMOD Studio API 1.10.14 for Linux (the tarball, from fmod.com: a login and FMOD's licence). Celeste
#                 is built against FMOD 1.10; its armhf libfmod.so.10 and libfmodstudio.so.10 go into the package's
#                 lib/ with FMOD's licence (doc/LICENSE.TXT)
#   PND_ES2_LIBS  the ES2 profile's libraries of Pinedra GPU: driver/es2/build.sh's WORKDIR/es2/arm/lib (libEGL.so.1,
#                 libGLESv2.so.2, libGLESv1_CM.so.1, libglapi.so.0, libdrm.so.2, swrast_dri.so) and the
#                 libSDL2-2.0.so.0 of ports/runtime/build.sh, of the same commit (its "pinedra" video driver makes
#                 the context through EGL on the ES2 core). They go into lib/es2/ until the runtime carries them
#
# Not in the CI (tools/ci_plan.sh): the game and FMOD's SDK are not free to download. The pieces, each pinned:
#   Mono 6.12.0.200     Xamarin's raspbianbuster armhf packages (SHA-256 below): mono-sgen, the class libraries
#                       Celeste uses, libmono-native and libMonoPosixHelper; with mono-llvm 6.0 for the AOT images
#   FNA3D 21.03         (MojoShader c9037d9, its submodule) with fna3d-celeste.patch: no Vulkan; the shaders of
#                       CEL_SHADERS (shaders/, our GLSL for the game's effects) in place of MojoShader's translation
#   FAudio 21.03.05     as it is
#   FMOD_SDL 1f021ce    with fmod_sdl-rate.patch: FMOD mixes at PND_FMOD_RATE (24000 by default)
#   Harmony 2.2.1       NuGet's Lib.Harmony, net45 (SHA-256 below)
#   CelestePatches      src/*.cs: JohnnyonFlame's fnapatches (MIT, LICENSE.fnapatches) and Pinedra's drawing and
#                       CPU changes; PndCeleste.exe, the agent that loads them
#   AOT images          mscorlib, System, System.Core, 0Harmony and CelestePatches compiled ahead of time with LLVM
#                       (mono --aot=llvm under qemu-arm): the MiSTer has no LLVM, and JIT code of them is slower
#   fsbfad              src/fsbfad.c: prepare.sh's converter of the game's FMOD banks to FADPCM (links libfmod)
#   libgssapi_krb5      src/gssapi_stub.c: libmono-native.so needs it, the MiSTer has none
#   ES2 libraries       PND_ES2_LIBS, built from catallo/pinedra-gpu at 7631283 (its main with #37: the CRT area,
#                       16:9 and 240p in the ES2 driver's frame), driver/es2/build.sh and ports/runtime/build.sh
#
# Out: WORKDIR/celeste-mister/ with run.sh, prepare.sh, VERSION, PndCeleste.exe, CelestePatches.dll, 0Harmony.dll
# and their AOT images, bin/ (mono-sgen, fsbfad), mono/ (the class libraries and their configuration), lib/,
# lib/es2/, shaders/ and LICENSES/.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
[ -f "$W/runtime/lib/libSDL2-2.0.so.0" ] || { echo "no runtime in $W: the top-level build.sh puts it there (./build.sh WORKDIR celeste)"; exit 1; }
[ -f "${CELESTE_DIR:-}/Celeste.exe" ] && [ -f "$CELESTE_DIR/FNA.dll" ] ||
    { echo "build.sh: CELESTE_DIR must name the game's folder (itch.io's Linux download: Celeste.exe, FNA.dll)"; exit 1; }
[ "$(wc -c < "$CELESTE_DIR/Celeste.exe" | tr -d ' ')" = 2572800 ] ||
    { echo "build.sh: $CELESTE_DIR/Celeste.exe is not itch.io's release (2572800 bytes)"; exit 1; }
[ -f "${FMOD_SDK:-}" ] || { echo "build.sh: FMOD_SDK must name fmodstudioapi11014linux.tar.gz"; exit 1; }
for f in libEGL.so.1 libGLESv2.so.2 libGLESv1_CM.so.1 libglapi.so.0 libdrm.so.2 swrast_dri.so libSDL2-2.0.so.0; do
    [ -f "${PND_ES2_LIBS:-}/$f" ] || { echo "build.sh: PND_ES2_LIBS must name the ES2 profile's libraries (no $f)"; exit 1; }
done
FMOD_SHA256=52e393725872e1da044dd95be71b54e96911b49cb34bb0615e12ded6e4d37103
sha() { if command -v sha256sum > /dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }
[ "$(sha "$FMOD_SDK")" = $FMOD_SHA256 ] || { echo "build.sh: $FMOD_SDK is not FMOD Studio API 1.10.14 for Linux"; exit 1; }

FNA3D_TAG=21.03 MOJOSHADER=c9037d90fa2f59b6be65d1391ca11d345356bad1
FAUDIO_TAG=21.03.05
FMOD_SDL_PIN=1f021ceb6cc13e3fe93e53e0f87d2673b24e54b7
HARMONY=Lib.Harmony.2.2.1.nupkg HARMONY_SHA256=eeda9350790ee24606a60d8a4cdaee87a143d12bfeace6d4952959ea2db6917c
DOTNET_IMAGE=mcr.microsoft.com/dotnet/sdk:8.0
MONO_POOL=https://download.mono-project.com/repo/debian/pool/main/m
MONO_V=6.12.0.200-0xamarin2+raspbian10b1
# package  SHA-256 (all of the version MONO_V, but mono-llvm-tools)
MONO_DEBS="
mono-runtime-sgen_armhf e85ec04eb9decabd22bb85856d42e79e035a8c184e7b7de41ab6b2812a474a4c
mono-runtime-common_armhf 29f9d3204b509a320a3443c43ba6da1c726a242164767935cdcce7063eb91298
mono-llvm-support_armhf e468d4ac92ee6feee8fba70e32cdbe22886cfa44fadd1abeb9c1bb78be965686
libmono-corlib4.5-cil_all d62d1ee6ba278792fc74d9d916c536b56307ee4bfa520b53eb24196a500976ae
libmono-system4.0-cil_all 574ce66814616bc81178a60b12e64ae9e3f8cbf88415fc8f6b5ae5ae802ee6c0
libmono-system-core4.0-cil_all 411e2f78594f66fae18f6c86fcc791b941333d2f8e26452451a777fcc90f1c87
libmono-system-xml4.0-cil_all 3471c1485fa7071154e05fa2f9f3b307c75eb7b15af99ba48f2fec23ba87630f
libmono-system-xml-linq4.0-cil_all 52bb7a85f46f9d8f392a3a6c50fd173758c7edebff95996c167587c8e09134fb
libmono-system-configuration4.0-cil_all c366e428061a2ab461e4308680c0ae7e2b551210b8ef29ee17652cba25d50fe3
libmono-system-data4.0-cil_all abc467575c8825ab9abb2d710a206e0bd323dee1e9ea7c1af46c5bf0360acb00
libmono-system-drawing4.0-cil_all 218f469c93a332c330e1b38f086eb47ebb008237135e6eaa8790788af1a41b68
libmono-system-numerics4.0-cil_all 0e2931f2992dc4303abb012845f022eed4b0d9f5a90e2823a6805db383546d44
libmono-system-runtime-serialization4.0-cil_all e552c5d9d4ddb0c06b14c9793882139fcdc7ebbf9e730e344a7230fc8b814334
libmono-system-security4.0-cil_all 69091ce88b567d012e2b0ff52adfa0d8c12a3a7116ac1533486befc64673f535
libmono-security4.0-cil_all 6f4fe0a1fd4cf8de00316aa23c7ba8d7779a8134e74c87af1132239dfea1e87d
libmono-posix4.0-cil_all 9d526547a3641daa7f97b61dca9cdc0c07d3a8759ab8de67040cad087c3a36ca
libmono-i18n4.0-cil_all 5a981aceb763983ba0a2df657d30c9883fa7d0c94e0772e57819f4e2572a75ba
libmono-i18n-west4.0-cil_all d303aedf15a779c236402415391cc79881c796a56837e32d59d6fb75c7419b26
"
LLVM_TOOLS=mono-llvm-tools_6.0+mono20190708165219-0xamarin2+raspbian10b1_armhf.deb
LLVM_TOOLS_SHA256=7e6dc644f6a1817de4af0296a3a3b6b541da6110810d76285e0079a310b2deb9
# the class libraries Celeste loads (mono/lib/mono/4.5/), and those compiled ahead of time
ASSEMBLIES="mscorlib System System.Core System.Xml System.Xml.Linq System.Configuration System.Data System.Drawing
            System.Numerics System.Runtime.Serialization System.Security Mono.Security Mono.Posix I18N I18N.West"
AOT_MONO="mscorlib System System.Core"

get() {     # get FILE URL SHA256
    if [ ! -f "$W/celeste-dl/$1" ]; then
        mkdir -p "$W/celeste-dl"
        curl -fsSL -m 600 -o "$W/celeste-dl/$1.part" "$2"
        mv "$W/celeste-dl/$1.part" "$W/celeste-dl/$1"
    fi
    [ "$(sha "$W/celeste-dl/$1")" = "$3" ] || { echo "build.sh: $1 is not the file the recipe pins"; exit 1; }
}
echo "$MONO_DEBS" | while read -r p s; do
    [ -n "$p" ] || continue
    n=${p%_*}; a=${p##*_}
    get "$n.deb" "$MONO_POOL/mono/${n}_${MONO_V}_$a.deb" "$s"
done
get mono-llvm-tools.deb "$MONO_POOL/mono-llvm/$LLVM_TOOLS" $LLVM_TOOLS_SHA256
get "$HARMONY" https://www.nuget.org/api/v2/package/Lib.Harmony/2.2.1 $HARMONY_SHA256

# the upstreams at their pins
clone() {   # clone DIR URL REF
    [ -d "$W/$1" ] || git -c http.lowSpeedLimit=1000 -c http.lowSpeedTime=60 clone -q "$2" "$W/$1"
    (cd "$W/$1" && git checkout -q -- . && git clean -qfdx && git checkout -q "$3")
}
clone celeste-fna3d https://github.com/FNA-XNA/FNA3D.git "$FNA3D_TAG"
# (21.03's .gitmodules has git:// addresses)
(cd "$W/celeste-fna3d" && git submodule -q init MojoShader &&
    git config submodule.MojoShader.url https://github.com/FNA-XNA/MojoShader.git && git submodule -q update MojoShader &&
    [ "$(git -C MojoShader rev-parse HEAD)" = $MOJOSHADER ] && git -C MojoShader checkout -q -- . &&
    git apply "$HERE/fna3d-celeste.patch")
clone celeste-faudio https://github.com/FNA-XNA/FAudio.git "$FAUDIO_TAG"
clone celeste-fmodsdl https://github.com/flibitijibibo/FMOD_SDL.git $FMOD_SDL_PIN
(cd "$W/celeste-fmodsdl" && git apply "$HERE/fmod_sdl-rate.patch")

# the game's assemblies for the compilers (references only) and FMOD's SDK
rm -rf "$W/celeste-ref" "$W/celeste-fmod" && mkdir -p "$W/celeste-ref/game" "$W/celeste-ref/pub" "$W/celeste-fmod"
cp "$CELESTE_DIR/Celeste.exe" "$CELESTE_DIR/FNA.dll" "$W/celeste-ref/game/"
tar xzf "$FMOD_SDK" -C "$W/celeste-fmod" --strip-components=1 fmodstudioapi11014linux/api fmodstudioapi11014linux/doc/LICENSE.TXT
rm -rf "$W/celeste-es2" && mkdir -p "$W/celeste-es2" && cp "$PND_ES2_LIBS"/* "$W/celeste-es2/"

# Mono's packages unpacked; the native parts built
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$W:/w" -v "$HERE:/recipe:ro" -w /w pinedra-arm bash -e -c "
# (unpacked inside the container, then copied out with the links resolved: the packages' links do not unpack
# onto a folder that macOS shares with Docker)
rm -rf /w/celeste-mono-root /tmp/m && mkdir -p /tmp/m
for d in /w/celeste-dl/*.deb; do dpkg-deb -x \$d /tmp/m; done
find /tmp/m -xtype l -delete      # links to what the packages do not hold
cp -rL /tmp/m /w/celeste-mono-root
cat > /w/celeste-tc.cmake << 'T'
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER arm-linux-gnueabihf-gcc)
set(CMAKE_CXX_COMPILER arm-linux-gnueabihf-g++)
set(CMAKE_C_FLAGS_INIT \"-mcpu=cortex-a9 -mfpu=neon -O2\")
T
for p in fna3d faudio; do
    rm -rf /w/celeste-build-\$p
    cmake -S /w/celeste-\$p -B /w/celeste-build-\$p -DCMAKE_TOOLCHAIN_FILE=/w/celeste-tc.cmake -DCMAKE_BUILD_TYPE=Release \
        -DSDL2_INCLUDE_DIRS=/w/runtime/sdl2/include/SDL2 -DSDL2_LIBRARIES=/w/runtime/lib/libSDL2-2.0.so.0 > /w/celeste-build-\$p.log
    make -s -C /w/celeste-build-\$p -j\$(nproc) >> /w/celeste-build-\$p.log
done
(mkdir -p /tmp/h && cd /tmp/h && unzip -q -o /w/celeste-dl/$HARMONY lib/net45/0Harmony.dll && cp lib/net45/0Harmony.dll /w/celeste-ref/)
F=/w/celeste-fmod/api
mkdir -p /w/celeste-native && cd /w/celeste-native && rm -f *
cp \$F/lowlevel/lib/armhf/libfmod.so.10.14 libfmod.so.10
cp \$F/studio/lib/armhf/libfmodstudio.so.10.14 libfmodstudio.so.10
A='-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard'
arm-linux-gnueabihf-gcc -O2 \$A -Wall -fPIC -shared -o libfmod_SDL.so /w/celeste-fmodsdl/FMOD_SDL.c -I\$F/lowlevel/inc \
    -I\$F/studio/inc -I/w/runtime/sdl2/include/SDL2 -D_REENTRANT /w/runtime/lib/libSDL2-2.0.so.0 ./libfmod.so.10 \
    -Wl,-soname,libfmod_SDL.so 2>&1 | grep -v 'dynsym local symbol' || true
arm-linux-gnueabihf-gcc -O3 -ffast-math \$A -Wall -o fsbfad /recipe/src/fsbfad.c -I\$F/lowlevel/inc ./libfmod.so.10 -lm \
    2>&1 | grep -v 'dynsym local symbol' || true
[ -f libfmod_SDL.so ] && [ -f fsbfad ]
arm-linux-gnueabihf-gcc -O2 \$A -shared -fPIC -Wl,-soname,libgssapi_krb5.so.2 \
    -Wl,--version-script=/recipe/src/gssapi_stub.map -o libgssapi_krb5.so.2 /recipe/src/gssapi_stub.c
cp -L /w/celeste-build-fna3d/libFNA3D.so.0 /w/celeste-build-faudio/libFAudio.so.0 .
arm-linux-gnueabihf-strip libFNA3D.so.0 libFAudio.so.0 libfmod_SDL.so fsbfad libgssapi_krb5.so.2
"

# the patches, the agent and the reference copies, in .NET's SDK image (its C# compiler; Mono's class libraries as
# the framework)
M=/w/celeste-mono-root/usr/lib/mono/4.5
# (as root: the SDK's first run takes a lock a user without a home cannot; the outputs handed back after)
docker run --rm -e DOTNET_CLI_TELEMETRY_OPTOUT=1 -e DOTNET_NOLOGO=1 \
    -v "$W:/w" -v "$HERE:/recipe:ro" $DOTNET_IMAGE bash -e -c "
trap 'chown -R $(id -u):$(id -g) /w/celeste-ref' EXIT
cp -r /recipe/src/publicize /tmp/publicize && cd /tmp/publicize && dotnet run -v q -- /w/celeste-ref/game /w/celeste-ref/pub
CSC=\"dotnet \$(ls /usr/share/dotnet/sdk/*/Roslyn/bincore/csc.dll | head -1) -nologo -noconfig -nostdlib -o+ -unsafe\"
R=\"-r:$M/mscorlib.dll -r:$M/System.dll -r:$M/System.Core.dll -r:/w/celeste-ref/pub/Celeste.exe -r:/w/celeste-ref/pub/FNA.dll\"
cd /recipe/src
\$CSC -target:library \$R -r:/w/celeste-ref/0Harmony.dll -out:/w/celeste-ref/CelestePatches.dll \
    CelestePatches.cs Fast.cs Fast2.cs Cost.cs Mtn.cs Irq.cs Trail.cs Chase.cs Pace.cs Gc.cs 2>&1 | grep -v 'warning' || true
\$CSC -target:exe \$R -out:/w/celeste-ref/PndCeleste.exe PndCeleste.cs 2>&1 | grep -v 'warning' || true
[ -f /w/celeste-ref/CelestePatches.dll ] && [ -f /w/celeste-ref/PndCeleste.exe ]
"

# the AOT images: Mono's own compiler with its LLVM back end, both armhf, under qemu-arm (as the MiSTer's CPU, a
# Cortex-A9 with VFPv3, no NEON). An image of pinedra-arm with qemu and the libraries they need
docker image inspect pinedra-arm-monoaot > /dev/null 2>&1 || docker build -q -t pinedra-arm-monoaot - > /dev/null << 'EOF'
FROM pinedra-arm
USER root
RUN apt-get -o Acquire::Check-Valid-Until=false update -qq && apt-get install -y -qq --no-install-recommends \
    qemu-user-static binutils-arm-linux-gnueabihf libstdc++6:armhf zlib1g:armhf > /dev/null && rm -rf /var/lib/apt/lists/*
EOF
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$W:/w" -v "$HERE:/recipe:ro" pinedra-arm-monoaot bash -e -c "
R=/w/celeste-mono-root; A=/w/celeste-aot; rm -rf \$A && mkdir -p \$A/bin \$A/in
# libmono-llvm.so wants two functions the packaged mono-sgen does not export (they do something only on Apple's ARM)
echo 'void mono_codeman_enable_write(void) {} void mono_codeman_disable_write(void) {}' > \$A/shim.c
arm-linux-gnueabihf-gcc -shared -fPIC -o \$A/shim.so \$A/shim.c
# llc 6.0 knows no -disable-fault-maps (without implicit null checks it needs none); the Cortex-A9's VFPv3, 16 registers
cat > \$A/bin/llc << 'L'
#!/bin/bash
a=(); for x in \"\$@\"; do case \"\$x\" in -disable-fault-maps|-enable-implicit-null-checks) ;; -mattr=*) a+=(-mcpu=cortex-a9 -mattr=+vfp3,-neon,+d16);; *) a+=(\"\$x\");; esac; done
exec qemu-arm-static -L /usr/arm-linux-gnueabihf /w/celeste-mono-root/usr/lib/mono/llvm/bin/llc \"\${a[@]}\"
L
printf '#!/bin/bash\nexec qemu-arm-static -L /usr/arm-linux-gnueabihf /w/celeste-mono-root/usr/lib/mono/llvm/bin/opt \"\$@\"\n' > \$A/bin/opt
chmod +x \$A/bin/*
for x in $AOT_MONO; do cp -L \$R/usr/lib/mono/4.5/\$x.dll \$A/in/; done
cp /w/celeste-ref/game/Celeste.exe /w/celeste-ref/game/FNA.dll /w/celeste-ref/0Harmony.dll /w/celeste-ref/CelestePatches.dll \$A/in/
cd \$A/in
for x in $AOT_MONO 0Harmony CelestePatches; do
    f=\$x.dll
    MONO_PATH=\$A/in:\$R/usr/lib/mono/4.5 MONO_CFG_DIR=\$R/etc MONO_CONFIG=\$R/etc/mono/config \
    qemu-arm-static -cpu cortex-a9 -L /usr/arm-linux-gnueabihf -E LD_PRELOAD=\$A/shim.so \
        -E LD_LIBRARY_PATH=\$R/usr/lib:/usr/lib/arm-linux-gnueabihf \$R/usr/bin/mono-sgen \
        --aot=llvm,llvm-path=\$A/bin,tool-prefix=arm-linux-gnueabihf-,stats,outfile=\$A/\$f.so \$f > \$A/\$x.log 2>&1 ||
        { tail -5 \$A/\$x.log; exit 1; }
    grep -E '^Compiled:' \$A/\$x.log | sed \"s/^/\$x: /\"
done
"

# the package
O=$W/celeste-mister
R=$W/celeste-mono-root
rm -rf "$O" && mkdir -p "$O/bin" "$O/lib/es2" "$O/mono/lib/mono/4.5" "$O/mono/etc/mono/4.5" "$O/shaders" "$O/LICENSES"
cp "$HERE/run.sh" "$HERE/prepare.sh" "$HERE/VERSION" "$O/"
cp "$W/celeste-ref/PndCeleste.exe" "$W/celeste-ref/CelestePatches.dll" "$W/celeste-ref/0Harmony.dll" "$O/"
cp "$W/celeste-aot/CelestePatches.dll.so" "$W/celeste-aot/0Harmony.dll.so" "$O/"
cp "$R/usr/bin/mono-sgen" "$W/celeste-native/fsbfad" "$O/bin/"
for x in $ASSEMBLIES; do cp -L "$R/usr/lib/mono/4.5/$x.dll" "$O/mono/lib/mono/4.5/"; done
for x in $AOT_MONO; do cp "$W/celeste-aot/$x.dll.so" "$O/mono/lib/mono/4.5/"; done
# its libraries by name (lib/ is on the library path), not under $mono_libdir, which is /usr/lib on the MiSTer
sed 's|\$mono_libdir/||' "$R/etc/mono/config" > "$O/mono/etc/mono/config"
cp "$R/etc/mono/4.5/machine.config" "$O/mono/etc/mono/4.5/"
(cd "$W/celeste-native" && cp libFNA3D.so.0 libFAudio.so.0 libfmod.so.10 libfmodstudio.so.10 libfmod_SDL.so \
    libgssapi_krb5.so.2 "$O/lib/")
cp -L "$R/usr/lib/libmono-native.so" "$R/usr/lib/libMonoPosixHelper.so" "$O/lib/"
cp "$W"/celeste-es2/* "$O/lib/es2/"
cp "$HERE"/shaders/*.glsl "$O/shaders/"
cp "$W/celeste-fmod/doc/LICENSE.TXT" "$O/LICENSES/FMOD.txt"
cp "$W/celeste-fna3d/LICENSE" "$O/LICENSES/FNA3D.txt"
cp "$W/celeste-fna3d/MojoShader/LICENSE.txt" "$O/LICENSES/MojoShader.txt"
cp "$W/celeste-faudio/LICENSE" "$O/LICENSES/FAudio.txt"
cp "$W/celeste-fmodsdl/LICENSE" "$O/LICENSES/FMOD_SDL.txt"
cp "$HERE/src/LICENSE.fnapatches" "$O/LICENSES/fnapatches.txt"
cp "$R/usr/share/doc/mono-runtime-common/copyright" "$O/LICENSES/Mono.txt"
(cd "$W/celeste-dl" && unzip -p "$HARMONY" LICENSE 2> /dev/null > "$O/LICENSES/Harmony.txt") ||
    echo "Harmony 2.2.1 (Lib.Harmony, NuGet): MIT, https://github.com/pardeike/Harmony" > "$O/LICENSES/Harmony.txt"
[ -s "$O/LICENSES/Harmony.txt" ] ||
    echo "Harmony 2.2.1 (Lib.Harmony, NuGet): MIT, https://github.com/pardeike/Harmony" > "$O/LICENSES/Harmony.txt"
ls -la "$O"
