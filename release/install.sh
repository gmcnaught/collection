#!/bin/bash
# pinedra_install.sh - Installs Pinedra Collection (with the Pinedra GPU core and driver it ships) from its package, from MiSTer's Scripts menu
# (release/README.md).
#
#     pinedra_install.sh [PACKAGE]      install, update or repair: PACKAGE, else the newest
#                                       pinedra-gpu-*.tar.gz beside this script, in /media/fat or
#                                       on a USB drive
#     pinedra_install.sh --uninstall    remove Pinedra's files; game data, saves and settings stay
#
# The package holds files below /media/fat: pinedra/VERSION, pinedra/MANIFEST (each file's SHA-256
# and path) and pinedra/KEEP (files an update leaves where they are: the player's own), then
# everything else. One core serves every game (pinedra/config/Pinedra Collection.rbf, from
# 20261120); once a game's data is there Pinedra Collection puts a shortcut into MiSTer's menu
# folder "_Pinedra Collection" ("_Pinedra GPU" until Collection 0.32.0, renamed; NAME.mgl: that core under the game's core name, <setname>; removed without
# the data), which it makes, with its own shortcut (" Pinedra Config.mgl"). The games' own cores of
# a version before (pinedra/DIR/NAME.rbf) go with that version's other files, and so does a core a
# version before moved into the menu folder.
#
# The steps: the space; unpacking into a staging folder on the card (not /tmp: memory); every
# file's SHA-256; Pinedra's daemon stopped; the files put in place, each old one removed first (a
# rename over a file leaks space on exFAT); the files of the version before that this one no longer
# has removed, a game's shortcut with its core; the daemon's line
# added to linux/user-startup.sh when it has none (the file made when there is none), a file the boot
# cannot run it from repaired (pinedrad.sh --startup add); the daemon
# started; each game whose data is there put into the menu (Pinedra Collection's --sync-menu). Game
# data, saves and settings are never touched. Log: /media/fat/pinedra/install.log.
#
# A game's engine only with its game (none by default: it comes once the game's demo or full data is
# installed or downloaded): a game folder's files (the folders pinedra/cores.txt names, Pinedra
# Collection's aside) are installed only where that folder has its game already (its VERSION there:
# an update); the package itself stays as pinedra/package.tar.gz, from which Pinedra Collection
# takes a game's files when its game is installed (pinedra_engine.py), checked against the manifest.
#
# For tests: PND_FAT=DIR installs into DIR instead of /media/fat, and starts or stops no daemon.
FAT=${PND_FAT:-/media/fat}
PND=$FAT/pinedra
# the menu folder: in the folder of MiSTer's menu that Pinedra Collection's Storage page chose
# (settings/paths.cfg, menu=_Computer), at the menu's top without it or where that folder is gone
menu_dir() {
    local p
    p=$(sed -n 's/^menu=//p' "$PND/settings/paths.cfg" 2> /dev/null | tail -n 1)
    case "$p" in '' | */* | .*) p= ;; esac
    if [ -n "$p" ] && [ -d "$FAT/$p" ]; then echo "$FAT/$p/_Pinedra Collection"; else echo "$FAT/_Pinedra Collection"; fi
}
# the menu folder by its name before (_Pinedra GPU until Pinedra Collection 0.32.0): renamed to the new name in
# the same place, or, when that is there already, emptied of Pinedra's shortcuts and taken away
menu_old() {
    local new=$1 old m
    old="${1%/*}/_Pinedra GPU"
    [ -d "$old" ] || return 0
    if [ ! -e "$new" ]; then
        mv "$old" "$new" && return 0
    fi
    for m in "$old"/*.mgl; do
        [ -f "$m" ] && grep -q "pinedra/" "$m" && rm -f "$m"
    done
    rmdir "$old" 2> /dev/null || true
}
MENUDIR=$(menu_dir)
STAGE=$FAT/.pinedra_stage
STARTUP=$FAT/linux/user-startup.sh
LOG=$PND/install.log
GAMES="quakespasm quake2 ioquake3 OpenLara eduke32 prboom-plus nxengine-evo glexcess dsda-doom
       SuperGeometryDust-pinedra voodoo-lights homeworld mdk darkforces-mister pilotwings64 crzytaxi crazytaxi-dc gw2 zg2 kofnw vt2 vf4 vf4image vf4less lumines lumines2 chaosfield-vr2
       chaosfield-naomi-vr2 chaosfield-test-vr2 borderdown-vr2 borderdown-naomi-vr2 powerstone2 gmloader sunstreak sunstreak-hd donutdodo cashcowdx neverball xdelta3 pinedra-config"

say() {
    echo "$*"
    [ -d "$PND" ] && echo "$(date '+%F %T') $*" >> "$LOG"
}
# before anything changed
refuse() {
    say "$*"
    say "Nothing was changed."
    exit 1
}
# after something changed
fail() {
    say "ERROR: $*"
    say "The installation did not finish. Run the installer again; the log is $LOG."
    exit 1
}

game_runs() {
    # shellcheck disable=SC2086
    pidof $GAMES > /dev/null
}

daemon_stop() {
    [ -z "$PND_FAT" ] && [ -x "$PND/pinedrad.sh" ] && "$PND/pinedrad.sh" --stop > /dev/null
}

# the startup lines: a comment and the start, found by the daemon's path; put in and repaired by the
# daemon's own script (pinedrad.sh --startup add: Windows line endings taken out, the line first),
# taken out here
startup_has() { grep -q 'pinedra/pinedrad.sh' "$STARTUP" 2> /dev/null; }
startup_remove() {
    startup_has || return 0
    grep -v -e 'pinedra/pinedrad.sh' -e '^# Pinedra GPU: starts' "$STARTUP" > "$STARTUP.pinedra"
    rm -f "$STARTUP" && mv "$STARTUP.pinedra" "$STARTUP"
}

# a manifest's paths (its lines: the SHA-256, two spaces, the path)
paths() { sed 's/^[0-9a-f]\{64\}  //' "$1"; }

# a core of a version before 20261120 in its game's folder (pinedra/DIR/NAME.rbf), its shortcut in
# the menu folder (the shared core, pinedra/config/Pinedra Collection.rbf, matches too: harmless)
is_core() { case "$1" in pinedra/*/*.rbf) return 0 ;; esac; return 1; }
# a core's place in the menu folder: its shortcut, and where a version before moved it
# a core's shortcut out of the menu: NAME.mgl, a game's core p_NAME's too (0.10.0: its shortcut has the
# game's name)
menu_remove() { local n=${1##*/}; n=${n%.rbf}; rm -f "$MENUDIR/$n.rbf" "$MENUDIR/$n.mgl" "$MENUDIR/${n#p_}.mgl" "$MENUDIR/${n#p_}.mra"; }

uninstall() {
    menu_old "$MENUDIR"           # an install from before Collection 0.32.0: its folder by the old name
    [ -f "$PND/MANIFEST" ] || refuse "Pinedra Collection was not installed from a package here: there is no $PND/MANIFEST."
    game_runs && refuse "A game runs: quit it first."
    say "Removing Pinedra Collection $(cat "$PND/VERSION" 2> /dev/null)"
    daemon_stop
    # KEEP's files are the player's: they stay with the saves
    declare -A keep
    local p
    if [ -f "$PND/KEEP" ]; then
        while IFS= read -r p; do keep[$p]=1; done < "$PND/KEEP"
    fi
    while IFS= read -r p; do
        [ -n "${keep[$p]}" ] && continue
        rm -f "$FAT/$p"
        is_core "$p" && menu_remove "$p"
    done < <(paths "$PND/MANIFEST")
    rm -f "$PND/MANIFEST" "$PND/KEEP" "$PND/VERSION" "$PND/package.tar.gz" "$MENUDIR/ Pinedra Collection.mgl" "$MENUDIR/ Pinedra Config.mgl"
    # the games' shortcuts: each loads a core of Pinedra's (the shared one since 20261120)
    for p in "$MENUDIR"/*.mgl; do
        grep -q '<rbf>pinedra/' "$p" 2> /dev/null && rm -f "$p"
    done
    # the entries of the titles with their own button names (NAME.mra), and the cores' copies they load
    for p in "$MENUDIR"/*.mra; do
        grep -q '<setname>p_' "$p" 2> /dev/null && rm -f "$p"
    done
    rm -f "$MENUDIR"/cores/Pinedra\ *.rbf "$MENUDIR"/cores/Pinedra\ *.new
    rmdir "$MENUDIR/cores" 2> /dev/null
    rmdir "$MENUDIR" 2> /dev/null
    startup_remove
    say "Pinedra Collection is removed. Your game files and saves (games/pinedra, or wherever you moved a game)"
    say "and the settings ($PND/settings) stay: delete those folders to remove them too."
}

install() {
    local pkg=$1 v f
    if [ -z "$pkg" ]; then
        # the newest package: beside this script, on the card, on a USB drive
        pkg=$(for f in "$(dirname "$(readlink -f "$0")")"/pinedra-gpu-*.tar.gz "$FAT"/pinedra-gpu-*.tar.gz \
                       /media/usb*/pinedra-gpu-*.tar.gz; do
                  [ -f "$f" ] || continue
                  v=${f##*/pinedra-gpu-}
                  printf '%s\t%s\n' "${v%.tar.gz}" "$f"
              done | sort -V | tail -n 1 | cut -f 2-)
        [ -n "$pkg" ] || refuse "No package found: put pinedra-gpu-VERSION.tar.gz beside this script (Scripts), into the card's top folder or onto a USB drive."
    fi
    [ -f "$pkg" ] || refuse "No package $pkg."
    game_runs && refuse "A game runs: quit it first."
    mkdir -p "$PND" || refuse "Cannot write to $PND."
    say "Pinedra Collection installer: $pkg"
    [ -f "$PND/VERSION" ] && say "Installed now: $(cat "$PND/VERSION")"

    # the space: the unpacked files, staged on the card, then renamed into place
    local need free
    need=$(gzip -l "$pkg" 2> /dev/null | awk 'NR == 2 { print int($2 / 1024) }')
    [ -n "$need" ] || refuse "The package is damaged (gzip cannot read it): download it again."
    need=$((need + 64 * 1024))
    free=$(df -Pk "$FAT" | awk 'NR == 2 { print $4 }')
    [ "$free" -ge "$need" ] || refuse "Not enough space on the card: $((need / 1024)) MB needed, $((free / 1024)) MB free."

    say "Unpacking ($((need / 1024 - 64)) MB) ..."
    rm -rf "$STAGE"
    mkdir -p "$STAGE" || refuse "Cannot write to $STAGE."
    if ! tar -xzf "$pkg" -C "$STAGE" --no-same-owner 2>> "$LOG"; then
        rm -rf "$STAGE"
        refuse "The package is damaged (tar failed): download it again."
    fi
    [ -f "$STAGE/pinedra/MANIFEST" ] && [ -f "$STAGE/pinedra/VERSION" ] \
        || { rm -rf "$STAGE"; refuse "This is not a Pinedra Collection package."; }
    local version
    version=$(cat "$STAGE/pinedra/VERSION")
    say "Checking the files of Pinedra Collection $version ..."
    if ! (cd "$STAGE" && sha256sum -c --quiet pinedra/MANIFEST) >> "$LOG" 2>&1; then
        rm -rf "$STAGE"
        refuse "The package is damaged (a file's checksum differs): download it again."
    fi

    daemon_stop
    say "Installing ..."
    declare -A keep new game had
    local p d g
    # the game folders, and those whose game is installed (their files are updated, the others wait)
    while IFS='|' read -r g d _; do
        case "$g" in '' | '#'*) continue ;; esac
        [ "$d" = config ] && continue
        game[$d]=1
        [ -f "$PND/$d/VERSION" ] && had[$d]=1
    done < "$STAGE/pinedra/cores.txt"
    # a folder some games share (pinedra/SHARED: "FOLDER GAME ..."): with the first of them
    if [ -f "$STAGE/pinedra/SHARED" ]; then
        while read -r d g; do
            case "$d" in '' | '#'*) continue ;; esac
            game[$d]=1
            for g in $g; do [ -n "${had[$g]}" ] && had[$d]=1; done
        done < "$STAGE/pinedra/SHARED"
    fi
    if [ -f "$STAGE/pinedra/KEEP" ]; then
        while IFS= read -r p; do keep[$p]=1; done < "$STAGE/pinedra/KEEP"
    fi
    local n=0 kept=0 waiting=0 src dst
    while IFS= read -r p; do
        new[$p]=1
        src=$STAGE/$p
        dst=$FAT/$p
        d=${p#pinedra/}
        d=${d%%/*}
        if [ "$p" != "pinedra/$d" ] && [ -n "${game[$d]}" ] && [ -z "${had[$d]}" ]; then
            waiting=$((waiting + 1))
            continue
        fi
        if [ -n "${keep[$p]}" ] && [ -e "$dst" ]; then
            kept=$((kept + 1))
            continue
        fi
        is_core "$p" && rm -f "$MENUDIR/${p##*/}"
        mkdir -p "$(dirname "$dst")" || fail "cannot make the folder for $dst"
        rm -f "$dst" && mv "$src" "$dst" || fail "cannot put $dst in place"
        n=$((n + 1))
    done < <(paths "$STAGE/pinedra/MANIFEST")

    # the version before's files that this one no longer has
    local gone=0
    if [ -f "$PND/MANIFEST" ]; then
        while IFS= read -r p; do
            [ -n "${new[$p]}" ] && continue
            rm -f "$FAT/$p"
            is_core "$p" && menu_remove "$p"
            gone=$((gone + 1))
        done < <(paths "$PND/MANIFEST")
    fi
    for f in MANIFEST KEEP VERSION; do
        [ -f "$STAGE/pinedra/$f" ] || continue
        rm -f "$PND/$f" && mv "$STAGE/pinedra/$f" "$PND/$f" || fail "cannot put $PND/$f in place"
    done
    rm -rf "$STAGE"
    say "$n files installed, $kept of the player's own kept, $gone old ones removed."
    # the package, for the games' files when their games are installed
    if [ "$(readlink -f "$pkg")" != "$(readlink -f "$PND/package.tar.gz")" ]; then
        rm -f "$PND/package.tar.gz.new"
        if cp "$pkg" "$PND/package.tar.gz.new"; then
            rm -f "$PND/package.tar.gz" && mv "$PND/package.tar.gz.new" "$PND/package.tar.gz"
        else
            rm -f "$PND/package.tar.gz.new"
            say "Could not keep the package in $PND: Pinedra Collection cannot install a game's files without it."
        fi
    fi
    [ "$waiting" -gt 0 ] && say "$waiting files of games not installed wait in the package: Pinedra Collection installs a game's with its game."

    local st
    st=$(PND_STARTUP="$STARTUP" "$PND/pinedrad.sh" --startup add) || fail "cannot write the daemon's line into $STARTUP"
    case "$st" in
    added*) say "Added to $STARTUP: Pinedra's daemon, which starts a game when its core loads." ;;
    fixed\ plain) say "Repaired $STARTUP: its Windows line endings kept Pinedra's daemon from starting with the MiSTer." ;;
    fixed) say "Repaired Pinedra's daemon's line in $STARTUP: it starts with the MiSTer again." ;;
    esac
    [ -z "$PND_FAT" ] && "$PND/pinedrad.sh"

    # each game whose data is there into the menu
    local ready
    menu_old "$MENUDIR"
    ready=$(PND_CORES="$MENUDIR" "$PND/config/run.sh" --sync-menu --root "$PND" 2>> "$LOG" | tee -a "$LOG" | tail -n 1)
    sync
    echo
    say "Pinedra Collection $version is installed."
    [ -n "$ready" ] && say "${ready^}: in MiSTer's menu, folder \"Pinedra Collection\"."
    # "N of M games ready to play": the others need their files
    local nr=${ready%% *} nt=${ready#* of }
    nt=${nt%% *}
    if [ "$nr" != "$nt" ]; then
        say "For the other games, start \"Pinedra Collection\" there: it shows each game's files and installs"
        say "them from your copy of the game (GOG or Steam)."
    fi
    case "$pkg" in "$FAT"/*) say "The package can be deleted now: $pkg" ;; esac
}

case "${1:-}" in
--uninstall) uninstall ;;
-h | --help) sed -n '2,8p' "$0" | sed 's/^# \{0,1\}//' ;;
*) install "${1:-}" ;;
esac
