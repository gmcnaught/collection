#!/bin/sh
# Virtua Fighter 4 FT on the SPEC VR2 core, started by pinedrad.sh when the core "p_Virtua Fighter 4 FT" loads.
# The program (port/vf4, from the release pinned in build.sh) writes the core's lists itself: no driver.
# Status 75: another core was loaded. Any other that is not 0: the log's last line says why.
cd "$(dirname "$0")" || exit 1
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-virtuafighter4}"
PKG=$PWD
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 1
[ -x "$PKG/port/vf4" ] || { echo "run.sh: the program is not installed ($PKG/port/vf4)"; exit 1; }
out=$(sh "$PKG/prepare.sh") || { echo "$out" | tail -n 1; exit 1; }
[ -f "$D/vf41_s.dec" ] || {
    echo "run.sh: no vf41_s.dec in $D: install MAME's vf4tuned set (vf4tuned.zip and gds-0036f.chd)"
    exit 1
}

# The processor's clock while the game runs: the player's choice in Pinedra Collection (settings/all.cfg's
# cpu_mhz=; this game's own line wins, settings.sh's PND_CPU_FORCE), set through Pinedra's library and
# put back when the game ends, as crazytaxi/run.sh does. Prints the clock found. A fight needs 1000 MHz
# for 30 frames a second.
pnd_clock() {
    python3 - "$1" 2> /dev/null << 'EOF'
import ctypes, sys
try:
    gl = ctypes.CDLL("/media/fat/pinedra/lib/libGL.so.1")
    was = gl.pnd_gl_cpu_mhz()
    want = int(sys.argv[1]) if sys.argv[1].isdigit() else 0
    if want in (800, 1000, 1200) and want != was:
        gl.pnd_gl_cpu_set(want)
    print(was)
except Exception:
    pass
EOF
}
want=${PND_CPU_FORCE-$(sed -n 's/^cpu_mhz=\([0-9]*\).*/\1/p' /media/fat/pinedra/settings/all.cfg 2> /dev/null | tail -n 1)}
was=$(pnd_clock "$want")
back() { [ -z "$was" ] || pnd_clock "$was" > /dev/null; was=; }
trap 'back; exit 143' TERM HUP INT

# the start animation, when the player has it on: the core's own program plays it
if [ -x "$PKG/../vr2core/splash" ]; then
    "$PKG/../vr2core/splash"
    case $? in 3 | 75) back; exit 75 ;; esac
fi

# The game's options: the OSD's (the port's MiSTer main writes them) and Detail on the game's page, in one file, read
# here because the shared settings.sh knows no title's own rows. What is not in it is as the program has it.
option() { sed -n "s/^$1=\([0-9]\).*/\1/p" "/media/fat/pinedra/settings/${PND_GAME:-virtuafighter4}.cfg" 2> /dev/null | tail -n 1; }
if [ "$(option full_detail)" = 1 ]; then export VF4_LESS_FILE=0; else export VF4_LESS_FILE="$D/models.less"; fi
[ "$(option fight_60)" = 1 ] && export VF4_30FPS=0
[ "$(option reverb_off)" = 1 ] && export VF4_SOUND_FX=0
[ "$(option freeplay)" = 1 ] && export VF4_FREEPLAY=1

# Scores, settings and cards are in nvram.bin in the data folder. The OSD's card pages come from the port's MiSTer main,
# which shares this file with the program; without it nothing is there to wait for.
[ -f "${PND_FAT:-/media/fat}/MiSTer_VIRTUAFIGHTER4" ] && export VF4_NVRAM=/tmp/vf4_nvram
# VF.NET, off unless chosen on the game's page: the port's server, or the one named in the data folder's server.txt
# (ca.pem beside it: its root certificate, when it is not one of Let's Encrypt's)
if [ "$(option vfnet)" = 1 ]; then
    export VF4_SERVER=vfnet.cloud-ip.cc
    [ -f "$D/server.txt" ] && export VF4_SERVER="$(sed -n '/^[[:space:]]*[^#[:space:]]/{s/[[:space:]]//g;p;q;}' "$D/server.txt")"
    [ -f "$D/ca.pem" ] && export VF4_CA="$D/ca.pem"
fi

export PND_CPU_MHZ=0            # the clock is the player's, set above
cd "$D" || { back; exit 1; }
LD_LIBRARY_PATH="$PKG/port/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" "$PKG/port/vf4" "$D/vf41_s.dec"
s=$?
back
exit "$s"
