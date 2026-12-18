#!/bin/bash
# build.sh WORKDIR [TITLE... | all] - Pinedra Collection and the titles' engines for the MiSTer, from this
# checkout. Needs Docker, git and curl.
#
#   WORKDIR   the work directory (made when it is not there): the runtime, the upstream checkouts and
#             the builds. WORKDIR/config-mister/ gets Pinedra Collection, WORKDIR/<title>-mister/ a
#             title's files, as they go into /media/fat/pinedra/ on the MiSTer
#   TITLE     a folder of ports/ (openlara, quake, doom, ...); all: every title; none: Pinedra Collection
#             alone
#
# The runtime dev bundle that runtime.lock pins is downloaded into WORKDIR and checked by its SHA-256
# (PND_RUNTIME_BUNDLE=FILE takes a local copy instead); its runtime/ goes to WORKDIR/runtime, where the
# build scripts look for it, and the container image pinedra-arm is built from its Dockerfile when Docker
# has none of that name. PND_NO_COLLECTION=1 leaves Pinedra Collection out (the CI's title builds: no title
# needs it).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
[ $# -ge 1 ] || { sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
mkdir -p "$1"
W=$(cd "$1" && pwd)
shift

# the runtime
. "$HERE/runtime.lock"
B=pinedra-runtime-dev-$RUNTIME_VERSION
F=$W/$B.tar.gz
if [ -n "${PND_RUNTIME_BUNDLE:-}" ]; then
    cp "$PND_RUNTIME_BUNDLE" "$F"
elif [ ! -f "$F" ]; then
    echo "build.sh: the runtime dev bundle $RUNTIME_VERSION from $RUNTIME_URL"
    curl -fL -o "$F.part" "$RUNTIME_URL"
    mv "$F.part" "$F"
fi
echo "$RUNTIME_SHA256  $F" | sha256sum -c --quiet || { echo "build.sh: $F is not the bundle runtime.lock pins"; exit 1; }
if [ "$(cat "$W/runtime/.bundle" 2> /dev/null)" != "$RUNTIME_SHA256" ]; then
    rm -rf "$W/runtime" "$W/$B"
    tar xzf "$F" -C "$W"
    mv "$W/$B/runtime" "$W/runtime"
    echo "$RUNTIME_SHA256" > "$W/runtime/.bundle"
fi
[ -d "$W/$B/toolchain" ] || tar xzf "$F" -C "$W" "$B/toolchain"
docker image inspect pinedra-arm > /dev/null 2>&1 || docker build -t pinedra-arm "$W/$B/toolchain"

# Pinedra Collection, then the titles
[ "${PND_NO_COLLECTION:-0}" = 1 ] || bash "$HERE/ports/config/build.sh" "$W"
# (all: Celeste only with its game's folder and FMOD's SDK named, ports/celeste/build.sh)
[ "${1:-}" = all ] && set -- $(cd "$HERE/ports" && for d in */build.sh; do d=${d%/build.sh}; [ "$d" = config ] ||
    { [ "$d" = celeste ] && [ -z "${CELESTE_DIR:-}" ]; } || echo "$d"; done)
for t in "$@"; do
    [ -f "$HERE/ports/$t/build.sh" ] || { echo "build.sh: no title $t in ports/"; exit 2; }
    echo "=== $t"
    bash "$HERE/ports/$t/build.sh" "$W"
done
