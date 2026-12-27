#!/bin/bash
# run.sh - Pinedra Collection's host tests, on a PC with a C compiler (CC, cc without): the Frame rate's and
# the Resolution's offers (hztest, restest), GitHub's answers for a latest release (ghreltest), the background
# check's reading of /proc (bgtest), the fade bands' cuts (fadetest), the dates that bring a theme (seasontest), a screen on its side (turntest), the add-on lists (addons_test), the install rules for GOG's
# Heretic + Hexen (hh_install), Tomb Raider's (openlara_install) and Homeworld's (homeworld_install), Crazy Taxi's two (crazytaxi_install), Giga Wing 2's (gigawing2_install), Zero Gunner 2's (zerogunner2_install), KOF Neowave's (kofneowave_install), Chaos Field's (chaosfield_install), Border Down's (borderdown_install), Virtua Tennis 2's (virtuatennis2_install), Virtua Fighter 4 FT's (virtuafighter4_install, virtuafighter4_prepare), Power Stone 2's (powerstone2_install), Maldita Castilla's (maldita_install), Donut Dodo's (donutdodo_install), Cash Cow DX's (cashcowdx_install), Cursed Castilla's (cursedcastilla_install) and Undertale's (undertale_install), Lumines' and Lumines II's (lumines_install), a game's program from its own repository's release (pinned), a game's start that waits for the engine at work on it (pins) and the game's files made after the install (prepare), the daemon's error screen for a game on a core of its own (start_failed), the ini file that names Pinedra's database (engine_db), the language asked of innoextract (gog_language), the daemon's reading of a core's interface level (core_interface), the tag it takes off the control block when MiSTer's menu comes (tag_off), its trial of the 125 MHz core (gpu_trial), the screenshots it replaces with the core's picture (shots), its analog word with the SPEC VR2 core's picture width (position), the picture formats and their scaling (artfmt, scaletest, which need stb: STB=DIR with
# stb_image.h and stb_image_write.h, else a checkout at build.sh's pin, which needs git), a Godot game's music
# (godottest, with stb too: its stb_vorbis.c decodes the Ogg file made, where STB has one). Status 0 when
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
run padtest sh -c "$CC -std=gnu11 -Wall -Wextra -o '$T/padtest' tests/padtest.c padnames.c && '$T/padtest'"
run entry_mra bash tests/entry_mra.sh
run seasontest sh -c "$CC -std=gnu11 -Wall -Wextra -o '$T/seasontest' tests/seasontest.c season.c && '$T/seasontest'"
run turntest sh -c "$CC -std=gnu11 -Wall -Wextra -o '$T/turntest' tests/turntest.c -lm && '$T/turntest'"
run addons_test bash tests/addons_test.sh
run hh_install bash tests/hh_install.sh
run openlara_install bash tests/openlara_install.sh
run homeworld_install bash tests/homeworld_install.sh
run mdk_install bash tests/mdk_install.sh
run darkforces_install bash tests/darkforces_install.sh
run crazytaxi_install bash tests/crazytaxi_install.sh
run gigawing2_install bash tests/gigawing2_install.sh
run zerogunner2_install bash tests/zerogunner2_install.sh
run kofneowave_install bash tests/kofneowave_install.sh
run chaosfield_install bash tests/chaosfield_install.sh
run virtuatennis2_install bash tests/virtuatennis2_install.sh
run virtuafighter4_install bash tests/virtuafighter4_install.sh
run virtuafighter4_prepare bash tests/virtuafighter4_prepare.sh
run borderdown_install bash tests/borderdown_install.sh
run powerstone2_install bash tests/powerstone2_install.sh
run pilotwings64_install bash tests/pilotwings64_install.sh
run lumines_install bash tests/lumines_install.sh
run pilotwings64_display sh ../pilotwings64/test-display.sh
run maldita_install bash tests/maldita_install.sh
run donutdodo_install bash tests/donutdodo_install.sh
run cashcowdx_install bash tests/cashcowdx_install.sh
run cursedcastilla_install bash tests/cursedcastilla_install.sh
run undertale_install bash tests/undertale_install.sh
run pinned bash tests/pinned.sh
run sgd_storage bash tests/sgd_storage.sh
run pins bash tests/pins.sh
run prepare bash tests/prepare.sh
run gog_language bash tests/gog_language.sh
run core_interface bash tests/core_interface.sh
run tag_off bash tests/tag_off.sh
run position bash tests/position.sh
run osd_lines bash tests/osd_lines.sh
run gpu_trial bash tests/gpu_trial.sh
run start_failed bash tests/start_failed.sh
run shots bash tests/shots.sh
run engine_db bash tests/engine_db.sh
run self_update bash tests/self_update.sh
run startup_line bash tests/startup_line.sh
if [ -z "${STB:-}" ]; then
    pin=$(sed -n 's/^STB=\([0-9a-f]*\).*/\1/p' build.sh)
    git clone -q https://github.com/nothings/stb.git "$T/stb" && git -C "$T/stb" checkout -q "$pin" && STB=$T/stb
fi
if [ -n "${STB:-}" ]; then
    run artfmt sh -c "$CC -O1 -I '$STB' -o '$T/artfmt' tests/artfmt.c gdrom.c -lm && '$T/artfmt' '$T/artfmt.d'"
    run scaletest sh -c "$CC -O1 -I '$STB' -o '$T/scaletest' tests/scaletest.c gdrom.c -lm && '$T/scaletest'"
    # a Godot game's music: with the checkout's stb_vorbis.c the Ogg file made is decoded too
    V=
    [ -f "$STB/stb_vorbis.c" ] && V=-DGDT_VORBIS
    run godottest sh -c "$CC -O1 -I '$STB' $V -o '$T/godottest' tests/godottest.c -lm && '$T/godottest' '$T/godottest.d'"
else
    echo "FAILED  artfmt: no stb (STB=DIR)"
    fail=1
fi
exit $fail
