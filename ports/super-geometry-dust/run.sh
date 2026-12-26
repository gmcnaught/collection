#!/bin/bash
# Both the Collection entry and the author's shortcut start this script. Old
# installs live on SD even when the player chose a different default drive.
cd "$(dirname "$0")" || exit 1
fat=/media/fat
game=$fat/games/pinedra/super-geometry-dust
export PND_AUDIO_MS=${PND_AUDIO_MS:-96}
if [ -f "$game/SuperGeometryDust-pinedra" ]; then
    exec "$game/run.sh" "$@"    # the author's launcher reads settings.sh
fi

. "$fat/pinedra/settings.sh" super-geometry-dust
[ "$pnd_data_ok" ] || exit 1
cd "$pnd_data" || exit 1

# USB drives can change numbers and a share can be mounted noexec. Do not
# run a script or load arbitrary libraries found on the drive. Copy just
# the executable and its two dependencies into private RAM, verify those
# copies against the releases, and leave assets and saves on the drive.
bin=$(mktemp -d /tmp/sgd-run.XXXXXXXX) || exit 1
trap 'rm -f "$bin"/{SuperGeometryDust-pinedra,libsgd-pinedra.so,libpng12.so.0}; rmdir "$bin"' EXIT
for file in SuperGeometryDust-pinedra lib/libsgd-pinedra.so lib/libpng12.so.0; do
    [ -f "$file" ] && cp "$file" "$bin/" || exit 1
done
# 20261224 and 20261128 respectively. A port installed by hand on the
# original SD path can still use its own build.
check() {
    (cd "$bin" && printf '%s  %s\n' "$1" SuperGeometryDust-pinedra "$2" libsgd-pinedra.so \
        e1726be3dbe7278d5a297043f582181c4c4f23d8611af855f3456b1a1355dda4 libpng12.so.0 |
        sha256sum -c - >/dev/null 2>&1)
}
check 80c4179ae7b27b8e3818751f1868a4119c07b9fe3ac8e7890fd37798c068f452 \
      049210ca4e84b1ab99f087491940bb021eb01e5477f42241047d1e20067d9d47 ||
check 05c2baa04a8af17d0acf33ff23793baccb9b8fe6be23429bcafadee91e8f890b \
      67204c69cf2afaea3d752cfa711bd9e92ad41eb8b0f3e75b181a7799558f5aaa || {
    echo "Super Geometry Dust: unrecognized build on this drive. Move it back to the SD card or reinstall."
    exit 1
}
chmod +x "$bin/SuperGeometryDust-pinedra" || exit 1
export LD_LIBRARY_PATH="$bin:$fat/pinedra/lib" LD_BIND_NOW=1 SDL_VIDEODRIVER=pinedra
export PND_ALPHA_BITS=${PND_ALPHA_BITS-0}
"$bin/SuperGeometryDust-pinedra" "$@" >>game.log 2>&1
