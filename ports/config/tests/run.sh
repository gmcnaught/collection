#!/bin/bash
# run.sh - Pinedra Collection's host tests, on a PC with a C compiler (CC, cc without): the Frame rate's and
# the Resolution's offers (hztest, restest), GitHub's answers for a latest release (ghreltest), the background
# check's reading of /proc (bgtest), the fade bands' cuts (fadetest), the dates that bring a theme (seasontest), the add-on lists (addons_test), the install rules for GOG's
# Heretic + Hexen (hh_install), Tomb Raider's (openlara_install) and Homeworld's (homeworld_install), the language asked of innoextract (gog_language), the picture formats and their scaling (artfmt, scaletest, which need stb: STB=DIR with
# stb_image.h and stb_image_write.h, else a checkout at build.sh's pin, which needs git). Status 0 when
# every test passes.
#
# Not here: arttest, gdtest and musictest are tools for real game files and discs (see their headers).
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d "${TMPDIR:-/tmp}/collection-tests.XXXXXX")
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
fail=0
run() {
    local name=$1
    shift
    if "$@" > "$T/$name.log" 2>&1; then
        echo "ok      $name"
    else
        echo "FAILED  $name"
        tail -n 20 "$T/$name.log" | sed 's/^/        /'
        fail=1
    fi
}
run hztest sh -c "$CC -std=gnu11 -Wall -Wextra -o '$T/hztest' tests/hztest.c && '$T/hztest'"
run restest sh -c "$CC -std=gnu11 -Wall -Wextra -o '$T/restest' tests/restest.c && '$T/restest'"
run ghreltest sh -c "$CC -std=gnu11 -Wall -Wextra -o '$T/ghreltest' tests/ghreltest.c && '$T/ghreltest'"
run bgtest sh -c "$CC -std=gnu11 -Wall -Wextra -pthread -o '$T/bgtest' tests/bgtest.c && '$T/bgtest'"
run fadetest sh -c "$CC -std=gnu11 -Wall -Wextra -o '$T/fadetest' tests/fadetest.c fade.c -lm && '$T/fadetest'"
run seasontest sh -c "$CC -std=gnu11 -Wall -Wextra -o '$T/seasontest' tests/seasontest.c season.c && '$T/seasontest'"
run addons_test bash tests/addons_test.sh
run hh_install bash tests/hh_install.sh
run openlara_install bash tests/openlara_install.sh
run homeworld_install bash tests/homeworld_install.sh
run mdk_install bash tests/mdk_install.sh
run gog_language bash tests/gog_language.sh
if [ -z "${STB:-}" ]; then
    pin=$(sed -n 's/^STB=\([0-9a-f]*\).*/\1/p' build.sh)
    git clone -q https://github.com/nothings/stb.git "$T/stb" && git -C "$T/stb" checkout -q "$pin" && STB=$T/stb
fi
if [ -n "${STB:-}" ]; then
    run artfmt sh -c "$CC -O1 -I '$STB' -o '$T/artfmt' tests/artfmt.c gdrom.c -lm && '$T/artfmt' '$T/artfmt.d'"
    run scaletest sh -c "$CC -O1 -I '$STB' -o '$T/scaletest' tests/scaletest.c gdrom.c -lm && '$T/scaletest'"
else
    echo "FAILED  artfmt: no stb (STB=DIR)"
    fail=1
fi
exit $fail
