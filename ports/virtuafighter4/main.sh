#!/bin/sh
# main.sh: the port's MiSTer main program (port/MiSTer_VIRTUAFIGHTER4), which adds the game's options to the OSD, put
# on the card, and its section in MiSTer.ini: [p_Virtua Fighter 4 FT] with main=MiSTer_VIRTUAFIGHTER4. The section is
# added only when the player said yes to it (PND_INI_YES=1, from Pinedra Collection's question), once, after a dated
# copy of MiSTer.ini. The game runs without either: then its OSD has the core's own lines alone.
#   main.sh --remove    takes the section and the program away
cd "$(dirname "$0")" || exit 1
FAT=${PND_FAT:-/media/fat}
INI=$FAT/MiSTer.ini MAIN=MiSTer_VIRTUAFIGHTER4 SECTION='[p_Virtua Fighter 4 FT]'
has() { tr -d '\r' < "$INI" 2> /dev/null | sed 's/[ 	]*$//' | grep -qxF "$SECTION"; }
keep() { [ ! -f "$INI" ] || cp -p "$INI" "$INI.virtuafighter4-$(date +%Y%m%d-%H%M%S)"; }

if [ "$1" = --remove ]; then
    if has; then
        keep && awk -v s="$SECTION" '/^\[/ { h = $0; sub(/[ \t\r]+$/, "", h); skip = h == s } !skip' "$INI" > "$INI.new" &&
            cat "$INI.new" > "$INI" && rm -f "$INI.new" || exit 1
    fi
    rm -f "$FAT/$MAIN"
    exit 0
fi

[ -f "port/$MAIN" ] || exit 0
has || [ "$PND_INI_YES" = 1 ] || exit 0
if ! cmp -s "port/$MAIN" "$FAT/$MAIN"; then     # (renamed into place: the one there may be running)
    cp "port/$MAIN" "$FAT/$MAIN.new" && chmod 755 "$FAT/$MAIN.new" && mv -f "$FAT/$MAIN.new" "$FAT/$MAIN" ||
        { echo "$MAIN could not be written to $FAT"; exit 1; }
fi
if ! has; then
    keep || { echo "MiSTer.ini could not be copied"; exit 1; }
    if [ -s "$INI" ] && [ -n "$(tail -c 1 "$INI")" ]; then echo >> "$INI"; fi
    printf '\n%s\nmain=%s\n' "$SECTION" "$MAIN" >> "$INI" || { echo "MiSTer.ini could not be written"; exit 1; }
fi
