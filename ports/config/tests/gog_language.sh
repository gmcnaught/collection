#!/bin/bash
# gog_language.sh - the host check of the languages of a GOG setup file (install.c). Such a file can hold
# a file once for each of its languages, and without a language innoextract takes one of them by its own
# rule. A stand-in for innoextract notes its arguments and prints the real listing of GOG's Heretic +
# Hexen setup file (tests/hh-gog-setup.list) as innoextract would with --collisions=rename if HEXEN.WAD
# came in the languages of LANGS: the plain path for the default language asked for, PATH@LANGUAGE for
# the others, and one file renamed for another reason (PATH$0). It unpacks nothing. Checked: both calls,
# the listing and the unpacking, name the language; the plan lists the languages and takes English, or
# the one asked for (INST_LANG), or the first there is when the setup file has no English; the renamed
# entries are no files of the plan; a setup file with one language offers no choice.
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d "${TMPDIR:-/tmp}/goglang.XXXXXX")
trap 'rm -rf "$T"' EXIT
${CC:-cc} -O1 -w -o "$T/insttest" tests/insttest.c tr1psx.c -lpthread || { echo "gog_language: insttest does not build"; exit 1; }
mkdir -p "$T/tools"
WAD=dos/base/hexen/HEXEN.WAD
cat > "$T/tools/innoextract" << EOF2
#!/bin/sh
echo " \$* " >> "$T/calls"
case " \$* " in *" -l "*) ;; *) exit 1;; esac
lang=; prev=
for a in "\$@"; do [ "\$prev" = --default-language ] && lang=\$a; prev=\$a; done
langs=\$(cat "$T/langs")
has=0; for l in \$langs; do [ "\$l" = "\$lang" ] && has=1; done
# the plain path: the language asked for, or the only one there is
if [ -z "\$langs" ] || [ \$has = 1 ]; then cat "$PWD/tests/hh-gog-setup.list"; else grep -v "$WAD\\\$" "$PWD/tests/hh-gog-setup.list"; fi
for l in \$langs; do [ "\$l" = "\$lang" ] || echo "20083672 $WAD@\$l"; done
echo "5 readme.txt\\\$0"
EOF2
chmod +x "$T/tools/innoextract"
bad=0
# run NAME LANGS [INST_LANG] [install]: a setup file whose HEXEN.WAD comes in LANGS
run() {
    rm -rf "$T/$1"; mkdir -p "$T/$1/install" "$T/$1/hexen"
    echo x > "$T/$1/install/setup_heretic_plus_hexen_4790-v2_(64bit)_(86300).exe"
    echo "$2" > "$T/langs"; : > "$T/calls"
    INST_LANG=$3 "$T/insttest" "$T/$1" hexen hexen "$T/tools" $4 > "$T/$1.out" 2>&1
}
# want NAME WHAT PATTERN FILE
want() { grep -q -e "$3" "$4" || { echo "FAILED: $1: $2: $(head -3 "$4" | tr '\n' '|')"; bad=1; }; }
none() { grep -q -e "$3" "$4" && { echo "FAILED: $1: $2: $(grep -e "$3" "$4" | head -1)"; bad=1; }; }

run three "en-US de-DE fr-FR" "" install
want three "the plan" "^plan: 1 files, .*complete 1, missing ''" "$T/three.out"
want three "its languages" "^languages: de-DE en-US fr-FR, taken en-US$" "$T/three.out"
want three "the listing's language" " -l .*--collisions=rename --default-language en-US " "$T/calls"
want three "the unpacking's language" " -p1 --default-language en-US " "$T/calls"
none three "a renamed entry in the plan" "@\|\\\$0" "$T/three.out"

run german "en-US de-DE fr-FR" de-DE install
want german "its languages" "^languages: de-DE en-US fr-FR, taken de-DE$" "$T/german.out"
want german "the listing's language" " -l .*--default-language de-DE " "$T/calls"
want german "the unpacking's language" " -p1 --default-language de-DE " "$T/calls"

run noenglish "de-DE fr-FR" ""
want noenglish "the plan" "^plan: 1 files, .*complete 1, missing ''" "$T/noenglish.out"
want noenglish "the first language there is" "^languages: de-DE fr-FR, taken de-DE$" "$T/noenglish.out"

run one "" ""
want one "the plan" "^plan: 1 files, .*complete 1, missing ''" "$T/one.out"
none one "a choice of languages" "^languages:" "$T/one.out"

run odd "en-US de-DE" 'x;y' ""
want odd "a language that is no name: English" "^languages: de-DE en-US, taken en-US$" "$T/odd.out"

[ $bad = 0 ] && echo "gog_language: ok"
exit $bad
