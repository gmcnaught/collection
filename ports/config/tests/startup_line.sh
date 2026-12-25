#!/bin/bash
# The daemon's line in linux/user-startup.sh (ports/launcher/pinedrad.sh --startup): put in, an older line
# repaired into it, and what the line does: with the daemon's file there it starts it at once, with the file
# coming later (Pinedra's folder on a network drive, mounted after the boot ran the line) it waits for it, and
# it gives up at its limit. The boot is not held up. On made-up files: the line's path and limit are swapped
# for the test's own.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/startup.XXXXXX")
trap 'rm -rf "$T"' EXIT
D=../launcher/pinedrad.sh
S="$T/user-startup.sh"
# added to a file that has none, first below the #! line
printf '#!/bin/sh\necho other\n' > "$S"
[ "$(PND_STARTUP="$S" bash "$D" --startup add)" = added ]
sed -n 3p "$S" | grep -q 'until \[ -e /media/fat/pinedra/pinedrad.sh \]'
sed -n 3p "$S" | grep -q '# Pinedra GPU$'
[ "$(sed -n 4p "$S")" = "echo other" ]
[ -z "$(PND_STARTUP="$S" bash "$D" --startup repair)" ]         # as wanted: not written again
# the line of the versions before, which only tested for the file: repaired into the new one
printf '#!/bin/sh\n[ -e /media/fat/pinedra/pinedrad.sh ] && /media/fat/pinedra/pinedrad.sh # Pinedra GPU\necho other\n' > "$S"
[ "$(PND_STARTUP="$S" bash "$D" --startup repair)" = fixed ]
[ "$(grep -c 'pinedra/pinedrad\.sh' "$S")" = 1 ] && grep -q 'until \[ -e' "$S"
# a line the player switched off stays off
printf '#!/bin/sh\n# [ -e /media/fat/pinedra/pinedrad.sh ] && /media/fat/pinedra/pinedrad.sh\n' > "$S"
[ -z "$(PND_STARTUP="$S" bash "$D" --startup repair)" ]
! grep -q 'until \[ -e' "$S"
# what the line does, with the test's own file in place of the daemon's and a limit of 3 looks
printf '#!/bin/sh\n' > "$S"
PND_STARTUP="$S" bash "$D" --startup add > /dev/null
line() { sed -n 3p "$S" | sed -e "s|/media/fat/pinedra/pinedrad.sh|$T/daemon.sh|g" -e "s|-lt 600|-lt ${1:-600}|"; }
printf '#!/bin/sh\necho started >> "%s/ran"\n' "$T" > "$T/daemon.txt"
# the file there: started at once
cp "$T/daemon.txt" "$T/daemon.sh" && chmod +x "$T/daemon.sh"
{ line; echo 'echo after > "'"$T"'/after"'; } > "$T/boot.sh"
sh "$T/boot.sh"
[ -f "$T/after" ]
for i in 1 2 3 4 5 6 7 8 9 10; do [ -f "$T/ran" ] && break; sleep 0.2; done
[ "$(cat "$T/ran")" = started ]
# the file not there yet: the boot goes on, and the daemon starts when the file has come
rm -f "$T/daemon.sh" "$T/ran" "$T/after"
t0=$(date +%s)
sh "$T/boot.sh"
[ -f "$T/after" ] && [ $(( $(date +%s) - t0 )) -le 1 ]          # not held up
[ ! -e "$T/ran" ]
cp "$T/daemon.txt" "$T/daemon.sh" && chmod +x "$T/daemon.sh"
for i in $(seq 1 25); do [ -f "$T/ran" ] && break; sleep 0.2; done
[ "$(cat "$T/ran")" = started ]
# the file never comes: the line gives up at its limit and starts nothing later
rm -f "$T/daemon.sh" "$T/ran"
{ line 3; } > "$T/boot3.sh"
sh "$T/boot3.sh"
sleep 5
cp "$T/daemon.txt" "$T/daemon.sh" && chmod +x "$T/daemon.sh"
sleep 2
[ ! -e "$T/ran" ]
