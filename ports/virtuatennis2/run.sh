#!/bin/sh
# Virtua Tennis 2 on the SPEC VR2 core, started by pinedrad.sh when the core "p_Virtua Tennis 2" loads.
# The program (port/vt2, from the release pinned in build.sh) writes the core's lists itself: no driver.
# Status 75: another core was loaded. Any other that is not 0: the log's last line says why.
cd "$(dirname "$0")" || exit 1
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-virtuatennis2}"
PKG=$PWD
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 1
[ -x "$PKG/port/vt2" ] || { echo "run.sh: the program is not installed ($PKG/port/vt2)"; exit 1; }
out=$(sh "$PKG/prepare.sh") || { echo "$out" | tail -n 1; exit 1; }
[ -f "$D/vt2.dec" ] || {
    echo "run.sh: no vt2.dec in $D: install MAME's vtennis2 set (vtennis2.zip and gds-0015a.chd)"
    exit 1
}

# The processor's clock while the game runs: the player's choice in Pinedra Collection (settings/all.cfg's
# cpu_mhz=; this game's own line wins, settings.sh's PND_CPU_FORCE), set through Pinedra's library and
# put back when the game ends, as crazytaxi/run.sh does. Prints the clock found. A match needs 1000 MHz
# for 60 frames a second.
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

export PND_CPU_MHZ=0            # the clock is the player's, set above: not the program's own vt2.ini
LD_LIBRARY_PATH="$PKG/port/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" "$PKG/port/vt2" --data "$D"
s=$?
back
exit "$s"
