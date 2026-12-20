#!/bin/bash
# Celeste on Pinedra GPU's core with the OpenGL ES 2 profile (its shortcut loads that core: cores.txt's fourth field, es2).
# Arguments go to the game. The game's files, itch.io's Linux download (Celeste.exe, FNA.dll, Content/: Pinedra
# Collection's install checks Celeste.exe's size), lie in the game's data folder (settings.sh's pnd_data,
# /media/fat/games/pinedra/celeste unless Pinedra Collection moved it), its sound converted once by prepare.sh. The
# game keeps its saves and settings in home/Celeste/Saves there, CelestePatches' options (the game's menu,
# Pinedra's graphics presets) in CelestePatches.dat beside them.
#
# The game runs on Mono 6.12 (bin/, mono/) with PndCeleste.exe as its agent, which loads CelestePatches.dll (the
# drawing made fit for the core; PortMaster's patches). Its libraries: lib/ (FNA3D, FAudio, FMOD 1.10 with
# FMOD_SDL, Mono's native ones) and lib/es2/ (Mesa with the ES2 profile's driver, and the SDL2 that makes the context
# through EGL), first in the library path.
cd "$(dirname "$0")"
PKG=$PWD
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-celeste}"
D=${CEL_DATA:-${pnd_data:-$PKG}}                      # CEL_DATA: another data folder (tests)
[ "${pnd_data_ok-1}" ] || exit 1
[ -f "$D/Celeste.exe" ] && [ -f "$D/FNA.dll" ] ||
    { echo "run.sh: no Celeste.exe and FNA.dll in $D (Pinedra Collection's Get the game)" >&2; exit 1; }
export HOME="$D/home" XDG_DATA_HOME="$D/home"
S=$HOME/Celeste/Saves
mkdir -p "$S"
# the first start: the whole screen (the window is the size below), the game's vertical sync off (the driver
# waits for the screen), English until the player picks; CelestePatches' presets as Pinedra's measurements chose
# them (distortion, bloom, lighting, particles off; the dust's edges on; no blur)
[ -f "$S/settings.celeste" ] || printf '%s' '<?xml version="1.0"?><Settings><Version>1.4.0.0</Version><Fullscreen>true</Fullscreen><VSync>false</VSync><Language>english</Language></Settings>' > "$S/settings.celeste"
[ -f "$S/CelestePatches.dat" ] || printf '\0\0\0\0\1\0\1\0\0\0' > "$S/CelestePatches.dat"

export LD_LIBRARY_PATH="$PKG/lib:$PKG/lib/es2" LIBGL_DRIVERS_PATH="$PKG/lib/es2" EGL_PLATFORM=surfaceless \
    LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=pinedra
# (the game's folder too: the agent, in this folder, references Celeste.exe and FNA.dll)
export MONO_PATH="$PKG/mono/lib/mono/4.5:$D" MONO_CFG_DIR="$PKG/mono/etc" MONO_CONFIG="$PKG/mono/etc/mono/config"
# the driver in a thread of its own on the second CPU (the game's thread has the first), the window's last
# enlargement left to the core's scaler, our shaders for the game's effects (CEL_SHADERS, FNA3D's patch).
# The driver's thread at nice -20, as the sound's (SDL's audio thread, FMOD's mixing) on the same CPU: at the
# driver's own -10 the mixing held it up and pictures missed their refresh (src/Pace.cs has the counts). Below -20
# for the sound instead, its queue runs dry.
export PND_ES2_THREAD="${PND_ES2_THREAD-1}" PND_ES2_THREAD_NICE="${PND_ES2_THREAD_NICE--20}" PND_ES2_SCALER="${PND_ES2_SCALER-1}" CEL_SHADERS="${CEL_SHADERS-$PKG/shaders}"
# the size: Pinedra Collection's Resolution, the whole screen; the game letterboxes its 16:9 picture in a 4:3 one.
# 640 x 480, the default, is drawn at 320 x 240 and enlarged by the core: the game's world is 320 x 180 pixels
# anyway, and its menus' 3D mountain takes 30 % less time (chapter select: 40 against 56 ms a frame on a MiSTer).
# The CRT visible area (settings.sh: PND_SAFE, and 640 x 480 reduced by it) likewise at 320 x 240 reduced by it,
# which the ES2 driver puts in the middle of a 320 x 240 framebuffer, black around it (driver/es2, mf_frame).
# 240 lines are 240p on a 15 kHz CRT already; with CEL_FULL=1 (640 x 480 drawn itself) PND_240P shows 640 x 240
area() { [ "${PND_SAFE:-0}" -ge 50 ] && [ "$PND_SAFE" -le 99 ] && echo $(( (($1 * PND_SAFE + 50) / 100) & ~1 )) || echo $1; }
w=${pnd_w:-640} h=${pnd_h:-480}
if [ "${CEL_FULL:-0}" != 1 ] && [ "${w}x$h" = 640x480 -o "${w}x$h" = "$(area 640)x$(area 480)" ]; then
    export PND_MODE=$(area 320)x$(area 240)
else
    export PND_MODE=${w}x$h
fi

# The CPUs: the game's thread has the first, the driver's thread the second. CelestePatches moves, by the scene, the
# USB controller's interrupt (dwc2, ~9,000 a second) and every other program (PND_CPU_ISOLATE: daemons, shells, as
# Maldita Castilla's launcher does) to the second CPU in the levels, where the game's thread limits the frame
# (10/j-19 16.2 ms instead of 17.2 for the programs, 21.0 to 18.5 for the interrupt), and gives them back the first
# in the menus, where the driver's thread does. MiSTer's main program stays on the second. All put back as they
# were when the game ends: the masks noted here
export PND_CPU_ISOLATE="${PND_CPU_ISOLATE-1}"
IRQ=$(awk -F: '/dwc2/ { gsub(/ /, "", $1); print $1; exit }' /proc/interrupts 2> /dev/null)
AFF=; [ -n "$IRQ" ] && AFF=$(cat "/proc/irq/$IRQ/smp_affinity" 2> /dev/null)
MASKS=()
for d in /proc/[0-9]*; do
    p=${d#/proc/} c=
    read -r -d '' c < "$d/cmdline" 2> /dev/null
    [ -n "$c" ] || continue                               # the kernel's threads (/proc's files have no size)
    m=$(taskset -p "$p" 2> /dev/null) && MASKS+=("$p:${m##*: }")
done
restore() {
    [ -n "$AFF" ] && echo "$AFF" > "/proc/irq/$IRQ/smp_affinity" 2> /dev/null
    local e
    for e in "${MASKS[@]}"; do taskset -a -p "${e#*:}" "${e%%:*}" > /dev/null 2>&1; done
}
trap restore EXIT
for p in $(pidof MiSTer); do taskset -ap 2 "$p" > /dev/null 2>&1; done

cd "$D"
nice -n -10 "$PKG/bin/mono-sgen" --agent="$PKG/PndCeleste.exe" Celeste.exe "$@" &
game=$!
trap 'kill $game 2> /dev/null; wait $game; exit 143' TERM INT HUP   # (and then restore)
taskset -p 2 $$ > /dev/null 2>&1                         # this shell only waits
wait $game
