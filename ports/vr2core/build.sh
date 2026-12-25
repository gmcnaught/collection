#!/bin/bash
# build.sh - The Pinedra SPEC VR2 core for Pinedra's package, as its repository releases it: the core that takes
# the command words of the Dreamcast's and NAOMI's graphics chip, for the games of those machines whose own program
# runs on the ARM (ports/crazytaxi). The core is not compiled here: the release's zip is downloaded
# from the core's repository by its address and the SHA-256 pinned below, and its core file taken out under the name
# the games' shortcuts load, "Pinedra SPEC VR2.rbf". The folder is one that those games share
# (ports/launcher/shared.txt), so the core reaches a player with the first of them and not before.
#
#     ports/vr2core/build.sh WORKDIR
#
# With it the core's adjust program, adjust.sh and adjust.py, two files of the same repository at a tag of their own:
# Pinedra Collection's Settings start it on this core to set the width of its picture on a CRT.
#
# And the core's start animation for a game that has none of its own (splash.c here): compiled from the files of
# Pinedra's port of the arcade's Crazy Taxi, which plays the same one, at the commit below, each by its SHA-256.
#
# Out: WORKDIR/vr2core-mister/ with "Pinedra SPEC VR2.rbf", adjust.sh, adjust.py and splash and nothing else, for
# /media/fat/pinedra/vr2core/ on the MiSTer (the folder named as every title's build folder is).
# VERSION here is the core's own version, which its OSD shows.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
W=$(cd "$1" && pwd)
TAG=beta-20261224                                                           # the release with core 0.2.3, the build with clean timing
ZIP=Pinedra_SPEC_VR2_beta_20261224.zip
SHA=6846b1aa32a93b53f4a7e1242683437b81be93cbf81cef974b50e7bb4a672055      # that zip
RBF=Pinedra_SPEC_VR2_beta_20261224/Pinedra_SPEC_VR2_20261224.rbf             # the core file in it
URL=https://github.com/pinedra-collection/pinedra-gpu-spec-vr2/releases/download/$TAG/$ZIP
[ -f "$W/$ZIP" ] || curl -fsSL -m 300 -o "$W/$ZIP" "$URL"
echo "$SHA  $W/$ZIP" | sha256sum -c --quiet
O=$W/vr2core-mister
rm -rf "$O"
mkdir -p "$O"
unzip -p "$W/$ZIP" "$RBF" > "$O/Pinedra SPEC VR2.rbf"
[ -s "$O/Pinedra SPEC VR2.rbf" ] || { echo "$ZIP holds no $RBF"; exit 1; }
# The tool that sets the core's analog picture width by eye (Pinedra Collection's Settings start it with the core
# loaded: ports/launcher/cores.txt, "adjust"): two files of the core's repository at the tag below, each by its
# SHA-256.
TOOLS=adjust-20261220
RAW=https://raw.githubusercontent.com/pinedra-collection/pinedra-gpu-spec-vr2/$TOOLS/tools/vr2
while read -r sha name; do
    [ -f "$W/$TOOLS-$name" ] || curl -fsSL -m 60 -o "$W/$TOOLS-$name" "$RAW/$name"
    echo "$sha  $W/$TOOLS-$name" | sha256sum -c --quiet
    cp "$W/$TOOLS-$name" "$O/$name"
done <<TOOLFILES
250ad0742a01d169596676a21467c4a30184a4a0a3a59cfc466f13201c8d546e  adjust.py
37f070f8f2557d057e0328d0ebea0f5b4bbd2e16ed7cd10ca19731cfb6eb0eeb  adjust.sh
TOOLFILES
chmod 755 "$O/adjust.sh" "$O/adjust.py"
# The start animation
PORT=6314340614d99ebc9a9c0b533a619e6aea93bb7a
RAW=https://gitlab.com/catallo/crazy-taxi-naomi-port/-/raw/$PORT/port/runtime
S=$W/vr2splash-src
mkdir -p "$S/runtime"
while read -r sha name; do
    echo "$sha  $S/runtime/$name" | sha256sum -c > /dev/null 2>&1 || curl -fsSL -m 60 -o "$S/runtime/$name" "$RAW/$name"
    echo "$sha  $S/runtime/$name" | sha256sum -c --quiet
done <<SPLASHFILES
4800957a640c0d9a7f3487b05837bac510aa0c207fe7b867f004513c8ab4a2cf  dev.h
fb44aadb589f64b171a79e46da8e4634aca51425ca528d1029d33300d6c687d5  hud_font.h
fb0c609db3a71052b71c5e1cc10c419dccbd546fef1741a3f0b3f73b0f596169  machine.h
9c470a935a7b1332524ce1f2bb4332f62cb986f06dd0777e78d2d619b7858285  pnd_dev.c
71cef3c34d1629731e5725cf3298b1f451995205d4e8a222ae7bef4b8de95059  pnd_runtime.h
08817a0c987fd7f402461dcb13c3c7f63b598d96e406a4cc56a16fd0adbaf6ed  pnd_splash_art.h
7cb0bbce409113038416195b41371627e0ca4b0d7463f9bc4969c28d486d5805  pnd_splash.c
de35531e014cb5bd6b7992ff1d880ac9bf008cd98454c6bf1aea3e3127d8d2be  pnd_splash_snd.h
e98bc3718fa59e2a35ad10379f195d9054acf79e69a788e6cbe7e7f9cb8df5ac  pnd_vr2.c
SPLASHFILES
cp "$HERE/splash.c" "$S/"
docker run --rm --network none -u "$(id -u):$(id -g)" -v "$S:/w" -w /w pinedra-arm arm-linux-gnueabihf-gcc -std=gnu11 -O2 \
    -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -Wall -Wno-format-truncation -Iruntime -s -o splash \
    splash.c runtime/pnd_splash.c runtime/pnd_vr2.c runtime/pnd_dev.c -lm -lpthread
install -m 755 "$S/splash" "$O/splash"
ls -l "$O"
