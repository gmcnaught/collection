#!/bin/bash
# Virtua Fighter 4 FT's install steps, on made-up files: the disc's image and the models as two steps of the progress
# (phase 4, then 5), and main.sh: MiSTer.ini's section only after the player's yes, once, and away again with --remove.
set -eu
cd "$(dirname "$0")/../../.."
T=$(mktemp -d "${TMPDIR:-/tmp}/vf4prep.XXXXXX")
trap 'rm -rf "$T"' EXIT
G=$T/pinedra/virtuafighter4 D=$T/pinedra/virtuafighter4/data
mkdir -p "$G/port" "$D"
cp ports/virtuafighter4/*.sh "$G/"
touch "$D/gds-0036f.chd" "$D/vf4tuned.zip"
echo program > "$G/port/MiSTer_VIRTUAFIGHTER4"
printf 'print("expect 2\\nstep 1\\nstep 2\\nrepack 3\\nstep 1\\nstep 2\\nstep 3")\n' > "$G/port/prepare.py"
printf '[MiSTer]\r\nvideo_mode=8' > "$T/MiSTer.ini"
run() { PND_FAT=$T PND_INI_YES=$1 PYTHONDONTWRITEBYTECODE=1 python3 ports/launcher/pinedra_engine.py prepare virtuafighter4; }
run 0 > "$T/out"
[ "$(tr '\n' ' ' < "$T/out")" = "phase 4 files 0 2 0 2 files 1 2 1 2 files 2 2 2 2 phase 5 files 0 3 0 3 files 1 3 1 3 files 2 3 2 3 files 3 3 3 3 ok " ]
[ "$(wc -l < "$T/MiSTer.ini")" = 1 ] && [ ! -e "$T/MiSTer_VIRTUAFIGHTER4" ]       # not asked: nothing of it
cp "$T/MiSTer.ini" "$T/before"
run 1 > /dev/null
grep -qxF '[p_Virtua Fighter 4 FT]' "$T/MiSTer.ini" && grep -qx 'main=MiSTer_VIRTUAFIGHTER4' "$T/MiSTer.ini"
grep -qx 'video_mode=8' "$T/MiSTer.ini" && [ -x "$T/MiSTer_VIRTUAFIGHTER4" ]
cmp -s "$T"/MiSTer.ini.virtuafighter4-* "$T/before"
echo newer > "$G/port/MiSTer_VIRTUAFIGHTER4"
run 0 > /dev/null                                       # an update: the program again, the section once
grep -qx newer "$T/MiSTer_VIRTUAFIGHTER4" && [ "$(grep -c 'Virtua Fighter' "$T/MiSTer.ini")" = 1 ]
printf '[other]\nmain=MiSTer_X\n' >> "$T/MiSTer.ini"
PND_FAT=$T sh "$G/main.sh" --remove
[ ! -e "$T/MiSTer_VIRTUAFIGHTER4" ] && ! grep -q 'Virtua' "$T/MiSTer.ini" && grep -qx 'main=MiSTer_X' "$T/MiSTer.ini"
