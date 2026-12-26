#!/bin/bash
# self_update.sh - pinedra_engine.py's check and update on a made-up card and a made-up update database (files
# by their MD5 beside it, file:// addresses): a newer release is found and named with the top of its changelog,
# a card ahead of the database is not behind it, the update takes the files this card's filter names and no
# others, leaves a kept file and an unchanged file alone, changes nothing when a download is not the database's
# or when it is stopped, and writes the release's name last. A card without update_all's entry (an offline install)
# asks the public database, and an update there writes the entry once its files are in place. Status 0 when every
# case ends as expected.
set -u
L=$(cd "$(dirname "$0")/../../launcher" && pwd)
T=$(mktemp -d "${TMPDIR:-/tmp}/self-update.XXXXXX")
trap 'rm -rf "$T"' EXIT
export PND_UPDATE_LOCK=$T/update.lock    # (not the MiSTer's: two runs of this test do not meet)
export PND_DB_PUBLIC=file://$T/srv/db.json.zip   # (the public database of a card without the entry: the made-up one)
eng() { (cd "$L" && PND_FAT=$T/fat PYTHONDONTWRITEBYTECODE=1 python3 pinedra_engine.py "$@" 2>&1); }
fail=0
want() {                                # want EXPECTED GOT TEXT
    if [ "$1" = "$2" ]; then echo "ok      $3"; else echo "FAILED  $3: expected '$1', got '$2'"; fail=1; fi
}
# a release's tree: REL TITLE, with a changed program, a new file, a game in the filter and one outside it
tree() {
    rm -rf "$T/rel"; mkdir -p "$T/rel/pinedra/config" "$T/rel/pinedra/quake" "$T/rel/pinedra/doom" "$T/rel/pinedra/settings" "$T/rel/Scripts"
    printf 'release %s\nconfig 1\n' "$1" > "$T/rel/pinedra/VERSIONS"
    printf '%s\n' "$1" > "$T/rel/pinedra/VERSION"
    printf 'What is new.\n\n2026-12-%s\n%s\n\n- The first thing.\n- The second   thing.\nA paragraph.\n\n2026-12-01\nAn older one\n\n- Old.\n' "${1:6:2}" "$2" > "$T/rel/pinedra/CHANGELOG.txt"
    printf 'program of %s\n' "$1" > "$T/rel/pinedra/config/pinedra-config"
    printf 'the same in every release\n' > "$T/rel/pinedra/same.txt"
    printf 'quake of %s\n' "$1" > "$T/rel/pinedra/quake/run.sh"
    printf 'doom of %s\n' "$1" > "$T/rel/pinedra/doom/run.sh"
    printf 'defaults of %s\n' "$1" > "$T/rel/pinedra/settings/all.cfg"
    printf 'setup of %s\n' "$1" > "$T/rel/Scripts/pinedra_setup.sh"
    [ "$1" = 20261224 ] || printf 'new in %s\n' "$1" > "$T/rel/pinedra/new.txt"
}
# the tree's database: as release/db.sh tags the files (a game's folder: the game; all else: "pinedra")
mkdb() {
    rm -rf "$T/srv"; mkdir -p "$T/srv/files"            # (anew: a pipe of the case before would hold the next writer)
    python3 - "$T/rel" "$T/srv" <<'P'
import hashlib, json, os, sys, zipfile
tree, out = sys.argv[1], sys.argv[2]
files = {}
for d, _, names in os.walk(tree):
    for n in names:
        full = os.path.join(d, n); path = os.path.relpath(full, tree)
        data = open(full, "rb").read(); md5 = hashlib.md5(data).hexdigest()
        open(os.path.join(out, "files", md5), "wb").write(data)
        parts = path.split("/")
        t = parts[1] if len(parts) > 2 and parts[0] == "pinedra" else "base"
        e = {"hash": md5, "size": len(data), "url": "file://" + os.path.join(out, "files", md5),
             "tags": [t] if t in ("quake", "doom") else [t, "pinedra"]}
        if path == "pinedra/settings/all.cfg":
            e["overwrite"] = False
        files[path] = e
files["pinedra/../outside.txt"] = dict(files["pinedra/same.txt"])
files["games/elsewhere.txt"] = dict(files["pinedra/same.txt"])
db = {"v": 1, "db_id": "pinedra_gpu", "default_options": {"filter": "pinedra quake doom"}, "files": files}
with zipfile.ZipFile(os.path.join(out, "db.json.zip"), "w") as z:
    z.writestr("pinedra_gpu.json", json.dumps(db))
P
}
card() {                                # the card as a release's tree, the drop-in with FILTER ("" for none)
    rm -rf "$T/fat"; mkdir -p "$T/fat"; cp -a "$T/rel/." "$T/fat/"; rm -rf "$T/fat/pinedra/doom"
    printf '[pinedra_gpu]\ndb_url = file://%s/srv/db.json.zip\n' "$T" > "$T/fat/downloader_pinedra_gpu.ini"
    [ -z "${1-}" ] || printf 'filter = %s\n' "$1" >> "$T/fat/downloader_pinedra_gpu.ini"
}
one() { tr '\n' '|' ; }
left() { find "$T/fat" -name '*.update' | wc -l | tr -d ' '; }

# --- check
tree 20261224 "The release before"; mkdb; card "pinedra quake"
want "current|ok|" "$(eng check | one)" "the card is the database's release: current"
tree 20261225 "Fixes for two games"; mkdb
want "update 20261225|title Fixes for two games|item The first thing.|item The second thing.|item A paragraph.|ok|" "$(eng check | one)" "a newer release: named, with the top of its changelog"
want "program of 20261224" "$(cat "$T/fat/pinedra/config/pinedra-config")" "... and the check wrote nothing"
printf 'release 20261226\n' > "$T/fat/pinedra/VERSIONS"
want "current|ok|" "$(eng check | one)" "a card ahead of the database (a test version): current"
want "current|ok|" "$(eng update | one)" "... and an update there does nothing"
printf 'release 20261224b\n' > "$T/fat/pinedra/VERSIONS"
want "update 20261225|" "$(eng check | head -1 | one)" "a release with a letter is older than the next day's"
printf 'release 20261225\n' > "$T/fat/pinedra/VERSIONS"
tree 20261225b "A second one that day"; mkdb
want "update 20261225b|" "$(eng check | head -1 | one)" "... and older than the same day's with a letter"
printf 'release dev\n' > "$T/fat/pinedra/VERSIONS"
want "current|ok|" "$(eng check | one)" "a card whose release has no date for a name: current"
tree 20261224 x; mkdb; card "pinedra quake"; tree 20261225 "Fixes for two games"; mkdb
printf '[pinedra_gpu]\n' > "$T/fat/downloader_pinedra_gpu.ini"
want "error no database: update_all's drop-in is not there|" "$(eng check | one; true)" "an entry that names no address: an error line"
eng check > /dev/null; want 1 $? "... and status 1"

# --- update
tree 20261224 x; mkdb; card "pinedra quake"; tree 20261225 "Fixes for two games"; mkdb
echo "the player's settings" > "$T/fat/pinedra/settings/all.cfg"
echo "left by an update cut short" > "$T/fat/pinedra/same.txt.update"
touch -d '2020-01-01' "$T/fat/pinedra/same.txt"; S=$(stat -c %Y "$T/fat/pinedra/same.txt")
O=$(eng update)
want "updated 7|release 20261225|ok|" "$(echo "$O" | tail -3 | cut -d' ' -f1-2 | one)" "an update: seven files (program, new file, changelog, the game's, the setup script, VERSION, VERSIONS)"
want "phase 1|phase 2|phase 3|" "$(echo "$O" | grep '^phase' | one)" "... through its three phases"
want "program of 20261225|new in 20261225|quake of 20261225|setup of 20261225|release 20261225" "$(cat "$T/fat/pinedra/config/pinedra-config" "$T/fat/pinedra/new.txt" "$T/fat/pinedra/quake/run.sh" "$T/fat/Scripts/pinedra_setup.sh" | tr '\n' '|')$(head -1 "$T/fat/pinedra/VERSIONS")" "... the files are the new release's"
want "the player's settings" "$(cat "$T/fat/pinedra/settings/all.cfg")" "... a file the player keeps is left"
want "$S" "$(stat -c %Y "$T/fat/pinedra/same.txt")" "... a file that is the same is not written"
want no "$([ -e "$T/fat/pinedra/doom" ] && echo yes || echo no)" "... a game the filter does not name gets nothing"
want "no no" "$([ -e "$T/fat/outside.txt" ] && echo yes || echo no) $([ -e "$T/fat/games" ] && echo yes || echo no)" "... a path outside Pinedra's own is not taken"
want 0 "$(left)" "... nothing is left beside the files"
want "current|ok|" "$(eng update | one)" "the update again: current"
want "-rwxr-xr-x" "$(stat -c %A "$T/fat/pinedra/config/pinedra-config")" "the new program can run"

# without a filter line: the database's default, here with both games
tree 20261224 x; mkdb; card ""; tree 20261225 "Fixes for two games"; mkdb
eng update > /dev/null
want "quake of 20261225|doom of 20261225|" "$(cat "$T/fat/pinedra/quake/run.sh" "$T/fat/pinedra/doom/run.sh" 2>&1 | one)" "no filter line: the database's default filter"
# a term left out
tree 20261224 x; mkdb; card "pinedra quake doom !quake"; tree 20261225 "Fixes for two games"; mkdb
eng update > /dev/null
want "quake of 20261224|doom of 20261225|" "$(cat "$T/fat/pinedra/quake/run.sh" "$T/fat/pinedra/doom/run.sh" 2>&1 | one)" "a term with ! in front leaves its files out"

# a download that is not the database's: nothing changes
tree 20261224 x; mkdb; card "pinedra quake"; tree 20261225 "Fixes for two games"; mkdb
B=$(md5sum < "$T/rel/pinedra/quake/run.sh" | cut -c1-32); echo "tampered" > "$T/srv/files/$B"
O=$(eng update); st=$?
want "1 error the download of pinedra/quake/run.sh failed (came different from the database's): is the MiSTer online?" "$st $(echo "$O" | tail -1)" "a file that came different: an error"
want "program of 20261224|quake of 20261224|release 20261224|no" "$(cat "$T/fat/pinedra/config/pinedra-config" "$T/fat/pinedra/quake/run.sh" | tr '\n' '|')$(head -1 "$T/fat/pinedra/VERSIONS")|$([ -e "$T/fat/pinedra/new.txt" ] && echo yes || echo no)" "... and nothing was put in place"
want 0 "$(left)" "... and nothing is left beside the files"
want "update 20261225|" "$(eng check | head -1 | one)" "... the card still counts as the release before"

# stopped while a file arrives (its address a pipe nobody writes to): "stopped", status 0, nothing changed
tree 20261224 x; mkdb; card "pinedra quake"; tree 20261225 "Fixes for two games"; mkdb
B=$(md5sum < "$T/rel/pinedra/quake/run.sh" | cut -c1-32); rm "$T/srv/files/$B"; mkfifo "$T/srv/files/$B"
(cd "$L" && PND_FAT=$T/fat PYTHONDONTWRITEBYTECODE=1 exec python3 pinedra_engine.py update > "$T/stop.out" 2>&1) & P=$!
for i in $(seq 1 100); do grep -q '^phase 2' "$T/stop.out" 2>/dev/null && break; sleep 0.1; done
sleep 0.5; kill -TERM $P; wait $P; st=$?
want "0 stopped" "$st $(tail -1 "$T/stop.out")" "SIGTERM while a file arrives: stopped, status 0"
want "program of 20261224|release 20261224|0" "$(cat "$T/fat/pinedra/config/pinedra-config")|$(head -1 "$T/fat/pinedra/VERSIONS")|$(left)" "... nothing in place, nothing left beside"

# the program that started it ends while a file arrives (Pinedra Collection, its core taken away): the update ends
# at the next file with nothing changed
tree 20261224 x; mkdb; card "pinedra quake"; tree 20261225 "Fixes for two games"; mkdb
B=$(md5sum < "$T/rel/pinedra/quake/run.sh" | cut -c1-32); rm "$T/srv/files/$B"; mkfifo "$T/srv/files/$B"
(cd "$L" && PND_FAT=$T/fat PYTHONDONTWRITEBYTECODE=1 exec sh -c 'python3 pinedra_engine.py update > "$1" 2>&1 & echo $! > "$2"; sleep 1.5' sh "$T/orphan.out" "$T/orphan.pid")
P=$(cat "$T/orphan.pid")
cat "$T/rel/pinedra/quake/run.sh" > "$T/srv/files/$B"           # the file arrives after all
for i in $(seq 1 50); do kill -0 "$P" 2>/dev/null || break; sleep 0.1; done
want "stopped" "$(tail -1 "$T/orphan.out")" "the program that started it is gone: stopped"
want "program of 20261224|release 20261224|0" "$(cat "$T/fat/pinedra/config/pinedra-config")|$(head -1 "$T/fat/pinedra/VERSIONS")|$(left)" "... nothing in place, nothing left beside"

# two at once: the second one says so
tree 20261224 x; mkdb; card "pinedra quake"; tree 20261225 "Fixes for two games"; mkdb
B=$(md5sum < "$T/rel/pinedra/quake/run.sh" | cut -c1-32); rm "$T/srv/files/$B"; mkfifo "$T/srv/files/$B"
(cd "$L" && PND_FAT=$T/fat PYTHONDONTWRITEBYTECODE=1 exec python3 pinedra_engine.py update > "$T/first.out" 2>&1) & P=$!
for i in $(seq 1 100); do grep -q '^phase 2' "$T/first.out" 2>/dev/null && break; sleep 0.1; done
want "error an update of Pinedra is running already" "$(eng update | tail -1)" "a second update beside a running one: an error"
kill -TERM $P; wait $P

# --- a card without update_all's entry (an offline install): the public database, and the entry after an update
INI=$T/fat/downloader_pinedra_gpu.ini
offcard() { card ""; rm "$INI"; }
there() { [ -e "$1" ] && echo yes || echo no; }
tree 20261224 x; mkdb; offcard; tree 20261225 "Fixes for two games"; mkdb
want "noentry|update 20261225|title Fixes for two games|" "$(eng check | head -3 | one)" "no entry: 'noentry', and the public database names the newer release"
want no "$(there "$INI")" "... the check wrote no entry"
O=$(eng update); st=$?
want "1 error no database: update_all's drop-in is not there" "$st $(echo "$O" | tail -1)" "a plain update there: an error, as before"
O=$(eng update --entry quake)
want "entry downloader_pinedra_gpu.ini|updated 7|release 20261225|ok|" "$(echo "$O" | tail -4 | cut -d' ' -f1-2 | one)" "update --entry: the update, and the entry written before its end"
want "[pinedra_gpu]|db_url = file://$T/srv/db.json.zip|filter = pinedra quake|" "$(one < "$INI")" "... the entry: the section, the public database's address, the filter with the folder named"
want "program of 20261225|quake of 20261225|no" "$(cat "$T/fat/pinedra/config/pinedra-config" "$T/fat/pinedra/quake/run.sh" | one)$(there "$T/fat/pinedra/doom")" "... Pinedra's files and the named game's, no other game's"
want "current|ok|" "$(eng check | one)" "... and the card is one with the entry from then on"
# the card at the database's release already: the entry all the same
tree 20261225 "Fixes for two games"; mkdb; offcard
want "entry downloader_pinedra_gpu.ini|current|ok|" "$(eng update --entry quake doom | one)" "update --entry on a card that is current: the entry, nothing else"
want "filter = pinedra doom quake" "$(tail -1 "$INI")" "... its filter with both folders, in order"
# a card that has the entry: its own filter counts, the file stays as it is
tree 20261224 x; mkdb; card "pinedra doom"; tree 20261225 "Fixes for two games"; mkdb
B4=$(md5sum < "$INI")
eng update --entry quake > /dev/null
want "quake of 20261224|doom of 20261225|same" "$(cat "$T/fat/pinedra/quake/run.sh" "$T/fat/pinedra/doom/run.sh" | one)$([ "$B4" = "$(md5sum < "$INI")" ] && echo same || echo changed)" "update --entry on a card with the entry: the entry's filter, the file untouched"
# a file of that name without the section keeps its lines
tree 20261224 x; mkdb; offcard; tree 20261225 "Fixes for two games"; mkdb
printf '; my notes\n[other_db]\ndb_url = x' > "$INI"
eng update --entry > /dev/null
want "; my notes|[other_db]|db_url = x|[pinedra_gpu]|db_url = file://$T/srv/db.json.zip|filter = pinedra|" "$(one < "$INI")" "a file of the entry's name without the section: its lines kept, the section after them"
# a download that is not the database's: no entry
tree 20261224 x; mkdb; offcard; tree 20261225 "Fixes for two games"; mkdb
B=$(md5sum < "$T/rel/pinedra/quake/run.sh" | cut -c1-32); echo "tampered" > "$T/srv/files/$B"
eng update --entry quake > /dev/null; st=$?
want "1 no release 20261224" "$st $(there "$INI") $(head -1 "$T/fat/pinedra/VERSIONS")" "a failed update there: no entry, the card as it was"
# stopped: no entry
tree 20261224 x; mkdb; offcard; tree 20261225 "Fixes for two games"; mkdb
B=$(md5sum < "$T/rel/pinedra/quake/run.sh" | cut -c1-32); rm "$T/srv/files/$B"; mkfifo "$T/srv/files/$B"
(cd "$L" && PND_FAT=$T/fat PYTHONDONTWRITEBYTECODE=1 exec python3 pinedra_engine.py update --entry quake > "$T/stop2.out" 2>&1) & P=$!
for i in $(seq 1 100); do grep -q '^phase 2' "$T/stop2.out" 2>/dev/null && break; sleep 0.1; done
sleep 0.5; kill -TERM $P; wait $P; st=$?
want "0 stopped no" "$st $(tail -1 "$T/stop2.out") $(there "$INI")" "a stopped update there: no entry"
# the public database does not answer (a MiSTer that is not online)
tree 20261224 x; mkdb; offcard
O=$(PND_DB_PUBLIC=file://$T/none.zip eng check); st=$?
want "1 noentry|error the database could not be read" "$st $(echo "$O" | one | cut -c1-44)" "no entry and no answer from the public database: an error, status 1"

[ $fail = 0 ] && echo "self_update: all cases as expected" || echo "self_update: FAILED"
exit $fail
