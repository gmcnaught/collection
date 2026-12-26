#!/bin/bash
# Test the SD launcher, a moved installation on a non-executable drive,
# and the missing-drive and checksum failure paths without a game or display.
set -eu
cd "$(dirname "$0")/../../super-geometry-dust"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
sd="$T/card/games/pinedra/super-geometry-dust"
export moved="$T/drive one/games/pinedra/super-geometry-dust"
mkdir -p "$T/card/pinedra/super-geometry-dust" "$sd" "$moved/lib"
cat > "$T/card/pinedra/settings.sh" <<'EOF'
pnd_data=$moved
pnd_data_ok=1
EOF
cat > "$sd/run.sh" <<'EOF'
#!/bin/bash
echo "SD $PND_AUDIO_MS"
EOF
chmod +x "$sd/run.sh"
touch "$sd/SuperGeometryDust-pinedra"
cat > "$moved/SuperGeometryDust-pinedra" <<'EOF'
#!/bin/bash
[ "$PWD" = "$moved" ] && echo "moved $PND_AUDIO_MS $PND_ALPHA_BITS"
EOF
echo shim > "$moved/lib/libsgd-pinedra.so"
echo png > "$moved/lib/libpng12.so.0"
digest() { sha256sum "$moved/$1" | cut -d' ' -f1; }
# Use the fixture's digests in place of the current release's.
launcher="$T/card/pinedra/super-geometry-dust/run.sh"
sed -e "s|^fat=/media/fat$|fat=\"$T/card\"|" \
    -e "0,/^check [0-9a-f]\{64\}/s//check $(digest SuperGeometryDust-pinedra)/" \
    -e "0,/^      [0-9a-f]\{64\} ||$/s//      $(digest lib/libsgd-pinedra.so) ||/" \
    -e "s/^        [0-9a-f]\{64\} libpng/        $(digest lib/libpng12.so.0) libpng/" \
    run.sh > "$launcher"
unset PND_AUDIO_MS PND_ALPHA_BITS
test "$(bash "$launcher")" = "SD 96"
rm "$sd/SuperGeometryDust-pinedra"
PND_AUDIO_MS=80 bash "$launcher"
grep -qx 'moved 80 0' "$moved/game.log"
echo changed > "$moved/lib/libsgd-pinedra.so"
if bash "$launcher"; then exit 1; fi
echo shim > "$moved/lib/libsgd-pinedra.so"
echo 'pnd_data_ok=' >> "$T/card/pinedra/settings.sh"
if bash "$launcher"; then exit 1; fi
test "$(wc -l < "$moved/game.log")" -eq 1
