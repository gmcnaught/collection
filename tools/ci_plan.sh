#!/bin/bash
# ci_plan.sh - what a pull request's ARM builds are, from the paths it changes (one a line on stdin), as the
# CI's matrix takes it: a JSON list of "none" (Pinedra Collection) and titles (ports/<title>/ with a build.sh),
# [] when nothing is to be built.
#
#     git diff --name-only BASE HEAD | tools/ci_plan.sh
#     tools/ci_plan.sh --all          every title and Pinedra Collection (pushes to main, tags)
#
#   ports/config/...                  Pinedra Collection
#   ports/<title>/...                 that title
#   *.md, release/CHANGELOG.txt, LICENSE, NOTICE.md, assets/..., ports/launcher/...
#                                     nothing (no build reads them)
#   anything else (runtime.lock, build.sh, .github/, tools/, ...)
#                                     everything: what every build shares
#
# Titles built only on a machine that has what they need and CI cannot download (LOCAL_ONLY: Celeste, which
# compiles against the game's own assemblies and FMOD's SDK) are never in the list; their releases are built by hand.
set -euo pipefail
cd "$(dirname "$0")/.."
LOCAL_ONLY=" celeste "
titles=$(cd ports && for d in */build.sh; do d=${d%/build.sh}; [ "$d" = config ] || [[ $LOCAL_ONLY == *" $d "* ]] || echo "$d"; done)
all() { { echo none; echo "$titles"; } | json; }
json() { awk 'NF { printf "%s\"%s\"", n++ ? "," : "[", $0 } END { printf "%s\n", n ? "]" : "[]" }'; }
[ "${1:-}" = --all ] && { all; exit 0; }
want=
while IFS= read -r p; do
    [ -n "$p" ] || continue
    case $p in
    *.md | release/CHANGELOG.txt | LICENSE | NOTICE.md | assets/* | ports/launcher/*) continue ;;
    ports/config/*) want+=$'none\n' ;;
    ports/*/*)
        t=${p#ports/}; t=${t%%/*}
        if [[ $LOCAL_ONLY == *" $t "* ]]; then continue
        elif [ -f "ports/$t/build.sh" ]; then want+="$t"$'\n'; else all; exit 0; fi ;;
    *) all; exit 0 ;;
    esac
done
printf '%s' "$want" | sort -u | json
