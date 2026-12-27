/* install.c - Pinedra Collection's "Install game files" (install.h).
 *
 * The install folder may hold a game's files in any layout: a folder copied from a GOG or Steam
 * installation, the folders alone, a CD's files. Each game has rules: a file's name (any case),
 * the directory it sits in (its last path components: "baseq2", "baseq2/video"), a file that must
 * be beside it (Duke Nukem 3D's DUKE.RTS beside DUKE3D.GRP, Quake II's music/ beside baseq2/), what
 * a pak holds where two games share a folder's name (Dissolution of Eternity's and Ground Zero's
 * rogue/pak0.pak: Quake's has progs.dat, Quake II's pics/ and .wal textures; not a test for every
 * pak: Quake's pak1.pak has no progs.dat, Quake II's pak2.pak neither), and where it goes; or a
 * whole tree below a directory found by a file in it (Marvel vs. Capcom 2's ROM files unzipped: the
 * folder with epr-23085a.ic11). A file that is in the game's
 * directory already stays (the ports' own files among them); the files are moved, which on the
 * same card is a rename: no second copy, and done at once.
 *
 * A GOG setup file (setup_*.exe, its -N.bin parts beside it) counts as a folder of its own: the
 * files innoextract lists in it (innoextract -l --list-sizes, in Config's directory, built by
 * build.sh) go through the same rules, as if they lay below "<setup file>.contents/". A pak's
 * contents cannot be read there, so the setup file's other files decide: id1/pak0.pak makes it
 * Quake's, baseq2/pak0.pak Quake II's. Installing unpacks just the needed files (innoextract -I)
 * into install/.unpack, moves them, and removes the setup file. A setup file can hold a file once for
 * each of its languages (GOG's MDK: MISC/mdkfont.fti, the game's texts, six times). Both calls name a
 * default language (install_language, English without a choice), so that the listing's sizes and the
 * unpacked files are that language's where there is a choice, and the only one's where there is none.
 * Without it innoextract takes one by its own rule, which gave MDK's menus in Spanish. The listing
 * also shows the other languages' files (--collisions=rename: PATH@LANGUAGE), which go into no plan
 * but tell which languages a plan's files come in: the plan's `lang`, for a choice before installing. The progress is innoextract's own
 * (its progress bar, -p1, read from a pipe: "] 24.9%", and ' - "file"' for each file it writes):
 * the setup file is one compressed stream, so the files it skips cost time too, and the unpacked
 * bytes alone would stand still while it goes through them.
 *
 * A 7-Zip archive (.7z, 0.21.0: a Dreamcast disc's image comes so) is the same kind of folder,
 * listed and unpacked by 7-Zip's own 7zr (7-Zip's 7z format alone, built by build.sh): its files
 * unpacked into install/.unpack as it streams them (a disc's image is a solid block hundreds of MB
 * long), and the archive spent after the install as a setup file is. */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <ftw.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "install.h"
#include "tr1psx.h"

#define PATHLEN INST_PATH
/* the paths are joined into buffers of PATHLEN; a card's paths stay far below it */
#pragma GCC diagnostic ignored "-Wformat-truncation"

inst_progress iprog;

enum { PAK_ANY, PAK_Q1, PAK_Q2 };

/* the language taken where a setup file holds a file once per language (innoextract's names: GOG's
 * setup files call theirs en-US, de-DE, ...) */
static char gog_lang[12] = INST_LANGUAGE;

void install_language(const char *code)
{
    int ok = code && *code && strlen(code) < sizeof gog_lang;
    for (const char *c = code; ok && *c; c++)
        ok = isalnum((unsigned char)*c) || *c == '-';   /* it goes into a command line */
    snprintf(gog_lang, sizeof gog_lang, "%s", ok ? code : INST_LANGUAGE);
}

typedef struct {
    const char *anchor;     /* the directory it sits in, its last components; "" any */
    const char *pattern;    /* its name (fnmatch, any case) */
    const char *dest;       /* below the game's directory; "" the game's directory */
    int need;               /* needed for the full game */
    int lower;              /* installed under its name in lower case (2: in upper case) */
    int pak;                /* what the pak must hold */
    const char *beside;     /* a file that must be in the same directory ("../X": X beside the
                             * directory, in its parent); NULL none */
    /* a tree: every file below base/sub, where base is a directory holding `beside`, goes to
     * dest/ in its own layout; anchor and pattern are not used */
    const char *sub;
    const char *prefix;     /* before its installed name (GOG's 02.mp3 is OpenLara's 002.mp3); NULL none */
    const char *holds;      /* a pak of this name that holds this file is the rule's wherever it lies
                             * (the paks copied without their folder, or into one of another name);
                             * NULL: only by its directory. Not for a setup file's (not readable there) */
    const long long *sizes; /* the sizes the file may have, in bytes, 0 at their end; NULL any (a file
                             * of the name that is another release's than the engine plays: RS) */
    const char *as;         /* the name it is installed under (RA); NULL: its own, by `lower`. For a file
                             * its engine opens by one spelling alone, which a drive that tells the cases
                             * apart needs */
    int shared;             /* a file more than one game takes (RC): copied, so that the install folder's
                             * stays for the next of them */
} rule;

typedef struct {
    const char *game;
    const rule *r;
    int n;
    const char *sold;       /* where it is sold */
    const char *folder;     /* what to copy from the installed game */
    int gog;                /* GOG sells it: its setup file as it is is the first way; -1 no PC game; 2 GOG
                             * sells it, and the way is the installed game's folder alone (its files are a
                             * small part of a large setup file) */
    const char *setup;      /* GOG's setup file's name as we know it (NULL: not known) */
} game_rules;

#define R(...) { __VA_ARGS__, NULL, NULL, NULL, NULL }
#define RP(...) { __VA_ARGS__, NULL, NULL, NULL }  /* with a prefix */
#define RS(sizes, ...) { __VA_ARGS__, NULL, NULL, sizes, NULL }   /* of these sizes only */
#define RA(as, ...) { __VA_ARGS__, NULL, NULL, NULL, as }   /* installed under this name */
#define RC(...) { __VA_ARGS__, NULL, NULL, NULL, NULL, 1 } /* shared with other games: copied */
/* Quake's paks are known by a map each holds as well (a player's lay in the install folder
 * without their folder id1, and nothing was found): the first episode's first map in
 * pak0.pak, the second's in pak1.pak (the registered game's), the packs' first maps in theirs */
static const rule Q1[] = {
    { "id1", "pak0.pak", "id1", 1, 1, PAK_ANY, NULL, NULL, NULL, "maps/e1m1.bsp", NULL, NULL },
    { "id1", "pak1.pak", "id1", 1, 1, PAK_ANY, NULL, NULL, NULL, "maps/e2m1.bsp", NULL, NULL },
};
static const rule ARMAGON[] = { { "hipnotic", "pak0.pak", "hipnotic", 1, 1, PAK_ANY, NULL, NULL, NULL, "maps/hip1m1.bsp", NULL, NULL } };
static const rule DISSOLUTION[] = { { "rogue", "pak0.pak", "rogue", 1, 1, PAK_Q1, NULL, NULL, NULL, "maps/r1m1.bsp", NULL, NULL } };
/* Quake II's music (Yamagi's doc/020_installation.md): GOG's music/Track02.ogg to Track21.ogg (the
 * packs' tracks too) and the 2023 release's track02.ogg and up, both in a music/ beside baseq2/
 * (Quake's music/ lies in id1/: not taken), or in the install folder itself; a CD's tracks ripped
 * as 02.ogg and up in baseq2/music/, xatrix/music/, rogue/music/ (Quake's are trackNN.ogg). Their
 * names as they are: Yamagi looks for TrackNN.ogg and trackNN.ogg by case */
static const rule Q2[] = {
    R("baseq2", "pak0.pak", "baseq2", 1, 1, PAK_ANY, NULL, NULL),
    R("baseq2", "pak[12].pak", "baseq2", 0, 1, PAK_ANY, NULL, NULL),
    R("baseq2/video", "*.cin", "baseq2/video", 0, 1, PAK_ANY, NULL, NULL),
    R("music", "track[0-9][0-9].ogg", "music", 0, 0, PAK_ANY, "../baseq2/pak0.pak", NULL),
    R("install/music", "track[0-9][0-9].ogg", "music", 0, 0, PAK_ANY, NULL, NULL),
    R("baseq2/music", "[0-9][0-9].ogg", "baseq2/music", 0, 0, PAK_ANY, NULL, NULL),
};
static const rule RECKONING[] = {
    R("xatrix", "pak0.pak", "xatrix", 1, 1, PAK_ANY, NULL, NULL),
    R("xatrix/video", "*.cin", "xatrix/video", 0, 1, PAK_ANY, NULL, NULL),
    R("xatrix/music", "[0-9][0-9].ogg", "xatrix/music", 0, 0, PAK_ANY, NULL, NULL),
};
static const rule GROUNDZERO[] = {
    R("rogue", "pak0.pak", "rogue", 1, 1, PAK_Q2, NULL, NULL),
    R("rogue/video", "*.cin", "rogue/video", 0, 1, PAK_ANY, NULL, NULL),
    R("rogue/music", "[0-9][0-9].ogg", "rogue/music", 0, 0, PAK_ANY, NULL, NULL),
};
static const rule Q3[] = {
    R("baseq3", "pak0.pk3", "baseq3", 1, 1, PAK_ANY, NULL, NULL),
    R("baseq3", "pak[1-8].pk3", "baseq3", 0, 1, PAK_ANY, NULL, NULL),
};
static const rule TA[] = {
    R("missionpack", "pak0.pk3", "missionpack", 1, 1, PAK_ANY, NULL, NULL),
    R("missionpack", "pak[1-3].pk3", "missionpack", 0, 1, PAK_ANY, NULL, NULL),
};
/* Tomb Raider (1996): the CD's DATA/ (the levels, LEVEL1.PHD among them, and the title pictures)
 * and FMV/ (the films), their names in capitals as OpenLara opens them; the music in audio/1/.
 * OpenLara asks for a track by its own number, the PlayStation's (track_NN: a full pack of the 60),
 * and else by the PC CD's, which has the title theme, the ambient loops and the cut scenes' music
 * as tracks 2 to 10 (NNN: 002.mp3; gameflow.h's remapTrack). GOG's game has the two folders in a
 * CD image (GAME.GOG, its cue sheet GAME.DAT: CDS below takes them out of it) and the CD's music as
 * 02.mp3 to 10.mp3 beside it, the CD's numbers: installed as 002.mp3 to 010.mp3. Until 0.20.0 as
 * track_02.mp3 and up, which OpenLara took for its own numbers: the right title theme, the other
 * pieces at the wrong places or not at all (ports/openlara/run.sh renames them). */
static const rule TR[] = {
    R("data", "level1.phd", "DATA", 1, 2, PAK_ANY, NULL, NULL),
    R("data", "*.phd", "DATA", 0, 2, PAK_ANY, "level1.phd", NULL),
    R("data", "*.pcx", "DATA", 0, 2, PAK_ANY, "level1.phd", NULL),
    R("fmv", "*.rpl", "FMV", 0, 2, PAK_ANY, "../data/level1.phd", NULL),
    /* Optional PlayStation presentation assets extracted from the player-owned disc. */
    R("openlara-ps1/fmv", "*.fmv", "FMV", 0, 2, PAK_ANY, NULL, NULL),
    R("openlara-ps1/deldata", "*.raw", "DELDATA", 0, 2, PAK_ANY, NULL, NULL),
    /* The PC ambience stays in place; the USA disc's last audio track is silence. */
    R("openlara-ps1/audio/1", "track_[0-4][0-9].wav", "audio/1", 0, 1, PAK_ANY, NULL, NULL),
    R("openlara-ps1/audio/1", "track_5[0-6].wav", "audio/1", 0, 1, PAK_ANY, NULL, NULL),
    R("audio/1", "track_[0-9][0-9]*.ogg", "audio/1", 0, 1, PAK_ANY, NULL, NULL),
    R("audio/1", "track_[0-9][0-9]*.mp3", "audio/1", 0, 1, PAK_ANY, NULL, NULL),
    R("audio/1", "[0-9][0-9][0-9].ogg", "audio/1", 0, 1, PAK_ANY, NULL, NULL),
    R("audio/1", "[0-9][0-9][0-9].mp3", "audio/1", 0, 1, PAK_ANY, NULL, NULL),
    RP("", "[0-9][0-9].mp3", "audio/1", 0, 1, PAK_ANY, "game.gog", NULL, "0"),
};
/* (Cave Story, GLExcess and Voodoo Lights have no rules: Get the game downloads their data, and nothing
 * else installs it; 0.25.0: a game that can be downloaded needs no Install game files) */
/* gibletto's ports of two NAOMI games (Collection 0.21.0, with his permission): their data goes
 * where his launchers look for it, games/mvc2 and games/cvs2 (install_dest gives the folder), never
 * into the package. Marvel vs. Capcom 2: the arcade's ROM set as MAME has it, mvsc2.zip, or its
 * files unzipped (the folder with epr-23085a.ic11, whole), or the image his first start unpacks it
 * into (mvsc2.bin), into roms/mvsc2; the Dreamcast version: the player's own USA disc, an image
 * (.chd, .gdi with its tracks, .cue with its .bins, .iso), into disc/. A disc image's name is all
 * that tells the games apart (both are a GD-ROM of the same kind): the files whose names say
 * "marvel", as the dumps are named, and the folder of a .gdi of that name whole (its tracks may be
 * named track01.bin), or the folder of that name holding a .gdi or .cue of another (disc.gdi); an
 * image's kinds only (a .7z of that name is a folder of its own, its image inside: 7zr) */
static const rule MVC2[] = {
    R("", "mvsc2.zip", "roms/mvsc2", 0, 1, PAK_ANY, NULL, NULL),
    R("", "mvsc2.bin", "roms/mvsc2", 0, 1, PAK_ANY, NULL, NULL),
    R(NULL, NULL, "roms/mvsc2", 0, 0, PAK_ANY, "epr-23085a.ic11", ""),
    R("", "*marvel*.chd", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*marvel*.gdi", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*marvel*.cue", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*marvel*.iso", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*marvel*.bin", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*marvel*.raw", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R(NULL, NULL, "disc", 0, 0, PAK_ANY, "*marvel*.gdi", ""),
    R(NULL, NULL, "disc", 0, 0, PAK_ANY, "*marvel*/*.gdi", ""),
    R(NULL, NULL, "disc", 0, 0, PAK_ANY, "*marvel*/*.cue", ""),
};
/* Capcom vs. SNK 2: the arcade's GD-ROM as MAME has it (gdl-0007a.chd, the Japanese disc of its
 * cvs2mf set, gdl-0008.chd the US one of its cvs2 set) with its PIC's zip (cvs2gd.zip or cvs2.zip),
 * or the images his first start decrypts them into (SNKGD_SL.BIN, SNKGD_SL_0008.BIN), into
 * roms/cvs2; the Dreamcast version: the player's own Japanese disc, named "Capcom vs. SNK 2" as
 * the dumps are, into disc/, and the English translation patch's .dcp beside it */
static const rule CVS2[] = {
    R("", "gdl-0007a.chd", "roms/cvs2", 0, 1, PAK_ANY, NULL, NULL),
    R("", "gdl-0008.chd", "roms/cvs2", 0, 1, PAK_ANY, NULL, NULL),
    R("", "cvs2gd.zip", "roms/cvs2", 0, 1, PAK_ANY, NULL, NULL),
    R("", "cvs2.zip", "roms/cvs2", 0, 1, PAK_ANY, NULL, NULL),
    R("", "snkgd_sl.bin", "roms/cvs2", 0, 2, PAK_ANY, NULL, NULL),
    R("", "snkgd_sl_0008.bin", "roms/cvs2", 0, 2, PAK_ANY, NULL, NULL),
    R("", "*capcom*snk*.chd", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*capcom*snk*.gdi", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*capcom*snk*.cue", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*capcom*snk*.iso", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*capcom*snk*.bin", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*capcom*snk*.raw", "disc", 0, 0, PAK_ANY, NULL, NULL),
    /* the English translation patch's file (Derek Pascarella's, release 1.2:
     * Capcom.vs.SNK.2.-.Millionaire.Fighting.2001.English.v1.2.dcp), which his port 0.1 applies to the
     * Japanese disc at its next Dreamcast start (Pinedra Collection 0.22.1) */
    R("", "*capcom*snk*.dcp", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R(NULL, NULL, "disc", 0, 0, PAK_ANY, "*capcom*snk*.gdi", ""),
    R(NULL, NULL, "disc", 0, 0, PAK_ANY, "*capcom*snk*/*.gdi", ""),
    R(NULL, NULL, "disc", 0, 0, PAK_ANY, "*capcom*snk*/*.cue", ""),
};
/* hust's Ikaruga (its setup modelled on gibletto's: its data in games/ikaruga, install_dest): the arcade's
 * GD-ROM as MAME's ikaruga set has it, gdl-0010.chd, with the set's zip, which holds the DIMM board's PIC
 * whose key decrypts the disc, into roms/ikaruga, where its start script looks; both needed (the GD-ROM
 * alone does not start). The PIC by itself (317-5081-jpn.pic), which the game takes too, goes along when
 * it is there. Its first start unpacks them into data/ beside roms/ */
static const rule IKARUGA[] = {
    R("", "gdl-0010.chd", "roms/ikaruga", 1, 1, PAK_ANY, NULL, NULL),
    R("", "ikaruga.zip", "roms/ikaruga", 1, 1, PAK_ANY, NULL, NULL),
    R("", "317-5081-jpn.pic", "roms/ikaruga", 0, 1, PAK_ANY, NULL, NULL),
};
/* Crazy Taxi (ports/crazytaxi, Pinedra's own ports of the arcade game and the Dreamcast game: one entry, either
 * version's files are enough). The arcade game: its ROM set and the NAOMI BIOS set as MAME names them, each taken
 * only with the other beside it, into arcade/ as they are. The Dreamcast game: the player's own European disc's
 * image, named "Crazy Taxi" as the dumps are, a .chd (the Dreamcast program reads one since its 0.1.1), a .gdi or
 * a .cue with its track files, into dc/disc as Marvel vs. Capcom 2's goes into disc/. The sheet brings the files it names, whatever their names (sheet_tracks: track01.bin
 * and so on, which no rule could know as this game's). What a program reads is made from them after the install
 * (the ports' prepare.py) */
/* Giga Wing 2 (ports/gigawing2, Tourniquet's port of the arcade game): its ROM set as MAME names it, into the
 * data folder as it is. No BIOS set. The port's prepare.py checks it after the install */
static const rule GIGAWING2[] = {
    R("", "gwing2.zip", "", 1, 1, PAK_ANY, NULL, NULL),
};
/* Zero Gunner 2 (ports/zerogunner2, Tourniquet's port too): as Giga Wing 2 */
static const rule ZEROGUNNER2[] = {
    R("", "zerogu2.zip", "", 1, 1, PAK_ANY, NULL, NULL),
};
/* KOF Neowave (ports/kofneowave, Tourniquet's port too): as Giga Wing 2 */
static const rule KOFNEOWAVE[] = {
    R("", "kofnw.zip", "", 1, 1, PAK_ANY, NULL, NULL),
};
static const rule CRAZYTAXI[] = {
    R("", "crzytaxi.zip", "arcade", 0, 1, PAK_ANY, "naomi.zip", NULL),
    RC("", "naomi.zip", "arcade", 0, 1, PAK_ANY, "crzytaxi.zip", NULL),
    R("", "*crazy*taxi*.chd", "dc/disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*crazy*taxi*.gdi", "dc/disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*crazy*taxi*.cue", "dc/disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*crazy*taxi*.bin", "dc/disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*crazy*taxi*.raw", "dc/disc", 0, 0, PAK_ANY, NULL, NULL),
    R(NULL, NULL, "dc/disc", 0, 0, PAK_ANY, "*crazy*taxi*.gdi", ""),
    R(NULL, NULL, "dc/disc", 0, 0, PAK_ANY, "*crazy*taxi*/*.gdi", ""),
    R(NULL, NULL, "dc/disc", 0, 0, PAK_ANY, "*crazy*taxi*/*.cue", ""),
};
/* Chaos Field (ports/chaosfield, hust's port for the SPEC VR2 core): MAME's cfield set, gdl-0025.chd with cfield.zip
 * (the PIC, whose key decrypts the disc's image), both needed, into the game's folder as they are. The folder's
 * prepare.sh makes what the program reads from them */
static const rule CHAOSFIELD[] = {
    R("", "gdl-0025.chd", "", 1, 1, PAK_ANY, NULL, NULL),
    R("", "cfield.zip", "", 1, 1, PAK_ANY, NULL, NULL),
    RC("", "naomi.zip", "", 0, 1, PAK_ANY, NULL, NULL),  /* the BIOS for NAOMI BIOS On, where cfield.zip has none */
};
/* Virtua Tennis 2 (ports/virtuatennis2, Tourniquet's port for the SPEC VR2 core): MAME's vtennis2 set, gds-0015a.chd
 * with vtennis2.zip (the PIC, whose key decrypts the disc's image), both needed, into the game's folder as they are.
 * The folder's prepare.sh makes what the program reads from them */
static const rule VIRTUATENNIS2[] = {
    R("", "gds-0015a.chd", "", 1, 1, PAK_ANY, NULL, NULL),
    R("", "vtennis2.zip", "", 1, 1, PAK_ANY, NULL, NULL),
};
/* Virtua Fighter 4 FT (ports/virtuafighter4, Tourniquet's port for the SPEC VR2 core), as Virtua Tennis 2: MAME's
 * vf4tuned set, gds-0036f.chd with vf4tuned.zip (the PIC), both needed */
static const rule VIRTUAFIGHTER4[] = {
    R("", "gds-0036f.chd", "", 1, 1, PAK_ANY, NULL, NULL),
    R("", "vf4tuned.zip", "", 1, 1, PAK_ANY, NULL, NULL),
};
/* Border Down (ports/borderdown, hust's port for the SPEC VR2 core), as Chaos Field: MAME's bdrdown set,
 * gdl-0023a.chd with bdrdown.zip (the PIC), both needed */
static const rule BORDERDOWN[] = {
    R("", "gdl-0023a.chd", "", 1, 1, PAK_ANY, NULL, NULL),
    R("", "bdrdown.zip", "", 1, 1, PAK_ANY, NULL, NULL),
    RC("", "naomi.zip", "", 0, 1, PAK_ANY, NULL, NULL),  /* the BIOS for NAOMI BIOS On, where bdrdown.zip has none */
};
/* hust's Under Defeat, as Ikaruga: MAME's undefeat set, gdl-0035.chd with undefeat.zip (the PIC, and the NAOMI's
 * BIOS and default settings EEPROM the game takes from it), into roms/undefeat, both needed; the PIC by itself
 * (317-5117-jpn.pic) along when it is there */
static const rule UNDERDEFEAT[] = {
    R("", "gdl-0035.chd", "roms/undefeat", 1, 1, PAK_ANY, NULL, NULL),
    R("", "undefeat.zip", "roms/undefeat", 1, 1, PAK_ANY, NULL, NULL),
    R("", "317-5117-jpn.pic", "roms/undefeat", 0, 1, PAK_ANY, NULL, NULL),
};
/* kimchiman52's Touhou 6: version 1.02h's six archives, all needed, and its bgm folder */
#define KOUMAKYOU "\xe7\xb4\x85\xe9\xad\x94\xe9\x83\xb7"   /* Touhou 6's Japanese name, Koumakyou, in UTF-8 */
static const rule TH06[] = {
    R("", KOUMAKYOU "CM.DAT", "", 1, 2, PAK_ANY, NULL, NULL),
    R("", KOUMAKYOU "ED.DAT", "", 1, 2, PAK_ANY, NULL, NULL),
    R("", KOUMAKYOU "IN.DAT", "", 1, 2, PAK_ANY, NULL, NULL),
    R("", KOUMAKYOU "MD.DAT", "", 1, 2, PAK_ANY, NULL, NULL),
    R("", KOUMAKYOU "ST.DAT", "", 1, 2, PAK_ANY, NULL, NULL),
    R("", KOUMAKYOU "TL.DAT", "", 1, 2, PAK_ANY, NULL, NULL),
    R("bgm", "th06_*", "bgm", 0, 0, PAK_ANY, NULL, NULL),
};
/* kimchiman52's Touhou 7: version 1.00b's th07.dat and thbgm.dat, both needed */
static const rule TH07[] = {
    R("", "th07.dat", "", 1, 1, PAK_ANY, NULL, NULL),
    R("", "thbgm.dat", "", 1, 1, PAK_ANY, NULL, NULL),
};
/* Verify the US cartridge before Collection moves it out of the install folder.
 * Match the three dump byte orders by content, independent of the player's filename. */
static const long long PW64_SIZE[] = { 8388608, 0 };
static const rule PW64[] = {
    { "", "*.[zvn]64", "", 0, 0, PAK_ANY, NULL, NULL, NULL, NULL, PW64_SIZE, "pilotwings64.rom" },
};

/* a file's SHA-256 as sha256sum prints it, into SUM (80 bytes); 0 when it can't be read */
static int file_sha256(const char *path, char *sum)
{
    /* Pass only a numeric file descriptor to the shell. The filename can contain anything. */
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return 0;
    char cmd[96];
    snprintf(cmd, sizeof cmd, "sha256sum < /proc/%ld/fd/%d", (long)getpid(), fd);
    FILE *f = popen(cmd, "r");
    int ok = f && fgets(sum, 80, f);
    if (f && pclose(f))
        ok = 0;
    close(fd);
    return ok;
}

/* whether a file is the one with the SHA-256 WANT. The last file's sum is kept while the file stays as it is: the
 * install folder is looked through at every visit of the Games page, and a file of some 30 MB takes the ARM seconds */
static int sha256_is(const char *path, const char *want)
{
    static struct {
        char path[PATHLEN], sum[80];
        struct timespec changed, modified;
        off_t size;
    } last;
    struct stat st;
    if (stat(path, &st))
        return 0;
    if (strcmp(last.path, path) || last.size != st.st_size ||
        last.modified.tv_sec != st.st_mtim.tv_sec || last.modified.tv_nsec != st.st_mtim.tv_nsec ||
        last.changed.tv_sec != st.st_ctim.tv_sec || last.changed.tv_nsec != st.st_ctim.tv_nsec) {
        last.path[0] = 0;
        if (!file_sha256(path, last.sum))
            return 0;
        snprintf(last.path, sizeof last.path, "%s", path);
        last.size = st.st_size, last.modified = st.st_mtim, last.changed = st.st_ctim;
    }
    return !strncmp(last.sum, want, 64);
}

/* whether a file is the main.pak of Plants vs. Zombies' Game of the Year Edition, whichever language's or shop's: other
 * games of its maker have a main.pak too, and the game's first edition has none of the pictures for achievements and
 * the Zombatar. Every byte of it is XORed with F7h: C0 4A C0 BA, the version 0, then an entry a file: its flags (80h: the
 * end), its name's length, the name, its size (4 bytes) and its date (8) */
static int pvz_pak(const char *path)
{
    static const uint8_t head[8] = { 0xc0, 0x4a, 0xc0, 0xba, 0, 0, 0, 0 };
    FILE *f = fopen(path, "rb");
    int lawn = 0, goty = 0, c;
    if (!f)
        return 0;
    for (int i = 0; i < 8; i++)
        if (getc(f) != (head[i] ^ 0xf7)) {
            fclose(f);
            return 0;
        }
    while (!(lawn && goty) && (c = getc(f)) != EOF && !((c ^ 0xf7) & 0x80)) {
        char nm[256];
        int n = getc(f);
        if (n == EOF || (n ^= 0xf7, fread(nm, 1, (size_t)n, f) != (size_t)n) || fseek(f, 12, SEEK_CUR))
            break;
        for (int i = 0; i < n; i++)
            nm[i] = (char)tolower((uint8_t)nm[i] ^ 0xf7);
        nm[n] = 0;
        lawn |= !strcmp(nm, "properties\\lawnstrings.txt");
        goty |= strstr(nm, "zombatar") || strstr(nm, "achievement");
    }
    fclose(f);
    return lawn && goty;
}

static int pw64_cart(const char *path)
{
    char sum[80] = "";
    return file_sha256(path, sum) &&
                 (!strncmp(sum, "32e3056e854bda2e1d79ce5d050548ffcdef51003aacb0a0fd0328c70eff31b2", 64) ||
                  !strncmp(sum, "ce2aec86fab0f082a20775082b894d8c3bfe3984efb33521f56096c1dd70ac70", 64) ||
                  !strncmp(sum, "5c4326a536d896c0e51521989e6a5c463c2b899198660ba8565bf76f52a6c739", 64));
}

/* kimchiman52's Animal Crossing: one whole GameCube image (.iso or .gcm) named Animal Crossing or GAFE01 */
static const long long GC_DISC[] = { 1459978240LL, 0 };
static const rule ANIMALCROSSING[] = {
    { "", "*animal*crossing*.iso", "disc", 0, 0, PAK_ANY, NULL, NULL, NULL, NULL, GC_DISC, "Animal Crossing.iso" },
    { "", "*animal*crossing*.gcm", "disc", 0, 0, PAK_ANY, NULL, NULL, NULL, NULL, GC_DISC, "Animal Crossing.iso" },
    { "", "gafe01*.iso", "disc", 0, 0, PAK_ANY, NULL, NULL, NULL, NULL, GC_DISC, "Animal Crossing.iso" },
    { "", "gafe01*.gcm", "disc", 0, 0, PAK_ANY, NULL, NULL, NULL, NULL, GC_DISC, "Animal Crossing.iso" },
};
/* Lumines and Lumines II (ports/lumines, ports/lumines2): the image of the player's own PSP disc whatever its name, taken
 * only when the disc says that it is the US release (psp_disc): another game's image stays in the install folder */
static const rule LUMINES[] = {
    RA("lumines.iso", "", "*.iso", "", 0, 0, PAK_ANY, NULL, NULL),
    RA("lumines.cso", "", "*.cso", "", 0, 0, PAK_ANY, NULL, NULL),
};
static const rule LUMINES2[] = {
    RA("lumines2.iso", "", "*.iso", "", 0, 0, PAK_ANY, NULL, NULL),
    RA("lumines2.cso", "", "*.cso", "", 0, 0, PAK_ANY, NULL, NULL),
};

/* Whether an image is of the PSP disc ID ("ULUS-10002"): its volume descriptor (sector 16) names it at 0x373. A .cso
 * holds the sectors deflated, each found by a list of offsets: python3's zlib reads both. */
static int psp_disc(const char *path, const char *id)
{
    /* Pass only a numeric file descriptor to the shell. The filename can contain anything. */
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return 0;
    char cmd[700], got[16] = "";
    snprintf(cmd, sizeof cmd, "python3 -c 'import struct, zlib\n"
             "f = open(\"/proc/%ld/fd/%d\", \"rb\")\n"
             "h = f.read(24)\n"
             "if h[:4] == b\"CISO\":\n"
             "    size, = struct.unpack(\"<I\", h[16:20])\n"
             "    f.seek(24 + 32768 // size * 4)\n"
             "    a, b = struct.unpack(\"<II\", f.read(8))\n"
             "    f.seek((a & 0x7fffffff) << h[21])\n"
             "    d = f.read(size)\n"
             "    d = d if a >> 31 else zlib.decompressobj(-15).decompress(d)\n"
             "else:\n"
             "    f.seek(32768)\n"
             "    d = f.read(2048)\n"
             "print(d[883:893].decode(\"latin-1\"))' 2> /dev/null", (long)getpid(), fd);
    FILE *f = popen(cmd, "r");
    int ok = f && fgets(got, sizeof got, f) && !strncmp(got, id, strlen(id));
    if (f)
        pclose(f);
    close(fd);
    return ok;
}
/* kimchiman52's Power Stone 2: the image of the player's own USA Dreamcast disc (T-1211N, version 1.000) into disc/.
 * A .gdi or a .cue whatever its name, taken only when the disc says that it is that release (ps2_disc, below), with
 * the track files it names (sheet_tracks): another release stays in the install folder. A .chd with Power Stone 2
 * in its name: it is packed and not read here, so the port's prepare.py checks it after the install (1ST_READ.BIN's
 * SHA-1) and says which release is needed where it is another */
static const rule POWERSTONE2[] = {
    R("", "*.gdi", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*.cue", "disc", 0, 0, PAK_ANY, NULL, NULL),
    R("", "*power*stone*2*.chd", "disc", 0, 0, PAK_ANY, NULL, NULL),
};

/* Whether the disc a .gdi or .cue sheet describes is Power Stone 2, USA, version 1.000: the first bytes of its
 * high-density area's data track (LBA 45000; the .cue's track 3) are the disc's header, IP.BIN, which names the
 * console ("SEGA SEGAKATANA"), the product number at 0x40 ("T1211N") and the version at 0x4A ("V1.000"). The
 * track's file is looked for beside the sheet, its sectors raw (2352 bytes, the data 16 bytes in) or 2048 */
static int ps2_disc(const char *sheet)
{
    FILE *f = fopen(sheet, "r");
    if (!f)
        return 0;
    char line[700], file[600] = "", cur[600] = "";
    size_t sl = strlen(sheet);
    int ss = 0, track = 0, cue = sl > 4 && !strcasecmp(sheet + sl - 4, ".cue");
    long long off = -1;
    while (off < 0 && fgets(line, sizeof line, f)) {
        char *q = line;
        while (*q == ' ' || *q == '\t')
            q++;
        if (!cue) {
            int n, type, sz;
            unsigned lba;
            if (sscanf(q, "%d %u %d %d", &n, &lba, &type, &sz) != 4 || lba != 45000 || type != 4 ||
                (sz != 2352 && sz != 2048))
                continue;
            for (int k = 0; k < 4; k++) {           /* past the four numbers */
                while (*q == ' ' || *q == '\t')
                    q++;
                while (*q && *q != ' ' && *q != '\t')
                    q++;
            }
            while (*q == ' ' || *q == '\t')
                q++;
            char *e = *q == '"' ? strchr(q + 1, '"') : NULL;
            if (e)
                snprintf(file, sizeof file, "%.*s", (int)(e - q - 1), q + 1);
            else
                sscanf(q, "%599s", file);
            ss = sz, off = 0;
        } else if (!strncasecmp(q, "FILE ", 5)) {
            char *b = strchr(q, '"'), *e = b ? strchr(b + 1, '"') : NULL;
            if (b && e)
                snprintf(cur, sizeof cur, "%.*s", (int)(e - b - 1), b + 1);
            else
                sscanf(q + 5, "%599s", cur);
        } else if (!strncasecmp(q, "TRACK ", 6)) {
            char mode[32] = "";
            if (sscanf(q + 6, "%d %31s", &track, mode) != 2)
                track = 0;
            ss = !strcasecmp(mode, "MODE1/2352") ? 2352 : !strcasecmp(mode, "MODE1/2048") ? 2048 : 0;
        } else if (!strncasecmp(q, "INDEX 01", 8) && track == 3 && ss) {
            int m, sec, fr;
            if (sscanf(q + 8, "%d:%d:%d", &m, &sec, &fr) == 3) {
                snprintf(file, sizeof file, "%s", cur);
                off = ((long long)m * 60 * 75 + sec * 75 + fr) * ss;
            }
        }
    }
    fclose(f);
    if (off < 0 || !file[0] || strchr(file, '/') || strchr(file, '\\'))
        return 0;
    char dir[PATHLEN], path[PATHLEN];
    snprintf(dir, sizeof dir, "%s", sheet);
    char *slash = strrchr(dir, '/');
    if (!slash)
        return 0;
    *slash = 0;
    DIR *d = opendir(dir);
    struct dirent *de;
    path[0] = 0;
    while (d && !path[0] && (de = readdir(d)))
        if (!strcasecmp(de->d_name, file))
            snprintf(path, sizeof path, "%s/%s", dir, de->d_name);
    if (d)
        closedir(d);
    uint8_t ip[0x50];
    FILE *t = path[0] ? fopen(path, "rb") : NULL;
    int ok = t && fseeko(t, off + (ss == 2352 ? 16 : 0), SEEK_SET) == 0 && fread(ip, 1, sizeof ip, t) == sizeof ip;
    if (t)
        fclose(t);
    return ok && !memcmp(ip, "SEGA SEGAKATANA", 15) && !memcmp(ip + 0x40, "T1211N ", 7) &&
           !memcmp(ip + 0x4A, "V1.000", 6);
}

/* Doom: the registered game's or The Ultimate Doom's one file, wherever it lies, in lower case as
 * run.sh looks for it (the shareware's doom1.wad is Get the demo's). The add-ons the 2024 edition
 * (GOG's and Steam's DOOM + DOOM II) has beside the games go into addons/ of the data folder,
 * Pinedra Collection's Add-on row (0.19.0, addons.h): John Romero's Sigil and Sigil II with Doom's,
 * No Rest for the Living and the Master Levels with Doom II's. Not needed; not Legacy of Rust
 * (id1.wad), which wants what PrBoom+ does not have (ports/doom/README.md) */
static const rule DOOM[] = {
    R("", "doom.wad", "", 1, 1, PAK_ANY, NULL, NULL),
    R("", "sigil.wad", "addons", 0, 1, PAK_ANY, NULL, NULL),
    R("", "sigil2.wad", "addons", 0, 1, PAK_ANY, NULL, NULL),
};
static const rule DOOM2[] = {
    R("", "doom2.wad", "doom2", 1, 1, PAK_ANY, NULL, NULL),
    R("", "nerve.wad", "addons", 0, 1, PAK_ANY, NULL, NULL),
    R("", "masterlevels.wad", "addons", 0, 1, PAK_ANY, NULL, NULL),
};
static const rule PLUTONIA[] = { R("", "plutonia.wad", "plutonia", 1, 1, PAK_ANY, NULL, NULL) };
static const rule TNT[] = { R("", "tnt.wad", "tnt", 1, 1, PAK_ANY, NULL, NULL) };
/* Hexen, its expansion Deathkings of the Dark Citadel and Heretic: the DOS games' own data files
 * (Hexen's and the expansion's at version 1.1, Heretic's at 1.3, Shadow of the Serpent Riders).
 * GOG's and Steam's package of 2025 (Heretic + Hexen) holds two files of each name: the 2025
 * edition's, changed and larger, which the engine is not known to play, at its top, and the DOS
 * games' in folders of their own (dos/base/hexen, hexendk, heretic). The DOS game's is told by its
 * size, wherever it lies and whatever lies beside it: a player's HEXEN.WAD alone is taken as
 * Doom's file is. (A first version asked for a program of the DOS game beside it and refused the
 * file alone.) The edition's sizes change with its updates; these do not. */
static const long long HEXEN_WAD[] = { 20083672, 0 }, HEXDD_WAD[] = { 4440584, 0 }, HERETIC_WAD[] = { 14189976, 0 };
static const rule HEXEN[] = { RS(HEXEN_WAD, "", "hexen.wad", "", 1, 1, PAK_ANY, NULL, NULL) };
static const rule DEATHKINGS[] = { RS(HEXDD_WAD, "", "hexdd.wad", "deathkings", 1, 1, PAK_ANY, NULL, NULL) };
static const rule HERETIC[] = { RS(HERETIC_WAD, "", "heretic.wad", "heretic", 1, 1, PAK_ANY, NULL, NULL) };
/* Duke Nukem 3D: the one group file, in capitals as the engine looks for it (the Atomic Edition's,
 * version 1.3D's or the 20th Anniversary World Tour's: the engine tells them by their checksums),
 * and the taunts' file beside it. GOG's setup file (Atomic Edition 1.5) holds both at its top,
 * beside DOSBox (DUKE3D.GRP 44,356,548 bytes) */
static const rule DUKE[] = {
    R("", "duke3d.grp", "", 1, 2, PAK_ANY, NULL, NULL),
    R("", "duke.rts", "", 0, 2, PAK_ANY, "duke3d.grp", NULL),
};
/* Homeworld (Gardens of Kadesh): the English game's files as they are in its installed folder, of the
 * Homeworld Remastered Collection's classic game (GOG, Steam: Homeworld1Classic/Data) or of the CD's
 * setup patched to 1.05. The engine starts with three of them, Homeworld.big, the speech and the
 * music, and stops where one is missing ("Unable to open file"): all three needed, the speech and the
 * music only from beside Homeworld.big. Update.big, the 1.05 patch's data, is the CD version's: the
 * Remastered Collection has none, and the engine goes without it. The two archives go in under the
 * names the engine opens them by: the Remastered Collection's is homeworld.big, and the engine finds
 * the speech and the music in any case but opens the archive by its one spelling, which a drive that
 * tells the cases apart (ext4) does not find under another. The cutscenes: the Movies folder (the
 * CD's MOVIES: 17 animatics between the missions and the two intros. The Remastered Collection's:
 * the 17), Bink videos, not needed, into Movies/ in lower case, as the engine opens them by path
 * through FFmpeg */
static const rule HOMEWORLD[] = {
    RA("Homeworld.big", "", "homeworld.big", "", 1, 0, PAK_ANY, NULL, NULL),
    RA("Update.big", "", "update.big", "", 0, 0, PAK_ANY, "homeworld.big", NULL),
    R("", "hw_comp.vce", "", 1, 0, PAK_ANY, "homeworld.big", NULL),
    R("", "hw_music.wxd", "", 1, 0, PAK_ANY, "homeworld.big", NULL),
    R("movies", "*.bik", "Movies", 0, 1, PAK_ANY, NULL, NULL),
};
/* Tyrian: the folder that holds tyrian1.lvl, whole: the freeware's tyrian21 or Tyrian 2000's */
static const rule TY[] = {
    R("", "tyrian1.lvl", "", 1, 0, PAK_ANY, NULL, NULL),
    R(NULL, NULL, "", 0, 0, PAK_ANY, "tyrian1.lvl", ""),
};

/* Maldita Castilla: the game's Android build and its data, of the release Get the game takes them from (their sizes:
 * another version's are not taken) */
static const long long MALDITA_APK[] = { 2219310, 0 }, MALDITA_DROID[] = { 49439338, 0 };
static const rule MALDITA[] = {
    RS(MALDITA_APK, "", "mygame.apk", "", 1, 1, PAK_ANY, NULL, NULL),
    RS(MALDITA_DROID, "", "game.droid", "", 1, 1, PAK_ANY, NULL, NULL),
};

/* Donut Dodo (ports/donutdodo): DonutDodo.pck of the RetroPie Edition, version 1.39, which the port was made for, known
 * by its size and its SHA-256. Another version's stays in the install folder, and so does one inside an archive, where
 * it can't be read before it is unpacked. The tests give a sum of their own */
#ifndef DONUTDODO_SHA256
#define DONUTDODO_SHA256 "b5b9cc58ef3d767d70cc3290924b5b34ef58caa8ef033b617db6e4530ee2b78d"
#endif
static const long long DONUTDODO_PCK[] = { 32821568, 0 };
static const rule DONUTDODO[] = {
    { "", "donutdodo.pck", "", 1, 0, PAK_ANY, NULL, NULL, NULL, NULL, DONUTDODO_PCK, "DonutDodo.pck" },
};

/* Cash Cow DX (ports/cashcowdx): CashCowDX.pck of the GOG release or of Steam's, of the one version the port was made
 * for, each known by its size and its SHA-256. Another version's stays in the install folder, and so does one inside
 * an archive, where it can't be read before it is unpacked. Steam's file is the same game with Steam's own part,
 * which does not load here (ports/cashcowdx/README.md). The tests give sums of their own */
#ifndef CASHCOWDX_SHA256
#define CASHCOWDX_SHA256 "4436b7509cab462f3efb1c56a0aba2997407ace231f6a16c35f4b1796d2d5b6c"
#endif
#ifndef CASHCOWDX_STEAM_SHA256
#define CASHCOWDX_STEAM_SHA256 "42d24736b977e55827cb072dd567f5c8816f231c0cdc565be189bb0341b8ef8e"
#endif
#define CASHCOWDX_STEAM_SIZE 24861552
static const long long CASHCOWDX_PCK[] = { 24861488, CASHCOWDX_STEAM_SIZE, 0 };
static const rule CASHCOWDX[] = {
    { "", "cashcowdx.pck", "", 1, 0, PAK_ANY, NULL, NULL, NULL, NULL, CASHCOWDX_PCK, "CashCowDX.pck" },
};

/* Plants vs. Zombies (ports/pvz): main.pak of the Game of the Year Edition, known by what it holds (pvz_pak). The files
 * of the folder properties beside it are in it too. Inside an archive it can't be read before it is unpacked */
static const rule PVZ[] = { RA("main.pak", "", "main.pak", "", 1, 0, PAK_ANY, NULL, NULL) };

/* Cursed Castilla (ports/cursedcastilla): the Steam version's data.win of the one build the port takes, known by its
 * size and its header (cursed_win: another GameMaker game's file has the same name), with the rest of the folder
 * Steam's console downloaded or by itself. The port's run.sh makes game.droid from it at the first start and checks
 * then (xdelta3 takes that build's alone); or that game.droid, made already, by its size. Either is enough */
static const long long CURSED_WIN[] = { 103818127, 0 }, CURSED_DROID[] = { 103818255, 0 };
static const rule CURSEDCASTILLA[] = {
    { "", "data.win", "", 0, 1, PAK_ANY, NULL, NULL, NULL, NULL, CURSED_WIN, NULL },
    RS(CURSED_DROID, "", "game.droid", "", 0, 1, PAK_ANY, NULL, NULL),
};
/* whether a data.win is that build's. GameMaker's data starts with the chunk GEN8, which holds the game's number and
 * the time it was built: read from the file's first bytes, so the looks into the install folder cost nothing (the
 * SHA-256 of its 104 MB takes the MiSTer seven seconds) */
static int cursed_win(const char *path)
{
    /* "FORM", its length, "GEN8", its length, the chunk: the game's number at 20, the time at 92 */
    static const unsigned char GAME[4] = { 0x8b, 0xc3, 0x58, 0x2c }, BUILT[8] = { 0x36, 0x0e, 0x01, 0x58, 0, 0, 0, 0 };
    unsigned char h[116];
    FILE *f = fopen(path, "rb");
    int ok = f && fread(h, 1, sizeof h, f) == sizeof h;
    if (f)
        fclose(f);
    return ok && !memcmp(h, "FORM", 4) && !memcmp(h + 8, "GEN8", 4) && !memcmp(h + 36, GAME, 4) &&
           !memcmp(h + 108, BUILT, 8);
}

#define G(id, rules, gog, sold, folder) { id, rules, (int)(sizeof rules / sizeof rules[0]), sold, folder, gog, NULL }
#define GS(id, rules, setup, sold, folder) { id, rules, (int)(sizeof rules / sizeof rules[0]), sold, folder, 1, setup }
/* GOG's setup files as they were installed here (a newer version's number differs): Quake II: Quad
 * Damage holds both mission packs, Quake: The Offering both of Quake's, Quake III Arena Team Arena */
#define GOG_Q1 "setup_quake_the_offering_2.0.0.6.exe"
#define GOG_Q2 "setup_quake2_quad_damage_2.0.0.3.exe"
#define GOG_Q3 "setup_quake3_2.0.0.2.exe"
#define GOG_TR "setup_tomb_raider_1_20180105_(17652).exe"
#define GOG_HH "setup_heretic_plus_hexen_4790-v2_(64bit)_(86300).exe"
#define GOG_DUKE "setup_duke_nukem_3d_1.5_(28044).exe"
/* Match the installed game's names individually so a missing late mission is caught before play.
 * Keep the same case on ext4 as the original data on the CD. */
#define MDK_FILE(dir, file, need) R(dir, file, dir, need, 2, PAK_ANY, NULL, NULL)
#define MDK_LEVEL(n) \
    MDK_FILE("TRAVERSE/LEVEL" n, "LEVEL" n ".CMI", 1), MDK_FILE("TRAVERSE/LEVEL" n, "LEVEL" n ".DTI", 1), \
    MDK_FILE("TRAVERSE/LEVEL" n, "LEVEL" n "O.MTO", 1), MDK_FILE("TRAVERSE/LEVEL" n, "LEVEL" n "O.SNI", 1), \
    MDK_FILE("TRAVERSE/LEVEL" n, "LEVEL" n "S.MTI", 1), MDK_FILE("TRAVERSE/LEVEL" n, "LEVEL" n "S.SNI", 1), \
    MDK_FILE("MISC", "LOAD_" n ".LBB", 1)
static const rule MDK[] = {
    MDK_FILE("TRAVERSE", "TRAVSPRT.BNI", 1), MDK_FILE("TRAVERSE", "TRAVERSE.SNI", 1),
    MDK_LEVEL("3"), MDK_LEVEL("4"), MDK_LEVEL("5"), MDK_LEVEL("6"), MDK_LEVEL("7"), MDK_LEVEL("8"),
    MDK_FILE("FALL3D", "FALL3D.BNI", 1), MDK_FILE("FALL3D", "FALL3D.SNI", 1),
    MDK_FILE("FALL3D", "FALL3D_1.MTI", 1), MDK_FILE("FALL3D", "FALL3D_2.MTI", 1),
    MDK_FILE("FALL3D", "FALL3D_3.MTI", 1), MDK_FILE("FALL3D", "FALL3D_4.MTI", 1),
    MDK_FILE("FALL3D", "FALL3D_5.MTI", 1), MDK_FILE("STREAM", "STREAM.BNI", 1),
    MDK_FILE("STREAM", "STREAM.MTI", 1), MDK_FILE("MISC", "FINISH.BNI", 1),
    MDK_FILE("MISC", "MDKFONT.FTI", 1), MDK_FILE("MISC", "MDKSOUND.SNI", 1),
    MDK_FILE("MISC", "OPTIONS.BNI", 1), MDK_FILE("MISC", "STATS.BNI", 1), MDK_FILE("MISC", "STATS.MTI", 1),
    MDK_FILE("MISC", "MDKS_00[1-8].GIF", 0), MDK_FILE("MISC", "MDK12.FLC", 0),
    MDK_FILE("MISC/FLIC", "MDK12.FLC", 0), MDK_FILE("MISC/FLIC", "MDKBZK.MVE", 0),
    MDK_FILE("MISC/FLIC", "MDKEND.FLC", 0),
};
#undef MDK_LEVEL
#undef MDK_FILE

static const rule DARKFORCES[] = {
    R("", "DARK.GOB", "", 1, 2, PAK_ANY, NULL, NULL),
    R("", "SOUNDS.GOB", "", 1, 2, PAK_ANY, NULL, NULL),
    R("", "SPRITES.GOB", "", 1, 2, PAK_ANY, NULL, NULL),
    R("", "TEXTURES.GOB", "", 1, 2, PAK_ANY, NULL, NULL),
    R("LFD", "AGENTMNU.LFD", "LFD", 1, 2, PAK_ANY, NULL, NULL),
    R("LFD", "MENU.LFD", "LFD", 1, 2, PAK_ANY, NULL, NULL),
    R("LFD", "*.LFD", "LFD", 0, 2, PAK_ANY, NULL, NULL),
};
#ifdef PND_OVERLAY
#include "overlay/install_rules.inc"
#endif
static const game_rules GAMES[] = {
    GS("quake", Q1, GOG_Q1, "The full game is on GOG (Quake: The Offering) and Steam.",
      "the id1 folder (PAK0.PAK and PAK1.PAK)"),
    GS("armagon", ARMAGON, GOG_Q1, "Scourge of Armagon comes with Quake on GOG (Quake: The Offering) and Steam.",
      "the hipnotic folder (PAK0.PAK)"),
    GS("dissolution", DISSOLUTION, GOG_Q1, "Dissolution of Eternity comes with Quake on GOG (Quake: The Offering) and "
      "Steam.", "the rogue folder (PAK0.PAK)"),
    GS("q2", Q2, GOG_Q2, "Quake II is on GOG and Steam.",
      "the baseq2 folder (pak0.pak to pak2.pak, and video/), plus GOG's music folder next to it for the soundtrack "
      "(or ripped CD tracks named 02.ogg and up in baseq2/music)"),
    GS("reckoning", RECKONING, GOG_Q2, "The Reckoning comes with Quake II on GOG and Steam.", "the xatrix folder"),
    GS("groundzero", GROUNDZERO, GOG_Q2, "Ground Zero comes with Quake II on GOG and Steam.", "the rogue folder"),
    GS("q3", Q3, GOG_Q3, "Quake III Arena is on GOG and Steam.", "the baseq3 folder (pak0.pk3 to pak8.pk3)"),
    GS("teamarena", TA, GOG_Q3, "Team Arena, Quake III's expansion, comes with Quake III Arena on GOG, and Steam "
      "sells it separately (Quake III: Team Arena). Needs Quake III Arena's full game.",
      "the missionpack folder (pak0.pk3)"),
    G("doom", DOOM, 0, "Doom is on Steam and GOG (DOOM + DOOM II). It needs DOOM.WAD, version 1.9 or The Ultimate "
      "Doom.", "DOOM.WAD"),
    G("doom2", DOOM2, 0, "Doom II is on Steam and GOG (DOOM + DOOM II).", "DOOM2.WAD"),
    G("plutonia", PLUTONIA, 0, "Final Doom is on Steam and GOG (included in DOOM + DOOM II).", "PLUTONIA.WAD"),
    G("tnt", TNT, 0, "Final Doom is on Steam and GOG (included in DOOM + DOOM II).", "TNT.WAD"),
    GS("hexen", HEXEN, GOG_HH, "Hexen is on GOG and Steam (Heretic + Hexen). The package has the DOS version next to "
      "the 2025 edition. The DOS version's HEXEN.WAD (v1.1) is the one you need.",
      "the DOS version's HEXEN.WAD (20,083,672 bytes, in GOG's package under dos/base/hexen, not the bigger file of "
      "the same name at the top)"),
    GS("deathkings", DEATHKINGS, GOG_HH, "Deathkings of the Dark Citadel comes with Hexen on GOG and Steam (Heretic "
      "+ Hexen). Needs Hexen's full game.",
      "the DOS version's HEXDD.WAD (4,440,584 bytes, in GOG's package under dos/base/hexendk, not the bigger file of "
      "the same name at the top)"),
    GS("heretic", HERETIC, GOG_HH, "Heretic: Shadow of the Serpent Riders is on GOG and Steam (Heretic + Hexen). The "
      "package has the DOS version next to the 2025 edition. The DOS version's HERETIC.WAD is the one you need.",
      "the DOS version's HERETIC.WAD (14,189,976 bytes, in GOG's package under dos/base/heretic, not the bigger file "
      "of the same name at the top)"),
    GS("duke3d", DUKE, GOG_DUKE, "Duke Nukem 3D is on GOG (Atomic Edition) and Steam (20th Anniversary World Tour). "
      "The Atomic Edition from a CD works too.", "DUKE3D.GRP (and DUKE.RTS)"),
    G("mvc2", MVC2, -1, "Marvel vs. Capcom 2 needs the arcade's ROM set (MAME's mvsc2.zip) or your own USA Dreamcast "
      "disc. Either one is enough.", "mvsc2.zip, or the disc's image (.chd, .gdi with its tracks, .cue with its "
      ".bins, .iso) with Marvel in its name"),
    /* the English patch as gibletto asks for it (he names this file for the player to use): its .dcp
     * beside the unpatched disc */
    G("cvs2", CVS2, -1, "Capcom vs. SNK 2 needs the arcade's GD-ROM (MAME's gdl-0007a.chd, or the US disc's "
      "gdl-0008.chd, with cvs2gd.zip) or your own Japanese Dreamcast disc. One of them is enough. For the "
      "Dreamcast version in English, add the .dcp file of Derek Pascarella's English translation patch, release "
      "1.2, and keep the disc unpatched: the game applies the patch itself.",
      "gdl-0007a.chd or gdl-0008.chd with cvs2gd.zip, or the disc's image (.chd, .gdi with its tracks, .cue "
      "with its .bins, .iso) with Capcom vs. SNK in its name, and for English "
      "Capcom.vs.SNK.2.-.Millionaire.Fighting.2001.English.v1.2.dcp"),
    G("ikaruga", IKARUGA, -1, "Ikaruga needs the arcade's GD-ROM as MAME's ikaruga set has it: gdl-0010.chd and "
      "ikaruga.zip, both.", "gdl-0010.chd and ikaruga.zip"),
    G("underdefeat", UNDERDEFEAT, -1, "Under Defeat needs the arcade's GD-ROM as MAME's undefeat set has it: "
      "gdl-0035.chd and undefeat.zip, both.", "gdl-0035.chd and undefeat.zip"),
    G("th06", TH06, -1, "Touhou 6 needs the files of your own copy of the game at version 1.02h: its six .DAT "
      "files, and its bgm folder for the music. The Steam edition's files do not work.",
      "the six .DAT files (their Japanese names as they are) and the bgm folder from the game's folder"),
    G("th07", TH07, -1, "Touhou 7 needs the files of your own copy of the game at version 1.00b: th07.dat and "
      "thbgm.dat, both.", "th07.dat and thbgm.dat from the game's folder"),
    G("pilotwings64", PW64, -1, "Pilotwings 64 needs an unmodified dump of your own USA Nintendo 64 cartridge.",
      "the USA cartridge dump, uncompressed (8 MiB, .z64, .v64 or .n64)"),
    G("lumines", LUMINES, -1, "Lumines needs the image of your own PSP disc, the US release of Lumines: Puzzle Fusion "
      "(ULUS10002).", "the disc's image (.iso or .cso)"),
    G("lumines2", LUMINES2, -1, "Lumines II needs the image of your own PSP disc, the US release (ULUS10183).",
      "the disc's image (.iso or .cso)"),
    G("animalcrossing", ANIMALCROSSING, -1, "Animal Crossing needs the image of your own USA GameCube disc (GAFE01, "
      "revision 0) as a plain .iso or .gcm. Other formats (RVZ, CISO, NKit) are converted to ISO in Dolphin first.",
      "the disc's whole image (.iso or .gcm) with Animal Crossing or GAFE01 in its name"),
    G("chaosfield", CHAOSFIELD, -1, "Chaos Field needs the arcade's GD-ROM as MAME's cfield set has it: gdl-0025.chd "
      "and cfield.zip, both. naomi.zip is needed only for starting through the NAOMI's BIOS, and only where your "
      "cfield.zip doesn't have the BIOS.", "gdl-0025.chd and cfield.zip"),
    G("borderdown", BORDERDOWN, -1, "Border Down needs the arcade's GD-ROM as MAME's bdrdown set has it: gdl-0023a.chd "
      "and bdrdown.zip, both. naomi.zip is needed only for starting through the NAOMI's BIOS, and only where your "
      "bdrdown.zip doesn't have the BIOS.", "gdl-0023a.chd and bdrdown.zip"),
    G("powerstone2", POWERSTONE2, -1, "Power Stone 2 needs the image of your own USA Dreamcast disc (T-1211N, "
      "version 1.000): a .gdi or a .cue with its track files, or a .chd. Other releases don't work.",
      "the disc's image (.gdi or .cue with its tracks, or a .chd with Power Stone 2 in its name)"),
    G("crazytaxi", CRAZYTAXI, -1, "Crazy Taxi needs the arcade game's ROM set with the NAOMI BIOS set as MAME names "
      "them (crzytaxi.zip and naomi.zip, both), or the image of your own European Dreamcast disc. Either one is "
      "enough.", "crzytaxi.zip and naomi.zip, or the disc's image (.chd, .gdi with its tracks, or .cue with its "
      ".bins) with Crazy Taxi in its name"),
    G("gigawing2", GIGAWING2, -1, "Giga Wing 2 needs the arcade game's ROM set as MAME names it: gwing2.zip. No BIOS "
      "set.", "gwing2.zip"),
    G("zerogunner2", ZEROGUNNER2, -1, "Zero Gunner 2 needs the arcade game's ROM set as MAME names it: zerogu2.zip. No "
      "BIOS set.", "zerogu2.zip"),
    G("kofneowave", KOFNEOWAVE, -1, "KOF Neowave needs the arcade game's ROM set as MAME names it: kofnw.zip. No BIOS "
      "set.", "kofnw.zip"),
    G("virtuatennis2", VIRTUATENNIS2, -1, "Virtua Tennis 2 needs the arcade's GD-ROM as MAME's vtennis2 set has it: "
      "gds-0015a.chd and vtennis2.zip, both. No BIOS set.", "gds-0015a.chd and vtennis2.zip"),
    G("virtuafighter4", VIRTUAFIGHTER4, -1, "Virtua Fighter 4 - Final Tuned (Pinedra Edition) needs the arcade's GD-ROM "
      "as MAME's vf4tuned set has it: gds-0036f.chd and vf4tuned.zip, both. No BIOS set.", "gds-0036f.chd and vf4tuned.zip"),
    GS("openlara", TR, GOG_TR, "Tomb Raider (1996) is on GOG and Steam (Tomb Raider I).",
      "GAME.GOG and GAME.DAT (the CD image, plus 02.mp3 to 10.mp3 for the music), or the CD's DATA and FMV folders"),
    G("homeworld", HOMEWORLD, 2, "Homeworld is sold in the Homeworld Remastered Collection on GOG and Steam, which "
      "has the classic game beside the new one. An original CD works too (English, patched to version 1.05): "
      "copy its Update.big as well.",
      "Homeworld.big, HW_Comp.vce and HW_Music.wxd (and the Movies folder for the cutscenes) from the classic "
      "game's folder Homeworld1Classic/Data"),
    G("tyrian", TY, 0, "Tyrian 2.1 is freeware: Get the game downloads it. Tyrian 2000 (GOG) works too.",
      "the folder with tyrian1.lvl (the freeware's tyrian21, or Tyrian 2000's)"),
    G("maldita", MALDITA, -1, "Maldita Castilla is freeware: Get the game downloads it.",
      "mygame.apk and game.droid from the game's MiSTer release (v0.4.2, its folder games/gmloader)"),
    G("cursedcastilla", CURSEDCASTILLA, -1, "Cursed Castilla (Maldita Castilla EX) needs your own copy, which is sold "
      "on Steam, and of it one build: open Steam's console (steam://open/console) and enter download_depot 534290 "
      "534291 8142126060031850682. The build Steam installs by itself does not work.",
      "data.win (103,818,127 bytes) from the folder Steam's console downloaded, by itself or with the folder"),
    G("donutdodo", DONUTDODO, -1, "Donut Dodo needs your own copy of Donut Dodo - RetroPie Edition, which Zapposh sells "
      "at zapposh.itch.io/donut-dodo-retropie-edition. Only version 1.39 works, which this port was made for: the "
      "file of another version or edition is not taken and stays in the install folder.",
      "DonutDodo.pck (32,821,568 bytes, unpacked from the download, where it is in DonutDodo/gamedata)"),
    G("cashcowdx", CASHCOWDX, -1, "Cash Cow DX needs your own copy, from GOG or from Steam. Only the version this port was "
      "made for works: the file of another version is not taken and stays in the install folder.",
      "CashCowDX.pck (GOG: 24,861,488 bytes, unpacked from the Linux installer, where it is in data/noarch/game. "
      "Steam: 24,861,552 bytes, from the installed game's folder)"),
    G("pvz", PVZ, -1, "Plants vs. Zombies needs your own copy of the Game of the Year Edition, from Steam for example. "
      "The main.pak of the game's first edition or of another game is not taken and stays in the install folder.",
      "main.pak from the installed game's folder (Steam: 45,453,180 bytes), by itself or with the folder"),
    GS("mdk", MDK, "setup_mdk_1.0_hotfix_(56405).exe", "The original MDK is on GOG.",
      "the TRAVERSE, FALL3D, STREAM and MISC folders from the installed game"),
    G("darkforces", DARKFORCES, 0, "Use your installed copy of the original PC release of Star Wars: Dark Forces.",
      "DARK.GOB, SOUNDS.GOB, SPRITES.GOB, TEXTURES.GOB and the LFD folder"),
#ifdef PND_OVERLAY
#include "overlay/install_games.inc"
#endif
};
#define NG ((int)(sizeof GAMES / sizeof GAMES[0]))

static const game_rules *find(const char *id)
{
    for (int i = 0; i < NG; i++)
        if (!strcmp(GAMES[i].game, id))
            return &GAMES[i];
    return NULL;
}

int install_known(const char *id) { return find(id) != NULL; }

int install_addons(const char *id)
{
    const game_rules *g = find(id);
    for (int i = 0; g && i < g->n; i++)
        if (!g->r[i].need && g->r[i].dest && !strcmp(g->r[i].dest, "addons"))
            return 1;
    return 0;
}

/* the ways to get a game's files into the install folder (two ways, GOG's setup file first):
 * where it is sold, then the ways, numbered */
const char *install_sold(const char *id)
{
    const game_rules *g = find(id);
    return g ? g->sold : "";
}

int install_ways(const char *id, char *w1, size_t n1, char *w2, size_t n2)
{
    const game_rules *g = find(id);
    if (!g)
        return 0;
    char *w[2] = { w1, w2 };
    size_t n[2] = { n1, n2 };
    int k = 0;
    if (g->gog < 0) {                   /* no PC game: a ROM set, a disc (gibletto's ports) */
        snprintf(w[k], n[k], "Copy %s into the install folder.", g->folder);
        return 1;
    }
    if (g->gog == 1 && g->setup)
        snprintf(w[k], n[k], "GOG setup file: put %s (a newer version's number may differ) into the install folder "
                 "as is. Pinedra Collection unpacks it right on the MiSTer.", g->setup), k++;
    else if (g->gog == 1)
        snprintf(w[k], n[k], "GOG setup file: put setup_....exe (plus its .bin parts, if any) into the install "
                 "folder as is. Pinedra Collection unpacks it right on the MiSTer."), k++;
    snprintf(w[k], n[k], "From an install on a PC (%s): copy %s into the install folder.",
             g->gog ? "GOG or Steam" : "Steam", g->folder);
    return k + 1;
}

/* ---- the install folder's files ------------------------------------------------------------ */

static char tools[PATHLEN] = ".";
void install_tools(const char *dir) { snprintf(tools, sizeof tools, "%s", dir); }

const char *install_cacert(void)
{
    static const char *const pem[] = { "/media/fat/Scripts/.config/downloader/cacert.pem", "/media/fat/pinedra/cacert.pem" };
    for (int i = 0; i < 2; i++)
        if (access(pem[i], R_OK) == 0)
            return pem[i];
    return NULL;
}

typedef struct {
    char *path;             /* a real file, or "<setup file>.contents/<path inside>" */
    long long size;
    int inst;               /* the setup file (setups[]), -1 a real file */
    const char *inner;      /* the path inside the setup file */
} found;
static found *fl;
static int nfl, capfl;

static void push(const char *path, long long size, int inst, const char *inner)
{
    if (nfl == capfl) {
        capfl = capfl ? capfl * 2 : 256;
        fl = realloc(fl, (size_t)capfl * sizeof *fl);
    }
    fl[nfl].path = strdup(path);
    fl[nfl].size = size;
    fl[nfl].inst = inst;
    fl[nfl].inner = inner ? fl[nfl].path + strlen(path) - strlen(inner) : NULL;
    nfl++;
}

/* the setup files seen in this scan, and their listings (kept while the file does not change) */
#define MAXSETUP 16
static struct {
    char path[1024];
    time_t mtime;
    long long size;
    int kind;               /* PAK_Q1: holds id1/pak0.pak, PAK_Q2: baseq2/pak0.pak */
    int ok;                 /* innoextract (7zr) read it */
    int arch;               /* 0 a GOG setup file (innoextract), 1 a 7-Zip archive (7zr) */
    char lang[12];          /* the language its listing was made for */
    char *list;             /* "size path" lines */
} setups[MAXSETUP];
static int nsetups;

/* whether the setup file PATH is a 7-Zip archive (its listing's, else by its name) */
static int setups_arch(const char *path)
{
    for (int k = 0; k < nsetups; k++)
        if (!strcmp(setups[k].path, path))
            return setups[k].arch;
    return !fnmatch("*.7z", path, FNM_CASEFOLD);
}

static void list_setup(const char *path, const struct stat *st, int arch)
{
    int k;
    for (k = 0; k < nsetups; k++)
        if (!strcmp(setups[k].path, path))
            break;
    if (k == nsetups) {
        if (nsetups == MAXSETUP)
            return;
        nsetups++;
        memset(&setups[k], 0, sizeof setups[k]);
        snprintf(setups[k].path, sizeof setups[k].path, "%s", path);
    }
    if (setups[k].list && setups[k].mtime == st->st_mtime && setups[k].size == st->st_size
        && (arch || !strcmp(setups[k].lang, gog_lang)))
        return;
    free(setups[k].list);
    setups[k].list = NULL;
    setups[k].mtime = st->st_mtime, setups[k].size = st->st_size;
    setups[k].ok = 0, setups[k].kind = PAK_ANY, setups[k].arch = arch;
    snprintf(setups[k].lang, sizeof setups[k].lang, "%s", gog_lang);
    char cmd[2300];
    if (arch)                           /* 7zr's technical list: "Path = ", "Size = ", "Folder = +" a file each */
        snprintf(cmd, sizeof cmd, "'%s/7zr' l -slt -ba '%s' 2>/dev/null", tools, path);
    else
        snprintf(cmd, sizeof cmd, "'%s/innoextract' -l -s --list-sizes --collisions=rename --default-language %s"
                 " '%s' 2>/dev/null", tools, gog_lang, path);
    FILE *p = popen(cmd, "r");
    if (!p)
        return;
    size_t cap = 1 << 16, len = 0;
    char *buf = malloc(cap), line[2048], name[2048] = "";
    long long sz = -1;
    int folder = 0;
    while (fgets(line, sizeof line, p)) {
        if (arch) {
            /* into innoextract's "size path" lines: a file's when its block ends (an empty line) */
            line[strcspn(line, "\r\n")] = 0;
            if (!strncmp(line, "Path = ", 7))
                snprintf(name, sizeof name, "%s", line + 7);
            else if (!strncmp(line, "Size = ", 7))
                sz = atoll(line + 7);
            else if (!strncmp(line, "Folder = +", 10) || (!strncmp(line, "Attributes = ", 13) && line[13] == 'D'))
                folder = 1;
            if (line[0])
                continue;
            if (name[0] && sz >= 0 && !folder)
                snprintf(line, sizeof line, "%lld %.2000s\n", sz, name);
            else
                line[0] = 0;
            name[0] = 0, sz = -1, folder = 0;
        }
        size_t n = strlen(line);
        if (len + n + 1 > cap)
            buf = realloc(buf, cap *= 2);
        memcpy(buf + len, line, n);
        len += n;
    }
    if (arch && name[0] && sz >= 0 && !folder) {        /* the last block, without an empty line after it */
        char l2[2100];
        int n = snprintf(l2, sizeof l2, "%lld %.2000s\n", sz, name);
        if (len + (size_t)n + 1 > cap)
            buf = realloc(buf, cap += (size_t)n + 1);
        memcpy(buf + len, l2, (size_t)n);
        len += (size_t)n;
    }
    buf[len] = 0;
    setups[k].ok = pclose(p) == 0 && len > 0;
    setups[k].list = buf;
    setups[k].kind = strcasestr(buf, "id1/pak0.pak") ? PAK_Q1 : strcasestr(buf, "baseq2/pak0.pak") ? PAK_Q2 : PAK_ANY;
}

/* The files a setup file holds once more: for another language than the one asked for. innoextract
 * (--collisions=rename) lists such a file as PATH@LANGUAGE, and one that shares its path for another
 * reason as PATH$N. Neither goes into the found files: the plain PATH is the one that is unpacked. */
typedef struct {
    int inst;               /* its setup file (setups[]) */
    char *path;             /* the path inside, without the language */
    char lang[12];
} variant;
static variant *vl;
static int nvl, capvl;

/* 1: INNER is a language's own file (the language into LANG, the path cut before the @); 2: renamed
 * for another reason; 0: a plain path */
static int renamed(char *inner, char *lang, size_t n)
{
    char *base = strrchr(inner, '/');
    base = base ? base + 1 : inner;
    char *at = strrchr(base, '@'), *d = strrchr(base, '$');
    if (at && at != base && isalpha((unsigned char)at[1]) && isalpha((unsigned char)at[2]) && strlen(at + 1) < n) {
        const char *c = at + 1;
        while (isalnum((unsigned char)*c) || *c == '-')
            c++;
        if (!*c) {
            snprintf(lang, n, "%s", at + 1);
            *at = 0;
            return 1;
        }
    }
    if (d && d != base && d[1] && strspn(d + 1, "0123456789") == strlen(d + 1))
        return 2;
    return 0;
}

static int collect(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)f;
    if (flag != FTW_F || strstr(p, "/.unpack/"))
        return 0;
    const char *name = strrchr(p, '/') + 1;
    if (!fnmatch("setup_*.exe", name, FNM_CASEFOLD))
        list_setup(p, st, 0);
    else if (!fnmatch("*.7z", name, FNM_CASEFOLD))
        list_setup(p, st, 1);
    push(p, st->st_size, -1, NULL);
    return 0;
}

static void collect_setups(void)
{
    for (int k = 0; k < nsetups; k++) {
        if (!setups[k].ok || access(setups[k].path, F_OK))
            continue;
        for (char *l = setups[k].list; *l;) {
            char *e = strchr(l, '\n');
            if (e)
                *e = 0;
            char *sp = strchr(l, ' ');
            char lang[12];
            int ren = sp && sp[1] && !setups[k].arch ? renamed(sp + 1, lang, sizeof lang) : 0;
            if (ren == 1) {
                if (nvl == capvl) {
                    capvl = capvl ? capvl * 2 : 32;
                    vl = realloc(vl, (size_t)capvl * sizeof *vl);
                }
                vl[nvl].inst = k;
                vl[nvl].path = strdup(sp + 1);
                snprintf(vl[nvl].lang, sizeof vl[nvl].lang, "%s", lang);
                nvl++;
                sp[1 + strlen(sp + 1)] = '@';       /* the listing as it was: it is kept */
            } else if (!ren && sp && sp[1] && sp[strlen(sp) - 1] != '/' && strlen(setups[k].path) + strlen(sp) + 11 < 2200) {
                char path[2200];
                snprintf(path, sizeof path, "%s.contents/%s", setups[k].path, sp + 1);
                push(path, atoll(l), k, sp + 1);
            }
            if (!e)
                break;
            *e = '\n';
            l = e + 1;
        }
    }
}

static void collect_free(void)
{
    for (int i = 0; i < nfl; i++)
        free(fl[i].path);
    free(fl);
    fl = NULL;
    nfl = capfl = 0;
    for (int i = 0; i < nvl; i++)
        free(vl[i].path);
    free(vl);
    vl = NULL;
    nvl = capvl = 0;
}

/* a file of that name (any case) in that directory of the found files */
/* a name, or a pattern (fnmatch, any case: gibletto's ports' disc images, 0.21.0) */
static int name_is(const char *pat, const char *name)
{
    return strpbrk(pat, "*?[") ? !fnmatch(pat, name, FNM_CASEFOLD | FNM_PATHNAME) : !strcasecmp(name, pat);
}

static int src_has(const char *dir, const char *name)
{
    size_t n = strlen(dir);
    for (int i = 0; i < nfl; i++)
        if (!strncasecmp(fl[i].path, dir, n) && fl[i].path[n] == '/' && name_is(name, fl[i].path + n + 1))
            return 1;
    return 0;
}

/* the found files' directories that hold a file of that name (any case): a tree rule's bases,
 * looked up once per rule (searching every file at each level above every file took seconds on
 * the MiSTer with a setup file's 1590 files) */
static int marker_dirs(const char *name, char ***out)
{
    int n = 0;
    *out = NULL;
    /* "FOLDER/FILE": a file matching FILE in a folder whose name matches FOLDER (a disc's .gdi named
     * disc.gdi, the game's name on its folder: 0.21.0) */
    char dpat[256] = "";
    const char *fpat = name, *sl = strrchr(name, '/');
    if (sl && sl - name < (int)sizeof dpat)
        snprintf(dpat, sizeof dpat, "%.*s", (int)(sl - name), name), fpat = sl + 1;
    for (int i = 0; i < nfl; i++) {
        const char *b = strrchr(fl[i].path, '/');
        if (b && b > fl[i].path && name_is(fpat, b + 1) && dpat[0]) {
            const char *db = b;
            while (db > fl[i].path && db[-1] != '/')
                db--;
            char dn[256];
            snprintf(dn, sizeof dn, "%.*s", (int)(b - db), db);
            if (!name_is(dpat, dn))
                continue;
        }
        if (b && b > fl[i].path && name_is(fpat, b + 1)) {
            *out = realloc(*out, (size_t)(n + 1) * sizeof **out);
            (*out)[n++] = strndup(fl[i].path, (size_t)(b - fl[i].path));
        }
    }
    return n;
}

/* the rule's file beside the found one: in its directory, or with "../" in that one's parent */
static int beside_ok(const char *parent, const char *beside)
{
    if (strncmp(beside, "../", 3))
        return src_has(parent, beside);
    char up[PATHLEN];
    snprintf(up, sizeof up, "%s", parent);
    char *s = strrchr(up, '/');
    if (!s)
        return 0;
    *s = 0;
    return src_has(up, beside + 3);
}

/* a file of that name (any case) in a directory on the card */
static int dst_has(const char *dir, const char *name)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    struct dirent *e;
    int r = 0;
    while (!r && (e = readdir(d)))
        r = !fnmatch(name, e->d_name, FNM_CASEFOLD);
    closedir(d);
    return r;
}

/* whether the directory path ends in the anchor's components (any case) */
static int ends_with_ci(const char *dir, const char *anchor)
{
    if (!*anchor)
        return 1;
    size_t n = strlen(dir), m = strlen(anchor);
    return n >= m && !strcasecmp(dir + n - m, anchor) && (n == m || dir[n - m - 1] == '/');
}

/* what a pak holds: progs.dat (Quake), pics/ or .wal textures (Quake II) */
static int pak_kind(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return PAK_ANY;
    unsigned char h[12];
    int kind = PAK_ANY;
    if (fread(h, 1, 12, f) == 12 && !memcmp(h, "PACK", 4)) {
        uint32_t ofs = h[4] | h[5] << 8 | h[6] << 16 | (uint32_t)h[7] << 24;
        uint32_t len = h[8] | h[9] << 8 | h[10] << 16 | (uint32_t)h[11] << 24;
        if (len > (8u << 20))
            len = 8u << 20;
        unsigned char *d = malloc(len);
        if (d && fseek(f, (long)ofs, SEEK_SET) == 0 && fread(d, 1, len, f) == len)
            for (uint32_t i = 0; i + 64 <= len && kind == PAK_ANY; i += 64) {
                char name[57];
                memcpy(name, d + i, 56);
                name[56] = 0;
                size_t n = strlen(name);
                if (!strcmp(name, "progs.dat"))
                    kind = PAK_Q1;
                else if (!strncmp(name, "pics/", 5) || (n > 4 && !strcmp(name + n - 4, ".wal")))
                    kind = PAK_Q2;
            }
        free(d);
    }
    fclose(f);
    return kind;
}

/* whether a pak's directory has a file of this name (any case) */
static int pak_holds(const char *path, const char *entry)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    unsigned char h[12];
    int has = 0;
    if (fread(h, 1, 12, f) == 12 && !memcmp(h, "PACK", 4)) {
        uint32_t ofs = h[4] | h[5] << 8 | h[6] << 16 | (uint32_t)h[7] << 24;
        uint32_t len = h[8] | h[9] << 8 | h[10] << 16 | (uint32_t)h[11] << 24;
        if (len > (8u << 20))
            len = 8u << 20;
        unsigned char *d = malloc(len);
        if (d && fseek(f, (long)ofs, SEEK_SET) == 0 && fread(d, 1, len, f) == len)
            for (uint32_t i = 0; i + 64 <= len && !has; i += 64) {
                char name[57];
                memcpy(name, d + i, 56);
                name[56] = 0;
                has = !strcasecmp(name, entry);
            }
        free(d);
    }
    fclose(f);
    return has;
}

/* below a folder "rerelease": the data of Quake's 2021 edition, which lies beside the original's
 * in a Steam or GOG installation under the same folder names (rerelease/id1 beside id1) */
static int in_rerelease(const char *path)
{
    return strcasestr(path, "/rerelease/") != NULL;
}

/* The files a disc image's sheet names: a .gdi's tracks (a line "N LBA TYPE SECTORSIZE NAME OFFSET", the name
 * in quotes where it has spaces) and a .cue's (FILE "NAME" BINARY). Up to MAX names into NAMES; 0 for a file
 * that is neither, or that cannot be read */
#define SHEET_MAX 100
static int sheet_names(const char *path, char names[][256], int max)
{
    const char *dot = strrchr(path, '.');
    int gdi = dot && !strcasecmp(dot, ".gdi"), cue = dot && !strcasecmp(dot, ".cue"), n = 0;
    FILE *f = gdi || cue ? fopen(path, "r") : NULL;
    if (!f)
        return 0;
    char line[1024];
    while (n < max && fgets(line, sizeof line, f)) {
        char *q = line + strspn(line, " \t\xef\xbb\xbf");     /* (a sheet saved with a byte order mark) */
        if (cue) {
            if (strncasecmp(q, "FILE", 4) || !strchr(" \t", q[4]))
                continue;
            q += 4;
        } else {
            int skipped = 0;                /* four numbers, then the name; the first line has one alone */
            for (; skipped < 4; skipped++) {
                q += strspn(q, " \t");
                size_t d = strspn(q, "0123456789");
                if (!d)
                    break;
                q += d;
            }
            if (skipped < 4)
                continue;
        }
        q += strspn(q, " \t");
        size_t len;
        if (*q == '"') {
            q++;
            len = strcspn(q, "\"\r\n");
        } else
            len = strcspn(q, " \t\r\n");
        /* a name alone: a sheet that names a path is not followed out of its folder */
        if (!len || len >= sizeof names[0] || memchr(q, '/', len) || memchr(q, '\\', len))
            continue;
        snprintf(names[n], sizeof names[0], "%.*s", (int)len, q);
        int seen = 0;
        for (int i = 0; i < n; i++)
            seen |= !strcasecmp(names[i], names[n]);
        n += !seen;
    }
    fclose(f);
    return n;
}
static int is_sheet(const char *name)
{
    const char *dot = name ? strrchr(name, '.') : NULL;
    return dot && (!strcasecmp(dot, ".gdi") || !strcasecmp(dot, ".cue"));
}

static void add(inst_plan *p, const found *f, const char *dst)
{
    const char *src = f->inst >= 0 ? f->inner : f->path;
    for (int i = 0; i < p->nfiles; i++)
        if (!strcmp(p->files[i].dst, dst))
            return;
    int ii = -1;
    if (f->inst >= 0) {
        for (ii = 0; ii < p->ninst && strcmp(p->inst[ii], setups[f->inst].path); ii++)
            ;
        if (ii == p->ninst) {
            if (p->ninst == INST_MAX)
                return;
            snprintf(p->inst[p->ninst++], sizeof p->inst[0], "%s", setups[f->inst].path);
        }
        p->unpack += f->size;
    }
    p->files = realloc(p->files, (size_t)(p->nfiles + 1) * sizeof *p->files);
    inst_file *o = &p->files[p->nfiles++];
    snprintf(o->src, sizeof o->src, "%s", src);
    snprintf(o->dst, sizeof o->dst, "%s", dst);
    o->size = f->size;
    o->inst = ii;
    o->keep = 0;
    p->total += f->size;
}

/* the game's files among the found ones (only = a setup file's: from it alone) into the plan; keep:
 * the plan's completeness (another game's) left as it is */
/* where a game's files go (install_dest): its data folder; without a function root/DIR */
static const char *(*dest_fn)(const char *dir);
void install_dest(const char *(*fn)(const char *dir)) { dest_fn = fn; }
static void game_path(char *out, size_t n, const char *root, const char *dir)
{
    if (dest_fn)
        snprintf(out, n, "%s", dest_fn(dir));
    else
        snprintf(out, n, "%s/%s", root, dir);
}

/* a file of exactly that name (any case) in a directory on the card: a name is no pattern here (a dump's name
 * may hold "[!]") */
static int dir_has_ci(const char *dir, const char *name)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    struct dirent *e;
    int r = 0;
    while (!r && (e = readdir(d)))
        r = !strcasecmp(name, e->d_name);
    closedir(d);
    return r;
}

/* A disc image's sheet brings the files it names (0.46.3). A rule takes a file by its name, and a sheet's
 * tracks are often named track01.bin, track02.raw, track03.bin: with the image's files put straight into the
 * install folder, the .gdi was taken by its name and its tracks were left behind, and the game then missed
 * track03.bin (a player's Crazy Taxi). A folder of the image's own was taken whole all along.
 * sheet: the sheet's file; from: the directory its tracks are looked for in, NULL for anywhere in the install
 * folder (a sheet that is in place already without them: the top of the install folder first, else a file that
 * is the only one of its name); ddir: where they go. Loose files alone. */
static void sheet_tracks(inst_plan *p, const char *sheet, const char *from, const char *inst, const char *ddir)
{
    static char names[SHEET_MAX][256];
    int n = sheet_names(sheet, names, SHEET_MAX);
    for (int t = 0; t < n; t++) {
        if (dir_has_ci(ddir, names[t]))
            continue;
        int take = -1, count = 0;
        for (int i = 0; i < nfl; i++) {
            const char *slash = strrchr(fl[i].path, '/');
            if (fl[i].inst >= 0 || !slash || strcasecmp(slash + 1, names[t]))
                continue;
            size_t dl = (size_t)(slash - fl[i].path);
            if (from) {
                if (strlen(from) == dl && !strncasecmp(fl[i].path, from, dl))
                    take = i, count = 1;
            } else if (strlen(inst) == dl && !strncasecmp(fl[i].path, inst, dl)) {
                take = i, count = 1;
                break;
            } else {
                if (!count)
                    take = i;
                count++;
            }
        }
        if (take < 0 || count != 1)
            continue;
        char dst[2300];
        snprintf(dst, sizeof dst, "%s/%s", ddir, strrchr(fl[take].path, '/') + 1);
        add(p, &fl[take], dst);
    }
}

static void scan_game(const char *root, const game_rules *g, const char *dir, inst_plan *p, const char *only,
                      int keep)
{
    char inst[PATHLEN], gdir[PATHLEN];
    snprintf(inst, sizeof inst, "%s/install", root);
    game_path(gdir, sizeof gdir, root, dir);
    int satisfied[g->n + 1];
    memset(satisfied, 0, sizeof satisfied);
    for (int k = 0; k < g->n; k++) {
        const rule *r = &g->r[k];
        char ddir[PATHLEN];
        snprintf(ddir, sizeof ddir, "%s%s%s", gdir, *r->dest ? "/" : "", r->dest);
        if (r->pattern && r->need && dst_has(ddir, r->pattern))
            satisfied[k] = 1;
        char **bases = NULL;
        int nb = 0;
        if (r->sub && !(nb = marker_dirs(r->beside, &bases)))
            continue;
        /* twice through the files: what lies below a folder "rerelease" last, so that of two
         * files for one place the original's is taken (add() keeps the first) */
        for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < nfl; i++) {
            if (only && (fl[i].inst < 0 || strcmp(setups[fl[i].inst].path, only)))
                continue;
            if (in_rerelease(fl[i].path) != pass)
                continue;
            char parent[PATHLEN], dst[2300];
            snprintf(parent, sizeof parent, "%s", fl[i].path);
            char *slash = strrchr(parent, '/');
            *slash = 0;
            const char *name = slash + 1;
            if (r->sub) {
                /* a tree: the nearest directory above holding the marker is the base */
                char base[PATHLEN];
                snprintf(base, sizeof base, "%s", parent);
                int ok = 0;
                while (!ok && strlen(base) > strlen(inst)) {
                    for (int j = 0; j < nb && !ok; j++)
                        ok = !strcasecmp(base, bases[j]);
                    if (!ok)
                        *strrchr(base, '/') = 0;
                }
                if (!ok)
                    continue;
                const char *rel = fl[i].path + strlen(base) + 1;
                size_t sl = strlen(r->sub);
                if (sl) {
                    if (strncasecmp(rel, r->sub, sl) || rel[sl] != '/')
                        continue;
                    rel += sl + 1;
                }
                snprintf(dst, sizeof dst, "%s/%s", ddir, rel);
            } else {
                if (fnmatch(r->pattern, name, FNM_CASEFOLD))
                    continue;
                int placed = ends_with_ci(parent, r->anchor) && (!r->beside || beside_ok(parent, r->beside)) &&
                             (r->pak == PAK_ANY ||
                              (fl[i].inst >= 0 ? setups[fl[i].inst].kind : pak_kind(fl[i].path)) == r->pak);
                if (r->sizes) {         /* a file of the name and another size is not the rule's at all */
                    const long long *z = r->sizes;
                    while (*z && *z != fl[i].size)
                        z++;
                    if (!*z)
                        continue;
                }
                if (r == PW64 && (fl[i].inst >= 0 || !pw64_cart(fl[i].path)))
                    continue;
                if (r == DONUTDODO && (fl[i].inst >= 0 || !sha256_is(fl[i].path, DONUTDODO_SHA256)))
                    continue;
                if (r == CASHCOWDX &&
                    (fl[i].inst >= 0 || !sha256_is(fl[i].path, fl[i].size == CASHCOWDX_STEAM_SIZE ? CASHCOWDX_STEAM_SHA256
                                                                                                 : CASHCOWDX_SHA256)))
                    continue;
                if (r == PVZ && (fl[i].inst >= 0 || !pvz_pak(fl[i].path)))
                    continue;
                if (r == &CURSEDCASTILLA[0] && (fl[i].inst >= 0 || !cursed_win(fl[i].path)))
                    continue;
                if ((r == &LUMINES[0] || r == &LUMINES[1]) && (fl[i].inst >= 0 || !psp_disc(fl[i].path, "ULUS-10002")))
                    continue;
                if ((r == &LUMINES2[0] || r == &LUMINES2[1]) && (fl[i].inst >= 0 || !psp_disc(fl[i].path, "ULUS-10183")))
                    continue;
                if ((r == &POWERSTONE2[0] || r == &POWERSTONE2[1]) && (fl[i].inst >= 0 || !ps2_disc(fl[i].path)))
                    continue;
                /* or by what it holds, wherever it lies */
                if (!placed && !(r->holds && fl[i].inst < 0 && pak_holds(fl[i].path, r->holds)))
                    continue;
                char nm[256];
                snprintf(nm, sizeof nm, "%s", name);
                if (r->as)
                    snprintf(nm, sizeof nm, "%s", r->as);
                else if (r->lower)
                    for (char *c = nm; *c; c++)
                        *c = (char)(r->lower == 2 ? toupper((unsigned char)*c) : tolower((unsigned char)*c));
                snprintf(dst, sizeof dst, "%s/%s%s", ddir, r->prefix ? r->prefix : "", nm);
            }
            satisfied[k] = 1;
            if (!r->sub && fl[i].inst < 0 && is_sheet(name))
                sheet_tracks(p, fl[i].path, parent, inst, ddir);    /* the files it names, from beside it */
            if (access(dst, F_OK) == 0)
                continue;
            int had = p->nfiles;
            add(p, &fl[i], dst);
            if (r->shared && p->nfiles > had && fl[i].inst < 0)
                p->files[had].keep = 1;
            if (pass && p->nfiles > had)
                p->rerelease = 1;
        }
        /* a sheet of the rule's that is in place already, without files it names (taken before 0.46.3, which
         * left them in the install folder): those files from there */
        if (!r->sub && !only && is_sheet(r->pattern)) {
            DIR *d = opendir(ddir);
            struct dirent *e;
            while (d && (e = readdir(d)))
                if (!fnmatch(r->pattern, e->d_name, FNM_CASEFOLD)) {
                    char sheet[PATHLEN + 300];
                    snprintf(sheet, sizeof sheet, "%s/%s", ddir, e->d_name);
                    sheet_tracks(p, sheet, NULL, inst, ddir);
                }
            if (d)
                closedir(d);
        }
        for (int j = 0; j < nb; j++)
            free(bases[j]);
        free(bases);
    }
    if (keep)
        return;
    p->complete = 1;
    int needs = 0, any = 0;
    for (int k = 0; k < g->n; k++) {
        needs += g->r[k].need;
        any |= satisfied[k];
        if (g->r[k].need && !satisfied[k]) {
            p->complete = 0;
            if (strlen(p->missing) + strlen(g->r[k].pattern) + 3 < sizeof p->missing)
                snprintf(p->missing + strlen(p->missing), sizeof p->missing - strlen(p->missing), "%s%s",
                         *p->missing ? ", " : "", g->r[k].pattern);
        }
    }
    /* a game whose files are each enough alone (gibletto's ports: the arcade's or the disc's) is complete
     * with one of them, in the install folder or in place already; with none it is not (Pinedra
     * Collection said "All files are already in place." on a card without any, and the game did not
     * start) */
    for (int k = 0; !needs && !any && k < g->n; k++) {
        const rule *r = &g->r[k];
        char ddir[PATHLEN];
        snprintf(ddir, sizeof ddir, "%s%s%s", gdir, *r->dest ? "/" : "", r->dest);
        any = r->pattern && dst_has(ddir, r == PW64 ? r->as : r->pattern);
    }
    if (!needs && !any)
        p->complete = 0;
}

/* A game's CD music: GOG's CD image (a cue sheet and its BINARY file) cut by cdrip (cdrip.c) into
 * the game's music folder as trackNN.ogg, which its run.sh plays, while that folder has none. The
 * image goes into the staging folder with the game's files (unpacked from the setup file, or moved
 * out of the install folder), its music is cut after them, and it goes with the staging folder.
 * Quake (GOG's Quake: The Offering): game.gog with game.cue, tracks 2 to 11 (Trent Reznor's), the
 * mission packs' gamea.gog (Scourge of Armagon) and gamed.gog (Dissolution of Eternity), each into
 * its game's music folder, where QuakeSpasm plays trackNN.ogg.
 *
 * A CD image that holds the game's files (folders: Tomb Raider's GAME.GOG, DATA and FMV on its
 * data track) is staged the same way; its folders' files are read out of it into the game's
 * directory (cd_files), while the game lacks `have`, and a plan with it is complete. */
static const struct {
    const char *game, *cue, *bin, *dir, *way, *folders, *have;
} CDS[] = {
    { "openlara", "game.dat", "game.gog", "", NULL, "DATA,FMV", "DATA/LEVEL1.PHD" },
    { "quake", "game.cue", "game.gog", "id1/music",
      "The music is the CD audio in GOG's CD image: put GOG's setup file into the install folder again, or game.gog "
      "and game.cue from the game's folder on a PC. Pinedra Collection rips the tracks to Ogg once (a few minutes).", NULL, NULL },
    { "armagon", "gamea.cue", "gamea.gog", "hipnotic/music",
      "The music is the CD audio in GOG's CD image: put GOG's setup file into the install folder again, or gamea.gog "
      "and gamea.cue from the game's folder on a PC. Pinedra Collection rips the tracks to Ogg once (a few minutes).", NULL, NULL },
    { "dissolution", "gamed.cue", "gamed.gog", "rogue/music",
      "The music is the CD audio in GOG's CD image: put GOG's setup file into the install folder again, or gamed.gog "
      "and gamed.cue from the game's folder on a PC. Pinedra Collection rips the tracks to Ogg once (a few minutes).", NULL, NULL },
#ifdef PND_OVERLAY
#include "overlay/install_cds.inc"
#endif
};

static void scan_cd(const char *root, const game_rules *g, const char *dir, inst_plan *p)
{
    for (size_t c = 0; c < sizeof CDS / sizeof CDS[0]; c++) {
        if (strcmp(CDS[c].game, g->game) || p->ncd == INST_CDS)
            continue;
        char mus[PATHLEN];
        char gd[PATHLEN];
        game_path(gd, sizeof gd, root, dir);
        snprintf(mus, sizeof mus, "%s%s%s", gd, *CDS[c].dir ? "/" : "", CDS[c].dir);
        if (CDS[c].folders) {
            char have[PATHLEN + 64];
            snprintf(have, sizeof have, "%s/%s", mus, CDS[c].have);
            if (!access(have, F_OK))
                return;                 /* taken out already (or installed from the folders) */
        } else if (dst_has(mus, "track[0-9][0-9].ogg"))
            return;                     /* cut already */
        for (int i = 0; i < nfl; i++) {
            const char *name = strrchr(fl[i].path, '/') + 1;
            if (strcasecmp(name, CDS[c].cue))
                continue;
            size_t pl = (size_t)(name - fl[i].path);
            int b = -1;
            for (int j = 0; j < nfl && b < 0; j++)
                if (!strncmp(fl[j].path, fl[i].path, pl) && !strchr(fl[j].path + pl, '/') &&
                    !strcasecmp(fl[j].path + pl, CDS[c].bin))
                    b = j;
            if (b < 0)
                continue;
            char dst[PATHLEN + 300];
            snprintf(dst, sizeof dst, "%s/install/.unpack/cd/%s", root, strrchr(fl[b].path, '/') + 1);
            add(p, &fl[b], dst);
            snprintf(dst, sizeof dst, "%s/install/.unpack/cd/%s", root, name);
            add(p, &fl[i], dst);
            snprintf(p->cd[p->ncd], sizeof p->cd[0], "%s", dst);
            snprintf(p->cdmusic[p->ncd], sizeof p->cdmusic[0], "%s", mus);
            p->cdfolders[p->ncd] = CDS[c].folders;
            if (CDS[c].folders)
                p->complete = 1, p->missing[0] = 0;
            p->cdrip[p->ncd++] = fl[b].size;
            p->rip += fl[b].size;
            p->total += fl[b].size;
            return;
        }
    }
}

const char *install_music_way(const char *game_id)
{
    for (size_t c = 0; c < sizeof CDS / sizeof CDS[0]; c++)
        if (!strcmp(CDS[c].game, game_id))
            return CDS[c].way;
    return NULL;
}

static int rm_tree(const char *p, const struct stat *st, int flag, struct FTW *f);

static void collect_all(const char *root)
{
    char inst[PATHLEN];
    snprintf(inst, sizeof inst, "%s/install", root);
    mkdir(inst, 0755);
    if (atomic_load(&iprog.state) != 1) {
        /* what an interrupted unpack left */
        char stage[PATHLEN];
        snprintf(stage, sizeof stage, "%s/.unpack", inst);
        nftw(stage, rm_tree, 16, FTW_DEPTH | FTW_PHYS);
    }
    nfl = 0;
    for (int i = 0; i < nvl; i++)
        free(vl[i].path);
    nvl = 0;
    nftw(inst, collect, 16, FTW_PHYS);
    collect_setups();
}

static int chdman_path(char *tool, size_t cap)
{
    snprintf(tool, cap, "%s/chdman", tools);
    if (access(tool, X_OK))
        snprintf(tool, cap, "/media/fat/Scripts/.config/disctools/bin/chdman");
    return !access(tool, X_OK);
}

/* Classify a likely CD CHD without unpacking the game or touching the staged source. */
static int tr1_chd_probe(const char *path, const struct stat *st)
{
    static struct {
        char path[PATHLEN];
        struct timespec changed, modified;
        off_t size;
        int matched;
    } cache[16];
    static unsigned next;
    char tool[PATHLEN];
    if (!chdman_path(tool, sizeof tool))
        return 0;
    for (size_t i = 0; i < sizeof cache / sizeof cache[0]; i++)
        if (cache[i].size == st->st_size && !strcmp(cache[i].path, path) &&
            cache[i].modified.tv_sec == st->st_mtim.tv_sec && cache[i].modified.tv_nsec == st->st_mtim.tv_nsec &&
            cache[i].changed.tv_sec == st->st_ctim.tv_sec && cache[i].changed.tv_nsec == st->st_ctim.tv_nsec)
            return cache[i].matched;

    unsigned char header[64];
    FILE *in = fopen(path, "rb");
    if (!in)
        return 0;
    int valid = fread(header, 1, sizeof header, in) == sizeof header &&
                !memcmp(header, "MComprHD", 8) && !header[12] && !header[13] && !header[14];
    fclose(in);
    if (!valid || header[15] < 3 || header[15] > 5)
        return 0;
    int modern = header[15] == 5;
    if (modern && memcmp(header + 60, "\x00\x00\x09\x90", 4)) /* CD units are 2448 bytes */
        return 0;
    uint64_t length = 0;
    int offset = modern ? 32 : 28;
    for (int i = 0; i < 8; i++)
        length = (length << 8) | header[offset + i];
    if (length < 17 * 2448 || length % 2448)
        return 0;
    const uint64_t limit = 1024 * 2448;
    char bytes[32];
    snprintf(bytes, sizeof bytes, "%llu", (unsigned long long)(length < limit ? length : limit));
    char tmp[] = "/tmp/pnd-tr1-disc-XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0)
        return 0;
    close(fd);
    char *argv[] = { tool, "extractraw", "-i", (char *)path, "-o", tmp, "-f", "-ib", bytes, NULL };
    posix_spawn_file_actions_t fa;
    int result = posix_spawn_file_actions_init(&fa);
    pid_t pid;
    if (!result) {
        result = posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
        if (!result)
            result = posix_spawn_file_actions_adddup2(&fa, 1, 2);
        if (!result)
            result = posix_spawn(&pid, tool, &fa, NULL, argv, environ);
        posix_spawn_file_actions_destroy(&fa);
    }
    int status = 0, checked = 0, matched = 0;
    if (!result) {
        pid_t got = 0;
        for (int i = 0; i < 480 && got == 0; i++) {
            got = waitpid(pid, &status, WNOHANG);
            if (got < 0 && errno == EINTR)
                got = 0;
            if (!got)
                usleep(25000);
        }
        if (!got) {
            kill(pid, SIGKILL);
            while (waitpid(pid, NULL, 0) < 0 && errno == EINTR)
                ;
        }
        checked = got == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
        if (checked)
            matched = tr1psx_is_raw_probe(tmp);
    }
    unlink(tmp);
    if (checked) {
        unsigned n = next++ % (sizeof cache / sizeof cache[0]);
        snprintf(cache[n].path, sizeof cache[n].path, "%s", path);
        cache[n].changed = st->st_ctim;
        cache[n].modified = st->st_mtim;
        cache[n].size = st->st_size;
        cache[n].matched = matched;
    }
    return matched;
}

static void scan_tr1psx_dir(const char *folder, inst_plan *p)
{
    char path[PATHLEN];
    DIR *d = opendir(folder);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d))) {
        const char *ext = strrchr(e->d_name, '.');
        if (!ext)
            continue;
        int chd = !strcasecmp(ext, ".chd");
        if (!chd && strcasecmp(ext, ".cue"))
            continue;
        struct stat st;
        int n = snprintf(path, sizeof path, "%s/%s", folder, e->d_name);
        if (n < 0 || (size_t)n >= sizeof path || lstat(path, &st) || !S_ISREG(st.st_mode))
            continue;
        if (!(chd ? tr1_chd_probe(path, &st) : st.st_size <= 128 * 1024 && tr1psx_is_cue(path)))
            continue;
        if (*p->ps1_image) {
            p->ps1_multiple = 1;
            break;
        }
        snprintf(p->ps1_image, sizeof p->ps1_image, "%s", path);
        /* The USA disc's WAVs and raw videos, plus the temporary BIN for CHD. */
        p->unpack += (chd ? 1450ll : 700ll) << 20;
    }
    closedir(d);
}

static void scan_tr1psx(const char *root, inst_plan *p)
{
    char folder[PATHLEN];
    snprintf(folder, sizeof folder, "%s/install", root);
    scan_tr1psx_dir(folder, p);
    if (!p->ps1_multiple) {
        snprintf(folder, sizeof folder, "%s/install/openlara-ps1", root);
        scan_tr1psx_dir(folder, p);
    }
}

/* The languages the plan's files from setup files come in: for each such file the other languages its
 * setup file holds it in (the variants of its path) and the one the listing was made for, which is the
 * plain path's, in the order of their names. None without a file that has a variant. */
static void plan_languages(inst_plan *p)
{
    p->nlang = 0;
    snprintf(p->language, sizeof p->language, "%s", gog_lang);
    for (int v = 0; v < nvl; v++) {
        int hit = 0;
        for (int i = 0; i < p->nfiles && !hit; i++)
            hit = p->files[i].inst >= 0 && !strcmp(p->inst[p->files[i].inst], setups[vl[v].inst].path)
                  && !strcmp(p->files[i].src, vl[v].path);
        if (!hit)
            continue;
        if (!p->nlang)
            snprintf(p->lang[p->nlang++], sizeof p->lang[0], "%s", gog_lang);
        int have = 0;
        for (int j = 0; j < p->nlang; j++)
            have |= !strcmp(p->lang[j], vl[v].lang);
        if (!have && p->nlang < INST_LANGS)
            snprintf(p->lang[p->nlang++], sizeof p->lang[0], "%s", vl[v].lang);
    }
    /* by their names: the same order whichever is taken, for a choice that steps through them */
    qsort(p->lang, (size_t)p->nlang, sizeof p->lang[0], (int (*)(const void *, const void *))strcmp);
}

/* A language a setup file has a file of the game's in, while it has none in the language asked for:
 * every one of the path's files is another language's (no plain path beside the variants). NULL when
 * the language asked for is there wherever there is a choice. */
static const char *other_language(const game_rules *g)
{
    for (int v = 0; v < nvl; v++) {
        const char *name = strrchr(vl[v].path, '/');
        name = name ? name + 1 : vl[v].path;
        int wanted = 0;
        for (int k = 0; k < g->n && !wanted; k++)
            wanted = !g->r[k].sub && g->r[k].pattern && !fnmatch(g->r[k].pattern, name, FNM_CASEFOLD);
        if (!wanted)
            continue;
        int plain = 0;
        for (int i = 0; i < nfl && !plain; i++)
            plain = fl[i].inst == vl[v].inst && fl[i].inner && !strcmp(fl[i].inner, vl[v].path);
        if (!plain)
            return vl[v].lang;
    }
    return NULL;
}

void install_scan(const char *root, const char *game_id, const char *dir, inst_plan *p)
{
    memset(p, 0, sizeof *p);
    const game_rules *g = find(game_id);
    collect_all(root);
    const char *other = g ? other_language(g) : NULL;
    if (other) {
        /* the setup file lacks the language asked for: the first it has, and its listing anew */
        char lang[sizeof gog_lang];
        snprintf(lang, sizeof lang, "%s", other);
        install_language(lang);
        collect_free();
        collect_all(root);
    }
    for (int k = 0; k < nsetups; k++)
        if (!setups[k].ok && !access(setups[k].path, F_OK))
            p->unreadable++;
    if (g) {
        scan_game(root, g, dir, p, NULL, 0);
        scan_cd(root, g, dir, p);
        if (!strcmp(game_id, "openlara")) {
            game_path(p->openlara_dest, sizeof p->openlara_dest, root, dir);
            scan_tr1psx(root, p);
        }
        plan_languages(p);
    }
    collect_free();
}

void install_add(const char *root, const char *game_id, const char *dir, const char *name, inst_plan *p,
                 int whole)
{
    const game_rules *g = find(game_id);
    if (!g || (!p->ninst && !whole))
        return;
    collect_all(root);
    int before = p->nfiles;
    for (int k = 0; k < p->ninst; k++)
        scan_game(root, g, dir, p, p->inst[k], 1);
    if (whole) {
        /* its files from anywhere in the install folder, when they make it whole */
        inst_plan q;
        memset(&q, 0, sizeof q);
        scan_game(root, g, dir, &q, NULL, 0);
        if (q.complete && q.nfiles)
            scan_game(root, g, dir, p, NULL, 1);
        install_free(&q);
    }
    if (p->nfiles > before) {
        scan_cd(root, g, dir, p);       /* a pack's own CD image (Quake's in GOG's setup file) */
        if (strlen(p->also) + strlen(name) + 3 < sizeof p->also)
            snprintf(p->also + strlen(p->also), sizeof p->also - strlen(p->also), "%s%s", *p->also ? ", " : "", name);
    }
    collect_free();
}

void install_free(inst_plan *p)
{
    free(p->files);
    memset(p, 0, sizeof *p);
}

/* ---- unpacking and moving ------------------------------------------------------------------ */

static double mono(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void mkdirs(const char *path)
{
    char p[PATHLEN];
    snprintf(p, sizeof p, "%s", path);
    for (char *s = p + 1; *s; s++)
        if (*s == '/') {
            *s = 0;
            mkdir(p, 0755);
            *s = '/';
        }
}

/* SRC to DST; counted: its bytes into the progress (a loose file of the install folder: a file a setup
 * file unpacked was counted by the unpacking already, and counted again it took the progress past the
 * total, "91 of 64 MB" for Doom from GOG's setup file into a data folder on a USB drive) */
static int copy(const char *src, const char *dst, int counted)
{
    FILE *in = fopen(src, "rb"), *out = in ? fopen(dst, "wb") : NULL;
    if (!out) {
        if (in)
            fclose(in);
        return 0;
    }
    static char buf[1 << 20];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
        if (counted)
            atomic_fetch_add(&iprog.done, (long long)n);
    }
    fclose(in);
    ok = fclose(out) == 0 && ok;
    if (!ok)
        unlink(dst);
    return ok;
}

static int rm_tree(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)st, (void)f;
    if (flag == FTW_DP)
        rmdir(p);
    else
        unlink(p);
    return 0;
}

static int rm_empty(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)st;
    if (flag == FTW_DP && f->level > 0)
        rmdir(p);       /* fails, harmlessly, on a directory that is not empty */
    return 0;
}

/* a path below dir, each component looked up in any case (innoextract writes a directory in the
 * case of the first file it unpacks into it) */
static int resolve_ci(const char *dir, const char *rel, char *out, size_t n)
{
    char cur[PATHLEN], part[256];
    snprintf(cur, sizeof cur, "%s", dir);
    while (*rel) {
        size_t l = strcspn(rel, "/");
        if (l >= sizeof part)
            return 0;
        memcpy(part, rel, l);
        part[l] = 0;
        rel += l + (rel[l] == '/');
        DIR *d = opendir(cur);
        if (!d)
            return 0;
        struct dirent *e;
        int ok = 0;
        while ((e = readdir(d)))
            if (!strcasecmp(e->d_name, part)) {
                strncat(cur, "/", sizeof cur - strlen(cur) - 1);
                strncat(cur, e->d_name, sizeof cur - strlen(cur) - 1);
                ok = 1;
                break;
            }
        closedir(d);
        if (!ok)
            return 0;
    }
    snprintf(out, n, "%s", cur);
    return 1;
}

/* Demos Config downloads onto the MiSTer when the player asks for one. Their terms allow a copy for
 * one's own non-commercial use but not bundling with another product, so no package holds them. The
 * archive is checked by its SHA-256, which matters more than the connection's certificate: the
 * MiSTer's curl has no certificates of its own, Downloader's are used when they are there, else
 * none. Sources and sums as game-data-packager's. */
typedef struct {
    const char *game, *url, *host, *sha256, *dir;   /* dir: the archive's folder its files lie in */
    long long size;
    struct {
        const char *name, *as;                      /* as: the name in the game's directory */
        long long size;
    } files[6];
    const char *lha;    /* the download a zip with this LHA archive in it (lha unpacks it), else a .tar.gz */
    long long skip;     /* a .tar.gz after this many bytes (an installer's shell script before it) */
    const char *zip;    /* the download a zip with this zip in it (the files are in the inner one) */
    const char *zip2;   /* the inner zip comes in two files: this one is put behind `zip` */
    long long tree;     /* the download (a zip, a .tar.gz, or a file alone: `as`) is its folder `dir` whole, in
                         * its own layout: its files' bytes in all, extra[]'s too (files[] empty; the job
                         * lists them once they are unpacked) */
    int full;           /* the full game (freeware), not a demo: Get the game */
    const char *part;   /* a .tar.gz's tree: only this path of it (below `dir`, kept), else `dir` whole */
    struct {
        const char *url, *sha256, *as;              /* as: its place below the tree's folder */
        long long size;
    } extra[8];         /* files downloaded one by one beside a tree's (GLExcess's soundtrack) */
    const char *as;     /* a tree's download no archive but a file alone: its place below the tree's folder, as
                         * extra[]'s (Voodoo Lights's textures, loose files with no archive that holds them) */
} demo_src;

static const demo_src DEMOS[] = {
    /* id's shareware Quake 1.06 (the first episode) from the GWDG's mirror of id's FTP: quake106.zip
     * holds resource.1, an LHA archive (a DOS self-extractor), with id1/pak0.pak, the full game's
     * pak0.pak too; slicnse.txt holds the terms (which ask that it go along), licinfo.txt the rest */
    { "quake", "https://ftp.gwdg.de/pub/misc/ftp.idsoftware.com/idstuff/quake/quake106.zip", "ftp.gwdg.de",
      "ec6c9d34b1ae0252ac0066045b6611a7919c2a0d78a3a66d9387a8f597553239", "", 9094045,
      { { "id1/pak0.pak", NULL, 18689235 }, { "slicnse.txt", "id1/slicnse.txt", 10036 },
        { "licinfo.txt", "id1/licinfo.txt", 9311 }, { NULL, NULL, 0 } }, "resource.1", 0, NULL, NULL, 0, 0, NULL,
      { { NULL, NULL, NULL, 0 } }, NULL },
    /* id's Quake III Arena demo 1.11 for Linux from the same mirror: a shell installer, a .tar.gz after
     * its 5,468 bytes, with demoq3/pak0.pk3 (the port runs its own game code, not the demo's 1999
     * QVMs) and the demo's EULA, which goes along */
    { "q3", "https://ftp.gwdg.de/pub/misc/ftp.idsoftware.com/idstuff/quake3/linux/linuxq3ademo-1.11-6.x86.gz.sh",
      "ftp.gwdg.de", "64dee3f69b6e792d1da4fe0ac98fedc7eb1e37ea1027fb609a9fadd06150a4ec", "", 49289300,
      { { "demoq3/pak0.pk3", NULL, 46853694 }, { "Help/Q3A_EULA.txt", "demoq3/Q3A_EULA.txt", 9958 },
        { NULL, NULL, 0 } }, NULL, 5468, NULL, NULL, 0, 0, NULL,
      { { NULL, NULL, NULL, 0 } }, NULL },
    /* 3D Realms' shareware Duke Nukem 3D 1.3D (the first episode) from the Internet Archive:
     * 3dduke13.zip holds DN3DSW13.SHR, a zip, with DUKE3D.GRP (the full game's file has the same
     * name: the shareware's goes into shareware/, run.sh plays it when the game's directory has
     * none) and LICENSE.TXT, the terms, which go along */
    { "duke3d", "https://archive.org/download/3dduke13/3dduke13.zip", "archive.org",
      "c67efd179022bc6d9bde54f404c707cbcbdc15423c20be72e277bc2bdddf3d0e", "", 5924374,
      { { "DUKE3D.GRP", "shareware/DUKE3D.GRP", 11035779 }, { "DUKE.RTS", "shareware/DUKE.RTS", 188954 },
        { "LICENSE.TXT", "shareware/LICENSE.TXT", 9108 }, { NULL, NULL, 0 } }, NULL, 0, "DN3DSW13.SHR", NULL, 0, 0, NULL,
      { { NULL, NULL, NULL, 0 } }, NULL },
    /* id's shareware Doom 1.9 (the first episode) from the mirror Quake's comes from: doom19s.zip
     * holds the installer's two files, DOOMS_19.1 and DOOMS_19.2, which put one behind the other are
     * a zip that unpacks itself (a DOS program in front; the MiSTer's unzip reads it as it is), with
     * DOOM1.WAD, and README.TXT and ORDER.FRM, the shareware's terms and order form, which go along */
    { "doom", "https://ftp.gwdg.de/pub/misc/ftp.idsoftware.com/idstuff/doom/doom19s.zip", "ftp.gwdg.de",
      "cacf0142b31ca1af00796b4a0339e07992ac5f21bc3f81e7532fe1b5e1b486e6", "", 2450688,
      { { "DOOM1.WAD", "shareware/doom1.wad", 4196020 }, { "README.TXT", "shareware/README.TXT", 21631 },
        { "ORDER.FRM", "shareware/ORDER.FRM", 4617 }, { NULL, NULL, 0 } }, NULL, 0, "DOOMS_19.1", "DOOMS_19.2", 0, 0, NULL,
      { { NULL, NULL, NULL, 0 } }, NULL },
    /* Raven's shareware Heretic 1.2 (the first episode) from the same mirror: htic_v12.zip holds the
     * installer's two files, which put one behind the other are a zip as Doom's, with HERETIC1.WAD,
     * and LICENSE.DOC and VENDOR.DOC, the shareware's terms, which go along */
    { "heretic", "https://ftp.gwdg.de/pub/misc/ftp.idsoftware.com/idstuff/heretic/htic_v12.zip", "ftp.gwdg.de",
      "5ffbb47e4a5750fef144c312973ee5782266b4a63474b77478103b6c1aaed39d", "", 2898794,
      { { "HERETIC1.WAD", "heretic/shareware/heretic1.wad", 5120920 },
        { "LICENSE.DOC", "heretic/shareware/LICENSE.DOC", 7685 }, { "VENDOR.DOC", "heretic/shareware/VENDOR.DOC", 556 },
        { NULL, NULL, 0 } }, NULL, 0, "HTIC_V12.1", "HTIC_V12.2", 0, 0, NULL,
      { { NULL, NULL, NULL, 0 } }, NULL },
    /* Studio Pixel's Cave Story (2004), freeware, in Aeon Genesis' English translation, from the Cave
     * Story Tribute Site: the archive NXEngine-evo's own install takes (its flatpak's source,
     * sarcasticat.com, served the same bytes at about 4 KB a second; cavestory.org in a second). Its
     * folder CaveStory whole, 442 files: the program Doukutsu.exe (run.sh takes the music, the sounds
     * and the stages out of it at the first start), data/, the manual, Readme.txt */
    { "cavestory", "https://www.cavestory.org/downloads/cavestoryen.zip", "cavestory.org",
      "aa87fa30bee9b4980640c7e104791354e0f1f6411ee0d45a70af70046aa0685f", "CaveStory", 1136575,
      { { NULL, NULL, 0 } }, NULL, 0, NULL, NULL, 4517009, 1, NULL,
      { { NULL, NULL, NULL, 0 } }, NULL },
    /* Locomalito's Maldita Castilla (2012), freeware under CC BY-NC-ND 4.0, from its MiSTer release on GitHub
     * (maldita.castilla-mister v0.4.2): of the release's zip only the game's own files, as they are, and the
     * licence and the author's readme, which go along. The runner reads game.droid from its save folder, the
     * data folder (ports/maldita/run.sh) */
    { "maldita", "https://github.com/gmcnaught/maldita.castilla-mister/releases/download/v0.4.2/MalditaCastilla-MiSTer-v0.4.2.zip",
      "github.com", "a1f4eb5c9d7700af964bc0f2fc711707224b2eaf2280321f0a1e6b63ef4a40a0", "games/gmloader", 64445081,
      { { "mygame.apk", NULL, 2219310 }, { "saves/game.droid", "game.droid", 49439338 },
        { "LICENSE.malditacastilla.txt", NULL, 19126 }, { "maldita-castilla-readme.txt", NULL, 743 }, { NULL, NULL, 0 } },
      NULL, 0, NULL, NULL, 0, 1, NULL, { { NULL, NULL, NULL, 0 } }, NULL },
    /* GLExcess (Paolo Martella's demo of 2001; 0.25.0): its textures from the source release on its own
     * site (GPL 2: the folder data/ of glexcess.tar.gz, the build's same file), and its original
     * soundtrack, the seven full tracks of the site's music page (his own music, which no package
     * holds), into music/, where the port plays them */
    { "glexcess", "https://www.glexcess.com/files/glexcess.tar.gz", "glexcess.com",
      "4110e721ca394aa28bc09fe398153bc6a42167d1089d7e910131299bd2da05fa", "glexcess", 10073724,
      { { NULL, NULL, 0 } }, NULL, 0, NULL, NULL, 34757874 + 15271860, 1, "glexcess/data",
      { { "https://www.glexcess.com/songs/intro.mp3",
          "1fdd7500d5728284214c776c8302c11545122a6d29ed62e20aff8b79cc88cec1", "music/intro.mp3", 3475204 },
        { "https://www.glexcess.com/songs/ingame.mp3",
          "539b730daccb89e87bf9cae3f2a68a75545534e9e39aee0d90cb2aff3cbbf129", "music/ingame.mp3", 2732480 },
        { "https://www.glexcess.com/songs/trpintsp.mp3",
          "f6b2fd96da48702c3d5847fc3fa8f6580346571f5211d778c0b73f58e7a4b490", "music/trpintsp.mp3", 2134721 },
        { "https://www.glexcess.com/songs/fall.mp3",
          "a0765aa3c044cdbae892156fcd67ce9019beabf5285df0c4f16a1a1d59f58689", "music/fall.mp3", 1050468 },
        { "https://www.glexcess.com/songs/lasersho.mp3",
          "f41979400014ecc05c86dbfb6876e85c573904eaa88bf7e1d323c6b23c31bbd0", "music/lasersho.mp3", 990009 },
        { "https://www.glexcess.com/songs/endcred.mp3",
          "a2115c834f492a5c2860015ce290d6ebadad99165f922bb3c695ad32c1690c03", "music/endcred.mp3", 4098016 },
        { "https://www.glexcess.com/songs/outro.mp3",
          "80719b26138588e35798f30267b2d0b462871ec33c905192b00ee47bef991d01", "music/outro.mp3", 790962 },
        { NULL, NULL, NULL, 0 } }, NULL },
    /* Fetch the upstream Linux release. Only the game's data tree goes on the card. */
    { "abuse", "https://github.com/metinc/abuse/releases/download/v1.0.9/Abuse-1.0.9-Linux.tar.gz", "github.com",
      "0dbd72d8bbc2dff61e6cd28ee5bad12646fb9edf5958b388e0c27a6add18982b", "Abuse-1.0.9-Linux/share/abuse", 67271819,
      { { NULL, NULL, 0 } }, NULL, 0, NULL, NULL, 88468626, 1, NULL,
      { { NULL, NULL, NULL, 0 } }, NULL },
    /* Eclipse Software's Tyrian 2.1 (1995, freeware since 2004), from the host OpenTyrian's own
     * instructions name (camanis.net). Its folder tyrian21 whole, 106 files: the levels, pictures,
     * music and sounds the engine plays, the DOS programs, the manual and license.doc */
    { "tyrian", "https://camanis.net/tyrian/tyrian21.zip", "camanis.net",
      "7790d09a2a3addcd33c66ef063d5900eb81cc9c342f4807eb8356364dd1d9277", "tyrian21", 4754048,
      { { NULL, NULL, 0 } }, NULL, 0, NULL, NULL, 11483700, 1, NULL,
      { { NULL, NULL, NULL, 0 } }, NULL },
    /* Voodoo Lights (Sergio Duarte's 3dfx screensaver of 1997 its five textures, the original's .3df files, which the program reads as
     * they are, from the screensaver's folder on the CD "The Best of Down Under Games" (1997) as
     * discmaster.textfiles.com serves its files, one by one (no archive holds them): the first as the
     * download, the other four beside it, into textures/. flare2.3df and glow.3df are the same bytes */
    { "voodoo-lights", "https://discmaster.textfiles.com/file/11081/The%20Best%20of%20Down%20Under%20Games.iso/"
      "3dfx%20Screen%20Savers/VoodooLights/Textures/flare1.3df", "discmaster.textfiles.com",
      "06478a3e71dcd7ee456601abc03a89b88b639366670bb652ea49157737c15747", "VoodooLights", 174813,
      { { NULL, NULL, 0 } }, NULL, 0, NULL, NULL, 4 * 174813 + 87428, 1, NULL,
      { { "https://discmaster.textfiles.com/file/11081/The%20Best%20of%20Down%20Under%20Games.iso/"
          "3dfx%20Screen%20Savers/VoodooLights/Textures/flare2.3df",
          "608a81808d468ecc405eb596e6671abe74dedd5865a049bd217429bba184de4d", "textures/flare2.3df", 174813 },
        { "https://discmaster.textfiles.com/file/11081/The%20Best%20of%20Down%20Under%20Games.iso/"
          "3dfx%20Screen%20Savers/VoodooLights/Textures/flare3.3df",
          "55d2a8b8e4fad1b67b45e109d5c43afc22c618b17e14259d4bf77e4353513363", "textures/flare3.3df", 87428 },
        { "https://discmaster.textfiles.com/file/11081/The%20Best%20of%20Down%20Under%20Games.iso/"
          "3dfx%20Screen%20Savers/VoodooLights/Textures/glow.3df",
          "608a81808d468ecc405eb596e6671abe74dedd5865a049bd217429bba184de4d", "textures/glow.3df", 174813 },
        { "https://discmaster.textfiles.com/file/11081/The%20Best%20of%20Down%20Under%20Games.iso/"
          "3dfx%20Screen%20Savers/VoodooLights/Textures/title.3df",
          "3b1fe8099eff13b68083b1c7d6fa139f4923d4d311420ff0cc3d039a12f562e5", "textures/title.3df", 174813 },
        { NULL, NULL, NULL, 0 } }, "textures/flare1.3df" },
    /* Sunstreak (2026), free, from its author's release v1.0.1 on GitHub: of each edition's zip only the game's own
     * files, into a folder of its own. The programs that read them are built here (ports/sunstreak), so the zips'
     * programs and start scripts stay out. The files belong to those programs: a new version changes both. One
     * game, one Get the game: the second entry is the first one's second download (DEMO_WITH), no game of its own */
    { "sunstreak", "https://github.com/sukoshi1507/sunstreak-pinedra/releases/download/v1.0.1/"
      "SUNSTREAK-1.0.1-MiSTer-SD.zip", "github.com",
      "949660ea70cc0730e8778cbb7f087191a7f3b8d280c0f978be07865ad261e63a", "pinedra/sunstreak/data", 5627360,
      { { "game.js", "sd/game.js", 508091 }, { "game.dat.gz", "sd/game.dat.gz", 2475480 },
        { "audio.dat.gz", "sd/audio.dat.gz", 900769 }, { "sizes.dat.gz", "sd/sizes.dat.gz", 1875759 }, { NULL, NULL, 0 } },
      NULL, 0, NULL, NULL, 0, 1, NULL, { { NULL, NULL, NULL, 0 } }, NULL },
    { "sunstreak-hd", "https://github.com/sukoshi1507/sunstreak-pinedra/releases/download/v1.0.1/"
      "SUNSTREAK-1.0.1-MiSTer-HD.zip", "github.com",
      "f891737b5c21fee8b44d1c654a66e140b44f078a5c363917170fdc0f1ee2e5e0", "pinedra/sunstreak-hd/data", 7989084,
      { { "game.js", "hd/game.js", 894127 }, { "game.dat.gz", "hd/game.dat.gz", 4849912 },
        { "audio.dat.gz", "hd/audio.dat.gz", 900769 }, { "sizes.dat.gz", "hd/sizes.dat.gz", 1885871 }, { NULL, NULL, 0 } },
      NULL, 0, NULL, NULL, 0, 1, NULL, { { NULL, NULL, NULL, 0 } }, NULL },
#ifdef PND_OVERLAY
#include "overlay/install_demos.inc"
#endif
};
#define NDEMOS (int)(sizeof DEMOS / sizeof DEMOS[0])

static const demo_src *find_demo(const char *game_id)
{
    for (int i = 0; i < NDEMOS; i++)
        if (!strcmp(DEMOS[i].game, game_id))
            return &DEMOS[i];
    return NULL;
}

/* a second download in the same job: the entry `with`, fetched behind the entry `game`, its files into the same
 * game folder (Sunstreak's two editions, a zip each). For entries whose files are listed (no tree).
 * demo_with: an entry's second download, NULL without */
static const struct { const char *game, *with; } DEMO_WITH[] = { { "sunstreak", "sunstreak-hd" } };

static const demo_src *demo_with(const demo_src *d)
{
    for (size_t i = 0; d && i < sizeof DEMO_WITH / sizeof DEMO_WITH[0]; i++)
        if (!strcmp(DEMO_WITH[i].game, d->game))
            return find_demo(DEMO_WITH[i].with);
    return NULL;
}

const char *install_demo(const char *game_id, long long *size)
{
    const demo_src *d = find_demo(game_id);
    if (d && size) {
        const demo_src *w = demo_with(d);
        *size = d->size + (w ? w->size : 0);
        for (int i = 0; d->extra[i].url; i++)
            *size += d->extra[i].size;      /* the files downloaded beside it (GLExcess's soundtrack) */
    }
    return d ? d->host : NULL;
}

int install_demo_full(const char *game_id)
{
    const demo_src *d = find_demo(game_id);
    return d && d->full;
}

long long install_demo_space(const char *game_id, long long *final)
{
    const demo_src *d = find_demo(game_id), *w = demo_with(d);
    long long f = d ? d->tree : 0;
    for (int i = 0; d && d->files[i].name; i++)
        f += d->files[i].size;
    for (int i = 0; w && w->files[i].name; i++)
        f += w->files[i].size;
    if (final)
        *final = f;
    if (!d)
        return 0;
    /* an installer's .tar.gz copied out of the download, or a zip's LHA archive (about the
     * download's size), beside the download, then beside the files that come out of it; a second
     * download as if both lay there at once (they follow each other: a little more than needed) */
    long long two = 2 * d->size, one = d->size + (w ? w->size : 0) + f;
    return d->skip || d->lha || d->zip || d->tree ? (two > one ? two : one) : one;
}

int install_size_mb(const char *game_id)
{
    static const struct { const char *id; int mb; } S[] = {
        { "quake", 100 }, { "armagon", 60 }, { "dissolution", 60 }, { "q2", 520 }, { "reckoning", 180 },
        { "groundzero", 220 }, { "q3", 480 }, { "teamarena", 340 }, { "openlara", INST_OPENLARA_PC_MB },
        { "duke3d", 50 }, { "doom", 20 }, { "doom2", 20 }, { "plutonia", 25 },
        { "tnt", 25 }, { "hexen", 25 }, { "deathkings", 10 }, { "heretic", 20 }, { "cavestory", 6 }, { "tyrian", 12 },
        { "abuse", 170 }, { "homeworld", 320 },
        { "mdk", 155 },
        { "darkforces", 70 }, { "pilotwings64", 20 }, { "lumines", 210 }, { "lumines2", 1140 },
        { "crazytaxi", 1320 }, { "gigawing2", 150 }, { "zerogunner2", 150 }, { "chaosfield", 530 }, { "maldita", 120 },
        { "cursedcastilla", 210 },    /* data.win and the game.droid made from it, for the time of the first start */
        { "donutdodo", 35 },
        { "cashcowdx", 25 },
        { "pvz", 50 },
        { "kofneowave", 230 },    /* a set with other file names is written out a second time */
        { "virtuatennis2", 300 },
        { "virtuafighter4", 660 },
        { "borderdown", 420 },
        { "powerstone2", 1550 },
#ifdef PND_OVERLAY
#include "overlay/install_sizes.inc"
#endif
    };
    for (size_t i = 0; i < sizeof S / sizeof S[0]; i++)
        if (!strcmp(S[i].id, game_id))
            return S[i].mb;
    return 0;
}

static inst_plan *job;
static const demo_src *job_demo;    /* the job downloads this demo first */
static char job_gdir[PATHLEN];      /* its game's folder (a whole folder's download: tree_list) */
static char job_root[PATHLEN];
static _Atomic pid_t child;     /* innoextract or curl while it runs */

void install_abort(void)
{
    pid_t p = atomic_exchange(&child, 0);
    if (p > 0) {
        kill(p, SIGTERM);
        waitpid(p, NULL, 0);
    }
}

static int fail(const char *fmt, const char *what)
{
    snprintf(iprog.error, sizeof iprog.error, fmt, what, strerror(errno));
    atomic_store(&iprog.state, 3);
    return 0;
}

/* innoextract's output: the last percentage and the files it names */
static void progress_line(char *l, long long base, long long bytes, int *files)
{
    char *e;
    while ((e = strstr(l, "\033[K")))
        memmove(e, e + 3, strlen(e + 3) + 1);
    char *q = strstr(l, " - \"");
    if (q) {
        q += 4;
        char *end = strchr(q, '"');
        if (end) {
            *end = 0;
            const char *b = strrchr(q, '/');
            snprintf(iprog.current, sizeof iprog.current, "%.255s", b ? b + 1 : q);
            atomic_store(&iprog.file, ++*files);
        }
        return;
    }
    char *pc = strchr(l, '%'), *br = strrchr(l, ']');
    if (pc && br && br < pc) {
        double v = atof(br + 1);
        if (v >= 0 && v <= 100)
            atomic_store(&iprog.done, base + (long long)(bytes * v / 100));
    }
}

/* 7zr's progress (-bsp1): "NN%" and the file it is at, the line redrawn with backspaces */
static void progress_7z(char *l, long long base, long long bytes, int *files)
{
    char *pc = strchr(l, '%');
    if (!pc)
        return;
    char *s = pc;
    while (s > l && s[-1] >= '0' && s[-1] <= '9')
        s--;
    int v = atoi(s);
    if (s < pc && v >= 0 && v <= 100)
        atomic_store(&iprog.done, base + bytes * v / 100);
    char *dash = strstr(pc, " - ");
    if (dash && dash[3]) {
        const char *b = strrchr(dash + 3, '/');
        snprintf(iprog.current, sizeof iprog.current, "%.255s", b ? b + 1 : dash + 3);
        atomic_store(&iprog.file, ++*files);
    }
}

/* the plan's files from one setup file (or 7-Zip archive) into the staging directory */
/* innoextract can leave its progress line unchanged while writing a large selected file. */
static long long observed_unpack(int setup, const char *stage)
{
    long long done = 0;
    for (int i = 0; i < job->nfiles; i++) {
        const inst_file *f = &job->files[i];
        if (f->inst != setup)
            continue;
        char path[PATHLEN];
        struct stat st;
        if (resolve_ci(stage, f->src, path, sizeof path) && !stat(path, &st))
            done += st.st_size < f->size ? st.st_size : f->size;
    }
    return done;
}

static int unpack(int k, const char *stage)
{
    int n = 0;
    long long bytes = 0;
    for (int i = 0; i < job->nfiles; i++)
        if (job->files[i].inst == k)
            n++, bytes += job->files[i].size;
    char **argv = calloc((size_t)(2 * n + 12), sizeof *argv), **keep = calloc((size_t)n + 1, sizeof *keep);
    int nk = 0;
    char exe[PATHLEN], out[PATHLEN + 4];
    int sz = setups_arch(job->inst[k]);
    snprintf(exe, sizeof exe, "%s/%s", tools, sz ? "7zr" : "innoextract");
    int a = 0;
    argv[a++] = exe;
    if (sz) {
        /* 7zr: the files by their paths inside (no wildcards: -spd), into the staging folder */
        snprintf(out, sizeof out, "-o%s", stage);
        argv[a++] = "x", argv[a++] = "-y", argv[a++] = "-bsp1", argv[a++] = "-bso0", argv[a++] = "-spd";
        argv[a++] = out;
        argv[a++] = job->inst[k];
        for (int i = 0; i < job->nfiles; i++)
            if (job->files[i].inst == k)
                argv[a++] = job->files[i].src;
    } else {
        argv[a++] = "-p1";
        argv[a++] = "--default-language";
        argv[a++] = *job->language ? job->language : gog_lang;
        argv[a++] = "-d";
        argv[a++] = (char *)stage;
        /* each file by its whole path inside (a leading /: no suffix matches) */
        for (int i = 0; i < job->nfiles; i++)
            if (job->files[i].inst == k) {
                char *pth = malloc(strlen(job->files[i].src) + 2);
                sprintf(pth, "/%s", job->files[i].src);
                keep[nk++] = pth;
                argv[a++] = "-I";
                argv[a++] = pth;
            }
        argv[a++] = job->inst[k];
    }
    argv[a] = NULL;
    const char *b = strrchr(job->inst[k], '/');
    snprintf(iprog.current, sizeof iprog.current, "%.255s", b ? b + 1 : job->inst[k]);
    long long base = atomic_load(&iprog.done);
    int pfd[2];
    if (pipe(pfd)) {
        free(argv);
        return fail("Couldn't start the unpacker (%s): %s", exe);
    }
    fcntl(pfd[0], F_SETFL, O_NONBLOCK);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, pfd[1], 1);
    posix_spawn_file_actions_adddup2(&fa, pfd[1], 2);
    posix_spawn_file_actions_addclose(&fa, pfd[0]);
    pid_t pid;
    int r = posix_spawn(&pid, exe, &fa, NULL, argv, NULL);
    posix_spawn_file_actions_destroy(&fa);
    close(pfd[1]);
    free(argv);
    for (int i = 0; i < nk; i++)
        free(keep[i]);
    free(keep);
    if (r) {
        close(pfd[0]);
        errno = r;
        return fail("Couldn't start the unpacker (%s): %s", exe);
    }
    atomic_store(&child, pid);
    atomic_store(&iprog.file, 0);
    int status = 0, files = 0;
    long long high = base;
    double checked = -1;
    char buf[4096], line[1024];
    size_t ll = 0;
    for (;;) {
        pid_t w = waitpid(pid, &status, WNOHANG);
        ssize_t got;
        while ((got = read(pfd[0], buf, sizeof buf)) > 0)
            for (ssize_t i = 0; i < got; i++) {
                if (buf[i] == '\r' || buf[i] == '\n' || (sz && buf[i] == '\b')) {
                    line[ll] = 0;
                    if (sz)
                        progress_7z(line, base, bytes, &files);
                    else
                        progress_line(line, base, bytes, &files);
                    ll = 0;
                } else if (ll < sizeof line - 1) {
                    line[ll++] = buf[i];
                }
            }
        if (w < 0 || w == pid)
            break;                      /* done, or install_abort took it */
        if (*job->ps1_image) {
            double now = mono();
            if (now - checked >= 0.5) {
                long long observed = base + observed_unpack(k, stage);
                if (observed > high)
                    high = observed;
                checked = now;
            }
            long long reported = atomic_load(&iprog.done);
            if (reported > high)
                high = reported;
            else
                atomic_store(&iprog.done, high);
        }
        usleep(100 * 1000);
    }
    close(pfd[0]);
    atomic_store(&child, 0);
    atomic_store(&iprog.done, base + bytes);
    if (!WIFEXITED(status) || WEXITSTATUS(status)) {
        errno = EIO;
        return fail("Couldn't unpack %s (%s)", iprog.current);
    }
    return 1;
}

/* a program (found on PATH) to its end, install_abort's child meanwhile; while it runs, the size of
 * the file grow (a download) is the progress, at most max. 1 when it ended with 0 */
static long long grow_base;     /* run's gauge: bytes before the growing file's (one download of several) */
static int run(char *const argv[], const char *grow, long long max)
{
    pid_t pid;
    int r = posix_spawnp(&pid, argv[0], NULL, NULL, argv, environ);
    if (r) {
        errno = r;
        return 0;
    }
    atomic_store(&child, pid);
    int status = 0;
    pid_t w;
    for (;;) {
        w = waitpid(pid, &status, WNOHANG);
        struct stat st;
        if (grow && stat(grow, &st) == 0)
            atomic_store(&iprog.done, grow_base + (st.st_size < max ? (long long)st.st_size : max));
        if (w < 0 || w == pid)
            break;
        usleep(100 * 1000);
    }
    atomic_store(&child, 0);
    if (w < 0 || !WIFEXITED(status) || WEXITSTATUS(status)) {
        errno = w < 0 ? ECANCELED : EIO;    /* install_abort took it, or it failed */
        return 0;
    }
    return 1;
}

/* a demo downloaded, checked and unpacked into the staging directory, where its files' sources are;
 * before: the bytes the job has downloaded already (a second download's gauge goes on from the first's) */
static int fetch_one(const char *stage, const demo_src *d, long long before)
{
    char dir[PATHLEN], arch[PATHLEN + 64], names[6][256];
    snprintf(dir, sizeof dir, "%s/demo", stage);
    mkdirs(dir);
    mkdir(dir, 0755);
    snprintf(arch, sizeof arch, "%s/%s", dir, strrchr(d->url, '/') + 1);
    atomic_store(&iprog.phase, 2);
    snprintf(iprog.current, sizeof iprog.current, "%s", d->host);
    const char *pem = install_cacert();
    char *get[12];
    int a = 0;
    get[a++] = "curl";
    get[a++] = "-fsSL";
    get[a++] = "--retry";
    get[a++] = "2";
    if (pem) {
        get[a++] = "--cacert";
        get[a++] = (char *)pem;
    } else {
        get[a++] = "-k";
    }
    get[a++] = "-o";
    get[a++] = arch;
    get[a++] = (char *)d->url;
    get[a] = NULL;
    grow_base = before;
    int got = run(get, arch, d->size);
    grow_base = 0;
    if (!got)
        return fail("Couldn't download the demo from %s (%s)", d->host);
    char cmd[PATHLEN + 96], sum[80] = "";
    snprintf(cmd, sizeof cmd, "sha256sum '%s'", arch);
    FILE *p = popen(cmd, "r");
    if (p) {
        if (!fgets(sum, sizeof sum, p))
            sum[0] = 0;
        pclose(p);
    }
    if (strncmp(sum, d->sha256, 64)) {
        snprintf(iprog.error, sizeof iprog.error, "The file from %s isn't the expected demo (checksum mismatch)",
                 d->host);
        atomic_store(&iprog.state, 3);
        return 0;
    }
    atomic_store(&iprog.done, before + d->size);
    atomic_store(&iprog.phase, 0);
    if (d->skip) {
        /* the .tar.gz behind the installer's script, into a file of its own */
        char tgz[PATHLEN + 80];
        snprintf(tgz, sizeof tgz, "%s.tar.gz", arch);
        FILE *in = fopen(arch, "rb"), *out = fopen(tgz, "wb");
        int ok = in && out && fseek(in, d->skip, SEEK_SET) == 0;
        static char buf[1 << 20];
        size_t n;
        while (ok && (n = fread(buf, 1, sizeof buf, in)) > 0)
            ok = fwrite(buf, 1, n, out) == n;
        ok = ok && !ferror(in);
        if (in)
            fclose(in);
        if (out && fclose(out))
            ok = 0;
        unlink(arch);
        if (!ok)
            return fail("Couldn't unpack the demo from %s: %s", d->host);
        snprintf(arch, sizeof arch, "%s", tgz);
    }
    char *un[16];
    a = 0;
    if (d->tree) {
        /* its folder whole (a .tar.gz: its part), then the files beside it; the job lists them all
         * (tree_list) */
        size_t ul = strlen(d->url);
        if (d->as) {
            /* a file alone: into its place in the folder, as extra[]'s go */
            char to[PATHLEN + 256];
            snprintf(to, sizeof to, "%s/%s/%s", dir, d->dir, d->as);
            mkdirs(to);
            if (rename(arch, to) != 0)
                return fail("Couldn't unpack the game from %s: %s", d->host);
        } else if (ul > 7 && !strcmp(d->url + ul - 7, ".tar.gz")) {
            char *tx[] = { "tar", "-b", "2048", "-xzf", arch, "--no-same-owner", "-C", dir,
                           (char *)(d->part ? d->part : d->dir), NULL };
            if (!run(tx, NULL, 0))
                return fail("Couldn't unpack the game from %s: %s", d->host);
        } else {
            char pat[256];
            snprintf(pat, sizeof pat, "%s/*", d->dir);
            char *uz[] = { "unzip", "-o", "-q", arch, pat, "-d", dir, NULL };
            if (!run(uz, NULL, 0))
                return fail("Couldn't unpack the game from %s: %s", d->host);
        }
        unlink(arch);
        long long base = before + d->size;
        for (int i = 0; d->extra[i].url; i++) {
            char to[PATHLEN + 256];
            snprintf(to, sizeof to, "%s/%s/%s", dir, d->dir, d->extra[i].as);
            mkdirs(to);
            atomic_store(&iprog.phase, 2);
            get[a = 4 + (access(pem, R_OK) == 0 ? 2 : 1)] = "-o";
            get[a + 1] = to;
            get[a + 2] = (char *)d->extra[i].url;
            get[a + 3] = NULL;
            grow_base = base;
            int ok = run(get, to, d->extra[i].size);
            grow_base = 0;
            if (!ok)
                return fail("Couldn't download a file from %s (%s)", d->host);
            snprintf(cmd, sizeof cmd, "sha256sum '%s'", to);
            sum[0] = 0;
            if ((p = popen(cmd, "r"))) {
                if (!fgets(sum, sizeof sum, p))
                    sum[0] = 0;
                pclose(p);
            }
            if (strncmp(sum, d->extra[i].sha256, 64)) {
                snprintf(iprog.error, sizeof iprog.error, "A file from %s isn't the expected one (checksum mismatch)",
                         d->host);
                atomic_store(&iprog.state, 3);
                return 0;
            }
            base += d->extra[i].size;
            atomic_store(&iprog.done, base);
        }
        atomic_store(&iprog.phase, 0);
        return 1;
    }
    if (d->lha) {
        /* the LHA archive out of the zip (the MiSTer's unzip), then its files (lha, build.sh) */
        char inner[PATHLEN + 64], exe[PATHLEN], opt[PATHLEN + 16];
        snprintf(inner, sizeof inner, "%s/%s", dir, d->lha);
        char *uz[] = { "unzip", "-o", "-q", arch, (char *)d->lha, "-d", dir, NULL };
        if (!run(uz, NULL, 0))
            return fail("Couldn't unpack the demo from %s: %s", d->host);
        unlink(arch);
        snprintf(exe, sizeof exe, "%s/lha", tools);
        snprintf(opt, sizeof opt, "-xqfw=%s", dir);
        un[a++] = exe;
        un[a++] = opt;
        un[a++] = inner;
        for (int i = 0; d->files[i].name; i++)
            un[a++] = (char *)d->files[i].name;
        un[a] = NULL;
        if (!run(un, NULL, 0))
            return fail("Couldn't unpack the demo from %s: %s", d->host);
        unlink(inner);
        return 1;
    }
    if (d->zip) {
        /* the inner zip out of the download, then its files */
        char inner[PATHLEN + 64];
        snprintf(inner, sizeof inner, "%s/%s", dir, d->zip);
        char *uz[] = { "unzip", "-o", "-q", arch, (char *)d->zip, "-d", dir, NULL };
        if (!run(uz, NULL, 0))
            return fail("Couldn't unpack the demo from %s: %s", d->host);
        if (d->zip2) {
            /* its second file behind the first */
            char second[PATHLEN + 64];
            snprintf(second, sizeof second, "%s/%s", dir, d->zip2);
            char *uz2[] = { "unzip", "-o", "-q", arch, (char *)d->zip2, "-d", dir, NULL };
            int ok = run(uz2, NULL, 0);
            FILE *in = ok ? fopen(second, "rb") : NULL, *out = in ? fopen(inner, "ab") : NULL;
            static char buf[1 << 16];
            size_t n;
            ok = in && out;
            while (ok && (n = fread(buf, 1, sizeof buf, in)) > 0)
                ok = fwrite(buf, 1, n, out) == n;
            if (in)
                fclose(in);
            if (out && fclose(out))
                ok = 0;
            unlink(second);
            if (!ok)
                return fail("Couldn't unpack the demo from %s: %s", d->host);
        }
        unlink(arch);
        un[a++] = "unzip";
        un[a++] = "-o";
        un[a++] = "-q";
        un[a++] = inner;
        for (int i = 0; d->files[i].name; i++)
            un[a++] = (char *)d->files[i].name;
        un[a++] = "-d";
        un[a++] = dir;
        un[a] = NULL;
        if (!run(un, NULL, 0))
            return fail("Couldn't unpack the demo from %s: %s", d->host);
        unlink(inner);
        return 1;
    }
    size_t zl = strlen(d->url);
    if (zl > 4 && !strcmp(d->url + zl - 4, ".zip")) {
        /* a zip whose files are listed (a release of a game's port: its game files out of it, at their paths
         * below `dir`) */
        un[a++] = "unzip";
        un[a++] = "-o";
        un[a++] = "-q";
        un[a++] = arch;
        for (int i = 0; d->files[i].name; i++) {
            snprintf(names[i], sizeof names[i], "%s%s%s", d->dir, d->dir[0] ? "/" : "", d->files[i].name);
            un[a++] = names[i];
        }
        un[a++] = "-d";
        un[a++] = dir;
        un[a] = NULL;
        if (!run(un, NULL, 0))
            return fail("Couldn't unpack the game from %s: %s", d->host);
        unlink(arch);
        return 1;
    }
    un[a++] = "tar";
    /* 1 MB records: written in tar's 10 KB ones, the 7.5 MB took 9 s on an exFAT card, so 2.5 s */
    un[a++] = "-b";
    un[a++] = "2048";
    un[a++] = "-xzf";
    un[a++] = arch;
    un[a++] = "--no-same-owner";    /* the card's exFAT keeps no owner */
    un[a++] = "-C";
    un[a++] = dir;
    for (int i = 0; d->files[i].name; i++) {
        snprintf(names[i], sizeof names[i], "%s%s%s", d->dir, d->dir[0] ? "/" : "", d->files[i].name);
        un[a++] = names[i];
    }
    un[a] = NULL;
    if (!run(un, NULL, 0))
        return fail("Couldn't unpack the demo from %s: %s", d->host);
    unlink(arch);
    return 1;
}

/* the job's demo, and its second download behind it (DEMO_WITH), into the same staging directory */
static int fetch(const char *stage)
{
    const demo_src *w = demo_with(job_demo);
    return fetch_one(stage, job_demo, 0) && (!w || fetch_one(stage, w, job_demo->size));
}

/* the plan's CD image k cut into its music folder by cdrip, an encoder on each of the A9's two
 * cores; its lines ("total N", then "+N trackNN") move the gauge over the image's weight */
static int cut(int k)
{
    atomic_store(&iprog.phase, 3);
    mkdirs(job->cdmusic[k]);
    mkdir(job->cdmusic[k], 0755);
    char exe[PATHLEN];
    snprintf(exe, sizeof exe, "%s/cdrip", tools);
    char *argv[] = { exe, "-j", "2", job->cd[k], job->cdmusic[k], "0.4", NULL };
    snprintf(iprog.current, sizeof iprog.current, "%s", strrchr(job->cd[k], '/') + 1);
    int pfd[2];
    if (pipe(pfd))
        return fail("Couldn't start %s: %s", exe);
    fcntl(pfd[0], F_SETFL, O_NONBLOCK);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, pfd[1], 1);
    posix_spawn_file_actions_addclose(&fa, pfd[0]);
    pid_t pid;
    int r = posix_spawn(&pid, exe, &fa, NULL, argv, NULL);
    posix_spawn_file_actions_destroy(&fa);
    close(pfd[1]);
    if (r) {
        close(pfd[0]);
        errno = r;
        return fail("Couldn't start %s: %s", exe);
    }
    atomic_store(&child, pid);
    long long base = atomic_load(&iprog.done), total = 0, done = 0;
    int status = 0;
    pid_t w;
    char buf[1024], line[256];
    size_t ll = 0;
    for (;;) {
        w = waitpid(pid, &status, WNOHANG);
        ssize_t got;
        while ((got = read(pfd[0], buf, sizeof buf)) > 0)
            for (ssize_t i = 0; i < got; i++) {
                if (buf[i] != '\n') {
                    if (ll < sizeof line - 1)
                        line[ll++] = buf[i];
                    continue;
                }
                line[ll] = 0;
                ll = 0;
                if (!strncmp(line, "total ", 6)) {
                    total = atoll(line + 6);
                } else if (line[0] == '+') {
                    char *sp = strchr(line, ' ');
                    done += atoll(line + 1);
                    if (sp)
                        snprintf(iprog.current, sizeof iprog.current, "%s.ogg", sp + 1);
                    if (total > 0)
                        atomic_store(&iprog.done, base + job->cdrip[k] * (done < total ? done : total) / total);
                }
            }
        if (w < 0 || w == pid)
            break;                      /* done, or install_abort took it */
        usleep(100 * 1000);
    }
    close(pfd[0]);
    atomic_store(&child, 0);
    if (w < 0 || !WIFEXITED(status) || WEXITSTATUS(status)) {
        errno = w < 0 ? ECANCELED : EIO;
        return fail("Couldn't rip the music from %s: %s", strrchr(job->cd[k], '/') + 1);
    }
    atomic_store(&iprog.done, base + job->cdrip[k]);
    return 1;
}

/* The plan's CD image k holds the game's files: every file of its folders (job->cdfolders[k], in
 * the image's top directory) into the game's directory, FOLDER/NAME in capitals, none over one
 * that is there. The image: 2352-byte sectors (the cue sheet's MODE1/2352: 16 bytes of sync and
 * header before a sector's 2048 of data), an ISO 9660 file system from sector 16 on; its plain
 * names (8.3, a version behind ';'). */
static int cd_sector(FILE *f, uint32_t lba, unsigned char *buf)
{
    return fseeko(f, (off_t)lba * 2352 + 16, SEEK_SET) == 0 && fread(buf, 1, 2048, f) == 2048;
}

static uint32_t le32(const unsigned char *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

/* the directory at lba (size bytes): calls fn for each entry but itself and its parent; 0 on a
 * read error or when fn returns 0 */
typedef int (*cd_fn)(FILE *f, const char *name, int is_dir, uint32_t lba, uint32_t size, void *arg);
static int cd_dir(FILE *f, uint32_t lba, uint32_t size, cd_fn fn, void *arg)
{
    unsigned char sec[2048];
    for (uint32_t off = 0; off < size; off += 2048) {
        if (!cd_sector(f, lba + off / 2048, sec))
            return 0;
        for (unsigned o = 0; o < 2048 && sec[o];) {
            const unsigned char *r = sec + o;
            unsigned len = r[0], nl = r[32];
            if (len < 34 || o + len > 2048 || 33 + nl > len)
                return 0;
            if (!(nl == 1 && r[33] <= 1)) {
                char name[256];
                memcpy(name, r + 33, nl);
                name[nl] = 0;
                char *semi = strchr(name, ';');
                if (semi)
                    *semi = 0;
                size_t n = strlen(name);
                if (n && name[n - 1] == '.')
                    name[n - 1] = 0;
                for (char *c = name; *c; c++)
                    *c = (char)toupper((unsigned char)*c);
                if (!fn(f, name, r[25] & 2, le32(r + 2), le32(r + 10), arg))
                    return 0;
            }
            o += len;
        }
    }
    return 1;
}

typedef struct {
    const char *dst;            /* the folder the files go into */
    long long done, total, base, weight;
    int count;                  /* 1: only add up the sizes */
} cd_take;

static int cd_file(FILE *f, const char *name, int is_dir, uint32_t lba, uint32_t size, void *arg)
{
    cd_take *t = arg;
    if (is_dir)
        return 1;
    if (t->count) {
        t->total += size;
        return 1;
    }
    char path[PATHLEN + 300], part[PATHLEN + 310];
    snprintf(path, sizeof path, "%s/%s", t->dst, name);
    snprintf(part, sizeof part, "%s.part", path);
    snprintf(iprog.current, sizeof iprog.current, "%.255s", name);
    if (access(path, F_OK)) {
        FILE *o = fopen(part, "wb");
        if (!o)
            return 0;
        unsigned char sec[2048];
        for (uint32_t at = 0; at < size; at += 2048) {
            uint32_t n = size - at < 2048 ? size - at : 2048;
            if (!cd_sector(f, lba + at / 2048, sec) || fwrite(sec, 1, n, o) != n) {
                fclose(o);
                unlink(part);
                return 0;
            }
            t->done += n;
            if (!(at & 0xFFFFF) && t->total > 0)
                atomic_store(&iprog.done, t->base + t->weight * t->done / t->total);
        }
        if (fclose(o) || rename(part, path)) {
            unlink(part);
            return 0;
        }
    } else
        t->done += size;
    return 1;
}

typedef struct {
    const char *folders, *game_dir;
    cd_take take;
} cd_top;

static int cd_folder(FILE *f, const char *name, int is_dir, uint32_t lba, uint32_t size, void *arg)
{
    cd_top *t = arg;
    if (!is_dir)
        return 1;
    size_t n = strlen(name);
    for (const char *p = t->folders; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL)
        if (!strncasecmp(p, name, n) && (p[n] == ',' || !p[n])) {
            char dst[PATHLEN + 280];
            snprintf(dst, sizeof dst, "%s/%s", t->game_dir, name);
            if (!t->take.count) {
                char probe[PATHLEN + 290];
                snprintf(probe, sizeof probe, "%s/x", dst);
                mkdirs(probe);
            }
            t->take.dst = dst;
            return cd_dir(f, lba, size, cd_file, &t->take);
        }
    return 1;
}

static int cd_files(int k)
{
    atomic_store(&iprog.phase, 4);
    /* the image lies beside its cue sheet in the staging folder, under the name the plan gave it */
    char bin[PATHLEN];
    bin[0] = 0;
    for (int i = 0; i < job->nfiles; i++) {
        const char *d = job->files[i].dst;
        const char *ds = strrchr(d, '/'), *cs = strrchr(job->cd[k], '/');
        if (ds && cs && ds - d == cs - job->cd[k] && !strncmp(d, job->cd[k], (size_t)(ds - d)) && strcmp(d, job->cd[k]))
            snprintf(bin, sizeof bin, "%s", d);
    }
    FILE *f = *bin ? fopen(bin, "rb") : NULL;
    if (!f) {
        errno = ENOENT;
        return fail("Couldn't open the CD image %s: %s", *bin ? strrchr(bin, '/') + 1 : "");
    }
    unsigned char pvd[2048];
    int ok = cd_sector(f, 16, pvd) && pvd[0] == 1 && !memcmp(pvd + 1, "CD001", 5);
    cd_top top = { job->cdfolders[k], job->cdmusic[k], { NULL, 0, 0, atomic_load(&iprog.done), job->cdrip[k], 1 } };
    uint32_t rl = le32(pvd + 156 + 2), rs = le32(pvd + 156 + 10);
    ok = ok && cd_dir(f, rl, rs, cd_folder, &top) && top.take.total > 0;
    top.take.count = 0;
    ok = ok && cd_dir(f, rl, rs, cd_folder, &top);
    fclose(f);
    if (!ok) {
        errno = EIO;
        return fail("Couldn't extract the game's files from %s: %s", strrchr(bin, '/') + 1);
    }
    atomic_store(&iprog.done, top.take.base + job->cdrip[k]);
    return 1;
}

/* a whole folder's download (demo_src.tree), unpacked: its files into the job's plan, each to its
 * place below the game's folder, none over one that is there */
static size_t tree_root;
static int tree_source = -1;
static int tree_file(const char *path, const struct stat *sb, int type, struct FTW *ftw)
{
    (void)ftw;
    if (type != FTW_F)
        return 0;
    char dst[PATHLEN + 256];
    snprintf(dst, sizeof dst, "%s/%s", job_gdir, path + tree_root + 1);
    if (access(dst, F_OK) == 0)
        return 0;
    for (int i = 0; i < job->nfiles; i++)
        if (!strcmp(job->files[i].dst, dst))
            return 0;
    job->files = realloc(job->files, (size_t)(job->nfiles + 1) * sizeof *job->files);
    inst_file *o = &job->files[job->nfiles++];
    snprintf(o->src, sizeof o->src, "%s", path);
    snprintf(o->dst, sizeof o->dst, "%s", dst);
    o->size = sb->st_size;
    o->inst = tree_source;
    o->keep = 0;
    return 0;
}

static void tree_list(const char *stage)
{
    char top[PATHLEN + 64];
    snprintf(top, sizeof top, "%s/demo/%s", stage, job_demo->dir);
    tree_root = strlen(top);
    nftw(top, tree_file, 16, FTW_PHYS);
}

static int ps1_error(const char *message)
{
    snprintf(iprog.error, sizeof iprog.error, "%s", message);
    atomic_store(&iprog.state, 3);
    return 0;
}

static void report_tr1psx(const char *name)
{
    snprintf(iprog.current, sizeof iprog.current, "%s", name);
}

static int stage_tr1psx(const char *stage, tr1psx_files *files)
{
    if (job->ps1_multiple)
        return ps1_error("Leave just one verified Tomb Raider PlayStation disc image in the install folder");
    char path[PATHLEN], cue[PATHLEN], out[PATHLEN], tool[PATHLEN];
    int chd = !strcasecmp(strrchr(job->ps1_image, '.'), ".chd");
    atomic_store(&iprog.phase, 5);
    report_tr1psx(chd ? "Decompressing the CHD" : "Reading the CUE/BIN image");
    if (chd) {
        if (!chdman_path(tool, sizeof tool))
            return ps1_error("CHD import needs chdman for MiSTer (Collection tools or Disc Tools)");
        snprintf(cue, sizeof cue, "%s/ps1-disc/disc.cue", stage);
        snprintf(path, sizeof path, "%s/ps1-disc/disc.bin", stage);
        mkdirs(cue);
        char *argv[] = { tool, "extractcd", "-i", job->ps1_image, "-o", cue, "-ob", path, NULL };
        if (!run(argv, NULL, 0))
            return ps1_error("Couldn't unpack the Tomb Raider CHD");
    } else
        snprintf(cue, sizeof cue, "%s", job->ps1_image);
    snprintf(out, sizeof out, "%s/ps1-media", stage);
    static const char *dirs[] = { "FMV", "DELDATA", "audio/1" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        snprintf(path, sizeof path, "%s/%s/file", out, dirs[i]);
        mkdirs(path);
    }
    const char *error = tr1psx_extract(cue, out, files, report_tr1psx);
    if (error)
        return ps1_error(error);
    snprintf(job_gdir, sizeof job_gdir, "%s", job->openlara_dest);
    tree_root = strlen(out);
    tree_source = -2; /* PlayStation preparation has its own indicator. */
    int result = nftw(out, tree_file, 16, FTW_PHYS);
    tree_source = -1;
    if (result)
        return ps1_error("Couldn't stage the extracted Tomb Raider media");
    if (chd)
        files->count = 0; /* the generated CUE and BIN go with the scratch directory */
    return 1;
}

static void spent_tr1psx(const tr1psx_files *files)
{
    const char *slash = strrchr(job->ps1_image, '/');
    for (int i = 0; slash && i < files->count; i++) {
        char path[PATHLEN];
        int n = snprintf(path, sizeof path, "%.*s/%s", (int)(slash - job->ps1_image),
                         job->ps1_image, files->name[i]);
        if (n > 0 && (size_t)n < sizeof path)
            unlink(path);
    }
    unlink(job->ps1_image);
}

/* Match the delete dialog: count regular game files, including any saves already present. */
static int installed_count(const char *path, const struct stat *st, int type, struct FTW *walk)
{
    (void)path;
    (void)walk;
    if (type == FTW_DNR || type == FTW_NS)
        return 1;
    if (type == FTW_F) {
        iprog.installed_files++;
        iprog.installed_bytes += st->st_size;
    }
    return 0;
}

static void *worker(void *arg)
{
    (void)arg;
    double m0 = mono();
    char inst[PATHLEN], stage[PATHLEN];
    snprintf(inst, sizeof inst, "%s/install", job_root);
    snprintf(stage, sizeof stage, "%s/.unpack", inst);
    nftw(stage, rm_tree, 16, FTW_DEPTH | FTW_PHYS);
    tr1psx_files ps1_files;
    if (*job->ps1_image) {
        if (!stage_tr1psx(stage, &ps1_files))
            goto out;
        atomic_store(&iprog.ps1_ms, (int)((mono() - m0) * 1000));
    }
    if (job_demo && !fetch(stage))
        goto out;
    if (job_demo && job_demo->tree)
        tree_list(stage);
    if (job->ninst) {
        atomic_store(&iprog.phase, 0);
        for (int k = 0; k < job->ninst; k++) {
            char sk[PATHLEN];
            snprintf(sk, sizeof sk, "%s/%d", stage, k);
            mkdirs(sk);
            mkdir(sk, 0755);
            if (!unpack(k, sk))
                goto out;
        }
    }
    atomic_store(&iprog.phase, 1);
    for (int i = 0; i < job->nfiles; i++) {
        inst_file *f = &job->files[i];
        const char *b = strrchr(f->dst, '/');
        snprintf(iprog.current, sizeof iprog.current, "%.255s", b ? b + 1 : f->dst);
        char src[PATHLEN];
        if (f->inst >= 0) {
            char sk[PATHLEN];
            snprintf(sk, sizeof sk, "%s/%d", stage, f->inst);
            if (!resolve_ci(sk, f->src, src, sizeof src)) {
                errno = ENOENT;
                fail("%s wasn't in the setup file (%s)", iprog.current);
                goto out;
            }
        } else {
            snprintf(src, sizeof src, "%s", f->src);
        }
        mkdirs(f->dst);
        if (f->keep && f->inst == -1) {
            /* a file other games take too (the NAOMI's BIOS set): copied, the install folder's stays */
            if (!copy(src, f->dst, 1)) {
                fail("Couldn't copy %s: %s", iprog.current);
                goto out;
            }
        } else if (rename(src, f->dst) == 0) {
            if (f->inst == -1)
                atomic_fetch_add(&iprog.done, f->size);
        } else if (errno == EXDEV) {
            /* another file system (the game's data folder on a USB drive): copied, a file of the
             * install folder left where it is, one unpacked from a setup file removed */
            if (!copy(src, f->dst, f->inst == -1)) {
                fail("Couldn't copy %s: %s", iprog.current);
                goto out;
            }
            if (f->inst >= 0)
                unlink(src);
        } else {
            fail("Couldn't move %s: %s", iprog.current);
            goto out;
        }
        atomic_store(&iprog.file, i + 1);
    }
    for (int k = 0; k < job->ncd; k++)
        if (!(job->cdfolders[k] ? cd_files(k) : cut(k)))
            goto out;
    if (*job->openlara_dest) {
        iprog.installed_files = 0;
        if (nftw(job->openlara_dest, installed_count, 16, FTW_PHYS | FTW_MOUNT))
            iprog.installed_files = -1;
    }
    if (*job->ps1_image)
        spent_tr1psx(&ps1_files);
    /* the setup files and their parts are spent */
    for (int k = 0; k < job->ninst; k++) {
        unlink(job->inst[k]);
        if (setups_arch(job->inst[k]))
            continue;                   /* (a 7-Zip archive: no parts) */
        char base[PATHLEN], pat[1200];
        snprintf(base, sizeof base, "%s", job->inst[k]);
        char *dot = strrchr(base, '.');
        if (dot)
            *dot = 0;
        char *slash = strrchr(base, '/');
        *slash = 0;
        snprintf(pat, sizeof pat, "%s-*.bin", slash + 1);
        DIR *d = opendir(base);
        struct dirent *e;
        while (d && (e = readdir(d)))
            if (!fnmatch(pat, e->d_name, 0)) {
                char p[PATHLEN];
                snprintf(p, sizeof p, "%s/%s", base, e->d_name);
                unlink(p);
            }
        if (d)
            closedir(d);
    }
    atomic_store(&iprog.state, 2);
out:
    nftw(stage, rm_tree, 16, FTW_DEPTH | FTW_PHYS);
    nftw(inst, rm_empty, 16, FTW_DEPTH | FTW_PHYS);
    sync();
    iprog.t1 = iprog.t0 + (mono() - m0);
    return NULL;
}

static void start(inst_plan *p, const char *root, double now, const demo_src *demo)
{
    job = p;
    job_demo = demo;
    snprintf(job_root, sizeof job_root, "%s", root);
    atomic_store(&iprog.done, 0);
    atomic_store(&iprog.file, 0);
    atomic_store(&iprog.ps1_ms, 0);
    iprog.installed_bytes = 0;
    iprog.installed_files = -1;
    atomic_store(&iprog.phase, demo ? 2 : p->ninst ? 0 : 1);
    iprog.error[0] = iprog.current[0] = 0;
    iprog.t0 = now, iprog.t1 = now;
    /* room for the unpacked files beside the setup files */
    struct statvfs vf;
    char inst[PATHLEN];
    snprintf(inst, sizeof inst, "%s/install", root);
    if (p->unpack && statvfs(inst, &vf) == 0 && (long long)vf.f_bavail * (long long)vf.f_frsize < p->unpack + (32ll << 20)) {
        snprintf(iprog.error, sizeof iprog.error, "Not enough space on the card: %.0f MB needed to unpack, %.0f MB "
            "free",
                 (p->unpack + (32ll << 20)) / 1e6, (double)vf.f_bavail * vf.f_frsize / 1e6);
        atomic_store(&iprog.state, 3);
        return;
    }
    atomic_store(&iprog.state, 1);
    pthread_t th;
    if (pthread_create(&th, NULL, worker, NULL) != 0) {
        snprintf(iprog.error, sizeof iprog.error, "Couldn't start the install");
        atomic_store(&iprog.state, 3);
        return;
    }
    pthread_detach(th);
}

void install_start(inst_plan *p, const char *root, double now)
{
    start(p, root, now, NULL);
}

void install_demo_start(inst_plan *p, const char *root, const char *game_id, const char *dir, double now)
{
    const demo_src *d = find_demo(game_id);
    install_free(p);
    game_path(job_gdir, sizeof job_gdir, root, dir);
    if (d && d->tree) {
        /* a whole folder: its files are listed once it is unpacked (tree_list); the files downloaded
         * beside it count twice too, as downloaded and as moved */
        p->complete = 1;
        p->total = d->size + d->tree;
        for (int i = 0; d->extra[i].url; i++)
            p->total += d->extra[i].size;
        start(p, root, now, d);
        return;
    }
    const demo_src *w = demo_with(d);
    for (const demo_src *s = d; s; s = s == d ? w : NULL)   /* the entry's files, then its second download's */
        for (int i = 0; s->files[i].name; i++) {
            char dst[PATHLEN];
            char gd[PATHLEN];
            game_path(gd, sizeof gd, root, dir);
            snprintf(dst, sizeof dst, "%s/%s", gd, s->files[i].as ? s->files[i].as : s->files[i].name);
            if (access(dst, F_OK) == 0)
                continue;               /* never over a file that is there */
            p->files = realloc(p->files, (size_t)(p->nfiles + 1) * sizeof *p->files);
            inst_file *o = &p->files[p->nfiles++];
            snprintf(o->src, sizeof o->src, "%s/install/.unpack/demo/%s%s%s", root, s->dir, s->dir[0] ? "/" : "",
                     s->files[i].name);
            snprintf(o->dst, sizeof o->dst, "%s", dst);
            o->size = s->files[i].size;
            o->inst = -1;
            o->keep = 0;
            p->total += o->size;
        }
    p->complete = 1;
    if (!p->nfiles)
        d = NULL;                   /* its files are there: nothing to fetch */
    if (d)
        p->total += d->size + (w ? w->size : 0);    /* the downloads first, then the files */
    start(p, root, now, d);
}
