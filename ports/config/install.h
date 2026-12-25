/* install.h - Pinedra Collection's "Install game files": finds a game's files in the install folder
 * (/media/fat/pinedra/install, any layout below it, or inside a GOG setup file there), by rules
 * per game (install.c), and puts them into the game's directory in a thread of its own, never
 * over a file that is there. */
#ifndef INSTALL_H
#define INSTALL_H

#include <stdatomic.h>

#define INST_MAX 8              /* setup files in one plan */
#define INST_CDS 3              /* CD images in one plan: Quake's and its two packs' */
#define INST_PATH 4096          /* a path's room */
#define INST_LANGS 12           /* languages one plan's setup files offer its files in */
#define INST_LANGUAGE "en-US"   /* the language taken without a choice (innoextract's name for it) */

/* Rounded installed file sizes from the GOG and USA PlayStation smoke-test media. */
#define INST_OPENLARA_PC_MB 200
#define INST_OPENLARA_HYBRID_MB 610

typedef struct {
    char src[INST_PATH];        /* a file in the install folder, or the path inside a setup file */
    char dst[INST_PATH];
    long long size;
    int inst;                   /* setup index, -1 a loose file, -2 prepared PlayStation media */
    int keep;                   /* a loose file that is copied: the install folder's stays for the next game */
} inst_file;

typedef struct {
    int nfiles;
    inst_file *files;
    long long total;            /* bytes */
    long long unpack;           /* bytes to unpack from setup files (room needed beside them) */
    int complete;               /* every needed file found (or there already) */
    int ninst;
    char inst[INST_MAX][INST_PATH]; /* the setup files the plan unpacks */
    int unreadable;             /* setup files innoextract could not read */
    char missing[256];          /* the needed files not found */
    int rerelease;              /* files of the plan lie below a folder "rerelease" (Quake's 2021
                                 * edition, beside the original's folders in an installation) */
    char also[256];             /* other entries the plan fills as well */
    int ncd;                    /* CD images whose music the plan cuts (a game's and its packs') */
    char cd[INST_CDS][INST_PATH];       /* each one's cue sheet, staged */
    char cdmusic[INST_CDS][INST_PATH];  /* where its tracks go: its game's music folder */
    long long cdrip[INST_CDS];  /* each one's weight on the gauge: the image's bytes */
    const char *cdfolders[INST_CDS];    /* a CD image holding the game's files: its folders that go into
                                         * cdmusic (the game's directory), ',' between; NULL: its music */
    long long rip;              /* all of them */
    char ps1_image[INST_PATH], openlara_dest[INST_PATH];
    int ps1_multiple;           /* more than one optional Tomb Raider source image */
    int nlang;                  /* the languages a setup file of the plan holds its files in, when it holds
                                 * them once per language (GOG's MDK: the game's texts); 0 without a choice */
    char lang[INST_LANGS][12];  /* innoextract's names for them (en-US, de-DE, ...), sorted */
    char language[12];          /* the one the plan is made for and install_start unpacks */
} inst_plan;

typedef struct {
    _Atomic int state;          /* 0 idle, 1 running, 2 done, 3 failed */
    _Atomic int phase;          /* 0 unpacking the setup files, 1 putting the files in place, 2
                                 * downloading a demo, 3 cutting a CD image's music, 4 taking the
                                 * game's files out of a CD image, 5 staging PlayStation media */
    _Atomic long long done;     /* bytes */
    _Atomic int file;           /* files done */
    _Atomic int ps1_ms;         /* unmeasured PlayStation preparation time, excluded from ETA */
    char current[256];          /* what is being worked on */
    char error[256];
    double t0, t1;              /* seconds (the caller's clock) */
    long long installed_bytes; /* OpenLara data on disk, available on success */
    int installed_files;        /* -1 when no full on-disk count is available */
} inst_progress;

extern inst_progress iprog;

/* where a game's files go: FN(DIR) the game's data folder (Pinedra Collection's, settings/paths.cfg; the
 * install folder stays root/install); without one root/DIR */
void install_dest(const char *(*fn)(const char *dir));
/* the directory of the innoextract binary (Config's own) */
void install_tools(const char *dir);

/* the certificate list curl checks the hosts with: update_all's (its downloader keeps it current), else the
 * one Pinedra ships (pinedra/cacert.pem, 0.32.1: a MiSTer where update_all never ran has none); NULL
 * without either */
const char *install_cacert(void);
/* the language taken where a setup file holds a file once per language: one of a plan's `lang`, set before
 * install_scan (the listing's sizes are that language's files'). NULL or "": INST_LANGUAGE. A name with
 * anything but letters, digits and '-' is not taken. Where a setup file has no file in the language asked
 * for, the scan takes the first it has and says so in the plan's `language` */
void install_language(const char *code);
/* whether install.c has rules for the game */
int install_known(const char *game_id);
/* whether its rules take add-ons too: files for the game's addons/ that the game does not need
 * (Doom's and Doom II's, Pinedra Collection 0.19.0) */
int install_addons(const char *game_id);
/* the plan for a game: root is Pinedra's directory, dir the game's below it */
void install_scan(const char *root, const char *game_id, const char *dir, inst_plan *plan);
/* adds what the plan's setup files hold for another game, and with whole (a game and its mission
 * packs: installed together) its files from anywhere in the install folder when they make it whole;
 * its name goes into plan->also */
void install_add(const char *root, const char *game_id, const char *dir, const char *name, inst_plan *plan,
                 int whole);
void install_free(inst_plan *plan);
/* unpacks and moves the plan's files in a thread; afterwards the setup files are removed. iprog
 * follows it. */
void install_start(inst_plan *plan, const char *root, double now);
/* stops a running unpack or download (Config leaving): innoextract or curl would go on without it */
void install_abort(void);
/* a demo Config downloads for the game when the player asks (install.c's DEMOS): its host, its size
 * into size; NULL without one */
const char *install_demo(const char *game_id, long long *size);
/* the download is the full game (freeware: Get the game), not a demo */
int install_demo_full(const char *game_id);
/* a demo's room on the card: its files once in place into final, and the most it takes while it
 * installs (the download beside what comes out of it) as the return; 0 without a demo */
long long install_demo_space(const char *game_id, long long *final);
/* about how many MB a game's full files take on the card (measured on a MiSTer, with the music
 * where GOG's game has it); 0 not known */
int install_size_mb(const char *game_id);
/* the demo's plan (its files into root/dir, none over one that is there), then its download, check,
 * unpacking and placing in a thread, as install_start's (iprog.phase 2 while it downloads) */
void install_demo_start(inst_plan *plan, const char *root, const char *game_id, const char *dir, double now);
/* when a game's files are not in the install folder: where the game is sold, and the ways to get
 * its files there (GOG's setup file as it is first, where GOG sells it; then the installed game's
 * folders) into w1 and w2: their number */
const char *install_sold(const char *game_id);
int install_ways(const char *game_id, char *w1, size_t n1, char *w2, size_t n2);
/* where a game's music comes from, when it is not in the install folder; NULL for a game whose
 * music is not the install's (install.c's CDS and the music rules) */
const char *install_music_way(const char *game_id);

#endif
