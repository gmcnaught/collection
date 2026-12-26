#!/bin/bash
# osd_lines.sh - a title's own lines in MiSTer's OSD (ports/launcher/pinedrad.sh, osd_lines and osd_rest, with
# ports/launcher/pinedra_osd.py) against a control block made up here: a file the tool maps in place of the
# core's memory (PND_OSD_MEM), which this script's devmem reads too. The two functions are taken out of the
# daemon's file. Checked: the menu text the core gets (the title's items, then the Video page's two lines,
# the pad's names and the core's version from its own word), the number that makes the core take it, the
# hide mask left as it was, the variables the title's start script gets (the choices MiSTer loaded), a core
# that takes no lines, a file with a mistake, a title without the file, a line that tries to set another
# variable, and that MiSTer's main program finds the item it draws for every line (its two counts, as its
# menu makes them). Status 0 when all of it holds.
set -u
D=$(cd "$(dirname "$0")/../../launcher" && pwd)
eval "$(sed -n '/^osd_lines() {$/,/^}$/p; /^osd_rest() {$/,/^}$/p' "$D/pinedrad.sh")"
declare -F osd_lines > /dev/null && declare -F osd_rest > /dev/null || { echo "osd_lines: not found in pinedrad.sh"; exit 1; }
command -v python3 > /dev/null || { echo "osd_lines: no python3"; exit 1; }
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
PND=$T/pinedra
mkdir -p "$PND/game" "$PND/plain"
cp "$D/pinedra_osd.py" "$PND/"
export PND_OSD_MEM=$T/mem
LOG=$T/log
log() { echo "$*" >> "$LOG"; }
fail=0
ok() { printf 'ok    %s\n' "$1"; }
bad() { printf 'FAIL  %s\n' "$1"; fail=1; }

# the control block: 0x5000 bytes, the words little-endian
w32() { python3 -c 'import struct,sys; f=open(sys.argv[1],"r+b"); f.seek(int(sys.argv[2],0)); f.write(struct.pack("<I",int(sys.argv[3],0)&0xFFFFFFFF))' "$PND_OSD_MEM" "$1" "$2"; }
r32() { python3 -c 'import struct,sys; f=open(sys.argv[1],"rb"); f.seek(int(sys.argv[2],0)); print(struct.unpack("<I",f.read(4))[0])' "$PND_OSD_MEM" "$1"; }
text() { python3 -c 'import sys; b=open(sys.argv[1],"rb").read()[0x3000:0x3000+928*8:8]; sys.stdout.write(b.split(b"\0")[0].decode("ascii"))' "$PND_OSD_MEM"; }
devmem() {      # devmem ADDRESS 32: the word read, as the MiSTer's prints it
    printf '0x%08X\n' "$(r32 $(( $1 - 0x31000000 )))"
}
core() {        # core LEVEL: a GL core of this level, version 1.7.0, the hide mask 1 with its tag
    head -c $(( 0x5000 )) /dev/zero > "$PND_OSD_MEM"
    w32 0x10 0x52444E50; w32 0x14 "$1"
    w32 0x58 $(( 7 << 16 | 0 )); w32 0x5C 1
    w32 0x60 1; w32 0x64 0x45444948
    : > "$LOG"
    # (the title's shell is the daemon's with these exported: none of an earlier case)
    for v in $(compgen -v PND_OSD_); do [ "$v" = PND_OSD_MEM ] || unset "$v"; done
}

cat > "$PND/game/osd.txt" <<'END'
# the title's lines
detail = Detail: Low, Medium, High
music  = Music: On, Off
coin   = Insert coin
[Sound]
reverb = Reverb: Off, Room, Hall, Cave
END
REST='P1,Video;P1-,Set in Pinedra Collection;P1-,(Settings: Display);-;J,A,B,X,Y,L,R,Select,Start,L2,R2,L3,R3;jn,A,B,X,Y,L,R,Select,Start;V,v1.7.0;'
OWN='O[26:25],Detail,Low,Medium,High;O[27],Music,On,Off;R[28],Insert coin;P2,Sound;P2O[30:29],Reverb,Off,Room,Hall,Cave;'

# a core that takes lines, with the choices MiSTer loaded for the title: Detail High (2), Music Off (1), Reverb Hall (2)
core 22
w32 0x2010 $(( 2 << 25 | 1 << 27 | 2 << 29 ))
osd_lines game
[ "$(text)" = "$OWN$REST" ] && ok "the menu text: the title's items, then the core's own for Pinedra's titles" ||
    { bad "the menu text"; text; echo; }
n=$(( $(r32 0x60) >> 16 & 255 ))
[ "$n" != 0 ] && ok "a number for the core at 0x60 [23:16] ($n)" || bad "no number at 0x60"
[ $(( $(r32 0x60) & 0xFFFF )) = 1 ] && [ "$(r32 0x64)" = $(( 0x45444948 )) ] && ok "the hide mask and its tag as they were" ||
    bad "the hide mask: $(r32 0x60)"
[ "${PND_OSD_DETAIL-}/${PND_OSD_MUSIC-}/${PND_OSD_REVERB-}" = 2/1/2 ] && ok "the title's shell has the player's choices" ||
    bad "the choices: ${PND_OSD_DETAIL-}/${PND_OSD_MUSIC-}/${PND_OSD_REVERB-}"
[ "${PND_OSD_MAP-}" = "detail:25:2:3,music:27:1:2,coin:28:0:0,reverb:29:2:4" ] && ok "PND_OSD_MAP for the driver's calls" ||
    bad "PND_OSD_MAP: ${PND_OSD_MAP-}"
[[ ${PND_OSD_PULSED-} =~ ^0x[0-9a-f]{16}$ ]] && ok "PND_OSD_PULSED" || bad "PND_OSD_PULSED: ${PND_OSD_PULSED-}"
grep -q "game: its own lines in the OSD (3 options)" "$LOG" && ok "said in the log" || { bad "the log"; cat "$LOG"; }
# a second title on the same core: another number
osd_lines game
m=$(( $(r32 0x60) >> 16 & 255 ))
[ "$m" != 0 ] && [ "$m" != "$n" ] && ok "the next start's number is another one ($m)" || bad "the next number: $m after $n"
# the daemon writes the mask alone at main's second note of a load (osd): the text stays, 0 is no number
w32 0x60 1
[ "$(text)" = "$OWN$REST" ] && ok "a write of the mask alone leaves the text" || bad "the text after a mask write"

# main's two counts over the text a title's lines make (its menu: the lines it draws, and the item it
# takes for a chosen line): the same item for every line of every page
python3 - "$(text)" <<'END' && ok "main takes the item it draws for every line, on both pages" || bad "main's counts are out of step"
import sys
DRAWN = 'PFSTRtrOo'
items = ('Pinedra;;-;h0H1R[63],Quit to Pinedra Collection;h0H1-' + '.' * 40 + ';' + sys.argv[1]).split(';')[2:-1]
def strip(p):
    page = 0
    while p[:1] in 'HhDd' and len(p) > 2: p = p[2:]
    if p[:1] == 'P' and p[2:3] != ',': page, p = int(p[1]), p[2:]
    return page, p
bad = 0
for page in (0, 1, 2):
    drawn = [i for i, it in enumerate(items) if strip(it)[0] == page and strip(it)[1][:1] in DRAWN]
    counted = [i for i, it in enumerate(items) if strip(it)[0] == page and strip(it)[1][:1] >= 'A']
    for line, i in enumerate(drawn):
        if line >= len(counted) or counted[line] != i:
            print('page %d, line %d: drawn %r, taken %r' % (page, line, items[i], items[counted[line]] if line < len(counted) else None))
            bad = 1
sys.exit(bad)
END

# a core before the lines: nothing written, every option at its first choice, no table
core 21
w32 0x2010 $(( 2 << 25 ))
osd_lines game
[ -z "$(text)" ] && [ $(( $(r32 0x60) >> 16 & 255 )) = 0 ] && ok "a core of level 21: nothing written" || bad "a core of level 21 was written to"
[ "${PND_OSD_DETAIL-}/${PND_OSD_MUSIC-}/${PND_OSD_REVERB-}" = 0/0/0 ] && [ -z "${PND_OSD_MAP+x}" ] &&
    ok "a core of level 21: every option at its first choice, no table" || bad "level 21: ${PND_OSD_DETAIL-}/${PND_OSD_MAP-}"
grep -q "this core shows no lines of a title" "$LOG" && ok "said in the log" || { bad "the log"; cat "$LOG"; }

# a title without the file
core 22
osd_lines plain
[ -z "$(text)" ] && [ -z "$(compgen -v PND_OSD_ | grep -v '^PND_OSD_MEM$')" ] && [ ! -s "$LOG" ] &&
    ok "a title without osd.txt: nothing" || bad "a title without osd.txt"

# a file with a mistake: the title starts without lines
mkdir -p "$PND/wrong"
printf 'detail = Detail: Low\n' > "$PND/wrong/osd.txt"
core 22
osd_lines wrong; st=$?
[ $st = 0 ] && [ -z "$(text)" ] && [ -z "$(compgen -v PND_OSD_ | grep -v '^PND_OSD_MEM$')" ] &&
    grep -q "wrong: no lines of its own" "$LOG" && ok "a file with a mistake: no lines, said in the log, the start goes on" ||
    { bad "a file with a mistake (status $st)"; cat "$LOG"; }

# more text than the menu holds
mkdir -p "$PND/long"
for i in $(seq 1 30); do echo "o$i = Option number $i: First choice, Second one, A third"; done > "$PND/long/osd.txt"
core 22
osd_lines long
[ -z "$(text)" ] && grep -q "long: no lines of its own" "$LOG" && ok "more text than the menu holds: no lines" || bad "a file too long"

# a name cannot reach another variable, and what is not the tool's line is not exported
mkdir -p "$PND/sly"
printf 'path = Path: A, B\nld_preload = Library: X, Y\n' > "$PND/sly/osd.txt"
core 22
before=$PATH
osd_lines sly
[ "$PATH" = "$before" ] && [ "${PND_OSD_PATH-}" = 0 ] && [ "${PND_OSD_LD_PRELOAD-}" = 0 ] && [ -z "${LD_PRELOAD+x}" ] &&
    ok "names become PND_OSD_ variables alone" || bad "a name reached another variable"

# no tool beside the daemon
mv "$PND/pinedra_osd.py" "$T/"
core 22
osd_lines game; st=$?
[ $st = 0 ] && [ -z "$(text)" ] && grep -q "no pinedra_osd.py" "$LOG" && ok "no tool: said in the log, the start goes on" || bad "no tool"
mv "$T/pinedra_osd.py" "$PND/"

# the version in the rest is the core's own
core 22
w32 0x58 $(( 12 << 16 | 3 )); w32 0x5C 2
[ "$(osd_rest | tail -n 1)" = "V,v2.12.3;" ] && ok "the version line from the core's word" || bad "the version line: $(osd_rest | tail -n 1)"

exit $fail
