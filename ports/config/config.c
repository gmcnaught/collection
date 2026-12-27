/* config.c - Pinedra Collection: the setup program on the Pinedra core. The
 * games with their state (installed, their data found, their size on the card) and the settings
 * Pinedra keeps for each (/media/fat/pinedra/settings/GAME.cfg, read by the game's run.sh through
 * settings.sh), Config's own settings (settings/config.cfg: the screen), those for every game and
 * Config (settings/all.cfg: a CRT's visible area), the system's state, and
 * where the games come from; a 3D scene behind the menus. A game's resolution is the one the game
 * keeps in its own configuration file once it has one (gamecfg.c: changed in its menu, or here).
 *
 *     config [--size WxH] [--root DIR] [--demo KEYS --capture DIR]
 *     config --sync-menu [--root DIR]
 *     config --error NAME STATUS LOG
 *
 * --sync-menu, the installer's, pinedra_setup.sh's and the daemon's: each game's shortcut into
 * MiSTer's menu or out of it by its data, as at every start, without a window. --error, the daemon's after a game ended on its own core with
 * a status other than 0: the game's name, how it ended (the shell's status), the log's last lines,
 * Back to the menu and Save a bug report (bugreport.sh, which the System page offers too).
 *
 * The screen: Auto without a setting: 1280 x 720 when the HDMI transmitter sees a display plugged in
 * and MiSTer.ini has no direct_video (which sends the core's analog picture out of the HDMI port, to a
 * CRT), else 640 x 480 (a 15 kHz CRT shows it whole, and many have nothing else; a layout of its own,
 * larger text); or 640 x 480, 960 x 540, 1024 x 768 or 1280 x 720 always. Below 600 lines the compact
 * layout (960 x 540's space is 1067 x 600 units).
 * --size sets a size whatever the setting says. The games' resolution is 640 x 480 without a
 * setting.
 *
 * A CRT's visible area: a 15 kHz TV hides the picture's edges (overscan), a game's
 * HUD with them. The setting (whole screen, 99 to 80 % in steps of 1) applies to 640 x 480, the
 * size the analog output shows 1:1 (other sizes are for HDMI and stay whole): a game at 640 x 480
 * runs at that size reduced, which the driver shows unscaled in the middle, black around it
 * (the driver's pinedra_area.h); the start script passes the reduced size (settings.sh), and
 * Config keeps the size a game saves itself reduced (area_games). Config's own window at 640 x 480
 * too, at once as the setting changes (pnd_gl_safe); while it is chosen a yellow frame marks the
 * picture's edges, which should all show (at another size a line says how to see it). The
 * resolutions shown are the screens'.
 *
 * The analog picture's position (core 0.9.0): the core moves its syncs, so the whole picture moves
 * on a CRT, HDMI stays; one setting for every game (settings/all.cfg crt_hpos, crt_vpos), which the
 * daemon writes at every core load (pinedrad.sh) and Config as it changes (pnd_gl_position), the
 * yellow frame shown meanwhile at any size.
 *
 * Keyboard and controllers (SDL's game controller: MiSTer's gamepad through the core): the arrows
 * or the d-pad move, Enter or A chooses, Escape or B goes back (to the Games page; Config is never
 * left from inside: another core is loaded from MiSTer's OSD), Page
 * Up/Down, Q/E or the shoulders change the page, P or Start plays the chosen game, F or Y switches
 * the pictures between all games and the installed ones (kept in settings/view.cfg; its hint names the
 * view shown, "Showing all" or "Showing installed only"). The hints name
 * the keyboard's keys, or the controller's buttons once it is used (kept in
 * settings/input.cfg), turning over one after the other at a change. Playing writes the
 * game (its directory and script) into /tmp/pinedra_next and leaves; launch.sh starts it.
 * --demo plays the keys of a comma-separated list (up, down, left, right, ok, back, prev, next,
 * play, view, wait, shot; pad and keys change the input at once, frame waits one frame instead of twelve,
 * fshot one frame, then a shot) at a fixed pace and writes a PPM file into --capture's DIR at each
 * "shot" and "fshot".
 */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <GL/gl.h>
#include <ctype.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <ftw.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/statvfs.h>
#include <time.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include "art.h"
#include "gdrom.h"
#include "gamecfg.h"
#include "ghrel.h"
#include "hz.h"
#include "res.h"
#include "pinedra_area.h"                 /* the driver's (the runtime's include/) */
#include "install.h"
#include "music.h"
#include "addons.h"
#include "bgcheck.h"
#include "storage.h"
#include "scene.h"
#include "season.h"
#include "ui.h"
#include "clock.h"
#include "padnames.h"

static const char *root = "/media/fat/pinedra";

#ifndef CONFIG_VERSION
#define CONFIG_VERSION "dev"            /* Config's own version (ports/config/VERSION, SemVer): build.sh */
#endif

/* ---- the games ----------------------------------------------------------------------------- */

/* the games' sizes, by their pixels; 640 x 360 and 960 x 540 (a third and a half of 1080p, half of
 * 720p: whole multiples on HDMI), and since Collection 0.16.0 their 4:3
 * kin, pillarboxed, by the HDMI mode MiSTer.ini's video_mode sends (MiSTer's default 720p):
 * 480 x 360 (3 x 3 on 1080p, 2 x 2 on 720p), 720 x 540 and 1440 x 1080 (2 x 2 and 1 x 1 on 1080p),
 * 960 x 720 (1 x 1 on 720p) */
#define NRES 12
#define RES_DEF 2                       /* 640 x 480 without a setting: a 15 kHz CRT shows it whole */
static const char *RES[NRES] = { "480x360", "640x360", "640x480", "720x540", "800x600", "960x540", "960x720",
                                 "1024x768", "1280x720", "1280x1024", "1440x1080", "1920x1080" };

typedef struct {
    const char *id, *name, *dir, *script, *engine, *port;
    const char *data[3], *kind[3];  /* the data's alternatives, first found counts, and what it is */
    const char *size_dir;           /* what counts as the game's size ("" the whole directory) */
    const char *needs;              /* where the data goes, when it is missing */
    const char *base;               /* a mission pack's game (its id), whose full game it needs */
    const char *music;              /* where its music lies (folders, ',' between): Config offers it */
} game;

static const game GAMES[] = {
    { "quake", "Quake", "quake", "run", "quakespasm", "QuakeSpasm 0.97.0",
      { "id1/pak1.pak", "id1/pak0.pak" }, { "Full game", "Shareware episode" }, "id1",
      "id1/pak0.pak and pak1.pak", NULL, "id1/music" },
    { "armagon", "Quake Armagon", "quake", "armagon", "quakespasm", "QuakeSpasm 0.97.0",
      { "hipnotic/pak0.pak" }, { "Mission pack" }, "hipnotic", "hipnotic/pak0.pak", "quake", "hipnotic/music" },
    { "dissolution", "Quake Dissolution", "quake", "dissolution", "quakespasm", "QuakeSpasm 0.97.0",
      { "rogue/pak0.pak" }, { "Mission pack" }, "rogue", "rogue/pak0.pak", "quake", "rogue/music" },
    { "q2", "Quake II", "q2", "run", "quake2", "Yamagi Quake II 8.60",
      { "baseq2/pak0.pak", "q2demo/pak0.pak" }, { "Full game", "Demo" }, "baseq2", "baseq2/pak0.pak", NULL,
      "music,baseq2/music" },
    { "reckoning", "Q2 Reckoning", "q2", "reckoning", "quake2", "Yamagi Quake II 8.60",
      { "xatrix/pak0.pak" }, { "Mission pack" }, "xatrix", "xatrix/pak0.pak", "q2", NULL },
    { "groundzero", "Q2 Ground Zero", "q2", "groundzero", "quake2", "Yamagi Quake II 8.60",
      { "rogue/pak0.pak" }, { "Mission pack" }, "rogue", "rogue/pak0.pak", "q2", NULL },
    { "q3", "Quake III Arena", "q3", "run", "ioquake3", "ioquake3",
      { "baseq3/pak0.pk3", "demoq3/pak0.pk3" }, { "Full game", "Demo" }, "", "baseq3/pak0.pk3", NULL, NULL },
    { "teamarena", "Q3 Team Arena", "q3", "teamarena", "ioquake3", "ioquake3",
      { "missionpack/pak0.pk3" }, { "Expansion" }, "missionpack", "missionpack/pak0.pk3", "q3", NULL },
    { "doom", "Doom", "doom", "run", "prboom-plus", "PrBoom+ 2.6.66",
      { "doom.wad", "shareware/doom1.wad" }, { "Full game", "Shareware episode" }, "", "doom.wad", NULL, NULL },
    /* Doom II and Final Doom's two games: games of their own on the same engine, each one's data in
     * a folder of its own beside Doom's */
    { "doom2", "Doom II", "doom", "doom2", "prboom-plus", "PrBoom+ 2.6.66",
      { "doom2/doom2.wad" }, { "Full game" }, "doom2", "doom2/doom2.wad", NULL, NULL },
    { "plutonia", "Doom Plutonia", "doom", "plutonia", "prboom-plus", "PrBoom+ 2.6.66",
      { "plutonia/plutonia.wad" }, { "Full game" }, "plutonia", "plutonia/plutonia.wad", NULL, NULL },
    { "tnt", "Doom TNT", "doom", "tnt", "prboom-plus", "PrBoom+ 2.6.66",
      { "tnt/tnt.wad" }, { "Full game" }, "tnt", "tnt/tnt.wad", NULL, NULL },
    /* Hexen, its expansion and Heretic: three games on one engine, as Doom's; the expansion's and
     * Heretic's data in folders of their own beside Hexen's */
    { "hexen", "Hexen", "hexen", "run", "dsda-doom", "dsda-doom 0.25.6",
      { "hexen.wad" }, { "Full game" }, "", "hexen.wad", NULL, NULL },
    { "deathkings", "Hexen Deathkings", "hexen", "deathkings", "dsda-doom", "dsda-doom 0.25.6",
      { "deathkings/hexdd.wad" }, { "Expansion" }, "deathkings", "deathkings/hexdd.wad", "hexen", NULL },
    { "heretic", "Heretic", "hexen", "heretic", "dsda-doom", "dsda-doom 0.25.6",
      { "heretic/heretic.wad", "heretic/shareware/heretic1.wad" }, { "Full game", "Shareware episode" }, "heretic",
      "heretic/heretic.wad", NULL, NULL },
    { "duke3d", "Duke Nukem 3D", "duke3d", "run", "eduke32", "EDuke32 2018-02-15",
      { "DUKE3D.GRP", "shareware/DUKE3D.GRP" }, { "Full game", "Shareware episode" }, "", "DUKE3D.GRP", NULL, NULL },
    { "openlara", "Tomb Raider", "openlara", "run", "OpenLara", "OpenLara",
      { "DATA/LEVEL1.PHD" }, { "Full game" }, "", "DATA/ and FMV/ (the CD's folders)", NULL, NULL },
    /* Cave Story: freeware, Get the game downloads it (install.c's DEMOS); run.sh takes the
     * music, sounds and stages out of its program at the first start */
    { "cavestory", "Cave Story", "cavestory", "run", "nxengine-evo", "NXEngine-evo 2.6.5",
      { "Doukutsu.exe" }, { "Freeware game" }, "", "Doukutsu.exe and data/ (the freeware's folder CaveStory)", NULL, NULL },
    /* gibletto's ports of two NAOMI games, byte-matching decompilations (0.21.0, with his permission),
     * carried as he releases them (his packages as they are), downloaded from his GitHub when the game is
     * installed, so that his downloads count them: the package's DIR holds only his release's address and
     * SHA-256 (source.txt), his setup installs it (MiSTer.ini's section with it, the player asked first:
     * main_setup), his own MiSTer main starting the game (script "main": the daemon starts none). Their
     * data where his launchers look for it, games/DIR (main_versions), several versions each (the Version
     * row) */
    { "mvc2", "Marvel vs. Capcom 2", "mvc2", "main", "source.txt", "gibletto's port",
      { NULL }, { "Arcade or Dreamcast" }, "", "mvsc2.zip or your USA disc's image", NULL, NULL },
    { "cvs2", "Capcom vs. SNK 2", "cvs2", "main", "source.txt", "gibletto's port",
      { NULL }, { "Arcade or Dreamcast" }, "", "gdl-0007a.chd with cvs2gd.zip, or your Japanese disc's image",
      NULL, NULL },
    /* hust's port of Treasure's NAOMI shooter, its C turned back from the game's machine code, carried as
     * gibletto's are (its author's release, downloaded from its archive.org item at the install: source.txt; its
     * own setup and MiSTer main). One version, the arcade game's: no Version row (main_set) */
    { "ikaruga", "Ikaruga", "ikaruga", "main", "source.txt", "hust's port",
      { NULL }, { "Arcade" }, "", "gdl-0010.chd with ikaruga.zip", NULL, NULL },
    /* hust's port of G.Rev's NAOMI shooter, as his Ikaruga */
    { "underdefeat", "Under Defeat", "underdefeat", "main", "source.txt", "hust's port",
      { NULL }, { "Arcade" }, "", "gdl-0035.chd with undefeat.zip", NULL, NULL },
    /* kimchiman52's ports */
    { "th06", "Touhou 6", "th06", "main", "source.txt", "kimchiman52's port",
      { NULL }, { "PC" }, "", "the six .DAT files and the bgm folder of Touhou 6 v1.02h", NULL, NULL },
    { "th07", "Touhou 7", "th07", "main", "source.txt", "kimchiman52's port",
      { NULL }, { "PC" }, "", "th07.dat and thbgm.dat of Touhou 7 v1.00b", NULL, NULL },
    { "animalcrossing", "Animal Crossing", "animalcrossing", "main", "source.txt", "kimchiman52's port",
      { NULL }, { "GameCube" }, "", "your USA disc's image (GAFE01), .iso or .gcm", NULL, NULL },
    /* Paolo Martella's OpenGL demo of 2001, its twelve scenes in a loop (ports/glexcess; 0.25.0,
     * treated like any other title): Get the game downloads its textures and its soundtrack from its
     * own site (install.c's DEMOS) into its data folder */
    { "glexcess", "GLExcess", "glexcess", "run", "glexcess", "GLExcess 1.0",
      { "data/logoxs.raw" }, { "Free download" }, "", "data/ (the demo's textures) from glexcess.com", NULL, NULL },
    /* wermy's Super Geometry Dust for the OpenPandora handheld, in Turbochop's port (0.29.0). His release
     * as it is, as gibletto's games: the package names it (ports/super-geometry-dust, source.txt), Get the
     * game downloads it from his GitHub and runs his setup (ext_setup), which installs the game into its
     * data folder on the SD card; the package's run.sh starts his */
    { "super-geometry-dust", "Super Geometry Dust", "super-geometry-dust", "run", "source.txt", "Turbochop's port",
      { "SuperGeometryDust-pinedra" }, { "Free download" }, "", "Turbochop's release, from GitHub", NULL, NULL },
    { "abuse", "Abuse", "abuse", "run", "abuse-full", "Abuse 1.0.9",
      { "abuse.lsp", "data/abuse.lsp" }, { "Full game", "Full game" }, "",
      "abuse.lsp and the rest of the 1.0.9 game files", NULL, NULL },
    /* Eclipse Software's Tyrian (1995), freeware since 2004 (2.1): Get the game downloads it (install.c's
     * DEMOS), and Tyrian 2000's files work too. OpenTyrian plays it (ports/tyrian) */
    { "tyrian", "Tyrian", "tyrian", "run", "opentyrian", "OpenTyrian",
      { "tyrian1.lvl" }, { "Freeware game" }, "", "tyrian1.lvl and the rest of the freeware's folder tyrian21", NULL, NULL },
    /* Sergio Duarte's 3dfx screensaver of 1997 (ports/voodoo-lights Get the game downloads its five textures, the original's .3df
     * files, from discmaster.textfiles.com's copy of the CD it came on (install.c's DEMOS) into textures/ */
    { "voodoo-lights", "Voodoo Lights", "voodoo-lights", "run", "voodoo-lights", "Voodoo Lights (1997)",
      { "textures/title.3df" }, { "Free download" }, "", "textures/ (the original's .3df files) from discmaster.textfiles.com",
      NULL, NULL },
    /* Relic's Homeworld (1999) through Gardens of Kadesh, the HomeworldSDL fork (ports/homeworld): the
     * English game's three files, the player's own (the Homeworld Remastered Collection's classic game,
     * or a CD version at 1.05 with its Update.big), Homeworld.big under that name (install.c) */
    { "homeworld", "Homeworld", "homeworld", "run", "homeworld", "Gardens of Kadesh",
      { "Homeworld.big" }, { "Full game" }, "", "Homeworld.big, HW_Comp.vce and HW_Music.wxd (and Movies/ for the cutscenes)",
      NULL, NULL },
    { "mdk", "MDK", "mdk", "run", "mdk", "MDK SDL",
      { "TRAVERSE/TRAVSPRT.BNI" }, { "Full game" }, "", "TRAVERSE, FALL3D, STREAM and MISC from MDK", NULL, NULL },
    { "pilotwings64", "Pilotwings 64", "pilotwings64", "run", "pilotwings64", "Turbochop's native port",
      { "pilotwings64.rom" }, { "USA" }, "", "Your USA cartridge dump (.z64, .v64 or .n64)", NULL, NULL },
    /* Q Entertainment's Lumines and Lumines II (PSP, 2004 and 2006), Tourniquet's ports: the games' own programs, decompiled
     * and built for the ARM, drawn through the driver. The folders hold the start script and the pin of the ports' release
     * (source.txt), unpacked into port/; the player's disc image goes into the data folder (install.c's LUMINES).
     * The unlocks are the games' own lines in MiSTer's OSD (osd.txt) */
    { "lumines", "Lumines", "lumines", "run", "port/lumines", "Tourniquet's port",
      { "lumines.iso", "lumines.cso" }, { "USA", "USA" }, "", "Your PSP disc's image (ULUS10002), .iso or .cso", NULL, NULL },
    { "lumines2", "Lumines II", "lumines2", "run", "port/lumines2", "Tourniquet's port",
      { "lumines2.iso", "lumines2.cso" }, { "USA", "USA" }, "", "Your PSP disc's image (ULUS10183), .iso or .cso", NULL, NULL },
    { "darkforces", "Dark Forces", "darkforces", "run", "darkforces-mister", "The Force Engine",
      { "DARK.GOB" }, { "Full game" }, "", "Four GOB files and the LFD folder from Dark Forces", NULL, NULL },
    /* Sega's Crazy Taxi, the arcade game and the Dreamcast game, each the game's own program built to run on the
     * ARM and drawn by the Pinedra SPEC VR2 core (CORE_FILES), not by the driver (0.44.0). Pinedra's ports, laid out
     * as Pinedra's own titles are: the package's folder holds the start script and the pins of the ports' releases
     * (source.txt, a line a package: "URL SHA256 SIZE unpack FOLDER"), pinedra_engine.py fetches the programs from the
     * ports' repositories with the game's engine and unpacks them beside (pin_ok), the player's own files go into the
     * data folder as they are (install.c) and the folder's prepare.sh makes what a program reads from them. No setup of a
     * port's, no main of its own, no MiSTer.ini section. One entry for both (0.44.1): each version's files in a
     * folder of its own in the data folder, arcade/ and dc/, and a Version row on its page (VR2_VERS) */
    { "crazytaxi", "Crazy Taxi", "crazytaxi", "run", "arcade/crzytaxi", "Crazy Taxi for the SPEC VR2 core",
      { "arcade/crzytaxi.zip", "dc/1ST_READ.BIN", "dc/disc" }, { "Arcade (NAOMI)", "Dreamcast", "Dreamcast" }, "",
      "crzytaxi.zip and naomi.zip, or your European Dreamcast disc's image", NULL, NULL },
    /* Takumi's Giga Wing 2 (Capcom, NAOMI, 2000), the arcade game's own program turned back into C and built to run on
     * the ARM, drawn by the Pinedra SPEC VR2 core (CORE_FILES). Tourniquet's port, laid out as Crazy Taxi's arcade
     * game: the pin of the port's release in source.txt, unpacked into port/ (pin_ok), the player's gwing2.zip in the
     * data folder as it is (install.c) and the folder's prepare.sh checks it. One version: no Version row */
    { "gigawing2", "Giga Wing 2", "gigawing2", "run", "port/gw2", "Tourniquet's port for the SPEC VR2 core",
      { "gwing2.zip" }, { "Arcade (NAOMI)" }, "", "gwing2.zip, as MAME names it", NULL, NULL },
    /* Psikyo's Zero Gunner 2 (NAOMI, 2001), Tourniquet's port too, laid out as Giga Wing 2 */
    { "zerogunner2", "Zero Gunner 2", "zerogunner2", "run", "port/zg2", "Tourniquet's port for the SPEC VR2 core",
      { "zerogu2.zip" }, { "Arcade (NAOMI)" }, "", "zerogu2.zip, as MAME names it", NULL, NULL },
    /* Sammy's and SNK Playmore's The King of Fighters Neowave (Atomiswave, 2004), Tourniquet's port too, laid out as
     * Giga Wing 2. Its package brings no libraries: it runs with Pinedra's */
    { "kofneowave", "KOF Neowave", "kofneowave", "run", "port/kofnw", "Tourniquet's port for the SPEC VR2 core",
      { "kofnw.zip" }, { "Arcade (Atomiswave)" }, "", "kofnw.zip, as MAME names it", NULL, NULL },
    /* MileStone's Chaos Field (NAOMI, 2004), hust's port for the SPEC VR2 core, laid out as Crazy Taxi is: the
     * package's folder holds the start script and the pin of the port's release on its archive.org item (source.txt,
     * "URL SHA256 SIZE unpack"), pinedra_engine.py fetches the program and unpacks it beside, the player's dump of
     * the GD-ROM goes into the data folder as it is (install.c) and the folder's prepare.sh makes what the program
     * reads from it (data/). No setup of the port's, no main of its own, no MiSTer.ini section. One version: no
     * Version row. The data's alternatives: the files once made (the GD-ROM is not needed after that), else the
     * GD-ROM */
    { "chaosfield", "Chaos Field", "chaosfield", "run", "chaosfield-vr2", "hust's port for the SPEC VR2 core",
      { "data/main.bin", "gdl-0025.chd" }, { "Arcade (NAOMI)", "Arcade (NAOMI)" }, "",
      "gdl-0025.chd and cfield.zip, as MAME names them", NULL, NULL },
    /* G.rev's Border Down (NAOMI, 2003), hust's port too, laid out as Chaos Field */
    { "borderdown", "Border Down", "borderdown", "run", "borderdown-vr2", "hust's port for the SPEC VR2 core",
      { "data/main.bin", "gdl-0023a.chd" }, { "Arcade (NAOMI)", "Arcade (NAOMI)" }, "",
      "gdl-0023a.chd and bdrdown.zip, as MAME names them", NULL, NULL },
    /* Sega's Virtua Tennis 2 (NAOMI GD-ROM, 2001), Tourniquet's port too, laid out as Giga Wing 2: the pin of the
     * port's release in source.txt, unpacked into port/. The player's dump of the GD-ROM goes into the data folder as
     * it is (install.c), and the folder's prepare.sh has the program make what it reads from it (vt2.dec). One
     * version: no Version row. The data's alternatives: the file once made (the GD-ROM is not needed after that), else
     * the GD-ROM */
    { "virtuatennis2", "Virtua Tennis 2", "virtuatennis2", "run", "port/vt2", "Tourniquet's port for the SPEC VR2 core",
      { "vt2.dec", "gds-0015a.chd" }, { "Arcade (NAOMI)", "Arcade (NAOMI)" }, "",
      "gds-0015a.chd and vtennis2.zip, as MAME names them", NULL, NULL },
    /* Sega's Virtua Fighter 4: Final Tuned (NAOMI 2 GD-ROM, 2004), Tourniquet's port too, laid out as Virtua Tennis 2.
     * The folder's prepare.sh makes the game's image and, from it, the models with fewer triangles (Detail). Its package
     * brings a MiSTer main for the game's options on the OSD (osd_main). No colon in the name: it is a file's too */
    { "virtuafighter4", "Virtua Fighter 4 FT (Pinedra Edition)", "virtuafighter4", "run", "port/vf4", "Tourniquet's re-spin of djanice1980's decompilation project for the SPEC VR2 core",
      { "vf41_s.dec", "gds-0036f.chd" }, { "Arcade (NAOMI 2)", "Arcade (NAOMI 2)" }, "",
      "gds-0036f.chd and vf4tuned.zip, as MAME names them", NULL, NULL },
    /* Capcom's Power Stone 2 (Dreamcast, 2000), kimchiman52's port for the SPEC VR2 core, laid out as Chaos Field: the
     * package's folder holds the start script and the pin of the port's release (source.txt, "URL SHA256 SIZE
     * unpack"), pinedra_engine.py fetches the program and unpacks it beside, the player's disc image goes into disc/
     * of the data folder (install.c) and the folder's prepare.sh takes the disc's files out of it (data/). No setup
     * of the port's, no main of its own, no MiSTer.ini section. One version: no Version row. The data's
     * alternatives: the disc's files once made (the image is not needed after that), else the image */
    { "powerstone2", "Power Stone 2", "powerstone2", "run", "powerstone2", "kimchiman52's port for the SPEC VR2 core",
      { "data/1ST_READ.BIN", "disc" }, { "Dreamcast", "Dreamcast" }, "",
      "your USA Dreamcast disc's image (T-1211N, version 1.000)", NULL, NULL },
    /* Locomalito's Maldita Castilla (2012, freeware) through gmloader-next (ports/maldita), on Pinedra GPU's core with
     * the OpenGL ES 2 profile (CORE_FILES): game.droid, which Get the game takes from the game's MiSTer release
     * (install.c) with mygame.apk, the game's Android build, for its picture (art.c); its saves beside them. The
     * program and GameMaker's runner are in pinedra/gmloader, which Cursed Castilla shares (shared.txt) */
    { "maldita", "Maldita Castilla", "maldita", "run", "../gmloader/gmloader", "gmloader-next",
      { "game.droid" }, { "Freeware game" }, "", "game.droid and mygame.apk (Get the game downloads them)", NULL, NULL },
    /* Cursed Castilla (Maldita Castilla EX; Locomalito and Abylight, 2016, sold) through gmloader-next
     * (ports/cursedcastilla), on the same core: the player's own data of the Steam version, data.win of the one build
     * the port knows, which its run.sh makes game.droid from at the first start, or game.droid made already
     * (install.c). The saves lie beside the data */
    { "cursedcastilla", "Cursed Castilla", "cursedcastilla", "run", "../gmloader/gmloader", "gmloader-next",
      { "game.droid", "data.win" }, { "Steam version", "Steam version" }, "",
      "data.win from your Steam copy (depot 534291, manifest 8142126060031850682)", NULL, NULL },
    /* sukoshi1507's Sunstreak (2026), their own racing game for the browser in their native port (ports/sunstreak).
     * Its picture's size is fixed when it is compiled: two programs of the same source, one entry. The Resolution
     * row picks the program (run.sh): a 16:9 size the one drawn at 640 x 360, any other the one drawn at 320 x 200
     * in 4:3, so the picture fills the screen either way, and the row offers one size for each (res_ok). Get the
     * game takes both editions' files from the port's release (install.c's DEMOS), each into a folder of its own,
     * sd/ and hd/; the scores beside them are both editions' */
    { "sunstreak", "Sunstreak", "sunstreak", "run", "sunstreak", "sukoshi1507's port 1.0.1",
      { "sd/game.dat.gz" }, { "Free download" }, "", "the folders sd/ and hd/ (Get the game downloads them)", NULL,
      NULL },
    /* Zapposh's Donut Dodo, the RetroPie Edition, through Godot 3.5.2 with FRT (ports/donutdodo), on Pinedra GPU's core
     * with the OpenGL ES 2 profile (CORE_FILES): the player's own DonutDodo.pck, of the one version the port knows
     * (install.c) */
    { "donutdodo", "Donut Dodo", "donutdodo", "run", "donutdodo", "gmcnaught's port (Godot 3.5.2)",
      { "DonutDodo.pck" }, { "RetroPie Edition" }, "", "DonutDodo.pck from your copy of the RetroPie Edition", NULL, NULL },
    /* Cash Cow DX through Godot 4.3 with the port's changes (ports/cashcowdx): the player's own CashCowDX.pck of the
     * GOG release or of Steam's, of the one version the port knows (install.c) */
    { "cashcowdx", "Cash Cow DX", "cashcowdx", "run", "cashcowdx", "gmcnaught's port (Godot 4.3)",
      { "CashCowDX.pck" }, { "Full game" }, "", "CashCowDX.pck from your copy, GOG's or Steam's", NULL, NULL },
    /* Undertale (Toby Fox, 2015, sold) through gmloader-next (ports/undertale), on the same core, with the GameMaker
     * runner of its own version (in its package): the player's own data of the Windows or the Linux version,
     * data.win or game.unx with the music files (*.ogg) beside it. Its run.sh names the data game.droid and packs
     * the music into the runner's file, undertale.apk, at the first start (install.c). The saves lie beside the data */
    { "undertale", "Undertale", "undertale", "run", "../gmloader/gmloader", "gmloader-next",
      { "game.droid", "data.win", "game.unx" }, { "Steam or GOG version", "Steam or GOG version", "Steam or GOG version" },
      "", "data.win (the Linux version's game.unx) and the *.ogg files beside it, from your copy", NULL, NULL },
#ifdef PND_OVERLAY
#include "overlay/config_games.inc"
#endif
};
/* a game's core: the shared one (config/Pinedra Collection.rbf, 0.13.0) under this name, its shortcut's
 * setname: what MiSTer.ini's sections match, its settings' and controller maps' names: p_ and the
 * game's name (0.10.0: other cores' names collided with the games', as Quake's did; the p_ is not
 * shown in Collection), but where this table names another */
static const struct { const char *id, *core; } CORE_NAMES[] = {
    /* gibletto's ports: his shortcuts' setname, the name his MiSTer.ini section and main go by */
    { "mvc2", "MVC2 Pinedra" }, { "cvs2", "CVS2 Pinedra" },
    /* hust's Ikaruga: the setname its setup's MiSTer.ini section has for its program on the SPEC VR2 core (from its
     * 0.5; "Ikaruga Pinedra" is its program on Pinedra GPU, which its own entry under _Other still starts) */
    { "ikaruga", "Ikaruga VR2" },
    /* the title is longer than the name MiSTer keeps for a core */
    { "virtuafighter4", "p_Virtua Fighter 4 FT" },
    /* hust's Under Defeat: the same, its setup's [Under Defeat VR2] (from its 0.4) */
    { "underdefeat", "Under Defeat VR2" },
    /* kimchiman52's ports: their shortcuts' setname, as their setups' MiSTer.ini sections name them */
    { "th06", "TH06" }, { "th07", "TH07" }, { "animalcrossing", "ACGC" },
#ifdef PND_OVERLAY
#include "overlay/config_core_names.inc"
#endif
};
/* ---- the games on Pinedra GPU's other core ------------------------------------------------------
 * A game written for OpenGL ES 2 (or desktop OpenGL 2.1 through Mesa) runs on the core
 * with the OpenGL ES 2 profile, es2core/Pinedra ES2.rbf, a core of its own beside the shared one: its
 * programmable shaders do not fit into the same FPGA. Its shortcut loads that core under the game's
 * name, as the others load the shared one (the daemon starts the game by the name alike, cores.txt's
 * fourth field naming the core). One clock, 100 MHz; a game whose core is missing is not in MiSTer's
 * menu */
#define ES2_CORE "es2core/Pinedra ES2"  /* below root, without .rbf */
/* The Pinedra SPEC VR2 core (0.44.0) takes the command words of the Dreamcast's and NAOMI's graphics chip, for
 * games of those machines whose own program runs on the ARM. It lies in a folder its games share
 * (ports/launcher/shared.txt), so it comes with the first of them and not before */
#define VR2_CORE "vr2core/Pinedra SPEC VR2"
#define VR2_ADJUST_NAME "p_SPEC VR2 picture"    /* the name its adjust program is loaded under (cores.txt) */
static const struct { const char *id, *core; } CORE_FILES[] = {
    { "crazytaxi", VR2_CORE },
    { "gigawing2", VR2_CORE },
    { "zerogunner2", VR2_CORE },
    { "kofneowave", VR2_CORE },
    { "chaosfield", VR2_CORE },
    { "borderdown", VR2_CORE },
    { "ikaruga", VR2_CORE },            /* (these two with their own MiSTer main: main_vr2) */
    { "underdefeat", VR2_CORE },
    { "powerstone2", VR2_CORE },
    { "maldita", ES2_CORE },
    { "cursedcastilla", ES2_CORE },
    { "donutdodo", ES2_CORE },
    { "undertale", ES2_CORE },
    { "virtuatennis2", VR2_CORE },
    { "virtuafighter4", VR2_CORE },
#ifdef PND_OVERLAY
#include "overlay/config_core_files.inc"
#endif
    { NULL, NULL }                      /* the end (the table may have no game before it) */
};

#define CORE_PREFIX "p_"
/* a game's own core file (below root, without .rbf), NULL: the shared one */
static const char *core_file_of(int g)
{
    for (size_t i = 0; CORE_FILES[i].id; i++)
        if (!strcmp(GAMES[g].id, CORE_FILES[i].id))
            return CORE_FILES[i].core;
    return NULL;
}
static int main_game(int g);
/* a game on the SPEC VR2 core: the game's own program, which draws through that core and not through the driver.
 * Its page has Analog video alone: no window to size, no textures or frame rate of the driver's. Not a port with
 * its own MiSTer main (main_vr2), which is set up, started and shown as gibletto's are */
static int vr2_game(int g)
{
    const char *c = core_file_of(g);
    return c && !strcmp(c, VR2_CORE) && !main_game(g);
}
/* ... and hust's Ikaruga and Under Defeat: that core, with their own MiSTer main */
static int main_vr2(int g)
{
    const char *c = core_file_of(g);
    return c && !strcmp(c, VR2_CORE) && main_game(g);
}
/* A game on that core with two versions (0.44.1): one entry, each version's files in a folder of its own in the data
 * folder, and on its page the Version row of gibletto's ports (SET_VER_MVC2: Arcade, Dreamcast), which lists the
 * versions whose files are there. A row: the game, and for each of the row's values in its order up to two files of
 * the data folder that say the version is there. Crazy Taxi: the arcade game's ROM set in arcade/; the Dreamcast
 * disc's image in dc/disc, its files in dc/ once they are made (prepare.sh) */
static const struct { const char *id; const char *file[2][2]; const char *name[2], *need[2]; } VR2_VERS[] = {
    /* (name, need: a version as the install window calls it, and its files as a player has them, for the window's
     * text when the other version is there already, vr2_other) */
    { "crazytaxi", { { "arcade/crzytaxi.zip", NULL }, { "dc/1ST_READ.BIN", "dc/disc" } },
      { "arcade", "Dreamcast" },
      { "crzytaxi.zip and naomi.zip, as MAME names them, both",
        "the image of your own European disc, as a .chd, a .gdi with its tracks or a .cue with its .bins, with "
        "Crazy Taxi in its name" } },
};
static int vr2_two(int g)
{
    for (size_t i = 0; i < sizeof VR2_VERS / sizeof VR2_VERS[0]; i++)
        if (!strcmp(GAMES[g].id, VR2_VERS[i].id))
            return (int)i;
    return -1;
}
static const char *core_of(int g)
{
    static char names[64][48];
    for (size_t i = 0; i < sizeof CORE_NAMES / sizeof CORE_NAMES[0]; i++)
        if (!strcmp(GAMES[g].id, CORE_NAMES[i].id))
            return CORE_NAMES[i].core;
    if (!names[g][0])
        snprintf(names[g], sizeof names[g], CORE_PREFIX "%s", GAMES[g].name);
    return names[g];
}

/* the name before 0.10.0: the game's own (the core table's) */
static const char *core_old(int g)
{
    for (size_t i = 0; i < sizeof CORE_NAMES / sizeof CORE_NAMES[0]; i++)
        if (!strcmp(GAMES[g].id, CORE_NAMES[i].id))
            return CORE_NAMES[i].core;
    return GAMES[g].name;
}
#define NGAMES ((int)(sizeof GAMES / sizeof GAMES[0]))

typedef struct {
    char pver[16];              /* the port's Pinedra version (DIR/VERSION, SemVer), "" none */
    char hver[16];              /* gibletto's ports: the version his setup put in games/DIR, "" none (an
                                   older one than pver: its page offers the update, 0.26.0) */
    int installed;              /* the engine is there */
    int avail;                  /* in the release's list (pinedra/cores.txt): its engine comes with its game */
    int data;                   /* the first data alternative found, -1 none */
    int music;                  /* an .ogg in one of its music folders */
    _Atomic long long bytes;    /* the size, -1 while counting */
} gstate;
static gstate gs[NGAMES];
static void size_scan(int g);

/* the games page lists the games whose engine is there: a package with some of the games (Quake
 * II first) shows those, not the others as missing. sel is a place in this list */
static int shown[NGAMES], nshown;

static int exists(const char *dir, const char *rel)
{
    char p[1024];
    snprintf(p, sizeof p, "%s/%s/%s", root, dir, rel);
    return access(p, F_OK) == 0;
}

/* A game whose program is its own repository's release (0.44.0; DIR/source.txt: "URL SHA256 SIZE unpack", from
 * 0.44.1 a line a package and a fifth word, the folder of DIR it is unpacked into): pinedra_engine.py install
 * downloads the packages, unpacks them into DIR and writes DIR/pinned.txt last, the packages' SHA-256 (with a '+'
 * between them) and then each file they gave. pin_sha: what source.txt names, in that form, 0 for a folder without
 * such a pin. pin_state: 1 no pin, or the programs unpacked are the ones named. 0 none unpacked yet. -1 those of
 * another pin: an update of Pinedra's brought a new source.txt alone. pin_ok: not 0. A game with the programs of
 * the pin before is installed and starts with them, from MiSTer's menu too. The new ones are fetched while Pinedra
 * Collection runs, by itself and in the background (bgu_next): the player is not asked and nothing is offered,
 * no UPDATE and no button. Those are for the ports that their own setup installs (main_older). Until 0.46.3 a
 * pin other than the one unpacked made the game "not installed": the first release with a new pin would have
 * taken a game a player had installed out of MiSTer's menu */
static int pin_sha(const char *dir, char *sha, size_t n)
{
    char p[1024], line[1400], a[4][600];
    snprintf(p, sizeof p, "%s/%s/source.txt", root, dir);
    FILE *f = fopen(p, "r");
    if (!f)
        return 0;
    int found = 0;
    sha[0] = 0;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%599s %599s %599s %599s", a[0], a[1], a[2], a[3]) != 4 || strcmp(a[3], "unpack"))
            continue;
        size_t k = strlen(sha);
        snprintf(sha + k, n - k, "%s%.64s", found ? "+" : "", a[1]);
        found = 1;
    }
    fclose(f);
    return found;
}
static int pin_state(const char *dir)
{
    char p[1024], want[600], have[600] = "";
    if (!pin_sha(dir, want, sizeof want))
        return 1;
    snprintf(p, sizeof p, "%s/%s/pinned.txt", root, dir);
    FILE *f = fopen(p, "r");
    if (f) {
        if (fscanf(f, "%599s", have) != 1)
            have[0] = 0;
        fclose(f);
    }
    return !have[0] ? 0 : !strcasecmp(have, want) ? 1 : -1;
}
static int pin_ok(const char *dir) { return pin_state(dir) != 0; }
/* each game's pin_state as games_scan and an update's end found it (the pages read this, not the files), 1 for a
 * game whose program is not there: nothing of a pin before to bring up to date */
static int gpin[NGAMES];

/* each game's data folder (0.9.0): its own files and all it writes, apart from the
 * package's in root/DIR (the engine, its libraries, the scripts); settings/paths.cfg's data.DIR=,
 * else the games folder's DIR (paths section below). gdata: each game's, made by games_scan (the
 * threads read it) */
static const char *data_path(const char *dir);
static int data_offline(const char *dir, const char *path);
/* gibletto's ports (below, with the paths) */
static int main_dir(const char *dir);
static int ext_game(int g);
static int ver_cmp(const char *a, const char *b);
static unsigned main_versions(const char *id, const char *dir);
static const char *fat_base(void);
static int main_installed(const char *dir, const char *section, const char *pkgver);
static int main_older(int g);
static int main_newer(int g);
static const char *main_path(int g);
static char gdata[NGAMES][512];

/* the game's data folder not there: recorded (data.DIR=) on a drive not connected (a USB drive);
 * games_scan's */
static int ggone[NGAMES];
static int data_gone(int g) { return ggone[g]; }

/* a file of the game's data: in its data folder, or the package's (Quake II's demo) */
static int data_exists(int g, const char *rel)
{
    char p[1100];
    snprintf(p, sizeof p, "%.511s/%s", gdata[g], rel);
    return access(p, F_OK) == 0 || exists(GAMES[g].dir, rel);
}

/* an .ogg (any case) in one of the game's music folders */
static int music_here(int g)
{
    char list[128], p[1024];
    snprintf(list, sizeof list, "%s", GAMES[g].music ? GAMES[g].music : "");
    char *save;
    for (char *t = strtok_r(list, ",", &save); t; t = strtok_r(NULL, ",", &save)) {
        snprintf(p, sizeof p, "%.511s/%s", gdata[g], t);
        DIR *d = opendir(p);
        if (!d)
            continue;
        struct dirent *e;
        int r = 0;
        while (!r && (e = readdir(d)))
            r = !fnmatch("*.ogg", e->d_name, FNM_CASEFOLD);
        closedir(d);
        if (r)
            return 1;
    }
    return 0;
}

/* the first line of a small file, "" without one */
static void first_line(const char *path, char *out, size_t n)
{
    out[0] = 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    if (!fgets(out, (int)n, f))
        out[0] = 0;
    out[strcspn(out, "\r\n")] = 0;
    fclose(f);
}

/* a part's version in the package's list, pinedra/VERSIONS ("core 0.7.0": the release scripts) */
static void versions_get(const char *part, char *out, size_t n)
{
    char p[1024], line[64];
    out[0] = 0;
    snprintf(p, sizeof p, "%s/VERSIONS", root);
    FILE *f = fopen(p, "r");
    if (!f)
        return;
    size_t k = strlen(part);
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, part, k) && line[k] == ' ') {
            snprintf(out, n, "%.31s", line + k + 1);       /* a version: short */
            break;
        }
    }
    fclose(f);
}

/* the release's games: pinedra/cores.txt's lines "CORE|DIR|SCRIPT" (the package's: a game whose
 * engine is not installed is still offered, and its engine installed with its game: none by default,
 * an engine is installed when a game's demo or full data is) */
static int in_release(int g)
{
    char p[1100], line[256], want[160];
    snprintf(p, sizeof p, "%s/cores.txt", root);
    snprintf(want, sizeof want, "|%s|%s", GAMES[g].dir, GAMES[g].script);
    FILE *f = fopen(p, "r");
    int found = 0;
    while (f && !found && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *bar = strchr(line, '|');
        /* (a fourth field: the game's own core file, pinedrad.sh's own_core) */
        found = line[0] != '#' && bar && !strncmp(bar, want, strlen(want)) && (!bar[strlen(want)] || bar[strlen(want)] == '|');
    }
    if (f)
        fclose(f);
    return found;
}

static unsigned gmask[NGAMES];          /* gibletto's ports: the versions whose data is there (main_versions) */
/* ... and a two-version game's on the SPEC VR2 core (VR2_VERS): bit k, the Version row's value k */
static unsigned vr2_versions(int g)
{
    int t = vr2_two(g);
    unsigned m = 0;
    char p[1100];
    for (int k = 0; t >= 0 && k < 2; k++)
        for (int f = 0; f < 2 && VR2_VERS[t].file[k][f]; f++) {
            snprintf(p, sizeof p, "%.511s/%s", gdata[g], VR2_VERS[t].file[k][f]);
            if (access(p, F_OK) == 0)
                m |= 1u << k;
        }
    return m;
}
/* gibletto's ports: his latest release on GitHub (gl_thread): its version, address, SHA-256 and size, whether
 * or not it is newer than the one Pinedra carries, and his notes for it (gh_body: Markdown, NULL for none);
 * NULL until GitHub has answered. The check asks again while Collection runs (0.32.1) and puts a newer
 * release in place with one store: the page reads a record whole (gl_of), and a record once put in place
 * stays as it is and is never freed (a few hundred bytes a release) */
typedef struct {
    gh_asset a;
    char *notes;
} gl_rel;
static _Atomic(gl_rel *) gl_cur[NGAMES];
/* Settings, General, Check for updates (0.34.0): Off asks GitHub nothing and uses no answer (gl_of: none), so no
 * UPDATE and no Update; gl_kick: turned On again, asked at once */
static _Atomic int gl_off, gl_kick;
static const gl_rel *gl_of(int g) { return atomic_load(&gl_off) ? NULL : atomic_load(&gl_cur[g]); }
static int data_free(int g);
static void shown_build(void);
static int games_gen;                   /* games_scan's count: the music player looks again after one */
static void games_scan(void)
{
    games_gen++;
    /* (nshown as it is: shown_build reads the selection's game from the list before it builds it
     * anew; set to 0 here, every scan, an install's too, took the selection to the first game,
     * Quake, whose details showed for a moment as the game just installed launched) */
    for (int i = 0; i < NGAMES; i++) {
        char p[1024];
        snprintf(p, sizeof p, "%s/%s/VERSION", root, GAMES[i].dir);
        first_line(p, gs[i].pver, sizeof gs[i].pver);
        gs[i].installed = exists(GAMES[i].dir, GAMES[i].engine) && pin_ok(GAMES[i].dir);
        gpin[i] = gs[i].installed ? pin_state(GAMES[i].dir) : 1;
        gs[i].avail = in_release(i);
        snprintf(gdata[i], sizeof gdata[i], "%s", data_path(GAMES[i].dir));
        ggone[i] = data_offline(GAMES[i].dir, gdata[i]);
        gs[i].data = -1;
        for (int k = 0; k < 3 && GAMES[i].data[k]; k++)
            if (data_exists(i, GAMES[i].data[k])) {
                gs[i].data = k;
                break;
            }
        /* a data-free title's data (its settings) is made at its first start: there once it is installed */
        if (gs[i].data < 0 && data_free(i) && gs[i].installed)
            gs[i].data = 0;
        gs[i].music = music_here(i);
        if (main_game(i)) {
            /* gibletto's ports: set up by his setup (main_installed), their versions' data found */
            gs[i].installed = main_installed(GAMES[i].dir, core_of(i), gs[i].pver);
            gs[i].hver[0] = 0;
            snprintf(p, sizeof p, "%s/games/%s/MANIFEST", fat_base(), GAMES[i].dir);
            if (access(p, F_OK) == 0) {
                snprintf(p, sizeof p, "%s/games/%s/VERSION", fat_base(), GAMES[i].dir);
                first_line(p, gs[i].hver, sizeof gs[i].hver);
            }
            gmask[i] = main_versions(GAMES[i].id, GAMES[i].dir);
            gs[i].data = gmask[i] ? 0 : -1;
            ggone[i] = 0;
        }
        if (vr2_two(i) >= 0)
            gmask[i] = vr2_versions(i);  /* (its data is found as any game's: GAMES' alternatives) */
        if (ext_game(i)) {
            /* the release ext_setup installed (its note in the data folder; none: set up by hand, taken
             * as it is): older than the package's, Launch updates it (main_older) */
            snprintf(p, sizeof p, "%s/.pinedra-version", gdata[i]);
            first_line(p, gs[i].hver, sizeof gs[i].hver);
            if (gs[i].installed && gs[i].data >= 0 && gs[i].hver[0] && gs[i].pver[0] &&
                ver_cmp(gs[i].hver, gs[i].pver) < 0)
                gs[i].installed = 0;
        }
        atomic_store(&gs[i].bytes, -1);
        size_scan(i);
    }
    shown_build();
}

/* the game's engine can be had: there, or in the release */
static int engine_ok(int g) { return gs[g].installed || gs[g].avail; }

/* a title that needs no data to start (its data folder holds only what it makes itself): installed, its
 * data counts as there; in the release, Install on its page installs it (update_all's filter names it
 * only then). Like any other title, its data lives in a folder in games/pinedra, movable and deletable */
static int data_free(int g)
{
#ifdef PND_OVERLAY
#include "overlay/config_data_free.inc"
#endif
    (void)g;
    return 0;
}

/* a mission pack's game, -1 none: the pack plays only with that game's full data (its first
 * alternative), not with a demo or the shareware episode */
static int base_of(int i)
{
    for (int b = 0; GAMES[i].base && b < NGAMES; b++)
        if (strcmp(GAMES[b].id, GAMES[i].base) == 0)
            return b;
    return -1;
}

static int base_ok(int i)
{
    int b = base_of(i);
    return b < 0 || gs[b].data == 0;
}

static int ready(int i) { return gs[i].installed && gs[i].data >= 0 && base_ok(i); }   /* (a data-free title: games_scan) */

/* a game and its mission packs: the game's index */
static int family(int i)
{
    int b = base_of(i);
    return b >= 0 ? b : i;
}

/* ---- MiSTer's menu ------------------------------------------------------------------------- */

/* A game is in MiSTer's menu folder while it can be played, its engine and data there: a shortcut,
 * NAME.mgl, loads the shared core (config/Pinedra Config.rbf, where the package and the Downloader keep it)
 * under the game's core name (<setname>, 0.13.0; before, each game had a core file of its own in its
 * directory). Written at Config's start and after an install, removed when the data has gone. Pinedra
 * Collection's own shortcut, " Pinedra Config.mgl" (the space sorts it first), loads the same core under
 * its own name. The folder is made here, by pinedra_setup.sh's and the daemon's --sync-menu: update_all's
 * files alone put nothing into the menu that could not start. */
#define NOPT 32                         /* options a setting can have */
typedef struct {
    const char *label, *key, *help;
    int n, def;
    const char *opt[NOPT], *val[NOPT];
} setting;

/* ---- Pinedra's folders: settings/paths.cfg -----------------------------------------------------
 * menu=  the folder of MiSTer's menu that holds Pinedra's menu folder "_Pinedra Collection" ("_Pinedra GPU"
 *        until 0.32.0, renamed by cores_sync): one of the
 *        card's own top-level "_" folders (_Computer, _Other, ...), empty for the top level (0.9.0).
 *        The daemon, the installer and pinedra_setup.sh read the same line (the folder named
 *        there and missing: the top level) */
#define MENU_NAME "_Pinedra Collection"
#define OLD_MENU_NAME "_Pinedra GPU"         /* the folder's name until 0.32.0 */
static setting PSETTINGS[] = {
    { "Menu folder", "menu", "Where the Pinedra Collection folder sits in MiSTer's menu: at the top, or inside one of its "
      "folders. The game shortcuts and Pinedra Collection move along with it.", 1, 0, { "Top level" }, { "" } },
    /* games=: the drives there now, each one's games/pinedra (paths_options). "Default" since 0.11.7
     * (each game can be moved on its own, so this is only the default, and its help says so) */
    { "Default games folder", "games", "Where new installs go: games/pinedra on the SD card or on a USB drive. Each "
      "game can live somewhere else: Game files in its settings shows where, and Move relocates it. Changing this "
      "doesn't move any installed game.", 1, 0, { "SD card" }, { "" } },
};
#define NPSET ((int)(sizeof PSETTINGS / sizeof PSETTINGS[0]))
#define PSET_MENU 0
#define PSET_GAMES 1
static int psetv[NPSET];
static store stores[STORE_MAX];         /* the drives (storage.c), as paths_options found them */
static int nstores;

/* the folder MiSTer's menu shows: the card's top; a test tree's own (--root another than the card's:
 * the card's menu follows the card's games, and a test root without them once took them all out) */
static const char *menu_base(void)
{
    static char own[1100];
    if (strcmp(root, "/media/fat/pinedra")) {
        snprintf(own, sizeof own, "%s/menu", root);
        return own;
    }
    return "/media/fat";
}

static int name_cmp(const void *a, const void *b) { return strcasecmp((const char *)a, (const char *)b); }

/* the top of the card's data partition: /media/fat; a test tree's, the folder above its root */
static const char *fat_base(void)
{
    static char own[1100];
    if (!strcmp(root, "/media/fat/pinedra"))
        return "/media/fat";
    snprintf(own, sizeof own, "%s", root);
    char *sl = strrchr(own, '/');
    if (sl && sl != own)
        *sl = 0;
    return own;
}

/* a line KEY=VALUE of settings/paths.cfg, the last one; 0 none */
static int paths_raw(const char *key, char *out, size_t n)
{
    char p[1100], line[1200];
    size_t k = strlen(key);
    int found = 0;
    snprintf(p, sizeof p, "%s/settings/paths.cfg", root);
    FILE *f = fopen(p, "r");
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, key, k) && line[k] == '=') {
            snprintf(out, n, "%s", line + k + 1);
            found = 1;
        }
    }
    if (f)
        fclose(f);
    return found;
}

/* KEY=VALUE into settings/paths.cfg, in place of the line there (VALUE NULL: the line out); the
 * other lines kept */
/* the title line Config writes at the top of its settings files: "# Pinedra Collection:", "# Pinedra
 * Config:" before the name changed, which a file written by then still has */
#define TITLE_MARK "# Pinedra Collection:"
static int title_line(const char *line)
{
    return !strncmp(line, TITLE_MARK, strlen(TITLE_MARK)) || !strncmp(line, "# Pinedra Config:", 17);
}

static int paths_put(const char *key, const char *value)
{
    char dir[1100], p[1200], tmp[1300], line[1200];
    size_t k = strlen(key);
    snprintf(dir, sizeof dir, "%s/settings", root);
    mkdir(dir, 0755);
    snprintf(p, sizeof p, "%s/paths.cfg", dir);
    snprintf(tmp, sizeof tmp, "%s.new", p);
    FILE *in = fopen(p, "r"), *f = fopen(tmp, "w");
    if (!f) {
        if (in)
            fclose(in);
        return 0;
    }
    fprintf(f, TITLE_MARK " Pinedra's folders\n");     /* the title first, by today's name */
    while (in && fgets(line, sizeof line, in)) {
        if ((!strncmp(line, key, k) && line[k] == '=') || title_line(line))
            continue;
        fputs(line, f);
        if (!strchr(line, '\n'))
            fputc('\n', f);
    }
    if (in)
        fclose(in);
    if (value)
        fprintf(f, "%s=%s\n", key, value);
    int ok = fclose(f) == 0;
    unlink(p);
    return ok && rename(tmp, p) == 0;
}

/* the Menu folder row's places: the top, then the menu's own folders by name (not _@Favorites,
 * which MiSTer fills itself, nor Pinedra's) */
static void paths_options(void)
{
    static char names[NOPT][64];
    int k = 0;
    DIR *d = opendir(menu_base());
    struct dirent *e;
    while (d && (e = readdir(d)) && k < NOPT - 1) {
        char p[1300];
        struct stat st;
        if (e->d_name[0] != '_' || e->d_name[1] == '@' || !strcmp(e->d_name, MENU_NAME) || !strcmp(e->d_name, OLD_MENU_NAME)
            || strlen(e->d_name) >= 64)
            continue;
        snprintf(p, sizeof p, "%s/%s", menu_base(), e->d_name);
        if (stat(p, &st) != 0 || !S_ISDIR(st.st_mode))
            continue;
        snprintf(names[k++], sizeof names[0], "%s", e->d_name);
    }
    if (d)
        closedir(d);
    qsort(names, (size_t)k, sizeof names[0], name_cmp);
    for (int i = 0; i < k; i++) {
        PSETTINGS[PSET_MENU].val[1 + i] = names[i];
        PSETTINGS[PSET_MENU].opt[1 + i] = names[i] + 1;     /* "Computer" */
    }
    PSETTINGS[PSET_MENU].n = 1 + k;

    /* the Games folder's: each drive's games/pinedra, the SD card first; one saved that is on a drive
     * not connected now stays, named so */
    static char gval[STORE_MAX + 1][600], glab[STORE_MAX + 1][80];
    nstores = storage_scan(fat_base(), stores, STORE_MAX);
    int n = 0;
    for (int i = 0; i < nstores; i++, n++) {
        snprintf(gval[n], sizeof gval[n], "%.400s/games/pinedra", stores[i].mount);
        snprintf(glab[n], sizeof glab[n], "%s", stores[i].name);
        PSETTINGS[PSET_GAMES].val[n] = gval[n];
        PSETTINGS[PSET_GAMES].opt[n] = glab[n];
    }
    char saved[512];
    if (paths_raw("games", saved, sizeof saved)) {
        int found = 0;
        for (int i = 0; i < n; i++)
            found |= !strcmp(saved, gval[i]);
        if (!found && n <= STORE_MAX) {
            snprintf(gval[n], sizeof gval[n], "%.500s", saved);
            snprintf(glab[n], sizeof glab[n], "Not connected");
            PSETTINGS[PSET_GAMES].val[n] = gval[n];
            PSETTINGS[PSET_GAMES].opt[n] = glab[n];
            n++;
        }
    }
    PSETTINGS[PSET_GAMES].n = n;
}

/* the menu folder: in the folder chosen, or at the top */
static const char *menu_dir(void)
{
    static char p[1300];
    const char *e = getenv("PND_CORES"), *par = PSETTINGS[PSET_MENU].val[psetv[PSET_MENU]];
    if (e && *e)
        return e;
    if (par[0])
        snprintf(p, sizeof p, "%s/%s/%s", menu_base(), par, MENU_NAME);
    else
        snprintf(p, sizeof p, "%s/%s", menu_base(), MENU_NAME);
    return p;
}

/* the games folder: the Storage row's (Default games folder), the SD card's games/pinedra without one */
static const char *games_root(void)
{
    static char p[600];
    const char *v = PSETTINGS[PSET_GAMES].val[psetv[PSET_GAMES]];
    if (v && v[0])
        snprintf(p, sizeof p, "%s", v);
    else
        snprintf(p, sizeof p, "%s/games/pinedra", fat_base());
    return p;
}

/* ---- gibletto's ports (0.21.0) -------------------------------------------------------------- */

/* kimchiman52's three: their data is on the SD card only */
static int kimch_dir(const char *dir)
{
    return !strcmp(dir, "th06") || !strcmp(dir, "th07") || !strcmp(dir, "animalcrossing");
}

/* his games (GAMES' script "main"): installed by his own setup, started by his own MiSTer main; hust's
 * Ikaruga and Under Defeat the same way (their setups modelled on his), and kimchiman52's three */
static int main_dir(const char *dir)
{
    return !strcmp(dir, "mvc2") || !strcmp(dir, "cvs2") || !strcmp(dir, "ikaruga") || !strcmp(dir, "underdefeat") ||
           kimch_dir(dir);
}
static int main_game(int g) { return main_dir(GAMES[g].dir); }
/* hust's: their releases on archive.org (source.txt's address in their item). The pinned one alone: gl_thread asks
 * nothing for them, a newer one comes with a new pin (main_older) */
static int ia_dir(const char *dir) { return !strcmp(dir, "ikaruga") || !strcmp(dir, "underdefeat"); }

/* a port its author releases with his own setup, which Pinedra Collection runs (0.29.0: Turbochop's Super
 * Geometry Dust): the package names his release (DIR/source.txt: "URL SHA256 SIZE SETUP FATVAR"), Get the
 * game downloads it from his GitHub and runs SETUP out of it (ext_setup), which installs the game into
 * the selected games/pinedra/DIR. Move and Delete treat it as one game folder. */
static int ext_dir(const char *dir) { return !strcmp(dir, "super-geometry-dust"); }
static int ext_game(int g) { return ext_dir(GAMES[g].dir); }
/* Ports with their own MiSTer main still have fixed install paths. */
static int no_move(int g) { return main_game(g); }

/* a game's versions, as his shortcuts name them to his main (<file path>: --arcade, --dc), and the
 * files that tell each is there, in a folder below games/DIR, as his launchers look for them
 * (games/mvc2/mvc2-pinedra, games/cvs2/cvs2-pinedra): any one of the names between '|', each of the groups
 * between '&' */
#define KOUMAKYOU "\xe7\xb4\x85\xe9\xad\x94\xe9\x83\xb7"   /* Touhou 6's Japanese name, Koumakyou, in UTF-8 */
typedef struct { const char *id, *label, *path, *dir, *files; } main_ver;
static const main_ver MAIN_VERS[] = {
    { "mvc2", "Arcade", "arcade", "roms/mvsc2", "mvsc2.bin|mvsc2.zip|epr-23085a.ic11" },
    { "mvc2", "Arcade", "arcade", "roms", "mvsc2.zip" },
    { "mvc2", "Dreamcast", "dc", "disc", "1st_read.bin|*.chd|*.gdi|*.cue|*.iso" },
    { "cvs2", "Arcade", "arcade", "roms/cvs2", "gdl-0007a.chd|snkgd_sl.bin" },
    { "cvs2", "Arcade USA", "arcade-0008", "roms/cvs2", "gdl-0008.chd|snkgd_sl_0008.bin" },
    { "cvs2", "Dreamcast", "dc", "disc", "1st_read.bin|*.chd|*.gdi|*.cue|*.iso" },
    /* Ikaruga: MAME's set (the GD-ROM; its first start unpacks it into data/ beside roms/, after which
     * the GD-ROM is no longer needed: games/ikaruga/ikaruga-pinedra) */
    { "ikaruga", "Arcade", "arcade", "roms/ikaruga", "gdl-0010.chd" },
    { "ikaruga", "Arcade", "arcade", "data", "main.bin" },
    /* Under Defeat: the same, MAME's undefeat set in roms/undefeat */
    { "underdefeat", "Arcade", "arcade", "roms/undefeat", "gdl-0035.chd" },
    { "underdefeat", "Arcade", "arcade", "data", "main.bin" },
    /* kimchiman52's: the player's files in the game's own folder */
    { "th06", "PC", "pc", ".", KOUMAKYOU "CM.DAT&" KOUMAKYOU "ED.DAT&" KOUMAKYOU "IN.DAT&" KOUMAKYOU "MD.DAT&"
      KOUMAKYOU "ST.DAT&" KOUMAKYOU "TL.DAT" },
    { "th07", "PC", "pc", ".", "th07.dat&thbgm.dat" },
    { "animalcrossing", "GameCube", "gc", "disc", "*.iso|*.gcm|where.txt" },
};
#define NMAIN_VERS ((int)(sizeof MAIN_VERS / sizeof MAIN_VERS[0]))

/* the game's versions in order (their Version row's options), PATHS[k] their <file path>; their number */
static int main_list(const char *id, const char **labels, const char **paths)
{
    int n = 0;
    for (int i = 0; i < NMAIN_VERS; i++) {
        if (strcmp(MAIN_VERS[i].id, id))
            continue;
        int seen = 0;
        for (int k = 0; k < n; k++)
            seen |= !strcmp(paths[k], MAIN_VERS[i].path);
        if (!seen)
            labels[n] = MAIN_VERS[i].label, paths[n++] = MAIN_VERS[i].path;
    }
    return n;
}

/* a file in DIR whose name matches one of PATS ('|' between, fnmatch, any case) */
static int dir_has(const char *dir, const char *pats)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    struct dirent *e;
    int r = 0;
    while (!r && (e = readdir(d))) {
        char list[128], *save;
        snprintf(list, sizeof list, "%s", pats);
        for (char *t = strtok_r(list, "|", &save); t && !r; t = strtok_r(NULL, "|", &save))
            r = !fnmatch(t, e->d_name, FNM_CASEFOLD);
    }
    closedir(d);
    return r;
}

/* the versions whose data is on a drive, as a mask of main_list's order: games/DIR on the drives
 * Collection knows (the SD card, the USB drives, the network share), as his launchers look there */
static unsigned main_versions_at(const char *id, const char *base)
{
    const char *labels[4], *paths[4];
    int n = main_list(id, labels, paths);
    unsigned m = 0;
    for (int i = 0; i < NMAIN_VERS; i++) {
        if (strcmp(MAIN_VERS[i].id, id))
            continue;
        char d[800], all[160], *save;
        snprintf(d, sizeof d, "%.600s/%s", base, MAIN_VERS[i].dir);
        snprintf(all, sizeof all, "%s", MAIN_VERS[i].files);
        int has = 1;
        for (char *t = strtok_r(all, "&", &save); t && has; t = strtok_r(NULL, "&", &save))
            has = dir_has(d, t);
        if (!has)
            continue;
        /* a disc: a Dreamcast's (its program 1ST_READ.BIN; a PlayStation 2 disc of the same name, one
         * Capcom vs. SNK 2 download, is not), a .chd as it is (not read here) */
        if (!strcmp(MAIN_VERS[i].path, "dc") && !dir_has(d, "*.chd")) {
            gd *g = gd_open(d);
            gd_file f;
            int dc = g && gd_find(g, "1ST_READ.BIN", &f);
            gd_close(g);
            if (!dc)
                continue;
        }
        for (int k = 0; k < n; k++)
            if (!strcmp(paths[k], MAIN_VERS[i].path))
                m |= 1u << k;
    }
    return m;
}

static unsigned main_versions(const char *id, const char *dir)
{
    unsigned m = 0;
    for (int i = 0; i < (kimch_dir(dir) ? 1 : nstores); i++) {       /* stores[0]: the SD card */
        char b[700];
        snprintf(b, sizeof b, "%.500s/games/%s", stores[i].mount, dir);
        m |= main_versions_at(id, b);
    }
    return m;
}

/* MiSTer.ini has the section [NAME] (his setup appends it: main=MiSTer_MVC2) */
static int ini_has_section(const char *name)
{
    char p[700], line[256], want[96];
    snprintf(p, sizeof p, "%s/MiSTer.ini", fat_base());
    snprintf(want, sizeof want, "[%s]", name);
    FILE *f = fopen(p, "r");
    int r = 0;
    while (f && !r && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        size_t k = strlen(line);
        while (k && (line[k - 1] == ' ' || line[k - 1] == '\t'))
            line[--k] = 0;
        r = !strcmp(line, want);
    }
    if (f)
        fclose(f);
    return r;
}

/* SemVer A against B: <0, 0, >0 ("0.6.8" against "0.6.10" too) */
static int ver_cmp(const char *a, const char *b)
{
    for (int i = 0; i < 3; i++) {
        long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);
        if (x != y)
            return x < y ? -1 : 1;
        if (*a == '.')
            a++;
        if (*b == '.')
            b++;
    }
    return 0;
}

/* his game set up by his setup, at least the package's version (DIR/VERSION, the one Pinedra carries;
 * a player's newer one of his own stays): games/DIR/MANIFEST, his main and MiSTer.ini's section */
static int main_installed(const char *dir, const char *section, const char *pkgver)
{
    char p[700], up[16], have[32];
    snprintf(p, sizeof p, "%s/games/%s/MANIFEST", fat_base(), dir);
    if (access(p, F_OK) != 0)
        return 0;
    for (int i = 0; dir[i] && i < 15; i++)
        up[i] = (char)toupper((unsigned char)dir[i]), up[i + 1] = 0;
    snprintf(p, sizeof p, "%s/MiSTer_%s", fat_base(), up);
    if (access(p, F_OK) != 0 || !ini_has_section(section))
        return 0;
    snprintf(p, sizeof p, "%s/games/%s/VERSION", fat_base(), dir);
    FILE *f = fopen(p, "r");
    have[0] = 0;
    if (f) {
        if (!fgets(have, sizeof have, f))
            have[0] = 0;
        fclose(f);
    }
    return !pkgver[0] || (have[0] && ver_cmp(have, pkgver) >= 0);
}

/* a game folder's data folder, found as MiSTer finds a core's games folder (every USB drive checked for
 * games/pinedra/, as MiSTer does): games/pinedra/DIR on the first USB drive that has it, in MiSTer's order
 * (usb0 to usb7), then on the network share; else its own recorded one (data.DIR=: the SD card's, or a
 * drive not connected), else in the games folder. MiSTer numbers the USB drives in the order it finds them,
 * so a recorded /media/usbN can name another drive after a reboot: on a MiSTer an SSD and a stick traded
 * usb2 and usb3, one game's data looked gone and Doom's new files went to the stick.
 * ports/launcher/settings.sh finds it the same way for the games' run.sh */
static int drive_rank(const char *mount, int i)
{
    if (!strncmp(mount, "/media/usb", 10) && mount[10] >= '0' && mount[10] <= '9' && !mount[11])
        return mount[10] - '0';
    if (!strcmp(mount, "/media/fat/cifs"))
        return 10;
    return 11 + i;                      /* a test tree's (PND_TEST_STORES), in their order */
}

static const char *data_path(const char *dir)
{
    static char p[600];
    char key[64];
    int best = -1, rank = 0;
    if (ext_dir(dir)) {
        /* Earlier releases always installed here, without a paths.cfg line.
         * Keep finding those installs if the default games drive changed. */
        char exe[700];
        snprintf(p, sizeof p, "%s/games/pinedra/%s", fat_base(), dir);
        snprintf(exe, sizeof exe, "%s/SuperGeometryDust-pinedra", p);
        if (access(exe, F_OK) == 0)
            return p;
    }
    if (main_dir(dir)) {
        /* gibletto's ports: games/DIR (not games/pinedra/DIR) on the first drive that holds a version's
         * data, the USB drives first, as his launchers look; else on the default games folder's
         * drive. His program and the saves stay on the SD card's games/DIR whatever (his setup).
         * kimchiman52's: the SD card's alone (kimch_dir) */
        for (int i = 0; i < nstores; i++) {
            char c[700];
            snprintf(c, sizeof c, "%.400s/games/%s", stores[i].mount, dir);
            int r = drive_rank(stores[i].mount, i);
            if (main_versions_at(dir, c) && (best < 0 || r < rank))
                best = i, rank = r;
        }
        const char *gr = games_root(), *tail = "/games/pinedra";
        size_t gl = strlen(gr), tl = strlen(tail);
        if (kimch_dir(dir))
            snprintf(p, sizeof p, "%s/games/%s", fat_base(), dir);
        else if (best >= 0)
            snprintf(p, sizeof p, "%.400s/games/%s", stores[best].mount, dir);
        else if (gl > tl && !strcmp(gr + gl - tl, tail))
            snprintf(p, sizeof p, "%.*s/games/%s", (int)(gl - tl), gr, dir);
        else
            snprintf(p, sizeof p, "%s/games/%s", fat_base(), dir);
        return p;
    }
    for (int i = 1; i < nstores; i++) {         /* stores[0]: the SD card */
        char c[700];
        struct stat st;
        snprintf(c, sizeof c, "%.400s/games/pinedra/%s", stores[i].mount, dir);
        int r = drive_rank(stores[i].mount, i);
        if (stat(c, &st) == 0 && S_ISDIR(st.st_mode) && (best < 0 || r < rank))
            best = i, rank = r;
    }
    snprintf(key, sizeof key, "data.%s", dir);
    if (best >= 0)
        snprintf(p, sizeof p, "%.400s/games/pinedra/%s", stores[best].mount, dir);
    else if (!paths_raw(key, p, sizeof p) || !p[0])
        snprintf(p, sizeof p, "%s/%s", games_root(), dir);
    size_t n = strlen(p);
    while (n > 1 && p[n - 1] == '/')
        p[--n] = 0;
    return p;
}

/* a game folder's data folder recorded (data.DIR=) and not there, on no drive connected */
static int data_offline(const char *dir, const char *path)
{
    char key[64], v[600];
    struct stat st;
    snprintf(key, sizeof key, "data.%s", dir);
    if (!paths_raw(key, v, sizeof v) || stat(path, &st) == 0)
        return 0;
    return storage_of(stores, nstores, path) < 0;
}

/* the room on the drive a path is or would be on (the nearest folder above it that is there) */
static long long room_at(const char *path)
{
    char p[600];
    struct statvfs vf;
    snprintf(p, sizeof p, "%s", path);
    for (;;) {
        if (statvfs(p, &vf) == 0)
            return (long long)vf.f_bavail * (long long)vf.f_frsize;
        char *sl = strrchr(p, '/');
        if (!sl || sl == p)
            return -1;
        *sl = 0;
    }
}


/* ---- the update's move (0.9.0): a game's own files out of the package's folder --------------------
 * Until 0.9.0 a game's files lay in root/DIR beside the package's. At each start (and --sync-menu, which
 * the daemon and the installer run) every game folder without a data folder of its own yet (no data.DIR= in
 * paths.cfg) gets one: each file there that is not the package's own is renamed into the games folder's DIR
 * at the same path (the same drive, the SD card: nothing is copied), whole folders where none of the
 * package's lie in them; then data.DIR= names that folder. The package's files are pinedra/FILES's (the
 * package's list, from the release scripts; KEEP's, the player's own of it, not in it). Executable code
 * (is_code: *.so, ELF files, scripts; Quake III's libraries, which run.sh copies beside the data: a USB
 * drive does not run code) is never moved, nor is a file put over one that is there. Without FILES (a card set up by hand) nothing is
 * moved and data.DIR= names the package's folder where the game's files are there: it runs as before. */
static char **pkg_files;                /* FILES's paths below root, sorted */
static int npkg;

static int str_cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static int pkg_load(void)
{
    static int loaded = -1;             /* (once: the update's move and Move game files both ask) */
    if (loaded >= 0)
        return loaded;
    char p[1100], line[1200];
    snprintf(p, sizeof p, "%s/FILES", root);
    FILE *f = fopen(p, "r");
    if (!f)
        return loaded = 0;
    loaded = 1;
    int cap = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        const char *r = !strncmp(line, "pinedra/", 8) ? line + 8 : NULL;
        if (!r || !*r)
            continue;
        if (npkg == cap) {
            cap = cap ? cap * 2 : 1024;
            char **t = realloc(pkg_files, (size_t)cap * sizeof *t);
            if (!t)
                break;
            pkg_files = t;
        }
        pkg_files[npkg++] = strdup(r);
    }
    fclose(f);
    /* and what a game's pinned program gave its folder (pin_ok; DIR/pinned.txt, from its second line on), with
     * that list itself: they are the package's as the engine's files are, though no release lists them */
    for (int g = 0; g < NGAMES; g++) {
        int dup = 0;
        for (int h = 0; h < g; h++)
            dup |= !strcmp(GAMES[h].dir, GAMES[g].dir);
        snprintf(p, sizeof p, "%s/%s/pinned.txt", root, GAMES[g].dir);
        FILE *q = dup ? NULL : fopen(p, "r");
        for (int k = 0; q && (k == 0 || fgets(line, sizeof line, q)); k++) {
            char rel[1400];
            if (k == 0)
                snprintf(rel, sizeof rel, "%s/pinned.txt", GAMES[g].dir);
            else {
                line[strcspn(line, "\r\n")] = 0;
                if (k == 1 || !line[0])
                    continue;           /* its first line: the package's SHA-256 */
                snprintf(rel, sizeof rel, "%s/%s", GAMES[g].dir, line);
            }
            if (npkg == cap) {
                cap = cap ? cap * 2 : 1024;
                char **t = realloc(pkg_files, (size_t)cap * sizeof *t);
                if (!t)
                    break;
                pkg_files = t;
            }
            pkg_files[npkg++] = strdup(rel);
        }
        if (q)
            fclose(q);
    }
    qsort(pkg_files, (size_t)npkg, sizeof *pkg_files, str_cmp);
    return 1;
}

/* REL (below root) one of the package's files; with prefix, any of them below the folder REL */
static int pkg_has(const char *rel, int prefix)
{
    int lo = 0, hi = npkg;
    size_t n = strlen(rel);
    while (lo < hi) {               /* the first not before rel */
        int mid = (lo + hi) / 2;
        if (strcmp(pkg_files[mid], rel) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (!prefix)
        return lo < npkg && !strcmp(pkg_files[lo], rel);
    for (int i = lo; i < npkg && !strncmp(pkg_files[i], rel, n); i++)
        if (pkg_files[i][n] == '/')
            return 1;
    return 0;
}

/* a program or a library: *.so, an ELF file, a script (#!). Never moved out of the package's folder: a USB
 * drive does not run code, and a package list that misses one of its files (a card set up by hand) must
 * not take an engine along (0.30.2) */
static int is_code(const char *path)
{
    const char *b = strrchr(path, '/');
    size_t n = strlen(b = b ? b + 1 : path);
    if (n > 3 && !strcmp(b + n - 3, ".so"))
        return 1;
    unsigned char h[4] = { 0 };
    FILE *f = fopen(path, "rb");
    size_t k = f ? fread(h, 1, sizeof h, f) : 0;
    if (f)
        fclose(f);
    return (k == 4 && !memcmp(h, "\177ELF", 4)) || (k >= 2 && h[0] == '#' && h[1] == '!');
}

static int so_found;
static int so_seen(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)st, (void)f;
    if (flag == FTW_F && is_code(p))
        so_found = 1;
    return so_found;
}

static void mkparents(const char *path)
{
    char p[4096];
    snprintf(p, sizeof p, "%s", path);
    for (char *s = p + 1; *s; s++)
        if (*s == '/') {
            *s = 0;
            mkdir(p, 0755);
            *s = '/';
        }
}

/* A/B into out; 0 when it does not fit (then nothing is done with it) */
static int join(char *out, size_t n, const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    if (la + 1 + lb + 1 > n)
        return 0;
    memcpy(out, a, la);
    out[la] = '/';
    memcpy(out + la + 1, b, lb + 1);
    return 1;
}

/* the player's files of root/REL into DST/REL (below the game folder DIR); the count moved */
static int move_own(const char *dir, const char *rel, const char *dst)
{
    char src[4096], prel[4096];
    snprintf(src, sizeof src, "%s/%s%s%s", root, dir, rel[0] ? "/" : "", rel);
    DIR *d = opendir(src);
    if (!d)
        return 0;
    int moved = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        char r[4096], from[4096], to[4096];
        struct stat st;
        if (rel[0] ? !join(r, sizeof r, rel, e->d_name) : (size_t)snprintf(r, sizeof r, "%s", e->d_name) >= sizeof r)
            continue;
        if (!join(prel, sizeof prel, dir, r) || !join(from, sizeof from, src, e->d_name) || !join(to, sizeof to, dst, r))
            continue;
        if (lstat(from, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            so_found = 0;
            nftw(from, so_seen, 16, FTW_PHYS);
            struct stat t;
            if (!pkg_has(prel, 1) && !so_found && stat(to, &t) != 0) {
                mkparents(to);
                if (rename(from, to) == 0) {
                    moved++;
                    continue;
                }
            }
            moved += move_own(dir, r, dst);
            continue;
        }
        if (pkg_has(prel, 0) || is_code(from))
            continue;
        struct stat t;
        if (stat(to, &t) == 0) {
            printf("Not moved, %s is there: %s\n", to, from);
            continue;
        }
        mkparents(to);
        if (rename(from, to) == 0)
            moved++;
        else
            printf("Not moved (%s): %s\n", strerror(errno), from);
    }
    closedir(d);
    return moved;
}

/* every game folder's data folder recorded, the files of those without one moved there */
static void data_settle(void)
{
    int have_list = -1;
    for (int g = 0; g < NGAMES; g++) {
        char key[64], v[600];
        int dup = 0;
        for (int h = 0; h < g; h++)
            dup |= !strcmp(GAMES[h].dir, GAMES[g].dir);
        snprintf(key, sizeof key, "data.%s", GAMES[g].dir);
        if (dup || paths_raw(key, v, sizeof v) || !exists(GAMES[g].dir, "."))
            continue;
        /* the game folder's files there: any data alternative of a game in it */
        int here = 0;
        for (int h = 0; h < NGAMES; h++)
            if (!strcmp(GAMES[h].dir, GAMES[g].dir))
                for (int k = 0; k < 3 && GAMES[h].data[k]; k++)
                    here |= exists(GAMES[h].dir, GAMES[h].data[k]);
        if (have_list < 0)
            have_list = pkg_load();
        char pkg[1100], dst[700];
        snprintf(pkg, sizeof pkg, "%s/%s", root, GAMES[g].dir);
        snprintf(dst, sizeof dst, "%s/%s", games_root(), GAMES[g].dir);
        if (!have_list) {
            if (here) {
                paths_put(key, pkg);
                printf("The files of %s stay in %s (no package list)\n", GAMES[g].dir, pkg);
            }
            continue;
        }
        /* renamed only on the same drive: the games folder on another (a test, a choice made on a
         * card set up by hand) leaves the files where they are */
        char top[700];
        struct stat sa, sb;
        snprintf(top, sizeof top, "%s", dst);
        while (stat(top, &sb) != 0 && strrchr(top, '/') && strrchr(top, '/') != top)
            *strrchr(top, '/') = 0;
        if (stat(pkg, &sa) != 0 || stat(top, &sb) != 0 || sa.st_dev != sb.st_dev) {
            if (here)
                paths_put(key, pkg);
            continue;
        }
        int n = move_own(GAMES[g].dir, "", dst);
        /* a game folder with nothing of its own (no game installed) stays with the games folder */
        if (n || here)
            paths_put(key, dst);
        if (n)
            printf("Moved %d of %s's files and folders into %s\n", n, GAMES[g].dir, dst);
    }
}


/* ---- Move game files (0.9.0; as Steam moves a game, from each game's settings) --------------------
 * A game folder's data folder to another drive's games/pinedra/DIR: on the same drive renamed, else
 * copied into DIR.moving there (times kept), counted against the original (files and bytes), then
 * renamed to DIR, recorded (data.DIR=), and only then the original removed. A failed copy leaves the
 * original as it was and takes the partial copy away. Never into a folder that holds anything. The
 * games of one folder move together (Quake with its mission packs).
 * A game whose files are still in the package's folder (0.30.2: the update's move renames on its own
 * drive only, so with the games folder on a USB drive they stayed there, data.DIR= naming root/DIR)
 * moves its own files alone, as the update's move picks them (move_own: not FILES's, no program or
 * library, is_code): on the same drive renamed as there, else each copied into DIR.moving,
 * the copy counted against them, renamed and recorded, then they are removed and the folders they
 * leave empty. The package's files stay where they are. Without FILES nothing moves (mv_open). */
static float now;                       /* (the clock, defined with the pages' state below) */
static void say(const char *msg);
static int bgu_refuse(int g);           /* its new program is being fetched: said, and nothing done (bgu_holds) */
static int themes_shown(void);
/* The new year's first moments (the hidden theme, its first hour): everything of the interface is gone and
 * the background alone is there, the fireworks and the year in big, until a key or a button is pressed. The
 * press brings the interface back and does nothing else. Once in a run of Collection: when the year turns
 * while it runs, or at its start in that hour. */
static int party;
static void mu_stop(void);              /* the music player (below) */
enum { ENG_NONE, ENG_PLAY, ENG_UPDATE };   /* what follows a game's engine installed (eng_start); ENG_UPDATE: his
                                           latest release from the page's Update (main_newer), nothing after */
static void eng_start(int g, int next);
typedef struct {
    _Atomic int state;                  /* 0 idle, 1 running, 2 done, 3 failed */
    _Atomic long long done, total;
    char src[600], dst[600], key[64], err[200];
    int own;                            /* src the package's folder: the game's own files alone */
    char dir[64];                       /* (its game folder, DIR) */
} mv_job;
static mv_job mv;
static float mv_t0 = -1;                /* when the move's first bytes came, and how many: its rate since */
static long long mv_d0;
static int mv_g = -1, mv_sel;           /* the dialog's game, -1 closed; the drive chosen (stores) */
static float t_mv;
static long long mv_bytes;
static int mv_files;

static int mv_count(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)p, (void)f;
    if (flag == FTW_F)
        mv_bytes += st->st_size, mv_files++;
    return 0;
}

/* a folder's files and bytes (symbolic links followed); 0 when it cannot be read */
static int tree_size(const char *dir, long long *bytes, int *files)
{
    mv_bytes = 0, mv_files = 0;
    int r = nftw(dir, mv_count, 16, 0);
    *bytes = mv_bytes, *files = mv_files;
    return r == 0;
}

static int mv_rm(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)st, (void)f;
    if (flag == FTW_DP || flag == FTW_D)
        return rmdir(p) != 0 && errno != ENOENT ? -1 : 0;
    return unlink(p) != 0 && errno != ENOENT ? -1 : 0;
}

/* a folder and all in it removed (its links, not what they name) */
static int tree_remove(const char *dir)
{
    struct stat st;
    if (lstat(dir, &st) != 0)
        return 1;
    return nftw(dir, mv_rm, 16, FTW_DEPTH | FTW_PHYS) == 0;
}

static const char *mv_base;             /* the copy's: src, dst.moving */
static char mv_to[700];
static int copy_file(const char *p, const char *to, const struct stat *st);
static int mv_copy(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)f;
    char to[4096];
    size_t n = strlen(mv_base);
    if (snprintf(to, sizeof to, "%s%s", mv_to, p + n) >= (int)sizeof to) {
        snprintf(mv.err, sizeof mv.err, "Path too long: %.120s", p);
        return -1;
    }
    if (flag == FTW_D)
        return mkdir(to, 0755) != 0 && errno != EEXIST ? (snprintf(mv.err, sizeof mv.err, "Couldn't create %.120s: %s",
                                                                    to, strerror(errno)), -1) : 0;
    if (flag != FTW_F)
        return 0;
    return copy_file(p, to, st);
}

/* a file copied (its times kept), its bytes counted into the move's progress; -1 with mv.err */
static int copy_file(const char *p, const char *to, const struct stat *st)
{
    FILE *in = fopen(p, "rb"), *out = in ? fopen(to, "wb") : NULL;
    if (!out) {
        snprintf(mv.err, sizeof mv.err, "Couldn't copy %.120s: %s", p, strerror(errno));
        if (in)
            fclose(in);
        return -1;
    }
    static char buf[1 << 20];
    size_t k;
    int ok = 1;
    while ((k = fread(buf, 1, sizeof buf, in)) > 0) {
        if (fwrite(buf, 1, k, out) != k) {
            ok = 0;
            break;
        }
        atomic_fetch_add(&mv.done, (long long)k);
    }
    ok = !ferror(in) && ok;
    /* This author's game folder includes its own launcher and program.
     * A cross-drive copy made with fopen loses their execute bits. */
    if (ok && ext_dir(mv.dir) && (st->st_mode & 0111) && access(to, X_OK) != 0)
        ok = fchmod(fileno(out), st->st_mode & 0777) == 0;
    fclose(in);
    ok = fclose(out) == 0 && ok;
    if (!ok) {
        snprintf(mv.err, sizeof mv.err, "Couldn't copy %.120s (drive full?)", p);
        return -1;
    }
    struct timespec ts[2] = { st->st_atim, st->st_mtim };
    utimensat(AT_FDCWD, to, ts, 0);
    return 0;
}

/* the game's own files in the package's folder root/DIR, as move_own takes them, and its folders (those
 * without a file of the package's below them, empty ones too: dsda-doom's autoload/): paths below root/DIR */
typedef struct {
    char **rel;
    int n, cap;
} rel_list;
static rel_list own_f, own_d;
static long long own_bytes;
static size_t own_base;

static int rel_add(rel_list *l, const char *r)
{
    if (l->n == l->cap) {
        int cap = l->cap ? l->cap * 2 : 256;
        char **t = realloc(l->rel, (size_t)cap * sizeof *t);
        if (!t)
            return 0;
        l->rel = t, l->cap = cap;
    }
    return (l->rel[l->n] = strdup(r)) ? (l->n++, 1) : 0;
}

static int own_add(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)f;
    if (strlen(p) <= own_base)
        return 0;
    const char *r = p + own_base;
    char prel[4096];
    if (!join(prel, sizeof prel, mv.dir, r))
        return 0;
    if (flag == FTW_D)
        return pkg_has(prel, 1) || rel_add(&own_d, r) ? 0 : -1;
    if (flag != FTW_F || !S_ISREG(st->st_mode) || pkg_has(prel, 0) || is_code(p))
        return 0;
    if (!rel_add(&own_f, r))
        return -1;
    own_bytes += st->st_size;
    return 0;
}

static void own_clear(void)
{
    for (int i = 0; i < own_f.n; i++)
        free(own_f.rel[i]);
    for (int i = 0; i < own_d.n; i++)
        free(own_d.rel[i]);
    own_f.n = 0, own_d.n = 0, own_bytes = 0;
}

static int len_desc(const void *a, const void *b)
{
    size_t x = strlen(*(char *const *)a), y = strlen(*(char *const *)b);
    return x < y ? 1 : x > y ? -1 : 0;
}

/* the move out of the package's folder (mv.own): to DST's parent's drive */
static int mv_own(int same)
{
    char from[4096], to[4096];
    own_clear();
    own_base = strlen(mv.src) + 1;
    if (nftw(mv.src, own_add, 16, FTW_PHYS) != 0) {
        snprintf(mv.err, sizeof mv.err, "Couldn't read %.150s", mv.src);
        return 0;
    }
    atomic_store(&mv.total, own_bytes);
    if (!own_f.n) {
        snprintf(mv.err, sizeof mv.err, "Nothing of its own to move: only Pinedra's files are there");
        return 0;
    }
    if (same) {
        /* the same drive: renamed, as the update's move does */
        move_own(mv.dir, "", mv.dst);
        atomic_store(&mv.done, own_bytes);
        if (!paths_put(mv.key, mv.dst)) {
            snprintf(mv.err, sizeof mv.err, "Couldn't save the new location: the files are in %.120s", mv.dst);
            return 0;
        }
        return 1;
    }
    snprintf(mv_to, sizeof mv_to, "%s.moving", mv.dst);
    tree_remove(mv_to);
    for (int i = 0; i < own_d.n; i++)
        if (join(to, sizeof to, mv_to, own_d.rel[i])) {
            mkparents(to);
            mkdir(to, 0755);
        }
    for (int i = 0; i < own_f.n; i++) {
        struct stat st;
        if (!join(from, sizeof from, mv.src, own_f.rel[i]) || !join(to, sizeof to, mv_to, own_f.rel[i])) {
            snprintf(mv.err, sizeof mv.err, "Path too long: %.120s", own_f.rel[i]);
            tree_remove(mv_to);
            return 0;
        }
        mkparents(to);
        if (stat(from, &st) != 0 || copy_file(from, to, &st) != 0) {
            if (!mv.err[0])
                snprintf(mv.err, sizeof mv.err, "Couldn't copy %.120s", from);
            tree_remove(mv_to);
            return 0;
        }
    }
    long long bytes1;
    int files1;
    if (!tree_size(mv_to, &bytes1, &files1) || bytes1 != own_bytes || files1 != own_f.n) {
        snprintf(mv.err, sizeof mv.err, "Copy incomplete (%d of %d files): the files stay where they were",
                 files1, own_f.n);
        tree_remove(mv_to);
        return 0;
    }
    if (rename(mv_to, mv.dst) != 0) {
        snprintf(mv.err, sizeof mv.err, "Couldn't rename the copy: %s", strerror(errno));
        tree_remove(mv_to);
        return 0;
    }
    if (!paths_put(mv.key, mv.dst)) {
        snprintf(mv.err, sizeof mv.err, "Couldn't save the new location: the copy is in %.120s", mv.dst);
        return 0;
    }
    /* the originals, then the game's folders, the deepest first (one that still holds something, a
     * program left behind, stays; root/DIR stays: the package's) */
    for (int i = 0; i < own_f.n; i++)
        if (join(from, sizeof from, mv.src, own_f.rel[i]))
            unlink(from);
    qsort(own_d.rel, (size_t)own_d.n, sizeof *own_d.rel, len_desc);
    for (int i = 0; i < own_d.n; i++)
        if (join(from, sizeof from, mv.src, own_d.rel[i]))
            rmdir(from);
    return 1;
}

static void *mv_thread(void *arg)
{
    (void)arg;
    struct stat a, b;
    char parent[700];
    snprintf(parent, sizeof parent, "%s", mv.dst);
    *strrchr(parent, '/') = 0;
    mkparents(mv.dst);
    mkdir(parent, 0755);
    if (mv.own) {
        int same = stat(mv.src, &a) == 0 && stat(parent, &b) == 0 && a.st_dev == b.st_dev;
        atomic_store(&mv.state, mv_own(same) ? 2 : 3);
        own_clear();
        return NULL;
    }
    long long bytes0;
    int files0;
    if (!tree_size(mv.src, &bytes0, &files0)) {
        snprintf(mv.err, sizeof mv.err, "Couldn't read %.150s", mv.src);
        goto fail;
    }
    atomic_store(&mv.total, bytes0);
    if (stat(mv.src, &a) == 0 && stat(parent, &b) == 0 && a.st_dev == b.st_dev) {
        /* the same drive: renamed */
        if (rename(mv.src, mv.dst) != 0) {
            snprintf(mv.err, sizeof mv.err, "Couldn't move it: %s", strerror(errno));
            goto fail;
        }
        atomic_store(&mv.done, bytes0);
        paths_put(mv.key, mv.dst);
        atomic_store(&mv.state, 2);
        return NULL;
    }
    /* another drive: copied, counted, then the original removed */
    snprintf(mv_to, sizeof mv_to, "%s.moving", mv.dst);
    tree_remove(mv_to);                 /* one a failed move before left */
    mv_base = mv.src;
    if (nftw(mv.src, mv_copy, 16, 0) != 0) {
        if (!mv.err[0])
            snprintf(mv.err, sizeof mv.err, "Couldn't copy the files");
        tree_remove(mv_to);
        goto fail;
    }
    long long bytes1;
    int files1;
    if (!tree_size(mv_to, &bytes1, &files1) || bytes1 != bytes0 || files1 != files0) {
        snprintf(mv.err, sizeof mv.err, "Copy incomplete (%d of %d files): the files stay where they were",
                 files1, files0);
        tree_remove(mv_to);
        goto fail;
    }
    if (rename(mv_to, mv.dst) != 0) {
        snprintf(mv.err, sizeof mv.err, "Couldn't rename the copy: %s", strerror(errno));
        tree_remove(mv_to);
        goto fail;
    }
    if (!paths_put(mv.key, mv.dst)) {
        snprintf(mv.err, sizeof mv.err, "Couldn't save the new location: the copy is in %.120s", mv.dst);
        goto fail;
    }
    tree_remove(mv.src);
    atomic_store(&mv.state, 2);
    return NULL;
fail:
    atomic_store(&mv.state, 3);
    return NULL;
}

/* the drive a game's files may move to: why not (NULL: it may) */
static const char *mv_refuse(int g, int i)
{
    static char why[96];
    char dst[700];
    struct stat st;
    snprintf(dst, sizeof dst, "%.400s/games/pinedra/%s", stores[i].mount, GAMES[g].dir);
    if (!strcmp(dst, gdata[g]))
        return "already here";
    if (stat(dst, &st) == 0) {
        DIR *d = opendir(dst);
        struct dirent *e;
        int some = 0;
        while (d && (e = readdir(d)))
            some |= strcmp(e->d_name, ".") && strcmp(e->d_name, "..");
        if (d)
            closedir(d);
        if (some)
            return "a folder of it already exists there";
    }
    long long need = atomic_load(&gs[g].bytes);
    if (need > 0 && stores[i].free >= 0 && stores[i].free < need + (64LL << 20)) {
        struct stat a, b;
        char parent[700];
        snprintf(parent, sizeof parent, "%.400s", stores[i].mount);
        if (!(stat(gdata[g], &a) == 0 && stat(parent, &b) == 0 && a.st_dev == b.st_dev)) {
            snprintf(why, sizeof why, "not enough space");
            return why;
        }
    }
    return NULL;
}

/* where the game's files are: the drive's name */
static const char *files_where(int g)
{
    if (data_gone(g))
        return "Not connected";
    if (!strncmp(gdata[g], root, strlen(root)))
        return "Pinedra's folder";
    int i = storage_of(stores, nstores, gdata[g]);
    return i >= 0 ? stores[i].name : "Elsewhere";
}

static void mv_open(int g)
{
    if (atomic_load(&mv.state) == 1 || bgu_refuse(g))
        return;
    if (!strncmp(gdata[g], root, strlen(root)) && !pkg_load()) {
        say("Can't move: Pinedra's list of its own files is missing");
        return;
    }
    if (data_gone(g)) {
        say("Its files are on a drive that isn't connected");
        return;
    }
    nstores = storage_scan(fat_base(), stores, STORE_MAX);
    mv_g = g, t_mv = now, mv_sel = 0;
    for (int i = 0; i < nstores; i++)
        if (!mv_refuse(g, i)) {
            mv_sel = i;
            break;
        }
    atomic_store(&mv.state, 0);
}

static void mv_start(void)
{
    int g = mv_g;
    if (mv_refuse(g, mv_sel))
        return;
    mu_stop();                          /* its music could be among the files that move */
    memset(mv.err, 0, sizeof mv.err);
    snprintf(mv.src, sizeof mv.src, "%s", gdata[g]);
    snprintf(mv.dst, sizeof mv.dst, "%.400s/games/pinedra/%s", stores[mv_sel].mount, GAMES[g].dir);
    snprintf(mv.key, sizeof mv.key, "data.%s", GAMES[g].dir);
    snprintf(mv.dir, sizeof mv.dir, "%s", GAMES[g].dir);
    mv.own = !strncmp(gdata[g], root, strlen(root));
    atomic_store(&mv.done, 0);
    atomic_store(&mv.total, 0);
    mv_t0 = -1;
    atomic_store(&mv.state, 1);
    pthread_t th;
    if (pthread_create(&th, NULL, mv_thread, NULL) == 0)
        pthread_detach(th);
    else {
        snprintf(mv.err, sizeof mv.err, "Couldn't start the move");
        atomic_store(&mv.state, 3);
    }
}

/* ---- Delete game files (0.12.0; beside Move in each game's settings) ------------------------------
 * What goes is the game's part of its data folder, all that is in it (saves and the engine's own settings
 * too); Pinedra's settings for the game (settings/) and its engine (the package's folder, which
 * update_all takes away once its filter no longer names the game) stay. A game's part: the folders its
 * size, data and music lie in (Armagon's hipnotic, Doom II's doom2, Heretic's heretic); the rest of the
 * folder belongs to the folder's main game (size_dir "", else the folder's first game: Quake, Quake II).
 * A game's mission packs need it and go with it; games with the same files go together; the other games
 * of the folder (Doom II beside Doom, Heretic beside Hexen) keep theirs. A folder left empty goes too,
 * and with it data.DIR=: a new install then goes to the Default games folder. Never out of the package's
 * folder, nor out of a folder not named as the game's (a data.DIR= written by hand). Symbolic links are
 * removed, not what they name. */
#define DEL_MAX 16
typedef struct {
    _Atomic int state;                  /* 0 idle, 1 counting, 2 counted, 3 deleting, 4 done, 5 failed */
    _Atomic int files, done;
    _Atomic long long bytes;
    char dir[600], key[64], err[200];
    int rest;                           /* 1: every entry of dir but names[], 0: names[] alone */
    char names[DEL_MAX][64];
    int n;
} del_job;
static del_job del;
static int del_g = -1, del_btn;         /* the dialog's game, -1 closed; Cancel 0, Delete 1 */
static float t_del;
static char del_also[300];              /* the games that go with it: the dialog's sentence */

static int rest_owner(int h)
{
    if (!GAMES[h].size_dir[0])
        return 1;
    int first = -1;                     /* the folder's first game, where none has "" */
    for (int k = 0; k < NGAMES; k++)
        if (!strcmp(GAMES[k].dir, GAMES[h].dir)) {
            if (!GAMES[k].size_dir[0])
                return 0;
            if (first < 0)
                first = k;
        }
    return first == h;
}

static void part_add(char names[][64], int *n, const char *rel, int whole)
{
    char c[64];
    const char *s = strchr(rel, '/');
    if (!whole && !s)
        return;                         /* a file at the top: the rest's */
    snprintf(c, sizeof c, "%.*s", (int)(s ? s - rel : (long)strlen(rel)), rel);
    for (int i = 0; i < *n; i++)
        if (!strcmp(names[i], c))
            return;
    if (c[0] && *n < DEL_MAX)
        snprintf(names[(*n)++], 64, "%s", c);
}

/* a game's own folders in its data folder */
static void parts_of(int h, char names[][64], int *n)
{
    if (GAMES[h].size_dir[0])
        part_add(names, n, GAMES[h].size_dir, 1);
    for (int k = 0; k < 3 && GAMES[h].data[k]; k++)
        part_add(names, n, GAMES[h].data[k], 0);
    char list[128];
    snprintf(list, sizeof list, "%s", GAMES[h].music ? GAMES[h].music : "");
    char *save;
    for (char *t = strtok_r(list, ",", &save); t; t = strtok_r(NULL, ",", &save))
        part_add(names, n, t, 1);
}

/* the games that go when G's files do */
static int del_goes(int g, int h)
{
    if (h == g)
        return 1;
    if (strcmp(GAMES[h].dir, GAMES[g].dir))
        return 0;
    if (GAMES[h].base && !strcmp(GAMES[h].base, GAMES[g].id))
        return 1;
    return rest_owner(g) && rest_owner(h);
}

static int del_named(const char *name)
{
    for (int i = 0; i < del.n; i++)
        if (!strcmp(del.names[i], name))
            return 1;
    return 0;
}

/* the entries of the data folder that go (a list made with malloc, NULL-ended; NULL when it cannot
 * be read) */
static char **del_entries(void)
{
    DIR *d = opendir(del.dir);
    if (!d)
        return NULL;
    int n = 0, cap = 16;
    char **v = malloc(cap * sizeof *v);
    struct dirent *e;
    while (v && (e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || del_named(e->d_name) != !del.rest)
            continue;
        if (n + 1 >= cap) {
            char **t = realloc(v, (cap *= 2) * sizeof *v);
            if (!t)
                break;
            v = t;
        }
        v[n++] = strdup(e->d_name);
    }
    closedir(d);
    if (v)
        v[n] = NULL;
    return v;
}

static void del_free(char **v)
{
    for (int i = 0; v && v[i]; i++)
        free(v[i]);
    free(v);
}

static int del_cnt(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)p, (void)f;
    if (flag == FTW_F) {
        atomic_fetch_add(&del.files, 1);
        atomic_fetch_add(&del.bytes, (long long)st->st_size);
    }
    return 0;
}

static int del_rm(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)st, (void)f;
    if (flag == FTW_DP || flag == FTW_D) {
        if (rmdir(p) != 0 && errno != ENOENT) {
            snprintf(del.err, sizeof del.err, "Couldn't remove %.120s: %s", p, strerror(errno));
            return -1;
        }
        return 0;
    }
    if (unlink(p) != 0 && errno != ENOENT) {
        snprintf(del.err, sizeof del.err, "Couldn't delete %.120s: %s", p, strerror(errno));
        return -1;
    }
    if (flag == FTW_F)
        atomic_fetch_add(&del.done, 1);
    return 0;
}

/* A game's pinned program (pin_ok) goes with its files: no release lists what its package gave the package's
 * folder, so update_all would leave it there for good. What pinned.txt names, and the list itself; the folder's
 * own files (the start script, the pin) are the release's and stay until update_all takes them */
static void pin_remove(const char *dir)
{
    char p[1400], line[1200], want[600];
    if (!pin_sha(dir, want, sizeof want))
        return;
    snprintf(p, sizeof p, "%s/%s/pinned.txt", root, dir);
    FILE *f = fopen(p, "r");
    if (!f)
        return;
    for (int k = 0; fgets(line, sizeof line, f); k++) {
        char q[2700];
        line[strcspn(line, "\r\n")] = 0;
        if (k == 0 || !line[0] || line[0] == '/' || strstr(line, ".."))
            continue;                   /* its first line: the package's SHA-256 */
        snprintf(q, sizeof q, "%s/%s/%s", root, dir, line);
        unlink(q);
        /* a package's own folder below the game's (0.44.1) goes with its last file: not empty before, it stays */
        if (strchr(line, '/')) {
            *strrchr(q, '/') = 0;
            rmdir(q);
        }
    }
    fclose(f);
    unlink(p);
}

/* The standalone installer also creates two shortcuts outside the game folder.
 * Leave edited copies alone. Collection's own menu is handled by cores_sync. */
static void ext_shortcuts_remove(void)
{
    static const struct { const char *name, *contents; } entries[] = {
        { "pinedra/cores.d/super-geometry-dust.txt",
          "p_Super Geometry Dust|games/pinedra/super-geometry-dust/run.sh\n" },
        { "_Other/Super Geometry Dust (Pinedra).mgl",
          "<mistergamedescription>\n  <rbf>pinedra/config/Pinedra Collection</rbf>\n"
          "  <setname same_dir=\"1\">p_Super Geometry Dust</setname>\n</mistergamedescription>\n" }
    };
    for (size_t i = 0; i < sizeof entries / sizeof entries[0]; i++) {
        char path[1300], buf[256];
        struct stat st;
        snprintf(path, sizeof path, "%s/%s", fat_base(), entries[i].name);
        if (lstat(path, &st) || !S_ISREG(st.st_mode))
            continue;
        FILE *f = fopen(path, "rb");
        if (f) {
            size_t n = fread(buf, 1, sizeof buf, f);
            int match = !ferror(f) && n == strlen(entries[i].contents) && !memcmp(buf, entries[i].contents, n);
            fclose(f);
            if (match)
                unlink(path);
        }
    }
}

/* counting (ARG 0), then, once the player said so, deleting (1) */
static void *del_thread(void *arg)
{
    int go = arg != NULL;
    char **v = del_entries(), p[1300];
    if (!v) {
        snprintf(del.err, sizeof del.err, "Couldn't read %.150s", del.dir);
        atomic_store(&del.state, 5);
        return NULL;
    }
    int ok = 1;
    for (int i = 0; v[i] && ok; i++) {
        snprintf(p, sizeof p, "%s/%s", del.dir, v[i]);
        ok = nftw(p, go ? del_rm : del_cnt, 16, FTW_DEPTH | FTW_PHYS | FTW_MOUNT) == 0;
    }
    del_free(v);
    if (!go) {
        atomic_store(&del.state, 2);
        return NULL;
    }
    if (!ok) {
        if (!del.err[0])
            snprintf(del.err, sizeof del.err, "Couldn't delete everything");
        atomic_store(&del.state, 5);
        return NULL;
    }
    /* nothing left: the folder too, and where it was recorded */
    if (rmdir(del.dir) == 0) {
        char v2[600];
        if (paths_raw(del.key, v2, sizeof v2))
            paths_put(del.key, NULL);
        if (!strncmp(del.key, "data.", 5))
            pin_remove(del.key + 5);    /* and the program its own repository gave (0.44.0) */
        if (!strcmp(del.key, "data.super-geometry-dust"))
            ext_shortcuts_remove();
    }
    atomic_store(&del.state, 4);
    return NULL;
}

static int del_spawn(int go)
{
    pthread_t th;
    if (pthread_create(&th, NULL, del_thread, go ? (void *)1 : NULL) != 0)
        return 0;
    pthread_detach(th);
    return 1;
}

/* game data of a game of the folder in the data folder itself (not the package's, as Doom's
 * shareware episode or Quake II's demo) */
static int data_in_folder(int h)
{
    char p[1100];
    for (int k = 0; k < 3 && GAMES[h].data[k]; k++) {
        snprintf(p, sizeof p, "%.511s/%s", gdata[h], GAMES[h].data[k]);
        if (access(p, F_OK) == 0)
            return 1;
    }
    return 0;
}

static void del_open(int g)
{
    int st = atomic_load(&del.state);
    if (st == 1 || st == 3 || atomic_load(&mv.state) == 1)
        return;
    if (!strncmp(gdata[g], root, strlen(root))) {
        say("Can't delete yet: its files are still in Pinedra's folder");
        return;
    }
    if (data_gone(g)) {
        say("Its files are on a drive that isn't connected");
        return;
    }
    const char *base = strrchr(gdata[g], '/');
    struct stat sb;
    if (!base || strcmp(base + 1, GAMES[g].dir) || stat(gdata[g], &sb) != 0 || !S_ISDIR(sb.st_mode)) {
        say("Nothing to delete: no folder of its own");
        return;
    }
    int any = 0;
    for (int h = 0; h < NGAMES; h++)
        any |= del_goes(g, h) && data_in_folder(h);
    if (!any) {
        say("Nothing to delete: no game data in its folder");
        return;
    }
    memset(del.err, 0, sizeof del.err);
    snprintf(del.dir, sizeof del.dir, "%s", gdata[g]);
    snprintf(del.key, sizeof del.key, "data.%s", GAMES[g].dir);
    /* the main game's: all but the folders of the others that stay; another's: its folders */
    del.n = 0;
    del.rest = 0;
    for (int h = 0; h < NGAMES; h++)
        del.rest |= del_goes(g, h) && rest_owner(h);
    for (int h = 0; h < NGAMES; h++)
        if (!strcmp(GAMES[h].dir, GAMES[g].dir) && del_goes(g, h) != del.rest)
            parts_of(h, del.names, &del.n);
    if (!del.rest) {
        /* a folder another game of it also names stays (none of the games' tables does so now) */
        char keep[DEL_MAX][64];
        int nk = 0;
        for (int h = 0; h < NGAMES; h++)
            if (!strcmp(GAMES[h].dir, GAMES[g].dir) && !del_goes(g, h))
                parts_of(h, keep, &nk);
        for (int i = 0; i < del.n; i++)
            for (int j = 0; j < nk; j++)
                if (!strcmp(del.names[i], keep[j])) {
                    memmove(del.names[i], del.names[i + 1], (size_t)(del.n - i - 1) * sizeof del.names[0]);
                    del.n--, i--;
                    break;
                }
    }
    /* the add-ons (0.19.0) are every game's of the folder: they stay while one that stays has its
     * data (Doom's deleted, Doom II's there) */
    if (del.rest) {
        int stays = 0;
        for (int h = 0; h < NGAMES; h++)
            stays |= !strcmp(GAMES[h].dir, GAMES[g].dir) && !del_goes(g, h) && data_in_folder(h);
        if (stays && !del_named("addons") && del.n < DEL_MAX)
            snprintf(del.names[del.n++], sizeof del.names[0], "addons");
    }
    char **v = del_entries();
    int none = !v || !v[0];
    del_free(v);
    if (none) {
        say("Nothing to delete");
        return;
    }
    /* the games that go along, by name: its mission packs, or the game with the same files */
    int along[NGAMES], no = 0, same = 0;
    for (int h = 0; h < NGAMES; h++)
        if (h != g && del_goes(g, h) && data_in_folder(h)) {
            along[no++] = h;
            same |= rest_owner(h);
        }
    del_also[0] = 0;
    for (int i = 0; i < no; i++) {
        size_t l = strlen(del_also);
        snprintf(del_also + l, sizeof del_also - l, "%s%s", i == 0 ? "" : i == no - 1 ? " and " : ", ",
                 GAMES[along[i]].name);
    }
    if (no) {
        size_t l = strlen(del_also);
        snprintf(del_also + l, sizeof del_also - l, "%s", same ? (no > 1 ? " use the same files and go too."
                                                                     : " uses the same files and goes too.")
                 : no > 1 ? " go too: they need this game's files." : " goes too: it needs this game's files.");
    }
    atomic_store(&del.files, 0);
    atomic_store(&del.done, 0);
    atomic_store(&del.bytes, 0);
    atomic_store(&del.state, 1);
    del_g = g, t_del = now, del_btn = 0;
    if (!del_spawn(0)) {
        snprintf(del.err, sizeof del.err, "Couldn't count the files");
        atomic_store(&del.state, 5);
    }
}

static void del_start(void)
{
    mu_stop();                          /* its music could be among the files that go */
    atomic_store(&del.done, 0);
    atomic_store(&del.state, 3);
    if (!del_spawn(1)) {
        snprintf(del.err, sizeof del.err, "Couldn't start deleting");
        atomic_store(&del.state, 5);
    }
}

#define CONFIG_CORE "Pinedra Collection"
#define OLD_CORE "Pinedra Config"       /* its name before the rename to Pinedra Collection: its core
                                         * file, shortcut and settings */

/* ---- one core for every game (0.13.0) ----------------------------------------------------------
 * The games' cores were copies of one compile that differed in the name of their CONF_STR alone
 * (4.6 MB each, 28 of them). Now every shortcut loads Pinedra Collection's core (config/Pinedra
 * Config.rbf) and names the game's core with Main's <setname>: Main then takes that name for
 * /tmp/CORENAME (the daemon starts the game by it), the OSD's settings (config/p_Quake.CFG), the
 * controller maps and MiSTer.ini's sections, as the core's own name did before (on a MiSTer:
 * CORENAME p_Doom on Pinedra Collection's core, the daemon started Doom), so no game needs a compile
 * of its own. The core's own name, "Pinedra Collection", is Config's: its shortcut names
 * none. The games' shortcuts name it without same_dir="1" (0.39.2, gibletto's and hust's ports too
 * since 0.39.3): with it Main sent the core file's own name over HDMI (the SPD InfoFrame, also Direct
 * Video's, by which a RetroTINK 4K picks a profile), "Pinedra Collec" for every game; now the game's,
 * and MiSTer's screenshots go to a folder of the game's name. Their main programs (MiSTer.ini's main=
 * in the game's section) find the game in their own fixed folders, so the <file> path's base, which
 * same_dir also set, does not matter to them */
#define SHARED_CORE "config/" CONFIG_CORE      /* below root, without .rbf */

/* ---- the GPU's clock (0.39.0; 0.39.1: Collection always at 100 MHz) -------------------------------
 * The package has the core for two clocks: config/Pinedra Collection.rbf at 100 MHz, the GPU's design
 * clock, which Pinedra Collection itself, its shortcut in MiSTer's menu and other projects' shortcuts
 * load (so Collection and its settings are within reach on every MiSTer), and CORE_125. The games'
 * shortcuts (mgl_write_f, cores_sync) load the one the row GPU clock chose (all.cfg's gpu_mhz=, 125
 * unless the player chose 100): a change writes them anew. The daemon makes the first game on the 125
 * MHz core a trial (pinedrad.sh, gpu_trial): 30 s of frames keep it (settings/gpu125.ok); frames that
 * stop, or a MiSTer switched off during it, set gpu_mhz=100 and leave settings/gpu125.froze, which
 * Collection explains once (CLK_GPU_BACK). After the update, everyone is told once what 125 MHz means
 * and how to go back (CLK_GPU_NOTE, settings/gpu_notice) */
#define CORE_125 "config/cores/" CONFIG_CORE " 125 MHz"   /* below root, without .rbf */
static int gpu_mhz_now = 125;           /* the row's value (set where all.cfg is read and at its change) */

/* the core file the games' shortcuts load: the 125 MHz one where it was chosen and is there */
static const char *game_core(void)
{
    char p[1100];
    snprintf(p, sizeof p, "%s/%s.rbf", root, CORE_125);
    return gpu_mhz_now == 125 && access(p, F_OK) == 0 ? CORE_125 : SHARED_CORE;
}

/* settings/NAME, the daemon's notes of the 125 MHz trial and Collection's of its notice */
static void gpu_file(char *p, size_t n, const char *name) { snprintf(p, n, "%s/settings/%s", root, name); }

/* the player chose a clock: a 125 MHz game is a trial again, and an old note of a stop is answered */
static void gpu_clear(void)
{
    char p[1100];
    gpu_file(p, sizeof p, "gpu125.ok");
    unlink(p);
    gpu_file(p, sizeof p, "gpu125.froze");
    unlink(p);
}

static const char *card_rel(void)
{
    const char *top = "/media/fat/", *r = root;
    if (!strncmp(r, top, strlen(top)))
        r += strlen(top);
    return r;
}

/* a shortcut's <setname> line for NAME */
static void mgl_setname(char *s, size_t n, const char *name)
{
    snprintf(s, n, "<setname>%s</setname>", name);
}

/* a shortcut to the shared core under the name NAME (NULL: its own, Config's), with FILE as the
 * <file> path main passes on (gibletto's ports: the version, as his shortcuts have it; NULL none); 0
 * when written */
/* the core file of game G's own core, as the row GPU clock chose: the ES2 profile's folder has its core for two
 * clocks as the shared one has (es2core, "Pinedra ES2" at 125 MHz and "Pinedra ES2 100 MHz") */
static const char *own_core_now(int g)
{
    static const char slow[] = ES2_CORE " 100 MHz";
    const char *c = core_file_of(g);
    char p[1100];
    snprintf(p, sizeof p, "%s/%s.rbf", root, slow);
    return !strcmp(c, ES2_CORE) && gpu_mhz_now == 100 && access(p, F_OK) == 0 ? slow : c;
}

/* the core file a shortcut for the game core NAME loads (NULL: Config's own) */
static const char *mgl_core(const char *name)
{
    if (!name)
        return SHARED_CORE;
    for (int g = 0; g < NGAMES; g++)
        if (core_file_of(g) && !strcmp(core_of(g), name))
            return own_core_now(g);
    return game_core();
}

static int mgl_write_f(const char *mgl, const char *name, const char *file)
{
    FILE *f = fopen(mgl, "w");
    if (!f)
        return -1;
    fprintf(f, "<mistergamedescription>\n  <rbf>%s/%s</rbf>\n", card_rel(), mgl_core(name));
    if (name) {
        char set[300];
        mgl_setname(set, sizeof set, name);
        fprintf(f, "  %s\n", set);
    }
    if (file)
        fprintf(f, "  <file delay=\"0\" type=\"f\" index=\"0\" path=\"%s\"/>\n", file);
    fprintf(f, "</mistergamedescription>\n");
    if (fclose(f) != 0) {
        unlink(mgl);
        return -1;
    }
    return 0;
}

static int mgl_write(const char *mgl, const char *name) { return mgl_write_f(mgl, name, NULL); }

/* whether the shortcut MGL is mgl_write_f's for NAME and FILE (NULL: one without a file line) (a shortcut of a version
 * before, with same_dir="1", is not: it is made anew) */
static int mgl_names_f(const char *mgl, const char *name, const char *file)
{
    char rbf[1200], set[300], fp[200], buf[2048];
    snprintf(fp, sizeof fp, "path=\"%s\"", file ? file : "");
    snprintf(rbf, sizeof rbf, "<rbf>%s/%s</rbf>", card_rel(), mgl_core(name));
    mgl_setname(set, sizeof set, name);
    FILE *f = fopen(mgl, "r");
    if (!f)
        return 0;
    size_t k = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[k] = 0;
    return strstr(buf, rbf) && strstr(buf, set) && (file ? strstr(buf, fp) != NULL : !strstr(buf, "<file"));
}

static int shared_core(void)
{
    char p[1100];
    snprintf(p, sizeof p, "%s/%s.rbf", root, SHARED_CORE);
    return access(p, F_OK) == 0;
}

/* a game's own core file is there */
static int core_there(int g)
{
    char p[1100];
    snprintf(p, sizeof p, "%s/%s.rbf", root, core_file_of(g));
    return access(p, F_OK) == 0;
}


/* the cores' names p_ (0.10.0): what MiSTer keeps by a core's name before is copied to the new name
 * where it has nothing yet (its settings, config/NAME.CFG and NAME_*.cfg, and the controller maps,
 * config/inputs/NAME_input_*.map: copied, not moved, as a core of another project with the same name
 * may own them, which was the collision). With the shared core there (0.13.0) the games' own core
 * files go, by either name, in their folders and in the menu folder (where an earlier
 * version put them): an update's database or package no longer has them, a card set up by hand
 * still did */
static int cfg_copy(const char *from, const char *to)
{
    FILE *in = fopen(from, "rb"), *out = in ? fopen(to, "wb") : NULL;
    if (!out) {
        if (in)
            fclose(in);
        return 0;
    }
    char buf[8192];
    size_t k;
    int ok = 1;
    while ((k = fread(buf, 1, sizeof buf, in)) > 0)
        ok &= fwrite(buf, 1, k, out) == k;
    fclose(in);
    ok = fclose(out) == 0 && ok;
    if (!ok)
        unlink(to);
    return ok;
}

/* what MiSTer keeps by the name OLD (config/OLD.CFG, OLD_*.cfg, inputs/OLD_input_*.map) copied to
 * the name NOW_N where it has nothing yet */
static void names_copy(const char *cfg, const char *inputs, const char *old, const char *now_n)
{
    size_t ol = strlen(old);
    for (int pass = 0; pass < 2; pass++) {
        const char *dir = pass ? inputs : cfg;
        DIR *d = opendir(dir);
        struct dirent *e;
        while (d && (e = readdir(d))) {
            const char *rest = e->d_name + ol;
            if (strncmp(e->d_name, old, ol) || !(pass ? !strncmp(rest, "_input_", 7) : (*rest == '.' || *rest == '_')))
                continue;
            char from[4096], to[4096], nn[600];
            struct stat st;
            snprintf(nn, sizeof nn, "%s%s", now_n, rest);
            if (!join(from, sizeof from, dir, e->d_name) || !join(to, sizeof to, dir, nn))
                continue;
            if (stat(from, &st) != 0 || !S_ISREG(st.st_mode) || access(to, F_OK) == 0)
                continue;
            if (cfg_copy(from, to))
                printf("Kept for %s: %s\n", now_n, to);
        }
        if (d)
            closedir(d);
    }
}

static void names_settle(void)
{
    char cfg[1100], inputs[1200];
    snprintf(cfg, sizeof cfg, "%s/config", fat_base());
    snprintf(inputs, sizeof inputs, "%s/inputs", cfg);
    if (!shared_core())
        return;                         /* a package before 0.13.0's: its cores stay */
    /* Config's own by its name before: its OSD's settings, its controller map */
    names_copy(cfg, inputs, OLD_CORE, CONFIG_CORE);
    for (int g = 0; g < NGAMES; g++) {
        const char *now_n = core_of(g), *old = core_old(g);
        for (int k = 0; k < 4; k++) {
            char f[1400];
            if (k < 2)
                snprintf(f, sizeof f, "%.900s/%s/%s.rbf", root, GAMES[g].dir, k % 2 ? old : now_n);
            else
                snprintf(f, sizeof f, "%.1300s/%s.rbf", menu_dir(), k % 2 ? old : now_n);
            if (access(f, F_OK) == 0 && unlink(f) == 0)
                printf("A game's own core removed (they share Pinedra Collection's): %s\n", f);
        }
        if (strcmp(now_n, old))
            names_copy(cfg, inputs, old, now_n);
    }
}

/* ---- a title's own names for the pad's buttons (0.54.0: padnames.h) ----------------------------------
 * A title with a file buttons.txt in its folder gets an entry of the arcade kind in the menu folder, NAME.mra, in
 * place of the shortcut NAME.mgl: MiSTer's main program takes the names of its "Define buttons" dialog from such
 * an entry, and it loads the entry's core from the folder "cores" in Pinedra's menu folder, where a copy of the
 * core's file is kept for it (the menu does not list that folder: its name has no '_'). The entry starts the
 * game as the shortcut does, by its <setname>. Not for a port with its own MiSTer main (its shortcut carries a
 * file), and not while the menu folder is inside another of the menu's folders: main would then look for the
 * core in that folder's "cores", which is not Pinedra's to write to. Such a title keeps its shortcut and the
 * buttons' standard names */
#define MRA_CORES "cores"
/* (and MiSTer.ini, which such an entry makes main read another section of: arc_check, with the notices) */
static int arc_lines;                   /* the settings lines MiSTer.ini wants and has not; 0: none */
static int arc_due;                     /* the menu's entries changed: MiSTer.ini is looked at again */
static void arc_open(void);

/* the menu folder is where main looks for an entry's core from */
static int mra_place(void)
{
    char e[1400], c[1400], w[1400];
    snprintf(e, sizeof e, "%.1300s/x.mra", menu_dir());
    pad_cores_dir(e, fat_base(), c, sizeof c);
    snprintf(w, sizeof w, "%.1300s/" MRA_CORES, menu_dir());
    return !strcmp(c, w);
}

/* game G's names from its buttons.txt: 1 with them in P. A file with a fault counts as none, said once */
static int btn_names(int g, pad_names *p)
{
    static unsigned char said[512];
    char f[1400], text[4096], err[160];
    snprintf(f, sizeof f, "%.900s/%s/buttons.txt", root, GAMES[g].dir);
    FILE *in = fopen(f, "r");
    if (!in)
        return 0;
    size_t k = fread(text, 1, sizeof text - 1, in);
    fclose(in);
    text[k] = 0;
    if (pad_parse(text, p, err, sizeof err) == 0)
        return 1;
    if (g < (int)sizeof said && !said[g]) {
        said[g] = 1;
        printf("%s: %s (the buttons keep their standard names)\n", f, err);
    }
    return 0;
}

/* game G gets an entry of the arcade kind: its names in P */
static int mra_game(int g, pad_names *p) { return !main_game(g) && mra_place() && btn_names(g, p); }

/* game G's entry in the menu folder as it is there, of either kind: its path in P, 0 without one */
static int entry_there(int g, char *p, size_t n)
{
    snprintf(p, n, "%s/%s.mra", menu_dir(), GAMES[g].name);
    if (access(p, F_OK) == 0)
        return 1;
    snprintf(p, n, "%s/%s.mgl", menu_dir(), GAMES[g].name);
    return access(p, F_OK) == 0;
}

/* a core's file (below root, without .rbf: mgl_core) without its folder: the name main looks an entry's core up by */
static const char *mra_rbf(const char *core)
{
    const char *s = strrchr(core, '/');
    return s ? s + 1 : core;
}

/* 1 when the file P holds exactly TEXT */
static int text_is(const char *p, const char *text)
{
    char buf[4096];
    FILE *f = fopen(p, "r");
    if (!f)
        return 0;
    size_t k = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[k] = 0;
    return !strcmp(buf, text);
}

static int text_put(const char *p, const char *text)
{
    FILE *f = fopen(p, "w");
    if (!f)
        return -1;
    int ok = fputs(text, f) >= 0;
    if (fclose(f) != 0 || !ok) {
        unlink(p);
        return -1;
    }
    return 0;
}

/* the copy of the core CORE for the entries, cores/NAME.rbf in the menu folder: made when it is missing or is
 * not the file of Pinedra's folder any more (another size or time: an update's new core). 0 when it is there */
static int mra_core_copy(const char *core)
{
    char src[1400], dir[1400], to[1700], tmp[1700];
    struct stat a, b;
    snprintf(src, sizeof src, "%.1000s/%s.rbf", root, core);
    snprintf(dir, sizeof dir, "%.1300s/" MRA_CORES, menu_dir());
    snprintf(to, sizeof to, "%s/%s.rbf", dir, mra_rbf(core));
    if (stat(src, &a) != 0)
        return -1;
    if (stat(to, &b) == 0 && a.st_size == b.st_size && llabs((long long)a.st_mtime - (long long)b.st_mtime) <= 2)
        return 0;
    mkdir(dir, 0755);
    snprintf(tmp, sizeof tmp, "%s/%s.new", dir, mra_rbf(core));
    if (!cfg_copy(src, tmp))
        return -1;
    struct timespec ts[2] = { a.st_atim, a.st_mtim };
    utimensat(AT_FDCWD, tmp, ts, 0);
    if (rename(tmp, to) != 0) {
        unlink(tmp);
        return -1;
    }
    printf("For the entries with their own button names: %s\n", to);
    return 0;
}

/* the copies in the menu folder MENU that no entry needs (NEED: the NN core names that stay) go, and the folder
 * with the last. Pinedra's cores alone, by their names */
static void mra_cores_tidy(const char *menu, const char *need[], int nn)
{
    char dir[1400];
    snprintf(dir, sizeof dir, "%.1300s/" MRA_CORES, menu);
    DIR *d = opendir(dir);
    struct dirent *e;
    while (d && (e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (l < 5 || strncmp(e->d_name, "Pinedra ", 8))
            continue;
        const char *ext = e->d_name + l - 4;
        int keep = 0;
        for (int i = 0; i < nn && !strcmp(ext, ".rbf"); i++)
            keep |= strlen(need[i]) == l - 4 && !strncmp(need[i], e->d_name, l - 4);
        if (keep || (strcmp(ext, ".rbf") && strcmp(ext, ".new")))
            continue;
        char f[1700];
        snprintf(f, sizeof f, "%s/%.255s", dir, e->d_name);
        unlink(f);
    }
    if (d)
        closedir(d);
    rmdir(dir);                         /* (when nothing is left in it) */
}

/* the shortcuts written or removed; MSG: what changed last */
/* Pinedra's shortcuts out of a menu folder FROM, which goes when nothing else is left in it */
static void menu_clear(const char *from)
{
    char p[1400];
    snprintf(p, sizeof p, "%s/ %s.mgl", from, CONFIG_CORE);
    unlink(p);
    snprintf(p, sizeof p, "%s/ %s.mgl", from, OLD_CORE);
    unlink(p);
    for (int g = 0; g < NGAMES; g++) {
        snprintf(p, sizeof p, "%s/%s.mgl", from, GAMES[g].name);
        unlink(p);
        snprintf(p, sizeof p, "%s/%s.mra", from, GAMES[g].name);
        unlink(p);
    }
    mra_cores_tidy(from, NULL, 0);
    rmdir(from);
}

/* the folder by its name before 0.32.0 (_Pinedra GPU: Pinedra Collection names the players' release since
 * 2026-12-06, Pinedra GPU is the core and the driver), in the same place of the menu: renamed whole when the
 * new one is not there yet, else emptied of Pinedra's shortcuts and taken away */
static void menu_old_name(void)
{
    const char *e = getenv("PND_CORES");
    if (e && *e)
        return;
    char nw[1300], old[1300];
    struct stat st;
    snprintf(nw, sizeof nw, "%s", menu_dir());
    snprintf(old, sizeof old, "%.*s%s", (int)(strlen(nw) - strlen(MENU_NAME)), nw, OLD_MENU_NAME);
    if (stat(old, &st) != 0 || !S_ISDIR(st.st_mode))
        return;
    if (stat(nw, &st) != 0 && rename(old, nw) == 0) {
        printf("MiSTer's menu: the folder is called Pinedra Collection now\n");
        return;
    }
    menu_clear(old);
}

static void meta_write(void);

static int cores_sync(char *msg, size_t n)
{
    struct stat st;
    int changed = 0;
    menu_old_name();
    mkdir(menu_dir(), 0755);
    if (stat(menu_dir(), &st) != 0 || !S_ISDIR(st.st_mode))
        return 0;
    char ccore[1100], cmgl[1100];
    snprintf(ccore, sizeof ccore, "%s/config/%s.rbf", root, CONFIG_CORE);
    snprintf(cmgl, sizeof cmgl, "%s/ %s.mgl", menu_dir(), CONFIG_CORE);
    if (access(ccore, F_OK) == 0) {
        /* a version before's core in the folder (" Pinedra Config.rbf" until 20261107b, a date in
         * its name too): the shortcut takes its place; and the shortcut by the name before
         * (" Pinedra Config.mgl" before the rename) goes */
        DIR *d = opendir(menu_dir());
        struct dirent *e;
        while (d && (e = readdir(d)))
            if (!fnmatch(" " OLD_CORE "*.rbf", e->d_name, 0) || !fnmatch(" " CONFIG_CORE "*.rbf", e->d_name, 0)
                || !strcmp(e->d_name, " " OLD_CORE ".mgl")) {
                char old[1400];
                snprintf(old, sizeof old, "%s/%s", menu_dir(), e->d_name);
                unlink(old);
            }
        if (d)
            closedir(d);
        if (access(cmgl, F_OK) != 0 && mgl_write(cmgl, NULL) == 0)
            printf("In MiSTer's menu now: %s\n", CONFIG_CORE);
    }
    int shared = shared_core(), nneed = 0;
    const char *need[8];                /* the cores the entries of the arcade kind load: their copies stay */
    for (int g = 0; g < NGAMES; g++) {
        char mgl[1100], mra[1100], text[2048];
        snprintf(mgl, sizeof mgl, "%s/%s.mgl", menu_dir(), GAMES[g].name);
        snprintf(mra, sizeof mra, "%s/%s.mra", menu_dir(), GAMES[g].name);
        int have = access(mgl, F_OK) == 0, want = ready(g) && (core_file_of(g) ? core_there(g) : shared);
        int have_mra = access(mra, F_OK) == 0;
        const char *fp = main_path(g);
        /* a title with its own button names: the entry of the arcade kind, the shortcut's place taken. Without
         * the core's copy (no room on the card) or the entry, the shortcut as before */
        pad_names pn;
        const char *core = mgl_core(core_of(g));
        if (want && mra_game(g, &pn) && pad_mra(text, sizeof text, mra_rbf(core), core_of(g), &pn) > 0 &&
            mra_core_copy(core) == 0 && (text_is(mra, text) || text_put(mra, text) == 0)) {
            int k = 0;
            while (k < nneed && strcmp(need[k], mra_rbf(core)))
                k++;
            if (k == nneed && nneed < (int)(sizeof need / sizeof need[0]))
                need[nneed++] = mra_rbf(core);
            if (have)
                unlink(mgl);
            if (!have && !have_mra) {
                snprintf(msg, n, "In MiSTer's menu now: %s", GAMES[g].name);
                printf("%s\n", msg);
                changed++;
            } else if (!have_mra)
                printf("With its own button names in MiSTer's menu now: %s\n", GAMES[g].name);
            continue;
        }
        if (have_mra && want) {
            /* no longer of that kind (its buttons.txt gone, the menu folder inside another now): the shortcut */
            if (mgl_write_f(mgl, core_of(g), fp) == 0) {
                unlink(mra);
                printf("Shortcut made anew: %s\n", GAMES[g].name);
            }
            continue;
        }
        if (have_mra) {
            if (!data_gone(g) && unlink(mra) == 0) {
                snprintf(msg, n, "Out of MiSTer's menu (no data): %s", GAMES[g].name);
                printf("%s\n", msg);
                changed++;
            }
            if (have)
                unlink(mgl);
            continue;
        }
        if (want && have && !mgl_names_f(mgl, core_of(g), fp)) {
            /* a shortcut to a game's own core file (before 0.13.0): made anew, to the shared one;
             * gibletto's ports': to the version the Version row chose; one with same_dir="1" (before
             * 0.39.2, gibletto's and hust's ports before 0.39.3): without */
            if (mgl_write_f(mgl, core_of(g), fp) == 0) {
                snprintf(msg, n, "Shortcut made anew: %s", GAMES[g].name);
                printf("%s\n", msg);
            }
        } else if (want && !have) {
            if (mgl_write_f(mgl, core_of(g), fp) != 0)
                continue;
            snprintf(msg, n, "In MiSTer's menu now: %s", GAMES[g].name);
            printf("%s\n", msg);
            changed++;
        } else if (!want && have && !data_gone(g) && unlink(mgl) == 0) {
            snprintf(msg, n, "Out of MiSTer's menu (no data): %s", GAMES[g].name);
            printf("%s\n", msg);
            changed++;
        }
    }
    if (changed > 1)
        snprintf(msg, n, "MiSTer's menu: %d games added or taken out", changed);
    mra_cores_tidy(menu_dir(), need, nneed);
    arc_due = 1;                        /* (MiSTer.ini by the entries there now: arc_check) */
    meta_write();                       /* pnd_titles.json: the games that have a shortcut now */
    return changed;
}

/* the menu folder from FROM to where the setting now says: renamed whole where nothing is there
 * yet (the card's own file system), else the shortcuts made there and Pinedra's taken out of FROM,
 * which goes if nothing else is left in it; 0 when it could not be made */
static int menu_move(const char *from)
{
    char to[1300], msg[128];
    struct stat st;
    snprintf(to, sizeof to, "%s", menu_dir());
    if (!strcmp(from, to))
        return 1;
    if (stat(from, &st) == 0 && stat(to, &st) != 0 && rename(from, to) == 0) {
        cores_sync(msg, sizeof msg);    /* (anything missing there) */
        return 1;
    }
    cores_sync(msg, sizeof msg);
    if (stat(to, &st) != 0)
        return 0;
    menu_clear(from);
    return 1;
}

static long long du_sum;
static int du_add(const char *p, const struct stat *st, int flag, struct FTW *f)
{
    (void)p, (void)f;
    if (flag == FTW_F)
        du_sum += st->st_size;
    return 0;
}

/* the sizes, in a thread of their own: a few seconds over the card */
static _Atomic int sizes_running;
static void *sizes_thread(void *arg)
{
    (void)arg;
    for (int i = 0; i < NGAMES; i++) {
        char p[1024], alt[256];
        /* a demo in a directory of its own beside the full game's (Quake II's q2demo/) counts that */
        const char *sd = GAMES[i].size_dir, *s;
        int k = gs[i].data;
        if (sd[0] && k > 0 && (s = strchr(GAMES[i].data[k], '/'))) {
            snprintf(alt, sizeof alt, "%.*s", (int)(s - GAMES[i].data[k]), GAMES[i].data[k]);
            sd = alt;
        }
        snprintf(p, sizeof p, "%.511s/%s", gdata[i], sd);
        du_sum = 0;
        if (nftw(p, du_add, 16, FTW_PHYS) != 0)
            du_sum = 0;
        atomic_store(&gs[i].bytes, du_sum);
    }
    atomic_store(&sizes_running, 0);
    return NULL;
}

static void sizes_start(void)
{
    if (atomic_exchange(&sizes_running, 1))
        return;
    pthread_t th;
    if (pthread_create(&th, NULL, sizes_thread, NULL) == 0)
        pthread_detach(th);
    else
        atomic_store(&sizes_running, 0);
}

/* ---- the settings -------------------------------------------------------------------------- */


/* a game's: its run.sh reads them (settings.sh) */
static const setting SETTINGS[] = {
    { "Resolution", "res", NULL, NRES, RES_DEF,
      { "480 x 360 (4:3)", "640 x 360 (16:9)", "640 x 480 (4:3)", "720 x 540 (4:3)", "800 x 600 (4:3)",
        "960 x 540 (16:9)", "960 x 720 (4:3)", "1024 x 768 (4:3)", "1280 x 720 (16:9)", "1280 x 1024 (5:4)",
        "1440 x 1080 (4:3)", "1920 x 1080 (16:9)" },
      { "480x360", "640x360", "640x480", "720x540", "800x600", "960x540", "960x720", "1024x768", "1280x720",
        "1280x1024", "1440x1080", "1920x1080" } },
    { "Vertical sync", "vsync", "Syncs to the display's refresh: no tearing, but the frame rate is capped at the "
        "refresh rate.", 3, 0,
      { "Game's choice", "Off", "On" }, { "game", "0", "1" } },
    /* no Multisampling row since 0.7.12 (core 1.0.0 takes two samples a pixel where the row said
     * 4x; to turn it off, a player uses the game's config files): msaa=0 in the game's file, written by
     * hand, is the driver's PND_MSAA=0 (settings.sh), and save_file keeps the line */
    { "Show FPS", "fps", "The game's own FPS counter. Set on every launch, overriding the game's own menu.", 2, 0,
      { "Off", "On" }, { "0", "1" } },
    /* the driver's PND_HZ (driver 0.5.12): the HDMI screen at the rate a game holds, every frame shown for
     * the same time */
    { "Frame rate", "hz", "Locks the HDMI output to a fixed rate, so every frame is shown equally long. Pick a rate "
      "the game can hold. Needs a FreeSync TV, except 25, 30, 50 and 60, which work on any TV.", 17, 0,
      { "Off", "25 fps", "30 fps", "35 fps", "40 fps", "45 fps", "50 fps", "55 fps", "60 fps", "65 fps", "70 fps",
        "75 fps", "80 fps", "85 fps", "90 fps", "95 fps", "100 fps" },
      { "0", "25", "30", "35", "40", "45", "50", "55", "60", "65", "70", "75", "80", "85", "90", "95", "100" } },
    /* after the four every game has, a game's own one (set_own): the textures' bits for the games
     * that do not store theirs in 16 already and have textures the switch takes (the driver's
     * PND_TEX16, driver 0.5.11; "Smart" names 1) */
    { "Textures", "tex16", "16 bit textures: a few percent more FPS, slightly fewer colors. Smart keeps transparent "
      "ones (smoke, glass) at 32 bit.", 3, 0,
      { "32 bit", "Smart 16 bit", "16 bit, all" }, { "0", "1", "2" } },
    /* Quake III's games only */
    { "Auto download", "dl", "Downloads missing maps and mods when you join a server. Set on every launch, "
      "overriding the game's own menu.", 2, 0, { "On", "Off" }, { "1", "0" } },
    /* no row of its own: the Resolution row's first entry, "640 x 240" (res.h), in every game's row
     * since 0.18.0 (before, Settings' switch "Enable 240p mode"). 640 x 480 with the driver's PND_240P
     * (driver 0.5.15): the game's picture drawn in 240 lines, which a 15 kHz CRT shows without
     * interlace. Written only while it is on (save_game) */
    { "240p", "crt_240p", NULL, 2, 0, { "Off", "On" }, { "0", "1" } },
    /* Tomb Raider's own row (Fast by default: at a spot of level 1 the game went down to 47 fps). The
     * engine draws from the game's texture pages without mipmaps, and far walls sampled from the full-size
     * pages miss the core's texture cache at nearly every pixel; the driver's PND_MIPMAPS gives such
     * textures its levels (driver 0.5.20: that spot from 48 to 93 frames a second with 1, 78 with 2) */
    { "Mipmaps", "mipmaps", "Mipmaps for distant textures: much faster in big rooms, softer in the distance. Smooth "
      "blends between mip levels (trilinear) and gains less. Off: the original look, sharp and grainy far away.", 3, 1,
      { "Off", "Fast", "Smooth" }, { "0", "1", "2" } },
    /* the games on the Doom engine's first row, above Resolution (0.19.0): a map pack or mod from addons/
     * in the game's data folder (addons.h). Its options are the files there, so it is not one of this
     * table's kind: its value is addon_sel's, its line addon=NAME (save_game), its menu pk_open_game's;
     * this entry gives the label, the key and "None" */
    { "Selected Add-on", "addon", NULL, 1, 0, { "None" }, { "" } },
    /* gibletto's ports' only row (0.21.0): which version Launch starts, as his shortcuts name it to his
     * main (main_list's order: MAIN_VERS); its menu lists the versions whose data is there */
    { "Version", "version", "Which version Launch starts: the arcade game or the Dreamcast version. Only the "
      "versions whose files are installed are listed.", 2, 0, { "Arcade", "Dreamcast" }, { "arcade", "dc" } },
    { "Version", "version", "Which version Launch starts: the arcade game (Japan or USA, by its GD-ROM) or the "
      "Dreamcast version. Only the versions whose files are installed are listed.", 3, 0,
      { "Arcade", "Arcade USA", "Dreamcast" }, { "arcade", "arcade-0008", "dc" } },
    /* Marvel vs. Capcom 2's frame rate (0.24.0, the names his): gibletto's rate= (0.7.2) in his
     * games/mvc2/mvc2.cfg, by which his game paces its frames and the analog output, and the driver's
     * PND_HZ in his games/mvc2/env.txt (for FreeSync): main_rate_files. One for each version, each
     * remembered, the row showing the chosen version's (59.94 Hz, Dreamcast the Dreamcast version's
     * default, Arcade 31kHz the others') */
    { "Frame rate", "rate_arcade", "The game's speed, for HDMI and analog video too. No picture at 59.01 Hz? Hold "
      "Start and Coin to quit, then choose another.", 4, 2,
      { "60 Hz", "59.94 Hz, Dreamcast", "59.79 Hz, Arcade 31kHz", "59.01 Hz, Arcade 15kHz" },
      { "60", "dc", "arcade", "arcade15" } },
    { "Frame rate", "rate_dc", "The game's speed, for HDMI and analog video too. No picture at 59.01 Hz? Hold "
      "Start and Coin to quit, then choose another.", 4, 1,
      { "60 Hz", "59.94 Hz, Dreamcast", "59.79 Hz, Arcade 31kHz", "59.01 Hz, Arcade 15kHz" },
      { "60", "dc", "arcade", "arcade15" } },
    /* gibletto's unlock = all and freeplay = on, in his own GAME.cfg, which his game's menus write as well:
     * the rows' values are his file's (MAIN_FILE) */
    { "Unlock all", "unlock", "Every character, colour and stage on the select screen, in both versions. The unlocks "
      "the game saves stay its own.", 2, 0, { "Off", "On" }, { "0", "1" } },
    { "Free play", "freeplay", "The arcade game without coins: Start begins a game. The arcade's test menu sets the "
      "same.", 2, 0, { "Off", "On" }, { "0", "1" } },
    /* ... Capcom vs. SNK 2's (the same rows): his 0.2 unlocks in the Dreamcast version alone; it has no
     * frame rate of its own (59.94, paced by the screen) */
    { "Unlock all", "unlock_dc", "Every hidden fighter, in every version, and on the Dreamcast the hidden stages and "
      "secrets too. The memory card keeps only what was won.", 2, 0, { "Off", "On" }, { "0", "1" } },
    { "Free play", "freeplay_arcade", "The arcade game without coins: Start begins a game. For both arcade discs.", 2, 0,
      { "Off", "On" }, { "0", "1" } },
    /* both games' 240 lines (0.24.2, 480 or 240 lines for both): PND_240P in his games/GAME/env.txt,
     * which his start scripts read (MAIN_FILE); 640 x 480 the default */
    { "Resolution", "res_240", "640 x 240 draws the game in 240 lines, which a 15 kHz CRT shows without interlace or "
      "flicker. Keep 640 x 480 for HDMI.", 2, 0, { "640 x 480", "640 x 240 (240p)" }, { "0", "1" } },  /* (RES_240P_TEXT's) */
    /* a game's own analog signal (0.28.0; a player behind a scaler, direct video, switched Settings,
     * Display before each game, some in 240p and others in 480p; a row of its own, as 480i and 480p in the
     * Resolution row would mix the game's pixels with the signal in one row). The row under Resolution on
     * every game's page, gibletto's two under theirs: the daemon holds it in the core at the game's load
     * over all.cfg's analog (pinedrad.sh game_scan); 15 kHz keeps Settings, Display's 15 kHz lines. Written
     * only while set (save_game) */
    { "Analog video", "analog_scan", "This game's analog signal, on HDMI too with direct video. As in Settings follows "
      "Settings, Display. 15 kHz for TVs, 31 kHz (480p) for VGA monitors and scalers.", 3, 0, { "As in Settings", "15 kHz", "31 kHz (480p)" }, { "0", "15", "31" } },
    /* Marvel vs. Capcom 2's Region (0.29.0; his 0.7.5's region= in mvc2.cfg, the arcade game's): the
     * board's country, his file's word for it (MAIN_FILE, a row of several values: on NULL), usa his
     * default */
    { "Region", "region_arcade", "The arcade board's country. Japan has its own unlock order, computer difficulty and "
      "some names and pictures. A change resets the test menu's settings to that country's defaults.", 5, 0,
      { "USA", "Japan", "Export", "Korea", "Australia" }, { "usa", "japan", "export", "korea", "australia" } },
    /* the shooters' look on the gamepad (0.35.0, players' wish): invert_look=, which settings.sh hands their run.sh
     * (pnd_invert_set), each game in its own way, never the mouse. The row after a game's own (invert_row) */
    { "Invert look", "invert_look", "Pushing the right stick up looks down, and down looks up. The mouse isn't "
      "affected. Set on every launch. In Doom, Heretic and Hexen the stick looks up and down only with mouse look "
      "(free look) on in the game's menu.", 2, 0, { "Off", "On" }, { "0", "1" } },
    /* Ikaruga's own options (0.35.0), its OSD's as well: hust's MiSTer main keeps them in games/ikaruga/options.txt,
     * read and written here as it reads and writes them (ika_read, ika_write), never in Collection's file; its
     * Resolution is SET_RES_MAIN's row */
    { "3D textures", "ika_textures", "How the 3D textures look at 640 x 240 (360 x 480 with Rotate). Soft is lighter "
      "on the GPU.", 2, 0,
      { "Sharp", "Soft" }, { "0", "1" } },
    { "Chain box", "ika_chain", "The chain counter's box. Large stays readable at 240 lines, Original is the "
      "arcade's.", 2, 0, { "Large", "Original" }, { "0", "1" } },
    { "Mipmaps", "ika_mipmaps", "On keeps the heavy stages at full speed. Off draws the textures as the arcade "
      "does.", 2, 0, { "On", "Off" }, { "0", "1" } },
    { "Rotate", "ika_rotate", "The game is made for a monitor on its side. On turns the picture upright for a screen "
      "that lies flat. Leave it Off for a monitor on its side.", 2, 0, { "Off", "On" }, { "0", "1" } },
    { "Flip", "ika_flip", "Turns the picture upside down, for a monitor on its side the other way round. With "
      "Rotate On, the picture turns the other way.", 2, 0, { "Off", "On" }, { "0", "1" } },
    { "HDMI integer scale", "ika_hdmi_scale", "On scales the HDMI picture by whole multiples of the game's lines. "
      "Off leaves it to MiSTer.ini.", 2, 0, { "Off", "On" }, { "0", "1" } },
    /* Tyrian's own row: the port's patch (ports/tyrian) reads TYRIAN_INERTIA, which its run.sh sets from it */
    { "Ship inertia", "inertia", "Original: the ship speeds up over a few frames and drifts on after you let go, as "
      "in 1995. Off: full speed at once and a stop the moment you let go. The game's own demos keep the original.",
      2, 0, { "Original", "Off" }, { "1", "0" } },
    /* hust's NAOMI ports (0.49.0): Chaos Field's and Border Down's from Collection's file, Ikaruga's and Under
     * Defeat's their OSD's line of the same name (bios_path) */
    { "NAOMI BIOS", "naomi_bios", "Starts through the arcade board's BIOS (from the game's zip or naomi.zip). Test "
      "during its logo opens the system menu.", 2, 0, { "Off", "On" }, { "0", "1" } },
    /* Virtua Fighter 4 FT's own: a line of Collection's file, which its run.sh reads */
    { "Detail", "full_detail", "Reduced: fighters and stages with fewer triangles, a thinner crowd. Full: every model as "
      "originally, will not hit a solid 30fps.", 2, 0, { "Reduced", "Full" }, { "0", "1" } },
    { "VF.NET", "vfnet", "On reports your cards' records and matches to vfnet.cloud-ip.cc, a player site anyone can see. "
      "It gets your internet address too. The OSD's card page has your login.", 2, 0, { "Off", "On" }, { "0", "1" } },
    /* Donut Dodo's own row: its run.sh loads the port's layout.gd (ports/donutdodo) for it */
    { "CRT layout", "crt_layout", "On moves the score bar down and the whole picture up a little, so that a CRT that hides "
      "the picture's edges (overscan) shows the scores and a level's floor. Nothing is scaled. Leave it Off for HDMI.",
      2, 0, { "Off", "On" }, { "0", "1" } },
    /* Undertale's own row: its run.sh hands gmloader the rooms drawn at 480 lines for it (ports/undertale) */
    { "15 kHz lines", "crt_switch", "240p and 480i changes with the game on a 15 kHz CRT: 240 steady lines, and all 480 "
      "in battles, whose speech bubbles need them. Needs 640 x 480 here and Auto in Settings. HDMI may go black at a change.",
      2, 0, { "As in Settings", "240p and 480i" }, { "0", "1" } },
    /* The native Pilotwings launcher understands these rows when display.sh is installed. */
    { "Graphics", "pw_preset", "Enhanced gives you a sharper picture and more distant detail. Normal uses 640 x 480, "
      "original detail distances and MSAA.", 2, 0, { "Normal", "Enhanced" }, { "normal", "enhanced" } },
    { "Frame rate", "pw_rate", "Draw 60 or 30 frames per second. Flight controls, time and replays run at the same speed.",
      2, 0, { "60 fps", "30 fps" }, { "60", "30" } },
    { "Aspect ratio", "pw_aspect", "4:3 suits a CRT. 16:9 shows more to either side on HDMI. Both outputs share this view.",
      2, 0, { "4:3", "16:9" }, { "4:3", "16:9" } },
    { "Advanced", "pw_panel", "Open the Enhanced settings. Back closes this tab and keeps your choices.",
      1, 0, { "" }, { "" } },
    { "Resolution", "pw_size", "Choose the internal picture size. At 16:9, 640 x 480 is anamorphic for a wide HDMI display.",
      2, 0, { "High", "640 x 480" }, { "auto", "480" } },
    { "Level of detail", "pw_lod", "Extended keeps detailed models visible 25% farther away. Original uses the cartridge distances.",
      2, 0, { "Extended", "Original" }, { "125", "100" } },
    { "Mipmaps", "pw_mips", "Reduce shimmer on distant surfaces. Menus and instruments keep their original textures.",
      2, 0, { "On", "Off" }, { "1", "0" } },
    { "MSAA", "pw_msaa", "Smooth polygon edges. This costs more at high resolutions.",
      2, 0, { "Off", "On" }, { "0", "1" } },
    { "Analogue camera", "pw_camera", "Smooth camera movement with the right stick. Off keeps the original C-button camera.",
      2, 0, { "On", "Off" }, { "1", "0" } },
    { "Restore defaults", "pw_reset", "Restore the five Advanced choices. Keep the current aspect ratio and frame rate.",
      1, 0, { "" }, { "" } },
#ifdef PND_OVERLAY
#include "overlay/config_settings.inc"
#endif
};
#define NSET ((int)(sizeof SETTINGS / sizeof SETTINGS[0]))
#define NCOMMON 4                       /* the settings every game's page shows: SETTINGS' first */
#define SET_VSYNC 1                     /* Vertical sync's (its "Off" is option 1) */
#define SET_HZ 3                        /* Frame rate's */
#define SET_TEX 4                       /* Textures' place in SETTINGS */
#define SET_DL 5                        /* Auto download's */
#define SET_240P 6                      /* the Resolution row's 640 x 240 */
#define SET_MIPS 7                      /* Mipmaps' */
#define SET_ADDON 8                     /* the Doom engine's games' Add-on */
#define SET_VER_MVC2 9                  /* gibletto's ports' Version rows */
#define SET_VER_CVS2 10
#define SET_RATE_ARCADE 11              /* Marvel vs. Capcom 2's Frame rate, its arcade game's (main_rate_files) */
#define SET_RATE_DC 12                  /* ... its Dreamcast version's */
#define SET_UNLOCK 13                   /* ... its Unlock all */
#define SET_FREEPLAY 14                 /* ... its Free play (the arcade game's) */
#define SET_UNLOCK_CVS2 15              /* Capcom vs. SNK 2's Unlock all (the Dreamcast version's) */
#define SET_FREEPLAY_CVS2 16            /* ... its Free play (the arcade discs') */
#define SET_RES_MAIN 17                 /* both games' Resolution, 640 x 480 or 640 x 240 */
#define SET_SCAN 18                     /* every game's Analog video (0.28.0) */
#define SET_REGION_MVC2 19              /* Marvel vs. Capcom 2's Region, its arcade game's (0.29.0) */
#define SET_INVERT 20                   /* the shooters' Invert look (0.35.0) */
#define SET_IKA_TEX 21                  /* Ikaruga's own options (0.35.0, its options.txt): 3D textures */
#define SET_IKA_CHAIN 22                /* ... Chain box */
#define SET_IKA_MIPS 23                 /* ... Mipmaps */
#define SET_IKA_ROTATE 24               /* ... Rotate */
#define SET_IKA_FLIP 25                 /* ... Flip */
#define SET_IKA_SCALE 26                /* ... HDMI integer scale */
#define SET_INERTIA 27                  /* Tyrian's Ship inertia */
#define SET_BIOS 28                     /* hust's NAOMI ports' NAOMI BIOS */
#define SET_DETAIL 29                   /* Virtua Fighter 4 FT's Detail */
#define SET_VFNET 30                    /* ... its VF.NET */
#define SET_DONUT_CRT 31                /* Donut Dodo's CRT layout */
#define SET_UNDERTALE_LINES 32          /* Undertale's 15 kHz lines */
enum { SET_PW_PRESET = SET_UNDERTALE_LINES + 1, SET_PW_RATE, SET_PW_ASPECT, SET_PW_PANEL, SET_PW_SIZE,
       SET_PW_LOD, SET_PW_MIPS, SET_PW_MSAA, SET_PW_CAMERA, SET_PW_RESET };
#define SET_LAST SET_PW_RESET            /* the last public row */
#define MAX_ROWS 12                     /* rows a game's page shows at most */
/* (rows after the last: the overlay's titles' own, numbered in overlay/config_set_defs.inc) */
#ifdef PND_OVERLAY
#include "overlay/config_set_defs.inc"
#else
_Static_assert(NSET == SET_LAST + 1, "SETTINGS: one row for each SET_ define, in order");
#endif
#define RES_240P_TEXT "640 x 240 (240p)"
_Static_assert(NSET <= 64, "load_file presence mask");
static int setv[NGAMES][NSET];
static int pw_available, pw_tab;
static int pw_game(int g) { return pw_available && !strcmp(GAMES[g].id, "pilotwings64"); }
static int pw_rows(int g, int *rows)
{
    int n = 0;
    if (pw_tab) {
        for (int k = SET_PW_PANEL; k <= SET_PW_RESET; k++)
            rows[n++] = k;
    } else {
        rows[n++] = SET_PW_PRESET;
        rows[n++] = SET_PW_RATE;
        if (setv[g][SET_PW_PRESET]) {
            rows[n++] = SET_PW_ASPECT;
            rows[n++] = SET_PW_PANEL;
        }
        rows[n++] = SET_SCAN;
    }
    return n;
}

/* A game's row's value K as the page and its menu name it, and the row's help: the row's own, but for Ikaruga's
 * Resolution (0.35.0), which names what the game draws. Its options.txt keeps lines=240 or 480 whatever Rotate says,
 * and with Rotate hust's port turns that picture: 640 x 240 becomes 360 x 480 (Pinedra's driver puts it in the middle
 * of a 640 x 480 frame, so every screen shows it upright and in shape), 640 x 480 becomes 480 x 640, which only
 * HDMI's scaler can show */
static int ika_turned(int g) { return !strcmp(GAMES[g].id, "ikaruga") && setv[g][SET_IKA_ROTATE] == 1; }

static const char *opt_text(int g, int k, int v)
{
    if (k == SET_PW_SIZE && !v)
        return setv[g][SET_PW_ASPECT] ? "1280 x 720" : "1024 x 768";
    if (k == SET_RES_MAIN && ika_turned(g))
        return v == 1 ? "360 x 480" : "480 x 640 (HDMI)";
    if (k == SET_RES_MAIN && !strcmp(GAMES[g].id, "ikaruga"))
        return v == 1 ? "640 x 240" : "640 x 480";
    return SETTINGS[k].opt[v];
}

static const char *set_help(int g, int k)
{
    if (k == SET_RES_MAIN && ika_turned(g))
        return "With Rotate, 360 x 480 is the turned picture in 480 lines, black at the sides: 480p on a VGA monitor, "
               "480i on a 15 kHz TV (240p with Settings, Display, 15 kHz lines set to Progressive). 480 x 640 is "
               "sharper but heavier on the GPU, and only for HDMI.";
    if (k == SET_RES_MAIN && !strcmp(GAMES[g].id, "ikaruga"))
        return "640 x 240 is lighter on the GPU, and a 15 kHz CRT shows it without interlace or flicker. 640 x 480 is "
               "sharper, but the heaviest stages can slow down.";
    return SETTINGS[k].help;
}

/* Config's own */
static const setting CSETTINGS[] = {
    { "Screen", "screen", "Pinedra Collection's own resolution. 640 x 480 works on every display, 15 kHz CRTs included. 960 x "
      "540 (half of 1080p), 1024 x 768 and 1280 x 720 are sharper on HDMI. Auto: 1280 x 720 when a display is on "
      "HDMI and MiSTer.ini has no direct_video, else 640 x 480.", 5, 4,
      { "640 x 480 (CRT)", "960 x 540", "1024 x 768", "1280 x 720 (HDMI)", "Auto" },
      { "crt", "960x540", "1024x768", "hdmi", "auto" } },
    { "Size warning", "size_warning", "Warns at launch when integer scaling in MiSTer.ini (vscale_mode 4 or 5) would "
      "output a game's resolution as 540p or 360p, which many TVs can't display.", 2, 0, { "On", "Off" },
      { "1", "0" } },
    /* gibletto's releases asked of GitHub (gl_thread) or not (0.34.0, a player's wish: no UPDATE he cannot clear) */
    { "Check for updates", "update_check", "Asks GitHub for new releases of the ports Pinedra Collection installs from "
      "their authors' GitHub (Marvel vs. Capcom 2, Capcom vs. SNK 2, Ikaruga) while it runs, and marks a game with "
      "UPDATE when there is one. When it starts it also looks for a new release of Pinedra and tells you about "
      "it, and after an update of Pinedra it downloads the new programs of the games you have installed, in the "
      "background. Off asks nothing, downloads no title pictures and no programs and shows no UPDATE: the "
      "games stay as they are until you turn it on again.", 2, 0, { "On", "Off" },
      { "1", "0" } },
    /* the theme: the accent's and the background's colours and what stands behind the pages (ui.c's
     * UI_THEMES, in its order: the values are its ids) */
    { "Theme", "theme", "", 3, 0, { "Pinedra", "Christmas", "New Year" }, { "pinedra", "christmas", "newyear" } },
    /* the lines in MiSTer.ini that keep its section [arcade] from the titles with their own button names (0.54.0):
     * nothing to choose, the row opens the question (arc_open) and is listed only while the lines are wanted and
     * not there (row_shown) */
    { "Arcade settings", "arcade_ini", "Your MiSTer.ini has a section for arcade cores, [arcade], and MiSTer also "
      "applies it to the games that show their own button names. Pinedra Collection can add a few lines to "
      "MiSTer.ini so these games keep the settings they have now.", 1, 0, { "Not added" }, { "0" } },
};
#define CSET_WARN 1                     /* Size warning's row in CSETTINGS */
#define CSET_UPDCHK 2                   /* Check for updates' */
#define CSET_THEME 3                    /* Theme's */
#define CSET_ARCADE 4                   /* Arcade settings' */
#define NCSET ((int)(sizeof CSETTINGS / sizeof CSETTINGS[0]))
static int csetv[NCSET];

/* every game's and Config's (settings/all.cfg: settings.sh; the position: pinedrad.sh). Their
 * options are filled in at the start (all_options) */
static setting ASETTINGS[] = {
    { "CRT visible area", "crt_area", "CRTs hide the picture's edges (overscan), and the HUD with them. Smaller "
      "values shrink every game at 640 x 480, and Pinedra Collection, into the middle of the screen. Pick the largest value "
      "where the yellow frame shows on all four sides. HDMI resolutions aren't affected.", 21, 20,
      { 0 }, { 0 } },
    { "CRT picture left / right", "crt_hpos", "Shifts the picture left or right on the analog output, for all games "
      "and Pinedra Collection, like a TV's own position controls. HDMI isn't affected. Move the yellow frame until all four "
      "sides show. If they don't fit, shrink the visible area above.", 32, 16, { 0 }, { 0 } },
    { "CRT picture up / down", "crt_vpos", "Shifts the picture up or down on the analog output, for all games and "
      "Pinedra Collection, like a TV's own position controls. HDMI isn't affected. Move the yellow frame until all four sides "
      "show. If they don't fit, shrink the visible area above.", 32, 16, { 0 }, { 0 } },
    /* the core's mixing of the interlaced modes' lines (core 0.12.0; the driver's pnd_gl_crt_mix, the
     * daemon at every core load): 0.7.7 */
    { "CRT flicker filter", "crt_mix", "On a 15 kHz CRT, 480 lines are shown interlaced (480i) as two fields, so "
      "details one line high flicker. Light and Full blend each line with the one below: less flicker, softer "
      "picture. For all games. HDMI and 31 kHz aren't affected.", 3, 0, { "Off", "Light", "Full" }, { "0", "1", "2" } },
    /* the analog video settings (0.14.0): until then the core's OSD lines, saved by MiSTer per core name,
     * so a game started without what was set in another one or in Config (a player's report: "the 15kHz
     * setting (progressive/interlace) not being saved"). Now they are set in Config alone and hold for all
     * of Pinedra Collection's games, kept apart from the settings of others' ports on the core: the core
     * hides its lines by the ARM's word. The daemon hides the lines for Config and Pinedra's games and
     * holds these values in the core (pinedrad.sh, osd()), Config as they change (osd_apply). The option
     * word's bits: [2:1], [4:3], [5], [6] (the core's configuration string); each value is the OSD choice's
     * number */
    { "Analog video", "analog", "The analog output's signal (VGA or the I/O board), for Pinedra Collection and the games. "
      "A game's own Analog video row can set another. "
      "Auto follows MiSTer.ini: 31 kHz with forced_scandoubler=1, else 15 kHz. 15 kHz suits TVs and arcade "
      "monitors, 31 kHz (480p) VGA monitors. HDMI isn't affected, except with direct video.", 3, 0,
      { "Auto", "31 kHz (480p)", "15 kHz" }, { "0", "1", "2" } },
    { "15 kHz lines", "crt_lines", "At 15 kHz: Interlaced shows all 480 lines in two fields (480i), Progressive "
      "240 lines on every refresh (240p), steady but a taller picture loses every second line. Auto is "
      "interlaced for pictures taller than 240 lines (288 at 50 Hz). For all games.", 3, 0,
      { "Auto", "Interlaced", "Progressive" }, { "0", "1", "2" } },
    { "15 kHz refresh", "crt_50hz", "At 15 kHz: 60 Hz (480i and 240p, NTSC's timing) or 50 Hz (576i and 288p, "
      "PAL's timing) for TVs that need it. For all games.", 2, 0, { "60 Hz", "50 Hz" }, { "0", "1" } },
    { "VSync follows", "vsync_analog", "Which screen games wait for with vertical sync on: HDMI or the analog "
      "output. It matters only when both are connected and run at different rates. For all games.", 2, 0,
      { "HDMI", "Analog video" }, { "0", "1" } },
    /* the scaled picture's shape, HDMI's and the analog output's with vga_scaler=1 (0.27.0, core 1.5.0:
     * option bit 7, the core's Full screen, which has the framework report no aspect ratio; asked for by a
     * player behind MiSTer's scaler on a CRT; named as other cores name it, as it applies to the analog
     * output too): held for Collection by the daemon (pinedrad.sh, osd()) and here (osd_apply), written
     * into every game's settings file as the other Display rows (osd_files) */
    { "Aspect ratio", "hdmi_fill", "Original keeps each game's shape, with black bars where it doesn't fill the "
      "screen. Full screen stretches it over the whole picture, as other cores' Full Screen option does: on HDMI, and on "
      "the analog output with vga_scaler=1 in MiSTer.ini. Pinedra's own analog video (vga_scaler=0) isn't affected. For "
      "all games.",
      2, 0, { "Original", "Full screen" }, { "0", "1" } },
    /* the ARM's clock for Collection's games (0.22.0, clock.c; one setting for every title): the driver
     * reads all.cfg's line itself for Collection's games (0.5.57, 0.5.59: only those) and it wins over a
     * game's own; a higher clock is kept only after its test (clk_start); no line until the player has
     * chosen (save_all) */
    { "Processor clock", "cpu_mhz", "The processor's clock while Pinedra's games run. 800 MHz is how the MiSTer "
      "comes. Most boards also run at 1000 MHz, and that helps upcoming titles. 1200 MHz runs on fewer boards "
      "and needs good cooling. A higher clock is tested before it's kept.", 3, 0,
      { "800 MHz", "1000 MHz", "1200 MHz" }, { "800", "1000", "1200" } },
    /* the GPU's clock in games (0.39.0, 0.39.1): which of the package's two cores the games' shortcuts load
     * (game_core), all.cfg's gpu_mhz=; 125 MHz unless the player chose 100 */
    { "GPU clock", "gpu_mhz", "The GPU's clock in games. At 125 MHz it draws about 20% faster. 100 MHz is the "
      "clock it was designed for: choose it if a game freezes or shows wrong pixels. Pinedra Collection itself "
      "always runs at 100 MHz. Takes effect from the next start of a game. For all games.", 2, 1,
      { "100 MHz", "125 MHz" }, { "100", "125" } },
    /* the driver's overlay in Collection's games (0.22.0): all.cfg's overlay=, which the driver reads
     * itself (0.5.58) where one of Collection's games has no PND_HUD (0.5.59: not others' programs); not
     * in Collection itself (run.sh). A key of its own: old hud= lines are left on players' cards */
    { "Performance overlay", "overlay", "Shows the frame rate and where each frame's time goes (the processor, the "
      "driver, the GPU) in the top right corner of every game. Detailed adds each processor core's load, the "
      "clock, the free memory and the busiest other programs. Alt + Print Screen switches it in a game, too.",
      3, 0, { "Off", "Compact", "Detailed" }, { "0", "1", "2" } },
    /* the driver's start animation before Collection's games (0.24.0, a switch to leave it out): all.cfg's
     * splash=0, which settings.sh turns into PND_SPLASH=0 (gibletto's start scripts read the line too);
     * splash=1 is the driver's own way, once after a core load (not PND_SPLASH=1, every context) */
    { "Start animation", "splash", "The Pinedra logo's seven seconds when a game starts. The game loads meanwhile. "
      "Off shows the game as soon as it's ready.", 2, 1, { "Off", "On" }, { "0", "1" } },
    /* the TV's game mode (0.31.0): all.cfg's tv_game=, which the driver reads itself for every program that
     * draws with it (0.5.72; settings.sh turns tv_game=0 into PND_TV_GAME=0 as well) */
    { "TV game mode", "tv_game", "Asks a TV that has a game mode (Auto Low Latency Mode on HDMI) to switch to it while "
      "Pinedra Collection and the games run, for the shortest delay from controller to screen. Off leaves the TV's picture "
      "mode as you set it. Takes effect from the next start of a game. For all games.", 2, 1, { "Off", "On" },
      { "0", "1" } },
    /* other projects' daemons that keep working on a timer while a core not their own runs (0.33.0): held
     * while one of Pinedra's games runs, or not. All.cfg's hold_hybrid=, pause_zaparoo=, hold_misterzine=,
     * hold_frontier=, hold_remote= (0 keeps it running), which pinedrad.sh reads at each game's start; in the order of bgcheck.c's
     * BG_KNOWN. The category CPU Activity, with the background check's list under its button Processes. Zaparoo
     * keeps running by default, so that its cards switch games: during a game its threads are at the lowest
     * priority with the other programs' (pinedra_idle.py, thread by thread). Its key before, hold_zaparoo=,
     * was written while the daemon did not read Zaparoo's pid file and the switch did nothing (all_stale) */
    { "Hybrid ports", "hold_hybrid", "The hybrid ports' launcher (danik_hybrid_ports.sh) starts small programs "
      "several times a second while other cores run, which can make games stutter. Paused, it waits while one of "
      "Pinedra's games runs and carries on when you leave the game.", 2, 0,
      { "Paused during games", "Keeps running" }, { "1", "0" } },
    { "Zaparoo", "pause_zaparoo", "Zaparoo keeps checking its card readers and moves itself onto the processor "
      "core a game runs on. Keeps running lets you switch games with a card, and with Other programs at the lowest "
      "priority it only takes the time the game leaves. Paused, it waits while one of Pinedra's games runs, and "
      "cards do nothing until you leave the game with the OSD.", 2, 1,
      { "Paused during games", "Keeps running" }, { "1", "0" } },
    { "MisterZine", "hold_misterzine", "MisterZine's launcher checks ten times a second whether a core has "
      "started. Paused, it waits while one of Pinedra's games runs, and its button combination for leaving a "
      "game does nothing. The OSD still leaves the game.", 2, 0,
      { "Paused during games", "Keeps running" }, { "1", "0" } },
    { "MiSTer Frontier", "hold_frontier", "MiSTer Frontier's daemon checks once a second which core is loaded and "
      "starts several small programs each time, which can make games stutter. Paused, it waits while one of "
      "Pinedra's games runs and carries on when you leave the game, so Frontier's cores start as before.", 2, 0,
      { "Paused during games", "Keeps running" }, { "1", "0" } },
    { "Remote (mrext)", "hold_remote", "Remote, which controls the MiSTer from a phone or a browser, at times reads through all "
      "the arcade games on the SD card. That can take minutes and make a game stutter. Paused, it waits "
      "while one of Pinedra's games runs, and your phone can't control the MiSTer until you leave the game.", 2, 0,
      { "Paused during games", "Keeps running" }, { "1", "0" } },
    /* every other program at the lowest priority while one of Pinedra's games runs (0.33.0: pinedrad.sh,
     * pinedra_idle.py, Linux's SCHED_IDLE), all.cfg's bg_idle= (0 leaves them as they are) */
    { "Other programs", "bg_idle", "While one of Pinedra's games runs, the other programs in the background get "
      "the processor only when the game doesn't need it, so they can't make it stutter. They keep working, "
      "just more slowly. Normal priority leaves them as they are. Processes, below, lists them.", 2, 0,
      { "Lowest priority in games", "Normal priority" }, { "1", "0" } },
    /* the analog picture's width on the Pinedra SPEC VR2 core (0.45.0): a setting of that core's own, the first of
     * its kind. Its games draw through the core and not through the driver, so the visible area above, which the
     * driver makes, does not reach them, and the core narrows its picture by its video clock instead: the width
     * alone, the 640 pixels kept. all.cfg's vr2_width= (80 to 100), which the daemon writes into the core's analog
     * word at every load of that core (pinedrad.sh, position()). It is not chosen from a list here, where
     * another core draws: A loads that core with its adjust program (pinedra/vr2core/adjust.sh, tool_start),
     * which shows the core's own picture, changes the width on it and writes the line. The row is there once the
     * core and that program are (vr2_adjust_there) */
    { "CRT picture width (SPEC VR2)", "vr2_width", "The picture's width on a 15 kHz CRT in the games of the Pinedra "
      "SPEC VR2 core, such as Crazy Taxi. These games fill the whole picture, and CRT visible area doesn't reach "
      "them. A narrower picture brings its left and right edges into view. The height stays as it is. Press A to "
      "set it: the SPEC VR2 core loads with a test picture, where left and right change the width, A keeps it and "
      "B leaves it as it was. HDMI isn't affected.", 21, 20, { 0 }, { 0 } },
    /* the Pinedra SPEC VR2 core's own clock (0.46.0), a second setting of that core's own. Its OSD has it as the
     * option word's bits 67:66 (133, 120, 109 and 100 MHz, 133 without a saved choice), which the framework sets the
     * core's clock from. MiSTer's main program keeps the option word in the title's settings file and gives it to
     * the core at its load: all.cfg's vr2_mhz= is written into the settings files of the core's titles with the
     * Display page's bits (osd_files), so the clock is Collection's from a title's next start. A list here, as the
     * GL core's clock has: nothing on the picture to judge it by. The row is there once the core is on the card
     * (vr2_core_on) */
    { "GPU clock (SPEC VR2)", "vr2_mhz", "The clock of the Pinedra SPEC VR2 core in its games, such as Crazy Taxi. "
      "133 MHz is the clock the core is made to run at. Choose a lower one if a game freezes or shows wrong pixels. "
      "Takes effect from the next start of a game.", 4, 0,
      { "133 MHz", "120 MHz", "109 MHz", "100 MHz" }, { "133", "120", "109", "100" } },
    /* A screen that stands on its side (0.47.0): an arcade cabinet's, for vertical games. Pinedra Collection draws
     * itself turned a quarter (ui.h, ui_turn), in the same signal as before, with a layout for the narrow screen
     * (tate). Its own pages alone: a game draws as it is made, and such a cabinet has the games made for it */
    { "Screen orientation", "turn", "For a screen that stands on its side, as in an arcade cabinet for vertical "
      "games. Pinedra Collection then draws itself upright on it. CW: the screen is turned clockwise. CCW: "
      "counter-clockwise. Auto follows osd_rotate in MiSTer.ini, the setting that turns MiSTer's own menu: 1 is "
      "CW and 2 is CCW. Games are not turned.", 4, 0, { "Auto", "Normal", "CW", "CCW" },
      { "auto", "0", "cw", "ccw" } },
};
#define NASET ((int)(sizeof ASETTINGS / sizeof ASETTINGS[0]))
static int asetv[NASET];
#define ASET_FILL 8                     /* Aspect ratio's place in ASETTINGS (0.27.0) */
#define ASET_CPU 9                      /* Processor clock's */
#define ASET_GPU 10                     /* GPU clock's (0.39.0) */
#define ASET_OVERLAY 11                 /* Performance overlay's */
#define ASET_SPLASH 12                  /* Start animation's */
#define ASET_TVGAME 13                  /* TV game mode's (0.31.0) */
#define ASET_HOLD 14                    /* the daemons held during games, BG_NKNOWN from here (0.33.0) */
#define ASET_IDLE (ASET_HOLD + BG_NKNOWN)       /* Other programs' (0.33.0) */
#define ASET_VR2W (ASET_IDLE + 1)       /* the SPEC VR2 core's picture width (0.45.0) */
#define ASET_VR2CLK (ASET_VR2W + 1)     /* ... its clock (0.46.0) */
#define ASET_TURN (ASET_VR2CLK + 1)     /* Screen orientation's (0.47.0) */
_Static_assert(ASET_TURN == NASET - 1 && ASET_TVGAME == ASET_HOLD - 1 && ASET_SPLASH == ASET_TVGAME - 1 &&
               ASET_OVERLAY == ASET_SPLASH - 1 && ASET_GPU == ASET_OVERLAY - 1 && ASET_CPU == ASET_GPU - 1,
               "Screen orientation is ASETTINGS' last row, the SPEC VR2 core's clock and its picture width before it, "
               "then Other programs, the held daemons the ones before, then TV game mode and Start animation");
static int cpu_chosen;                  /* all.cfg has the player's clock (the question was answered) */
#define NSROW (NCSET + NASET + NPSET)
#define AREA_ROW NCSET                  /* the visible area's row on the settings page */
#define HPOS_ROW (NCSET + 1)            /* the position's */
#define MIX_ROW (NCSET + 3)             /* the flicker filter's */
#define VPOS_ROW (NCSET + 2)
#define FILL_ROW (NCSET + ASET_FILL)    /* Aspect ratio's */
#define CPU_ROW (NCSET + ASET_CPU)      /* Processor clock's */
#define GPU_ROW (NCSET + ASET_GPU)      /* GPU clock's */
#define OVERLAY_ROW (NCSET + ASET_OVERLAY)
#define SPLASH_ROW (NCSET + ASET_SPLASH)
#define TVGAME_ROW (NCSET + ASET_TVGAME)
#define HOLD_ROW(k) (NCSET + ASET_HOLD + (k))
#define IDLE_ROW (NCSET + ASET_IDLE)
#define VR2W_ROW (NCSET + ASET_VR2W)    /* the SPEC VR2 core's picture width */
#define VR2CLK_ROW (NCSET + ASET_VR2CLK)        /* ... its clock */
#define TURN_ROW (NCSET + ASET_TURN)    /* Screen orientation's */
#define ASET_OSD 4                      /* the analog video settings' places, four from here (0.14.0) */
#define OSD_ROW(i) (NCSET + ASET_OSD + (i))
#define OSD_KEYS (0xFu << ASET_OSD)     /* their bits in load_file's answer */

/* the visible area's options: 80 to 99 % in steps of 1, then the whole screen (right makes the
 * picture larger, left smaller); the position's: 32 pixels left to 30 right in steps of 2, 16 lines
 * up to 15 down (the core's range), the value in pixels and lines */
static void pos_options(void);
static void all_options(void)
{
    static char alab[NOPT][16], aval[NOPT][8];
    for (int i = 0; i < ASETTINGS[0].n; i++) {
        int p = 80 + i;
        snprintf(aval[i], sizeof aval[i], "%d", p);
        if (p < 100)
            snprintf(alab[i], sizeof alab[i], "%d %%", p);
        else
            snprintf(alab[i], sizeof alab[i], "Whole screen");
        ASETTINGS[0].opt[i] = alab[i];
        ASETTINGS[0].val[i] = aval[i];
    }
    /* the SPEC VR2 core's picture width: the same values, 100 the full width */
    static char wlab[NOPT][16];
    for (int i = 0; i < ASETTINGS[ASET_VR2W].n; i++) {
        if (80 + i < 100)
            snprintf(wlab[i], sizeof wlab[i], "%d %%", 80 + i);
        else
            snprintf(wlab[i], sizeof wlab[i], "Full width");
        ASETTINGS[ASET_VR2W].opt[i] = wlab[i];
        ASETTINGS[ASET_VR2W].val[i] = aval[i];
    }
    pos_options();
}

/* The position's rows say where the picture goes as its viewer sees it. On a screen on its side (ui_turn) that
 * is another way than in the signal, whose pixels and lines the values are: a screen turned clockwise shows the
 * signal's left at the top and its top at the right, one turned counter-clockwise its left at the bottom and its
 * top at the left. So the two rows change names and help there, and each value says the way seen. Made again
 * when the screen's turn changes (apply_turn) */
static void pos_options(void)
{
    static char lab[2][NOPT][24], val[2][NOPT][8];
    static const char *name[2], *help[2];
    if (!name[0])
        for (int k = 0; k < 2; k++)
            name[k] = ASETTINGS[1 + k].label, help[k] = ASETTINGS[1 + k].help;
    for (int k = 0; k < 2; k++) {
        ASETTINGS[1 + k].label = name[ui_turn ? !k : k];
        ASETTINGS[1 + k].help = help[ui_turn ? !k : k];
    }
    for (int i = 0; i < NOPT; i++) {
        int x = 2 * (i - 16), y = i - 16;
        snprintf(val[0][i], sizeof val[0][i], "%d", x);
        snprintf(val[1][i], sizeof val[1][i], "%d", y);
        if (x)
            snprintf(lab[0][i], sizeof lab[0][i], "%d pixels %s", abs(x), turn_seen(ui_turn, x < 0 ? 0 : 1));
        else
            snprintf(lab[0][i], sizeof lab[0][i], "Centre");
        if (y)
            snprintf(lab[1][i], sizeof lab[1][i], "%d line%s %s", abs(y), abs(y) > 1 ? "s" : "",
                     turn_seen(ui_turn, y < 0 ? 2 : 3));
        else
            snprintf(lab[1][i], sizeof lab[1][i], "Centre");
        for (int k = 0; k < 2; k++) {
            ASETTINGS[1 + k].opt[i] = lab[k][i];
            ASETTINGS[1 + k].val[i] = val[k][i];
        }
    }
}

/* the settings page's row r: Config's own, then those for every game */
static const setting *srow(int r, int **v)
{
    if (r < NCSET) {
        *v = &csetv[r];
        return &CSETTINGS[r];
    }
    if (r < NCSET + NASET) {
        *v = &asetv[r - NCSET];
        return &ASETTINGS[r - NCSET];
    }
    *v = &psetv[r - NCSET - NASET];
    return &PSETTINGS[r - NCSET - NASET];
}

/* the settings page's categories, on the left (General, Display, Storage; room for more): each a
 * list of rows of srow's numbering, in their order on the page */
#define MENU_ROW (NCSET + NASET + PSET_MENU)
#define GAMES_ROW (NCSET + NASET + PSET_GAMES)
static const struct { const char *name; int n; int rows[16]; } SCATS[] = {
    /* the menu folder in General since 0.11.6 */
    /* (the SPEC VR2 core's clock under the GL core's: only with that core on the card, row_shown) */
    /* (and Arcade settings last: only while MiSTer.ini wants its lines) */
    { "General", 9, { CSET_WARN, MENU_ROW, CPU_ROW, GPU_ROW, VR2CLK_ROW, OVERLAY_ROW, SPLASH_ROW, CSET_UPDCHK,
                      CSET_ARCADE } },
    /* Config's own screen, the analog video settings in the OSD's order, the CRT's picture: one
     * category (0.14.0), its rows scroll where they and the help
     * do not fit (640 x 480) */
    /* (its last row, the SPEC VR2 core's picture width: only with that core and its program on the card) */
    { "Display", 13, { 0, OSD_ROW(0), OSD_ROW(1), OSD_ROW(2), OSD_ROW(3), FILL_ROW, TVGAME_ROW,
                       AREA_ROW, HPOS_ROW, VPOS_ROW, MIX_ROW, TURN_ROW, VR2W_ROW } },
    { "Storage", 1, { GAMES_ROW } },
    /* the games' music (0.20.0: a music player for the installed games' music files): no rows of
     * settings, its own list (music_panel); named "Music Player" */
    { "Music Player", 0, { 0 } },
    /* every other program's priority in games and the other projects' daemons held during games, and under
     * them the button Processes (0.33.0: proc_dialog, what they take) */
    { "CPU Activity", 6, { IDLE_ROW, HOLD_ROW(0), HOLD_ROW(1), HOLD_ROW(2), HOLD_ROW(3), HOLD_ROW(4) } },
    /* the themes: a category of their own, after the others (their places stay as they were). No rows of
     * settings: a list of the themes, each with a few words, chosen by going up and down it (themes_panel) */
    { "Themes", 0, { CSET_THEME } },
    /* a newer release of Pinedra is out (0.53.0): what it brings and the button that takes it (su_panel). The last
     * one, and there only while such a release is known (nscat): the others keep their places */
    { "Update", 0, { 0 } },
};
#define NSCAT ((int)(sizeof SCATS / sizeof SCATS[0]))
#define SCAT_DISPLAY 1
#define SCAT_MUSIC 3
#define SCAT_BG 4
#define SCAT_THEMES 5
#define SCAT_UPDATE 6
static int su_known(void);
static int su_mode;                     /* Pinedra's own update: 1 its notice, 2 the update's window */
static int nscat(void) { return NSCAT - !su_known(); }  /* the categories shown */
static int scat, sfocus, sidx;          /* the category; 0 the categories chosen from, 1 its rows; the row in it */

/* A setting that is a core's own and is set on that core (0.45.0): the core is loaded with a program of its
 * folder that shows the core's own picture and changes the setting on it, then Pinedra Collection comes back.
 * The first: the Pinedra SPEC VR2 core's picture width (VR2W_ROW; pinedra/vr2core/adjust.sh, which the daemon
 * starts for cores.txt's line "vr2core adjust"). There when the core and its program are */
static int vr2_adjust_there(void)
{
    char p[1100];
    snprintf(p, sizeof p, "%s/%s.rbf", root, VR2_CORE);
    if (access(p, F_OK) != 0)
        return 0;
    snprintf(p, sizeof p, "%s/vr2core/adjust.sh", root);
    return access(p, F_OK) == 0;
}
/* ... and the core alone, for a setting of its own that is chosen from a list here (its clock) */
static int vr2_core_on(void)
{
    char p[1100];
    snprintf(p, sizeof p, "%s/%s.rbf", root, VR2_CORE);
    return access(p, F_OK) == 0;
}
/* a row that is shown: every row but those of a core that is not on the card. Looked at once a second (the
 * pages ask for every row at every frame) */
static int row_shown(int r)
{
    static float t_seen = -10;
    static int adj, core;
    if (r == CSET_ARCADE)
        return arc_lines > 0;
    if (r != VR2W_ROW && r != VR2CLK_ROW)
        return 1;
    if (now - t_seen > 1 || now < t_seen) {
        adj = vr2_adjust_there(), core = vr2_core_on();
        t_seen = now;
    }
    return r == VR2W_ROW ? adj : core;
}
/* a category's rows as they are shown: their number, and the i-th of them */
static int scat_n(int c)
{
    int n = 0;
    for (int k = 0; k < SCATS[c].n; k++)
        n += row_shown(SCATS[c].rows[k]);
    return n;
}
static int scat_row(int c, int i)
{
    for (int k = 0; k < SCATS[c].n; k++)
        if (row_shown(SCATS[c].rows[k]) && i-- == 0)
            return SCATS[c].rows[k];
    return SCATS[c].rows[0];
}
static int s_top;                       /* the category's first row in view, where its rows scroll */
static float sm_stop;

/* the settings of settings/ID.cfg into v, the defaults where it has none; bit s set for each
 * setting it holds */
static uint64_t load_file(const char *id, const setting *set, int n, int *v)
{
    uint64_t found = 0;
    for (int s = 0; s < n; s++)
        v[s] = set[s].def;
    char p[1024], line[256];
    snprintf(p, sizeof p, "%s/settings/%s.cfg", root, id);
    FILE *f = fopen(p, "r");
    if (!f)
        return 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = 0;
        for (int s = 0; s < n; s++)
            if (!strcmp(line, set[s].key))
                for (int o = 0; o < set[s].n; o++)
                    if (!strcmp(eq + 1, set[s].val[o]))
                        v[s] = o, found |= UINT64_C(1) << s;
    }
    fclose(f);
    return found;
}

/* Quake's and Quake II's games, Tomb Raider, Duke Nukem 3D and Doom's games show their frame counter
 * without a setting, the others not; settings.sh has the same list for a game Config never saved */
#define SET_FPS 2                       /* Show FPS's row in SETTINGS */
static int fps_default(int g)
{
    static const char *on[] = { "quake", "armagon", "dissolution", "q2", "reckoning", "groundzero", "openlara",
                                "duke3d", "doom", "doom2", "plutonia", "tnt" };
    for (size_t i = 0; i < sizeof on / sizeof on[0]; i++)
        if (!strcmp(GAMES[g].id, on[i]))
            return 1;
#ifdef PND_OVERLAY
#include "overlay/config_fps_default.inc"
#endif
    return 0;
}

/* Doom's games sync to the display without a setting (640 x 480 with VSync their default), and so do
 * Tomb Raider, Duke Nukem 3D and the titles new in 0.29.0, Hexen's three and Super Geometry Dust (VSync
 * on by default for every new title); the others take the game's own choice; settings.sh has the same
 * list for a game Config never saved */
static int vsync_default(int g)
{
    static const char *on[] = { "doom", "doom2", "plutonia", "tnt", "openlara", "duke3d", "hexen", "heretic",
                                "deathkings", "super-geometry-dust", "voodoo-lights", "homeworld", "maldita", "sunstreak",
                                "donutdodo", "cashcowdx", "cursedcastilla", "undertale" };
    for (size_t i = 0; i < sizeof on / sizeof on[0]; i++)
        if (!strcmp(GAMES[g].id, on[i]))
            return 2;                   /* "On" */
    return 0;                           /* "Game's choice" */
}

/* a line of a settings file that Config writes itself: its title, or a key of set */
static int line_ours(const char *line, const setting *set, int n)
{
    if (title_line(line))
        return 1;
    for (int s = 0; s < n; s++) {
        size_t k = strlen(set[s].key);
        if (!strncmp(line, set[s].key, k) && line[k] == '=')
            return 1;
    }
    return 0;
}

/* written whole, then put in place (exFAT: the old file removed first). Since 0.7.12 a line that
 * is not Config's stays as it was, above Config's: what settings.sh takes and no row writes
 * (msaa=0, hud=, vrr=1, cpu_mhz=), written into the file by hand; a key of set's that Config does
 * not write (v -1) goes, as before. extra: a line more at the end (a game's addon=NAME), NULL none */
static int save_file_x(const char *id, const char *title, const setting *set, int n, const int *v, const char *extra)
{
    char dir[1024], p[1100], tmp[1200], line[256];
    snprintf(dir, sizeof dir, "%s/settings", root);
    mkdir(dir, 0755);
    snprintf(p, sizeof p, "%s/%s.cfg", dir, id);
    snprintf(tmp, sizeof tmp, "%s.new", p);
    FILE *in = fopen(p, "r"), *f = fopen(tmp, "w");
    if (!f) {
        if (in)
            fclose(in);
        return 0;
    }
    fprintf(f, TITLE_MARK " %s\n", title);
    if (in) {
        int start = 1, keep = 1;          /* a line longer than the buffer comes in pieces */
        while (fgets(line, sizeof line, in)) {
            if (start)
                keep = !line_ours(line, set, n);
            if (keep)
                fputs(line, f);
            start = strchr(line, '\n') != NULL;
        }
        if (!start && keep)
            fputc('\n', f);
        fclose(in);
    }
    for (int s = 0; s < n; s++)
        if (v[s] >= 0)
            fprintf(f, "%s=%s\n", set[s].key, set[s].val[v[s]]);
    if (extra)
        fprintf(f, "%s\n", extra);
    int ok = fclose(f) == 0;
    unlink(p);
    return ok && rename(tmp, p) == 0;
}

static int save_file(const char *id, const char *title, const setting *set, int n, const int *v)
{
    return save_file_x(id, title, set, n, v, NULL);
}

/* a line of settings/all.cfg that no longer means anything and is dropped (save_all): crt_240p=, the
 * Settings switch "Enable 240p mode" until 0.18.0 (640 x 240 is a game's Resolution since); gibletto's
 * launchers took a line left from then for every start of his games in 240p (0.21.0: Marvel vs. Capcom 2
 * at 640 x 240, where 640 x 480 is its default). hold_zaparoo=, Zaparoo's switch before pause_zaparoo=:
 * saved with every other row while the switch did nothing, so that a 1 there was never a choice */
static int all_stale(const char *line) { return !strncmp(line, "crt_240p=", 9) || !strncmp(line, "hold_zaparoo=", 13); }

/* settings/all.cfg holds a stale line */
static int all_has_stale(void)
{
    char p[1100], line[256];
    snprintf(p, sizeof p, "%s/settings/all.cfg", root);
    FILE *f = fopen(p, "r");
    int r = 0;
    while (f && !r && fgets(line, sizeof line, f))
        r = all_stale(line);
    if (f)
        fclose(f);
    return r;
}

/* settings/all.cfg: the lines of the rows above replaced, any other kept (splash=0, which a script may
 * write) but the stale ones */
static int save_all(void)
{
    char p[1100], tmp[1200], line[256];
    snprintf(p, sizeof p, "%s/settings", root);
    mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/settings/all.cfg", root);
    snprintf(tmp, sizeof tmp, "%s.new", p);
    FILE *in = fopen(p, "r"), *f = fopen(tmp, "w");
    if (!f) {
        if (in)
            fclose(in);
        return 0;
    }
    fprintf(f, TITLE_MARK " every game and Pinedra Collection\n");  /* by today's name */
    if (in) {
        while (fgets(line, sizeof line, in)) {
            int ours = title_line(line) || all_stale(line);
            for (int s = 0; s < NASET; s++) {
                size_t k = strlen(ASETTINGS[s].key);
                ours |= !strncmp(line, ASETTINGS[s].key, k) && line[k] == '=';
            }
            if (!ours)
                fprintf(f, "%s%s", line, strchr(line, '\n') ? "" : "\n");
        }
        fclose(in);
    }
    for (int s = 0; s < NASET; s++)
        if (s != ASET_CPU || cpu_chosen)   /* the clock's line once the player has chosen */
            fprintf(f, "%s=%s\n", ASETTINGS[s].key, ASETTINGS[s].val[asetv[s]]);
    int ok = fclose(f) == 0;
    unlink(p);
    return ok && rename(tmp, p) == 0;
}

/* the visible area's percent (100: the whole screen) */
static int area_pct(void) { return atoi(ASETTINGS[0].val[asetv[0]]); }

/* ---- the analog video settings (0.14.0, ASETTINGS from ASET_OSD) ---------------------------------
 * The option word's bits they make, as the core's OSD lines make them: 6:1 the analog video lines (0.14.0);
 * since 0.27.0 the whole Video page of core 1.5.0 (the core's configuration string): 7 Aspect ratio, 12:8
 * and 17:13 the position in steps of 2 pixels and of a line (two's complement), 19:18 the flicker filter,
 * 24:20 the visible area, 100 % less the value */
#define OSD_MASK 0x01FFFFFEu
static unsigned osd_bits(void)
{
    int hx = atoi(ASETTINGS[1].val[asetv[1]]), vy = atoi(ASETTINGS[2].val[asetv[2]]);
    return (unsigned)atoi(ASETTINGS[ASET_OSD].val[asetv[ASET_OSD]]) << 1 |
           (unsigned)atoi(ASETTINGS[ASET_OSD + 1].val[asetv[ASET_OSD + 1]]) << 3 |
           (unsigned)atoi(ASETTINGS[ASET_OSD + 2].val[asetv[ASET_OSD + 2]]) << 5 |
           (unsigned)atoi(ASETTINGS[ASET_OSD + 3].val[asetv[ASET_OSD + 3]]) << 6 |
           (unsigned)atoi(ASETTINGS[ASET_FILL].val[asetv[ASET_FILL]]) << 7 |
           ((unsigned)(hx / 2) & 31u) << 8 | ((unsigned)vy & 31u) << 13 |
           ((unsigned)atoi(ASETTINGS[3].val[asetv[3]]) & 3u) << 18 | ((unsigned)(100 - area_pct()) & 31u) << 20;
}

/* the values held in the core running at once (the core's 0x68: [15:0] the values, [31:16]
 * which bits, "HOLD" in the high word; the core sets them in its option word through the framework and
 * main takes it from there), as the daemon holds them at every load of Config or a game of Pinedra's.
 * Only on the card and on Pinedra's core */
static void osd_apply(void)
{
    if (strcmp(root, "/media/fat/pinedra"))
        return;
    char rbf[64] = "";
    FILE *f = fopen("/tmp/RBFNAME", "r");
    if (f) {
        if (!fgets(rbf, sizeof rbf, f))
            rbf[0] = 0;
        fclose(f);
    }
    rbf[strcspn(rbf, "\r\n")] = 0;
    if (strcmp(rbf, CONFIG_CORE) && strcmp(rbf, OLD_CORE) && strcmp(rbf, "Pinedra"))
        return;
    int fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0)
        return;
    volatile uint32_t *c = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0x31000000);
    if (c != MAP_FAILED) {
        c[0x68 / 4] = 0xFEu << 16 | (osd_bits() & 0xFEu);  /* the low word first: the tag makes it count;
                                                               bits 7:1 (Aspect ratio since 0.27.0) */
        c[0x6C / 4] = 0x444C4F48u;                      /* "HOLD" */
        munmap((void *)c, 4096);
    }
    close(fd);
}

/* MiSTer's settings files of Config and Pinedra's games (config/NAME.CFG: the option word main loads at a
 * core's start, 16 bytes, bits 7:0 first) with the Display page's bits (OSD_MASK; since 0.27.0 the whole
 * Video page of core 1.5.0, whose lines Pinedra's games do not show: for Collection's titles they are set
 * in Collection's settings alone), so that a game starts with them before the daemon's words reach the
 * core. Files there are set, new ones made only where the values are not the defaults, for Config and the
 * games ready to play. all: kept for the callers (every call sets every file).
 * A game on the SPEC VR2 core gets that core's clock with them (0.46.0): the option word's bits 67:66, the
 * file's ninth byte's bits 3:2, in the order of the core's OSD line (133, 120, 109, 100 MHz), which is the
 * row's order. Main gives the word to the core at its load, and the framework sets the clock from it */
static void osd_files(int all)
{
    (void)all;
    unsigned b = osd_bits();
    unsigned char vclk = (unsigned char)((asetv[ASET_VR2CLK] & 3) << 2);
    char dir[1100];
    snprintf(dir, sizeof dir, "%s/config", fat_base());
    for (int g = -1; g < NGAMES; g++) {
        char p[1200], tmp[1300];
        /* not gibletto's games (0.27.1): started from his own entries under _Other their OSD's lines are
         * theirs, saved in these files (they keep them as before); started from
         * here the daemon holds the analog bits and Aspect ratio and writes the position word for them.
         * Until 0.27.0 this reset his players' OSD settings at every start.
         * On the SPEC VR2 core (main_vr2) the clock alone is set: the framework takes it from this file at the
         * core's load. The rest of the file stays theirs */
        int own = g >= 0 && main_game(g);
        if (own && !main_vr2(g))
            continue;
        snprintf(p, sizeof p, "%s/%s.CFG", dir, g < 0 ? CONFIG_CORE : core_of(g));
        unsigned char w[16] = { 0 };
        int vr2 = own || (g >= 0 && vr2_game(g));       /* (its clock too) */
        FILE *f = fopen(p, "rb");
        int had = f != NULL;
        if (f) {
            if (fread(w, 1, sizeof w, f) == 0)
                w[0] = 0;
            fclose(f);
            unsigned cur = (unsigned)w[0] | (unsigned)w[1] << 8 | (unsigned)w[2] << 16 | (unsigned)w[3] << 24;
            if ((own || (cur & OSD_MASK) == b) && (!vr2 || (w[8] & 0x0C) == vclk))
                continue;
        } else if (((!b || own) && !(vr2 && vclk)) || (g >= 0 && !ready(g)))
            continue;
        unsigned nw = ((unsigned)w[0] | (unsigned)w[1] << 8 | (unsigned)w[2] << 16 | (unsigned)w[3] << 24) & ~OSD_MASK;
        nw |= b;
        for (int i = 0; i < 4 && !own; i++)
            w[i] = (unsigned char)(nw >> (8 * i));
        if (vr2)
            w[8] = (unsigned char)((w[8] & ~0x0C) | vclk);
        mkdir(dir, 0755);
        snprintf(tmp, sizeof tmp, "%s.new", p);
        f = fopen(tmp, "wb");
        if (!f)
            continue;
        int ok = fwrite(w, 1, sizeof w, f) == sizeof w;
        ok = fclose(f) == 0 && ok;
        if (ok && rename(tmp, p) == 0)
            printf("Display settings %s: %s\n", had ? "set in" : "written to", p);
        else
            unlink(tmp);
    }
    /* the SPEC VR2 core's adjust program, which is loaded under a name of its own and is no game (cores.txt): the
     * same clock, so that its test picture is drawn at the clock the games are drawn at. A player lowers the clock
     * where the board draws wrong at the higher one. A file there is set, a new one made only for another clock
     * than the core's own */
    if (vr2_core_on()) {
        char p[1200], tmp[1300];
        unsigned char w[16] = { 0 };
        snprintf(p, sizeof p, "%s/" VR2_ADJUST_NAME ".CFG", dir);
        FILE *f = fopen(p, "rb");
        int had = f != NULL;
        if (f) {
            if (fread(w, 1, sizeof w, f) == 0)
                w[0] = 0;
            fclose(f);
        }
        if ((w[8] & 0x0C) != vclk) {
            w[8] = (unsigned char)((w[8] & ~0x0C) | vclk);
            mkdir(dir, 0755);
            snprintf(tmp, sizeof tmp, "%s.new", p);
            f = fopen(tmp, "wb");
            int ok = f && fwrite(w, 1, sizeof w, f) == sizeof w;
            ok = f && fclose(f) == 0 && ok;
            if (ok && rename(tmp, p) == 0)
                printf("The SPEC VR2 core's clock %s: %s\n", had ? "set in" : "written to", p);
            else
                unlink(tmp);
        }
    }
}

/* at each start and the daemon's --sync-menu: on the first (all.cfg has none of the four), the values
 * the player saved last in the OSD of Config or one of the games (the newest of their settings files),
 * kept in all.cfg (with the defaults when there is none, so this happens once); then the files */
static void osd_settle(unsigned held)
{
    if (!(held & OSD_KEYS)) {
        time_t best = 0;
        int bv = -1;
        char from[1200] = "";
        for (int g = -1; g < NGAMES; g++) {
            char p[1200];
            struct stat st;
            snprintf(p, sizeof p, "%s/config/%s.CFG", fat_base(), g < 0 ? CONFIG_CORE : core_of(g));
            if (stat(p, &st) != 0 || (bv >= 0 && st.st_mtime <= best))
                continue;
            FILE *f = fopen(p, "rb");
            unsigned char c0;
            if (f && fread(&c0, 1, 1, f) == 1) {
                best = st.st_mtime, bv = c0;
                snprintf(from, sizeof from, "%s", p);
            }
            if (f)
                fclose(f);
        }
        if (bv >= 0) {
            int an = bv >> 1 & 3, ln = bv >> 3 & 3;
            asetv[ASET_OSD] = an < 3 ? an : 0;
            asetv[ASET_OSD + 1] = ln < 3 ? ln : 0;
            asetv[ASET_OSD + 2] = bv >> 5 & 1;
            asetv[ASET_OSD + 3] = bv >> 6 & 1;
            printf("Analog video settings taken from %s\n", from);
        }
        save_all();
    } else if (all_has_stale() && save_all())
        printf("settings/all.cfg: lines that no longer mean anything taken out (all_stale)\n");
    osd_files(1);
}

/* a game whose own picture has 240 lines or fewer, drawn at 640 x 480 every line twice: at 640 x 240
 * every game line is one line of the framebuffer and nothing is lost. Every game's Resolution row
 * offers 640 x 240 since 0.18.0; for these its help says what it gives, for the others what it costs */
static int own_240(int g)
{
#ifdef PND_OVERLAY
#include "overlay/config_own_240.inc"
#endif
    return !strcmp(GAMES[g].id, "cavestory") || !strcmp(GAMES[g].id, "tyrian")
           || !strcmp(GAMES[g].id, "abuse") || !strcmp(GAMES[g].id, "donutdodo")
           || !strcmp(GAMES[g].id, "cashcowdx");
}

/* a game's window: the size the game keeps in its own configuration (gamecfg.c), else Pinedra's
 * (res=, 640 x 480 without), which the start script passes until the game has saved one */
typedef struct {
    int w, h;                   /* the screen (with a visible area the game's window is smaller) */
    int rw, rh;                 /* the game's own: the size its file holds */
    int game;                   /* 1 the game's, -1 the game's but no size Config can tell, 0 Pinedra's */
} gsize;
static gsize gsz[NGAMES];

/* the game's data folder (its configuration, its files for the picture) */
static void game_dir(int g, char *p, size_t n) { snprintf(p, n, "%.511s", gdata[g]); }

/* every size for every game (640 x 360 and 960 x 540 were the Quake games' alone at first) */
static int res_ok(int g, int k)
{
    if (!strcmp(GAMES[g].id, "pilotwings64"))
        return k == RES_DEF;
    /* Cave Story: the sizes of its engine's table that whole pixels fill: 640 x 480 and
     * 960 x 720 (its 320 x 240 view twice and three times over), 960 x 540 and 1280 x 720 (its
     * widescreen views). The game runs at 50 frames a second, which the GPU draws at these with room
     * to spare; at 1920 x 1080 it managed 33 (driver 0.5.45) */
    if (!strcmp(GAMES[g].id, "cavestory"))
        return !strcmp(RES[k], "640x480") || !strcmp(RES[k], "960x540") || !strcmp(RES[k], "960x720")
               || !strcmp(RES[k], "1280x720");
    if (!strcmp(GAMES[g].id, "abuse"))
        return !strcmp(RES[k], "640x480");
    /* Maldita Castilla: drawn at 320 x 240 (its world is 288 x 216) whatever the setting, enlarged by the core */
    if (!strcmp(GAMES[g].id, "maldita"))
        return !strcmp(RES[k], "640x480");
    /* Cursed Castilla: the same (its world is 288 x 216 too) */
    if (!strcmp(GAMES[g].id, "cursedcastilla"))
        return !strcmp(RES[k], "640x480");
    /* Donut Dodo and Cash Cow DX: their 320 x 240 picture enlarged in whole steps, twice and three times */
    if (!strcmp(GAMES[g].id, "donutdodo") || !strcmp(GAMES[g].id, "cashcowdx"))
        return !strcmp(RES[k], "640x480") || !strcmp(RES[k], "960x720");
    /* Undertale: its picture is 640 x 480, drawn as it is */
    if (!strcmp(GAMES[g].id, "undertale"))
        return !strcmp(RES[k], "640x480");
    /* Lumines: a 4:3 picture whatever the size, drawn at it; a wider one would only have bars */
    if (!strcmp(GAMES[g].id, "lumines") || !strcmp(GAMES[g].id, "lumines2"))
        return !strcmp(RES[k], "640x480") || !strcmp(RES[k], "720x540") || !strcmp(RES[k], "800x600")
               || !strcmp(RES[k], "960x720");
    /* Sunstreak: one size for each of its two programs, which the size's shape picks (its run.sh): 640 x 480 for
     * the 4:3 picture drawn at 320 x 200, 640 x 360 for the 16:9 one drawn at that size. A larger size would
     * show the same picture, only enlarged before the core does it */
    if (!strcmp(GAMES[g].id, "sunstreak"))
        return !strcmp(RES[k], "640x480") || !strcmp(RES[k], "640x360");
    /* Tyrian: its 320 x 200 picture enlarged in whole steps, centred: twice in 640 x 480, three times in
     * 960 x 720 and 1280 x 720 */
    if (!strcmp(GAMES[g].id, "tyrian"))
        return !strcmp(RES[k], "640x480") || !strcmp(RES[k], "960x720") || !strcmp(RES[k], "1280x720");
    if (!strcmp(GAMES[g].id, "mdk") || !strcmp(GAMES[g].id, "darkforces"))
        return !strcmp(RES[k], "640x480") || !strcmp(RES[k], "720x540") || !strcmp(RES[k], "800x600")
               || !strcmp(RES[k], "960x720") || !strcmp(RES[k], "640x360") || !strcmp(RES[k], "960x540")
               || !strcmp(RES[k], "1280x720");
#ifdef PND_OVERLAY
#include "overlay/config_res_ok.inc"
#endif
    return 1;
}

/* a size's shape as screens name it, "" for none of them (within 1 %) */
static const char *shape(int w, int h)
{
    static const struct { int x, y; const char *name; } S[] = {
        { 4, 3, "4:3" }, { 16, 9, "16:9" }, { 5, 4, "5:4" }, { 16, 10, "16:10" } };
    for (size_t i = 0; i < sizeof S / sizeof S[0]; i++)
        if (abs(w * S[i].y - h * S[i].x) * 100 <= h * S[i].x)
            return S[i].name;
    return "";
}

static int res_index(int w, int h)
{
    for (int k = 0; k < NRES; k++) {
        int rw, rh;
        if (sscanf(RES[k], "%dx%d", &rw, &rh) == 2 && rw == w && rh == h)
            return k;
    }
    return -1;
}

static void size_scan(int g)
{
    char d[1024];
    gsize *z = &gsz[g];
    game_dir(g, d, sizeof d);
    z->w = z->h = z->rw = z->rh = 0;
    z->game = gamecfg_read(d, GAMES[g].id, gs[g].data, &z->rw, &z->rh);
    if (!z->game)
        sscanf(RES[setv[g][0]], "%dx%d", &z->w, &z->h);
    else if (pnd_area_percent(z->rw, z->rh))
        z->w = PND_AREA_W, z->h = PND_AREA_H;   /* by this area or another (area_games makes it this) */
    else
        z->w = z->rw, z->h = z->rh;     /* not 640 x 480's reduced size: the screen itself */
    /* 640 x 240 is 640 x 480's alone: beside any other size (one chosen in the game's own menu
     * since) the switch is off again, here and in the file at the next save */
    if (setv[g][SET_240P] && (z->game < 0 || res_index(z->w, z->h) != RES_DEF))
        setv[g][SET_240P] = 0;
}

/* a game's own setting, the row after the four every game has (-1: none). Quake III and Team Arena:
 * Auto download. Tyrian: Ship inertia. Donut Dodo: CRT layout. None where the switch does nothing: Duke Nukem 3D and Tomb Raider have no
 * mipmapped texture as they come (their textures take the same memory with every value), Cash Cow DX has none
 * either, and a game that stores its textures in 16 bits anyway. Tomb Raider: Mipmaps (0.7.11). Every other game:
 * Textures, a switch for every game that is not 16 bits anyway, but for the games on a core of their own
 * (CORE_FILES): the ES2 profile's driver has no PND_TEX16 */
static int set_own(int g)
{
    static const char *none[] = { "duke3d", "cavestory", "abuse", "mdk", "darkforces", "pilotwings64", "lumines", "lumines2",
                                  "sunstreak", "cashcowdx" };
    const char *id = GAMES[g].id;
    if (!strcmp(id, "q3") || !strcmp(id, "teamarena"))
        return SET_DL;
    if (!strcmp(id, "openlara"))
        return SET_MIPS;
    if (!strcmp(id, "tyrian"))
        return SET_INERTIA;
    if (!strcmp(id, "donutdodo"))
        return SET_DONUT_CRT;
    if (!strcmp(id, "undertale"))
        return SET_UNDERTALE_LINES;
#ifdef PND_OVERLAY
#include "overlay/config_set_own.inc"
#endif
    for (size_t i = 0; i < sizeof none / sizeof none[0]; i++)
        if (!strcmp(id, none[i]))
            return -1;
    if (core_file_of(g))
        return -1;
    return SET_TEX;
}

/* the last of Frame rate's options a game's row offers. Quake draws and steps its physics 72 times
 * a second at most (QuakeSpasm's host_maxfps, and more "breaks physics" by the engine's own
 * warning), so a faster screen would show its frames unevenly: its three end at 70 on HDMI (72
 * is for the VGA modes to come). Their run.sh holds PND_HZ to it too */
static int hz_top(int g)
{
    const char *id = GAMES[g].id;
    int top = SETTINGS[SET_HZ].n - 1;
    if (!strcmp(id, "quake") || !strcmp(id, "armagon") || !strcmp(id, "dissolution"))
        while (top > 0 && atoi(SETTINGS[SET_HZ].val[top]) > 70)
            top--;
    return top;
}

/* What the TV on HDMI takes (0.7.6: the rates that need FreeSync are offered only to a TV that has it). The
 * driver reads the TV's EDID from the HDMI transmitter (pnd_gl_tv_range, driver 0.5.13: 30 ms, so in a
 * thread of its own): asked at the start and again whenever a game's settings are opened, since TVs and
 * their FreeSync switches change while Config stays open. PND_TV_RANGE, for trying the row without such
 * TVs: "40-120", "none" (a TV without FreeSync) or "notv". */
#define TV_UNKNOWN HZ_TV_UNKNOWN        /* not asked yet, or a driver that cannot tell: every rate offered */
static _Atomic int tv_state = TV_UNKNOWN;   /* -1 no TV on HDMI, 0 a TV without FreeSync, 1 one with: */
static _Atomic int tv_lo, tv_hi;        /* its range, frames a second */
static _Atomic int tv_asking;

static void *tv_thread(void *arg)
{
    (void)arg;
    int lo = 0, hi = 0, st = TV_UNKNOWN;
    const char *e = getenv("PND_TV_RANGE");
    int (*range)(int *, int *) = (int (*)(int *, int *))dlsym(RTLD_DEFAULT, "pnd_gl_tv_range");
    if (e)
        st = sscanf(e, "%d-%d", &lo, &hi) == 2 && lo > 0 && hi > lo ? 1 : !strcmp(e, "none") ? 0 : -1;
    else if (range)
        st = range(&lo, &hi);
    if (st != atomic_load(&tv_state) || (st == 1 && (lo != atomic_load(&tv_lo) || hi != atomic_load(&tv_hi)))) {
        if (st == 1)
            fprintf(stderr, "config: the TV on HDMI names FreeSync from %d to %d frames a second\n", lo, hi);
        else if (st != TV_UNKNOWN)
            fprintf(stderr, "config: %s\n", st == 0 ? "the TV on HDMI names no FreeSync" : "no TV on HDMI");
    }
    atomic_store(&tv_lo, lo), atomic_store(&tv_hi, hi);
    atomic_store(&tv_state, st);
    atomic_store(&tv_asking, 0);
    return NULL;
}

static void tv_ask(void)
{
    if (atomic_exchange(&tv_asking, 1))
        return;
    pthread_t th;
    if (pthread_create(&th, NULL, tv_thread, NULL) == 0)
        pthread_detach(th);
    else
        atomic_store(&tv_asking, 0);
}

/* Frame rate's option i is offered (hz.h): one the game's list has and the driver would set on this TV */
static int hz_ok(int g, int i)
{
    return hz_offered(atoi(SETTINGS[SET_HZ].val[i]), atoi(SETTINGS[SET_HZ].val[hz_top(g)]), atomic_load(&tv_state),
                      atomic_load(&tv_lo), atomic_load(&tv_hi));
}

/* ---- add-ons (0.19.0): the games on the Doom engine (addons.h) ------------------------------
 * Each game's choice is the name of an entry in addons/ of its data folder ("" none), its line in
 * settings/GAME.cfg addon=NAME; settings.sh hands it to run.sh (pnd_addon), which loads it and keeps
 * the game's saves for it in a folder of their own. The list is the folder's entries that fit the
 * game (addon_want: the maps it plays), read when the row's menu opens. */
static char addon_sel[NGAMES][ADDON_NAME];
static addon addon_found[ADDON_MAX];    /* the open menu's add-ons, its entries 1 and on */

/* the maps the game plays (AM_*), 0 for a game without add-ons; Heretic's are Doom's format, ExMy */
static unsigned addon_want(int g)
{
    static const struct { const char *id; unsigned want; } W[] = {
        { "doom", AM_DOOM_E }, { "doom2", AM_DOOM_M }, { "plutonia", AM_DOOM_M }, { "tnt", AM_DOOM_M },
        { "heretic", AM_DOOM_E }, { "hexen", AM_HEXEN_M }, { "deathkings", AM_HEXEN_M },
    };
    for (size_t i = 0; i < sizeof W / sizeof W[0]; i++)
        if (!strcmp(GAMES[g].id, W[i].id))
            return W[i].want;
    return 0;
}

/* DeHackEd patches: PrBoom+'s (Doom's games); not offered alone for Raven's */
static int addon_deh(int g) { return (addon_want(g) & (AM_DOOM_E | AM_DOOM_M)) && strcmp(GAMES[g].id, "heretic"); }

/* the row: a game with add-ons, unless it runs its shareware episode (a map pack needs the full
 * game's textures and monsters; run.sh loads none then) */
static int addon_row(int g) { return addon_want(g) && gs[g].data <= 0; }

static void addon_dir(int g, char *p, size_t n) { snprintf(p, n, "%.511s/addons", gdata[g]); }

/* the row's value: the add-on's title, "None" */
static const char *addon_text(int g, char *buf, size_t n)
{
    if (!addon_sel[g][0])
        return SETTINGS[SET_ADDON].opt[0];
    addon_label(addon_sel[g], buf, n);
    return buf;
}

/* settings/GAME.cfg's addon= line (Config's own reading: the names are free text, not one of a
 * table's values) */
static void addon_load(int g)
{
    char p[1024], line[ADDON_NAME + 16];
    addon_sel[g][0] = 0;
    snprintf(p, sizeof p, "%s/settings/%s.cfg", root, GAMES[g].id);
    FILE *f = fopen(p, "r");
    if (!f)
        return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        size_t n = strlen(line + 6);
        if (!strncmp(line, "addon=", 6) && !strchr(line + 6, '/') && n < sizeof addon_sel[g])
            memcpy(addon_sel[g], line + 6, n + 1);  /* (a longer name is no entry's: addons_list) */
    }
    fclose(f);
}

/* the settings a game's page shows, and the one in its row r (-1 a row below them: the install's,
 * the game files'): its Selected Add-on first, the four every game has, its own */
/* gibletto's ports: the Version row alone (his game takes its size and the rest from his own settings);
 * -1 for a port of one version (Ikaruga), whose page has no Version row */
static int main_set(int g)
{
    return !strcmp(GAMES[g].id, "mvc2") ? SET_VER_MVC2 : !strcmp(GAMES[g].id, "cvs2") ? SET_VER_CVS2 : -1;
}

/* the version Launch starts: the row's, or the first whose data is there when the row's is not */
static int main_eff(int g)
{
    int s = main_set(g), k = s < 0 ? 0 : setv[g][s];
    if (gmask[g] & (1u << k))
        return k;
    for (int i = 0; s >= 0 && i < SETTINGS[s].n; i++)
        if (gmask[g] & (1u << i))
            return i;
    return k;
}

/* a two-version game on the SPEC VR2 core: its Version row (gibletto's ports' Arcade and Dreamcast), -1 for a
 * game without; the version Launch starts, as main_eff; a version's files not there yet (the install row
 * offers it). Its run.sh reads version= and takes the other version where the row's has no files, as here */
static int vr2_set(int g) { return vr2_two(g) >= 0 ? SET_VER_MVC2 : -1; }
static int vr2_eff(int g)
{
    int s = vr2_set(g), k = s < 0 ? 0 : setv[g][s];
    if (gmask[g] & (1u << k))
        return k;
    for (int i = 0; s >= 0 && i < SETTINGS[s].n; i++)
        if (gmask[g] & (1u << i))
            return i;
    return k;
}
static int vr2_more(int g) { return vr2_two(g) >= 0 && gmask[g] != 3u; }
/* The version Launch starts has its files made from the player's (0.46.2)? Its folder of the data folder holds
 * `prepared`, which the game's prepare.sh writes last. *ver: that folder's name, which is the version's name for
 * prepare.sh. A game without versions has nothing to make */
static int vr2_prepared(int g, const char **ver)
{
    static char v[16];
    int t = vr2_two(g);
    *ver = "";
    if (t < 0)
        return 1;
    const char *f = VR2_VERS[t].file[vr2_eff(g)][0];
    snprintf(v, sizeof v, "%.*s", (int)strcspn(f, "/"), f);
    *ver = v;
    char p[1100];
    snprintf(p, sizeof p, "%.511s/%s/prepared", gdata[g], v);
    return access(p, F_OK) == 0;
}
/* One of its two versions is there and the install folder has nothing of the other (0.45.1): what the other one
 * needs, for the install window. Until then the window said that all files were in place, which a player who
 * asked for the other version's files could do nothing with. NULL: none or both are there */
static const char *vr2_other(int g)
{
    static char t[512];
    int v = vr2_two(g);
    if (v < 0 || (gmask[g] != 1u && gmask[g] != 2u))
        return NULL;
    int have = gmask[g] == 1u ? 0 : 1;
    snprintf(t, sizeof t, "The %s version is installed. The %s version needs %s. Put the files into the install "
             "folder, then check again.", VR2_VERS[v].name[have], VR2_VERS[v].name[!have], VR2_VERS[v].need[!have]);
    return t;
}
/* that row's values as this game's page names them: the arcade game by its board */
static const char *vr2_ver_name(int k) { return k == 0 ? "Arcade (NAOMI)" : "Dreamcast"; }

/* the <file> path of that version for his main; NULL for every other game */
static const char *main_path(int g)
{
    if (!main_game(g))
        return NULL;
    /* kimchiman52's three: no file line */
    if (kimch_dir(GAMES[g].dir))
        return NULL;
    const char *labels[4], *paths[4];
    int n = main_list(GAMES[g].id, labels, paths), k = main_eff(g);
    return k >= 0 && k < n ? paths[k] : NULL;
}

/* gibletto's ports with a Frame rate row under their Version: Marvel vs. Capcom 2 (his rate=, 0.7.2) and
 * Capcom vs. SNK 2 (0.3) */
static int rate_row(int g)
{
    return main_game(g) && (!strcmp(GAMES[g].id, "mvc2") || !strcmp(GAMES[g].id, "cvs2"));
}

/* the Frame rate setting of the version Launch starts: the Dreamcast's or the arcade game's */
static int rate_set(int g)
{
    const char *p = main_path(g);
    return p && !strcmp(p, "dc") ? SET_RATE_DC : SET_RATE_ARCADE;
}

/* the rows under Version on gibletto's ports' pages, the version Launch starts deciding: SETTINGS' places
 * into rows, their count. Free play the arcade game's alone (the Dreamcast version takes no coins) */
static int main_rows(int g, int *rows)
{
    int n = 0;
    if (!main_game(g))
        return 0;
    const char *p = main_path(g);
    int dc = p && !strcmp(p, "dc");
    if (!strcmp(GAMES[g].id, "mvc2") || !strcmp(GAMES[g].id, "cvs2"))
        rows[n++] = SET_RES_MAIN, rows[n++] = SET_SCAN;
    if (!strcmp(GAMES[g].id, "mvc2")) {
        rows[n++] = dc ? SET_RATE_DC : SET_RATE_ARCADE;
        rows[n++] = SET_UNLOCK;
        if (!dc)
            rows[n++] = SET_FREEPLAY, rows[n++] = SET_REGION_MVC2;
    } else if (!strcmp(GAMES[g].id, "cvs2")) {
        /* his 0.3: rate and unlock in every version (0.2: unlock the Dreamcast's alone, no rate) */
        rows[n++] = dc ? SET_RATE_DC : SET_RATE_ARCADE;
        rows[n++] = SET_UNLOCK_CVS2;
        if (!dc)
            rows[n++] = SET_FREEPLAY_CVS2;
    } else if (!strcmp(GAMES[g].id, "ikaruga")) {
        /* Ikaruga (0.35.0): its OSD's options as well, in its options.txt (ika_read): chosen here before a start,
         * where the OSD's take effect at the next (Reset game). On the SPEC VR2 core those that count there: the
         * size, the textures and the chain box are the arcade's (its file keeps what its Pinedra GPU entry has) */
        rows[n++] = SET_SCAN, rows[n++] = SET_IKA_ROTATE, rows[n++] = SET_IKA_FLIP, rows[n++] = SET_IKA_SCALE;
        rows[n++] = SET_BIOS;
    } else if (!strcmp(GAMES[g].id, "underdefeat")) {
        rows[n++] = SET_SCAN, rows[n++] = SET_BIOS;
    } else if (!strcmp(GAMES[g].id, "th06") || !strcmp(GAMES[g].id, "th07") || !strcmp(GAMES[g].id, "animalcrossing")) {
        /* kimchiman52's: Analog video alone; the rest are their OSD's options */
        rows[n++] = SET_SCAN;
    }
    return n;
}

/* the rows of an author's port (ext_game): Analog video, Vertical sync and Frame rate, which reach his
 * game through settings.sh (his run.sh reads it) and the driver; no Resolution (his game's window is
 * its own) */
static int ext_rows(int g, int *rows)
{
    int n = 0;
    if (!ext_game(g))
        return 0;
    rows[n++] = SET_SCAN, rows[n++] = SET_VSYNC, rows[n++] = SET_HZ;
    return n;
}

/* a shooter: Invert look on its page (0.35.0), the gamepad's right stick looking up and down */
static int invert_row(int g)
{
    static const char *on[] = { "quake", "armagon", "dissolution", "q2", "reckoning", "groundzero", "q3", "teamarena",
                                "doom", "doom2", "plutonia", "tnt", "hexen", "deathkings", "heretic", "duke3d" };
    for (size_t i = 0; i < sizeof on / sizeof on[0]; i++)
        if (!strcmp(GAMES[g].id, on[i]))
            return 1;
    return 0;
}

/* hust's NAOMI ports: NAOMI BIOS on the page (SET_BIOS). Chaos Field's and Border Down's is a line of Collection's
 * file, which their run.sh reads; Ikaruga's and Under Defeat's is their own OSD's (bios_path) */
static int bios_row(int g) { return !strcmp(GAMES[g].id, "chaosfield") || !strcmp(GAMES[g].id, "borderdown"); }
/* the one row a game on the SPEC VR2 core has of its own, after Analog video (-1: none) */
static int vr2_own(int g) { return bios_row(g) ? SET_BIOS : !strcmp(GAMES[g].id, "virtuafighter4") ? SET_DETAIL : -1; }
/* ... and a second one, after it */
static int vr2_own2(int g) { return !strcmp(GAMES[g].id, "virtuafighter4") ? SET_VFNET : -1; }

/* a game whose logic takes one step a picture and that is made for the screen's 60: Maldita Castilla and Cursed Castilla
 * (GameMaker). Faster without vertical sync, slower at a lower frame rate, so its page has neither row, and its run.sh
 * sets both. Lumines and Lumines II the same: their steps are the PSP's display's. Undertale (GameMaker) takes 30
 * steps a second, one a picture: its run.sh sets vertical sync and a frame rate of 30 */
static int paced_game(int g)
{
    return !strcmp(GAMES[g].id, "maldita") || !strcmp(GAMES[g].id, "cursedcastilla") || !strcmp(GAMES[g].id, "lumines")
           || !strcmp(GAMES[g].id, "lumines2") || !strcmp(GAMES[g].id, "undertale");
}

static int nset(int g)
{
    int rows[MAX_ROWS];
    if (pw_game(g))
        return pw_rows(g, rows);
    return main_game(g) ? (main_set(g) >= 0) + main_rows(g, rows) : ext_game(g) ? ext_rows(g, rows)
           : vr2_game(g) ? (vr2_set(g) >= 0) + 1 + (vr2_own(g) >= 0) + (vr2_own2(g) >= 0) : NCOMMON - 2 * paced_game(g) + 1 + (set_own(g) >= 0)
             + addon_row(g) + invert_row(g);
}
static int set_at(int g, int r)
{
    if (r < 0 || r >= nset(g))
        return -1;
    if (pw_game(g)) {
        int rows[MAX_ROWS];
        pw_rows(g, rows);
        return rows[r];
    }
    if (vr2_game(g))                    /* a game on the SPEC VR2 core: its Version where it has two, Analog video */
        return vr2_set(g) >= 0 && r == 0 ? vr2_set(g) : r == (vr2_set(g) >= 0) ? SET_SCAN
               : r == (vr2_set(g) >= 0) + 1 ? vr2_own(g) : vr2_own2(g);
    if (main_game(g)) {
        int rows[MAX_ROWS];
        main_rows(g, rows);
        if (main_set(g) < 0)            /* one version (Ikaruga): no Version row */
            return rows[r];
        return r == 0 ? main_set(g) : rows[r - 1];
    }
    if (ext_game(g)) {
        int rows[MAX_ROWS];
        ext_rows(g, rows);
        return rows[r];
    }
    if (addon_row(g) && r-- == 0)
        return SET_ADDON;
    if (r == 1)                         /* Analog video, under Resolution (0.28.0) */
        return SET_SCAN;
    r -= r > 1;
    if (paced_game(g) && r > 0)         /* no Vertical sync, no Frame rate */
        r = r == 1 ? SET_FPS : r + 2;
    if (r < NCOMMON)
        return r;
    if (set_own(g) >= 0 && r == NCOMMON)
        return set_own(g);
    return SET_INVERT;                  /* the last: a shooter's Invert look (nset counted it) */
}

/* a file of lines with the line of KEY (its name up to a space, a tab or '=') replaced by LINE, or LINE
 * added; the other lines as they are (a Windows line end taken off). 1 when the file holds it after */
static int line_put(const char *path, const char *key, const char *line)
{
    char tmp[1100], buf[512];
    size_t kl = strlen(key);
    FILE *in = fopen(path, "r");
    if (in) {
        /* the file as it should be already: nothing written */
        int same = 0, other = 0;
        while (fgets(buf, sizeof buf, in)) {
            buf[strcspn(buf, "\r\n")] = 0;
            if (!strncmp(buf, key, kl) && strchr(" \t=", buf[kl] ? buf[kl] : '='))
                same += !strcmp(buf, line), other += !!strcmp(buf, line);
        }
        fclose(in);
        if (same == 1 && !other)
            return 1;
    }
    snprintf(tmp, sizeof tmp, "%s.new", path);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return 0;
    in = fopen(path, "r");
    while (in && fgets(buf, sizeof buf, in)) {
        buf[strcspn(buf, "\r\n")] = 0;
        if (!(!strncmp(buf, key, kl) && strchr(" \t=", buf[kl] ? buf[kl] : '=')))
            fprintf(f, "%s\n", buf);
    }
    if (in)
        fclose(in);
    fprintf(f, "%s\n", line);
    int ok = fclose(f) == 0;
    return ok && rename(tmp, path) == 0;
}

/* Marvel vs. Capcom 2's Frame rate (the version Launch starts: rate_set) into gibletto's own files beside
 * his install (0.24.0): rate= in games/mvc2/mvc2.cfg ("key = value" lines, his 0.7.2: dc, arcade,
 * arcade15), which his game paces its frames by and gives the analog output (PND_SCAN_HZ); and PND_HZ= in
 * games/mvc2/env.txt, which his start script exports: the driver's fixed rate for HDMI, the same rate to
 * four decimals (driver 0.5.65), so that a TV with FreeSync shows every frame once; a TV without keeps
 * 60 Hz (the driver leaves the screen as it is). His rates as his port computes them: the Dreamcast's
 * 858 x 525 dots at 27 MHz, the board's 852 x 530 at 27 MHz, at 15 kHz 852 x 537 at 13.5 MHz a field.
 * Written when the page is saved and when Launch starts the game (the hand-off at the end of main), only
 * where a line differs; never at the start: his port may be set up by his own script and played from his
 * own menu entries, and their files stay as their player left them */
static void main_cfg_path(int g, char *p, size_t n);
static int main_rate_files(int g)
{
    /* 60 (his rate's number: 57 to 61), as the games ran before rate=; PND_HZ=60 the screen's own rate,
     * every TV's */
    static const double hz[4] = { 60.0, 27000000.0 / (858.0 * 525.0), 27000000.0 / (852.0 * 530.0),
                                  2 * 13500000.0 / (852.0 * 537.0) };
    int rs = rate_set(g), k = setv[g][rs];
    if (k < 0 || k > 3)
        k = SETTINGS[rs].def;
    char d[700], p[760], line[64];
    snprintf(d, sizeof d, "%s/games/%s", fat_base(), GAMES[g].dir);
    if (access(d, F_OK) != 0)
        return 1;                       /* not set up: his setup's files come first */
    main_cfg_path(g, p, sizeof p);
    snprintf(line, sizeof line, "rate = %s", SETTINGS[rs].val[k]);
    int ok = line_put(p, "rate", line);
    snprintf(p, sizeof p, "%s/env.txt", d);
    snprintf(line, sizeof line, "PND_HZ=%.4f", hz[k]);
    return line_put(p, "PND_HZ", line) && ok;
}

/* a line "KEY = VALUE" (or KEY=VALUE) of a file: VALUE into out, 1; 0 none */
static int line_get(const char *path, const char *key, char *out, size_t n)
{
    char buf[512];
    size_t kl = strlen(key);
    int found = 0;
    FILE *f = fopen(path, "r");
    while (f && fgets(buf, sizeof buf, f)) {
        buf[strcspn(buf, "\r\n")] = 0;
        if (strncmp(buf, key, kl) || !strchr(" \t=", buf[kl] ? buf[kl] : '='))
            continue;
        const char *v = buf + kl;
        while (*v == ' ' || *v == '\t')
            v++;
        if (*v != '=')
            continue;
        for (v++; *v == ' ' || *v == '\t'; v++)
            ;
        snprintf(out, n, "%s", v);
        size_t l = strlen(out);
        while (l && (out[l - 1] == ' ' || out[l - 1] == '\t'))
            out[--l] = 0;
        found = 1;                      /* (the last one counts, as for his reader's line in place) */
    }
    if (f)
        fclose(f);
    return found;
}

/* the rows whose values are lines of gibletto's own files, not Collection's: his games/GAME/GAME.cfg, which
 * his game's menus (the arcade's test menu, his F1 screen) write as well, and games/GAME/env.txt (env),
 * which a player may edit: the row shows what was set last, wherever. The game, the setting, the file, his
 * key and its words for On and Off */
static const struct { const char *id; int set, env; const char *key, *on, *off; } MAIN_FILE[] = {
    { "mvc2", SET_UNLOCK, 0, "unlock", "all", "off" },
    { "mvc2", SET_FREEPLAY, 0, "freeplay", "on", "off" },
    { "mvc2", SET_REGION_MVC2, 0, "region", NULL, NULL },      /* (the setting's own words: below) */
    { "cvs2", SET_UNLOCK_CVS2, 0, "unlock", "all", "earned" },
    { "cvs2", SET_FREEPLAY_CVS2, 0, "freeplay", "on", "off" },
    { "mvc2", SET_RES_MAIN, 1, "PND_240P", "1", "0" },
    { "cvs2", SET_RES_MAIN, 1, "PND_240P", "1", "0" },
};
#define NMAIN_FILE ((int)(sizeof MAIN_FILE / sizeof MAIN_FILE[0]))

static void main_cfg_path(int g, char *p, size_t n)
{
    snprintf(p, n, "%s/games/%s/%s.cfg", fat_base(), GAMES[g].dir, GAMES[g].dir);
}

/* a MAIN_FILE row's file: his GAME.cfg, or env.txt beside it */
static void main_file_path(int g, int env, char *p, size_t n)
{
    if (env)
        snprintf(p, n, "%s/games/%s/env.txt", fat_base(), GAMES[g].dir);
    else
        main_cfg_path(g, p, n);
}

/* Ikaruga's options (0.35.0): hust's MiSTer main keeps its OSD's in games/ikaruga/options.txt and hands them to the
 * game as it starts. Read here as it reads them (its 0.1's rotate=left and rotate=right, and without the file the
 * older res.txt and look.txt), written whole as it writes them: the page and the OSD always show the same.
 * rotate: 1 Rotate, 2 Flip */
typedef struct { int lines, width, soft, chain, mipmaps, rotate, scale; } ika_opt;

static int ika_width(int w) { return w == 512 || w == 480 || w == 400 || w == 320 ? w : 640; }

static void ika_read(ika_opt *o)
{
    char p[700], line[64];
    int v, w, h;
    *o = (ika_opt){ 240, 640, 0, 1, 1, 0, 0 };
    snprintf(p, sizeof p, "%s/games/ikaruga/options.txt", fat_base());
    FILE *f = fopen(p, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            if (sscanf(line, "lines=%d", &v) == 1)
                o->lines = v == 480 ? 480 : 240;
            else if (sscanf(line, "width=%d", &v) == 1)
                o->width = ika_width(v);
            else if (!strncmp(line, "textures=", 9))
                o->soft = !strncmp(line + 9, "soft", 4);
            else if (!strncmp(line, "chain=", 6))
                o->chain = strncmp(line + 6, "original", 8) != 0;
            else if (sscanf(line, "mipmaps=%d", &v) == 1)
                o->mipmaps = v != 0;
            else if (sscanf(line, "hdmi_scale=%d", &v) == 1)
                o->scale = v == 1;
            else if (!strncmp(line, "rotate=", 7)) {
                const char *s = line + 7;
                o->rotate = !strncmp(s, "right", 5) ? 3
                            : (o->rotate & 2) | (!strncmp(s, "on", 2) || !strncmp(s, "left", 4));
            } else if (!strncmp(line, "flip=", 5))
                o->rotate = (o->rotate & 1) | (!strncmp(line + 5, "on", 2) ? 2 : 0);
        }
        fclose(f);
        return;
    }
    snprintf(p, sizeof p, "%s/games/ikaruga/res.txt", fat_base());
    if ((f = fopen(p, "r"))) {
        if (fgets(line, sizeof line, f) && sscanf(line, "%dx%d", &w, &h) == 2)
            o->width = ika_width(w), o->lines = h == 480 ? 480 : 240;
        fclose(f);
    }
    snprintf(p, sizeof p, "%s/games/ikaruga/look.txt", fat_base());
    if ((f = fopen(p, "r"))) {
        if (fgets(line, sizeof line, f))
            o->soft = !strncmp(line, "soft", 4);
        fclose(f);
    }
}

static int ika_write(const ika_opt *o)
{
    char p[700], tmp[720];
    snprintf(p, sizeof p, "%s/games/ikaruga/options.txt", fat_base());
    snprintf(tmp, sizeof tmp, "%s.new", p);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return 0;
    int ok = fprintf(f, "lines=%d\nwidth=%d\ntextures=%s\nchain=%s\nmipmaps=%d\nrotate=%s\nflip=%s\nhdmi_scale=%d\n",
                     o->lines, o->width, o->soft ? "soft" : "sharp", o->chain ? "large" : "original", o->mipmaps,
                     o->rotate & 1 ? "on" : "off", o->rotate & 2 ? "on" : "off", o->scale) > 0;
    ok = fclose(f) == 0 && ok;
    if (!ok || rename(tmp, p) != 0) {
        unlink(tmp);
        return 0;
    }
    return 1;
}

/* the page's rows from it, and back */
static void ika_get(int g)
{
    ika_opt o;
    ika_read(&o);
    setv[g][SET_RES_MAIN] = o.lines == 240, setv[g][SET_IKA_TEX] = o.soft, setv[g][SET_IKA_CHAIN] = !o.chain;
    setv[g][SET_IKA_MIPS] = !o.mipmaps, setv[g][SET_IKA_ROTATE] = o.rotate & 1, setv[g][SET_IKA_FLIP] = o.rotate >> 1 & 1;
    setv[g][SET_IKA_SCALE] = o.scale;
}

static int ika_put(int g)
{
    char d[700];
    snprintf(d, sizeof d, "%s/games/ikaruga", fat_base());
    if (access(d, F_OK) != 0)
        return 1;                       /* not set up: his setup's files come first */
    ika_opt o, n;
    ika_read(&o);
    n = o;
    n.lines = setv[g][SET_RES_MAIN] == 1 ? 240 : 480, n.soft = setv[g][SET_IKA_TEX] == 1;
    n.chain = setv[g][SET_IKA_CHAIN] != 1, n.mipmaps = setv[g][SET_IKA_MIPS] != 1;
    n.rotate = (setv[g][SET_IKA_ROTATE] == 1) | (setv[g][SET_IKA_FLIP] == 1) << 1, n.scale = setv[g][SET_IKA_SCALE] == 1;
    if (!memcmp(&n, &o, sizeof n))
        return 1;
    return ika_write(&n);
}

/* NAOMI BIOS of Ikaruga and Under Defeat: their OSD's line, which their main keeps as the file naomi.on being there
 * in games/DIR. 0: not a game of theirs */
static int bios_path(int g, char *p, size_t n)
{
    if (!main_vr2(g))
        return 0;
    snprintf(p, n, "%s/games/%s/naomi.on", fat_base(), GAMES[g].dir);
    return 1;
}

static int bios_put(int g)
{
    char p[800];
    if (!bios_path(g, p, sizeof p) || (setv[g][SET_BIOS] == 1) == (access(p, F_OK) == 0))
        return 1;
    if (setv[g][SET_BIOS] != 1)
        return unlink(p) == 0;
    FILE *f = fopen(p, "w");
    return f && fclose(f) == 0;
}

/* the rows' values from his files (On only where it says the On word) */
static void main_file_get(int g)
{
    char p[800], v[32];
    if (bios_path(g, p, sizeof p))
        setv[g][SET_BIOS] = access(p, F_OK) == 0;
    if (!strcmp(GAMES[g].id, "ikaruga")) {
        ika_get(g);
        return;
    }
    for (int i = 0; i < NMAIN_FILE; i++)
        if (!strcmp(MAIN_FILE[i].id, GAMES[g].id)) {
            main_file_path(g, MAIN_FILE[i].env, p, sizeof p);
            if (!MAIN_FILE[i].on) {     /* a row of several values: his word, the setting's place of it */
                const setting *st = &SETTINGS[MAIN_FILE[i].set];
                setv[g][MAIN_FILE[i].set] = st->def;
                if (line_get(p, MAIN_FILE[i].key, v, sizeof v))
                    for (int o = 0; o < st->n; o++)
                        if (!strcasecmp(v, st->val[o]))
                            setv[g][MAIN_FILE[i].set] = o;
                continue;
            }
            setv[g][MAIN_FILE[i].set] = line_get(p, MAIN_FILE[i].key, v, sizeof v) && !strcmp(v, MAIN_FILE[i].on);
        }
}

/* ... and into it when the page is saved: only a row whose value differs from his file's (a line not
 * there and Off: nothing written) */
static int main_file_put(int g)
{
    char d[700], p[800], v[32], line[64];
    int ok = 1;
    snprintf(d, sizeof d, "%s/games/%s", fat_base(), GAMES[g].dir);
    if (access(d, F_OK) != 0)
        return 1;                       /* not set up: his setup's files come first */
    ok = bios_put(g);
    if (!strcmp(GAMES[g].id, "ikaruga"))
        return ika_put(g) && ok;
    for (int i = 0; i < NMAIN_FILE; i++) {
        if (strcmp(MAIN_FILE[i].id, GAMES[g].id))
            continue;
        main_file_path(g, MAIN_FILE[i].env, p, sizeof p);
        if (!MAIN_FILE[i].on) {         /* several values: written when it differs from his file's (none: his
                                         * default, the setting's) */
            const setting *st = &SETTINGS[MAIN_FILE[i].set];
            int k = setv[g][MAIN_FILE[i].set], had = line_get(p, MAIN_FILE[i].key, v, sizeof v);
            if (k < 0 || k >= st->n || (had ? !strcasecmp(v, st->val[k]) : k == st->def))
                continue;
            snprintf(line, sizeof line, MAIN_FILE[i].env ? "%s=%s" : "%s = %s", MAIN_FILE[i].key, st->val[k]);
            ok = line_put(p, MAIN_FILE[i].key, line) && ok;
            continue;
        }
        int on = setv[g][MAIN_FILE[i].set] == 1;
        if (on == (line_get(p, MAIN_FILE[i].key, v, sizeof v) && !strcmp(v, MAIN_FILE[i].on)))
            continue;
        snprintf(line, sizeof line, MAIN_FILE[i].env ? "%s=%s" : "%s = %s", MAIN_FILE[i].key,
                 on ? MAIN_FILE[i].on : MAIN_FILE[i].off);
        ok = line_put(p, MAIN_FILE[i].key, line) && ok;
    }
    return ok;
}

/* at the start: the rows his files hold as they say (his game's menus may have changed them); nothing
 * written (main_rate_files) */
static void main_sync(void)
{
    for (int g = 0; g < NGAMES; g++)
        if (main_game(g) && gs[g].installed)
            main_file_get(g);
}

/* settings/GAME.cfg: res= only while the size is Pinedra's, the settings the game has, its add-on */
static int save_game(int g)
{
    int v[NSET];
    memcpy(v, setv[g], sizeof v);
    if (pw_game(g)) {
        for (int k = 0; k < NSET; k++)
            if (!(k == SET_SCAN && v[k] > 0) &&
                !(k >= SET_PW_PRESET && k < SET_PW_RESET && k != SET_PW_PANEL))
                v[k] = -1;
        return save_file_x(GAMES[g].id, GAMES[g].name, SETTINGS, NSET, v, NULL);
    }
    if (main_game(g)) {                 /* gibletto's ports: version= (and Marvel vs. Capcom 2's rate_arcade= and rate_dc=) */
        for (int s = 0; s < NSET; s++)
            if (s != main_set(g) && !((s == SET_RATE_ARCADE || s == SET_RATE_DC) && rate_row(g)) &&
                !(s == SET_SCAN && v[s] > 0))
                v[s] = -1;
        int ok = save_file_x(GAMES[g].id, GAMES[g].name, SETTINGS, NSET, v, NULL);
        if (ok && rate_row(g))
            ok = main_rate_files(g);
        return ok && main_file_put(g);
    }
    if (vr2_game(g)) {                  /* a game on the SPEC VR2 core: version= where it has two, and Analog video */
        for (int s = 0; s < NSET; s++)
            if (s != vr2_set(g) && !(s == SET_SCAN && v[s] > 0) && !((s == vr2_own(g) || s == vr2_own2(g)) && v[s] > 0))
                v[s] = -1;
        return save_file_x(GAMES[g].id, GAMES[g].name, SETTINGS, NSET, v, NULL);
    }
    if (gsz[g].game || ext_game(g))
        v[0] = -1;
    if (paced_game(g))
        v[SET_VSYNC] = v[SET_HZ] = -1;
    for (int s = NCOMMON; s < NSET; s++)
        if (s != set_own(g) && !(s == SET_240P && v[s] == 1) && !(s == SET_SCAN && v[s] > 0) &&
            !(s == SET_INVERT && invert_row(g)))
            v[s] = -1;                  /* (SET_ADDON's line: below) */
    char extra[ADDON_NAME + 8];
    snprintf(extra, sizeof extra, "addon=%s", addon_sel[g]);
    return save_file_x(GAMES[g].id, GAMES[g].name, SETTINGS, NSET, v, addon_want(g) && addon_sel[g][0] ? extra : NULL);
}

/* the size RES[n] (p240: as 640 x 240) into the game's file or Pinedra's settings (the Resolution
 * row's menu) */
static int size_set(int g, int n, int p240)
{
    gsize *z = &gsz[g];
    int w, h;
    sscanf(RES[n], "%dx%d", &w, &h);
    char d[1024];
    game_dir(g, d, sizeof d);
    int rw = w, rh = h;
    /* MDK and Dark Forces offer fixed modes. Let the driver scale its full 640 x 480 window into the visible area. */
    if (strcmp(GAMES[g].id, "mdk") && strcmp(GAMES[g].id, "darkforces"))
        pnd_area_window(&rw, &rh, area_pct());
    int r = z->game ? gamecfg_write(d, GAMES[g].id, gs[g].data, rw, rh) : 0;
    if (r < 0)
        return 0;
    z->w = w, z->h = h, z->game = r;
    if (r)
        z->rw = rw, z->rh = rh;
    setv[g][0] = n;
    setv[g][SET_240P] = p240;
    return save_game(g);
}

/* the sizes the games keep themselves: 640 x 480 reduced by the visible area (back to 640 x 480
 * without), any other as it is; at a change of the area and at the start (640 x 480 chosen in a
 * game's own menu meanwhile) */
static void area_games(void)
{
    for (int g = 0; g < NGAMES; g++) {
        gsize *z = &gsz[g];
        if (!strcmp(GAMES[g].id, "mdk") || !strcmp(GAMES[g].id, "darkforces"))
            continue;
        int rw = z->w, rh = z->h;
        pnd_area_window(&rw, &rh, area_pct());
        if (z->game != 1 || (rw == z->rw && rh == z->rh))
            continue;
        char d[1024];
        game_dir(g, d, sizeof d);
        if (gamecfg_write(d, GAMES[g].id, gs[g].data, rw, rh) == 1)
            z->rw = rw, z->rh = rh;
    }
}

static const char *size_text(int g, char *buf, size_t n)
{
    int k = res_index(gsz[g].w, gsz[g].h);
    if (gsz[g].game < 0)
        snprintf(buf, n, "Set in the game");
    else if (k == RES_DEF && setv[g][SET_240P])
        snprintf(buf, n, "%s", RES_240P_TEXT);
    else if (k >= 0)
        snprintf(buf, n, "%s", SETTINGS[0].opt[k]);
    else if (shape(gsz[g].w, gsz[g].h)[0])
        snprintf(buf, n, "%d x %d (%s)", gsz[g].w, gsz[g].h, shape(gsz[g].w, gsz[g].h));
    else
        snprintf(buf, n, "%d x %d", gsz[g].w, gsz[g].h);
    return buf;
}

/* ---- the hardware -------------------------------------------------------------------------- */

/* a display on HDMI: the ADV7513's hot plug bit (I2C bus 1, 0x39, register 0x42 bit 6; MiSTer's
 * main talks to it from user space as well), -1 unknown */
static int hdmi_plugged(void)
{
    int fd = open("/dev/i2c-1", O_RDWR);
    if (fd < 0)
        return -1;
    union { uint8_t byte; uint16_t word; uint8_t block[34]; } data;
    struct { uint8_t rw, cmd; uint32_t size; void *data; } args = { 1, 0x42, 2, &data };
    int r = -1;
    if (ioctl(fd, 0x0706 /* I2C_SLAVE_FORCE */, 0x39) == 0 && ioctl(fd, 0x0720 /* I2C_SMBUS */, &args) == 0)
        r = (data.byte >> 6) & 1;
    close(fd);
    return r;
}

/* direct_video=1 in MiSTer.ini's [MiSTer] section or a section for this core ([Pinedra...]): the
 * HDMI port then carries the core's analog picture, usually to a CRT through a converter */
static int direct_video(void)
{
    return ini_number("/media/fat/MiSTer.ini", "direct_video", 0) != 0;
}

/* The way MiSTer.ini says the screen is turned: osd_rotate, which turns MiSTer's own menu and is what the owner
 * of a cabinet with a screen on its side sets (turn.h) */
static int ini_turn(void)
{
    char p[1200];
    snprintf(p, sizeof p, "%s/MiSTer.ini", fat_base());
    return turn_of_osd_rotate(ini_number(p, "osd_rotate", 0));
}

/* the ARM's clock: the kernel's, or the HPS clock manager's main PLL (25 MHz reference, the VCO's
 * numerator and denominator, the MPU's two dividers), 0 unknown */
static int cpu_mhz(void)
{
    FILE *f = fopen("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_cur_freq", "r");
    long khz = 0;
    if (f) {
        if (fscanf(f, "%ld", &khz) != 1)
            khz = 0;
        fclose(f);
        if (khz > 0)
            return (int)(khz / 1000);
    }
    int fd = open("/dev/mem", O_RDONLY | O_SYNC);
    if (fd < 0)
        return 0;
    volatile uint32_t *c = mmap(NULL, 4096, PROT_READ, MAP_SHARED, fd, 0xFFD04000);
    int mhz = 0;
    if (c != MAP_FAILED) {
        uint32_t vco = c[0x40 / 4], mpu = c[0x48 / 4] & 0x1FF, alt = c[0xE0 / 4] & 0x1FF;
        double hz = 25e6 * (((vco >> 3) & 0x1FFF) + 1) / (((vco >> 16) & 0x3F) + 1) / (mpu + 1) / (alt + 1);
        if (hz > 100e6 && hz < 3000e6)
            mhz = (int)(hz / 1e6 + 0.5);
        munmap((void *)c, 4096);
    }
    close(fd);
    return mhz;
}

/* ---- the system ---------------------------------------------------------------------------- */

#define NSYS 9
static char sys_key[NSYS][32], sys_val[NSYS][160];
static int nsys;

static void sys_add(const char *k, const char *fmt, ...)
{
    if (nsys >= NSYS)
        return;
    va_list ap;
    va_start(ap, fmt);
    snprintf(sys_key[nsys], sizeof sys_key[0], "%s", k);
    vsnprintf(sys_val[nsys], sizeof sys_val[0], fmt, ap);
    va_end(ap);
    nsys++;
}

static void file_date(const char *path, char *out, size_t n)
{
    struct stat st;
    if (stat(path, &st) != 0) {
        snprintf(out, n, "not found");
        return;
    }
    struct tm tm;
    localtime_r(&st.st_mtime, &tm);
    strftime(out, n, "%Y-%m-%d %H:%M", &tm);
}

static void sys_scan(void)
{
    nsys = 0;
    /* the core's identity word */
    int fd = open("/dev/mem", O_RDONLY | O_SYNC);
    uint32_t id = 0, ver = 0, rel_lo = 0, rel_hi = 0;
    if (fd >= 0) {
        volatile uint32_t *c = mmap(NULL, 4096, PROT_READ, MAP_SHARED, fd, 0x31000000);
        if (c != MAP_FAILED) {
            id = c[0x10 / 4], ver = c[0x14 / 4];
            rel_lo = c[0x58 / 4], rel_hi = c[0x5C / 4];   /* the core's own version, level 15 on */
            munmap((void *)c, 4096);
        }
        close(fd);
    }
    /* the versions: the release's date (pinedra/VERSION), the core's, the driver's and Config's SemVer; the
     * core's as the core reports it from identity level 15 (core 1.1.0: the control block's 0x58), from the
     * package's list for an older one (its own is only in its OSD then; the word holds what an earlier core
     * left), the driver's as it answers (GL_VERSION "1.4 Pinedra X") */
    char p[1024], d[64], v[32], cv[64];
    snprintf(p, sizeof p, "%s/VERSION", root);
    first_line(p, v, sizeof v);
    const char *gv = (const char *)glGetString(GL_VERSION), *dv = gv ? strstr(gv, "Pinedra ") : NULL;
    /* the release is Pinedra Collection's (0.32.0), and the GPU it ships, the core and the driver, a row of its
     * own: "Collection" and "Pinedra GPU" (the compact page's key column holds about 16 letters) */
    sys_add("Collection", "release %s, app %s", v[0] ? v : "not from a package", CONFIG_VERSION);
    if (id == 0x52444E50u && ver >= 15)
        snprintf(cv, sizeof cv, "%u.%u.%u", rel_hi & 0xFFFFu, rel_lo >> 16, rel_lo & 0xFFFFu);
    else
        versions_get("core", cv, sizeof cv);
    if (id == 0x52444E50u)
        sys_add("Pinedra GPU", "core %s, driver %s, interface level %u", cv[0] ? cv : "?", dv ? dv + 8 : "unknown",
                ver);
    else
        sys_add("Pinedra GPU", "core not found (another core, or not a MiSTer), driver %s", dv ? dv + 8 : "unknown");
    /* the GPU's clock (0.39.1): the games' as chosen, Collection's as its core says (0x58 [63:48], 0: 100) */
    sys_add("GPU clock", "%d MHz in games, %u MHz here", strcmp(game_core(), CORE_125) ? 100 : 125,
            id == 0x52444E50u && ver >= 15 && rel_hi >> 16 ? rel_hi >> 16 : 100);
    file_date("/media/fat/MiSTer", d, sizeof d);
    sys_add("MiSTer main", "%s", d);
    struct statvfs vf;
    if (statvfs("/media/fat", &vf) == 0)
        sys_add("SD card", "%.1f GB free of %.1f GB", (double)vf.f_bavail * vf.f_frsize / 1e9,
                (double)vf.f_blocks * vf.f_frsize / 1e9);
    FILE *f = fopen("/proc/meminfo", "r");
    long tot = 0, avail = 0;
    if (f) {
        char line[128];
        while (fgets(line, sizeof line, f)) {
            sscanf(line, "MemTotal: %ld", &tot);
            sscanf(line, "MemAvailable: %ld", &avail);
        }
        fclose(f);
        sys_add("Memory", "%ld MB free of %ld MB", avail / 1024, tot / 1024);
    }
    long cores = sysconf(_SC_NPROCESSORS_ONLN);
    int mhz = cpu_mhz();
    if (mhz)
        sys_add("CPU", "ARM Cortex-A9, %ld cores, %d MHz", cores, mhz);
    else
        sys_add("CPU", "ARM Cortex-A9, %ld cores", cores);
    double up = 0;
    f = fopen("/proc/uptime", "r");
    if (f) {
        if (fscanf(f, "%lf", &up) != 1)
            up = 0;
        fclose(f);
    }
    sys_add("Uptime", "%dh %02dmin", (int)(up / 3600), (int)fmod(up / 60, 60));
    sys_add("Picture", "%d x %d%s", ui_W, ui_H,
            ui_turn == UI_CW ? ", screen turned CW" : ui_turn == UI_CCW ? ", screen turned CCW" : "");   /* its samples a pixel are the core's (2 since core 1.0.0) */
    int n = 0;
    for (int i = 0; i < NGAMES; i++)
        n += ready(i);
    sys_add("Games ready", "%d of %d", n, nshown);
}

/* ---- the state ----------------------------------------------------------------------------- */

enum { PG_GAMES, PG_GUIDE, PG_SETTINGS, PG_SYSTEM, PG_ABOUT, NPAGES };
static const char *PAGE_NAME[NPAGES] = { "Games", "Guide", "Settings", "System", "About" };
enum { A_UP, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK, A_PREV, A_NEXT, A_PLAY, A_VIEW };

static SDL_Window *win;
static int fixed_size;          /* --size: the screen setting does not resize */
static int hdmi;                /* hdmi_plugged() at the start */
static int dvideo;              /* direct_video() at the start */
static int page, sel, row, crow;
static float guide_scroll;          /* the guide page's (guide_page) */
static float sm_scroll, sm_row, sm_tab_x, sm_tab_w;
static int g_top;               /* the pictures' first row in view: games_page moves it only where it must */
static float t_page = -10, t_toast = -10, t_value = -10, t_exit = -1, t_scat = -10;
static int tate;                        /* a screen on its side: the layout for it (layout) */
static float area_due = -1;     /* when a change of the visible area applies: once the presses stop */
static float pulse;
static float scene_hz;          /* where the horizon's line lies (scene_draw), a fraction of the height */
static char toast[128];
static int quit_code = -1, play_game = -1;
static const char *tool_next;           /* a core's adjust program to start as Collection ends ("DIR SCRIPT", tool_start) */
static float now;

/* the Games page (games_page): the pictures, a game's page, its settings */
typedef struct { int cols, rows; float x0, y0, tw, th, gx, rh; int nf; } grid_geo;
static void grid_layout(grid_geo *G);
static void g_open(int open);
static float g_from, g_to, t_gopen = -10;  /* the opening: from, to, since (g_open_e) */
#ifndef OPEN_TIME
#define OPEN_TIME 0.38f                 /* (a test build stretches it, to capture the way between) */
#endif
static float lift[NGAMES];              /* the chosen picture's rise, 0 to 1 */
static float t_sel = -10;               /* when the focus came to the chosen picture */
static int fbtn;                        /* Game files' button: Move 0, Delete 1 */
static int gmode, gbtn;                 /* 0 the pictures, 1 a game's page (gbtn: Launch 0, Settings 1), 2 its settings */

/* The games page's view, kept for the next start (settings/view.cfg; 0.23.0): all the release's games, or
 * only those ready to play (ready: the engine and the files there). Y on the controller, F on the keyboard,
 * in the grid. */
static const setting VSETTINGS[] = {
    { "Games shown", "games", NULL, 2, 0, { "All", "Installed" }, { "all", "installed" } },
};
static int view_v[1];                   /* 1: only the installed games */

/* the grid's games (shown): the release's and those installed, with the view's filter. The selection
 * stays on its game where that is still shown, else the next one shown in the list's order, else the
 * last. A game whose page is open stays while it is open (its files deleted from there): the grid
 * filters it when it comes back (the page's Back, another page) */
static void shown_build(void)
{
    int cur = nshown > 0 && sel >= 0 && sel < nshown ? shown[sel] : -1, keep = gmode != 0 ? cur : -1;
    nshown = 0;
    for (int i = 0; i < NGAMES; i++)
        if ((gs[i].installed || gs[i].avail) && (!view_v[0] || ready(i) || i == keep))
            shown[nshown++] = i;
    int s = -1;
    for (int k = 0; k < nshown && s < 0; k++)
        if (shown[k] == cur)
            s = k;
    for (int k = 0; k < nshown && s < 0; k++)
        if (shown[k] > cur)
            s = k;
    sel = s >= 0 ? s : nshown > 0 ? nshown - 1 : 0;
}
static float sm_btn, sm_set;            /* the focus between the buttons; the settings over the description */
/* the description's scroll where it is longer than its panel (0.18.0): up and down on the game's page, by
 * DESC_STEP lines; the game it belongs to, and how far it can go (games_page measures it) */
#define DESC_STEP 2.6f
static float desc_scroll, sm_desc, desc_most;
static int desc_g = -1;

/* ---- the games' pictures (art.c) ------------------------------------------------------------- */

/* made from each game's own files in a thread of their own, in the list's order (kept in settings/art/ once made,
 * art_get); the drawing thread uploads each as a texture, 512 x 512 with its mipmaps (made in the thread, as light:
 * art_levels), the picture in its top 384 rows. A game whose files changed (an install) is made again (art_redo).
 * The picture again at the grid's size in pixels (0.35.0): the Games page draws it 1:1 from whole pixels, as sharp
 * as the screen allows and with the GPU's quicker filter (bilinear, where the large one's mipmaps take trilinear at
 * half its speed: the page at 60 frames a second at 1280 x 720, where it made 55). Kept beside the picture
 * (art_scaled_*), so a start first reads the grid's copies alone, for every game whose kept picture still holds
 * (art_kept, without decoding it): the Games page's pictures within a second, the large ones (about 0.12 s each on
 * the MiSTer) after them, for the chosen picture's way to the game's page. Its size is the Games page's (gt_size:
 * w | h << 16); another size makes them again */
enum { AR_PENDING, AR_WORKING, AR_READY, AR_NONE };
static _Atomic int ar_state[NGAMES], ar_redo[NGAMES], ar_running;
static uint8_t *ar_px[NGAMES];          /* the large one's levels one after another (art_levels): the thread's while
                                         * AR_WORKING, the drawing's from AR_READY */
static GLuint ar_tex[NGAMES];
static float ar_t[NGAMES];              /* when its first texture came: it fades in */
static uint8_t *ar_gpx[NGAMES];         /* the grid's copy before the large one: the drawing's once ar_gready is 1 */
static _Atomic int ar_gready[NGAMES];   /* 1 that copy is there, 2 taken */
static uint8_t *ar_gnew[NGAMES];        /* a copy made with the large one (none kept, or another picture): with it */
static int ar_gsz[NGAMES], ar_gnsz[NGAMES];     /* their sizes: w | h << 16 */
static GLuint ar_gtex[NGAMES];
static int ar_gw[NGAMES], ar_gh[NGAMES], ar_gtry[NGAMES];
static float ar_gu[NGAMES], ar_gv[NGAMES];
static _Atomic int gt_size;             /* games_page's grid_layout: 0 not yet */

/* the grid's size in pixels: its w | h << 16, 0 not known */
static int grid_wh(int *w, int *h)
{
    int sz = atomic_load(&gt_size);
    *w = sz & 0xFFFF, *h = sz >> 16;
    return *w >= 8 && *h >= 8 && *w <= 1024 && *h <= 1024 ? sz : 0;
}

/* the large picture's levels: 512 x 512 (the picture, its last row repeated below it: the small levels keep its bottom
 * edge), then each next one */
#define ART_S 512
_Static_assert(ART_W == ART_S, "the picture as wide as its texture");
static uint8_t *art_levels(const uint8_t *px)
{
    size_t total = 0;
    for (int s = ART_S; s >= 1; s /= 2)
        total += (size_t)s * s * 4;
    uint8_t *c = malloc(total);
    if (!c)
        return NULL;
    memcpy(c, px, (size_t)ART_W * ART_H * 4);
    for (int y = ART_H; y < ART_S; y++)
        memcpy(c + (size_t)y * ART_S * 4, px + (size_t)(ART_H - 1) * ART_W * 4, (size_t)ART_S * 4);
    uint8_t *lv = c;
    for (int s = ART_S; s > 1; s /= 2) {
        art_mip(lv, s, lv + (size_t)s * s * 4);
        lv += (size_t)s * s * 4;
    }
    return c;
}

static int eng_run(char *const argv[], const char *out, const char *watch);

/* no picture from the game's own files (gibletto's ports with their arcade version alone, Ikaruga before its first
 * start; Voodoo Lights, whose textures it does not read): the title screen libretro-thumbnails has for it, or
 * this repository's own (art_thumb, 0.35.0), downloaded once into
 * settings/art/thumb and made into the picture as the others are. Only for a game whose data is there. The
 * download (fetch) comes after every game's own picture, so a slow network holds up none of them, and only with
 * Check for updates On (gl_off: then Pinedra Collection asks GitHub nothing); without the network, none (asked
 * again at the next start). Its own files win as soon as they give one (art_pick), but for a game whose title
 * screen goes first (art_thumb_first, 0.49.1): there the own files' picture shows until the title screen is
 * downloaded, and stays on a MiSTer without the network.
 * art_thumb_file: the downloaded file is there (1), fetched where it is not (FETCH) */
static int art_thumb_file(int g, const char *cache, int fetch)
{
    const char *url = art_thumb(GAMES[g].id);
    if (!url || gs[g].data < 0)
        return 0;
    char dir[1200], file[1300], tmp[1400];
    snprintf(dir, sizeof dir, "%s/thumb", cache);
    snprintf(file, sizeof file, "%s/%s.png", dir, GAMES[g].id);
    if (access(file, F_OK) != 0) {
        if (!fetch || atomic_load(&gl_off))
            return 0;
        const char *pem = install_cacert();
        if (!pem)
            return 0;
        mkdir(cache, 0755);
        mkdir(dir, 0755);
        snprintf(tmp, sizeof tmp, "%s.new", file);
        char *get[] = { "curl", "-fsSL", "--connect-timeout", "8", "--max-time", "30", "--cacert", (char *)pem,
                        "-o", tmp, (char *)url, NULL };
        int rc = eng_run(get, NULL, NULL);
        if (rc != 0 || rename(tmp, file) != 0) {
            unlink(tmp);
            printf("%s: no title picture downloaded (curl %d)\n", GAMES[g].dir, rc);
            fflush(stdout);
            return 0;
        }
        printf("%s: its title picture downloaded\n", GAMES[g].dir);
        fflush(stdout);
    }
    return 1;
}

static int art_thumb_get(int g, const char *cache, uint8_t *px, int fetch)
{
    char dir[1200], id[64];
    if (!art_thumb_file(g, cache, fetch))
        return 0;
    snprintf(dir, sizeof dir, "%s/thumb", cache);
    snprintf(id, sizeof id, "%s@thumb", GAMES[g].id);
    return art_get(cache, dir, id, px);
}

/* a game's picture into PX from what is on the card: 1 its own files' (art_get2), 0 its title picture's (the file
 * downloaded before), -1 none. Its own first, the title picture first for a game of art_thumb_first */
static int art_pick(int g, const char *cache, const char *dir, const char *pkg, uint8_t *px)
{
    int first = art_thumb_first(GAMES[g].id);
    if (first && art_thumb_get(g, cache, px, 0))
        return 0;
    if (art_get2(cache, dir, pkg, GAMES[g].id, px))
        return 1;
    if (!first && art_thumb_get(g, cache, px, 0))
        return 0;
    return -1;
}

/* the kept picture a game's tile comes from: its own (art_get2's) or its title picture's (art_thumb_get's), in
 * art_pick's order; its hash (art_kept), 0 none. OWN: 1 its own alone, 0 its title picture's alone, -1 either */
static uint64_t art_source(int g, const char *cache, const char *dir, const char *pkg, int own)
{
    uint64_t h = 0;
    char tdir[1200], tid[64];
    int first = art_thumb_first(GAMES[g].id);
    for (int k = 0; k < 2; k++) {
        if ((k == 0) != first) {
            if (own != 0 && art_kept(cache, dir, pkg, GAMES[g].id, &h))
                return h;
        } else if (own != 1 && art_thumb(GAMES[g].id) && gs[g].data >= 0) {
            snprintf(tdir, sizeof tdir, "%s/thumb", cache);
            snprintf(tid, sizeof tid, "%s@thumb", GAMES[g].id);
            if (art_kept(cache, tdir, NULL, tid, &h))
                return h;
        }
    }
    return 0;
}

/* the grid's copy of PX, the large picture from the kept one of HASH, unless the one handed over early was that
 * one's (EARLY): read where kept, else made and kept, into ar_gnew */
/* each picture's source as the pictures' thread saw it last (art_source's number; 0: no picture), and the
 * PNGs made from them (meta_tiles, below the thread's tables) */
static uint64_t tile_src[NGAMES];
static void meta_tiles(const char *cache);

static void art_grid_new(int g, const char *cache, const uint8_t *px, uint64_t hash, uint64_t early)
{
    int w, h, sz = grid_wh(&w, &h);
    if (!sz || (hash && hash == early))
        return;
    uint8_t *q = malloc((size_t)w * h * 4);
    if (!q)
        return;
    if (!hash || !art_scaled_read(cache, GAMES[g].id, hash, q, w, h))
        art_scaled_make(cache, GAMES[g].id, hash, px, q, w, h);
    ar_gnew[g] = q, ar_gnsz[g] = sz;
}

static double secs(const struct timespec *a)
{
    struct timespec b;
    clock_gettime(CLOCK_MONOTONIC, &b);
    return (b.tv_sec - a->tv_sec) + (b.tv_nsec - a->tv_nsec) / 1e9;
}

static void *art_thread(void *arg)
{
    (void)arg;
    char cache[1100];
    snprintf(cache, sizeof cache, "%s/settings/art", root);
    /* the grid's size first, from the Games page's first frame (2 s at most: without it, each is made again then) */
    for (int i = 0; i < 200 && !atomic_load(&gt_size); i++)
        usleep(10000);
    for (;;) {
        int mine[NGAMES] = { 0 }, fetch[NGAMES] = { 0 }, nfetch = 0, nmine = 0, quick = 0, made = 0;
        uint64_t early[NGAMES] = { 0 };
        struct timespec t0, tp;
        double t_quick = 0, t_dec = 0, t_src = 0, t_lv = 0;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        /* the grid's copies first, kept beside their pictures: the Games page's pictures at once */
        for (int g = 0; g < NGAMES; g++) {
            int exp = AR_PENDING, w, h, sz;
            if (!atomic_compare_exchange_strong(&ar_state[g], &exp, AR_WORKING))
                continue;
            mine[g] = 1, nmine++;
            if (!(sz = grid_wh(&w, &h)))
                continue;
            char dir[1100], pkg[1100];
            game_dir(g, dir, sizeof dir);
            snprintf(pkg, sizeof pkg, "%s/%s", root, GAMES[g].dir);
            uint64_t hash = art_source(g, cache, dir, pkg, -1);
            uint8_t *q = hash ? malloc((size_t)w * h * 4) : NULL;
            if (q && art_scaled_read(cache, GAMES[g].id, hash, q, w, h)) {
                ar_gpx[g] = q, ar_gsz[g] = sz, early[g] = hash, quick++;
                atomic_store(&ar_gready[g], 1);
            } else
                free(q);
        }
        t_quick = secs(&t0);
        /* then the large ones (and a grid copy where none was kept, or of another picture) */
        for (int g = 0; g < NGAMES; g++) {
            if (!mine[g])
                continue;
            char dir[1100], pkg[1100];
            game_dir(g, dir, sizeof dir);
            snprintf(pkg, sizeof pkg, "%s/%s", root, GAMES[g].dir);
            uint8_t *px = malloc((size_t)ART_W * ART_H * 4), *lv = NULL;
            clock_gettime(CLOCK_MONOTONIC, &tp);
            int own = px ? art_pick(g, cache, dir, pkg, px) : -1;
            /* a title picture to download: for a game without a picture, and for one whose title picture goes
             * first while its own files' is what it has and the file is not there yet (a file there that gives
             * no picture is not asked for again) */
            if (px && own != 0 && art_thumb(GAMES[g].id) &&
                (own < 0 || (art_thumb_first(GAMES[g].id) && !art_thumb_file(g, cache, 0))))
                nfetch += fetch[g] = 1;
            if (px && own < 0) {
                free(px);
                px = NULL;
            }
            t_dec += secs(&tp);
            if (px) {
                clock_gettime(CLOCK_MONOTONIC, &tp);
                uint64_t src = art_source(g, cache, dir, pkg, own);
                art_grid_new(g, cache, px, src, early[g]);
                tile_src[g] = src;
                t_src += secs(&tp);
                clock_gettime(CLOCK_MONOTONIC, &tp);
                lv = art_levels(px);
                t_lv += secs(&tp);
                free(px);
                made += lv != NULL;
            }
            ar_px[g] = lv;
            atomic_store(&ar_state[g], lv ? AR_READY : AR_NONE);
        }
        if (nmine) {
            printf("pictures: %d of %d in %.2f s (the grid's copies %d kept, %.2f s; then reading %.2f s, checking %.2f s, "
                   "levels %.2f s)\n", made, nmine, secs(&t0), quick, t_quick, t_dec, t_src, t_lv);
            fflush(stdout);
        }
        /* then the title pictures to download (art_thumb_get), each taken as the loop above takes one: the
         * drawing thread resets only a game whose picture is ready or none */
        for (int g = 0; g < NGAMES && nfetch; g++) {
            int exp = AR_NONE;
            if (!fetch[g])
                continue;
            /* its own files' picture is shown and its title picture goes first: the file alone (it was not there
             * above), then the picture is made again from it, as after a change of the game's files */
            if (art_thumb_first(GAMES[g].id) && atomic_load(&ar_state[g]) == AR_READY) {
                if (art_thumb_file(g, cache, 1))
                    atomic_store(&ar_redo[g], 1);
                continue;
            }
            if (!atomic_compare_exchange_strong(&ar_state[g], &exp, AR_WORKING))
                continue;
            uint8_t *px = malloc((size_t)ART_W * ART_H * 4), *lv = NULL;
            if (px && art_thumb_get(g, cache, px, 1)) {
                char dir[1100], pkg[1100];
                game_dir(g, dir, sizeof dir);
                snprintf(pkg, sizeof pkg, "%s/%s", root, GAMES[g].dir);
                uint64_t src = art_source(g, cache, dir, pkg, 0);
                art_grid_new(g, cache, px, src, 0);
                tile_src[g] = src;
                lv = art_levels(px);
            }
            free(px);
            ar_px[g] = lv;
            atomic_store(&ar_state[g], lv ? AR_READY : AR_NONE);
        }
        /* the pictures as PNGs for other programs, after the page has its own (meta_tiles) */
        meta_tiles(cache);
        /* one marked again meanwhile: another round, unless a new thread took it */
        atomic_store(&ar_running, 0);
        int more = 0, exp = 0;
        for (int g = 0; g < NGAMES; g++)
            more |= atomic_load(&ar_state[g]) == AR_PENDING;
        if (!more || !atomic_compare_exchange_strong(&ar_running, &exp, 1))
            return NULL;
    }
}

static void art_kick(void)
{
    int exp = 0;
    if (!atomic_compare_exchange_strong(&ar_running, &exp, 1))
        return;
    pthread_t th;
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, art_thread, NULL) != 0)
        atomic_store(&ar_running, 0);
    pthread_attr_destroy(&at);
}

/* the game's picture made again: its files changed */
static void art_redo(int g)
{
    if (g >= 0 && g < NGAMES)
        atomic_store(&ar_redo[g], 1);
}

/* a grid copy (W x H in PX) as its texture: the next powers of two, its last column and row repeated beyond it (the
 * lift's slight enlargement takes no black at the edges); one before it replaced */
static void art_grid_upload(int g, const uint8_t *px, int sz)
{
    int w = sz & 0xFFFF, h = sz >> 16, tw = 1, th = 1;
    while (tw < w)
        tw *= 2;
    while (th < h)
        th *= 2;
    uint8_t *b = malloc((size_t)tw * th * 4);
    if (!b)
        return;
    for (int y = 0; y < th; y++) {
        uint8_t *row = b + (size_t)y * tw * 4;
        memcpy(row, px + (size_t)(y < h ? y : h - 1) * w * 4, (size_t)w * 4);
        for (int x = w; x < tw; x++)
            memcpy(row + (size_t)x * 4, row + (size_t)(w - 1) * 4, 4);
    }
    vb_texture(0);                      /* ui's binding is its own again after this */
    if (ar_gtex[g]) {
        vb_flush();
        glDeleteTextures(1, &ar_gtex[g]);
    } else if (!ar_tex[g])
        ar_t[g] = now;
    glGenTextures(1, &ar_gtex[g]);
    glBindTexture(GL_TEXTURE_2D, ar_gtex[g]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, b);
    glBindTexture(GL_TEXTURE_2D, 0);
    ar_gw[g] = w, ar_gh[g] = h, ar_gu[g] = (float)w / tw, ar_gv[g] = (float)h / th;
    free(b);
}

/* the large picture's levels as its texture (and a grid copy made with it) */
static void art_upload(int g)
{
    vb_texture(0);
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    const uint8_t *lv = ar_px[g];
    for (int l = 0, s = ART_S; s >= 1; l++, s /= 2) {
        glTexImage2D(GL_TEXTURE_2D, l, GL_RGBA, s, s, 0, GL_RGBA, GL_UNSIGNED_BYTE, lv);
        lv += (size_t)s * s * 4;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    free(ar_px[g]);
    ar_px[g] = NULL;
    if (!ar_gtex[g])
        ar_t[g] = now;
    ar_tex[g] = t;
    if (ar_gnew[g]) {
        art_grid_upload(g, ar_gnew[g], ar_gnsz[g]);
        free(ar_gnew[g]);
        ar_gnew[g] = NULL;
    }
}

/* each frame, in the drawing thread: the pictures to make again reset, the grid's copies there uploaded (a few),
 * one new large one */
static void art_frame(void)
{
    static int sz_was;
    int kick = 0, sz = atomic_load(&gt_size), early = 0;
    if (sz != sz_was) {
        sz_was = sz;
        memset(ar_gtry, 0, sizeof ar_gtry);
    }
    for (int g = 0; g < NGAMES; g++) {
        int st = atomic_load(&ar_state[g]);
        if (atomic_load(&ar_gready[g]) == 1 && early < 8) {
            art_grid_upload(g, ar_gpx[g], ar_gsz[g]);
            free(ar_gpx[g]);
            ar_gpx[g] = NULL;
            atomic_store(&ar_gready[g], 2);
            early++;
        }
        /* a picture whose grid copy is of another size (or none, made before the size was known): made again from
         * the kept one (a few tries: a copy that cannot be made is drawn from the large one) */
        if (sz && st == AR_READY && ar_tex[g] && !ar_px[g] && (ar_gw[g] | ar_gh[g] << 16) != sz && ar_gtry[g] < 3 &&
            !atomic_load(&ar_redo[g])) {
            ar_gtry[g]++;
            atomic_store(&ar_redo[g], 1);
        }
        if (atomic_load(&ar_redo[g]) && (st == AR_READY || st == AR_NONE)) {
            atomic_store(&ar_redo[g], 0);
            free(ar_px[g]);
            free(ar_gnew[g]);
            if (atomic_load(&ar_gready[g]) == 1)
                free(ar_gpx[g]);
            ar_px[g] = ar_gnew[g] = ar_gpx[g] = NULL;
            atomic_store(&ar_gready[g], 0);
            if (ar_gtex[g]) {
                vb_flush();
                glDeleteTextures(1, &ar_gtex[g]);
                ar_gtex[g] = 0, ar_gw[g] = ar_gh[g] = 0;
            }
            if (ar_tex[g]) {
                vb_flush();
                glDeleteTextures(1, &ar_tex[g]);
                ar_tex[g] = 0;
            }
            atomic_store(&ar_state[g], AR_PENDING);
            kick = 1;
        }
    }
    if (kick)
        art_kick();
    for (int g = 0; g < NGAMES; g++)
        if (atomic_load(&ar_state[g]) == AR_READY && ar_px[g] && !ar_tex[g]) {
            art_upload(g);
            break;
        }
}

/* "Install game files" (install.c) */
static int can_inst[NGAMES];        /* rules, the engine there, the full game not (nothing or a demo), or
                                     * the full game without its music, or without its add-ons (0.19.0) */
static int found_inst[NGAMES];      /* the install folder holds the game's files */
static int vr2_stray[NGAMES];       /* ... of a game whose versions are all there (install_state) */
static int addon_inst[NGAMES];      /* the full game there, and add-ons for it in the install folder that
                                     * are not in its addons/ yet (Doom's, Doom II's: install_addons) */
static int dlg_addons;              /* the dialog installs such add-ons */
static int dlg = -1;                /* the install dialog's game, -1 closed */
static int dlg_demo;                /* the dialog downloads the game's demo (install_demo) */
static int dlg_ps1_launch, dlg_ps1_choice; /* optional media offered before launching Tomb Raider */
static int dlg_row;                 /* the install window's found view with a Language row: 1 on that row
                                     * (where the window opens), 0 on the button under it */
static int dlg_rescan;              /* a language was taken from the row's menu: the plan anew once the
                                     * menu has folded back */
static int dlg_wait;                /* frames before the scan: the dialog says it looks first (a new
                                     * setup file is innoextract's to read, and the scan blocks) */
static inst_plan plan;
static float t_dlg, t_done = -1, gauge;
static int dlg_eng;                     /* the install window opened for a game's program alone (eng_start) */

/* --error NAME STATUS LOG: the daemon's screen after a game ended on its own core with a status
 * other than 0 (a crash, or a start that failed): which game, how it ended, the log's last lines,
 * Back to the menu and Save a bug report */
#define NERR 14
static int err_mode, err_status, err_btn;
static char err_name[64], err_lines[NERR][160];
static int nerr;

static void err_load(const char *log)
{
    FILE *f = fopen(log, "r");
    if (!f)
        return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        for (char *c = line; *c; c++)
            if (*c == '\t')
                *c = ' ';
        if (!line[0])
            continue;
        if (nerr == NERR) {
            memmove(err_lines, err_lines + 1, sizeof err_lines[0] * (NERR - 1));
            nerr--;
        }
        snprintf(err_lines[nerr++], sizeof err_lines[0], "%.159s", line);   /* longer ones cut */
    }
    fclose(f);
}

/* the shell's status: 128 + the signal for a program a signal ended */
static const char *err_how(char *buf, size_t n)
{
    int s = err_status;
    if (s > 128) {
        int sig = s - 128;
        const char *what = sig == SIGSEGV ? "Segmentation fault" : sig == SIGBUS ? "Bus error"
                         : sig == SIGILL ? "Illegal instruction" : sig == SIGFPE ? "Floating-point "
                             "exception"
                         : sig == SIGABRT ? "Aborted" : sig == SIGKILL ? "Killed" : NULL;
        if (what)
            snprintf(buf, n, "It quit: %s (signal %d).", what, sig);
        else
            snprintf(buf, n, "It quit with signal %d.", sig);
    } else {
        snprintf(buf, n, "It quit with exit code %d.", s);
    }
    return buf;
}

/* "Save a bug report" (the error screen, the System page): bugreport.sh in a thread of its own, a
 * few seconds; it prints the file it wrote */
static _Atomic int rep_state;       /* 0 none, 1 saving, 2 saved, 3 failed */
static _Atomic int rep_done;        /* reports finished, for the toast */
static char rep_path[256];

static void *rep_thread(void *arg)
{
    (void)arg;
    char cmd[1100], line[256] = "";
    snprintf(cmd, sizeof cmd, "'%s/bugreport.sh' 2> /dev/null", root);
    FILE *p = popen(cmd, "r");
    int ok = 0;
    if (p) {
        if (!fgets(line, sizeof line, p))
            line[0] = 0;
        ok = pclose(p) == 0;
    }
    line[strcspn(line, "\r\n")] = 0;
    snprintf(rep_path, sizeof rep_path, "%s", line);
    atomic_store(&rep_state, ok && line[0] ? 2 : 3);
    atomic_fetch_add(&rep_done, 1);
    return NULL;
}

static void report_start(void)
{
    if (atomic_exchange(&rep_state, 1) == 1)
        return;
    pthread_t th;
    if (pthread_create(&th, NULL, rep_thread, NULL) == 0) {
        pthread_detach(th);
    } else {
        atomic_store(&rep_state, 3);
        atomic_fetch_add(&rep_done, 1);
    }
}

/* gibletto's ports: a version's data not there yet (the install row offers it) */
static int main_more(int g)
{
    if (!main_game(g))
        return 0;
    const char *labels[4], *paths[4];
    int n = main_list(GAMES[g].id, labels, paths);
    return gmask[g] != (1u << n) - 1;
}
/* ... and what each of the versions that are not there needs (0.45.1), for the install window: with one version
 * installed and nothing of another in the install folder it said that all files were in place. A version by its
 * <file path> (MAIN_VERS): how the window calls it, and its files as a player has them. NULL: none or all are
 * there, or a game without such lines */
static const struct { const char *id, *path, *name, *need; } MAIN_NEED[] = {
    { "mvc2", "arcade", "arcade", "MAME's mvsc2.zip, the arcade's ROM set" },
    { "mvc2", "dc", "Dreamcast", "the image of your own USA Dreamcast disc, as a .chd, a .gdi with its tracks, a .cue "
      "with its .bins or an .iso, with Marvel in its name" },
    { "cvs2", "arcade", "arcade", "MAME's gdl-0007a.chd with cvs2gd.zip, the arcade's Japanese GD-ROM" },
    { "cvs2", "arcade-0008", "USA arcade", "MAME's gdl-0008.chd with cvs2gd.zip, the arcade's US GD-ROM" },
    { "cvs2", "dc", "Dreamcast", "the image of your own Japanese Dreamcast disc, as a .chd, a .gdi with its tracks, a "
      ".cue with its .bins or an .iso, with Capcom vs. SNK in its name" },
};
static const char *main_other(int g)
{
    static char t[1100];
    if (!main_more(g) || !gmask[g])
        return NULL;
    const char *labels[4], *paths[4], *have[4];
    int n = main_list(GAMES[g].id, labels, paths), nh = 0, nm = 0;
    char miss[900] = "";
    for (int k = 0; k < n; k++)
        for (size_t i = 0; i < sizeof MAIN_NEED / sizeof MAIN_NEED[0]; i++) {
            if (strcmp(MAIN_NEED[i].id, GAMES[g].id) || strcmp(MAIN_NEED[i].path, paths[k]))
                continue;
            if (gmask[g] & (1u << k))
                have[nh++] = MAIN_NEED[i].name;
            else {
                snprintf(miss + strlen(miss), sizeof miss - strlen(miss), " The %s version needs %s.", MAIN_NEED[i].name,
                         MAIN_NEED[i].need);
                nm++;
            }
        }
    if (!nh || !nm)
        return NULL;
    if (nh == 1)
        snprintf(t, sizeof t, "The %s version is installed.", have[0]);
    else
        snprintf(t, sizeof t, "The %s and %s versions are installed.", have[0], have[1]);
    snprintf(t + strlen(t), sizeof t - strlen(t), "%s Put the files into the install folder, then check again.", miss);
    return t;
}

static int partial(int g)
{
    const char *k = gs[g].data >= 0 ? GAMES[g].kind[gs[g].data] : NULL;
    return k && (!strcmp(k, "Demo") || !strcmp(k, "Shareware episode"));
}

/* the full game there, its music not: the install row is the music's */
static int music_missing(int g) { return GAMES[g].music && gs[g].data == 0 && !gs[g].music; }

static int ps1_media_in_plan(const inst_plan *p)
{
    if (!p->complete)
        return 0;
    if (*p->ps1_image)
        return 1;
    for (int i = 0; i < p->nfiles; i++)
        if (p->files[i].inst < 0 && strcasestr(p->files[i].src, "/openlara-ps1/"))
            return 1;
    return 0;
}

static int launch_has_ps1(int g)
{
    if (!ready(g) || strcmp(GAMES[g].id, "openlara"))
        return 0;
    inst_plan p;
    install_scan(root, GAMES[g].id, GAMES[g].dir, &p);
    int found = ps1_media_in_plan(&p);
    install_free(&p);
    return found;
}

static void install_state(void)
{
    for (int g = 0; g < NGAMES; g++) {
        /* a game whose data a download brings and nothing else (Cave Story, GLExcess: 0.25.0): Get the game
         * alone, no install folder */
        can_inst[g] = (install_known(GAMES[g].id) || install_demo(GAMES[g].id, NULL) || ext_game(g)) && engine_ok(g) &&
                      (gs[g].data < 0 || partial(g) || music_missing(g) || main_more(g) || vr2_more(g));
        found_inst[g] = 0;
        addon_inst[g] = 0;
        if (can_inst[g] && install_known(GAMES[g].id)) {
            inst_plan p;
            install_scan(root, GAMES[g].id, GAMES[g].dir, &p);
            found_inst[g] = p.complete && (p.nfiles > 0 || *p.ps1_image);
            install_free(&p);
        } else if (gs[g].data == 0 && engine_ok(g) && install_addons(GAMES[g].id)) {
            /* the full game installed before its add-ons were taken (before 0.19.0): GOG's setup file
             * copied in again, or the rest of a game's folder copied in for its install. Its plan then
             * holds files for addons/ alone */
            inst_plan p;
            install_scan(root, GAMES[g].id, GAMES[g].dir, &p);
            int n = 0;
            for (int i = 0; i < p.nfiles; i++)
                n += strstr(p.files[i].dst, "/addons/") != NULL;
            addon_inst[g] = p.complete && n > 0 && n == p.nfiles;
            can_inst[g] = found_inst[g] = addon_inst[g];
            install_free(&p);
        }
        /* A game on the SPEC VR2 core with every version there, and files of it in the install folder still
         * (0.46.3): a disc image's tracks that an install before left behind, with the sheet taken alone.
         * The install row offers them, and Launch takes them first (play_now) */
        vr2_stray[g] = 0;
        if (!can_inst[g] && vr2_two(g) >= 0 && gs[g].data >= 0 && engine_ok(g) && install_known(GAMES[g].id)) {
            inst_plan p;
            install_scan(root, GAMES[g].id, GAMES[g].dir, &p);
            vr2_stray[g] = p.nfiles > 0;
            can_inst[g] = found_inst[g] = vr2_stray[g];
            install_free(&p);
        }
    }
}

/* the dialog's plan: the game's files, what its setup files hold for the other entries, and the
 * files of its family (the game and its mission packs) that make an entry whole, from anywhere in
 * the install folder, when the chosen entry can be installed: a pack's install brings its game
 * along, the game's its packs (until 0.1.2 folders installed the chosen entry alone, and a pack
 * chosen first stayed without its game) */
static void dlg_scan(void)
{
    install_free(&plan);
    install_scan(root, GAMES[dlg].id, GAMES[dlg].dir, &plan);
    int whole = plan.complete && (plan.nfiles || *plan.ps1_image);
    for (int h = 0; h < NGAMES; h++)
        if (h != dlg && install_known(GAMES[h].id))
            install_add(root, GAMES[h].id, GAMES[h].dir, GAMES[h].name, &plan, whole && family(h) == family(dlg));
}

/* the install window's text of how to get a game's files, where it is longer than the room above its button
 * (0.24.1; at 640 x 480 it did not fit): up and down, as the descriptions (DESC_STEP); how far it can go,
 * measured as it is drawn (install_dialog; 0 in its other views) */
static float dlg_scroll, sm_dlg, dlg_most;

/* the plan's setup files are 7-Zip archives alone (a Dreamcast disc's image comes so): the texts say
 * "the archive", not "the setup file" (0.24.2) */
static int plan_7z(void)
{
    for (int i = 0; i < plan.ninst; i++) {
        size_t l = strlen(plan.inst[i]);
        if (l < 3 || strcasecmp(plan.inst[i] + l - 3, ".7z"))
            return 0;
    }
    return plan.ninst > 0;
}

/* a setup file's language by its name (innoextract's code where the list has none): the install
 * window's Language row, shown when a setup file holds the game's files once per language (0.41.0).
 * The row is a setting's row: A opens its menu (pk_open_lang), as on the pages */
static const char *lang_name(const char *code)
{
    static const struct { const char *code, *name; } L[] = {
        { "en", "English" }, { "de", "German" }, { "fr", "French" }, { "es", "Spanish" }, { "it", "Italian" },
        { "pl", "Polish" }, { "pt", "Portuguese" }, { "ru", "Russian" }, { "ja", "Japanese" }, { "zh", "Chinese" },
        { "ko", "Korean" }, { "nl", "Dutch" }, { "cs", "Czech" }, { "hu", "Hungarian" }, { "sv", "Swedish" },
        { "tr", "Turkish" },
    };
    for (size_t i = 0; i < sizeof L / sizeof L[0]; i++)
        if (!strncasecmp(code, L[i].code, 2) && (code[2] == '-' || !code[2]))
            return L[i].name;
    return code;
}

/* the scan after two frames that say it looks (main's loop) */
static void dlg_look(void)
{
    install_free(&plan);
    dlg_scroll = sm_dlg = 0;
    dlg_wait = 2;
    t_done = -1, gauge = 0;
}

static void dlg_open(int g)
{
    if (bgu_refuse(g))
        return;
    dlg = g;
    dlg_demo = dlg_eng = 0;
    install_language(NULL);             /* English, until the window's Language row chooses another */
    dlg_row = 1, dlg_rescan = 0;        /* where there is a Language row, it has the focus first */
    dlg_ps1_launch = 0;
    dlg_addons = addon_inst[g];
    t_dlg = now;
    atomic_store(&iprog.state, 0);
    dlg_look();
}

/* the demo's dialog: what it is and where it comes from, then its download */
static int demo_shipped(int g);
static void dlg_open_demo(int g)
{
    if (bgu_refuse(g))
        return;
    if (demo_shipped(g) || ext_game(g)) {
        eng_start(g, ENG_NONE);             /* the demo comes with the game's program; an author's port with
                                             * his setup (ext_setup) */
        return;
    }
    dlg = g;
    dlg_demo = 1;
    dlg_addons = dlg_eng = 0;
    t_dlg = now, t_done = -1, gauge = 0;
    atomic_store(&iprog.state, 0);
    install_free(&plan);
}

static void dlg_close(void)
{
    dlg = -1;
    install_language(NULL);
    dlg_row = dlg_rescan = 0;
    dlg_demo = 0;
    dlg_ps1_launch = 0;
    dlg_addons = 0;
    dlg_eng = 0;
    dlg_wait = 0;
    install_free(&plan);
}

/* after each frame shown: the dialog's scan once two frames have said it looks */
static void frame_done(void)
{
    if (dlg_wait && --dlg_wait == 0 && dlg >= 0)
        dlg_scan();
}

/* a game without data whose demo Config can download: Get the demo, the full game's row beside */
/* a demo that comes with the game's program, in its folder (Quake II's q2demo/, id's licence allows
 * free copies): Get the demo installs the program */
static int demo_shipped(int g)
{
    return !gs[g].installed && gs[g].avail && !strcmp(GAMES[g].id, "q2");
}

/* the download is the full game (freeware, install.c's DEMOS: Cave Story), not a demo: Get the game */
static int dl_full(int g) { return install_demo_full(GAMES[g].id) || ext_game(g); }

static int demo_offer(int g)
{
    return engine_ok(g) && gs[g].data < 0 && (install_demo(GAMES[g].id, NULL) != NULL || demo_shipped(g) || ext_game(g));
}


/* ---- a game's engine installed with its game (pinedra_engine.py) ---------------------------------
 * A game of the release whose engine is not there yet gets it first when the player installs its
 * files, gets its demo or launches it: the helper takes the game folder's files from the package an
 * offline install kept, else from update_all's database, checks and places them; Config shows its
 * progress, then goes on with what was asked. update_all's filter (the drop-in's) names the folders
 * of the games whose files are there (filter_sync, at each start and after an install). */
static int eng_g = -1, eng_next;
static _Atomic int eng_state;           /* 0 idle, 1 running, 2 done, 3 failed */
static _Atomic long long eng_done, eng_total;
static _Atomic int eng_file, eng_files;
static char eng_err[200];
/* the one version a Launch has the engine make the files of (play_now, 0.46.2): the engine's "prepare DIR WHAT".
 * eng_arg is this run's, taken from eng_arg_next at its start: empty for an install and for the step after one */
static char eng_arg[16], eng_arg_next[16];
static int eng_prep;                    /* this run makes a game's files alone: nothing is installed (eng_start) */
static float t_eng;

/* gibletto's ports: what the engine step is at (install_dialog): 0 the Pinedra package's files, 1 his release
 * downloaded from his GitHub, 2 his setup */
static int eng_ini;                      /* the player said yes to MiSTer.ini's section (ini_dialog) */
static _Atomic int eng_phase;
static char eng_from[160];              /* where it downloads from, for the dialog */
static _Atomic int eng_read;            /* the kept package read this far, in 1/1000 (the engine's "read" lines) */

/* a child's run (argv), its output to OUT (NULL: none); while it runs, the size of the file WATCH into
 * eng_done; its exit status, -1 when it did not start */
static int eng_run(char *const argv[], const char *out, const char *watch)
{
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 1, out ? out : "/dev/null", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    pid_t pid;
    int r = posix_spawnp(&pid, argv[0], &fa, NULL, argv, environ);
    posix_spawn_file_actions_destroy(&fa);
    if (r != 0)
        return -1;
    int st;
    while (waitpid(pid, &st, WNOHANG) == 0) {
        struct stat sb;
        if (watch && stat(watch, &sb) == 0)
            atomic_store(&eng_done, (long long)sb.st_size);
        usleep(100000);
    }
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* gibletto's ports: his release's MiSTer package downloaded from his GitHub (the address, its SHA-256 and
 * size in the package's DIR/source.txt: ports/mvc2/fetch.sh), checked, and installed by its own
 * setup (DIR_setup.sh out of it, MVC2_FAT for test trees): his main, his game in games/DIR, his menu
 * entries, MiSTer.ini's section (the player said yes: ini_dialog). Into /tmp (the MiSTer's memory),
 * removed after. 1 when it ended well, else why in eng_err */
static int main_setup(int g)
{
    char src[1100], url[600] = "", sha[80] = "", tmp[300], pkg[700], setup[800], up[16];
    long long size = 0;
    const char *d = GAMES[g].dir;
    snprintf(src, sizeof src, "%s/%s/source.txt", root, d);
    FILE *f = fopen(src, "r");
    if (!f || fscanf(f, "%599s %79s %lld", url, sha, &size) != 3 || strncmp(url, "https://", 8) || strlen(sha) != 64) {
        if (f)
            fclose(f);
        snprintf(eng_err, sizeof eng_err, "no download address in %s", src);
        return 0;
    }
    fclose(f);
    /* his latest release on GitHub when it is newer than the one Pinedra carries (gl_thread): its own
     * address, and the SHA-256 GitHub names for it to check the download */
    const gl_rel *r = gl_of(g);
    if (r && ver_cmp(r->a.tag, gs[g].pver) > 0) {
        snprintf(url, sizeof url, "%s", r->a.url);
        snprintf(sha, sizeof sha, "%s", r->a.sha);
        size = r->a.size;
    }
    /* the dialog names the repository: github.com/OWNER/REPO */
    const char *gh = strstr(url, "github.com/"), *rel = gh ? strstr(gh, "/releases/") : NULL;
    snprintf(eng_from, sizeof eng_from, "%.*s", rel ? (int)(rel - gh) : 60, gh ? gh : url);
    if (!gh && !strncmp(url, "https://archive.org/download/", 29))    /* hust's: archive.org/details/ITEM */
        snprintf(eng_from, sizeof eng_from, "archive.org/details/%.*s", (int)strcspn(url + 29, "/"), url + 29);
    snprintf(tmp, sizeof tmp, "/tmp/pinedra-%s", d);
    char *rm[] = { "rm", "-rf", tmp, NULL };
    eng_run(rm, NULL, NULL);
    mkdir(tmp, 0755);
    snprintf(pkg, sizeof pkg, "%s/%s", tmp, strrchr(url, '/') + 1);
    atomic_store(&eng_total, size), atomic_store(&eng_done, 0), atomic_store(&eng_phase, 1);
    const char *pem = install_cacert();
    char *get[12];
    int a = 0;
    get[a++] = "curl", get[a++] = "-fsSL", get[a++] = "--retry", get[a++] = "2";
    if (pem)
        get[a++] = "--cacert", get[a++] = (char *)pem;
    else
        get[a++] = "-k";                /* (no certificates on the MiSTer: the SHA-256 checks it) */
    get[a++] = "-o", get[a++] = pkg, get[a++] = url, get[a] = NULL;
    int ok = eng_run(get, NULL, pkg) == 0;
    if (!ok)
        snprintf(eng_err, sizeof eng_err, "Couldn't download it from %s (is the MiSTer online?)", eng_from);
    char sumf[800], sum[80] = "";
    snprintf(sumf, sizeof sumf, "%s/sum.txt", tmp);
    char *sh[] = { "sha256sum", pkg, NULL };
    if (ok && eng_run(sh, sumf, NULL) == 0 && (f = fopen(sumf, "r")) != NULL) {
        if (!fgets(sum, sizeof sum, f))
            sum[0] = 0;
        fclose(f);
    }
    if (ok && strncmp(sum, sha, 64)) {
        snprintf(eng_err, sizeof eng_err, "The file from %s isn't the expected release (checksum mismatch)", eng_from);
        ok = 0;
    }
    atomic_store(&eng_done, size);
    /* his setup, out of his package */
    char member[100];
    snprintf(member, sizeof member, "./Scripts/%s_setup.sh", d);
    char *tx[] = { "tar", "-xzf", pkg, "-C", tmp, member, NULL };
    if (ok && eng_run(tx, NULL, NULL) != 0) {
        snprintf(eng_err, sizeof eng_err, "Its package has no %s", member + 2);
        ok = 0;
    }
    if (ok) {
        atomic_store(&eng_phase, 2);
        for (int i = 0; d[i] && i < 15; i++)
            up[i] = (char)toupper((unsigned char)d[i]), up[i + 1] = 0;
        snprintf(setup, sizeof setup, "%s/Scripts/%s_setup.sh", tmp, d);
        char cmd[2600], line[400];
        snprintf(cmd, sizeof cmd, "%s_FAT='%s' bash '%s' '%s' 2>&1", up, fat_base(), setup, pkg);
        FILE *p = popen(cmd, "r");
        while (p && fgets(line, sizeof line, p)) {
            line[strcspn(line, "\r\n")] = 0;
            printf("%s setup: %s\n", d, line);
            if (!strncmp(line, "ERROR: ", 7))
                snprintf(eng_err, sizeof eng_err, "%.190s", line + 7);
        }
        int st = p ? pclose(p) : -1;
        if (st != 0 && !eng_err[0])
            snprintf(eng_err, sizeof eng_err, "its setup ended with %d (games/%s/logs/install.log)", st, d);
        ok = st == 0;
    }
    eng_run(rm, NULL, NULL);
    return ok;
}

/* why curl did not bring GitHub's answer, by its exit status, for the log */
static const char *curl_why(int rc)
{
    switch (rc) {
    case 6: return "the address not found: no network yet";
    case 7: return "no connection";
    case 22: return "GitHub refused (it answers an address 60 times an hour)";
    case 28: return "no answer in time";
    case 35: return "the secure connection failed";
    case 60: return "GitHub's certificate not accepted: the MiSTer's clock not set yet, or an old certificate list";
    case -1: return "curl did not start";
    default: return "curl failed";
    }
}

/* gibletto's ports: his latest release, asked of GitHub's API in the background (a call a game; GitHub
 * answers an address 60 such calls an hour without a login). His repository is the one the package's
 * address names (source.txt), the file NAME-mister-TAG.tar.gz (ports/mvc2/fetch.sh's), its address in that
 * repository. Only with a certificate list (install_cacert: update_all's, else Pinedra's): the SHA-256 that
 * checks the download comes from this answer. Without an answer the page offers the version Pinedra carries.
 * Asked at the start, then (0.32.1) once a minute until GitHub answers, then every 15 minutes while
 * Collection runs (8 calls an hour for two ports): a MiSTer just switched on may have no network yet, or no
 * clock (no battery: its date comes from the network a while after the boot, and GitHub's certificate is
 * refused until then), and asked only once Collection showed no new release for the whole session. A
 * newer release than the one known goes in place for the page (gl_cur); the log says why a call failed
 * (curl_why), once a cause, and each release learnt */
#define GL_RETRY 60.0
#define GL_AGAIN 900.0

/* gibletto's port set up by his own setup while Pinedra's folder for it (DIR/source.txt, the address of his
 * repository, and VERSION) is not there (0.33.1): an offline install keeps a game's files in its package until
 * Pinedra Collection installs the game, which a port his setup installed never asks for, so GitHub was never
 * asked and Update never offered. The folder put in by pinedra_engine.py (from that package, else from
 * update_all's database), as an install through Collection does; 1 when it is there now, else why in WHY */
static int gl_folder(int g, char *why, size_t n)
{
    char cmd[1600], line[400];
    snprintf(cmd, sizeof cmd, "PND_FAT='%s' python3 '%s/pinedra_engine.py' install '%s' 2>&1", fat_base(), root,
             GAMES[g].dir);
    snprintf(why, n, "pinedra_engine.py did not start");
    FILE *f = popen(cmd, "r");
    int ok = 0;
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strcmp(line, "ok"))
            ok = 1;
        else if (!strncmp(line, "error ", 6))
            snprintf(why, n, "%.190s", line + 6);
    }
    int st = f ? pclose(f) : -1;
    return ok && st == 0;
}
static double gl_clock(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void *gl_thread(void *arg)
{
    (void)arg;
    double next[NGAMES];
    int last_rc[NGAMES];
    for (int g = 0; g < NGAMES; g++)
        next[g] = 0, last_rc[g] = 0;
    int said_off = 0;
    for (;;) {
        if (atomic_load(&gl_off)) {
            if (!said_off)
                printf("ports from GitHub: Check for updates is Off (Settings, General), GitHub not asked\n");
            fflush(stdout);
            said_off = 1;
            sleep(1);
            continue;
        }
        if (atomic_exchange(&gl_kick, 0) || said_off)
            for (int g = 0; g < NGAMES; g++)    /* On again: every game asked now (one without an address stays) */
                if (next[g] > 0)
                    next[g] = 0;
        said_off = 0;
        const char *pem = install_cacert();
        if (!pem) {
            printf("ports from GitHub: no certificate list (update_all's or Pinedra's), GitHub not asked\n");
            fflush(stdout);
            return NULL;
        }
        double t = gl_clock(), soon = t + GL_AGAIN;
        for (int g = 0; g < NGAMES; g++) {
            if (!main_game(g) || next[g] < 0)
                continue;
            if (next[g] > t) {
                soon = fmin(soon, next[g]);
                continue;
            }
            char src[1100], url[600] = "", repo[200], api[300], out[300], prefix[64], want[300];
            snprintf(src, sizeof src, "%s/%s/source.txt", root, GAMES[g].dir);
            if (access(src, F_OK) != 0 && gs[g].installed) {
                /* set up by his setup, Pinedra's folder for it not there: put in first (gl_folder); again in a
                 * minute when that failed (no network yet, no package kept) */
                char why[200];
                if (!gl_folder(g, why, sizeof why)) {
                    if (last_rc[g] != -3)
                        printf("%s: set up by its own setup, Pinedra's files for it are not there and could not be "
                               "installed (%s), tried again in a minute\n", GAMES[g].dir, why);
                    fflush(stdout);
                    last_rc[g] = -3;
                    for (int h = 0; h < NGAMES; h++)
                        if (main_game(h) && !strcmp(GAMES[h].dir, GAMES[g].dir))
                            next[h] = t + GL_RETRY, last_rc[h] = -3;
                    soon = fmin(soon, t + GL_RETRY);
                    continue;
                }
                printf("%s: set up by its own setup, Pinedra's files for it were not there: installed now\n", GAMES[g].dir);
                fflush(stdout);
                last_rc[g] = 0;
            }
            FILE *f = fopen(src, "r");
            int n = f ? fscanf(f, "%599s", url) : 0;
            if (f)
                fclose(f);
            const char *rel = n == 1 && !strncmp(url, "https://github.com/", 19) ? strstr(url + 19, "/releases/") : NULL;
            if (!rel || rel - url - 19 >= (long)sizeof repo) {
                /* no GitHub address (0.33.1: said so, it was silent). Pinedra's folder not there (the port not
                 * set up, an offline install): looked for again in a minute, as installing the game through
                 * Collection puts it in; an address that is not GitHub's: never asked */
                int later = !f;
                if (last_rc[g] != -4)
                    printf(later ? "%s: Pinedra's files for it are not there yet (%s), GitHub asked once they are\n"
                                 : "%s: no address of its GitHub repository in %s, GitHub not asked\n", GAMES[g].dir, src);
                fflush(stdout);
                for (int h = 0; h < NGAMES; h++)
                    if (main_game(h) && !strcmp(GAMES[h].dir, GAMES[g].dir))
                        next[h] = later ? t + GL_RETRY : -1, last_rc[h] = -4;
                if (later)
                    soon = fmin(soon, t + GL_RETRY);
                continue;
            }
            snprintf(repo, sizeof repo, "%.*s", (int)(rel - url - 19), url + 19);      /* OWNER/REPO */
            snprintf(api, sizeof api, "https://api.github.com/repos/%s/releases/latest", repo);
            snprintf(out, sizeof out, "/tmp/pinedra-latest-%s.json", GAMES[g].dir);
            char *get[] = { "curl", "-fsSL", "--connect-timeout", "8", "--max-time", "20", "--cacert", (char *)pem,
                            "-H", "Accept: application/vnd.github+json", "-o", out, api, NULL };
            int rc = eng_run(get, NULL, NULL);
            char *buf = NULL;
            if (rc == 0 && (f = fopen(out, "r")) != NULL) {
                buf = malloc(1 << 20);
                size_t len = buf ? fread(buf, 1, (1 << 20) - 1, f) : 0;
                if (buf)
                    buf[len] = 0;
                fclose(f);
            }
            unlink(out);
            gh_asset a;
            snprintf(prefix, sizeof prefix, "%s-mister-", GAMES[g].dir);
            snprintf(want, sizeof want, "https://github.com/%s/releases/download/", repo);
            double when = t + GL_AGAIN;
            if (buf && gh_latest(buf, prefix, ".tar.gz", &a) && !strncmp(a.url, want, strlen(want))) {
                const gl_rel *cur = gl_of(g);
                if (!cur || strcmp(cur->a.tag, a.tag)) {
                    gl_rel *r = malloc(sizeof *r);
                    if (r) {
                        r->a = a;
                        r->notes = gh_body(buf);
                        for (int h = 0; h < NGAMES; h++)
                            if (main_game(h) && !strcmp(GAMES[h].dir, GAMES[g].dir))
                                atomic_store(&gl_cur[h], r);
                        printf("%s: the latest release on GitHub is %s%s\n", GAMES[g].dir, a.tag,
                               cur ? " (new while Collection runs)" : last_rc[g] > 0 ? " (GitHub answered on a later try)" : "");
                    }
                }
                last_rc[g] = 0;
            } else if (rc == 0) {
                if (last_rc[g] != -2)
                    printf("%s: the latest release on GitHub has no MiSTer package\n", GAMES[g].dir);
                last_rc[g] = -2;
            } else {
                if (rc != last_rc[g])
                    printf("%s: no answer from GitHub on its latest release (curl %d: %s), asked again in a minute\n",
                           GAMES[g].dir, rc, curl_why(rc));
                last_rc[g] = rc;
                when = t + GL_RETRY;
            }
            fflush(stdout);
            free(buf);
            for (int h = 0; h < NGAMES; h++)    /* a game of the same folder: the same answer */
                if (main_game(h) && !strcmp(GAMES[h].dir, GAMES[g].dir))
                    next[h] = when, last_rc[h] = last_rc[g];
            soon = fmin(soon, when);
        }
        /* until the next question, a second at a time: Check for updates turned Off or On again meanwhile ends it */
        double d = soon - gl_clock();
        for (int i = 0; i < (d < 1 ? 1 : (int)(d + 0.5)) && !atomic_load(&gl_off) && !atomic_load(&gl_kick); i++)
            sleep(1);
    }
}

/* an author's port (ext_game): his release downloaded from his GitHub (DIR/source.txt: the address, its
 * SHA-256 and size, the setup's path inside the ZIP and the variable that names the card's top to it),
 * checked, unpacked and installed by his own setup into games/pinedra/DIR, then noted there
 * (.pinedra-version, the package's VERSION). Nothing done when that release is there already, or a
 * hand-made install without the note. Into /tmp (the MiSTer's memory), removed after. 1 when it ended
 * well, else why in eng_err */
static int ext_setup(int g)
{
    char src[1100], url[600] = "", sha[80] = "", setup[200] = "", var[40] = "", tmp[300], pkg[700], ver[32] = "",
         have[32] = "", note[800], prog[800];
    long long size = 0;
    const char *d = GAMES[g].dir;
    snprintf(src, sizeof src, "%s/%s/VERSION", root, d);
    first_line(src, ver, sizeof ver);
    char key[64], data[512];
    snprintf(data, sizeof data, "%s", gdata[g]);
    snprintf(key, sizeof key, "data.%s", d);
    if (data_gone(g) || storage_of(stores, nstores, data) < 0) {
        snprintf(eng_err, sizeof eng_err, "The game's drive isn't connected");
        return 0;
    }
    snprintf(note, sizeof note, "%s/.pinedra-version", data);
    first_line(note, have, sizeof have);
    snprintf(prog, sizeof prog, "%s/%s", data, GAMES[g].data[0]);
    if (access(prog, F_OK) == 0 && (!have[0] || (ver[0] && ver_cmp(have, ver) >= 0)))
        return 1;
    snprintf(src, sizeof src, "%s/%s/source.txt", root, d);
    FILE *f = fopen(src, "r");
    if (!f || fscanf(f, "%599s %79s %lld %199s %39s", url, sha, &size, setup, var) != 5 || strncmp(url, "https://", 8) ||
        strlen(sha) != 64 || strstr(setup, "..") || setup[0] == '/') {
        if (f)
            fclose(f);
        snprintf(eng_err, sizeof eng_err, "no download address in %s", src);
        return 0;
    }
    fclose(f);
    const char *gh = strstr(url, "github.com/"), *rel = gh ? strstr(gh, "/releases/") : NULL;
    snprintf(eng_from, sizeof eng_from, "%.*s", rel ? (int)(rel - gh) : 60, gh ? gh : url);
    snprintf(tmp, sizeof tmp, "/tmp/pinedra-%s", d);
    char *rm[] = { "rm", "-rf", tmp, NULL };
    eng_run(rm, NULL, NULL);
    mkdir(tmp, 0755);
    snprintf(pkg, sizeof pkg, "%s/%s", tmp, strrchr(url, '/') + 1);
    atomic_store(&eng_total, size), atomic_store(&eng_done, 0), atomic_store(&eng_phase, 1);
    const char *pem = install_cacert();
    char *get[12];
    int a = 0;
    get[a++] = "curl", get[a++] = "-fsSL", get[a++] = "--retry", get[a++] = "2";
    if (pem)
        get[a++] = "--cacert", get[a++] = (char *)pem;
    else
        get[a++] = "-k";                /* (no certificates on the MiSTer: the SHA-256 checks it) */
    get[a++] = "-o", get[a++] = pkg, get[a++] = url, get[a] = NULL;
    int ok = eng_run(get, NULL, pkg) == 0;
    if (!ok)
        snprintf(eng_err, sizeof eng_err, "Couldn't download it from %s (is the MiSTer online?)", eng_from);
    char sumf[800], sum[80] = "";
    snprintf(sumf, sizeof sumf, "%s/sum.txt", tmp);
    char *sh[] = { "sha256sum", pkg, NULL };
    if (ok && eng_run(sh, sumf, NULL) == 0 && (f = fopen(sumf, "r")) != NULL) {
        if (!fgets(sum, sizeof sum, f))
            sum[0] = 0;
        fclose(f);
    }
    if (ok && strncmp(sum, sha, 64)) {
        snprintf(eng_err, sizeof eng_err, "The file from %s isn't the expected release (checksum mismatch)", eng_from);
        ok = 0;
    }
    atomic_store(&eng_done, size);
    char *uz[] = { "unzip", "-q", "-o", pkg, "-d", tmp, NULL };
    if (ok && eng_run(uz, NULL, NULL) != 0) {
        snprintf(eng_err, sizeof eng_err, "Couldn't unpack the release from %s", eng_from);
        ok = 0;
    }
    if (ok) {
        unlink(pkg);                    /* (its room in memory for the setup's) */
        atomic_store(&eng_phase, 2);
        /* Pass paths as arguments, including spaces or quotes in drive names. */
        char card[1200], folder[600], script[520], log[350], line[400], last[200] = "";
        snprintf(card, sizeof card, "%s=%s", var, fat_base());
        snprintf(folder, sizeof folder, "SGD_DATA=%s", data);
        snprintf(script, sizeof script, "%s/%s", tmp, setup);
        snprintf(log, sizeof log, "%s/setup.log", tmp);
        char *args[] = { "env", card, folder, "sh", "-c", "exec sh \"$1\" 2>&1", "setup", script, NULL };
        int st = eng_run(args, log, NULL);
        FILE *p = fopen(log, "r");
        while (p && fgets(line, sizeof line, p)) {
            line[strcspn(line, "\r\n")] = 0;
            printf("%s setup: %s\n", d, line);
            if (line[0])
                snprintf(last, sizeof last, "%.190s", line);
        }
        if (p)
            fclose(p);
        if (st != 0)
            snprintf(eng_err, sizeof eng_err, "%s", last[0] ? last : "its setup ended with an error");
        ok = st == 0;
    }
    if (ok && (access(prog, F_OK) != 0 || !paths_put(key, data))) {
        snprintf(eng_err, sizeof eng_err, "Couldn't verify or record the game's folder");
        ok = 0;
    }
    if (ok && ver[0] && (f = fopen(note, "w")) != NULL) {
        fprintf(f, "%s\n", ver);
        fclose(f);
    }
    eng_run(rm, NULL, NULL);
    return ok;
}

static void *eng_thread(void *arg)
{
    (void)arg;
    char cmd[1400];
    eng_err[0] = 0;
    atomic_store(&eng_phase, 0);
    atomic_store(&eng_read, 0);
    /* gibletto's ports whose folder is there already (the release's address of his): his release and setup */
    if (main_game(eng_g) && exists(GAMES[eng_g].dir, GAMES[eng_g].engine)) {
        atomic_store(&eng_state, main_setup(eng_g) ? 2 : 3);
        return NULL;
    }
    /* an author's port whose package is there: his release and his setup */
    if (ext_game(eng_g) && exists(GAMES[eng_g].dir, GAMES[eng_g].engine)) {
        atomic_store(&eng_state, ext_setup(eng_g) ? 2 : 3);
        return NULL;
    }
    /* (a game on the SPEC VR2 core whose program is there: its files made alone, after an install of more of them) */
    snprintf(cmd, sizeof cmd, "PND_FAT='%s' PND_INI_YES=%d python3 '%s/pinedra_engine.py' %s '%s'%s%s 2>&1", fat_base(), eng_ini, root,
             eng_prep ? "prepare" : "install", GAMES[eng_g].dir,
             eng_prep && eng_arg[0] ? " " : "", eng_prep ? eng_arg : "");
    FILE *f = popen(cmd, "r");
    char line[400];
    int ok = 0;
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        int a, b;
        long long c, d;
        if (sscanf(line, "files %d %d %lld %lld", &a, &b, &c, &d) == 4) {
            atomic_store(&eng_file, a), atomic_store(&eng_files, b);
            atomic_store(&eng_done, c), atomic_store(&eng_total, d);
        } else if (sscanf(line, "read %lld %lld", &c, &d) == 2 && d > 0) {
            atomic_store(&eng_read, (int)(c * 1000 / d));
        } else if (sscanf(line, "phase %d", &a) == 1 && (a >= 3 && a <= 5)) {
            atomic_store(&eng_phase, a);    /* 3: a pinned program from its repository; 4: the game's files made; 5: made over */
        } else if (!strcmp(line, "ok"))
            ok = 1;
        else if (!strncmp(line, "error ", 6))
            snprintf(eng_err, sizeof eng_err, "%.190s", line + 6);
    }
    int st = f ? pclose(f) : -1;
    if (!f)
        snprintf(eng_err, sizeof eng_err, "could not start the installer");
    if (ok && st == 0 && main_game(eng_g))
        ok = main_setup(eng_g);         /* gibletto's ports: then his release and his setup */
    else if (ok && st == 0 && ext_game(eng_g))
        ok = ext_setup(eng_g);          /* an author's port: the same */
    atomic_store(&eng_state, ok && st == 0 ? 2 : 3);
    return NULL;
}

/* gibletto's ports: the player's yes to MiSTer.ini's section (ini_dialog), for this run of Collection */
static int ini_g = -1, ini_next, ini_btn = 1, ini_yes[NGAMES];
/* a game this daemon starts whose package brings a MiSTer main too, for its options on the OSD (Virtua Fighter 4 FT):
 * asked the same, and its prepare.sh adds the section when it gets PND_INI_YES=1 */
static int osd_main(int g) { return !strcmp(GAMES[g].id, "virtuafighter4"); }
/* after the page's Update went well (ENG_UPDATE): "Update to 0.7 was successful", Launch and Release Notes
 * (his notes for that release from GitHub, in What's new's sheet: notes_show) */
static int upd_g = -1, upd_btn;
static float t_upd;
static float t_ini;

static void eng_start(int g, int next)
{
    if (atomic_load(&eng_state) == 1 || bgu_refuse(g))
        return;
    if ((main_game(g) || osd_main(g)) && !ini_has_section(core_of(g)) && !ini_yes[g]) {
        ini_g = g, ini_next = next, ini_btn = 1, t_ini = now;   /* asked first; Back is the focus */
        return;
    }
    if (dlg != g) {
        /* no install of the game's files before it: the install window for the program alone */
        dlg_close();
        dlg = g, dlg_eng = 1;
        t_dlg = t_done = now, gauge = 0;
        iprog.t0 = iprog.t1 = now;
        iprog.installed_files = -1;
        atomic_store(&iprog.state, 2);
    }
    eng_g = g, eng_next = next, t_eng = now;
    snprintf(eng_arg, sizeof eng_arg, "%s", eng_arg_next);
    eng_prep = vr2_game(g) && gs[g].installed;
    eng_ini = ini_yes[g];
    atomic_store(&eng_done, 0), atomic_store(&eng_total, 0);
    atomic_store(&eng_file, 0), atomic_store(&eng_files, 0);
    atomic_store(&eng_state, 1);
    pthread_t th;
    if (pthread_create(&th, NULL, eng_thread, NULL) == 0)
        pthread_detach(th);
    else {
        snprintf(eng_err, sizeof eng_err, "could not start the installer");
        atomic_store(&eng_state, 3);
    }
}

/* ---- a game's new program, fetched in the background (0.49.0) -------------------------------------
 * A game whose programs are of another pin than the one its folder names now (pin_state: an update of Pinedra's
 * brought a new source.txt alone) gets the new ones while Pinedra Collection runs, by itself: the engine's
 * "pinned DIR", one game after the other, from the first frame on. Until 0.49.0 in a window over everything,
 * which a player with several such games sat through once for each, with nothing else to do meanwhile. Now in
 * the background: a line at the footer's right end says which game and how far (bgu_line), the pages work as
 * ever and every other game starts. The game itself waits (bgu_holds: the one at work and those whose turn
 * comes): its picture says UPDATING, its button does nothing, and nothing is installed for it, moved or deleted
 * meanwhile (bgu_refuse).
 * Settings, General, Check for updates Off: nothing is fetched and the games start with the programs they have.
 * A game's page then says that a newer version waits (bgu_note). Turned On again, the fetch begins at once.
 * Leaving Pinedra Collection (a game's start, a setting's own core, Quit) ends it (bgu_stop): the engine gets
 * SIGTERM, drops a download, finishes a package it is unpacking, and Pinedra Collection waits for that before it
 * goes, so that nothing is downloaded or written to the card under a game. What is left comes at the next start.
 * A core taken away through MiSTer's menu leaves no time for that: the engine then goes on to its game's end, and
 * the daemon holds that game's start meanwhile (pinedrad.sh, pins_wait).
 * A fetch that fails says so in the line and, with the reason, on the game's page. The game starts with the
 * programs it has, and the next start tries again. Without a connection the first failure is the run's last
 * try: the others would say the same.
 * Not when a game is started from MiSTer's menu without Pinedra Collection: it starts with the programs it has. */
#define BGU_DONE_SECS 1.8f              /* the line's check, before the next game's turn */
#define BGU_FAIL_SECS 6.0f              /* "Couldn't update NAME" */
#define BGU_LEAVE_SECS 20.0f            /* leaving waits this long at most for a package being unpacked */
static int bgu_g = -1;                  /* the game at work, or the one whose end the line still shows */
static _Atomic int bgu_state;           /* 0 idle, 1 running, 2 done, 3 failed, 4 stopped */
static _Atomic int bgu_term;            /* bgu_stop was here: nothing is started any more */
static _Atomic long long bgu_done, bgu_total;
static pthread_mutex_t bgu_mx = PTHREAD_MUTEX_INITIALIZER;
static pid_t bgu_pid;                   /* the engine's while it runs (bgu_mx), for bgu_stop */
static pthread_t bgu_th;
static int bgu_joined = 1;
static char bgu_err[200];
static int bgu_tried[NGAMES];           /* not again in this run; 2: it failed, 3: it could not be downloaded */
static int bgu_off;                     /* no further one in this run: no connection, or Pinedra Collection leaves */
static int bgu_nth;                     /* this run's count of them, for "2 of 3" */
static float t_bgu, t_bgu_end, bgu_part;

static void *bgu_thread(void *arg)
{
    (void)arg;
    char cmd[2400], line[400];
    int fd[2], ok = 0, stopped = 0, st = -1;
    pid_t pid = 0;
    bgu_err[0] = 0;
    /* (exec: the shell becomes the engine, so bgu_stop's signal reaches the engine itself. Not at a lower
     * priority: a MiSTer's processor is never idle, MiSTer's main program sees to that, and with nice 10 two
     * games' updates took 41 s on a MiSTer where they take 24 s without) */
    snprintf(cmd, sizeof cmd, "PND_FAT='%s' exec python3 '%s/pinedra_engine.py' pinned '%s' 2>&1", fat_base(), root,
             GAMES[bgu_g].dir);
    char *argv[] = { "sh", "-c", cmd, NULL };
    if (pipe2(fd, O_CLOEXEC) == 0) {
        posix_spawn_file_actions_t fa;
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_adddup2(&fa, fd[1], 1);
        /* started or not at all: bgu_stop either finds the engine or keeps it from starting */
        pthread_mutex_lock(&bgu_mx);
        if (atomic_load(&bgu_term))
            stopped = 1;
        else if (posix_spawn(&pid, "/bin/sh", &fa, NULL, argv, environ) != 0)
            pid = 0;
        bgu_pid = pid;
        pthread_mutex_unlock(&bgu_mx);
        posix_spawn_file_actions_destroy(&fa);
        close(fd[1]);
        FILE *f = pid ? fdopen(fd[0], "r") : NULL;
        if (!f)
            close(fd[0]);
        while (f && fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            int a, b;
            long long c, d;
            if (sscanf(line, "files %d %d %lld %lld", &a, &b, &c, &d) == 4)
                atomic_store(&bgu_done, c), atomic_store(&bgu_total, d);
            else if (!strcmp(line, "ok"))
                ok = 1;
            else if (!strcmp(line, "stopped"))
                stopped = 1;
            else if (!strncmp(line, "error ", 6))
                snprintf(bgu_err, sizeof bgu_err, "%.190s", line + 6);
        }
        if (f)
            fclose(f);
        /* (the engine has ended and is not reaped yet: a signal until here went to it or to nothing) */
        pthread_mutex_lock(&bgu_mx);
        bgu_pid = 0;
        pthread_mutex_unlock(&bgu_mx);
        if (pid)
            waitpid(pid, &st, 0);
    }
    if (!pid && !stopped)
        snprintf(bgu_err, sizeof bgu_err, "could not start the installer");
    atomic_store(&bgu_state, stopped ? 4 : ok && pid && WIFEXITED(st) && WEXITSTATUS(st) == 0 ? 2 : 3);
    return NULL;
}

/* its programs are of the pin before, its files are there, and this run has not tried it */
static int bgu_wants(int g) { return gpin[g] < 0 && gs[g].data >= 0 && !bgu_tried[g]; }

/* the game waits for its new program: the one being fetched, and those whose turn comes in this run */
static int bgu_holds(int g)
{
    if (bgu_g >= 0 && atomic_load(&bgu_state) == 1 && !strcmp(GAMES[g].dir, GAMES[bgu_g].dir))
        return 1;
    return !bgu_off && !atomic_load(&gl_off) && bgu_wants(g);
}

static int bgu_refuse(int g)
{
    if (!bgu_holds(g))
        return 0;
    char m[128];
    snprintf(m, sizeof m, "%.60s is being updated", GAMES[g].name);
    say(m);
    return 1;
}

/* the folders still to come in this run, the one at work not counted */
static int bgu_left(void)
{
    int n = 0;
    for (int g = 0; g < NGAMES; g++) {
        int first = bgu_wants(g);
        for (int h = 0; h < g && first; h++)
            first = strcmp(GAMES[h].dir, GAMES[g].dir) != 0 || !bgu_wants(h);
        n += first;
    }
    return n;
}

/* this run's try is over for the folder's games. HOW: bgu_tried's value */
static void bgu_mark(int g, int how)
{
    for (int h = 0; h < NGAMES; h++)
        if (!strcmp(GAMES[h].dir, GAMES[g].dir))
            bgu_tried[h] = how;
}

static void bgu_next(void)
{
    if (bgu_off || err_mode || t_exit >= 0 || atomic_load(&gl_off) || atomic_load(&bgu_state) != 0 || su_mode == 2)
        return;                         /* (su_mode 2: Pinedra's own update is at work, the games' turn comes after it) */
    for (int g = 0; g < NGAMES; g++) {
        if (!bgu_wants(g))
            continue;
        bgu_mark(g, 1);
        bgu_g = g, t_bgu = now, bgu_part = 0, bgu_nth++;
        atomic_store(&bgu_done, 0), atomic_store(&bgu_total, 0);
        atomic_store(&bgu_state, 1);
        if (pthread_create(&bgu_th, NULL, bgu_thread, NULL) == 0)
            bgu_joined = 0;
        else {
            bgu_mark(g, 2);
            t_bgu_end = now;
            atomic_store(&bgu_state, 3);
        }
        return;
    }
}

/* each frame: one that ended is taken in, its line stays a moment, then the next begins */
static void bgu_frame(void)
{
    int st = atomic_load(&bgu_state);
    if (st >= 2 && !bgu_joined) {
        pthread_join(bgu_th, NULL);
        bgu_joined = 1, t_bgu_end = now;
        for (int h = 0; h < NGAMES; h++)
            if (!strcmp(GAMES[h].dir, GAMES[bgu_g].dir))
                gpin[h] = exists(GAMES[h].dir, GAMES[h].engine) ? pin_state(GAMES[h].dir) : 1;
        if (st == 3) {
            /* (the page says it in a sentence, pages' room being two lines: the reason itself is for the log) */
            int net = strstr(bgu_err, "could not be downloaded") != NULL;
            fprintf(stderr, "update of %s: %s\n", GAMES[bgu_g].dir, bgu_err[0] ? bgu_err : "it failed");
            bgu_mark(bgu_g, net ? 3 : 2);
            if (net) {
                /* no connection: the others would say the same. They start with the programs they have */
                for (int h = 0; h < NGAMES; h++)
                    if (bgu_wants(h))
                        bgu_mark(h, 3);
                bgu_off = 1;
            }
        }
    }
    if (st >= 2 && now - t_bgu_end >= (st == 2 ? BGU_DONE_SECS : st == 3 ? BGU_FAIL_SECS : 0)) {
        bgu_g = -1;
        atomic_store(&bgu_state, 0);
    }
    bgu_next();
}

/* Pinedra Collection leaves: no further one, and the one at work is told to end (once) */
static void bgu_stop(void)
{
    bgu_off = 1;
    if (atomic_exchange(&bgu_term, 1))
        return;
    pthread_mutex_lock(&bgu_mx);
    if (bgu_pid > 0)
        kill(bgu_pid, SIGTERM);
    pthread_mutex_unlock(&bgu_mx);
}
static int bgu_busy(void) { return !bgu_joined && atomic_load(&bgu_state) == 1; }

/* a game's page, below its buttons: its new program on its way, waiting for Check for updates, or why it did not
 * come. 0: nothing to say */
static int bgu_note(int g, char *out, size_t n)
{
    if (bgu_holds(g))
        snprintf(out, n, "Its new program is being downloaded. You can start the game as soon as that is done.");
    else if (gpin[g] >= 0 || gs[g].data < 0)
        return 0;
    else if (atomic_load(&gl_off))
        snprintf(out, n, "A newer version is waiting. Check for updates is off.");
    else if (bgu_tried[g] == 3)
        snprintf(out, n, "Couldn't download the game's new program. Is the MiSTer online? Pinedra Collection will "
                 "try again next time.");
    else if (bgu_tried[g] == 2)
        snprintf(out, n, "Couldn't update the game's program. Pinedra Collection will try again next time.");
    else
        return 0;
    return 1;
}

/* the folders whose games have their files (data found, a demo too), each with a space in front: update_all's
 * filter, and what Pinedra's own update takes on a card that has no entry of update_all's yet (su_begin) */
static void filter_dirs(char *dirs, size_t n)
{
    dirs[0] = 0;
    for (int g = 0; g < NGAMES; g++) {
        int seen = 0;
        for (int h = 0; h < g; h++)
            seen |= !strcmp(GAMES[h].dir, GAMES[g].dir);
        if (seen)
            continue;
        int want = 0;
        for (int h = 0; h < NGAMES; h++)
            if (!strcmp(GAMES[h].dir, GAMES[g].dir))
                /* its files there (its program then comes with update_all too), or on a drive not
                 * connected (it keeps its program) */
                want |= (gs[h].installed || gs[h].avail) && (gs[h].data >= 0 || ggone[h]);
        if (want && strlen(dirs) + strlen(GAMES[g].dir) + 2 < n) {
            strcat(dirs, " ");
            strcat(dirs, GAMES[g].dir);
        }
    }
}

/* update_all's filter, kept in its entry for Pinedra */
static void filter_sync(void)
{
    char cmd[4096], dirs[2048];
    filter_dirs(dirs, sizeof dirs);
    snprintf(cmd, sizeof cmd, "PND_FAT='%s' python3 '%s/pinedra_engine.py' filter%s > /dev/null 2>&1", fat_base(),
             root, dirs);
    if (access(root, F_OK) == 0) {
        char h[1100];
        snprintf(h, sizeof h, "%s/pinedra_engine.py", root);
        if (access(h, F_OK) == 0 && system(cmd) != 0)
            printf("Could not write update_all's filter\n");
    }
}

/* ---- EAWPats, the first time MIDI music plays (0.22.2) -------------------------------------------
 * The MIDI instruments (pinedra_engine.py instruments) are downloaded the first time they are needed:
 * a game with MIDI music played from here (midi_game: Doom's four, Duke Nukem 3D; Heretic and Hexen play
 * theirs through their engine's OPL synthesizer) or a MIDI tune played in the Music Player. The
 * download in sight, its progress in a panel as an engine's, then the game or the tune; a download
 * that fails says why, and the game or the tune plays with FreePats (A), with no other try until
 * Collection starts again. Neither at a game's install nor in the background: only when a MIDI game
 * or a MIDI tune first plays. A game started from MiSTer's menu (the daemon) does not download:
 * Collection is not there to show it. */
enum { INS_GAME = 1, INS_TRACK };
static int ins_mode, ins_after, ins_g = -1, ins_off;    /* ins_mode 2: the download's panel; ins_off: one
                                                         * failed in this run */
static _Atomic int ins_state;                   /* 0 idle, 1 running, 2 done, 3 failed */
static _Atomic long long ins_done, ins_total;
static char ins_err[300];
static float t_ins;

static int ins_needed(void)
{
    char t[1100], c[1100], e[1100];
    snprintf(t, sizeof t, "%s/timidity", root);
    snprintf(c, sizeof c, "%s/timidity/eawpats.cfg", root);
    snprintf(e, sizeof e, "%s/pinedra_engine.py", root);
    return access(t, F_OK) == 0 && access(c, F_OK) != 0 && access(e, F_OK) == 0;
}

static void *ins_thread(void *arg)
{
    (void)arg;
    char cmd[4096], line[400];
    snprintf(cmd, sizeof cmd, "PND_FAT='%s' python3 '%s/pinedra_engine.py' instruments 2>&1", fat_base(), root);
    FILE *f = popen(cmd, "r");
    int a, b;
    long long c, d;
    ins_err[0] = 0;
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (sscanf(line, "files %d %d %lld %lld", &a, &b, &c, &d) == 4)
            atomic_store(&ins_done, c), atomic_store(&ins_total, d);
        else if (!strncmp(line, "note ", 5) || !strncmp(line, "error ", 6))
            snprintf(ins_err, sizeof ins_err, "%.290s", strchr(line, ' ') + 1);
    }
    int st = f ? pclose(f) : -1;
    if (!f)
        snprintf(ins_err, sizeof ins_err, "could not start the download");
    char cfg[1100];
    snprintf(cfg, sizeof cfg, "%s/timidity/eawpats.cfg", root);
    atomic_store(&ins_state, st == 0 && access(cfg, R_OK) == 0 ? 2 : 3);
    return NULL;
}

static void ins_start(void)
{
    ins_mode = 2, t_ins = now;
    /* EAWPats' size (pinedra_engine.py's EAW_SIZE) from the first frame, before the helper's first line */
    atomic_store(&ins_done, 0), atomic_store(&ins_total, 32047230);
    atomic_store(&ins_state, 1);
    pthread_t th;
    if (pthread_create(&th, NULL, ins_thread, NULL) == 0)
        pthread_detach(th);
    else {
        snprintf(ins_err, sizeof ins_err, "could not start the download");
        atomic_store(&ins_state, 3);
    }
}

static void ins_go_on(void);

/* a game whose music is MIDI through Timidity */
static int midi_game(int g) { return !strcmp(GAMES[g].dir, "doom") || !strcmp(GAMES[g].dir, "duke3d"); }

/* the instruments first, when they are not there yet: the download started, AFTER (game g, or the
 * Music Player's track) waits for its end; 0 when nothing is to be downloaded */
static int ins_first(int after, int g)
{
    if (ins_mode || ins_off || !ins_needed())
        return 0;
    ins_after = after, ins_g = g;
    ins_start();
    return 1;
}

/* the settings' rows: the settings, then the full game's Install for a demo (or the music's for a
 * full game without it) */
static int row_install(int g) { return (ready(g) || demo_offer(g)) && can_inst[g] && !ext_game(g) ? nset(g) : -1; }
/* the last row: where the game's files are, Move game files (A) */
static int row_files(int g) { return nset(g) + (row_install(g) >= 0); }

static void say(const char *msg)
{
    snprintf(toast, sizeof toast, "%s", msg);
    t_toast = now;
}

static void set_page(int p)
{
    page = (p + NPAGES) % NPAGES;
    if (page == PG_GAMES)
        install_state();            /* files dropped into the install folder meanwhile */
    t_page = now;
    pulse = 1;
    if (gmode != 0) {
        gmode = 0;
        shown_build();
    }
    g_from = g_to = 0;
    sfocus = 0, s_top = 0, sm_stop = 0; /* the settings: their categories first, the last one chosen */
    crow = scat_row(scat, 0);
}

static void bytes_text(char *out, size_t n, long long b)
{
    if (b >= 1000000000LL)
        snprintf(out, n, "%.2f GB", b / 1e9);
    else if (b >= 10000000LL)
        snprintf(out, n, "%.0f MB", b / 1e6);
    else
        snprintf(out, n, "%.1f MB", b / 1e6);
}

/* the free bytes on the card that holds Pinedra's files, -1 unknown */
static long long card_free(void)
{
    struct statvfs vf;
    return statvfs(root, &vf) == 0 ? (long long)vf.f_bavail * vf.f_frsize : -1;
}

/* " (the card has 1.52 GB free)" (empty when unknown) */
static void free_text(char *out, size_t n, long long fr)
{
    char b[32];
    bytes_text(b, sizeof b, fr);
    snprintf(out, n, fr >= 0 ? " (the card has %s free)" : "", b);
}

/* a game's full files, about (install_size_mb): "520 MB", "1.2 GB"; 0 when not known */
static int size_about(char *out, size_t n, const char *id)
{
    int mb = install_size_mb(id);
    if (mb >= 1000)
        snprintf(out, n, "%.1f GB", mb / 1000.0);
    else
        snprintf(out, n, "%d MB", mb);
    return mb;
}

/* ---- a size MiSTer would send to the screen as it is ---------------------------------------- */

/* MiSTer.ini's video words for a core, as MiSTer's main program reads them (cfg.cpp ini_parse):
 * [MiSTer] and the sections named as the core, or a "+name" line after a section that is not its
 * own (a '*' ends a prefix: "+Quake*"), the last value counting; ';' starts a comment.
 * PND_MISTER_INI reads another file (the tests) */
typedef struct {
    int vscale, vsync_adjust;
    char mode[160], ntsc[160], pal[160];
} ini_video;

static int ini_name(const char *s, const char *core)
{
    const char *star = strrchr(s, '*');
    return !strcasecmp(s, "MiSTer") || (star ? !strncasecmp(s, core, star - s) : !strcasecmp(s, core));
}

static void ini_video_of(const char *core, ini_video *v)
{
    memset(v, 0, sizeof *v);
    const char *path = getenv("PND_MISTER_INI");
    FILE *f = fopen(path ? path : "/media/fat/MiSTer.ini", "r");
    if (!f)
        return;
    char line[1024];
    int in = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, ";\r\n")] = 0;
        char *p = line, *e = line + strlen(line);
        while (*p == ' ' || *p == '\t')
            p++;
        while (e > p && (e[-1] == ' ' || e[-1] == '\t'))
            *--e = 0;
        if (*p == '[' || (*p == '+' && !in)) {
            char *end = strchr(p + 1, ']');
            if (end)
                *end = 0;
            int m = ini_name(p + 1, core);
            in = *p == '[' ? m : m || in;
            continue;
        }
        char *eq = strchr(p, '=');
        if (!in || !eq)
            continue;
        char *val = eq + 1;
        while (eq > p && (eq[-1] == ' ' || eq[-1] == '\t'))
            eq--;
        *eq = 0;
        while (*val == ' ' || *val == '\t')
            val++;
        if (!strcasecmp(p, "vscale_mode"))
            v->vscale = atoi(val);
        else if (!strcasecmp(p, "vsync_adjust"))
            v->vsync_adjust = atoi(val);
        else if (!strcasecmp(p, "video_mode"))
            snprintf(v->mode, sizeof v->mode, "%s", val);
        else if (!strcasecmp(p, "video_mode_ntsc"))
            snprintf(v->ntsc, sizeof v->ntsc, "%s", val);
        else if (!strcasecmp(p, "video_mode_pal"))
            snprintf(v->pal, sizeof v->pal, "%s", val);
    }
    fclose(f);
}

/* a video_mode's size as video.cpp parses it: an index into main's table, "W,H,Hz" with flags
 * (CVT; "pr" doubles the width), or timings (9 or 11 numbers, or 21 and more); 0 for none or one
 * main refuses, which then takes 1920 x 1080 */
static int vmode_size(const char *s, int *w, int *h)
{
    static const short T[][3] = { { 1280, 720, 0 }, { 1024, 768, 0 }, { 720, 480, 0 }, { 720, 576, 0 },
                                  { 1280, 1024, 0 }, { 800, 600, 0 }, { 640, 480, 0 }, { 1280, 720, 0 },
                                  { 1920, 1080, 0 }, { 1920, 1080, 0 }, { 1366, 768, 0 }, { 1024, 600, 0 },
                                  { 1920, 1440, 0 }, { 2048, 1536, 0 }, { 1280, 1440, 1 } };
    char buf[160], *tok[32], *save, *next;
    unsigned long val[32];
    int nt = 0, cnt = 0, pr = 0;
    snprintf(buf, sizeof buf, "%s", s);
    for (char *t = strtok_r(buf, ",", &save); t && nt < 32; t = strtok_r(NULL, ",", &save))
        tok[nt++] = t;
    for (; cnt < nt; cnt++) {
        val[cnt] = strtoul(tok[cnt], &next, 0);
        if (*next)
            break;
    }
    if (cnt == 2 && nt > 2) {
        strtod(tok[2], &next);
        if (!*next)
            cnt = 3;
    }
    for (int i = cnt; i < nt; i++)
        if (!strcasecmp(tok[i], "pr"))
            pr = 1;
        else if (strcasecmp(tok[i], "cvt") && strcasecmp(tok[i], "cvtrb") && strcasecmp(tok[i], "+vsync")
                 && strcasecmp(tok[i], "-vsync") && strcasecmp(tok[i], "+hsync") && strcasecmp(tok[i], "-hsync"))
            return 0;
    if (cnt == 1 && val[0] < sizeof T / sizeof T[0])
        *w = T[val[0]][0] << T[val[0]][2], *h = T[val[0]][1];
    else if (cnt == 3)
        *w = (int)val[0] << pr, *h = (int)val[1];
    else if (cnt == 9 || cnt == 11)
        *w = (int)val[0] << pr, *h = (int)val[4];
    else if (cnt >= 21)
        *w = (int)val[1] << pr, *h = (int)val[5];
    else
        return 0;
    return *w > 0 && *h > 0;
}

/* 1, and why, when MiSTer would send game g's picture to the screen at a size of its own that
 * many TVs do not show (on a TV 960 x 540 stayed black).
 * vscale_mode 4 or 5 (integer resolution scaling, video.cpp video_resolution_adjust) makes the
 * HDMI mode the largest whole multiple of the framebuffer within the base mode: the video_mode,
 * or, with vsync_adjust, the NTSC one when there is one (Pinedra's 59.97 Hz). 640 x 360 within
 * less than 720 lines, 960 x 540 within less than 1080 go out as 360p and 540p */
/* the odd height (360 or 540) MiSTer would send a core's gw x gh to the screen at, else 0; the
 * vscale_mode into vscale (the rule below) */
static int vmode_odd(const char *core, int gw, int gh, int *vscale)
{
    ini_video v;
    ini_video_of(core, &v);
    int w, h;
    *vscale = v.vscale;
    if (v.vscale < 4 || gw <= 0 || gh <= 0)
        return 0;
    const char *base = v.vsync_adjust && (v.ntsc[0] || v.pal[0]) ? (v.ntsc[0] ? v.ntsc : v.pal) : v.mode;
    if (!vmode_size(base, &w, &h))
        w = 1920, h = 1080;
    int sh = h / gh, sw = (w * gh) / (gh * gw), k = sh < sw ? sh : sw;
    return k > 0 && (gh * k == 360 || gh * k == 540) ? gh * k : 0;
}

static int vmode_warning(int g, char *msg, size_t n)
{
    int gw = gsz[g].w, gh = gsz[g].h, vs, out = gsz[g].game < 0 ? 0 : vmode_odd(core_of(g), gw, gh, &vs);
    if (!out)
        return 0;
    snprintf(msg, n, "vscale_mode=%d (integer scaling) in MiSTer.ini makes MiSTer output this game's %d x %d "
             "unscaled, as %dp, which many TVs can't display. Pick another resolution on the game's page, or change "
             "vscale_mode in MiSTer.ini.", vs, gw, gh, out);
    return 1;
}

/* the warning before such a game starts: the game, the focus (0 "Don't show this again", 1 Back,
 * 2 Proceed; the button left for the box), the box, when it opened */
static int warn_g = -1, warn_btn, warn_prev, warn_check;
static float t_warn;
static char warn_text[400];

/* a dialog's fade in and out, 200 ms: the 240p mode's warning's (the warning went with the mode's
 * switch in 0.18.0), kept by "Keep this setting?" */
#ifndef DLG_FADE
#define DLG_FADE 0.2f                   /* (a test build stretches it, to capture the fade's middle) */
#endif

/* "Keep this setting?" after a change of the analog output's signal or its 15 kHz refresh (0.14.0): a
 * screen that does not take the new one shows nothing, and with the core's OSD lines hidden for
 * Pinedra's games (osd_apply) the OSD cannot set it back either. A keeps it, B or KEEP_SECS without a
 * key set back the value before (keep_row, keep_was), as a PC's display settings do */
#define KEEP_SECS 12
static int keep_open, keep_closing, keep_row, keep_was;
static float t_keep, t_keep_close;
static void keep_back(void);

static int eng_played = -1;         /* the game the engine's step just ended well for, while its Launch goes on */
static void play_now(int g)
{
    if (bgu_refuse(g))
        return;
    if (!gs[g].installed && gs[g].avail && (gs[g].data >= 0 || data_free(g))) {
        /* its program first, then this again; an update of a port set up in an older version than the
         * pinned one ends as the Update button's does: the popup, with Launch and Release Notes */
        eng_start(g, main_older(g) ? ENG_UPDATE : ENG_PLAY);
        return;
    }
    if (data_gone(g)) {
        say("Its files are on a drive that isn't connected");
        return;
    }
    if (!ready(g)) {
        if (gs[g].installed && gs[g].data >= 0 && !base_ok(g)) {
            char m[96];
            snprintf(m, sizeof m, "Needs %s's full game", GAMES[base_of(g)].name);
            say(m);
        } else if (can_inst[g]) {
            if (demo_offer(g) && !found_inst[g])
                dlg_open_demo(g);
            else
                dlg_open(g);
        } else
            say(engine_ok(g) ? "Game data missing: see the game's page" : "Game not installed");
        return;
    }
    if (!main_game(g) && warn_g != g && csetv[CSET_WARN] == 0 && vmode_warning(g, warn_text, sizeof warn_text)) {
        warn_g = g, warn_btn = warn_prev = 1, warn_check = 0, t_warn = now;
        return;
    }
    if (midi_game(g) && ins_first(INS_GAME, g))
        return;                         /* the MIDI instruments first (0.22.2), then this again */
    /* A game on the SPEC VR2 core whose version's files are not made yet (0.46.2: an install that could not make
     * them, a folder filled by hand): made here first, with the progress on the screen and, where it fails, the
     * reason. Its start script would make them with nothing on the screen, and a start that fails there came back
     * to Pinedra Collection without a word: players whose card was full, or whose files were another revision,
     * saw only that. Once a Launch (eng_played): a folder with nothing to make starts as it is */
    const char *ver;
    if (vr2_game(g) && eng_played != g && !vr2_prepared(g, &ver)) {
        if (found_inst[g]) {
            dlg_open(g);                /* files of it wait in the install folder (a disc's tracks): those first */
            return;
        }
        snprintf(eng_arg_next, sizeof eng_arg_next, "%s", ver);
        eng_start(g, ENG_PLAY);
        eng_arg_next[0] = 0;
        return;
    }
    warn_g = -1;
    play_game = g;
    t_exit = now;
}

static void play(int g)
{
    if (launch_has_ps1(g)) {
        dlg_open(g);
        dlg_ps1_launch = 1;
        dlg_ps1_choice = 0;         /* Play now is the safe default. */
        return;
    }
    play_now(g);
}

/* the screen for the screen setting */
static void screen_by(int s, int *w, int *h)
{
    static const short W[] = { 640, 960, 1024, 1280 }, H[] = { 480, 540, 768, 720 };
    if (s == 4)                         /* Auto */
        s = hdmi == 1 && !dvideo ? 3 : 0;
    *w = W[s], *h = H[s];
}

static void screen_of(int *w, int *h) { screen_by(csetv[0], w, h); }

/* the window's size: the screen's, 640 x 480 reduced by the visible area */
static void screen_size(int *w, int *h)
{
    screen_of(w, h);
    pnd_area_window(w, h, area_pct());
}

/* Screen orientation taken into use (ui_turn set before): the drawing space is another one, 600 units wide on a
 * screen on its side, so the fonts are made again for its pixels. The window stays as it is */
static int turn_ini;                    /* ini_turn() at the start */
static int turn_now(void)               /* Screen orientation: Auto by MiSTer.ini, else as chosen */
{
    return asetv[ASET_TURN] == 0 ? turn_ini : asetv[ASET_TURN] - 1;
}

static void apply_turn(void)
{
    pos_options();                      /* (the position's rows: the ways as seen on this screen) */
    if (!win)
        return;
    int w, h;
    SDL_GL_GetDrawableSize(win, &w, &h);
    ui_begin(w, h);
    ui_fonts("fonts/DejaVuSans.ttf", "fonts/DejaVuSans-Bold.ttf");
    sys_scan();
    sm_tab_w = 0;
}

static void apply_screen(void)
{
    if (fixed_size || !win)
        return;
    int w, h;
    screen_size(&w, &h);
    SDL_SetWindowSize(win, w, h);
    SDL_GL_GetDrawableSize(win, &w, &h);
    ui_begin(w, h);
    ui_fonts("fonts/DejaVuSans.ttf", "fonts/DejaVuSans-Bold.ttf");
    sys_scan();
    sm_tab_w = 0;
}

/* the visible area for Config's own window at once (the driver's pnd_gl_safe, then the window's
 * new size; a libGL without it leaves Config whole) and for the games' own sizes */
/* the analog picture's position at once (the driver's pnd_gl_position; a libGL without it: at
 * the next core load, from the daemon) */
static void apply_position(void)
{
    static void (*pos)(int, int);
    static int looked;
    if (!looked) {
        looked = 1;
        pos = (void (*)(int, int))dlsym(RTLD_DEFAULT, "pnd_gl_position");
    }
    if (pos)
        pos(atoi(ASETTINGS[1].val[asetv[1]]), atoi(ASETTINGS[2].val[asetv[2]]));
}

/* the flicker filter at once (the driver's pnd_gl_crt_mix; a libGL without it, or a core before
 * 0.12.0: at the next load of a core that has it, from the daemon). 0: the core running does not
 * take it */
static int apply_mix(void)
{
    static int (*mix)(int);
    static int looked;
    if (!looked) {
        looked = 1;
        mix = (int (*)(int))dlsym(RTLD_DEFAULT, "pnd_gl_crt_mix");
    }
    return mix ? mix(atoi(ASETTINGS[3].val[asetv[3]])) : 0;
}

static void osd_files(int all);
static void apply_area(void)
{
    static void (*safe)(int);
    static int looked;
    osd_files(1);                       /* every game's settings file: the visible area stands for all (0.27.0) */
    if (!looked) {
        looked = 1;
        safe = (void (*)(int))dlsym(RTLD_DEFAULT, "pnd_gl_safe");
    }
    if (safe) {
        safe(area_pct());
        apply_screen();
    }
    area_games();
}

/* Config's own screen size i (the Screen row's option) is left out of the row's menu: while the
 * size warning is on, one MiSTer would send as 540p or 360p (vscale_mode 4 or 5), at which Config
 * could show nothing */
static int screen_odd(int i)
{
    int sw, sh, vs;
    if (csetv[CSET_WARN] != 0)
        return 0;
    screen_by(i, &sw, &sh);
    return vmode_odd("Pinedra Collection", sw, sh, &vs) != 0;
}

/* the Settings page's row r to the option nv (the row's menu), and what follows from it: the menu folder moved, the games folder's games looked for there, Config's screen, the
 * picture's area, position and flicker filter at once */
static void clk_start(int target);
static void srow_set(int r, int nv)
{
    int *v;
    srow(r, &v);
    if (nv == *v)
        return;
    int was = *v;
    t_value = now;
    if (r == MENU_ROW) {
        /* the menu folder: moved at once */
        char from[1300];
        snprintf(from, sizeof from, "%s", menu_dir());
        *v = nv;
        if (!save_file("paths", "Pinedra's folders", PSETTINGS, NPSET, psetv)) {
            *v = was;
            say("Couldn't save the settings");
        } else if (!menu_move(from)) {
            *v = was;
            save_file("paths", "Pinedra's folders", PSETTINGS, NPSET, psetv);
            say("Couldn't create the folder there");
        } else
            say(*v ? "Moved: Pinedra Collection is now in that folder of MiSTer's menu"
                   : "Moved: Pinedra Collection is now at the top of MiSTer's menu");
        return;
    }
    if (r == CPU_ROW) {
        /* a higher clock: tested first, kept by the test's end (clk_frame); a lower one at once */
        if (nv > was) {
            clk_start(atoi(ASETTINGS[ASET_CPU].val[nv]));
            return;
        }
        *v = nv, cpu_chosen = 1;
        say(save_all() ? "Saved" : "Couldn't save the settings");
        return;
    }
    if (r == GPU_ROW) {
        /* the GPU's clock in games: their shortcuts written anew (Collection stays at 100 MHz) */
        *v = nv;
        if (!save_all()) {
            *v = was;
            say("Couldn't save the settings");
            return;
        }
        gpu_mhz_now = atoi(ASETTINGS[ASET_GPU].val[nv]);
        gpu_clear();                    /* 125 again: its next game is a trial again */
        char m[128];
        cores_sync(m, sizeof m);
        say("Saved: games start with the GPU at that clock");
        return;
    }
    if (r == GAMES_ROW) {
        /* the games folder: where games installed from now on go; nothing moves */
        *v = nv;
        if (!save_file("paths", "Pinedra's folders", PSETTINGS, NPSET, psetv)) {
            *v = was;
            say("Couldn't save the settings");
        } else {
            games_scan();               /* the games without a folder of their own look there now */
            say("Saved: new installs go there");
        }
        return;
    }
    *v = nv;
    int ok = r < NCSET ? save_file("config", "Pinedra Collection", CSETTINGS, NCSET, csetv) : save_all();
    if (r == CSET_THEME)
        ui_theme_set(CSETTINGS[CSET_THEME].val[nv]);
    if (r == CSET_UPDCHK) {
        atomic_store(&gl_off, nv == 1);
        if (nv == 0)
            atomic_store(&gl_kick, 1);  /* On again: GitHub asked at once */
    }
    say(ok ? "Saved" : "Couldn't save the settings");
    if (r == 0)
        apply_screen();
    /* the window's new size and the games' saved sizes take about 0.13 s on the MiSTer: after the
     * last of several quick moves through the menu (pk_show), not at each */
    if (r == AREA_ROW)
        area_due = now + 0.35f;
    if (r == HPOS_ROW || r == VPOS_ROW)
        apply_position();
    if (r == MIX_ROW && ok && !apply_mix())
        say("Saved (needs core 0.12.0 or newer)");
    /* the position, the flicker filter and Aspect ratio into every game's settings file too (0.27.0;
     * the visible area's when it applies, apply_area) */
    if ((r == HPOS_ROW || r == VPOS_ROW || r == MIX_ROW || r == FILL_ROW) && ok) {
        osd_apply();
        osd_files(1);
    }
    /* the SPEC VR2 core's clock into its titles' settings files: theirs from their next start */
    if (r == VR2CLK_ROW && ok)
        osd_files(1);
    /* the screen's orientation at once: the space anew, the fonts for its pixels */
    if (r == TURN_ROW) {
        ui_turn = turn_now();
        apply_turn();
    }
    if (r >= OSD_ROW(0) && r <= OSD_ROW(3) && ok) {
        osd_apply();
        osd_files(1);
        /* a signal the screen may not show: asked, and back by itself unless kept (keep_dialog) */
        if (r == OSD_ROW(0) || r == OSD_ROW(2))
            keep_row = r, keep_was = was, keep_open = 1, keep_closing = 0, t_keep = now;
    }
}

/* ---- a setting's menu (0.11.0) ------------------------------------------------------------------
 * A setting is chosen from an animated menu instead of toggling through its entries, and left and
 * right on a row no longer change the entry. A on a setting's row (a game's, the
 * Settings page's) opens its choices as a list that unfolds out of the row's value box, the one in
 * force over the box, lit; up and down move the light (left and right by a list's
 * height where it is longer than the screen and scrolls), A takes the entry lit and the list folds
 * back into the box, which shows it, B leaves the value as it was. The list holds the choices that
 * can be taken: Frame rate the rates this TV takes (and the one set), Screen without the sizes the
 * size warning passes over, Resolution 640 x 240 and a size from the game's
 * own menu at its place among the others. The picture's rows (the visible area, its position, the
 * flicker filter) show the entry lit at once, and B puts the old value back. Left on a row goes
 * back to the left side (the categories, the game's buttons). */
#define PK_MAX (ADDON_MAX + 2 > NOPT + 2 ? ADDON_MAX + 2 : NOPT + 2)    /* (Add-on: None, the add-ons, one not found) */
#ifndef PK_OPEN
#define PK_OPEN 0.24f                   /* (a test build stretches them, to capture the way between) */
#endif
#ifndef PK_CLOSE
#define PK_CLOSE 0.16f
#endif
static struct {
    int open, closing, chosen;          /* drawn; folding back; a new value taken (the box pops at the end) */
    int g;                              /* the game whose row it is; -1 the Settings page's */
    int row;                            /* that row: the game's (row), the page's (crow) */
    int n, cur, sel, top, top0;         /* entries; the one in force; the one lit; the first shown (at opening) */
    int val[PK_MAX];                    /* an entry's value: the option; Resolution's 2 x RES + 240p, -1 as it is */
    char text[PK_MAX][64];
    int was;                            /* the row's option at opening (the picture's rows) */
    float t, t_close, sm_sel, sm_top;
} pk;
static float vbox_x, vbox_y, vbox_w, vbox_h;    /* the focused row's value box, as setting_row drew it */
static int pk_rows(void);               /* entries shown at once: the layout's (with the drawing) */

static void pk_add(int v, const char *text)
{
    if (pk.n >= PK_MAX)
        return;
    pk.val[pk.n] = v;
    snprintf(pk.text[pk.n], sizeof pk.text[0], "%s", text);
    pk.n++;
}

/* the first entry shown: the lit one in view, one more beyond it where the list scrolls */
static void pk_view(void)
{
    int vis = pk_rows(), m = vis > 4;
    if (pk.sel - m < pk.top)
        pk.top = pk.sel - m;
    if (pk.sel + m > pk.top + vis - 1)
        pk.top = pk.sel + m - vis + 1;
    if (pk.top > pk.n - vis)
        pk.top = pk.n - vis;
    if (pk.top < 0)
        pk.top = 0;
}

static void pk_start(int g, int row, int cur)
{
    pk.g = g, pk.row = row, pk.cur = 0;
    for (int i = 0; i < pk.n; i++)
        if (pk.val[i] == cur)
            pk.cur = i;
    int vis = pk_rows();
    pk.sel = pk.cur;
    pk.top = pk.cur - vis / 2;          /* the one in force in the middle */
    pk.top = pk.top > pk.n - vis ? pk.n - vis : pk.top;
    pk.top = pk.top < 0 ? 0 : pk.top;
    pk.top0 = pk.top;
    pk.sm_sel = (float)pk.sel, pk.sm_top = (float)pk.top;
    pk.open = 1, pk.closing = 0, pk.chosen = 0, pk.t = now;
}

/* a game's row r: Resolution's sizes, the others' options */
static void pk_open_game(int g, int r)
{
    char buf[40];
    int cur;
    pk.n = 0;
    if (set_at(g, r) == 0) {
        gsize *z = &gsz[g];
        int k = z->game < 0 ? -1 : res_index(z->w, z->h), placed = k >= 0;
        cur = k < 0 ? -1 : 2 * k + (res_place(k, setv[g][SET_240P], RES_DEF) == 0);
        if (z->game < 0)                /* "Set in the game": first */
            pk_add(-1, size_text(g, buf, sizeof buf)), placed = 1;
        /* the row's places (res.h): 640 x 240 first, then the sizes */
        for (int pl = 0; pl <= NRES; pl++) {
            int i, p, w, h;
            res_of_place(pl, RES_DEF, &i, &p);
            if (p) {
                pk_add(2 * i + 1, RES_240P_TEXT);
                continue;
            }
            if (!res_ok(g, i))
                continue;
            sscanf(RES[i], "%dx%d", &w, &h);
            if (!placed && w * h > z->w * z->h)     /* a size from the game's menu: by its pixels */
                pk_add(-1, size_text(g, buf, sizeof buf)), placed = 1;
            pk_add(2 * i, SETTINGS[0].opt[i]);
        }
        if (!placed)
            pk_add(-1, size_text(g, buf, sizeof buf));
    } else if (set_at(g, r) == SET_ADDON) {
        /* "None", then the add-ons in the folder now (one taken away since: as it is, kept) */
        char d[600];
        addon_dir(g, d, sizeof d);
        int n = addons_list(d, addon_want(g), addon_deh(g), addon_found, ADDON_MAX);
        cur = addon_sel[g][0] ? -1 : 0;
        pk_add(0, SETTINGS[SET_ADDON].opt[0]);
        for (int i = 0; i < n; i++) {
            pk_add(i + 1, addon_found[i].label);
            if (!strcmp(addon_found[i].name, addon_sel[g]))
                cur = i + 1;
        }
        if (cur < 0) {
            char t[64], lab[64];
            snprintf(t, sizeof t, "%.40s (not found)", addon_text(g, lab, sizeof lab));
            pk_add(-1, t);
        }
    } else if (main_game(g) && set_at(g, r) == main_set(g)) {
        /* gibletto's ports' Version: the versions whose data is there */
        int s = set_at(g, r);
        cur = main_eff(g);
        for (int i = 0; i < SETTINGS[s].n; i++)
            if ((gmask[g] & (1u << i)) || i == cur)
                pk_add(i, SETTINGS[s].opt[i]);
    } else if (vr2_set(g) >= 0 && set_at(g, r) == vr2_set(g)) {
        /* the same row of a two-version game on the SPEC VR2 core */
        int s = set_at(g, r);
        cur = vr2_eff(g);
        for (int i = 0; i < SETTINGS[s].n; i++)
            if ((gmask[g] & (1u << i)) || i == cur)
                pk_add(i, vr2_ver_name(i));
    } else {
        int s = set_at(g, r);
        cur = setv[g][s];
        for (int i = 0; i < SETTINGS[s].n; i++)
            if (s != SET_HZ || i == cur || hz_ok(g, i))
                pk_add(i, opt_text(g, s, i));
    }
    pk_start(g, r, cur);
}

/* the menu's folders and the drives looked for again, as they are now, the two rows keeping their
 * choices by value (a folder made or a drive plugged in while Config runs: in the list when it
 * opens) */
static void paths_refresh(void)
{
    char keep[NPSET][600];
    for (int i = 0; i < NPSET; i++)
        snprintf(keep[i], sizeof keep[i], "%s", PSETTINGS[i].val[psetv[i]]);
    paths_options();
    for (int i = 0; i < NPSET; i++) {
        psetv[i] = 0;
        for (int k = 0; k < PSETTINGS[i].n; k++)
            if (!strcmp(PSETTINGS[i].val[k], keep[i]))
                psetv[i] = k;
    }
}

/* the Settings page's row r */
static void pk_open_set(int r)
{
    int *v;
    if (r == MENU_ROW || r == GAMES_ROW)
        paths_refresh();
    const setting *s = srow(r, &v);
    pk.n = 0;
    for (int i = 0; i < s->n; i++)
        if (r != 0 || i == *v || !screen_odd(i))
            pk_add(i, s->opt[i]);
    pk.was = *v;
    pk_start(-1, r, *v);
}

/* the install window's Language row (g -2: neither a game's row nor the Settings page's): the plan's
 * languages by their names, an entry's value its place among them */
static void pk_open_lang(void)
{
    int cur = 0;
    pk.n = 0;
    for (int i = 0; i < plan.nlang; i++) {
        pk_add(i, lang_name(plan.lang[i]));
        if (!strcmp(plan.lang[i], plan.language))
            cur = i;
    }
    pk_start(-2, -1, cur);
}

/* the rows whose value shows at once (on the picture): the lit entry's while the menu is open */
static int pk_live(int r) { return r == AREA_ROW || r == HPOS_ROW || r == VPOS_ROW || r == MIX_ROW; }

static void live_apply(int r)
{
    if (r == AREA_ROW)
        area_due = now + 0.35f;         /* (after the last of quick moves, as srow_set) */
    else if (r == HPOS_ROW || r == VPOS_ROW)
        apply_position();
    else if (r == MIX_ROW)
        apply_mix();
}

static void pk_show(void)
{
    int *v;
    if (pk.g >= 0 || !pk_live(pk.row))
        return;
    srow(pk.row, &v);
    *v = pk.val[pk.sel];
    live_apply(pk.row);
}

static void pk_take(void)
{
    int v = pk.val[pk.sel], g = pk.g;
    pk.closing = 1, pk.t_close = now, pk.chosen = pk.sel != pk.cur;
    if (g == -2) {
        /* the install window's language: shown in its row at once, the plan anew for it once the menu
         * has folded back (the listing's sizes are that language's files') */
        if (pk.chosen && v >= 0 && v < plan.nlang) {
            snprintf(plan.language, sizeof plan.language, "%s", plan.lang[v]);
            install_language(plan.language);
            t_value = now;
            dlg_rescan = 1;
        }
        return;
    }
    if (g < 0) {
        int *p;
        srow(pk.row, &p);
        if (pk_live(pk.row))
            *p = pk.was;                /* shown, not saved yet */
        srow_set(pk.row, v);
        return;
    }
    if (!pk.chosen || v < 0)
        return;
    int ok;
    if (set_at(g, pk.row) == 0)
        ok = size_set(g, v / 2, v & 1);
    else if (set_at(g, pk.row) == SET_ADDON) {
        snprintf(addon_sel[g], sizeof addon_sel[g], "%s", v > 0 ? addon_found[v - 1].name : "");
        ok = save_game(g);
    } else {
        setv[g][set_at(g, pk.row)] = v;
        ok = save_game(g);
        if (main_game(g)) {             /* gibletto's ports: MiSTer's menu entry starts the version chosen */
            char m[128];
            cores_sync(m, sizeof m);
        }
    }
    say(ok ? "Saved" : "Couldn't save the settings");
}

static void pk_cancel(void)
{
    pk.closing = 1, pk.t_close = now, pk.chosen = 0;
    if (pk.g >= 0 || !pk_live(pk.row))
        return;
    int *v;
    srow(pk.row, &v);
    if (*v != pk.was) {
        *v = pk.was;
        live_apply(pk.row);
    }
}

static void pk_action(int a)
{
    if (pk.closing)
        return;                         /* folding back: a moment */
    int was = pk.sel, vis = pk_rows();
    if (a == A_UP && pk.sel > 0)
        pk.sel--;
    else if (a == A_DOWN && pk.sel < pk.n - 1)
        pk.sel++;
    else if ((a == A_LEFT || a == A_RIGHT) && pk.n > vis) {
        pk.sel += a == A_LEFT ? 1 - vis : vis - 1;
        pk.sel = pk.sel < 0 ? 0 : pk.sel > pk.n - 1 ? pk.n - 1 : pk.sel;
    } else if (a == A_OK)
        pk_take();
    else if (a == A_BACK)
        pk_cancel();
    if (pk.sel != was) {
        pk_view();
        pk_show();
    }
}

/* ---- the music player (Settings, Music Player: music.h) ----------------------------------------
 * The games whose data is there and whose music music.c knows where to find, each with its tracks,
 * looked up in a thread when the category is shown (again after the games changed: games_scan). A
 * game opens its tracks; A plays one, the game's next ones follow it (after its last, its first),
 * A again pauses it, Start stops. The music plays on while the other pages are shown, and fades
 * out when a game starts (Collection leaves). */
typedef struct {
    int g, n;
    mtrack *t;
    unsigned fmts;                      /* the formats of its tracks: 1 << MF_* (the list's tags) */
} mgame;
static mgame mu[NGAMES], mu_new[NGAMES];
static int nmu, nmu_new;
static _Atomic int mu_scan;             /* 0 idle, 1 looking, 2 done (mu_new filled) */
static int mu_gen = -1, mu_looked;      /* games_scan's count the list is of; a list made at all */
static char mu_dirs[NGAMES][512];       /* the thread's copy of the data folders */
static int mu_midi;                     /* the instruments are there: MIDI is listed */
static int mu_level, mu_gi, mu_ti, mu_lg = -1;  /* 0 the games, 1 a game's tracks; the chosen; level 1's game */
static float sm_mu, t_mu = -10;
static int mu_top;
static float sm_mutop;
/* what plays: a copy of its game's list, which a new look leaves as it is */
static mtrack *np;
static int np_n, np_i, np_g = -1, np_failed;

static void *mu_thread(void *arg)
{
    (void)arg;
    nmu_new = 0;
    for (int g = 0; g < NGAMES; g++) {
        mtrack *t;
        int n = mu_dirs[g][0] ? music_tracks(mu_dirs[g], GAMES[g].id, mu_midi, &t) : 0;
        if (n > 0) {
            unsigned f = 0;
            for (int i = 0; i < n; i++)
                f |= 1u << music_format(&t[i]);
            mu_new[nmu_new].g = g, mu_new[nmu_new].n = n, mu_new[nmu_new].t = t, mu_new[nmu_new].fmts = f & ~1u;
            nmu_new++;
        }
    }
    atomic_store(&mu_scan, 2);
    return NULL;
}

/* the MIDI instruments: EAWPats once pinedra_engine.py has downloaded them (0.22.2: all 128 General MIDI
 * instruments, as settings.sh gives the games), else the package's FreePats */
static const char *mu_cfg(void)
{
    static char p[1100];
    snprintf(p, sizeof p, "%s/timidity/eawpats.cfg", root);
    if (access(p, R_OK) != 0)
        snprintf(p, sizeof p, "%s/timidity/timidity.cfg", root);
    return p;
}

static void mu_look(void)
{
    if (atomic_load(&mu_scan) != 0 || mu_gen == games_gen)
        return;
    mu_midi = access(mu_cfg(), R_OK) == 0;
    {
        /* Heretic's and Hexen's music through their engine's OPL player, which comes with it */
        char opl[1100];
        snprintf(opl, sizeof opl, "%s/hexen/oplmus", root);
        music_set_opl(access(opl, X_OK) == 0 ? opl : NULL);
        /* Tyrian's music through its port's tyrian-music (OpenTyrian's player), which comes with it */
        snprintf(opl, sizeof opl, "%s/tyrian/tyrian-music", root);
        music_set_tyrian(access(opl, X_OK) == 0 ? opl : NULL);
        /* Homeworld's through its port's homeworld-music (the engine's decoder), which comes with it */
        snprintf(opl, sizeof opl, "%s/homeworld/homeworld-music", root);
        music_set_homeworld(access(opl, X_OK) == 0 ? opl : NULL);
    }
    for (int g = 0; g < NGAMES; g++)
        snprintf(mu_dirs[g], sizeof mu_dirs[g], "%s",
                 gs[g].data >= 0 && !ggone[g] && music_known(GAMES[g].id) ? gdata[g] : "");
    mu_gen = games_gen;
    atomic_store(&mu_scan, 1);
    pthread_t th;
    if (pthread_create(&th, NULL, mu_thread, NULL) == 0)
        pthread_detach(th);
    else
        atomic_store(&mu_scan, 0);
}

/* the list the thread made becomes the page's: the same game stays chosen */
static void mu_adopt(void)
{
    if (atomic_load(&mu_scan) != 2)
        return;
    int was = nmu > 0 && mu_gi < nmu ? mu[mu_gi].g : -1;
    for (int i = 0; i < nmu; i++)
        free(mu[i].t);
    memcpy(mu, mu_new, sizeof mu);
    nmu = nmu_new;
    mu_looked = 1;
    mu_gi = 0;
    for (int i = 0; i < nmu; i++)
        if (mu[i].g == was)
            mu_gi = i;
    if (mu_level == 1 && (nmu == 0 || mu[mu_gi].g != mu_lg))
        mu_level = 0;
    if (mu_level == 1 && mu_ti >= mu[mu_gi].n)
        mu_ti = mu[mu_gi].n - 1;
    atomic_store(&mu_scan, 0);
}

static int mu_active(void)
{
    int s = music_state();
    return np_g >= 0 && (s == MS_LOADING || s == MS_PLAYING || s == MS_PAUSED);
}

/* track ti of the list's game gi is the one the player has */
static int mu_is_np(int gi, int ti)
{
    if (np_g < 0 || gi >= nmu || mu[gi].g != np_g || ti >= mu[gi].n)
        return 0;
    const mtrack *a = &mu[gi].t[ti], *b = &np[np_i];
    return a->off == b->off && !strcmp(a->path, b->path);
}

/* the player's track; a MIDI one through Timidity gets the instruments first when they are not
 * there (0.22.2: the track that played stops, the download's panel, then this track) */
static void mu_start(void)
{
    if (np[np_i].midi && !np[np_i].opl && !ins_mode && !ins_off && ins_needed()) {
        music_stop();
        ins_first(INS_TRACK, -1);
        return;
    }
    music_start(&np[np_i], mu_cfg());
}

static void mu_play(int gi, int ti)
{
    free(np);
    np = malloc((size_t)mu[gi].n * sizeof *np);
    if (!np) {
        np_g = -1;
        return;
    }
    memcpy(np, mu[gi].t, (size_t)mu[gi].n * sizeof *np);
    np_n = mu[gi].n, np_i = ti, np_g = mu[gi].g, np_failed = 0;
    mu_start();
}

static void mu_stop(void)
{
    music_stop();
    np_g = -1;
}

/* each frame: the player's own work, the list from the thread, the next track after one ended */
static void mu_tick(void)
{
    music_tick();
    mu_adopt();
    if (np_g >= 0 && music_ended()) {
        np_i = (np_i + 1) % np_n;
        mu_start();
    }
    if (np_g >= 0 && music_state() == MS_FAILED && !np_failed) {
        np_failed = 1;
        say("Couldn't play this track");
    }
}

/* ---- the visualizer (the Music Player's Visualizer button) ----------------------------------------
 * projectM 2.2.1 (ports/projectm: its fixed-function renderer, Milkdrop 1's presets) fills the screen
 * and moves to the music that plays: libprojectM.so.2 beside the runtime, opened with dlopen at the
 * first time (Collection runs without it), its presets in pinedra/projectm/presets.tar (unpacked into
 * /tmp by the library: one file on the card, not 649 of a cluster each), shuffled, about 20
 * s each with hard cuts (a blend draws two presets at once). It draws in Collection's context, between
 * its frames' state saved and put back; the sound it hears is the player's (music_pcm, 512 frames a
 * frame). The ARM runs at the player's clock while it shows (Settings, General; 1000 MHz until one is
 * chosen; the driver's pnd_gl_cpu_set) and goes back to its clock when it closes; a TV that takes HLG goes into HDR while it shows (pnd_gl_hdr, the vivid way). Left and right another preset, up and down another track, A pauses, Start
 * stops, B back. What plays and the preset's name show at the bottom for eight seconds after it opens,
 * after a key and at a new track. */
static void *vis_lib, *vis_pm;
static void *(*v_create)(int, int, const char *, int, int, int, int);
static void (*v_pcm)(void *, const short *, int);
static void (*v_render)(void *);
static void (*v_step)(void *, int);
static int (*v_preset)(void *, char *, int);
static void (*v_destroy)(void *);
static int vis_on, vis_w, vis_h, vis_mhz_was, vis_np = -1, mu_btn;
static float t_vis = -10, t_vis_note = -10;

static int vis_load(void)
{
    if (vis_lib)
        return 1;
    if (!(vis_lib = dlopen("libprojectM.so.2", RTLD_NOW | RTLD_LOCAL))) {
        fprintf(stderr, "visualizer: %s\n", dlerror());
        return 0;
    }
    *(void **)&v_create = dlsym(vis_lib, "pmv_create");
    *(void **)&v_pcm = dlsym(vis_lib, "pmv_pcm");
    *(void **)&v_render = dlsym(vis_lib, "pmv_render");
    *(void **)&v_step = dlsym(vis_lib, "pmv_step");
    *(void **)&v_preset = dlsym(vis_lib, "pmv_preset");
    *(void **)&v_destroy = dlsym(vis_lib, "pmv_destroy");
    if (!v_create || !v_pcm || !v_render || !v_step || !v_preset || !v_destroy) {
        dlclose(vis_lib);
        vis_lib = NULL;
        return 0;
    }
    return 1;
}

/* HDR on HDMI through the driver (pnd_gl_hdr, driver 0.5.52; the PC's GL has no such call): the mode
 * it took, 0 none (a TV without HLG, an older driver) */
static int vis_hdr(int mode)
{
    int (*hdr)(int);
    *(void **)&hdr = dlsym(RTLD_DEFAULT, "pnd_gl_hdr");
    return hdr ? hdr(mode) : 0;
}

/* the ARM's clock through the driver (the PC's GL has no such call): set it (MHz), or ask (0) */
static int vis_clock(int set)
{
    int (*mhz)(void), (*put)(int);
    *(void **)&mhz = dlsym(RTLD_DEFAULT, "pnd_gl_cpu_mhz");
    *(void **)&put = dlsym(RTLD_DEFAULT, "pnd_gl_cpu_set");
    if (!mhz || !put)
        return 0;
    return set ? put(set) : mhz();
}

/* Its picture is Collection's own window, at Collection's size (always the same resolution): 1280 x 720
 * with Auto on HDMI, 640 x 480 on a CRT */
static void vis_open(void)
{
    if (!vis_load()) {
        say("The visualizer isn't installed");
        return;
    }
    if (vis_pm && (vis_w != ui_W || vis_h != ui_H)) {
        v_destroy(vis_pm);              /* another screen size since (Settings, Screen) */
        vis_pm = NULL;
    }
    if (!vis_pm) {
        /* the presets as one tar file (pmvis.cpp unpacks it into /tmp), or a folder of them */
        char presets[1100];
        snprintf(presets, sizeof presets, "%s/projectm/presets.tar", root);
        if (access(presets, R_OK) != 0)
            snprintf(presets, sizeof presets, "%s/projectm/presets", root);
        if (!(vis_pm = v_create(ui_W, ui_H, presets, 32, 24, 512, 20))) {
            say("The visualizer has no presets");
            return;
        }
        vis_w = ui_W, vis_h = ui_H;
    }
    /* the player's clock (Settings, General, 0.22.0), 1000 MHz until one is chosen */
    int want = cpu_chosen ? atoi(ASETTINGS[ASET_CPU].val[asetv[ASET_CPU]]) : 1000, m = vis_clock(0);
    vis_mhz_was = m > 0 && m != want ? m : 0;
    if (vis_mhz_was)
        vis_clock(want);
    /* HDR while it shows, where the TV takes HLG: the vivid way, BT.709's colours stretched into
     * BT.2020's; not for the rest of Collection */
    vis_hdr(2);
    vis_on = 1, t_vis = t_vis_note = now, vis_np = np_i;
}

static void vis_close(void)
{
    if (!vis_on)
        return;
    vis_on = 0;
    vis_hdr(0);                         /* the TV back to SDR */
    if (vis_mhz_was)
        vis_clock(vis_mhz_was);
    vis_mhz_was = 0;
    t_page = now;                       /* the page comes in again */
}

/* at the end, with the context still there */
static void vis_quit(void)
{
    vis_close();
    if (vis_pm)
        v_destroy(vis_pm);
    vis_pm = NULL;
}

static void vis_action(int a)
{
    int s = music_state();
    t_vis_note = now;
    if (a == A_BACK)
        vis_close();
    else if (a == A_LEFT || a == A_RIGHT)
        v_step(vis_pm, a == A_RIGHT ? 1 : -1);
    else if ((a == A_UP || a == A_DOWN) && np_g >= 0) {
        np_i = (np_i + (a == A_DOWN ? 1 : np_n - 1)) % np_n;
        np_failed = 0;
        mu_start();
    } else if (a == A_OK && (s == MS_PLAYING || s == MS_PAUSED))
        music_pause(s == MS_PLAYING);
    else if (a == A_PLAY && np_g >= 0)
        mu_stop();
}

static void mu_action(int a)
{
    int s = music_state();
    if (a == A_PLAY) {
        if (np_g >= 0)
            mu_stop();
        return;
    }
    if (mu_level == 0) {
        if (a == A_UP && mu_gi > 0)
            mu_gi--;
        else if (a == A_DOWN && mu_gi < nmu - 1)
            mu_gi++;
        else if ((a == A_OK || a == A_RIGHT) && mu_gi < nmu) {
            mu_level = 1, mu_lg = mu[mu_gi].g, mu_ti = 0, t_mu = now, mu_btn = 0;
            for (int i = 0; i < mu[mu_gi].n; i++)
                if (mu_is_np(mu_gi, i))
                    mu_ti = i;
            sm_mu = (float)mu_ti, mu_top = 0, sm_mutop = 0;
        } else if (a == A_LEFT || a == A_BACK)
            sfocus = 0;
        return;
    }
    if (mu_btn) {
        /* the Visualizer button, right of the list */
        if (a == A_LEFT || a == A_BACK || !mu_active())
            mu_btn = 0;
        else if (a == A_OK)
            vis_open();
        return;
    }
    if (a == A_RIGHT && mu_active())
        mu_btn = 1;
    else if (a == A_UP && mu_ti > 0)
        mu_ti--;
    else if (a == A_DOWN && mu_ti < mu[mu_gi].n - 1)
        mu_ti++;
    else if (a == A_OK && mu_is_np(mu_gi, mu_ti) && (s == MS_PLAYING || s == MS_PAUSED))
        music_pause(s == MS_PLAYING);
    else if (a == A_OK)
        mu_play(mu_gi, mu_ti);
    else if (a == A_LEFT || a == A_BACK) {
        mu_level = 0, t_mu = now, sm_mu = (float)mu_gi, mu_top = 0, sm_mutop = 0, mu_btn = 0;
    }
}

static void news_show(int unseen);
static int proc_open;                   /* Settings, CPU Activity, Processes shows (0.33.0: proc_dialog) */
static float t_proc;                    /* since when */
static int proc_btn(void);
static void proc_show(void);
static void news_close(void);
static void notes_show(int g);
static int clk_mode;
static void clk_action(int a);
static void clk_hints(float *x, float y);
static void clk_frame(void);
static int news_open, news_closing, nnb;
static float news_scroll;

/* A setting that is set on its own core (vr2_adjust_there): Collection ends as for a game's Launch, and the
 * daemon loads the core cores.txt names for WHAT ("DIR SCRIPT") and starts that program, which ends back here */
/* ---- Pinedra's own update (0.53.0) -------------------------------------------------------------------------
 * update_all updates Pinedra, and a player who does not run it never learns that a release is out. So Pinedra
 * Collection asks at its start, unless Check for updates is Off: pinedra_engine.py check reads update_all's
 * database (24 KB), the release's VERSIONS and its changelog, and writes nothing. A newer release than the
 * installed one gets a notice, once for a release (settings/update_seen), a mark at the Settings tab, and the
 * category Update there with what the release brings. The notice's button and the category's start the update:
 * pinedra_engine.py update, Pinedra's files as update_all would bring them to this card, in a window of its own
 * with the install window's ring. Then Pinedra Collection leaves and the daemon loads its core again (su_restart,
 * main): the new program on the new core, driver and daemon. Nothing is asked or downloaded while Pinedra
 * Collection does not run, and update_all stays what it was.
 * A card set up with the offline package has no entry of update_all's for Pinedra, where the database's address
 * is read from. There the check asks Pinedra's public database (the engine's "noentry"), the notice and the
 * category say that Update now also adds Pinedra to update_all, and the update writes the entry once its files
 * are in place (the engine's update --entry, with the games whose files are there): the card is one like any
 * other from then on. Later leaves it as it is. */
#define SU_ITEMS 12
static _Atomic int su_state;            /* the check: 0 not yet, 1 asked, 2 a newer release is out, 3 none, 4 no answer */
static _Atomic int su_noentry;          /* ... on a card without update_all's entry for Pinedra (an offline install) */
static char su_what[2200];              /* the engine's command for the update (su_begin) */
static int su_entry;                    /* the update wrote update_all's entry: "entry FILE" */
/* the release's changelog lines scroll where they do not all fit: how far, where they are drawn (it follows) and
 * the most, in the notice and in Settings, Update */
static float su_scroll, su_sm, su_most, sup_scroll, sup_sm, sup_most;
static char su_rel[16], su_title[200], su_item[SU_ITEMS][700];     /* the release and its changelog entry: the */
static int su_nitem;                                                /* thread's, until su_state is 2 */
static pthread_mutex_t su_mx = PTHREAD_MUTEX_INITIALIZER;
static pid_t su_pid;                    /* the engine at work (su_mx), for su_stop and su_cancel */
static _Atomic int su_term;             /* leaving: no engine is started any more */
static int su_auto;                     /* the notice and the restart by themselves (not in a demo's run) */
static int su_pending, su_btn, su_restart;      /* (su_mode, 1 the notice, 2 the update's window: by the categories) */
static _Atomic int su_run;              /* the update: 0 idle, 1 running, 2 done, 3 failed, 4 stopped, 5 nothing to do */
static _Atomic int su_phase, su_file, su_files;
static _Atomic long long su_done, su_total;
static char su_err[300];
static int su_got_files;                /* what it brought: "updated FILES BYTES" */
static long long su_got_bytes;
static float t_su, t_su_end = -1, su_gauge;

static int su_known(void) { return atomic_load(&su_state) == 2 && !atomic_load(&gl_off); }
static int su_busy(void) { return atomic_load(&su_run) == 1; }

/* the engine with WHAT, each of its lines given to LINE: its exit status, -1 when it could not be started, -2
 * when Pinedra Collection is leaving (exec: the shell becomes the engine, which the signals then reach) */
static int su_engine(const char *what, void (*line_fn)(const char *))
{
    char cmd[4600], line[1024];
    int fd[2], st = -1, term;
    pid_t pid = 0;
    snprintf(cmd, sizeof cmd, "PND_FAT='%s' exec python3 '%s/pinedra_engine.py' %s 2>&1", fat_base(), root, what);
    char *argv[] = { "sh", "-c", cmd, NULL };
    if (pipe2(fd, O_CLOEXEC) != 0)
        return -1;
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, fd[1], 1);
    pthread_mutex_lock(&su_mx);
    term = atomic_load(&su_term);
    if (!term && posix_spawn(&pid, "/bin/sh", &fa, NULL, argv, environ) != 0)
        pid = 0;
    su_pid = pid;
    pthread_mutex_unlock(&su_mx);
    posix_spawn_file_actions_destroy(&fa);
    close(fd[1]);
    FILE *f = pid ? fdopen(fd[0], "r") : NULL;
    if (!f)
        close(fd[0]);
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        line_fn(line);
    }
    if (f)
        fclose(f);
    pthread_mutex_lock(&su_mx);
    su_pid = 0;
    pthread_mutex_unlock(&su_mx);
    if (pid)
        waitpid(pid, &st, 0);
    return term ? -2 : pid && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static int suc_update, suc_current, suc_nodb, suc_noentry;      /* the check's lines (its thread's alone) */
static void su_check_line(const char *l)
{
    if (!strncmp(l, "update ", 7) && strlen(l + 7) < sizeof su_rel)
        snprintf(su_rel, sizeof su_rel, "%s", l + 7), suc_update = 1;
    else if (!strncmp(l, "title ", 6))
        snprintf(su_title, sizeof su_title, "%.*s", (int)sizeof su_title - 1, l + 6);
    else if (!strncmp(l, "item ", 5) && su_nitem < SU_ITEMS)
        snprintf(su_item[su_nitem++], sizeof su_item[0], "%.*s", (int)sizeof su_item[0] - 1, l + 5);
    else if (!strcmp(l, "current"))
        suc_current = 1;
    else if (!strcmp(l, "noentry"))
        suc_noentry = 1;                /* an offline install: the public database was asked */
    else if (!strncmp(l, "error no database", 17))
        suc_nodb = 1;                   /* an entry that names no address */
}

static void *su_check_thread(void *arg)
{
    (void)arg;
    for (int tries = 0; tries < 5; tries++) {
        /* Check for updates Off: nothing is asked (as gl_thread); turned on later, then */
        while (atomic_load(&gl_off) && !atomic_load(&su_term))
            sleep(1);
        suc_update = suc_current = suc_nodb = suc_noentry = 0, su_nitem = 0, su_title[0] = 0;
        atomic_store(&su_state, 1);
        int st = su_engine("check", su_check_line);
        if (st == 0 && suc_update) {
            atomic_store(&su_noentry, suc_noentry);
            atomic_store(&su_state, 2);
            return NULL;
        }
        if ((st == 0 && suc_current) || suc_nodb || st == -2)
            break;
        /* no answer: a MiSTer just switched on may have no network or no clock yet (gl_thread). Again in a
         * minute, five times in all */
        for (int k = 0; k < 60 && !atomic_load(&su_term); k++)
            sleep(1);
        if (tries == 4) {
            atomic_store(&su_state, 4);
            return NULL;
        }
    }
    atomic_store(&su_state, 3);
    return NULL;
}

static int suu_ok, suu_stopped, suu_current;    /* the update's lines (its thread's alone) */
static void su_update_line(const char *l)
{
    int a, b;
    long long c, d;
    if (sscanf(l, "files %d %d %lld %lld", &a, &b, &c, &d) == 4)
        atomic_store(&su_file, a), atomic_store(&su_files, b), atomic_store(&su_done, c), atomic_store(&su_total, d);
    else if (sscanf(l, "phase %d", &a) == 1)    /* (a new step: its own count, from the start) */
        atomic_store(&su_file, 0), atomic_store(&su_files, 0), atomic_store(&su_done, 0), atomic_store(&su_total, 0),
        atomic_store(&su_phase, a);
    else if (sscanf(l, "updated %d %lld", &a, &c) == 2)
        su_got_files = a, su_got_bytes = c;
    else if (!strncmp(l, "entry ", 6))
        su_entry = 1;
    else if (!strcmp(l, "ok"))
        suu_ok = 1;
    else if (!strcmp(l, "stopped"))
        suu_stopped = 1;
    else if (!strcmp(l, "current"))
        suu_current = 1;
    else if (!strncmp(l, "error ", 6))
        snprintf(su_err, sizeof su_err, "%.290s", l + 6);
}

static void *su_update_thread(void *arg)
{
    (void)arg;
    suu_ok = suu_stopped = suu_current = 0;
    int st = su_engine(su_what, su_update_line);
    if (st == -1 && !su_err[0])
        snprintf(su_err, sizeof su_err, "could not start the update");
    atomic_store(&su_run, suu_stopped || st == -2 ? 4 : st == 0 && suu_ok ? suu_current ? 5 : 2 : 3);
    return NULL;
}

/* the update, in its window */
static void su_begin(void)
{
    if (su_busy() || !su_known() || t_exit >= 0)
        return;
    su_mode = 2, su_btn = 0, t_su = now, t_su_end = -1, su_gauge = 0;
    su_err[0] = 0, su_got_files = 0, su_got_bytes = 0, su_entry = 0;
    if (atomic_load(&su_noentry)) {
        /* an offline install: from Pinedra's public database, Pinedra's files and those of the games that are
         * there, and update_all's entry written once they are in place */
        char dirs[2048];
        filter_dirs(dirs, sizeof dirs);
        snprintf(su_what, sizeof su_what, "update --entry%s", dirs);
    } else
        snprintf(su_what, sizeof su_what, "update");
    atomic_store(&su_phase, 0), atomic_store(&su_file, 0), atomic_store(&su_files, 0);
    atomic_store(&su_done, 0), atomic_store(&su_total, 0);
    atomic_store(&su_run, 1);
    pthread_t th;
    if (pthread_create(&th, NULL, su_update_thread, NULL) == 0)
        pthread_detach(th);
    else {
        snprintf(su_err, sizeof su_err, "could not start the update");
        atomic_store(&su_run, 3);
    }
}

/* B while it looks at the files or downloads: the engine ends with nothing changed ("stopped") */
static void su_cancel(void)
{
    pthread_mutex_lock(&su_mx);
    if (su_pid > 0)
        kill(su_pid, SIGTERM);
    pthread_mutex_unlock(&su_mx);
}

/* leaving: the question to the database ends at once, an update before its files are put in place; one that is
 * putting them in place goes on to its end (the loop's end waits for it, su_busy) */
static void su_stop(void)
{
    if (atomic_exchange(&su_term, 1))
        return;
    su_cancel();
}

/* the notice was shown for this release: settings/update_seen holds its name */
static int su_seen(void)
{
    char p[1100], line[32] = "";
    snprintf(p, sizeof p, "%s/settings/update_seen", root);
    FILE *f = fopen(p, "r");
    if (f) {
        if (!fgets(line, sizeof line, f))
            line[0] = 0;
        fclose(f);
    }
    line[strcspn(line, "\r\n")] = 0;
    return !strcmp(line, su_rel);
}
static void su_seen_write(void)
{
    char p[1100];
    snprintf(p, sizeof p, "%s/settings/update_seen", root);
    FILE *f = fopen(p, "w");
    if (f) {
        fprintf(f, "%s\n", su_rel);
        fclose(f);
    }
}

static void su_close(void)
{
    su_mode = 0;
    atomic_store(&su_run, 0);
}

static void su_action(int a)
{
    int ok = a == A_OK || a == A_PLAY;
    if (su_mode == 1) {
        /* (the notice comes by itself: a button pressed for the page under it, in its first moment, is not its) */
        if (now - t_su < 0.7f)
            return;
        if (a == A_LEFT || a == A_RIGHT)
            su_btn = a == A_RIGHT;
        else if (a == A_UP || a == A_DOWN)
            su_scroll = fminf(fmaxf(su_scroll + (a == A_UP ? -3 : 3) * ui_line_height(F_BODY), 0), su_most);
        else if (a == A_BACK || (ok && su_btn == 1))
            su_mode = 0;
        else if (ok)
            su_begin();
        return;
    }
    int st = atomic_load(&su_run);
    if (st == 1) {
        if (a == A_BACK && atomic_load(&su_phase) < 3)
            su_cancel();
    } else if (st == 2) {
        if (ok && !su_restart)          /* (it starts again by itself after a moment: su_frame) */
            su_restart = 1, t_exit = now;
    } else if (st == 3) {
        if (a == A_LEFT || a == A_RIGHT)
            su_btn = a == A_RIGHT;
        else if (a == A_BACK || (ok && su_btn == 1))
            su_close();
        else if (ok)
            su_begin();
    } else if (ok || a == A_BACK)
        su_close();
}

static void tool_start(const char *what)
{
    tool_next = what;
    t_exit = now;
}

static void action(int a)
{
    if (t_exit >= 0)
        return;
    if (party) {
        party = 0;
        return;
    }
    if (vis_on) {
        vis_action(a);
        return;
    }
    if (err_mode) {
        if (a == A_LEFT || a == A_UP)
            err_btn = 0;
        else if (a == A_RIGHT || a == A_DOWN)
            err_btn = 1;
        else if (a == A_BACK || ((a == A_OK || a == A_PLAY) && err_btn == 0))
            t_exit = now, quit_code = 0;
        else if (a == A_OK)
            report_start();
        return;
    }
    if (su_mode) {
        su_action(a);
        return;
    }
    if (ins_mode) {
        /* the instruments' download ends by itself; after a failure A (or B) goes on without them */
        if (atomic_load(&ins_state) == 3 && (a == A_OK || a == A_PLAY || a == A_BACK)) {
            ins_mode = 0, ins_off = 1;
            atomic_store(&ins_state, 0);
            ins_go_on();
        }
        return;
    }
    if (proc_open) {
        if (a == A_OK || a == A_BACK || a == A_PLAY)
            proc_open = 0;
        return;
    }
    if (news_open) {
        if (news_closing)
            return;                         /* rolling up */
        float step = ui_line_height(F_BODY) * 3.9f, screen = ui_h * 0.5f;
        if (a == A_UP || a == A_DOWN)
            news_scroll += a == A_UP ? -step : step;
        else if (a == A_LEFT || a == A_RIGHT)
            news_scroll += a == A_LEFT ? -screen : screen;
        else if (a == A_OK || a == A_BACK || a == A_PLAY)
            news_close();
        return;
    }
    if (clk_mode) {
        clk_action(a);
        return;
    }
    if (keep_open) {
        if (keep_closing)
            return;                         /* fading out */
        if (a == A_OK || a == A_PLAY)
            keep_closing = 1, t_keep_close = now;
        else if (a == A_BACK)
            keep_back();
        return;
    }
    if (eng_g >= 0) {
        if (atomic_load(&eng_state) == 3 && (a == A_OK || a == A_BACK || a == A_PLAY)) {
            if (dlg == eng_g)
                dlg_close();                /* the install window with it: Launch on the game's page tries again */
            eng_g = -1, atomic_store(&eng_state, 0);
        }
        return;                             /* installing: it ends by itself */
    }
    if (mv_g >= 0) {
        int st = atomic_load(&mv.state);
        if (st == 1)
            return;                         /* moving: it ends by itself */
        if (st >= 2) {
            if (a == A_OK || a == A_BACK || a == A_PLAY)
                mv_g = -1;
            return;
        }
        if (a == A_UP && mv_sel > 0)
            mv_sel--;
        else if (a == A_DOWN && mv_sel < nstores - 1)
            mv_sel++;
        else if (a == A_BACK)
            mv_g = -1;
        else if (a == A_OK && nstores > 0) {
            const char *why = mv_refuse(mv_g, mv_sel);
            if (why) {
                char m[128];
                snprintf(m, sizeof m, "Can't move there: %s", why);
                say(m);
            } else
                mv_start();
        }
        return;
    }
    if (del_g >= 0) {
        int st = atomic_load(&del.state);
        if (st == 3)
            return;                         /* deleting: it ends by itself */
        if (st >= 4) {
            if (a == A_OK || a == A_BACK || a == A_PLAY)
                del_g = -1;
            return;
        }
        if (a == A_LEFT || a == A_RIGHT)
            del_btn = a == A_RIGHT;
        else if (a == A_BACK || (a == A_OK && !del_btn))
            del_g = -1;                     /* (a count still running ends by itself) */
        else if (a == A_OK && st == 2)
            del_start();
        return;
    }
    if (ini_g >= 0) {
        /* gibletto's ports: Back, or Add (MiSTer.ini's section with his setup) */
        int ok = a == A_OK || a == A_PLAY;
        if (a == A_LEFT || a == A_RIGHT)
            ini_btn = a == A_LEFT ? 1 : 2;
        else if (a == A_BACK || (ok && ini_btn == 1))
            dlg_close(), ini_g = -1;    /* (the install window behind it too: the port is not installed) */
        else if (ok) {
            int g = ini_g;
            ini_yes[g] = 1, ini_g = -1;
            eng_start(g, ini_next);
        }
        return;
    }
    if (upd_g >= 0) {
        /* the update's popup: Launch, or Release Notes (the popup stays under them); Back closes it */
        int ok = a == A_OK || a == A_PLAY, notes = gl_of(upd_g) && gl_of(upd_g)->notes;
        if ((a == A_LEFT || a == A_RIGHT) && notes)
            upd_btn = a == A_LEFT ? 0 : 1;
        else if (a == A_BACK)
            upd_g = -1;
        else if (ok && upd_btn == 1 && notes)
            notes_show(upd_g);
        else if (ok) {
            int g = upd_g;
            upd_g = -1;
            play(g);
        }
        return;
    }
    if (warn_g >= 0) {
        int ok = a == A_OK || a == A_PLAY;
        if (a == A_UP && warn_btn)
            warn_prev = warn_btn, warn_btn = 0;
        else if (a == A_DOWN && !warn_btn)
            warn_btn = warn_prev;
        else if ((a == A_LEFT || a == A_RIGHT) && warn_btn)
            warn_btn = a == A_LEFT ? 1 : 2;
        else if (ok && !warn_btn)
            warn_check = !warn_check;
        else if (a == A_BACK || ok) {
            int g = warn_g;
            if (warn_check) {               /* closed either way: off, the Settings page's row */
                csetv[CSET_WARN] = 1;
                save_file("config", "Pinedra Collection", CSETTINGS, NCSET, csetv);
                say("Size warning off (turn it back on in Settings)");
            }
            warn_g = -1;
            if (ok && warn_btn == 2)
                play_now(g);
        }
        return;
    }
    if (dlg >= 0) {
        if (pk.open) {                      /* the Language row's menu */
            pk_action(a);
            return;
        }
        int st = atomic_load(&iprog.state);
        if (st == 1)
            return;                         /* running: it finishes by itself */
        if (st == 2) {
            int g = dlg;
            if (a == A_OK || a == A_PLAY) {
                dlg_close();
                play_now(g);
            } else if (a == A_BACK) {
                dlg_close();
            }
            return;
        }
        if (a == A_BACK)
            dlg_close();
        else if (dlg_demo && (a == A_OK || a == A_PLAY)) {
            if (st == 0)
                install_demo_start(&plan, root, GAMES[dlg].id, GAMES[dlg].dir, now);
            else
                atomic_store(&iprog.state, 0), t_done = -1, gauge = 0;   /* failed: the page again */
        } else if ((a == A_UP || a == A_DOWN) && dlg_most > 0)
            dlg_scroll += (a == A_UP ? -DESC_STEP : DESC_STEP) * ui_line_height(F_BODY);
        else if (dlg_wait)
            ;                               /* still looking */
        else if (dlg_ps1_launch && st == 0) {
            int can_import = ps1_media_in_plan(&plan) && !plan.ps1_multiple;
            if (a == A_LEFT || a == A_RIGHT)
                dlg_ps1_choice = a == A_RIGHT && can_import;
            else if (a == A_OK || a == A_PLAY) {
                if (dlg_ps1_choice && can_import)
                    install_start(&plan, root, now);
                else {
                    int g = dlg;
                    dlg_close();
                    play_now(g);
                }
            }
        }
        else if (dlg_rescan)
            ;                               /* a language was taken: the plan comes anew */
        else if ((a == A_UP || a == A_DOWN) && st == 0 && plan.nlang > 1)
            dlg_row = a == A_UP;            /* the Language row above the button */
        else if (a == A_OK && st == 0 && plan.nlang > 1 && dlg_row == 1)
            pk_open_lang();
        else if ((a == A_OK || a == A_PLAY) && st == 0 && plan.complete && (plan.nfiles || *plan.ps1_image)) {
            install_start(&plan, root, now);
        }
        else if (a == A_OK || a == A_PLAY) {
            atomic_store(&iprog.state, 0);  /* look again */
            dlg_look();
            t_dlg = now;
        }
        return;
    }
    if (pk.open) {
        pk_action(a);
        return;
    }
    if (a == A_PREV || a == A_NEXT) {
        set_page(page + (a == A_NEXT ? 1 : -1));
        return;
    }
    if (page == PG_SETTINGS && sfocus && scat == SCAT_MUSIC) {
        mu_action(a);
        return;
    }
    if (page == PG_SETTINGS && sfocus && scat == SCAT_UPDATE && a != A_BACK) {
        /* the release that is out: its button, its lines scrolled, and back to the categories (a screen on its
         * side: up from the lines' top) */
        if (a == A_OK || a == A_PLAY)
            su_begin();
        else if ((a == A_UP || a == A_DOWN) && !(a == A_UP && tate && sup_scroll <= 0))
            sup_scroll = fminf(fmaxf(sup_scroll + (a == A_UP ? -3 : 3) * ui_line_height(F_BODY), 0), sup_most);
        else if ((a == A_LEFT && !tate) || (a == A_UP && tate))
            sfocus = 0;
        return;
    }
    if (page == PG_SETTINGS && sfocus && scat == SCAT_THEMES && a != A_BACK) {
        /* the themes' list: going up and down it takes the theme, at once and for good */
        int n = themes_shown(), to = sidx + (a == A_DOWN) - (a == A_UP);
        if (a == A_LEFT)
            sfocus = 0;
        else if ((to != sidx && to >= 0 && to < n) || (a == A_OK && csetv[CSET_THEME] != sidx)) {
            /* (A: the one the focus is on, where a hidden theme is in use and no move has taken one yet) */
            to = a == A_OK ? sidx : to;
            sidx = csetv[CSET_THEME] = to;
            ui_theme_set(CSETTINGS[CSET_THEME].val[to]);
            if (!save_file("config", "Pinedra Collection", CSETTINGS, NCSET, csetv))
                say("Couldn't save the settings");
        }
        return;
    }
    if (a == A_BACK && page == PG_SETTINGS && sfocus) {
        sfocus = 0;
        return;
    }
    /* Config is never left from inside: another core is loaded the usual way, from
     * MiSTer's OSD; Back from another page goes to the Games page */
    if (a == A_BACK && (page != PG_GAMES || gmode == 0)) {
        if (page != PG_GAMES)
            set_page(PG_GAMES);
        return;
    }
    if (page == PG_GUIDE) {
        float step = ui_line_height(F_BODY) * 3.9f, screen = ui_h * 0.6f;    /* about the page's height */
        if (a == A_UP || a == A_DOWN)
            guide_scroll += a == A_UP ? -step : step;
        else if (a == A_LEFT || a == A_RIGHT)
            guide_scroll += a == A_LEFT ? -screen : screen;
        return;
    }
    if (page == PG_SETTINGS && !sfocus) {
        /* the categories: up and down, right or A into the rows. On a screen on its side they stand in a line:
         * left and right, down or A into the rows */
        int prev = tate ? A_LEFT : A_UP, next = tate ? A_RIGHT : A_DOWN, in = tate ? A_DOWN : A_RIGHT;
        if (a == prev && scat > 0)
            scat--, t_scat = now, s_top = 0, sm_stop = 0;
        else if (a == next && scat < nscat() - 1)
            scat++, t_scat = now, s_top = 0, sm_stop = 0;
        else if (a == in || a == A_OK)
            sfocus = 1, sidx = 0, sm_row = 0, s_top = 0, sm_stop = 0;
        else if (a == A_PLAY && scat == SCAT_MUSIC && np_g >= 0)
            mu_stop();
        if (sfocus && scat == SCAT_THEMES)      /* in at the theme in use (a hidden one: at the first) */
            sm_row = (float)(sidx = csetv[CSET_THEME] < themes_shown() ? csetv[CSET_THEME] : 0);
        if (sfocus && scat == SCAT_MUSIC)
            mu_level = 0, sm_mu = (float)mu_gi, t_mu = now, mu_btn = 0;
        crow = scat_row(scat, sfocus ? sidx : 0);
        return;
    }
    if (page == PG_SETTINGS) {
        int n = scat_n(scat), last = n - 1 + (scat == SCAT_BG);    /* (CPU Activity: its button after the rows) */
        if (a == A_UP && sidx > 0)
            sidx--;
        else if (a == A_UP && tate)
            sfocus = 0;                 /* (a screen on its side: up from the first row, back to the categories) */
        else if (a == A_DOWN && sidx < last)
            sidx++;
        else if (a == A_OK && proc_btn())
            proc_show();
        else if (a == A_OK && crow == VR2W_ROW)
            tool_start("vr2core adjust");       /* set on its own core, not from a list here */
        else if (a == A_OK && crow == CSET_ARCADE)
            arc_open();                 /* the question, not a list */
        else if (a == A_OK)
            pk_open_set(crow);
        else if (a == A_LEFT && !tate)
            sfocus = 0;                 /* back to the categories, on the left */
        crow = scat_row(scat, sfocus ? (sidx < n ? sidx : n - 1) : 0);
        return;
    }
    if (page == PG_SYSTEM && a == A_OK)
        report_start();
    if (page == PG_ABOUT && a == A_OK)
        news_show(0);
    if (page == PG_GAMES && gmode == 0 && a == A_VIEW) {
        /* all games or only the installed ones, kept for the next start */
        view_v[0] = !view_v[0];
        save_file("view", "Pinedra Collection's games page", VSETTINGS, 1, view_v);
        shown_build();
        t_sel = now;
        say(view_v[0] ? "Showing installed only" : "Showing all");
        return;
    }
    if (page != PG_GAMES || nshown == 0)
        return;
    int g = shown[sel];
    if (gmode == 0) {
        /* the pictures: left and right in reading order, up and down a row */
        grid_geo G;
        grid_layout(&G);
        int was = sel, c = G.cols;
        if (a == A_LEFT && sel > 0)
            sel--;
        else if (a == A_RIGHT && sel < nshown - 1)
            sel++;
        else if (a == A_UP && sel - c >= 0)
            sel -= c;
        else if (a == A_DOWN && sel + c < nshown)
            sel += c;
        else if (a == A_DOWN && sel / c < (nshown - 1) / c)
            sel = nshown - 1;           /* the last row, shorter: its last picture */
        else if (a == A_OK) {
            gmode = 1, gbtn = 0, sm_btn = 0, sm_set = 0;
            g_open(1);
            tv_ask();                   /* the TV as it is now, for Frame rate */
        } else if (a == A_PLAY)
            play(g);
        if (sel != was)
            t_sel = now;
        return;
    }
    if (gmode == 1) {
        /* the game's page: Launch (or an install), Update (gibletto's newer release: main_newer) and Settings */
        int upd = main_newer(g);
        if (gbtn == 2 && !upd)
            gbtn = 0;
        if (a == A_LEFT)
            gbtn = gbtn == 1 && upd ? 2 : 0;
        else if (a == A_RIGHT && gbtn == 0)
            gbtn = upd ? 2 : 1;
        else if (a == A_RIGHT && gbtn == 2)
            gbtn = 1;
        else if (gbtn == 1 && (a == A_OK || a == A_RIGHT))
            gmode = 2, row = 0, sm_row = 0, fbtn = 0, pw_tab = 0;
        else if (gbtn == 2 && a == A_OK)
            eng_start(g, ENG_UPDATE);   /* his release and his setup (main_setup), the game not started */
        else if (a == A_OK || a == A_PLAY)
            play(g);                    /* also opens the install dialog of a game without its files */
        else if ((a == A_UP || a == A_DOWN) && desc_most > 0)
            desc_scroll += (a == A_UP ? -DESC_STEP : DESC_STEP) * ui_line_height(F_BODY);
        else if (a == A_BACK) {
            gmode = 0;
            shown_build();              /* (a game the view leaves out once its page is closed) */
            g_open(0);
            t_sel = now + OPEN_TIME;    /* the light over it once it has landed */
        }
        return;
    }
    /* its settings */
    int advanced = pw_game(g) && pw_tab;
    if (pw_game(g)) {
        int k = set_at(g, row);
        if ((a == A_OK && k == SET_PW_PANEL) || (advanced && (a == A_BACK || a == A_LEFT))) {
            pw_tab = !pw_tab;
            row = 0;
            while (row < nset(g) && set_at(g, row) != SET_PW_PANEL)
                row++;
            sm_row = (float)row;
            fbtn = 0;
            return;
        }
        if (a == A_OK && k == SET_PW_RESET) {
            for (int s = SET_PW_SIZE; s <= SET_PW_CAMERA; s++)
                setv[g][s] = SETTINGS[s].def;
            say(save_game(g) ? "Defaults restored" : "Couldn't save the settings");
            return;
        }
    }
    int nr = advanced ? nset(g) : row_files(g) + 1;
    if (a == A_UP && row > 0)
        row--, fbtn = 0;
    else if (a == A_DOWN && row < nr - 1)
        row++, fbtn = 0;
    else if (a == A_RIGHT && row == row_files(g) && !no_move(g))
        fbtn = 1;                       /* Game files' two buttons: Move, Delete */
    else if (a == A_LEFT && row == row_files(g) && fbtn)
        fbtn = 0;
    else if (a == A_BACK || a == A_LEFT)
        gmode = 1, gbtn = 1, fbtn = 0;  /* back to Settings, on the left */
    else if (a == A_OK && row == row_install(g))
        dlg_open(g);
    else if (a == A_OK && row == row_files(g) && fbtn)
        del_open(g);
    else if (a == A_OK && row == row_files(g) && no_move(g))
        say("Its files stay where its author's setup put them");     /* ports with their own MiSTer main */
    else if (a == A_OK && row == row_files(g))
        mv_open(g);
    else if (a == A_PLAY)
        play(g);
    else if (row < nset(g) && a == A_OK)
        pk_open_game(g, row);
}

/* ---- the layout ---------------------------------------------------------------------------- */

/* 1280 x 720 and larger: the full layout; 640 x 480 (800 x 600 units): compact */
static int compact;
/* A screen on its side (Screen orientation, ui_turn): the space is 600 units wide and 800 or more tall. The
 * compact layout's sizes, and what stands side by side on a wide screen stands one above the other: the pages'
 * names in a line of their own under the title, a game's page (the picture and the name, the buttons, then the
 * description across the screen), the settings (the categories in a line, their rows under it) */
static int tate;
#define TATE_TABS 40                    /* the line of the pages' names */
static float M, TOP, BOTTOM, FOOT, HEAD_Y;

static void layout(void)
{
    compact = ui_w < 1000 || ui_h < 700;   /* 960 x 540 too: 600 units high, the full layout's are 720 */
    tate = ui_turn != 0;
    M = compact ? 26 : 48;
    HEAD_Y = compact ? 0.8f : 1;            /* the header's height, relative */
    TOP = (compact ? 98 : 122) + (tate ? TATE_TABS : 0);
    BOTTOM = ui_h - (compact ? 54 : 70);
    FOOT = ui_h - (compact ? 40 : 44);
}

static float sm(float cur, float target, float dt, float rate)
{
    return cur + (target - cur) * (1 - expf(-dt * rate));
}

/* the cue for keyboard and controller focus: an outline, a light around it, a row's marker at the
 * left (a button has none: on its yellow it filled the gap to the outline, a yellow block) */
static void focus_box(float x, float y, float w, float h, float a, int marker)
{
    float p = 0.75f + 0.25f * sinf(now * 4.2f);
    blend_add();
    ui_halo(x, y, w, h, 14, C(P_ACCENT, 0.22f * p * a));
    blend_alpha();
    ui_rect_outline(x, y, w, h, 2.5f, C(P_ACCENT, a));
    if (marker)
        ui_rect(x - 1, y + 10, 5, h - 20, C(P_ACCENT, a));
}

static void panel(float x, float y, float w, float h, float a)
{
    ui_rect(x, y, w, h, C(P_PANEL, 0.86f * a));
    /* at least 2 pixels: a 1-pixel line flickers on an interlaced CRT */
    ui_rect_outline(x, y, w, h, fmaxf(1.2f, 2 / ui_px), C(P_TEXT, 0.16f * a));
}

/* ---- the input the hints name ----------------------------------------------------------------- */

/* the hints name the keyboard's keys (without a setting) or the controller's buttons, whichever
 * was used last, kept for the next start (settings/input.cfg); a change turns the hints over one
 * after the other, from the upper left (the header's LB first, then RB, then the footer's from the
 * left: their order of drawing), each 10 ms after the one before */
static const setting ISETTINGS[] = {
    { "Input", "input", NULL, 2, 0, { "Keyboard", "Controller" }, { "keys", "pad" } },
};
static int input_v[1];                  /* 1: the controller */
static float t_input = -10;             /* when it changed */
static int ind_n;                       /* the hints drawn so far in this frame */

static void use_input(int pad)
{
    if (input_v[0] == pad)
        return;
    input_v[0] = pad;
    t_input = now;
    save_file("input", "Pinedra Collection's input", ISETTINGS, 1, input_v);
}

/* a hint's name for an input: the controller's button, or the key that does the same (key_action);
 * the arrows (Left Right, Up Down) are the d-pad's and the keyboard's names alike */
static const char *key_name(const char *button, int pad)
{
    static const char *keys[][2] = { { "A", "Enter" }, { "B", "Esc" }, { "Start", "P" }, { "LB RB", "Q E" },
                                     { "LB", "Q" }, { "RB", "E" }, { "Y", "F" } };
    if (!pad)
        for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++)
            if (!strcmp(button, keys[i][0]))
                return keys[i][1];
    return button;
}

/* the next hint's turn: 0 not begun (the input before), 1 done, between them its progress (0.36 s) */
static float turn_of(void)
{
    float p = (now - t_input - 0.010f * ind_n++) / 0.36f;
    return p < 0 ? 0 : p > 1 ? 1 : p;
}

/* a hint's key box, turned over about its middle while the input changes (turn_of): the old input's name
 * until it stands edge-on, then the new one's, its side turning away darker and the near one lit yellow;
 * its width goes from the old name's to the new's, so that what follows slides. style 0: a white box (the
 * footer's until 0.20.0), 2: a faint outline (the header's LB and RB, and the footer's since 0.20.0, as the
 * tabs' at the top); right: x is its right edge. Returns the width taken */
static float key_box(float x, float y, const char *button, int style, int right)
{
    int pad = input_v[0];
    float p = turn_of();
    const char *old = key_name(button, !pad), *cur = key_name(button, pad);
    float room = style ? 22 : 16, h = style ? 26 : 24;
    float w0 = ui_text_width(F_SMALL, old) + room, w1 = ui_text_width(F_SMALL, cur) + room;
    float w = w0 + (w1 - w0) * p * p * (3 - 2 * p);
    if (right)
        x -= w;
    float ang = p * 3.14159265f, k = sinf(ang);
    int first = ang < 1.5707963f;
    float bw = first ? w0 : w1, bx = x + (w - bw) / 2, cx = x + w / 2;
    if (k > 0.001f) {
        vb_flush();
        glPushMatrix();
        glTranslatef(cx, 0, 0);
        glScalef(fmaxf(fabsf(cosf(ang)), 0.02f), 1, 1);
        glTranslatef(-cx, 0, 0);
    }
    col edge = C(P_ACCENT, 1);
    if (style == 0) {
        col base = C(P_BUTTON, 0.9f), lit = mixcol(base, edge, k), dim = mixcol(base, C(P_BACKGROUND, 1), 0.45f * k);
        col l = first ? lit : dim, r = first ? dim : lit;
        ui_rect4(bx, y, bw, h, l, r, r, l);
        ui_text(F_SMALL, bx + bw / 2, y + 3, first ? old : cur, C(P_ON_BUTTON, 1), 1);
    } else {
        ui_rect_outline(bx, y, bw, h, 1.5f, mixcol(C(P_TEXT, 0.3f), edge, k));
        ui_text(F_SMALL, bx + bw / 2, y + 4, first ? old : cur, mixcol(C(P_TEXT, 0.5f), edge, k), 1);
    }
    if (k > 0.001f) {
        vb_flush();
        glPopMatrix();
    }
    return w;
}

static float chip(float x, float y, const char *s, int style, float a, int right)
{
    /* style 0: a white fill (ready), 1: a yellow outline (a demo, files to install), 2: faint, 3: the yellow
     * outline on a dark fill (UPDATING, which lies over the picture of a game that is installed) */
    float w = ui_text_width(F_SMALL, s) + 22, h = 26;
    if (right)
        x -= w;
    if (style == 3) {
        ui_rect(x, y, w, h, C(P_BACKGROUND, 0.82f * a));
        style = 1;
    }
    if (style == 0) {
        ui_rect(x, y, w, h, C(P_BUTTON, 0.92f * a));
        ui_text(F_SMALL, x + w / 2, y + 4, s, C(P_ON_BUTTON, a), 1);
    } else {
        ui_rect_outline(x, y, w, h, 1.5f, C(style == 1 ? P_ACCENT : P_TEXT, (style == 1 ? 0.9f : 0.3f) * a));
        ui_text(F_SMALL, x + w / 2, y + 4, s, C(style == 1 ? P_ACCENT : P_TEXT, (style == 1 ? 1 : 0.5f) * a), 1);
    }
    return w;
}

/* a setting's row: its label, its value in a box (a mark beside it when focused) */
static int row_leaves;                  /* the row drawn next: A does not open a list, it starts another core */
static void setting_row(float x, float y, float w, float h, const char *label, const char *value, int focused,
                        float pop, float a)
{
    ui_text(F_ROW, x + 14, y + (h - ui_line_height(F_ROW)) / 2 - 1, label, C(P_TEXT, a), 0);
    /* a value too wide to stay clear of the label (a resolution with its shape at 640 x 480): less
     * room around its text, then the box further right */
    float tw = ui_text_width(F_SMALL, value), room = w - 34 - 14 - ui_text_width(F_ROW, label) - 12 - 16;
    float cw = tw + fminf(26, fmaxf(12, room - tw)), ch = h < 30 ? h - 2 : 28;
    float cx = x + w - 34 + fminf(14, fmaxf(0, cw - room)) - cw, cy = y + (h - ch) / 2;
    float pw = cw * pop, ph = ch * pop;
    ui_rect(cx + cw / 2 - pw / 2, cy + ch / 2 - ph / 2, pw, ph, C(P_BUTTON, 0.92f * a));
    ui_text(F_SMALL, cx + cw / 2, cy + 5 + (ch - 28) / 2, value, C(P_ON_BUTTON, a), 1);
    if (focused) {
        /* its menu's mark, pointing down: A opens the list there (picker); to the right for a row that A leaves
         * Collection for (row_leaves: a setting made on its own core) */
        float my = y + h / 2, rx = cx + cw + 6;
        vbox_x = cx, vbox_y = cy, vbox_w = cw, vbox_h = ch;
        if (row_leaves)
            ui_tri(rx + 3, my - 6, rx + 3, my + 6, rx + 11, my, C(P_ACCENT, a));
        else if (!pk.open)
            ui_tri(rx, my - 4, rx + 14, my - 4, rx + 7, my + 4, C(P_ACCENT, a));
    }
}

/* the mark of a release that is out: a disc in the accent's colour with "!" in it, its light breathing */
static void su_badge(float cx, float cy, float r, float a)
{
    float k = 0.5f + 0.5f * sinf(now * 3.2f);
    blend_add();
    ui_halo(cx - r * 0.6f, cy - r * 0.6f, r * 1.2f, r * 1.2f, r * (1.1f + 0.5f * k), C(P_ACCENT, (0.16f + 0.20f * k) * a));
    blend_alpha();
    ui_disc(cx, cy, r, C(P_ACCENT, a));
    ui_rect(cx - r * 0.15f, cy - r * 0.60f, r * 0.30f, r * 0.74f, C(P_BACKGROUND, a));
    ui_rect(cx - r * 0.15f, cy + r * 0.32f, r * 0.30f, r * 0.30f, C(P_BACKGROUND, a));
}

/* the pages' names, right-aligned (before the RB chip, which the compact layout leaves out) */
static int tab_f = -1;                  /* the names' size: tabs_layout's choice */
static int tab_font(void) { return tab_f >= 0 ? tab_f : compact ? F_BODY : F_ROW; }

/* right-aligned; where they would reach the title (six pages at 640 x 480) closer together, then
 * a size smaller */
static void tabs_layout(float *xs, float *ws)
{
    int tf = compact ? F_HEAD : F_TITLE;
    if (tate) {
        /* in a line of their own, from edge to edge */
        float sum = 0, x = M;
        tab_f = F_BODY;
        for (int i = 0; i < NPAGES; i++)
            sum += ws[i] = ui_text_width(tab_f, PAGE_NAME[i]);
        float gap = fminf(40, (ui_w - 2 * M - sum) / (NPAGES - 1));
        for (int i = 0; i < NPAGES; i++)
            xs[i] = x, x += ws[i] + gap;
        return;
    }
    float title_end = M + 78 * HEAD_Y + ui_text_width(tf, "Pinedra Collection") + (compact ? 14 : 24);
    static const struct { int full, compact; float gap_full, gap_compact; } TRY[] = {
        { F_ROW, F_BODY, 34, 22 }, { F_ROW, F_BODY, 24, 14 }, { F_BODY, F_SMALL, 20, 12 },
    };
    for (int t = 0; t < 3; t++) {
        tab_f = compact ? TRY[t].compact : TRY[t].full;
        float x = ui_w - M - (compact ? 0 : 58), gap = compact ? TRY[t].gap_compact : TRY[t].gap_full;
        for (int i = NPAGES - 1; i >= 0; i--) {
            ws[i] = ui_text_width(tab_f, PAGE_NAME[i]);
            x -= ws[i];
            xs[i] = x;
            x -= gap;
        }
        if (xs[0] - (compact ? 0 : 46) >= title_end)
            break;
    }
}

static void header(void)
{
    float hy = HEAD_Y;
    /* a shade behind the header: the polyhedra pass behind the title */
    ui_rect4(0, 0, ui_w, 112 * hy + (tate ? TATE_TABS : 0), C(P_BACKGROUND, 0.55f), C(P_BACKGROUND, 0.55f),
             C(P_BACKGROUND, 0), C(P_BACKGROUND, 0));
    float shine = fmaxf(0, 1 - fabsf(fmodf(now, 7) - 0.6f) / 0.45f);
    scene_mark(M + 30 * hy, 62 * hy, 60 * hy, 0.32f * sinf(now * 0.7f), shine);
    int tf = compact ? F_HEAD : F_TITLE;
    ui_text(tf, M + 78 * hy, 62 * hy - ui_line_height(tf) * 0.62f, err_mode ? "Pinedra Collection" : "Pinedra Collection",
            C(P_TEXT, 1), 0);
    if (err_mode)
        return;                     /* one page, no tabs */
    float xs[NPAGES], ws[NPAGES];
    tabs_layout(xs, ws);
    float ty = 62 * hy + (tate ? TATE_TABS + 2 : 0) - ui_line_height(tab_font()) * 0.55f;
    for (int i = 0; i < NPAGES; i++)
        ui_text(tab_font(), xs[i], ty, PAGE_NAME[i], i == page ? C(P_TEXT, 1) : C(P_TEXT, 0.55f), 0);
    if (su_known()) {                   /* a release of Pinedra is out: Settings, Update */
        float r = ui_line_height(tab_font()) * 0.31f;
        su_badge(xs[PG_SETTINGS] + ws[PG_SETTINGS] + r * 1.05f, ty + r * 0.55f, r, 1);
    }
    float uy = ty + ui_line_height(tab_font()) + 8;
    ui_rect(sm_tab_x, uy, sm_tab_w, 4, C(P_ACCENT, 1));
    blend_add();
    ui_halo(sm_tab_x, uy, sm_tab_w, 4, 8, C(P_ACCENT, 0.30f));
    blend_alpha();
    if (!compact) {
        key_box(xs[0] - 18, ty + 1, "LB", 2, 1);
        key_box(ui_w - M - 40, ty + 1, "RB", 2, 0);
    }
}

/* s, shortened with "..." to fit maxw */
static const char *fit(int font, const char *s, float maxw)
{
    static char buf[128];
    if (ui_text_width(font, s) <= maxw)
        return s;
    int n = (int)strlen(s);
    if (n > (int)sizeof buf - 4)
        n = (int)sizeof buf - 4;
    for (; n > 0; n--) {
        memcpy(buf, s, (size_t)n);
        strcpy(buf + n, "...");
        if (ui_text_width(font, buf) <= maxw)
            break;
    }
    return buf;
}

static float page_x(void) { return 40 * expf(-(now - t_page) * 9); }
static float page_a(void) { return fminf(1, (now - t_page) / 0.25f); }

/* ---- the Games page: the games' pictures, a game's own page ----------------------------------- */

/* the pictures in rows (as many a row as the width takes), each with the game's name under it; A on
 * one opens its page: the picture moves to the upper left and grows, Launch and Settings come in
 * under it (Launch chosen: two presses from the pictures to the game), the game's description on
 * the right; Settings puts the game's settings there instead */

static void grid_layout(grid_geo *G)
{
    /* (a screen on its side: three, as large as four on a 4:3 screen that stands as usual) */
    G->cols = tate ? 3 : ui_w >= 1500 ? 6 : compact ? 4 : 5;
    G->gx = compact ? 16 : 24;
    G->tw = (ui_w - 2 * M - (G->cols - 1) * G->gx) / G->cols;
    G->th = G->tw * 0.75f;
    G->nf = compact ? F_BODY : F_ROW;
    G->rh = G->th + (compact ? 7 : 9) + ui_line_height(G->nf) + (compact ? 13 : 18);
    G->rows = (nshown + G->cols - 1) / G->cols;
    G->x0 = M;
    G->y0 = TOP + 4;
}

/* a game's page: the picture's place, the buttons' row under it, the right side's x */
static void page_geo(float *px, float *py, float *pw, float *ph, float *rx)
{
    *pw = tate ? 252 : compact ? 340 : ui_w >= 1500 ? 620 : 540;
    *ph = *pw * 0.75f;
    *px = M, *py = TOP + 2;
    *rx = M + *pw + (tate ? 14 : compact ? 20 : 32);
}

/* the opening, 0 (the pictures) to 1 (a game's page), eased out both ways; reversed from where it
 * is when B comes before it ends */

static float g_open_e(void)
{
    float p = fminf(1, fmaxf(0, (now - t_gopen) / OPEN_TIME));
    p = 1 - (1 - p) * (1 - p) * (1 - p);
    return g_from + (g_to - g_from) * p;
}

static void g_open(int open)
{
    g_from = g_open_e();
    g_to = (float)open;
    t_gopen = now;
}

static float smooth01(float a, float b, float v)
{
    float t = fminf(1, fmaxf(0, (v - a) / (b - a)));
    return t * t * (3 - 2 * t);
}

/* a game's description beside its picture (0.13.1): what kind of game it is, who made it and when, and what
 * to know before playing it on Pinedra, in about 300 characters (what 640 x 480's column holds under the
 * head); the games of no release yet keep the placeholder */
static const struct { const char *id, *text; } DESCS[] = {
    { "quake", "id Software's 1996 shooter that took the genre fully into 3D: four episodes of gothic horror, with "
               "music by Trent Reznor. Get the demo downloads the shareware episode, your own copy from GOG or "
               "Steam brings the full game. Its frame rate stops at 70: the physics are tied to 72." },
    { "armagon", "Quake's first mission pack, made by Hipnotic Interactive in 1997: three new episodes with new "
                 "enemies and weapons such as Thor's hammer Mjolnir, the laser cannon and the proximity mine "
                 "launcher. Needs Quake's full game." },
    { "dissolution", "Quake's second mission pack, made by Rogue Entertainment in 1997: two new episodes with new "
                     "enemies and new ammo for the old guns, from lava nails to multi-rockets and plasma. Needs "
                     "Quake's full game." },
    { "q2", "id Software's 1997 shooter: a lone marine against the Strogg on their home planet, through hubs of "
            "connected levels with missions to complete. The demo comes with Pinedra (three levels), and your own "
            "copy from GOG or Steam brings the full game." },
    { "reckoning", "Quake II's first mission pack, made by Xatrix Entertainment in 1998: a new campaign behind enemy "
                   "lines, with the ion ripper, the phalanx particle cannon and the trap. Needs Quake II's full "
                   "game." },
    { "groundzero", "Quake II's second mission pack, made by Rogue Entertainment in 1998: a new campaign with new "
                    "enemies and weapons, among them the chainfist, the ETF rifle, the plasma beam and the tesla "
                    "mine. Needs Quake II's full game." },
    { "q3", "id Software's 1999 arena shooter, made for fast deathmatch: a single-player tournament against bots, "
            "and online play on servers. Get the demo downloads the demo's maps. Auto download fetches missing maps "
            "and mods when you join a server." },
    { "teamarena", "Quake III's expansion for team play, made by id Software in 2000: new modes such as One Flag CTF, "
                   "Overload and Harvester, new weapons (chaingun, nailgun, prox launcher) and new power-ups. Needs "
                   "Quake III Arena's full game." },
    { "openlara", "Core Design's 1996 action-adventure: Lara Croft explores tombs in Peru, Greece, Egypt and "
                  "Atlantis, with climbing, jumping, puzzles and the odd T-Rex. Install the PC game from GOG's setup file. "
                  "A USA PlayStation disc image adds its movies, music and loading screens. Select or Start opens the "
                  "inventory. On a FreeSync TV, try a frame rate of 100." },
    { "cavestory", "Daisuke \"Pixel\" Amaya's 2004 freeware action-adventure: a robot wakes in a cave on a floating "
                   "island and sides with its gentle Mimigas. Get the game downloads it, translated into English by "
                   "Aeon Genesis. It runs at 50 frames a second, so set Frame rate to 50 fps for smooth scrolling." },
    { "glexcess", "Paolo Martella's OpenGL demo from 2001: twelve real-time scenes in a loop, made to show what the "
                  "graphics cards of its day could do, with his own soundtrack. Get the game downloads both from "
                  "glexcess.com. A (Space on a keyboard) skips to the next scene, Start quits." },
    { "super-geometry-dust", "wermy's twin-stick shooter for the OpenPandora handheld, around and across a planet, in "
                             "four modes: Arcade, Meteor Shower, Survival and Scavenger. The left stick moves, the right "
                             "stick aims and fires, the shoulder buttons set off bombs. Turbochop ported it to Pinedra: "
                             "Get the game downloads their release from their GitHub and runs its setup, which needs about "
                             "150 MB on the SD card. Turbochop's port: "
                             "https://github.com/Turbochop/super-geometry-dust-pinedra" },
    { "voodoo-lights", "Sergio Duarte's screensaver for 3dfx's Voodoo from 1997: sparks, flares and streaks of light "
                       "drifting past in a slow flight, at the Voodoo's 25 frames a second. Get the game downloads its "
                       "textures from the archive of the CD it came on. Any button ends it." },
    { "sunstreak", "sukoshi1507's arcade racer of 2026 in the style of the eighties: eight worlds against the clock, a "
                   "Grand Tour with eight routes, rival races, sprints against your own ghost and five bonus games. "
                   "It comes in two editions with the same scores, records and ghosts, and the Resolution in its "
                   "Settings picks one: 640 x 480 is the 4:3 picture, drawn at 320 x 200 pixels, 640 x 360 the 16:9 "
                   "one. A or R is the gas, B, X or L the brake, Start pauses, Select goes back. Get the game "
                   "downloads its files from the port's GitHub: https://github.com/sukoshi1507/sunstreak-pinedra" },
    { "homeworld", "Relic's real-time strategy game of 1999 in full 3D space: the mothership's fleet, built and "
                   "researched on the way, crosses the galaxy back to its homeworld in sixteen missions, with "
                   "skirmishes against the computer. Gardens of Kadesh, the HomeworldSDL fork of Relic's released "
                   "source, plays it from your own copy of the game: the classic game in the Homeworld Remastered "
                   "Collection, or a CD version at 1.05. The gamepad moves the cursor and the camera, and a mouse "
                   "and keyboard work too. The cutscenes between the missions play from the game's Movies folder." },
    { "maldita", "Locomalito's arcade platformer of 2012: Don Ramiro and his three companions fight through the cursed "
                 "lands of Tolomera, from its forests to the castle, with sword, knives, axes and sickles, and the "
                 "bosses of Spanish legend at the end of each stage. Music by Gryzor87. The left stick or D-pad moves, "
                 "A attacks, B jumps, Start opens the game's menu. Freeware: Get the game downloads it. "
                 "gmcnaught's port, through gmloader-next: github.com/gmcnaught/gmloader-next" },
    { "cursedcastilla", "Maldita Castilla EX, Locomalito's and Abylight's extended version of 2016: Don Ramiro's fight "
                        "through the cursed lands of Tolomera with two more stages, eight in all, more bosses and "
                        "more enemies. Music by Gryzor87. The left stick or D-pad moves, A attacks, B jumps, Start "
                        "opens the game's menu. It needs data.win from your own Steam copy, of one build: in Steam's "
                        "console, download_depot 534290 534291 8142126060031850682. The first start makes the "
                        "game's file from it. gmcnaught's port, through gmloader-next: "
                        "github.com/gmcnaught/gmloader-next" },
    { "donutdodo", "Zapposh's arcade platformer, made as if it came from 1983: five single-screen levels and a bonus "
                   "stage, each with rules of its own, in 16 colours, with a high score table and chiptunes by "
                   "CosmicGem. The D-pad or left stick moves, B jumps and confirms, A goes back, X opens the "
                   "options. Select or Start puts in a coin and pauses in a level, both together quit the game. It "
                   "needs DonutDodo.pck from your own copy of the RetroPie Edition, version 1.39: "
                   "https://zapposh.itch.io/donut-dodo-retropie-edition. gmcnaught's port, through Godot and FRT: "
                   "https://github.com/gmcnaught/donut.dodo-mister" },
    { "cashcowdx", "Sebastian Kostka's arcade platformer in the manner of the 1980s, produced by Pixel Games: win Cash "
                   "Cow's riches back from the Pig Pockets through five levels of several screens each, with bonus "
                   "stages and secrets, and without continues. "
                   "The D-pad or left stick moves, B jumps and confirms, A goes back, Start pauses. It needs "
                   "CashCowDX.pck from your own copy, GOG's or Steam's. gmcnaught's port, through Godot 4.3: "
                   "https://github.com/gmcnaught/cash.cow.dx-mister" },
    { "undertale", "Toby Fox's role-playing game of 2015: a child falls into the Underground, the land of the "
                   "monsters, and looks for the way out. Every fight can end without a death: talk to the monsters, "
                   "dodge their attacks, show mercy. The left stick or D-pad moves, the lower button confirms, the "
                   "right one cancels, the upper or left one opens the game's menu, Start confirms too. It needs your own copy, from Steam or GOG, the "
                   "Windows or the Linux version: data.win (game.unx) and the *.ogg files beside it. The first "
                   "start packs the music, some 20 seconds. gmcnaught's port, through gmloader-next, after "
                   "PortMaster's: github.com/gmcnaught/gmloader-next" },
    /* gibletto's ports (0.21.0) */
    { "mvc2", "Capcom's 2000 tag-team fighter for the NAOMI arcade board: 56 heroes from Marvel's comics and "
              "Capcom's games, three a side, with assists. gibletto's byte-matching decompilation, ported to the "
              "MiSTer and drawn by Pinedra GPU. It plays the arcade's ROM set or your own USA Dreamcast disc, two "
              "players with two pads. Set the buttons once in the OSD, as for any core. Hold Start and Coin for two "
              "seconds to quit. The game's picture here and its music in the Music Player come from the Dreamcast "
              "disc, as a .gdi, .cue or .iso image or its files (not a .chd). gibletto's port: "
              "https://github.com/gibletto/mvc2-naomi-dc" },
    { "cvs2", "Capcom's 2001 crossover fighter against SNK's fighters for the NAOMI arcade board: six grooves, "
              "teams of up to four by ratio and a roster from Street Fighter to King of Fighters. gibletto's "
              "byte-matching decompilation, ported to the MiSTer and drawn by Pinedra GPU. It plays the arcade's "
              "GD-ROM or your own Japanese Dreamcast disc, two players with two pads. For the Dreamcast version in "
              "English, use Derek Pascarella's English translation patch, release 1.2, as gibletto asks: put its file "
              "Capcom.vs.SNK.2.-.Millionaire.Fighting.2001.English.v1.2.dcp into the install folder with your "
              "unpatched disc. Don't use a disc that is already patched. The game applies the patch itself at its "
              "next start. Set the buttons once in the OSD, as for any core. Hold Start and Coin for two seconds to "
              "quit. The game's picture here and its music in the Music Player come from the Dreamcast disc, as a "
              ".gdi, .cue or .iso image or its files (not a .chd). gibletto's port: "
              "https://github.com/gibletto/cvs2-naomi-dc" },
    { "ikaruga", "Treasure's 2001 vertical shooter for the NAOMI arcade board: switch your ship between light and "
                 "dark to absorb bullets of your own colour and chain kills of three of a kind. hust's port turns the "
                 "arcade game's program back into C, run natively on the MiSTer, and the Pinedra SPEC VR2 core draws "
                 "for it as the arcade board's graphics chip did. It needs your "
                 "own copy of MAME's ikaruga set: gdl-0010.chd and ikaruga.zip. The first start unpacks the GD-ROM, "
                 "under a minute. Set the buttons once in the OSD, as for any core. The OSD also has the arcade's "
                 "Test menu and the start through the NAOMI's BIOS. Hold Start and Coin for two seconds to quit. hust's port: "
                 "https://archive.org/details/ikaruga-mister" },
    /* (0.39.6 said what Under Defeat 0.2's first start did: it went back to the menu once its unpacking was
     * done. From 0.2.1 the game starts right after unpacking, by the port's notes, so with the pin at 0.2.2
     * the sentence is gone, 0.42.1) */
    { "underdefeat", "G.Rev's 2005 vertical shooter for the NAOMI arcade board: a helicopter gunship you tilt to "
                     "aim, through land, sea and air battles. hust's port turns the arcade game's "
                     "program back into C, run natively on the MiSTer, and the Pinedra SPEC VR2 core draws for it as "
                     "the arcade board's graphics chip did. It needs your own copy of "
                     "MAME's undefeat set: gdl-0035.chd and undefeat.zip. The first start unpacks the GD-ROM, a minute "
                     "or two. Set the "
                     "buttons once in the OSD, as for any core. The OSD also has the arcade's Test menu "
                     "and the start through the NAOMI's BIOS. Hold Start and Coin for two seconds to quit. hust's port: "
                     "https://archive.org/details/underdefeat-mister" },
    { "th06", "Team Shanghai Alice's 2002 vertical bullet-hell shooter for Windows, the Embodiment of Scarlet Devil: "
              "Reimu or Marisa against a mist that covers Gensokyo. kimchiman52's port of GensokyoClub's "
              "decompilation runs the game natively on the MiSTer, drawn by Pinedra GPU, from your own copy of "
              "version 1.02h: its six .DAT files and its bgm folder (the Steam edition's files do not work). The OSD "
              "has the game's Orientation for a monitor on its side, Hitbox and Language (Japanese, or Touhou Patch "
              "Center's English, Korean, Chinese, French and Spanish), and Restart. kimchiman52's port: "
              "https://github.com/kimchiman52/th06-mister" },
    { "th07", "Team Shanghai Alice's 2003 vertical bullet-hell shooter for Windows, Perfect Cherry Blossom: spring "
              "will not come to Gensokyo. kimchiman52's port of some100's decompilation runs the game natively on the "
              "MiSTer, drawn by Pinedra GPU, from your own copy of version 1.00b: th07.dat and thbgm.dat. The OSD has "
              "the game's Orientation for a monitor on its side and Language (Japanese, or Touhou Patch Center's "
              "English, Korean, Chinese, French and Spanish), and Restart. kimchiman52's port: "
              "https://github.com/kimchiman52/th07-mister" },
    { "animalcrossing", "Nintendo's 2002 life in a village of animals for the GameCube, its days and seasons on the "
                        "clock. kimchiman52's port of Nookery, the PC port of ACreTeam's decompilation, runs the game "
                        "natively on the MiSTer, drawn by Pinedra GPU, from the image of your own USA disc "
                        "(GAFE01, revision 0) as a .iso or .gcm; its setup checks the disc. Save in the game before "
                        "you leave, as on the GameCube. The OSD has the volume, what the d-pad does, and Restart. "
                        "kimchiman52's port: https://github.com/kimchiman52/animal-crossing-mister" },
    { "heretic", "Raven Software's 1994 dark-fantasy shooter on the Doom engine: an elf against the Serpent Riders, "
                 "with an inventory of magic artifacts, flight and looking up and down. Get the demo downloads the "
                 "shareware episode. The full game, Shadow of the Serpent Riders, comes from GOG's or Steam's Heretic "
                 "+ Hexen." },
    { "hexen", "Raven Software's 1995 sequel to Heretic: three heroes, Fighter, Cleric and Mage, each with their own "
               "weapons, across hubs of linked levels full of switches and puzzles. The game files come from GOG's or "
               "Steam's Heretic + Hexen. The left stick moves and strafes with its tilt." },
    { "deathkings", "Hexen's 1996 expansion, Deathkings of the Dark Citadel: three new hubs of levels. It comes with Hexen in GOG's and Steam's Heretic + Hexen and needs Hexen's full game." },
    { "doom", "id Software's 1993 shooter that defined the genre: a space marine alone against the demons of Hell on "
              "the moons of Mars. Get the demo downloads the shareware episode. GOG's DOOM + DOOM II setup file "
              "installs Doom, Doom II and Final Doom at once, plus Sigil and Sigil II as add-ons."
              " More map packs and mods: put their .wad files into the addons folder in Doom's games folder "
              "(games/pinedra/doom/addons), then pick one under Selected Add-on in the settings. Classic, Boom and "
              "MBF map packs work, mods made only for GZDoom don't." },
    { "doom2", "Doom's 1994 sequel by id Software: Hell has come to Earth. 32 new levels, the super shotgun and new "
               "demons such as the Arch-vile and the Mancubus. GOG's DOOM + DOOM II setup file installs it with "
               "Doom, plus No Rest for the Living and the Master Levels as add-ons."
               " More map packs and mods: put their .wad files into the addons folder in Doom's games folder "
               "(games/pinedra/doom/addons), then pick one under Selected Add-on in the settings. Classic, Boom and "
               "MBF map packs work, mods made only for GZDoom don't." },
    { "plutonia", "One half of Final Doom (1996): The Plutonia Experiment, 32 levels by Dario and Milo Casali for "
                  "Doom II's engine, known as one of the toughest official Doom sets. Map packs made for Doom II work "
                  "here too: put their .wad files into the addons folder in Doom's games folder "
                  "(games/pinedra/doom/addons), then pick one under Selected Add-on in the settings." },
    { "tnt", "One half of Final Doom (1996): TNT: Evilution, 32 levels by the community group TeamTNT for Doom II's "
             "engine, with a story and music of their own. Map packs made for Doom II work here too: put their .wad "
             "files into the addons folder in Doom's games folder (games/pinedra/doom/addons), then pick one under "
             "Selected Add-on in the settings." },
    { "abuse", "Crack dot Com's side-scrolling action game. Move with the left stick or D-pad and aim "
               "with the right stick. Get the game downloads the files from the Abuse 1.0.9 release. "
               "Adjust the effects in Display Options, Enhancements." },
    { "tyrian", "Eclipse Software's 1995 vertical shooter: between levels its pilot buys and upgrades the ship, "
                "with a story, a shop and dozens of weapons. Get the game downloads the freeware Tyrian 2.1. The game "
                "runs at 35 frames a second, so a Frame rate of 70 fps scrolls smoothest if your screen takes it." },
    { "chaosfield", "MileStone's 2004 arcade shooter for the NAOMI board: nothing but boss fights, in two fields "
                    "you switch between, the calm Order Field and the Chaos Field, where the enemy fires far more and "
                    "your own shots hit harder. This is the arcade game itself. Its program was turned back into C "
                    "and built to run natively on the MiSTer (hust's port), and the Pinedra SPEC VR2 core draws for it "
                    "as the arcade board's graphics chip did. It needs your own dump of the arcade's GD-ROM as MAME's "
                    "cfield set has it: gdl-0025.chd and cfield.zip. The install prepares the game's files, in about "
                    "two minutes. A is the shot, B the sword and X the field change. Select puts in a coin, then "
                    "press Start. F2 on a keyboard is the cabinet's Test button and opens the test menu. To leave, "
                    "open the OSD and choose Quit to Pinedra Collection, or hold Start and "
                    "Select for two seconds. The port: https://archive.org/details/chaosfield-mister" },
    { "borderdown", "G.rev's 2003 horizontal shooter for the NAOMI arcade board. Each stage has three versions, green, "
                    "yellow and red. You choose the one to start in, and losing your ship "
                    "takes you to the next, harder one. This is the arcade game itself. Its program "
                    "was turned back into C and built to run natively on the MiSTer (hust's port), and the Pinedra SPEC "
                    "VR2 core draws for it as the arcade board's graphics chip did. It needs your own dump of the "
                    "arcade's GD-ROM as MAME's bdrdown set has it: gdl-0023a.chd and bdrdown.zip. The install prepares "
                    "the game's files, in a few minutes. A is the shot (hold it to keep firing, tap it for homing shots), "
                    "B the laser and X the ship's speed. Select puts in a coin, then press Start. To leave, open the OSD and choose Quit "
                    "to Pinedra Collection, or hold Start and Select for two seconds. The port: "
                    "https://archive.org/details/borderdown-mister" },
    { "powerstone2", "Capcom's 2000 fighting game for the Dreamcast: up to four players brawl through stages that change "
                     "as they fight, picking up weapons and the Power Stones that transform them. This is "
                     "kimchiman52's port of the game to the MiSTer; the Pinedra SPEC VR2 core draws for it. It needs the image of your own USA disc (T-1211N, version 1.000). The install takes "
                     "the game's files out of it, in a minute or two. Pads work as Dreamcast pads (A, B, X, Y, L, R "
                     "and Start); set the buttons once in the OSD, as for any core. Saves go to the memory card in "
                     "the game's folder. To leave, open the OSD and choose Quit to Pinedra Collection. The port: "
                     "https://github.com/kimchiman52/powerstone2-mister" },
    { "crazytaxi", "Sega's arcade hit of 1999 and its Dreamcast version of 2000: pick up passengers and race them "
                   "through the city before their time runs out. These are the games themselves. Their programs "
                   "were turned back into C and built to run natively on the MiSTer, and the Pinedra SPEC VR2 core "
                   "draws for them as the machines' graphics chip did. The Dreamcast game's C is the "
                   "crazy-taxi-decomp project's. The arcade game needs your own copy of MAME's crzytaxi.zip and "
                   "naomi.zip. The Dreamcast game needs the image of your own European disc, as a .chd, or as a "
                   ".gdi or a .cue with its track files. With both installed, Version on this page chooses which "
                   "one Launch starts. The install prepares each version's files, in a minute or two. Steer with "
                   "the stick or the D-pad. The right trigger is the accelerator and the left trigger the brake. "
                   "A is the drive gear and B the reverse gear. In the arcade game X puts in a coin, then press "
                   "Start. "
                   "Both run at full speed with the Processor clock at 1000 MHz (Settings, General). To leave, "
                   "open the OSD and choose Quit to Pinedra Collection. The ports: "
                   "https://gitlab.com/catallo/crazy-taxi-naomi-port and "
                   "https://gitlab.com/catallo/crazy-taxi-dreamcast-port" },
    { "gigawing2", "Takumi's vertical shooter of 2000 for Sega's NAOMI board, published by Capcom. This is the game "
                   "itself. Its program was turned back into C and built to run natively on the MiSTer, and the "
                   "Pinedra SPEC VR2 core draws for it as the board's graphics chip did. It needs your own copy of "
                   "MAME's gwing2.zip, and no BIOS set. The install checks the ROM set in a few seconds. To leave, open "
                   "the OSD and choose Quit to Pinedra Collection. Port by Tourniquet: "
                   "https://gitlab.com/DecompRecomp/gigawing2-recomp" },
    { "zerogunner2", "Psikyo's helicopter shooter of 2001 for Sega's NAOMI board. The Turn Marker lets the helicopter "
                     "swing round and shoot in any direction. This is the game itself. Its program was turned back "
                     "into C and built to run natively on the MiSTer, and the Pinedra SPEC VR2 core draws for it as "
                     "the board's graphics chip did. It needs your own copy of MAME's zerogu2.zip, and no BIOS set. The "
                     "install checks the ROM set in a few seconds. To leave, open the OSD and choose Quit to Pinedra "
                     "Collection. Port by Tourniquet: https://gitlab.com/DecompRecomp/zerogunner2-recomp" },
    { "kofneowave", "The King of Fighters Neowave, Sammy's and SNK Playmore's fighting game of 2004 for the Atomiswave "
                    "board: teams of three, and a choice of three fighting styles. This is the game itself. Its program "
                    "was turned back into C and built to run natively on the MiSTer, and the Pinedra SPEC VR2 core draws "
                    "for it as the board's graphics chip did. It needs your own copy of MAME's kofnw.zip, and no BIOS "
                    "set. The install checks the ROM set. A is the light kick, B the strong kick, X the light punch, "
                    "Y the strong punch and R the fifth button. Select puts in a coin, then press Start. To leave, open "
                    "the OSD and choose Quit to Pinedra Collection, or hold Start and Select for two seconds. Port by "
                    "Tourniquet: https://gitlab.com/DecompRecomp/kofnw-recomp" },
    { "virtuatennis2", "Sega's tennis game of 2001 for the NAOMI board, known as Power Smash 2 in Japan. This is the "
                       "arcade game itself. Its program was turned back into C and built to run natively on the "
                       "MiSTer, and the Pinedra SPEC VR2 core draws for it as the board's graphics chip did. It needs "
                       "your own dump of the arcade's GD-ROM as MAME's vtennis2 set has it: gds-0015a.chd and "
                       "vtennis2.zip, and no BIOS set. The install makes the game's file from them. A match needs the "
                       "Processor clock at 1000 MHz (Settings, General) for 60 frames a second. To leave, open the "
                       "OSD and choose Quit to Pinedra Collection. Port by Tourniquet: "
                       "https://gitlab.com/DecompRecomp/vtennis2-recomp" },
    { "virtuafighter4", "Virtua Fighter 4 - Final Tuned (Pinedra Edition): Sega's 2004 fighting game for the NAOMI 2 "
                        "board, the last version of Virtua Fighter 4. Originally decompiled by djanice1980 "
                        "(https://github.com/djanice1980/VF4-Final-Tuned-Rev-B-Decomp-Source). Optimised for the "
                        "DE10-Nano and the Pinedra SPEC VR2 core. This was achieved by having a locked 30fps mode, "
                        "carefully reducing the detail of the character models, scenes, lighting and deformation (snow, "
                        "sand) to fit a strict polygon budget. See https://gitlab.com/DecompRecomp/vf4ft-recomp. The "
                        "install process will take a few minutes. It needs the Processor clock at 1000 MHz (Settings, "
                        "General)." },
    { "mdk", "Shiny Entertainment's 1997 third-person shooter. Guide Kurt Hectic through six minecrawlers "
             "with a ribbon parachute and a helmet-mounted sniper rifle. "
             "Ported to MiSTer by Andrea Bogazzi using Pinedra GPU. "
             "Set resolution, FPS cap and filtering in Options > Video. "
             "https://github.com/asturur/mdk-sdl" },
    { "pilotwings64", "Nintendo and Paradigm Simulation's 1996 flight game. Fly the Hang Glider, Rocket Belt "
                       "and Gyrocopter. Turbochop's port uses the US decompilation and your own cartridge data. "
                       "Left stick to steer, right stick to look. Choose Enhanced for higher resolutions or 16:9. "
                       "https://github.com/Turbochop/pilotwings64-pinedra" },
    { "lumines", "Q Entertainment's 2004 puzzle game for the PSP: two-coloured blocks fall to the music, and a line that "
                 "sweeps in time clears the squares. Cross and Circle turn a block, down drops it. The OSD's page Unlocks "
                 "gives all skins, puzzles and characters. Port by Tourniquet: "
                 "https://gitlab.com/DecompRecomp/lumines-recomp" },
    { "lumines2", "The 2006 sequel to Q Entertainment's puzzle game for the PSP, with music videos, missions and a "
                  "sequencer. Cross and Circle turn a block, down drops it. The OSD's page Unlocks gives all skins, "
                  "stages and characters; save with Start in the game's main menu. Port by Tourniquet: "
                  "https://gitlab.com/DecompRecomp/lumines-recomp" },
    { "darkforces", "Star Wars: Dark Forces (LucasArts, 1995). Infiltrate Imperial bases as Kyle Katarn. "
                    "Ported to MiSTer by Andrea Bogazzi using The Force Engine and Pinedra GPU. "
                    "Press Select for Graphics and input settings, Start to pause and F10 to switch renderers. "
                    "https://github.com/asturur/TheForceEngine/tree/pinedra-mister" },
#ifdef PND_OVERLAY
#include "overlay/config_descs.inc"
#endif
};

static const char *game_desc(int g)
{
    for (size_t i = 0; i < sizeof DESCS / sizeof DESCS[0]; i++)
        if (!strcmp(DESCS[i].id, GAMES[g].id))
            return DESCS[i].text;
    return "Description coming soon: what kind of game it is, who made it and when, and what to know before playing "
           "it on Pinedra.";
}

/* ---- pnd_titles.json: the titles ready to play, for other programs (0.40.0) -------------------- */

/* ROOT/meta/pnd_titles.json names every game that has a shortcut in MiSTer's menu (ready to play: its program and
 * its data there), for programs that list or start Pinedra's games (a launcher, a card reader):
 *
 *   { "format": 1, "collection": "0.40.0", "release": "20261217b", "titles": [
 *     { "id": "quake", "name": "Quake", "setname": "p_Quake",
 *       "shortcut": "/media/fat/_Pinedra Collection/Quake.mgl",
 *       "description": "...", "tile": "/media/fat/pinedra/meta/tiles/quake.png" }, ... ] }
 *
 * id: Pinedra's own short name of the game, which stays. setname: the core's name while the game runs
 * (/tmp/CORENAME). shortcut: the MGL that starts it. tile: the game's picture as the Games page shows it, a
 * PNG of 512 x 384, null while Pinedra Collection has not made it (its pictures' thread writes the PNGs after
 * the page's own: meta_tiles). The file is written with the menu's shortcuts (cores_sync: every start,
 * --sync-menu, an install, a removal) and after the tiles, only when its text changes, beside its place and
 * renamed into it. Fields may be added later: a reader takes the ones it knows */
static pthread_mutex_t meta_mx = PTHREAD_MUTEX_INITIALIZER;

static void js_str(FILE *f, const char *s)
{
    fputc('"', f);
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
        if (*c == '"' || *c == '\\')
            fputc('\\', f), fputc(*c, f);
        else if (*c == '\n')
            fputs("\\n", f);
        else if (*c < 0x20)
            fprintf(f, "\\u%04x", *c);
        else
            fputc(*c, f);
    }
    fputc('"', f);
}

static void meta_tile_path(int g, char *out, size_t n, const char *ext)
{
    snprintf(out, n, "%s/meta/tiles/%s.%s", root, GAMES[g].id, ext);
}

static void meta_write(void)
{
    char path[1100], tmp[1110], p[1400], rel[32];
    char *text = NULL, *old = NULL;
    size_t len = 0;
    pthread_mutex_lock(&meta_mx);
    FILE *m = open_memstream(&text, &len);
    if (!m) {
        pthread_mutex_unlock(&meta_mx);
        return;
    }
    snprintf(p, sizeof p, "%s/VERSION", root);
    first_line(p, rel, sizeof rel);
    fputs("{\n  \"format\": 1,\n  \"collection\": ", m);
    js_str(m, CONFIG_VERSION);
    fputs(",\n  \"release\": ", m);
    js_str(m, rel);
    fputs(",\n  \"titles\": [", m);
    int n = 0;
    for (int g = 0; g < NGAMES; g++) {
        if (!entry_there(g, p, sizeof p))       /* (NAME.mgl, or NAME.mra with the title's own button names) */
            continue;
        const char *d = "";
        for (size_t i = 0; i < sizeof DESCS / sizeof DESCS[0]; i++)
            if (!strcmp(DESCS[i].id, GAMES[g].id))
                d = DESCS[i].text;
        fputs(n++ ? ",\n    { \"id\": " : "\n    { \"id\": ", m);
        js_str(m, GAMES[g].id);
        fputs(", \"name\": ", m);
        js_str(m, GAMES[g].name);
        fputs(", \"setname\": ", m);
        js_str(m, core_of(g));
        fputs(",\n      \"shortcut\": ", m);
        js_str(m, p);
        fputs(",\n      \"description\": ", m);
        js_str(m, d);
        fputs(",\n      \"tile\": ", m);
        meta_tile_path(g, p, sizeof p, "png");
        if (access(p, F_OK) == 0)
            js_str(m, p);
        else
            fputs("null", m);
        fputs(" }", m);
    }
    fputs(n ? "\n  ]\n}\n" : "]\n}\n", m);
    if (fclose(m) == 0 && text) {
        snprintf(p, sizeof p, "%s/meta", root);
        mkdir(p, 0755);
        snprintf(path, sizeof path, "%s/meta/pnd_titles.json", root);
        FILE *f = fopen(path, "rb");
        size_t have = 0;
        if (f && (old = malloc(len + 1)))
            have = fread(old, 1, len + 1, f);
        if (f)
            fclose(f);
        if (!old || have != len || memcmp(old, text, len)) {
            snprintf(tmp, sizeof tmp, "%s.new", path);
            f = fopen(tmp, "wb");
            if (f) {
                int ok = fwrite(text, 1, len, f) == len;
                ok = fclose(f) == 0 && ok;
                if (!ok || rename(tmp, path) != 0)
                    unlink(tmp);
            }
        }
    }
    free(old);
    free(text);
    pthread_mutex_unlock(&meta_mx);
}

/* the tiles: ROOT/meta/tiles/ID.png for every title of the list (one that has its shortcut) the pictures'
 * thread has a picture of, made again when the picture's source changes (ID.src keeps art_source's number).
 * A title that is not in the list has none, and one it had goes (0.40.1: a title waiting for its update,
 * and one outside the release whose files lay on a drive, got a tile no list named). The picture is read
 * again from the kept one (art_get2: a JPEG's decoding), so the page's own pictures do not wait for a PNG's
 * packing, which takes about a second a picture on the MiSTer: at the lowest priority here, the page's
 * drawing first. Then pnd_titles.json again, for the tiles' paths. The pictures' thread alone runs this */
static void meta_tiles(const char *cache)
{
    char p[1400], s[1400], mgl[1400], dir[1100], pkg[1100], have[32], want[32];
    int tid = (int)syscall(SYS_gettid), was = getpriority(PRIO_PROCESS, (id_t)tid);
    setpriority(PRIO_PROCESS, (id_t)tid, 19);
    snprintf(p, sizeof p, "%s/meta", root);
    mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/meta/tiles", root);
    mkdir(p, 0755);
    for (int g = 0; g < NGAMES; g++) {
        meta_tile_path(g, p, sizeof p, "png");
        meta_tile_path(g, s, sizeof s, "src");
        if (!entry_there(g, mgl, sizeof mgl)) {
            unlink(p);
            unlink(s);
            continue;
        }
        if (!tile_src[g])
            continue;
        snprintf(want, sizeof want, "%016llx", (unsigned long long)tile_src[g]);
        first_line(s, have, sizeof have);
        if (!strcmp(have, want) && access(p, F_OK) == 0)
            continue;
        uint8_t *px = malloc((size_t)ART_W * ART_H * 4);
        game_dir(g, dir, sizeof dir);
        snprintf(pkg, sizeof pkg, "%s/%s", root, GAMES[g].dir);
        if (px && art_pick(g, cache, dir, pkg, px) >= 0 && art_png(p, px)) {
            FILE *f = fopen(s, "w");
            if (f) {
                fprintf(f, "%s\n", want);
                fclose(f);
            }
        }
        free(px);
    }
    setpriority(PRIO_PROCESS, (id_t)tid, was);
    meta_write();
}

/* gibletto's port set up by his setup in a version older than the one Pinedra names (update_all brings
 * the newer number, pinedra/DIR/VERSION; the update on its page downloads that version from his GitHub
 * and runs his setup, which keeps the saves and settings). A player asked why update_all had not
 * updated them: the page says "Update" now, with both numbers from those files */
static int main_older(int g)
{
    return (main_game(g) || ext_game(g)) && !gs[g].installed && gs[g].hver[0] && gs[g].pver[0] &&
           ver_cmp(gs[g].hver, gs[g].pver) < 0;
}

/* the version an install or an update of a port brings: gibletto's latest release on GitHub when it is newer
 * than the one Pinedra carries (gl_thread, main_setup), else that one */
static const char *main_target(int g)
{
    const gl_rel *r = main_game(g) ? gl_of(g) : NULL;
    return r && ver_cmp(r->a.tag, gs[g].pver) > 0 ? r->a.tag : gs[g].pver;
}

/* gibletto's port ready to play, his latest release on GitHub newer than the one set up (his own setup's or
 * an earlier update's): the page's Update beside Launch, which updates it without starting it (a player
 * may keep the version a netplay partner has: Launch stays as it was), and UPDATE in the picture's corner.
 * Without a new Pinedra release (0.30.0) */
static int main_newer(int g)
{
    const gl_rel *r = main_game(g) ? gl_of(g) : NULL;
    return r && gs[g].installed && gs[g].hver[0] && ver_cmp(r->a.tag, gs[g].hver) > 0;
}

/* the state a picture's corner names: "" for a game ready to play */
static const char *game_state(int i, int *style)
{
    /* a demo whose full game is in the install folder: INSTALL, as a game without data */
    const char *st = bgu_holds(i) ? "UPDATING" : !engine_ok(i) ? "MISSING" : data_gone(i) ? "NOT CONNECTED"
                     : !gs[i].installed && (gs[i].data >= 0 || data_free(i)) ? (main_older(i) ? "UPDATE" : "INSTALL")
                     : gs[i].data < 0 ? (found_inst[i] ? "INSTALL" : "NO DATA")
                     : !base_ok(i) ? "NEEDS GAME"
                     : (GAMES[i].kind[gs[i].data] && !strcmp(GAMES[i].kind[gs[i].data], "Demo"))
                         ? (found_inst[i] ? "INSTALL" : "DEMO") : main_newer(i) ? "UPDATE" : "";
    *style = bgu_holds(i) ? 3 : ready(i) ? 1 : found_inst[i] ? 1 : 2;
    return st;
}

/* a game's picture at x, y, w x h: its texture once made, fading in over the near black panel that stands for it
 * until then (and for a game without one: no mark in it, 0.35.0); dim for a game that cannot start */
static void game_picture(int g, float x, float y, float w, float h, float a, float dim)
{
    float fade = ar_tex[g] || ar_gtex[g] ? fminf(1, (now - ar_t[g]) / 0.3f) : 0;
    ui_rect(x, y, w, h, C(P_PANEL, a));
    if (fade > 0) {
        float v = 1 - 0.6f * dim, pw = w * ui_px;
        /* at the grid's size (up to the lift's 5 % over it), or before the large one came: the grid's copy */
        if (ar_gtex[g] && (!ar_tex[g] || (pw >= ar_gw[g] * 0.97f && pw <= ar_gw[g] * 1.07f)))
            ui_image(ar_gtex[g], x, y, w, h, ar_gu[g], ar_gv[g], (col){ v, v, v, fade * a });
        else
            ui_image(ar_tex[g], x, y, w, h, 1, ART_H / 512.0f, (col){ v, v, v, fade * a });
    }
    ui_rect_outline(x, y, w, h, fmaxf(1.2f, 2 / ui_px), C(P_TEXT, 0.16f * a));
}

/* a light passing over a picture once, left to right, as it gets the focus */
static void sheen(float x, float y, float w, float h, float p, float a)
{
    if (p <= 0 || p >= 1)
        return;
    float bw = w * 0.35f, c = x - bw + (w + 2 * bw) * p;
    float x0 = fmaxf(x, c - bw), x1 = fminf(x + w, c + bw);
    if (x1 <= x0)
        return;
    blend_add();
    for (int s = 0; s < 2; s++) {           /* the band's halves: up to its middle, then down */
        float s0 = s ? fmaxf(x0, c) : x0, s1 = s ? x1 : fminf(x1, c);
        if (s1 <= s0)
            continue;
        float k0 = 1 - fabsf(s0 - c) / bw, k1 = 1 - fabsf(s1 - c) / bw;
        col l = C(P_WHITE, 0.22f * k0 * a), r = C(P_WHITE, 0.22f * k1 * a);
        ui_rect4(s0, y, s1 - s0, h, l, r, r, l);
    }
    blend_alpha();
}


static void grid_draw(const grid_geo *G, float a, float e)
{
    vb_flush();
    glEnable(GL_SCISSOR_TEST);
    ui_scissor(0, TOP - 14, ui_w, BOTTOM + 6 - (TOP - 14));
    /* the pictures going out at the top or the bottom fade out over the last stretch (0.35.0): a row as far as
     * it reaches past the edge, from nothing as it starts to, so a row in full view keeps its look (the row
     * above the first, its name ending at the top edge, as the list stands) */
    float top = TOP - 14, bottom = BOTTOM + 6, band = compact ? 34 : 44, pad = compact ? 13 : 18;
    for (int n = 0; n < nshown; n++) {
        int g = shown[n];
        float x = G->x0 + (n % G->cols) * (G->tw + G->gx) + page_x(), y = G->y0 + (n / G->cols - sm_scroll) * G->rh;
        if (y + G->rh < TOP - 20 || y > BOTTOM + 10)
            continue;
        ui_fade_top(top, top + band, (top - y) / band);
        ui_fade_band(bottom - band, bottom, (y + G->rh - pad - bottom) / band);
        if (n == sel && e > 0) {
            /* on its way to the game's page or back: the picture drawn there, the name here */
            ui_text(G->nf, x + G->tw / 2, y + G->th + (compact ? 7 : 9), fit(G->nf, GAMES[g].name, G->tw),
                    C(P_TEXT, a), 1);
            continue;
        }
        /* the picture at the grid's size in whole pixels, from a whole pixel when it rests (its copy drawn 1:1) */
        float l = lift[g], s = 1 + 0.05f * l, w = roundf(G->tw * ui_px) / ui_px * s, h = roundf(G->th * ui_px) / ui_px * s;
        float px = x + (G->tw - w) / 2, py = y + (G->th - h) / 2 - 3 * l;
        if (l < 1e-3f)
            px = snap(px), py = snap(py);
        int r = ready(g), style;
        const char *st = game_state(g, &style);
        if (n == sel) {
            blend_add();
            ui_halo(px, py, w, h, 16, C(P_ACCENT, (0.16f + 0.10f * sinf(now * 3)) * a));
            blend_alpha();
        }
        game_picture(g, px, py, w, h, a, r ? 0 : 1);
        if (n == sel) {
            sheen(px, py, w, h, (now - t_sel) / 0.55f, a);
            focus_box(px - 3, py - 3, w + 6, h + 6, a, 0);
        }
        if (st[0])
            chip(px + w - 8, py + 8, st, style, a, 1);
        ui_text(G->nf, x + G->tw / 2, y + G->th + (compact ? 7 : 9), fit(G->nf, GAMES[g].name, G->tw),
                C(P_TEXT, (n == sel ? 1 : r ? 0.78f : 0.5f) * a), 1);
    }
    vb_flush();
    ui_fade_off();
    glDisable(GL_SCISSOR_TEST);
}

/* the primary button's label and whether it does something: Launch, an install, or why not */
static const char *primary_label(int g, int *active, int *kind)
{
    int r = ready(g), inst = !r && can_inst[g];
    if (bgu_holds(g)) {
        *active = 0, *kind = 2;         /* its new program is being fetched: nothing to press till it is there */
        return "Updating";
    }
    if (!r && !gs[g].installed && gs[g].avail && (gs[g].data >= 0 || data_free(g))) {
        /* its files are there (or it needs none), its program not (yet): Launch installs it first */
        *active = 1, *kind = 1;
        if (main_older(g)) {
            static char upd[48];
            /* (the line below says it with both versions; then the update's popup, as after the Update
             * button. "Update to 0.7.4" is cut at 640 x 480's narrower button) */
            snprintf(upd, sizeof upd, compact ? "Update" : "Update to %s", main_target(g));
            return upd;
        }
        return "Install";
    }
    *active = r || inst;
    *kind = r ? 0 : inst ? 1 : 2;
    if (r)
        return "Launch";
    if (inst)
        return demo_offer(g) && !found_inst[g] ? dl_full(g) ? "Get the game" : "Get the demo" : "Install game files";
    return !engine_ok(g) ? "Not installed" : gs[g].data >= 0 ? "Needs base game" : "Data missing";
}

static void game_buttons(int g, float x, float y, float w, float a, float dt)
{
    int active, kind;
    const char *lab = primary_label(g, &active, &kind);
    float bh = compact ? 44 : 54, gap = compact ? 10 : 14;
    /* Launch (or an install) and Settings; with gibletto's newer release on GitHub, Update between them */
    int upd = main_newer(g);
    if (gbtn == 2 && !upd)
        gbtn = 0;
    float w0 = upd ? (w - 2 * gap) * 0.40f : (w - gap) * 0.6f;
    float wu = upd ? (w - 2 * gap) * 0.27f : 0, xu = x + w0 + gap;
    float x1 = upd ? xu + wu + gap : x + w0 + gap, w1 = x + w - x1;
    int f = compact ? F_BODY : F_ROW;
    /* the focus's place: Launch 0, Update 1 (where it is), Settings the last */
    int pos = gbtn == 0 ? 0 : gbtn == 2 ? 1 : upd ? 2 : 1;
    sm_btn = sm(sm_btn, (float)pos, dt, 20);
    /* the primary: yellow, glowing, an icon before its label */
    if (active) {
        float glow = 0.5f + 0.5f * sinf(now * 3);
        blend_add();
        ui_halo(x, y, w0, bh, 18, C(P_ACCENT, (0.20f + 0.14f * glow) * a));
        blend_alpha();
        ui_rect(x, y, w0, bh, C(P_ACCENT, a));
        float tw = ui_text_width(f, fit(f, lab, w0 - 64)), ix = x + w0 / 2 - (tw + 26) / 2, my = y + bh / 2;
        if (kind == 0)
            ui_tri(ix, my - 9, ix, my + 9, ix + 15, my, C(P_ON_ACCENT, a));
        else {                              /* an arrow into a tray */
            float ax = ix + 8;
            ui_rect(ax - 2, my - 11, 4, 11, C(P_ON_ACCENT, a));
            ui_tri(ax - 7, my - 2, ax + 7, my - 2, ax, my + 6, C(P_ON_ACCENT, a));
            ui_rect(ax - 9, my + 8, 18, 3, C(P_ON_ACCENT, a));
        }
        ui_text(f, ix + 26, y + (bh - ui_line_height(f)) / 2 - 1, fit(f, lab, w0 - 64), C(P_ON_ACCENT, a), 0);
    } else {
        ui_rect(x, y, w0, bh, C(P_PANEL, 0.8f * a));
        ui_rect_outline(x, y, w0, bh, 2, C(P_TEXT, 0.25f * a));
        ui_text(f, x + w0 / 2, y + (bh - ui_line_height(f)) / 2 - 1, fit(f, lab, w0 - 20), C(P_TEXT, 0.45f * a), 1);
    }
    /* Settings: white on near black; lit while its settings are open */
    int open = gmode == 2;
    ui_rect(x1, y, w1, bh, open ? C(P_BUTTON, 0.92f * a) : C(P_PANEL, 0.9f * a));
    ui_rect_outline(x1, y, w1, bh, 2, C(open ? P_BUTTON : P_TEXT, (open ? 0.92f : 0.6f) * a));
    /* a gear's teeth would be lost at 640 x 480: three short bars (a slider's look) */
    float gx = x1 + w1 / 2 - (ui_text_width(f, "Settings") + 24) / 2, gy = y + bh / 2;
    col ic = open ? C(P_ON_BUTTON, a) : C(P_TEXT, 0.85f * a);
    for (int i = -1; i <= 1; i++) {
        ui_rect(gx, gy + i * 6 - 1, 14, 2, ic);
        ui_rect(gx + (i == 0 ? 9 : i < 0 ? 3 : 6) - 1.5f, gy + i * 6 - 3, 3, 6, ic);
    }
    ui_text(f, gx + 24, y + (bh - ui_line_height(f)) / 2 - 1, "Settings", open ? C(P_ON_BUTTON, a) : C(P_TEXT, a), 0);
    if (upd) {
        /* Update: yellow on near black, the install's arrow into a tray */
        ui_rect(xu, y, wu, bh, C(P_PANEL, 0.9f * a));
        ui_rect_outline(xu, y, wu, bh, 2, C(P_ACCENT, 0.85f * a));
        const char *ul = fit(f, "Update", wu - 34);
        float tw = ui_text_width(f, ul), ix = xu + wu / 2 - (tw + 24) / 2, my = y + bh / 2, ax = ix + 8;
        col uc = C(P_ACCENT, a);
        ui_rect(ax - 2, my - 11, 4, 11, uc);
        ui_tri(ax - 7, my - 2, ax + 7, my - 2, ax, my + 6, uc);
        ui_rect(ax - 9, my + 8, 18, 3, uc);
        ui_text(f, ix + 24, y + (bh - ui_line_height(f)) / 2 - 1, ul, uc, 0);
    }
    if (gmode == 1) {
        /* between the buttons' places as sm_btn moves */
        float bx[3] = { x, upd ? xu : x1, x1 }, bw[3] = { w0, upd ? wu : w1, w1 };
        int k = sm_btn < 1 ? 0 : 1;
        float t = fminf(1, fmaxf(0, sm_btn - k));
        float fx = bx[k] + (bx[k + 1] - bx[k]) * t, fw = bw[k] + (bw[k + 1] - bw[k]) * t;
        focus_box(fx - 4, y - 4, fw + 8, bh + 8, a, 0);
    }
    /* what the chosen button does */
    if (gmode == 1) {
        char help[420], sz[32];
        if (gbtn == 1)
            snprintf(help, sizeof help, "%s for this game.", paced_game(g) ? "Resolution, analog video and FPS counter"
                     : "Resolution, vsync, FPS counter and frame rate");
        else if (gbtn == 2)
            snprintf(help, sizeof help, "Downloads %s %s from GitHub and updates %s with it (saves and settings "
                     "stay).", GAMES[g].port, gl_of(g) ? gl_of(g)->a.tag : "?", gs[g].hver);
        else if (bgu_note(g, help, sizeof help))
            ;                           /* its new program: on its way, waiting, or why it did not come */
        else if (kind == 0)
            snprintf(help, sizeof help, "%s", input_v[0] ? "Launches the game (Start on the controller does it too, "
                                                         "here and in the grid)." : "Launches the game (P on the keyboard does "
                                                         "it too, here and in the grid).");
        else if (kind == 1 && data_free(g) && gs[g].data < 0)
            snprintf(help, sizeof help, "Installs it from the Pinedra release.");
        else if (kind == 1 && main_older(g) && ia_dir(GAMES[g].dir))
            snprintf(help, sizeof help, "Downloads %s %s from archive.org and updates %s with it (saves and settings "
                     "stay).", GAMES[g].port, main_target(g), gs[g].hver);
        else if (kind == 1 && main_older(g))
            snprintf(help, sizeof help, "Downloads %s %s from GitHub and updates %s with it (saves and settings "
                     "stay).", GAMES[g].port, main_target(g), gs[g].hver);
        else if (kind == 1 && main_game(g) && ia_dir(GAMES[g].dir) && !gs[g].installed && gs[g].avail && gs[g].data >= 0)
            snprintf(help, sizeof help, "Downloads %s %s from archive.org and installs it.",
                     GAMES[g].port, main_target(g));
        else if (kind == 1 && main_game(g) && !gs[g].installed && gs[g].avail && gs[g].data >= 0)
            snprintf(help, sizeof help, "Downloads %s %s from GitHub and installs it.",
                     GAMES[g].port, main_target(g));
        else if (kind == 1 && !gs[g].installed && gs[g].avail && gs[g].data >= 0)
            snprintf(help, sizeof help, "Installs its program from the Pinedra release.");
        else if (kind == 1 && demo_shipped(g) && !found_inst[g])
            snprintf(help, sizeof help, "Installs the game with its demo from the Pinedra release.");
        else if (kind == 1 && ext_game(g) && gs[g].data < 0)
            snprintf(help, sizeof help, "Downloads %s %s from their GitHub and runs its own setup, which installs the "
                     "game. It takes about a minute.", GAMES[g].port, gs[g].pver);
        else if (kind == 1 && demo_offer(g) && !found_inst[g]) {
            long long fin, peak = install_demo_space(GAMES[g].id, &fin);
            char s1[32], s2[32];
            bytes_text(s1, sizeof s1, fin);
            bytes_text(s2, sizeof s2, peak);
            snprintf(help, sizeof help, "Downloads the %s: %s on the card, %s during install.", dl_full(g) ? "game" : "demo",
                     s1, s2);
        } else if (kind == 1 && !strcmp(GAMES[g].id, "openlara"))
            snprintf(help, sizeof help, "Install from GOG (about %d MB), or add optional USA PlayStation movies, music and loading screens (about %d MB total).",
                     INST_OPENLARA_PC_MB, INST_OPENLARA_HYBRID_MB);
        else if (kind == 1 && size_about(sz, sizeof sz, GAMES[g].id))
            snprintf(help, sizeof help, "Installs its files (about %s) from the install folder, or shows how to get "
                "them.", sz);
        else if (kind == 1)
            snprintf(help, sizeof help, "Installs its files from the install folder, or shows how to get them.");
        else if (gs[g].installed && gs[g].data >= 0)
            snprintf(help, sizeof help, "Needs %s's full game.", GAMES[base_of(g)].name);
        else
            snprintf(help, sizeof help, "%s", engine_ok(g) ? "Files missing: the right side says which."
                                                           : "Not installed.");
        ui_text_wrap(F_SMALL, x + 2, y + bh + (compact ? 12 : 16), help, C(P_TEXT, 0.62f * a), w - 4);
    }
}

/* the right side's head: the name, the port, the data and the size; returns the y below it */
static float game_head(int g, float x, float y, float iw, float a, int *two_out)
{
    int tf = compact ? F_HEAD : F_TITLE;
    ui_text(tf, x, y, fit(tf, GAMES[g].name, iw), C(P_TEXT, a), 0);
    y += ui_line_height(tf) * 1.25f;
    /* the engine, and the version of Pinedra's changes to it (DIR/VERSION), "Engine: QuakeSpasm 0.97.0
     * (p-mod 0.2.0)": one line, in the small size where it does not fit (until 0.11.10 the version went
     * onto a line of its own) */
    char line[256];
    int two = 0;
    if (main_game(g) && (gs[g].hver[0] || main_target(g)[0]))
        snprintf(line, sizeof line, "Engine: %s %s", GAMES[g].port,  /* (his version: the one set up, else the one */
                 gs[g].hver[0] ? gs[g].hver : main_target(g));         /* an install brings) */
    else if (gs[g].pver[0] && ext_game(g))
        snprintf(line, sizeof line, "Engine: %s %s", GAMES[g].port, gs[g].pver);    /* (his version) */
    else if (gs[g].pver[0])
        snprintf(line, sizeof line, "Engine: %s (p-mod %s)", GAMES[g].port, gs[g].pver);
    else
        snprintf(line, sizeof line, "Engine: %s", GAMES[g].port);
    int ef = ui_text_width(F_BODY, line) <= iw ? F_BODY : F_SMALL;
    ui_text(ef, x, y + (ui_line_height(F_BODY) - ui_line_height(ef)) * 0.6f, fit(ef, line, iw), C(P_TEXT, 0.62f * a), 0);
    float lstep = ui_line_height(F_BODY) * 1.38f;
    y += lstep * 1.05f;
    /* what its data is; gibletto's ports: the versions there */
    char kinds[96];
    const char *kd = gs[g].data >= 0 ? GAMES[g].kind[gs[g].data] : "";
    if (vr2_two(g) >= 0 && gmask[g] == 3u)
        kd = "Arcade (NAOMI) and Dreamcast";
    if (main_game(g) && gs[g].data >= 0) {
        const char *labels[4], *paths[4];
        int n = main_list(GAMES[g].id, labels, paths), c = 0;
        kinds[0] = 0;
        for (int k = 0; k < n; k++)
            if (gmask[g] & (1u << k))
                c++;
        for (int k = 0, i = 0; k < n; k++)
            if (gmask[g] & (1u << k)) {
                i++;
                snprintf(kinds + strlen(kinds), sizeof kinds - strlen(kinds), "%s%s",
                         i == 1 ? "" : i == c ? " and " : ", ", labels[k]);
            }
        kd = kinds;
    }
    if (!gs[g].installed && gs[g].avail && gs[g].data >= 0)
        snprintf(line, sizeof line, "Data: %s, engine data not installed yet", kd);
    else if (!gs[g].installed && !gs[g].avail)
        snprintf(line, sizeof line, "Engine data missing: %s/%s", GAMES[g].dir, GAMES[g].engine);
    else if (gs[g].data < 0 && can_inst[g])
        snprintf(line, sizeof line, "Data: %s", found_inst[g] ? "in the install folder, ready to install" : "missing");
    else if (gs[g].data < 0)
        snprintf(line, sizeof line, "Data missing: put %s into %s", GAMES[g].needs, gdata[g]);
    else if (!base_ok(g))
        snprintf(line, sizeof line, "Data: %s, needs %s's full game", kd, GAMES[base_of(g)].name);
    else
        snprintf(line, sizeof line, "Data: %s%s", kd,
                 !GAMES[g].music || gs[g].data != 0 ? "" : gs[g].music ? ", with music" : ", without music");
    /* the size and the drive, named as Default games folder names them (0.11.11: "nn GB on DRIVE";
     * "On the card: nn GB" before) */
    long long b = atomic_load(&gs[g].bytes);
    const char *where = files_where(g);
    char size[160];
    if (data_gone(g))
        snprintf(size, sizeof size, "On a drive that isn't connected");
    else if (!strcmp(where, "Pinedra's folder") && b < 0)
        snprintf(size, sizeof size, "Counting ... (in Pinedra's folder)");
    else if (!strcmp(where, "Pinedra's folder"))
        snprintf(size, sizeof size, "%.2f GB in Pinedra's folder", b / 1e9);
    else if (b < 0)
        snprintf(size, sizeof size, "Counting ... (on %.100s)", where);
    else
        snprintf(size, sizeof size, "%.2f GB on %.100s", b / 1e9, where);
    /* the data and the size on one line where both fit */
    char both[448];
    snprintf(both, sizeof both, "%s   |   %s", line, size);
    if (ui_text_width(F_BODY, both) <= iw) {
        ui_text(F_BODY, x, y, both, C(P_TEXT, 0.9f * a), 0);
        y += lstep;
    } else {
        y += ui_text_wrap(F_BODY, x, y, line, C(P_TEXT, (ready(g) ? 0.9f : 1) * a), iw) + 2;
        ui_text(F_BODY, x, y, size, C(P_TEXT, 0.9f * a), 0);
        y += lstep;
    }
    /* the add-on chosen in Selected Add-on, below the data (0.19.0, named "Selected Add-on" here too): the
     * game starts with it. None chosen, or a shareware episode (which takes none): no line */
    if (addon_row(g) && addon_sel[g][0]) {
        char lab[64], d[600], p[900];
        addon_dir(g, d, sizeof d);
        snprintf(p, sizeof p, "%.600s/%s", d, addon_sel[g]);
        snprintf(line, sizeof line, "%s: %s%s", SETTINGS[SET_ADDON].label, addon_text(g, lab, sizeof lab),
                 data_gone(g) || access(p, F_OK) == 0 ? "" : " (not found)");
        ui_text(F_BODY, x, y, fit(F_BODY, line, iw), C(P_TEXT, 0.9f * a), 0);
        y += lstep;
    }
    *two_out = two;
    return y;
}

/* the game's settings in the right side, from y; the help at the panel's foot (bottom) */
static void game_settings(int g, float x, float y, float iw, float bottom, float a, int two, float dt)
{
    /* where a sixth or seventh row (a game's own setting, a demo's Install) would push three lines of
     * help (two on a wide screen) out of the panel, the rows closer */
    int advanced = pw_game(g) && pw_tab;
    int nrow = advanced ? nset(g) : row_files(g) + 1;
    float rh2 = compact ? (two ? 37 : 40) : 52;
    float room = bottom - y - (compact ? 3 : 2) * ui_line_height(F_SMALL) * 1.3f - (compact ? 8 : 14);
    if (nrow * rh2 > room)
        rh2 = room / nrow;
    sm_row = sm(sm_row, (float)row, dt, 18);
    for (int s = 0; s < nset(g); s++) {
        int foc = gmode == 2 && row == s, k = set_at(g, s);
        float pop = foc ? 1 + 0.12f * expf(-(now - t_value) * 10) : 1;
        char val[64];
        const char *vt = k == 0 ? size_text(g, val, sizeof val)
                       : k == SET_ADDON ? addon_text(g, val, sizeof val)
                       : main_game(g) && k == main_set(g) ? SETTINGS[k].opt[main_eff(g)]
                       : vr2_set(g) >= 0 && k == vr2_set(g) ? vr2_ver_name(vr2_eff(g)) : opt_text(g, k, setv[g][k]);
        if (k == SET_RATE_ARCADE || k == SET_RATE_DC) {
            /* "59.79 Hz, Arcade 31kHz": the rate alone where the name would cover the label (640 x 480;
             * the menu names them in full) */
            float room = iw - 34 - 14 - ui_text_width(F_ROW, SETTINGS[k].label) - 12 - 16 - 12;
            if (ui_text_width(F_SMALL, vt) > room) {
                snprintf(val, sizeof val, "%.*s", (int)strcspn(vt, ","), vt);
                vt = val;
            }
        }
        if (k == SET_ADDON)             /* a long title: shorter, the label clear (setting_row's room) */
            vt = fit(F_SMALL, vt, iw - 34 - 14 - ui_text_width(F_ROW, SETTINGS[k].label) - 12 - 16 - 12);
        if (k == SET_PW_PANEL || k == SET_PW_RESET) {
            float my = y + s * rh2 + (rh2 - 6) / 2;
            ui_text(F_ROW, x + 14, my - ui_line_height(F_ROW) / 2 - 1,
                    k == SET_PW_RESET ? SETTINGS[k].label : advanced ? "Advanced" : "Show advanced",
                    C(advanced && k == SET_PW_PANEL ? P_ACCENT : P_TEXT, a), 0);
            if (k == SET_PW_PANEL) {
                float cx = x + iw - 45;
                ui_rect_outline(cx - 10, my - 10, 20, 20, 2, C(P_TEXT, a));
                if (advanced)
                    ui_rect(cx - 6, my - 6, 12, 12, C(P_ACCENT, a));
            }
            continue;
        }
        setting_row(x, y + s * rh2, iw, rh2 - 6, SETTINGS[k].label, vt, foc, pop, a);
    }
    int ri2 = advanced ? -1 : row_install(g);
    if (ri2 >= 0) {
        /* a demo: the full game's row (a full game without music: the music's, one with add-ons in the
         * install folder: theirs), an action (A), no
         * values to step through */
        const char *what = found_inst[g] ? "Install now" : "How to get it";
        float ry = y + ri2 * rh2, rh3 = rh2 - 6, cw = ui_text_width(F_SMALL, what) + 26;
        float bh = rh3 < 30 ? rh3 - 2 : 28, by = ry + (rh3 - bh) / 2;   /* as setting_row's boxes */
        ui_text(F_ROW, x + 14, ry + (rh3 - ui_line_height(F_ROW)) / 2 - 1,
                music_missing(g) ? "Music" : addon_inst[g] ? "Add-ons"
                : vr2_stray[g] ? "Game files" : main_game(g) || vr2_two(g) >= 0 ? "Other versions" : "Full game",
                C(P_TEXT, a), 0);
        if (found_inst[g]) {
            ui_rect(x + iw - 34 - cw, by, cw, bh, C(P_ACCENT, a));
            ui_text(F_SMALL, x + iw - 34 - cw / 2, by + (bh - 28) / 2 + 5, what, C(P_ON_ACCENT, a), 1);
        } else {
            ui_rect_outline(x + iw - 34 - cw, by, cw, bh, 2, C(P_TEXT, 0.6f * a));
            ui_text(F_SMALL, x + iw - 34 - cw / 2, by + (bh - 28) / 2 + 5, what, C(P_TEXT, 0.85f * a), 1);
        }
    }
    if (!advanced) {
        /* where its files are, and its two buttons, Move and Delete (Left and Right choose, A does
         * it): the one chosen yellow while the row has the focus */
        int rf = row_files(g), foc = gmode == 2 && row == rf;
        static const char *const what[2] = { "Move", "Delete" };
        float ry = y + rf * rh2, rh3 = rh2 - 6;
        float bh = rh3 < 30 ? rh3 - 2 : 28, by = ry + (rh3 - bh) / 2, bx = x + iw - 34;
        const char *where = files_where(g);
        /* narrower buttons where the label would be covered (640 x 480), and without the drive's
         * box where even that is not enough (the page's size line names the drive too) */
        float lab = x + 14 + ui_text_width(F_ROW, "Game files") + 12, ww = ui_text_width(F_SMALL, where) + 22;
        float tw = no_move(g) ? -8 : ui_text_width(F_SMALL, what[0]) + ui_text_width(F_SMALL, what[1]) + 8,
              bp = no_move(g) ? 0 : 26;     /* (gibletto's ports and the like: no Move and Delete, their room the drive's) */
        if (bx - tw - 2 * bp - 10 - ww < lab && !no_move(g))
            bp = 16;
        int box = bx - tw - 2 * bp - 10 - ww >= lab;
        for (int b = 1; b >= 0 && !no_move(g); b--) {     /* (gibletto's ports and the like: none) */
            float cw = ui_text_width(F_SMALL, what[b]) + bp;
            bx -= cw;
            if (foc && fbtn == b) {
                ui_rect(bx, by, cw, bh, C(P_ACCENT, a));
                ui_text(F_SMALL, bx + cw / 2, by + (bh - 28) / 2 + 5, what[b], C(P_ON_ACCENT, a), 1);
            } else {
                ui_rect_outline(bx, by, cw, bh, 2, C(P_TEXT, 0.6f * a));
                ui_text(F_SMALL, bx + cw / 2, by + (bh - 28) / 2 + 5, what[b], C(P_TEXT, 0.85f * a), 1);
            }
            bx -= 8;
        }
        ui_text(F_ROW, x + 14, ry + (rh3 - ui_line_height(F_ROW)) / 2 - 1, "Game files", C(P_TEXT, a), 0);
        if (box) {
            ui_rect(bx - 2 - ww, by, ww, bh, C(P_BUTTON, 0.92f * a));
            ui_text(F_SMALL, bx - 2 - ww / 2, by + (bh - 28) / 2 + 5, where, C(P_ON_BUTTON, a), 1);
        }
    }
    if (gmode != 2)
        return;
    /* rows closer than a label is high: the box reaches into the gaps around its row */
    float e = fmaxf(0, (ui_line_height(F_ROW) + 4 - (rh2 - 6)) / 2);
    focus_box(x, y + sm_row * rh2 - e, iw, rh2 - 6 + 2 * e, a, 1);
    char help[512], sz[32];     /* (the longest: MvC2's Frame rate, 326) */
    const char *f = gamecfg_file(GAMES[g].id, gs[g].data);
    float hy = y + nrow * rh2 + (compact ? 8 : 14);
    int res = set_at(g, row) == 0;     /* the Resolution row (the second under a Selected Add-on) */
    if (res && gsz[g].game >= 0 && setv[g][SET_240P] && own_240(g) && res_index(gsz[g].w, gsz[g].h) == RES_DEF)
        snprintf(help, sizeof help, "%s", compact
                 ? "Each line of the game's picture is one line here. 240p on a 15 kHz CRT. On HDMI pick a scanline filter."
                 : "Each line of the game's picture is one line here, nothing lost. A 15 kHz CRT shows it as 240p. "
                   "On HDMI, a scanline filter (the core's OSD, video processing) gives the CRT look.");
    else if (res && gsz[g].game >= 0 && setv[g][SET_240P] && res_index(gsz[g].w, gsz[g].h) == RES_DEF)
        snprintf(help, sizeof help, "%s", compact
                 ? "For 15 kHz CRTs: 240 lines, progressive. No flicker, more FPS, half the vertical resolution "
                   "(experimental)."
                 : "For 15 kHz CRTs: the game's 640 x 480 drawn as 240 lines, progressive. No flicker and more FPS, "
                   "but half the vertical resolution: small text may be hard to read (experimental). HDMI shows "
                   "every line doubled.");
    else if (res && !strcmp(GAMES[g].id, "sunstreak"))
        snprintf(help, sizeof help, "640 x 480 is the game's 4:3 picture, drawn at 320 x 200 (works on 15 kHz CRTs). "
                 "640 x 360 is its 16:9 picture, drawn at that size. 640 x 480 unless set here.");
    else if (res && gsz[g].game)
        snprintf(help, sizeof help, "Stored in the game's own config (%s). Changing it in the game's own menu works "
                 "too.", strrchr(f, '/') ? strrchr(f, '/') + 1 : f);
    else if (res)
        snprintf(help, sizeof help, "The game's resolution: 640 x 480 unless set here (works on 15 kHz CRTs). "
                 "Changing it in the game's own menu works too.");
    else if (row == row_files(g)) {
        long long b = atomic_load(&gs[g].bytes);
        char bt[32];
        bytes_text(bt, sizeof bt, b);
        /* Delete: its mission packs or its expansion go with it (del_goes) */
        int np = 0;
        for (int h = 0; h < NGAMES; h++)
            np += GAMES[h].base && !strcmp(GAMES[h].base, GAMES[g].id);
        if (main_game(g))
            snprintf(help, sizeof help, "Its files: %.150s%s%s%s. Its program and saves are in games/%s on the SD card.",
                     gdata[g], b > 0 ? " (" : "", b > 0 ? bt : "", b > 0 ? ")" : "", GAMES[g].dir);
        else if (ext_game(g))
            snprintf(help, sizeof help, "Its files: %.150s%s%s%s, where its author's setup put them, with the high "
                     "scores.", gdata[g], b > 0 ? " (" : "", b > 0 ? bt : "", b > 0 ? ")" : "");
        else if (fbtn)
            snprintf(help, sizeof help, "Delete removes the game's files%s%s%s, saves included, for good.%s",
                     b > 0 ? " (" : "", b > 0 ? bt : "", b > 0 ? ")" : "", np > 1 ? " Its mission packs go with it."
                     : np ? " Its expansion goes with it." : "");
        else
            snprintf(help, sizeof help, "Its files: %.150s%s%s%s. Move relocates them to another drive.", gdata[g],
                     b > 0 ? " (" : "", b > 0 ? bt : "", b > 0 ? ")" : "");
    }
    else if (row == ri2 && addon_inst[g])
        snprintf(help, sizeof help, "Add-ons for this game are in the install folder (from DOOM + DOOM II). Install puts "
                 "them where Selected Add-on finds them.");
    else if (row == ri2 && (main_game(g) || vr2_two(g) >= 0))
        snprintf(help, sizeof help, "Another version's files: install them from the install folder, or see what "
                 "they are.");
    else if (row == ri2 && music_missing(g))
        snprintf(help, sizeof help, "The game's music: from the install folder (the files, or a CD image Pinedra Collection "
                 "rips), or how to get it.");
    else if (row == ri2 && size_about(sz, sizeof sz, GAMES[g].id))
        snprintf(help, sizeof help, "The full game (about %s on the card): install it from the install folder, or "
                 "see how to get it.", sz);
    else if (row == ri2)
        snprintf(help, sizeof help, "The full game: install it from the install folder, or see how to get it.");
    else if (set_at(g, row) == SET_HZ && atoi(SETTINGS[SET_HZ].val[setv[g][SET_HZ]]) >= 70 && gsz[g].w > 960)
        /* from 70 on the HDMI transmitter doubles 960 pixels a line (driver 0.5.12) */
        snprintf(help, sizeof help, "From 70 fps up, HDMI output is 960 pixels wide (each pixel doubled): wider "
                 "resolutions lose detail. 960 x 540 fits exactly.");
    else if (set_at(g, row) == SET_HZ) {
        /* what the row does, the game's own limit, and what the TV on HDMI takes */
        int st = atomic_load(&tv_state);
        char tv[112];
        if (!hz_ok(g, setv[g][SET_HZ]))
            snprintf(tv, sizeof tv, " %s %s: output unchanged.", st < 0 ? "No TV on HDMI supports"
                     : "This TV doesn't support", SETTINGS[SET_HZ].opt[setv[g][SET_HZ]]);
        else if (st == 1)
            snprintf(tv, sizeof tv, " This TV does FreeSync from %d to %d Hz.", atomic_load(&tv_lo), atomic_load(&tv_hi));
        else if (st == TV_UNKNOWN)
            snprintf(tv, sizeof tv, " Non-25/30/50/60 rates need FreeSync.");
        else
            snprintf(tv, sizeof tv, " %s: only 25/30/50/60.",
                     st == 0 ? "No FreeSync on this TV" : "No TV found on HDMI");
        /* Vertical sync "Off" beside a rate: the screen at the rate, the game not waiting for it
         * (the driver's rule since 0.5.16) */
        snprintf(help, sizeof help, "%s%s%s", setv[g][SET_HZ] > 0 && setv[g][SET_VSYNC] == 1
                 ? "Fixed HDMI rate. Vertical sync is off, so the game doesn't wait."
                 : "Fixed HDMI rate: every frame shown equally long.",
                 hz_top(g) < SETTINGS[SET_HZ].n - 1 ? " Max 70 (the game caps at 72)." : "", tv);
    }
    else if (set_at(g, row) == SET_ADDON) {
        char d[600];
        addon_dir(g, d, sizeof d);
        if (addon_deh(g))
            snprintf(help, sizeof help, "Map packs and mods: .wad files (a .deh of the same name goes along) or folders in "
                     "%.150s. Each add-on has its own saves. GZDoom-only mods don't work.", d);
        else
            snprintf(help, sizeof help, "Map packs: .wad files or folders in %.150s. Each add-on has its own saves.", d);
    }
    else if (set_at(g, row) == SET_VSYNC && setv[g][SET_HZ] > 0)
        snprintf(help, sizeof help, "%s", setv[g][SET_VSYNC] == 1
                 ? "With a fixed frame rate: the output runs at that rate and the game doesn't wait for it."
                 : "With a fixed frame rate, every frame waits for the display. Off: the game runs free at that "
                   "output rate.");
    else if (set_at(g, row) == SET_REGION_MVC2 && compact)
        snprintf(help, sizeof help, "The arcade board's country: its unlock order, difficulty and names. A change "
                 "resets the test menu to its defaults.");
    else if (set_at(g, row) == SET_SCAN && main_game(g))
        snprintf(help, sizeof help, "%s", compact
                 ? "The analog signal when started from here. 15 kHz for TVs, 31 kHz (480p) for VGA monitors "
                   "and scalers."
                 : "The analog signal when Pinedra Collection starts this game (from its own entries under _Other, "
                   "their OSD's). 15 kHz for TVs, 31 kHz (480p) for VGA monitors and scalers.");
    else
        snprintf(help, sizeof help, "%s", set_help(g, set_at(g, row)));
    ui_text_wrap(F_SMALL, x + 14, hy, help, C(P_TEXT, 0.62f * a), iw - 14);
}

static void games_page(float dt)
{
    float a = page_a();
    art_frame();
    if (nshown == 0) {
        float w = compact ? 520 : 640, x = (ui_w - w) / 2, y = TOP + 40;
        char more[96];
        panel(x, y, w, 120, a);
        if (view_v[0]) {
            /* the view of the installed games, and none is */
            snprintf(more, sizeof more, "%s shows all games, to install one.", key_name("Y", input_v[0]));
            ui_text(F_ROW, ui_w / 2, y + 30, "No game installed yet", C(P_TEXT, a), 1);
            ui_text(F_BODY, ui_w / 2, y + 70, more, C(P_TEXT, 0.62f * a), 1);
            return;
        }
        ui_text(F_ROW, ui_w / 2, y + 30, "No games installed", C(P_TEXT, a), 1);
        ui_text(F_BODY, ui_w / 2, y + 70, "Reinstall the Pinedra package to get them back.", C(P_TEXT, 0.62f * a), 1);
        return;
    }
    grid_geo G;
    grid_layout(&G);
    atomic_store(&gt_size, (int)lroundf(G.tw * ui_px) | (int)lroundf(G.th * ui_px) << 16);
    for (int n = 0; n < nshown; n++)
        lift[shown[n]] = sm(lift[shown[n]], n == sel && gmode == 0 ? 1.0f : 0.0f, dt, 14);
    /* the rows' scroll, by whole rows, the rows' tops on the page's. A step up or down to a row that is
     * whole in view (its picture and its name) leaves the view where it is; a step to a row cut off or out
     * of view scrolls it by one row. A jump further (the start, Showing all or installed only) puts the
     * chosen row under the row before it (where more than two show) */
    float vis = (BOTTOM - G.y0 + 6) / G.rh;
    int r = sel / G.cols, full = (int)((BOTTOM + 6 - G.y0 + (compact ? 13 : 18)) / G.rh);
    if (full < 1)
        full = 1;
    if (r < g_top - 1 || r > g_top + full)
        g_top = r - (int)((vis - 0.2f) / 2);
    else if (r < g_top)
        g_top = r;
    else if (r >= g_top + full)
        g_top = r - full + 1;
    if (g_top > G.rows - full)
        g_top = G.rows - full;
    if (g_top < 0)
        g_top = 0;
    sm_scroll = sm(sm_scroll, (float)g_top, dt, 12);

    float e = g_open_e(), ga = a * (1 - smooth01(0.0f, 0.55f, e)), da = a * smooth01(0.35f, 1.0f, e);
    int g = shown[sel];
    if (ga > 0.01f)
        grid_draw(&G, ga, e);
    if (e <= 0)
        return;

    /* the chosen picture, from its place among the pictures to the page's upper left */
    float px, py, pw, ph, rx;
    page_geo(&px, &py, &pw, &ph, &rx);
    /* its place among the pictures as the grid draws it, risen and grown as far as it is chosen
     * there (lift: down while the page is open, up again on the way back), so that it lands where
     * the grid then takes it over */
    float l = lift[g], ls = 1 + 0.05f * l, tw = G.tw * ls, th = G.th * ls;
    float tx = G.x0 + (sel % G.cols) * (G.tw + G.gx) + (G.tw - tw) / 2 + page_x();
    float ty = G.y0 + (sel / G.cols - sm_scroll) * G.rh + (G.th - th) / 2 - 3 * l;
    float x = tx + (px - tx) * e, y = ty + (py - ty) * e, w = tw + (pw - tw) * e, h = th + (ph - th) * e;
    float fb = a * (1 - smooth01(0.0f, 0.35f, e)) * l;      /* the grid's focus, near its place */
    blend_add();
    ui_halo(x, y, w, h, 22, C(P_ACCENT, 0.10f * a * e));
    if (fb > 0.01f)
        ui_halo(x, y, w, h, 16, C(P_ACCENT, (0.16f + 0.10f * sinf(now * 3)) * fb));
    blend_alpha();
    game_picture(g, x, y, w, h, a, ready(g) ? 0 : 1);
    if (fb > 0.01f) {
        int style;
        const char *st = game_state(g, &style);
        focus_box(x - 3, y - 3, w + 6, h + 6, fb, 0);
        if (st[0])
            chip(x + w - 8, y + 8, st, style, fb, 1);
    }
    if (da < 0.01f)
        return;

    /* under it the buttons, rising into place; the right side coming in from the right */
    float k = smooth01(0.35f, 1.0f, e);
    float off = 40 * (1 - k), rw = ui_w - M - rx;
    float ix, iw, y2, sx, sw;           /* the description's place, and the panel's it is clipped to */
    int two;
    if (tate) {
        /* the name and the data beside the picture, the buttons under both, the description below them
         * across the screen */
        float by = py + ph + 14, ty = by + 44 + 62;
        panel(rx + off, TOP, rw, ph + 2, da);
        game_head(g, rx + off + 16, TOP + 12, rw - 32, da, &two);
        game_buttons(g, px, by + 14 * (1 - k), ui_w - 2 * M, da, dt);
        sx = M, sw = ui_w - 2 * M;
        panel(sx, ty + 14 * (1 - k), sw, BOTTOM - ty, da);
        ix = sx + 20, iw = sw - 40, y2 = ty + 16 + 14 * (1 - k);
    } else {
        game_buttons(g, px, py + ph + (compact ? 14 : 18) + 14 * (1 - k), pw, da, dt);
        sx = rx + off, sw = rw;
        panel(rx + off, TOP, rw, BOTTOM - TOP, da);
        ix = rx + off + (compact ? 20 : 30), iw = rw - (compact ? 40 : 60);
        y2 = game_head(g, ix, TOP + (compact ? 16 : 24), iw, da, &two);
        ui_rect(ix, y2 - (compact ? 4 : 6), iw, fmaxf(1.2f, 2 / ui_px), C(P_TEXT, 0.12f * da));
        y2 += compact ? 8 : 12;
    }
    /* the description, or the settings over it */
    sm_set = sm(sm_set, gmode == 2 ? 1.0f : 0.0f, dt, 16);
    if (g != desc_g || gmode == 0)
        desc_g = g, desc_scroll = sm_desc = 0;
    if (sm_set < 0.99f) {
        /* where it is longer than the panel, it scrolls (up and down) in a window that ends at the
         * panel's foot, with a bar on the right as the guide's */
        float dy = y2 + (compact ? 0 : 4), view = BOTTOM - (compact ? 12 : 20) - dy;
        float tw = iw, th = ui_text_wrap_height(F_BODY, game_desc(g), tw);
        if (th > view)
            tw = iw - 14, th = ui_text_wrap_height(F_BODY, game_desc(g), tw);
        desc_most = fmaxf(0, th - view);
        desc_scroll = fminf(fmaxf(desc_scroll, 0), desc_most);
        sm_desc = sm(sm_desc, desc_scroll, dt, 14);
        float da2 = da * (1 - sm_set);
        if (desc_most > 0) {
            vb_flush();
            glEnable(GL_SCISSOR_TEST);
            ui_scissor(sx, dy - 2, sw, view + 2);
        }
        ui_text_wrap(F_BODY, ix, dy - sm_desc, game_desc(g), C(P_TEXT, 0.85f * da2), tw);
        if (desc_most > 0) {
            vb_flush();
            glDisable(GL_SCISSOR_TEST);
            float bx = ix + iw - 4, bh = fmaxf(24, view * view / th);
            ui_rect(bx, dy, 4, view, C(P_TEXT, 0.12f * da2));
            ui_rect(bx, dy + (view - bh) * sm_desc / desc_most, 4, bh, C(P_ACCENT, da2));
        }
    } else
        desc_most = 0;
    if (sm_set > 0.01f)
        game_settings(g, ix + 24 * (1 - sm_set), y2, iw, BOTTOM - (compact ? 10 : 16), da * sm_set, two, dt);
}

/* ---- the install dialog -------------------------------------------------------------------- */

static void vquad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, col c0, col c1, col c2,
                  col c3)
{
    vb_texture(0);
    vb_put(x0, y0, 0, 0, 0, c0); vb_put(x1, y1, 0, 0, 0, c1); vb_put(x2, y2, 0, 0, 0, c2);
    vb_put(x0, y0, 0, 0, 0, c0); vb_put(x2, y2, 0, 0, 0, c2); vb_put(x3, y3, 0, 0, 0, c3);
}

/* a ring's piece from angle a0 to a1 (radians, 0 up, clockwise) between radii r0 and r1, in small
 * pieces (the core walks each triangle's box); colours along the angle (c0 to c1) and across the
 * ring (inner ci = c, outer co = c with the outer alpha factor) */
static void arc(float cx, float cy, float r0, float r1, float a0, float a1, col c0, col c1, float outer)
{
    int n = (int)(fabsf(a1 - a0) / 6.2832f * 96) + 1;
    for (int i = 0; i < n; i++) {
        float t0 = (float)i / n, t1 = (float)(i + 1) / n;
        float b0 = a0 + (a1 - a0) * t0, b1 = a0 + (a1 - a0) * t1;
        col k0 = mixcol(c0, c1, t0), k1 = mixcol(c0, c1, t1), o0 = k0, o1 = k1;
        o0.a *= outer, o1.a *= outer;
        float s0 = sinf(b0), q0 = -cosf(b0), s1 = sinf(b1), q1 = -cosf(b1);
        vquad(cx + r0 * s0, cy + r0 * q0, cx + r1 * s0, cy + r1 * q0, cx + r1 * s1, cy + r1 * q1, cx + r0 * s1,
              cy + r0 * q1, k0, o0, o1, k1);
    }
}

static void glow_dot(float x, float y, float r, col c) { arc(x, y, 0, r, 0, 6.2832f, c, c, 0); }

/* a straight stroke w wide from (x0, y0) to (x1, y1): its sides across its own direction */
static void stroke(float x0, float y0, float x1, float y1, float w, col c)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f)
        return;
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    vquad(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c, c, c, c);
}

/* a button: yellow with black text and the focus cue when focused, else outlined (the choice
 * beside it) */
/* a button with its label in the font f (F_ROW: the pages' and dialogs'; F_SMALL: a small one) */
static void button_f(float x, float y, float w, float h, const char *label, float a, int focused, int f)
{
    float ty = y + (h - ui_line_height(f)) / 2 - 1;
    if (!focused) {
        ui_rect(x, y, w, h, C(P_PANEL, a));
        ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, 0.7f * a));
        ui_text(f, x + w / 2, ty, label, C(P_ACCENT, a), 1);
        return;
    }
    float glow = 0.5f + 0.5f * sinf(now * 3), k = f == F_SMALL ? 0.5f : 1;
    blend_add();
    ui_halo(x, y, w, h, 18 * k, C(P_ACCENT, (0.20f + 0.14f * glow) * a));
    blend_alpha();
    ui_rect(x, y, w, h, C(P_ACCENT, a));
    ui_text(f, x + w / 2, ty, label, C(P_ON_ACCENT, a), 1);
    focus_box(x - 4 * k, y - 4 * k, w + 8 * k, h + 8 * k, a, 0);
}

static void button(float x, float y, float w, float h, const char *label, float a, int focused)
{
    button_f(x, y, w, h, label, a, focused, F_ROW);
}

/* The install window's ring. While it runs
 * (st 1): the part done, lit, a shimmer running along it, in it the percent (or TOP) and SUB below. With
 * ACTIVITY, where no part can be told, a piece that turns. At the end (st 2) a burst and a check drawn, FIN
 * seconds ago. After a failure (st 3) the ring empty, "!" in it. PART: the part shown, which follows TARGET, the
 * caller's to keep */
static void ring_gauge(float gx, float gy, float R, float th, int st, float target, int activity, const char *top,
                       const char *sub, float *part, float fin, float dt, float a)
{
    char t[16];
    *part = sm(*part, target, dt, 5);
    vb_texture(0);
    blend_alpha();
    arc(gx, gy, R - th, R, 0, 6.2832f, C(P_TEXT, 0.12f * a), C(P_TEXT, 0.12f * a), 1);
    if (activity) {
        float start = fmodf(now * 3.5f, 6.2832f);
        arc(gx, gy, R - th, R, start, start + 1.4f, C(P_ACCENT, 0.25f * a), C(P_ACCENT, a), 1);
    } else if (st != 3) {
        float end = 6.2832f * *part;
        arc(gx, gy, R - th, R, 0, end, C(P_ACCENT, 0.55f * a), C(P_ACCENT, a), 1);
        blend_add();
        /* light around the filled part, brighter when done */
        float lit = st == 2 ? 0.3f + 0.25f * expf(-fin * 2) + 0.08f * sinf(now * 4) : 0.18f;
        arc(gx, gy, R, R + 16, 0, end, C(P_ACCENT, 0.5f * lit * a), C(P_ACCENT, lit * a), 0);
        arc(gx, gy, R - th - 12, R - th, 0, end, C(P_ACCENT, 0), C(P_ACCENT, 0), 0);
        if (st == 1) {
            /* a shimmer running along the filled part (the glow at its head and the four sparks
             * circling the ring were taken out) */
            float sp = fmodf(now * 0.8f, 1.0f) * end;
            /* its tail no further back than the ring's start, 12 o'clock, its fade as it would be there
             * (0.24.2: it reached back past 12 o'clock) */
            float s0 = fmaxf(0, sp - 0.35f);
            if (sp > s0)
                arc(gx, gy, R - th, R, s0, sp, C(P_TEXT, 0.45f * a * (s0 - (sp - 0.35f)) / 0.35f),
                    C(P_TEXT, 0.45f * a), 1);
        }
        if (st == 2) {
            /* a burst, and the check drawn */
            float k2 = fminf(1, fin / 1.1f);
            for (int i = 0; i < 28; i++) {
                float ang = i * 6.2832f / 28 + 0.2f, d = R + 8 + 110 * (1 - (1 - k2) * (1 - k2));
                glow_dot(gx + d * sinf(ang), gy - d * cosf(ang), 7 * (1 - k2) + 1, C(i % 2 ? P_ACCENT : P_TEXT, (1 - k2) * a));
            }
            blend_alpha();
            /* the check: a short stroke down to the bottom point, a long one up, drawn in turn */
            float k = fminf(1, fin / 0.45f), w2 = th * 0.85f;
            float x0 = gx - R * 0.36f, y0 = gy + R * 0.02f, x1 = gx - R * 0.10f, y1 = gy + R * 0.28f,
                  x2 = gx + R * 0.38f, y2 = gy - R * 0.26f;
            float k1 = fminf(1, k / 0.35f), kk = fmaxf(0, (k - 0.35f) / 0.65f);
            col cm = C(P_ACCENT, a);
            stroke(x0, y0, x0 + (x1 - x0) * k1, y0 + (y1 - y0) * k1, w2, cm);
            ui_disc(x0, y0, w2 / 2, cm);
            if (kk > 0) {
                ui_disc(x1, y1, w2 / 2, cm);
                float fx = x1 + (x2 - x1) * kk, fy = y1 + (y2 - y1) * kk;
                stroke(x1, y1, fx, fy, w2, cm);
                ui_disc(fx, fy, w2 / 2, cm);
            }
        }
        blend_alpha();
    }
    if (st == 1) {
        snprintf(t, sizeof t, "%d%%", (int)(*part * 100 + 0.5f));
        int pf = compact ? F_HEAD : F_TITLE;
        ui_text(pf, gx, gy - ui_line_height(pf) * 0.62f, top ? top : t, C(P_TEXT, a), 1);
        ui_text(F_SMALL, gx, gy + ui_line_height(pf) * 0.42f, sub, C(P_TEXT, 0.62f * a), 1);
    } else if (st == 3) {
        ui_text(compact ? F_HEAD : F_TITLE, gx, gy - ui_line_height(compact ? F_HEAD : F_TITLE) * 0.62f, "!",
                C(P_TEXT, a), 1);
    }
}

/* a bug report's state, one line; NULL while there is none */
static const char *report_text(char *buf, size_t n)
{
    int st = atomic_load(&rep_state);
    if (st == 1)
        snprintf(buf, n, "Saving a bug report ...");
    else if (st == 2)
        snprintf(buf, n, "Bug report saved: %s", rep_path);
    else if (st == 3)
        snprintf(buf, n, "Couldn't save a bug report");
    else
        return NULL;
    return buf;
}

static void error_screen(void)
{
    float a = fminf(1, now / 0.4f);
    float x = M, w = ui_w - 2 * M, h = BOTTOM - TOP;
    panel(x, TOP, w, h, a);
    int tf = compact ? F_HEAD : F_TITLE;
    float px = x + (compact ? 20 : 32), iw = w - 2 * (px - x), y = TOP + (compact ? 16 : 24);
    char t[300];
    snprintf(t, sizeof t, "%s stopped", err_name);
    ui_text(tf, px, y, fit(tf, t, iw), C(P_TEXT, a), 0);
    y += ui_line_height(tf) + (compact ? 6 : 12);
    y += ui_text_wrap(F_BODY, px, y, err_how(t, sizeof t), C(P_TEXT, a), iw) + 4;
    y += ui_text_wrap(F_BODY, px, y, "A bug report contains the log, the versions and the settings. Please send it "
                      "along with what you were doing.", C(P_TEXT, 0.85f * a), iw) + (compact ? 8 : 14);
    ui_text(F_SMALL, px, y, "Last lines of the log:", C(P_TEXT, 0.62f * a), 0);
    y += ui_line_height(F_SMALL) + 4;
    /* the lines that fit above the report's line and the buttons */
    float bh = compact ? 44 : 56, by = TOP + h - bh - (compact ? 16 : 28);
    float lh = ui_line_height(F_SMALL) + 2, ry = by - lh - (compact ? 10 : 16);
    int k = (int)((ry - 6 - y) / lh);
    k = k < 0 ? 0 : k > nerr ? nerr : k;
    for (int i = nerr - k; i < nerr; i++, y += lh)
        ui_text(F_SMALL, px + 14, y, fit(F_SMALL, err_lines[i], iw - 14), C(P_TEXT, 0.75f * a), 0);
    if (report_text(t, sizeof t))
        ui_text(F_SMALL, px, ry, fit(F_SMALL, t, iw), C(atomic_load(&rep_state) == 2 ? P_ACCENT : P_TEXT, a), 0);
    float bw = compact ? 250 : 300, gap = compact ? 24 : 36;
    if (tate)
        gap = 16, bw = (iw - gap) / 2;  /* (a screen on its side: the two share the panel's width) */
    button(px, by, bw, bh, "Back to the menu", a, err_btn == 0);
    button(px + bw + gap, by, bw, bh, atomic_load(&rep_state) == 1 ? "Saving ..." : "Save a bug report", a,
           err_btn == 1);
}

/* One install, one window (0.48.0): after the game's files come its program, and for some games the files its
 * program reads (eng_start), in the same window with the same ring. Whether that follows the files of game G */
static int eng_follows(int g)
{
    return !dlg_addons && gs[g].avail && (!gs[g].installed || vr2_game(g));
}

/* what a game's prepare.sh does with the player's files, for the install window: a heading, and under it from
 * what. A game without a line here gets the general one */
static const char *prep_text(int g, int from)
{
    static const struct { const char *id, *what, *from; } T[] = {
        { "gigawing2", "Checking the game's ROMs", "Each ROM in gwing2.zip is read and compared" },
        { "zerogunner2", "Checking the game's ROMs", "Each ROM in zerogu2.zip is read and compared" },
        { "kofneowave", "Checking the game's ROMs", "Each ROM in kofnw.zip is read and compared" },
        { "chaosfield", "Unpacking the game's disc", "The files come from the disc image gdl-0025.chd" },
        { "virtuatennis2", "Unpacking the game's disc", "The game's file comes from the disc image gds-0015a.chd" },
        { "virtuafighter4", "Unpacking the game's disc", "The game's file comes from the disc image gds-0036f.chd" },
        { "borderdown", "Unpacking the game's disc", "The files come from the disc image gdl-0023a.chd" },
        { "powerstone2", "Unpacking the game's disc", "The files come from your disc image" },
        { "crazytaxi", "Unpacking the game's files", "The files come from your ROM sets or disc image" },
        { "pilotwings64", "Unpacking the game's data", "Graphics, levels and sound come from your cartridge dump" },
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++)
        if (!strcmp(GAMES[g].id, T[i].id))
            return from ? T[i].from : T[i].what;
    return from ? "They are made from your own files" : "Preparing the game's files";
}

/* the ring's part for the whole install: the game's files up to W, then the engine's steps, each its share of the
 * rest: the Pinedra release's files (phase 0), a download (1, 3), a setup or the game's files made (2, 4). It
 * never goes back (a game with fewer steps than its kind has skips ahead) */
static float eng_part(int g, float w)
{
    static float most;
    static float of = -1;
    if (of != t_eng)
        of = t_eng, most = w;
    int ph = atomic_load(&eng_phase), more = vr2_game(g) || main_game(g) || ext_game(g);
    long long dn = atomic_load(&eng_done), tot = atomic_load(&eng_total);
    float k = tot > 0 ? fminf(1, (float)((double)dn / (double)tot)) : 0, lo = 0, hi = 1;
    if (ph == 5)                        /* a step of its own: the ring starts again */
        return most = k;
    if (eng_prep || ph == 2 || ph == 4)
        lo = eng_prep ? 0 : 0.8f;
    else if (ph)
        lo = 0.45f, hi = 0.8f;
    else {
        /* the kept package is read through first, which takes most of this step's time */
        k = fmaxf(k, 0.95f * atomic_load(&eng_read) / 1000.0f);
        hi = more ? 0.45f : 1;
    }
    most = fmaxf(most, w + (1 - w) * (lo + (hi - lo) * k));
    return most;
}

static void install_dialog(float dt)
{
    if (dlg_rescan && !pk.open) {
        dlg_rescan = 0;
        dlg_look();                     /* (dlg_row stays: the row keeps the focus) */
    }
    static const char ps1_option[] = "Optional: put a USA Tomb Raider PlayStation CHD or CUE/BIN beside the GOG setup in the install folder for its movies, music and loading screens.";
    int g = dlg, st = atomic_load(&iprog.state);
    /* the game's files are there and its program is being installed, or asked about (ini_dialog), or it failed; the
     * frame in which the files' install has just ended is part of it */
    int eng = st == 2 && (eng_g == g || ini_g == g || t_done < 0);
    if (eng)
        st = eng_g == g && atomic_load(&eng_state) == 3 ? 3 : 1;
    int openlara = !strcmp(GAMES[g].id, "openlara");
    const char *ps1_name = strrchr(plan.ps1_image, '/');
    ps1_name = ps1_name ? ps1_name + 1 : plan.ps1_image;
    float a = fminf(1, (now - t_dlg) / 0.2f);
    float x = M, w = ui_w - 2 * M, y = TOP, h = BOTTOM - TOP;
    panel(x, y, w, h, a);
    float px = x + (compact ? 20 : 32), iw = w - (compact ? 40 : 64), ty = y + (compact ? 16 : 24);
    int tf = compact ? F_HEAD : F_TITLE;
    char t[INST_PATH + 256], s1[64], s2[64];
    if (dlg_ps1_launch && st == 0)
        snprintf(t, sizeof t, "Import PlayStation media?");
    else if (eng || (st == 1 && eng_follows(g)))
        snprintf(t, sizeof t, eng && dlg_eng && eng_prep ? "Preparing %s" : eng && dlg_eng && (eng_next == ENG_UPDATE || main_older(g))
                 ? "Updating %s" : "Installing %s", GAMES[g].name);
    else if (st == 1)
        snprintf(t, sizeof t, dlg_demo ? dl_full(g) ? "Downloading the game" : "Downloading the demo"
                 : dlg_addons ? "Installing the add-ons" : "Installing game files");
    else if (dlg_addons)
        snprintf(t, sizeof t, st == 2 ? "%s's add-ons are in place" : "%s's add-ons", GAMES[g].name);
    else
        snprintf(t, sizeof t, st == 2 ? "%s is ready" : dlg_demo ? dl_full(g) ? "Get %s" : "%s: the demo" : "Install %s",
                 GAMES[g].name);
    ui_text(tf, px, ty, t, C(P_TEXT, a), 0);
    float cy0 = ty + ui_line_height(tf) * 1.55f, lh = ui_line_height(F_BODY) * 1.38f;
    float bh = compact ? 46 : 54, by = y + h - bh - (compact ? 16 : 24);
    float most = dlg_most;              /* last frame's measure: the view below scrolls where it is > 0 */
    dlg_most = 0;

    if (st == 0 && dlg_demo) {
        long long size = 0;
        const char *host = install_demo(GAMES[g].id, &size);
        float yy = cy0;
        bytes_text(s1, sizeof s1, size);
        snprintf(t, sizeof t, "Pinedra Collection downloads %s%s from %s (%s), verifies it and installs it into %s.",
                 GAMES[g].name, dl_full(g) ? "" : "'s demo", host ? host : "?", s1, gdata[g]);
        yy += ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, a), iw) + 10;
        {
            long long fin, peak = install_demo_space(GAMES[g].id, &fin), fr = room_at(gdata[g]);
            char ft[64];
            bytes_text(s1, sizeof s1, fin);
            bytes_text(s2, sizeof s2, peak);
            free_text(ft, sizeof ft, fr);
            int low = fr >= 0 && fr < peak;
            snprintf(t, sizeof t, "Needs %s on the card, %s during install%s%s", s1, s2, ft,
                     low ? ": not enough." : ".");
            yy += ui_text_wrap(F_BODY, px, yy, t, C(low ? P_ACCENT : P_TEXT, 0.9f * a), iw) + 10;
        }
        if (!strcmp(GAMES[g].id, "glexcess")) {
            /* (0.25.0: its textures out of the source release, its author's soundtrack beside them) */
            snprintf(t, sizeof t, "Its textures come from the demo's source release (GPL), its soundtrack is Paolo "
                     "Martella's own music: neither is part of the Pinedra package. Each file is checked to be the one "
                     "the port was made with.");
            ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, 0.85f * a), iw);
        } else if (!strcmp(GAMES[g].id, "voodoo-lights")) {
            /* its five textures, loose files of the CD's folder as the archive serves them */
            snprintf(t, sizeof t, "Its textures are Sergio Duarte's own, from the screensaver's folder on the CD \"The "
                     "Best of Down Under Games\" (1997): not part of the Pinedra package. Each file is checked to be the "
                     "one the port was made with.");
            ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, 0.85f * a), iw);
        } else if (!strcmp(GAMES[g].dir, "sunstreak")) {
            /* its program is in the package, its files come from the release that program was made for */
            snprintf(t, sizeof t, "Its pictures, music and rules are the author's own, from the port's release: not part "
                     "of the Pinedra package. The download is checked to be the release the program was made for.");
            ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, 0.85f * a), iw);
        } else if (dl_full(g)) {
            snprintf(t, sizeof t, "%s is freeware, so it isn't part of the Pinedra package. The download is checked to be "
                     "the archive the game's engine installs from (its readme comes with it).", GAMES[g].name);
            ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, 0.85f * a), iw);
        } else {
            yy += ui_text_wrap(F_BODY, px, yy, "Its makers allow copies for personal, non-commercial use (their license "
                               "comes with it), so the demo isn't part of the Pinedra package.", C(P_TEXT, 0.85f * a), iw) + 10;
            ui_text_wrap(F_BODY, px, yy, "For the full game, see the Full game row in the game's settings.", C(P_TEXT, 0.7f * a), iw);
        }
        button(px, by, ui_text_width(F_ROW, "Download") + 80, bh, "Download", a, 1);
        return;
    }
    if (st == 0 && dlg_wait) {
        ui_text(F_BODY, px, cy0, "Checking the install folder ...", C(P_TEXT, a), 0);
        return;
    }
    if (st == 0 && dlg_ps1_launch && !ps1_media_in_plan(&plan)) {
        ui_text_wrap(F_BODY, px, cy0, "No verified PlayStation media is staged.", C(P_TEXT, a), iw);
        button(px, by, ui_text_width(F_ROW, "Play now") + 80, bh, "Play now", a, 1);
        return;
    }
    if (st == 0 && !(plan.complete && (plan.nfiles || *plan.ps1_image))) {
        /* nothing (or not enough) there: how to get the files */
        float yy = cy0;
        if (plan.complete) {
            const char *mw = music_missing(g) ? install_music_way(GAMES[g].id) : NULL;
            /* a version that is not there yet: its files */
            const char *ow = mw ? NULL : vr2_two(g) >= 0 ? vr2_other(g) : main_other(g);
            yy += ui_text_wrap(F_BODY, px, yy, mw ? mw : ow ? ow : "All files are already in place.", C(P_TEXT, a), iw);
            if (ow) {
                yy += 10;
                ui_text(F_SMALL, px, yy, "The install folder:", C(P_TEXT, 0.62f * a), 0);
                yy += ui_line_height(F_SMALL) * 1.4f;
                snprintf(t, sizeof t, "%s/install", root);
                yy += ui_text_wrap(F_BODY, px, yy, t, C(P_ACCENT, a), iw);
            }
            if (openlara)
                ui_text_wrap(F_SMALL, px, yy + 6, ps1_option, C(P_TEXT, 0.8f * a), iw);
            return;
        }
        /* where it is sold, then the ways, numbered: GOG's setup file first (install.c); in a window above
         * the button that scrolls where they don't fit, a bar on its right */
        float view = by - 12 - cy0, iwf = iw;
        dlg_scroll = fminf(fmaxf(dlg_scroll, 0), most);
        sm_dlg = sm(sm_dlg, dlg_scroll, dt, 14);
        if (most > 0) {
            iw -= 14;
            vb_flush();
            glEnable(GL_SCISSOR_TEST);
            ui_scissor(x, cy0 - 2, w, view + 2);
        }
        yy -= sm_dlg;
        char w[2][512];
        int nw = install_ways(GAMES[g].id, w[0], sizeof w[0], w[1], sizeof w[1]);
        snprintf(t, sizeof t, "%s %s", install_sold(GAMES[g].id), nw > 1 ? "Two ways to install it:" : "To install it:");
        yy += ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, a), iw) + 8;
        float ind = ui_text_width(F_BODY, "2. ") + 4;
        for (int i = 0; i < nw; i++) {
            if (nw > 1) {
                snprintf(t, sizeof t, "%d.", i + 1);
                ui_text(F_BODY, px, yy, t, C(P_ACCENT, a), 0);
            }
            yy += ui_text_wrap(F_BODY, px + (nw > 1 ? ind : 0), yy, w[i], C(P_TEXT, 0.9f * a),
                               iw - (nw > 1 ? ind : 0)) + 8;
        }
        if (openlara) {
            if (*ps1_name) {
                snprintf(t, sizeof t, "Found PlayStation disc: %s. Add the PC game to continue.", ps1_name);
                yy += ui_text_wrap(F_BODY, px, yy, t, C(P_ACCENT, a), iw) + 8;
            } else
                yy += ui_text_wrap(F_BODY, px, yy, ps1_option, C(P_TEXT, 0.9f * a), iw) + 8;
        }
        yy += 4;
        {
            /* the room the game takes and the card's, on the install folder's line (at 640 x 480 the
             * page has no line to spare) */
            char sz[32];
            long long fr = room_at(gdata[g]);
            int mb = size_about(sz, sizeof sz, GAMES[g].id), low = mb > 0 && fr >= 0 && fr < mb * 1000000LL;
            bytes_text(s1, sizeof s1, fr);
            if (openlara && fr >= 0)
                snprintf(t, sizeof t, "The install folder (the card has %s free):", s1);
            else if (openlara)
                snprintf(t, sizeof t, "The install folder:");
            else if (mb > 0 && fr >= 0)
                snprintf(t, sizeof t, "The install folder (about %s needed, the card has %s%s free):", sz,
                         low ? "only " : "", s1);
            else if (fr >= 0)
                snprintf(t, sizeof t, "The install folder (the card has %s free):", s1);
            else if (mb > 0)
                snprintf(t, sizeof t, "The install folder (about %s needed):", sz);
            else
                snprintf(t, sizeof t, "The install folder:");
            ui_text(F_SMALL, px, yy, fit(F_SMALL, t, iw), C(low ? P_ACCENT : P_TEXT, (low ? 1 : 0.62f) * a), 0);
        }
        yy += ui_line_height(F_SMALL) * 1.4f;
        snprintf(t, sizeof t, "%s/install", root);
        yy += ui_text_wrap(F_BODY, px, yy, t, C(P_ACCENT, a), iw) + 12;
        if (plan.nfiles) {
            snprintf(t, sizeof t, "Some files are there, but %s is missing.", plan.missing);
            yy += ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, a), iw) + 6;
            /* Quake's 2021 edition keeps its own data in a folder "rerelease", under the same folder
             * names as the original's beside it: the wrong id1 is easily taken */
            if (plan.rerelease)
                yy += ui_text_wrap(F_BODY, px, yy, "These come from a folder \"rerelease\", the 2021 edition's data. "
                                   "Copy the folder of the same name next to \"rerelease\" instead.",
                                   C(P_TEXT, a), iw) + 6;
        }
        if (plan.unreadable)
            yy += ui_text_wrap(F_BODY, px, yy, "Couldn't read a setup file there: either innoextract doesn't support "
                               "it, or its .bin parts are missing.", C(P_TEXT, a), iw) + 6;
        float th = yy + sm_dlg - cy0;
        dlg_most = fmaxf(0, th - 12 - view);
        if (most > 0) {
            vb_flush();
            glDisable(GL_SCISSOR_TEST);
            float bx = px + iwf - 4, bl = fmaxf(24, view * view / th);
            ui_rect(bx, cy0, 4, view, C(P_TEXT, 0.12f * a));
            ui_rect(bx, cy0 + (view - bl) * sm_dlg / most, 4, bl, C(P_ACCENT, a));
        }
        button(px, by, ui_text_width(F_ROW, "Check again") + 60, bh, "Check again", a, 1);
        return;
    }
    if (st == 0) {
        /* found: what is going to happen */
        float yy = cy0;
        bytes_text(s1, sizeof s1, plan.total - plan.rip);    /* rip: the gauge's weight, no file */
        if (plan.ps1_multiple)
            snprintf(t, sizeof t, "Found multiple PlayStation disc images");
        else if (*ps1_name)
            snprintf(t, sizeof t, "Found PlayStation disc: %s", ps1_name);
        else
            snprintf(t, sizeof t, "Found: %d file%s, %s", plan.nfiles, plan.nfiles == 1 ? "" : "s", s1);
        ui_text(F_ROW, px, yy, fit(F_ROW, t, iw), C(P_ACCENT, a), 0);
        yy += lh * 1.15f;
        if (plan.ninst) {
            const char *b = strrchr(plan.inst[0], '/');
            snprintf(t, sizeof t, "From %s%s", b ? b + 1 : plan.inst[0], plan.ninst > 1 ? " and others" : "");
        } else {
            snprintf(t, sizeof t, "From the install folder");
        }
        yy += ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, 0.9f * a), iw);
        snprintf(t, sizeof t, "To %s", gdata[g]);
        yy += ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, 0.9f * a), iw);
        if (plan.nlang > 1 && !dlg_ps1_launch) {
            /* the setup file holds the game's files once per language: a setting's row, whose menu lists
             * them (Up from the button reaches it) */
            float rh = compact ? 36 : 46, e = fmaxf(0, (ui_line_height(F_ROW) + 4 - (rh - 6)) / 2);
            int foc = dlg_row == 1;
            yy += 6;
            if (foc)
                focus_box(px, yy - e, iw, rh - 6 + 2 * e, a, 1);
            setting_row(px, yy, iw, rh - 6, "Language", lang_name(plan.language), foc,
                        foc ? 1 + 0.12f * expf(-(now - t_value) * 10) : 1, a);
            yy += rh + 2;
        }
        if (openlara) {
            if (plan.ps1_multiple)
                yy += ui_text_wrap(F_SMALL, px, yy, "Leave one verified Tomb Raider disc image in the install folder.", C(P_ACCENT, a), iw);
            else if (*ps1_name) {
                snprintf(t, sizeof t, "About %d MB installed with PlayStation media.", INST_OPENLARA_HYBRID_MB);
                yy += ui_text_wrap(F_SMALL, px, yy, t, C(P_TEXT, 0.8f * a), iw);
            } else
                yy += ui_text_wrap(F_SMALL, px, yy, ps1_option, C(P_TEXT, 0.8f * a), iw);
        } else if (plan.ncd)
            yy += ui_text_wrap(F_BODY, px, yy, plan.ncd > 1 ? "Music: ripped from the games' CD images to Ogg, a few "
                               "minutes after the files." : "Music: ripped from the game's CD image to "
                               "Ogg, a few minutes after the files.", C(P_TEXT, 0.8f * a), iw);
        if (*plan.also) {
            snprintf(t, sizeof t, "Also for: %s", plan.also);
            yy += ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, 0.8f * a), iw);
        }
        int bg = base_of(g);
        if (bg >= 0 && !base_ok(g) && !strstr(plan.also, GAMES[bg].name)) {
            snprintf(t, sizeof t, "It also needs %s's full game, which isn't in the install folder.",
                     GAMES[bg].name);
            yy += ui_text_wrap(F_BODY, px, yy, t, C(P_TEXT, 0.8f * a), iw);
        }
        yy += 8;
        int show = openlara ? (compact ? 1 : 3) : (compact ? 3 : 5);
        for (int i = 0; i < plan.nfiles && i < show; i++) {
            const char *b = strrchr(plan.files[i].dst, '/');
            bytes_text(s2, sizeof s2, plan.files[i].size);
            snprintf(t, sizeof t, "%s   %s", b ? b + 1 : plan.files[i].dst, s2);
            ui_text(F_SMALL, px + 14, yy, fit(F_SMALL, t, iw - 14), C(P_TEXT, 0.75f * a), 0);
            yy += ui_line_height(F_SMALL) * 1.35f;
        }
        if (plan.nfiles > show) {
            snprintf(t, sizeof t, "and %d more", plan.nfiles - show);
            ui_text(F_SMALL, px + 14, yy, t, C(P_TEXT, 0.6f * a), 0);
            yy += ui_line_height(F_SMALL) * 1.35f;
        }
        char ft[64];
        long long fr = card_free();      /* the setup files unpack beside themselves, in the install folder */
        long long space = plan.unpack ? plan.unpack + (32ll << 20) : 0;
        int low = space && fr >= 0 && fr < space;
        free_text(ft, sizeof ft, fr);
        if (*plan.ps1_image) {
            bytes_text(s2, sizeof s2, space);
            snprintf(t, sizeof t, "Allow %s of temporary space%s. The staged PlayStation image%s will be removed after installation succeeds.",
                     s2, ft, plan.ninst ? " and setup file" : "");
        } else if (plan.ninst) {
            bytes_text(s2, sizeof s2, plan.unpack);
            snprintf(t, sizeof t, "The %s gets unpacked next to itself (%s for a moment), then deleted%s%s",
                     plan_7z() ? "archive" : "setup file", s2, ft, low ? ": not enough." : ".");
        } else {
            snprintf(t, sizeof t, "The files get moved out of the install folder, so there's no second copy on the "
                "card%s.", ft);
        }
        ui_text_wrap(F_SMALL, px, yy + 6, t, C(low ? P_ACCENT : P_TEXT, (low ? 1 : 0.62f) * a), iw);
        if (dlg_ps1_launch) {
            float bw = ui_text_width(F_ROW, "Play now") + 80;
            button(px, by, bw, bh, "Play now", a, !dlg_ps1_choice || plan.ps1_multiple);
            if (!plan.ps1_multiple)
                button(px + bw + 16, by, ui_text_width(F_ROW, "Import PS1") + 80, bh, "Import PS1", a, dlg_ps1_choice);
        } else
            button(px, by, ui_text_width(F_ROW, "Install") + 80, bh, "Install", a, !(plan.nlang > 1 && dlg_row == 1));
        return;
    }

    /* running, done, failed: the gauge */
    float R = compact ? 72 : 104, th = compact ? 13 : 18;
    float gx = px + R + 18, gy = cy0 + R + (compact ? 14 : 26);
    if (tate)
        gx = x + w / 2;                 /* (a screen on its side: the ring in the middle, its lines under it) */
    long long done = atomic_load(&iprog.done);
    int ph = atomic_load(&iprog.phase);
    int ps1_staging = st == 1 && ph == 5;
    long long total = plan.total > 0 ? plan.total : 0;
    if (done < 0)
        done = 0;
    if (done > total)
        done = total;
    long long remaining = total - done;
    int activity = st == 1 && (ps1_staging || remaining == 0);
    float target = st == 2 ? 1 : total > 0 ? (float)done / (float)total : 0;
    /* the files' share of the whole ring: most of it where they are unpacked or downloaded, little where they are
     * moved on the card */
    float wf = dlg_eng ? 0 : plan.ninst || plan.ncd || dlg_demo ? 0.6f : 0.15f;
    int eph = atomic_load(&eng_phase), efs = atomic_load(&eng_files);
    long long edn = atomic_load(&eng_done), etot = atomic_load(&eng_total);
    if (eng) {
        if (eng_prep && !eph)
            eph = 4;
        ps1_staging = 0;
        activity = 0;                   /* the part done so far stays in sight */
        target = eng_g == g ? eng_part(g, wf) : wf;
    } else if (st == 1 && !ps1_staging && eng_follows(g))
        target *= wf, activity = 0;
    ring_gauge(gx, gy, R, th, st, target, activity, ps1_staging ? "PS1" : activity ? "..." : NULL,
               eng ? eph == 1 || eph == 3 ? "downloading" : eph == 4 ? "preparing" : eph == 5 ? "repacking" : "installing"
               : ps1_staging ? "preparing" : activity ? "finishing" : ph == 4 ? "CD image" : ph == 3 ? "music"
               : ph == 2 ? "downloading" : ph ? "installing" : "unpacking",
               &gauge, t_done >= 0 ? now - t_done : 0, dt, a);

    /* the information beside it */
    float ix = gx + R + (compact ? 26 : 44), iw2 = x + w - ix - (compact ? 20 : 32), yy = gy - R + 6;
    if (tate)
        ix = px, iw2 = x + w - px - 20, yy = gy + R + 24;
    if (eng && st == 1) {
        const char *l1 = eph == 1 ? "Downloading the port" : eph == 2 ? "Running the port's own setup"
                         : eph == 3 ? "Downloading the game's program" : eph == 4 ? prep_text(g, 0)
                         : eph == 5 ? "Repacking the game's models"
                         : "Installing the engine data";
        const char *l2 = eph == 1 ? eng_from : eph == 2 ? "Please wait" : eph == 3 ? "from its own repository"
                         : eph == 4 ? prep_text(g, 1) : eph == 5 ? "Optimising fighters and stages with fewer triangles"
                         : "from the Pinedra release";
        yy += ui_text_wrap(F_ROW, ix, yy, l1, C(P_TEXT, a), iw2) + lh * 0.2f;
        yy += ui_text_wrap(F_BODY, ix, yy, l2, C(P_TEXT, 0.62f * a), iw2) + lh * 0.3f;
        if ((eph == 4 || eph == 5) && efs > 0)
            snprintf(t, sizeof t, "%d of %d", atomic_load(&eng_file), efs);
        else if (eph != 4 && eph != 5 && eph != 2 && etot > 0) {
            bytes_text(s1, sizeof s1, edn);
            bytes_text(s2, sizeof s2, etot);
            snprintf(t, sizeof t, "%s of %s", s1, s2);
        } else
            t[0] = 0;
        ui_text(F_BODY, ix, yy, t, C(P_TEXT, a), 0);
    } else if (eng) {                   /* its program could not be installed: the game's files stay */
        yy += ui_text_wrap(F_ROW, ix, yy, eph == 4 || eph == 5 ? "Couldn't prepare the game's files" : "Couldn't install the engine data",
                           C(P_TEXT, a), iw2) + lh * 0.2f;
        snprintf(t, sizeof t, "%s", eng_err[0] ? eng_err : "It failed");
        t[0] = (char)toupper((unsigned char)t[0]);
        yy += ui_text_wrap(F_BODY, ix, yy, t, C(P_ACCENT, a), iw2) + 8;
        ui_text_wrap(F_SMALL, ix, yy, dlg_eng ? "Try it again from the game's page."
                     : "The game's files are in place. Try the rest again from the game's page.",
                     C(P_TEXT, 0.62f * a), iw2);
        button(px, by, ui_text_width(F_ROW, "Close") + 80, bh, "Close", a, 1);
    } else if (st == 1) {
        ui_text(F_ROW, ix, yy, ps1_staging ? "Preparing PlayStation media"
                                : ph == 4 ? "Extracting the files from the CD image"
                                : ph == 3 ? "Ripping the CD's music" : ph == 2 ? dl_full(g) ? "Downloading the game" : "Downloading the demo"
                                : ph ? "Moving the files into place"
                                : dlg_demo ? dl_full(g) ? "Unpacking the game" : "Unpacking the demo"
                                : plan_7z() ? "Unpacking the archive" : "Unpacking the setup file",
                C(P_TEXT, a), 0);
        /* the file innoextract writes, or the one being moved */
        yy += lh * 1.15f;
        ui_text(F_BODY, ix, yy, fit(F_BODY, iprog.current, iw2), C(P_TEXT, 0.62f * a), 0);
        if (!ps1_staging && total > 0) {
            yy += lh * 1.3f;
            bytes_text(s1, sizeof s1, done);
            bytes_text(s2, sizeof s2, total);
            snprintf(t, sizeof t, "%s of %s", s1, s2);
            ui_text(F_BODY, ix, yy, t, C(P_TEXT, a), 0);
            yy += lh;
            /* the rate since the start: innoextract's progress goes evenly with time, but pauses now and
             * then inside a large file, which a rate over the last seconds would take for a stop */
            float el = now - iprog.t0 - atomic_load(&iprog.ps1_ms) / 1000.0f;
            if (el > 3 && done > 0 && remaining > 0) {
                double bps = done / el, left = remaining / bps;
                if (left < 90)
                    snprintf(t, sizeof t, "%.1f MB/s, about %.0f s left", bps / 1e6, left + 1);
                else
                    snprintf(t, sizeof t, "%.1f MB/s, about %.0f min left", bps / 1e6, left / 60 + 1);
                ui_text(F_BODY, ix, yy, t, C(P_TEXT, 0.85f * a), 0);
            }
            yy += lh;
        }
        if (ph == 1 || (ph == 0 && !dlg_demo)) {   /* tar names no files as innoextract does */
            snprintf(t, sizeof t, ph ? "%d of %d files in place" : "%d of %d files unpacked", atomic_load(&iprog.file),
                     plan.nfiles);
            ui_text(F_BODY, ix, yy, t, C(P_TEXT, 0.85f * a), 0);
        }
    } else if (st == 2) {
        long long arch = 0;
        if (dlg_demo)
            install_demo(GAMES[g].id, &arch);   /* the files alone, not the download before them */
        if (dlg_eng)
            snprintf(t, sizeof t, "Installed in %.1f s", iprog.t1 - iprog.t0);
        else if (iprog.installed_files >= 0) {
            bytes_text(s1, sizeof s1, iprog.installed_bytes);
            snprintf(t, sizeof t, "On disk: %s, %d file%s", s1, iprog.installed_files, iprog.installed_files == 1 ? "" : "s");
        } else if (*plan.openlara_dest)
            snprintf(t, sizeof t, "Tomb Raider is ready to play");
        else {
            bytes_text(s1, sizeof s1, plan.total - arch - plan.rip);
            snprintf(t, sizeof t, "%d file%s, %s, in %.1f s", plan.nfiles, plan.nfiles == 1 ? "" : "s", s1, iprog.t1 - iprog.t0);
        }
        ui_text(F_ROW, ix, yy, t, C(P_ACCENT, a), 0);
        yy += lh * 1.3f;
        if (*plan.also) {
            snprintf(t, sizeof t, "Also ready: %s", plan.also);
            yy += ui_text_wrap(F_BODY, ix, yy, t, C(P_TEXT, a), iw2) + 4;
        }
        if (plan.ninst)
            yy += ui_text_wrap(F_BODY, ix, yy, plan_7z() ? "The archive was deleted." : "The setup file was deleted.",
                               C(P_TEXT, 0.85f * a), iw2) + 4;
        button(px, by, ui_text_width(F_ROW, "Play") + 90, bh, "Play", a, 1);
    } else {
        const char *again = dlg_demo ? "Try again" : "Check again";
        ui_text(F_ROW, ix, yy, dlg_demo ? dl_full(g) ? "Couldn't get the game" : "Couldn't get the demo" : "Couldn't install",
                C(P_TEXT, a), 0);
        yy += lh * 1.2f;
        yy += ui_text_wrap(F_BODY, ix, yy, iprog.error, C(P_TEXT, a), iw2) + 8;
        if (!dlg_demo)
            ui_text_wrap(F_SMALL, ix, yy, "Files already moved stay where they are.", C(P_TEXT, 0.62f * a), iw2);
        button(px, by, ui_text_width(F_ROW, again) + 60, bh, again, a, 1);
    }
}

/* the visible area's test frame: the picture's outermost pixels yellow, a glow inward and an arrow
 * into each corner; on the CRT all four sides should show */
static void area_frame(float a)
{
    float t = 3 / ui_px, p = 0.7f + 0.3f * sinf(now * 4.2f), k = compact ? 26 : 34;
    blend_add();
    ui_halo(0, 0, ui_w, ui_h, -18, C(P_ACCENT, 0.25f * p * a));     /* inward */
    blend_alpha();
    ui_rect_outline(0, 0, ui_w, ui_h, t, C(P_ACCENT, a));
    ui_tri(t, t, t + k, t, t, t + k, C(P_ACCENT, a));
    ui_tri(ui_w - t, t, ui_w - t, t + k, ui_w - t - k, t, C(P_ACCENT, a));
    ui_tri(ui_w - t, ui_h - t, ui_w - t - k, ui_h - t, ui_w - t, ui_h - t - k, C(P_ACCENT, a));
    ui_tri(t, ui_h - t, t, ui_h - t - k, t + k, ui_h - t, C(P_ACCENT, a));
}

/* Config at 640 x 480, the size the visible area applies to */
static int at_area_size(void)
{
    int sw = ui_W, sh = ui_H;           /* the screen's size (the picture's reduced in its middle) */
    if (!fixed_size && pnd_area_reduced(ui_W, ui_H, area_pct()))
        sw = PND_AREA_W, sh = PND_AREA_H;
    return sw == PND_AREA_W && sh == PND_AREA_H;
}

/* the yellow frame of the Settings page's picture rows: where the area applies, Config at 640 x 480;
 * for the position at any size (the analog output shows every size) */
static int frame_due(void)
{
    return (crow == AREA_ROW && at_area_size()) || crow == HPOS_ROW || crow == VPOS_ROW;
}

/* the settings: the categories on the left, the chosen one's rows on the right (its help under
 * them); up and down choose a category, right or A go into its rows, B back out of them */
static float sm_cat;

#define AREA_NOTE "Pinedra Collection isn't running at 640 x 480: set Screen to 640 x 480 (CRT) to see the frame."

/* the height a row's help and what follows it take under the rows (settings_page) */
static float srow_foot_h(int r, float iw)
{
    int *v;
    float h = ui_text_wrap_height(F_SMALL, srow(r, &v)->help, iw - 14) + 10;
    if (r == MENU_ROW)
        h += 4 + ui_line_height(F_BODY);
    if (r == GAMES_ROW)
        h += 4 + 2 * ui_line_height(F_BODY);    /* the folder and its room: two lines at most */
    if (r == AREA_ROW && !at_area_size())
        h += ui_text_wrap_height(F_SMALL, AREA_NOTE, iw - 14);
    if (r >= HOLD_ROW(0) && r < HOLD_ROW(BG_NKNOWN))
        h += 4 + ui_line_height(F_BODY);        /* whether it runs on this MiSTer */
    return h;
}

/* ---- the processes (0.33.0: Settings, CPU Activity, Processes) -----------------------------------
 * What else uses the processor, as top shows it (bgcheck.c): the programs that used it in the last 30 s,
 * the busiest first, as many as the page holds. Each one's share of a core (the short programs a script
 * starts and waits for counted as its own), how often a second it took a core (each time from whatever
 * ran there: a game), and what happens to it while one of Pinedra's games runs (CPU Activity's settings):
 * Paused (a daemon with a switch, on), Lowest priority (Other programs), Normal (Pinedra's daemon and the
 * system programs pinedra_idle.py spares, or Other programs at Normal priority). Marked: 1 % or more, or
 * 10 times a second or more. */
static const char *bg_in_games(const bg_entry *e)
{
    if (e->known >= 0 && asetv[ASET_HOLD + e->known] == 0)      /* (option 0: Paused during games) */
        return "Paused";
    if (e->spared || asetv[ASET_IDLE] != 0)                     /* (option 0: Lowest priority in games) */
        return "Normal";
    return "Lowest priority";
}

#define PROC_HELP "The other programs that use the processor, as top shows them: how much of a core each one " \
                  "took in the last 30 seconds, how often a second it woke up, and what happens to it in games."

/* the button under CPU Activity's rows is chosen (its place: the row after the last) */
static int proc_btn(void) { return page == PG_SETTINGS && sfocus && scat == SCAT_BG && sidx == scat_n(scat); }

/* the list in the box X, Y, W to BOTTOM (the note about the numbers at its foot) */
static void proc_list(float kx, float y, float iw, float bottom, float a)
{
    float rx = kx + iw, sl = ui_line_height(F_SMALL) + 4, bl = ui_line_height(F_BODY) + (compact ? 4 : 8);
    col dim = C(P_TEXT, 0.62f * a);
    bg_entry e[16];
    float win;
    int n = bg_result(e, 16, &win);
    char t[200];
    if (win < 1)
        snprintf(t, sizeof t, "Other programs using the processor now: measuring");
    else if (win < BG_WINDOW - 1)
        snprintf(t, sizeof t, "Other programs using the processor now, the last %.0f s (measuring %d s)", win, BG_WINDOW);
    else
        snprintf(t, sizeof t, "Other programs using the processor now, the last %d s", BG_WINDOW);
    ui_text(F_BODY, kx, y, fit(F_BODY, t, iw), C(P_TEXT, a), 0);
    y += bl + 6;
    /* the columns: the program, its share (right edge c1), its wake-ups (c2), what happens to it during games
     * (from c3) */
    float c3 = rx - (compact ? 150 : 190), c2 = c3 - (compact ? 24 : 40), c1 = c2 - (compact ? 110 : 150);
    float nw = c1 - (compact ? 80 : 100) - kx;
    ui_text(F_SMALL, kx, y, "Program", dim, 0);
    ui_text(F_SMALL, c1, y, "CPU", dim, 2);
    ui_text(F_SMALL, c2, y, "Wake-ups/s", dim, 2);
    ui_text(F_SMALL, c3, y, "During games", dim, 0);
    y += sl + 2;
    ui_rect(kx, y, iw, 1, C(P_TEXT, 0.18f * a));
    y += 6;
    /* what the numbers are, at the bottom; the programs in the room above it */
    const char *note = "CPU: the share of one processor core over the last 30 seconds, with the programs each one "
                       "started. Wake-ups: how often a second it took a core from whatever ran there. The numbers are "
                       "measured while Pinedra Collection runs. During a game, paused programs take nothing and those "
                       "at the lowest priority only take what the game leaves (CPU Activity's settings). Not listed: "
                       "Pinedra Collection, MiSTer's main program and the system's kernel.";
    float nh = ui_text_wrap_height(F_SMALL, note, iw);
    bottom -= nh;
    ui_text_wrap(F_SMALL, kx, bottom + 6, note, dim, iw);
    if (win >= 1 && n == 0)
        ui_text(F_BODY, kx, y, "Nothing else used the processor.", C(P_TEXT, a), 0);
    for (int i = 0; i < n && y + bl <= bottom; i++) {
        /* marked by the numbers as they show (0.95 % shows as 1.0 %, 9.6 a second as 10) */
        int hot = roundf(e[i].cpu * 10) >= 10 || roundf(e[i].runs) >= 10;
        col c = C(hot ? P_ACCENT : P_TEXT, a);
        char v[32];
        ui_text(F_BODY, kx, y, fit(F_BODY, e[i].name, nw), c, 0);
        snprintf(v, sizeof v, e[i].cpu < 10 ? "%.1f %%" : "%.0f %%", e[i].cpu);
        ui_text(F_BODY, c1, y, v, c, 2);
        snprintf(v, sizeof v, "%.0f", e[i].runs);
        ui_text(F_BODY, c2, y, v, c, 2);
        ui_text(F_BODY, c3, y, bg_in_games(&e[i]), C(P_TEXT, 0.8f * a), 0);
        y += bl;
    }
}

/* over the page, as the changelog shows: the list, a button to close it (A or B); it fades in */
static void proc_dialog(void)
{
    float k = fminf(1, (now - t_proc) / 0.18f);
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.72f * k));
    int tf = compact ? F_HEAD : F_TITLE;
    float w = fminf(ui_w - 2 * M, compact ? 760 : 1100), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float y = TOP - (compact ? 26 : 34), h = BOTTOM - y - 4;
    float bh = compact ? 40 : 50, bw = compact ? 180 : 220;
    ui_rect(x, y, w, h, C(P_BACKGROUND, 0.94f * k));
    panel(x, y, w, h, k);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, k));
    ui_text(tf, x + pad, y + pad * 0.7f, "Processes", C(P_TEXT, k), 0);
    float top = y + pad * 0.7f + ui_line_height(tf) + (compact ? 12 : 16);
    ui_rect(x + pad, top - 2, w - 2 * pad, 2, C(P_TEXT, 0.14f * k));
    proc_list(x + pad, top + 10, w - 2 * pad, y + h - pad * 0.7f - bh - 8, k);
    button(x + w - pad - bw, y + h - pad * 0.7f - bh, bw, bh, "Close", k, 1);
}

static void proc_show(void) { proc_open = 1, t_proc = now; }

/* ---- the music player's page (Settings, Music Player) --------------------------------------- */

/* three bars beside what plays: moving while it plays, still while paused or loading */
#define EQ_W 16
static void eq_glyph(float x, float y, float h, float a, int live)
{
    for (int i = 0; i < 3; i++) {
        float k = live ? 0.3f + 0.7f * fabsf(sinf(now * (5.1f + 1.7f * i) + i * 1.3f)) : 0.35f;
        ui_rect(x + i * 6, y + h * (1 - k), 4, h * k, C(P_ACCENT, a));
    }
}

static void mu_time(char *out, size_t n, double sec)
{
    int t = sec > 0 ? (int)sec : 0;
    snprintf(out, n, "%d:%02d", t / 60, t % 60);
}

/* a format's tag (0.24.5: the file's type shown, as mp3, ogg, midi; the names in an outline as the footer's
 * keys, the formats' own logos being their owners' marks): every tag as wide as the widest, so that they
 * stand in a column; x its left edge, y its top, h its height */
static float mu_tag_w(void)
{
    float w = 0;
    for (int f = 1; f < MF_N; f++)
        w = fmaxf(w, ui_text_width(F_SMALL, music_format_name(f)));
    return w + 18;
}

static void mu_tag(float x, float y, float h, int f, float a)
{
    float w = mu_tag_w();
    ui_rect_outline(x, y, w, h, 1.5f, C(P_TEXT, 0.3f * a));
    ui_text(F_SMALL, x + w / 2, y + (h - ui_line_height(F_SMALL)) / 2, music_format_name(f), C(P_TEXT, 0.62f * a), 1);
}

#define MU_TAG_GAP 6

/* a row: its name, on the right what it holds or how it plays, and right of that the tags of fmts
 * (1 << MF_*), right-aligned in a column ncol tags wide */
static void mu_row(float x, float y, float w, float h, const char *label, const char *value, unsigned fmts, int ncol,
                   int here, float a)
{
    float vw = value[0] ? ui_text_width(F_SMALL, value) : 0, lx = x + 14, rx = x + w - 18;
    float tw = mu_tag_w(), th = compact ? 22 : 24, tx = rx;
    for (int f = MF_N - 1; f > 0; f--)
        if (fmts >> f & 1) {
            tx -= tw;
            mu_tag(tx, y + (h - th) / 2, th, f, a);
            tx -= MU_TAG_GAP;
        }
    if (ncol > 0)
        rx -= ncol * (tw + MU_TAG_GAP) + 10;
    if (here) {
        eq_glyph(lx, y + (h - 16) / 2, 16, a, music_state() == MS_PLAYING);
        lx += EQ_W + 10;
    }
    ui_text(F_ROW, lx, y + (h - ui_line_height(F_ROW)) / 2 - 1, fit(F_ROW, label, rx - vw - 24 - lx),
            C(here ? P_ACCENT : P_TEXT, a), 0);
    if (value[0])
        ui_text(F_SMALL, rx, y + (h - ui_line_height(F_SMALL)) / 2, value, C(P_TEXT, 0.62f * a), 2);
}

/* what plays as an oscilloscope's line in yellow light: held on a rising crossing of the middle,
 * as a scope's trigger does, so that a steady tone stands still */
static void mu_scope(float x, float y, float w, float h, float a)
{
    static float sc[1024];
    music_scope(sc, 1024);
    int start = 0;
    for (int i = 1; i < 256; i++)
        if (sc[i - 1] < 0 && sc[i] >= 0) {
            start = i;
            break;
        }
    int cols = compact ? 120 : 180, span = 640;
    float cw = w / cols, mid = y + h / 2, amp = h / 2 - 3;
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0)
            blend_add();
        float py = mid;
        for (int c = 0; c < cols; c++) {
            float v = fmaxf(-1, fminf(1, sc[start + c * span / cols] * 1.6f));
            float yy = mid - v * amp, y0 = fminf(py, yy), y1 = fmaxf(py, yy);
            if (pass == 0)
                ui_rect(x + c * cw - 1, y0 - 3, cw + 2, y1 - y0 + 6, C(P_ACCENT, 0.16f * a));
            else
                ui_rect(x + c * cw, y0 - 0.75f, cw + 0.5f, y1 - y0 + 1.5f, C(P_ACCENT, 0.95f * a));
            py = yy;
        }
        if (pass == 0)
            blend_alpha();
    }
}

#define MU_HELP "The music of the installed games, from their own files, as the games play it. A plays a track " \
    "and the game's next ones follow. It plays on while you look at the other pages, and stops when a game starts."

/* under the list: what plays (its game and name, the scope, where it is), else what the page does */
static void music_now(float x, float y, float w, float h, float a)
{
    int s = music_state();
    if (np_g < 0) {
        ui_text_wrap(F_SMALL, x + 14, y, MU_HELP, C(P_TEXT, 0.62f * a), w - 14);
        return;
    }
    const char *what = s == MS_PAUSED ? "Paused" : s == MS_FAILED ? "Couldn't play this track"
                     : s == MS_PLAYING ? "Now playing" : "Loading";
    float ww = ui_text(F_SMALL, x + 14, y, what, s == MS_FAILED ? C(P_ACCENT, a) : C(P_TEXT, 0.62f * a), 0);
    if (music_format(&np[np_i]) != MF_NONE) {     /* its format's tag beside it */
        float th = ui_line_height(F_SMALL) + 2;
        mu_tag(x + 14 + ww + 12, y - 1, th, music_format(&np[np_i]), a);
    }
    float ty = y + ui_line_height(F_SMALL) + 2, vw = 0;
    if (mu_level == 1 && mu_active()) {
        /* the Visualizer button, right of what plays: right from the list goes to it */
        vw = compact ? 104 : 128;
        float vh = compact ? 26 : 30;
        button_f(x + w - vw, y + 2, vw, vh, "Visualizer", a, sfocus && mu_btn, F_SMALL);
        vw += 16;
    }
    char line[300];
    const char *tt = music_title();
    snprintf(line, sizeof line, "%s: %s%s%s", GAMES[np_g].name, np[np_i].label, tt[0] ? " - " : "", tt);
    ui_text(F_BODY, x + 14, ty, fit(F_BODY, line, w - 14 - vw), C(P_TEXT, a), 0);
    ty += ui_line_height(F_BODY) + 6;
    /* where it is: a bar and the time, at the bottom */
    float by = y + h - ui_line_height(F_SMALL);
    double pos = music_pos(), len = music_len();
    char tm[48] = "", t1[16], t2[16];
    mu_time(t1, sizeof t1, pos);
    if (len > 0) {
        mu_time(t2, sizeof t2, len);
        snprintf(tm, sizeof tm, "%s / %s", t1, t2);
    } else if (pos >= 0)
        snprintf(tm, sizeof tm, "%s", t1);
    float tw = ui_text_width(F_SMALL, tm), bx = x + 14, bw = w - 14 - tw - 16, bary = by + ui_line_height(F_SMALL) / 2 - 2;
    ui_text(F_SMALL, x + w, by, tm, C(P_TEXT, 0.62f * a), 2);
    ui_rect(bx, bary, bw, 4, C(P_TEXT, 0.12f * a));
    if (len > 0 && pos >= 0)
        ui_rect(bx, bary, bw * fminf(1, (float)(pos / len)), 4, C(P_ACCENT, a));
    if (by - 8 - ty > 12)
        mu_scope(bx, ty, w - 14, by - 8 - ty, a);
}

/* the room under the list: what plays, or the help (the taller of the two, so that the list keeps
 * its size when the music starts) */
static float mu_foot(float iw)
{
    return fmaxf(compact ? 118.0f : 158.0f, ui_text_wrap_height(F_SMALL, MU_HELP, iw - 14) + 20);
}

/* the category's page: the games, or a game's tracks, and what plays below */
static void music_panel(float px, float y, float iw, float dx, float dw, float ca, float a, float dt)
{
    mu_look();
    float rh = compact ? 39 : 48, foot = mu_foot(iw), bottom = BOTTOM - 10 - foot;
    if (!nmu)
        ui_text_wrap(F_BODY, px + 14, y + 6, mu_looked ? "None of the installed games has music Pinedra Collection can play."
                                                       : "Looking for the games' music...", C(P_TEXT, 0.8f * ca), iw - 14);
    else {
        int n = mu_level == 0 ? nmu : mu[mu_gi].n, sel = mu_level == 0 ? mu_gi : mu_ti;
        int vis = (int)((bottom - y) / rh);
        vis = vis < 1 ? 1 : vis;
        int scroll = n > vis;
        if (!scroll)
            mu_top = 0;
        else {
            int m = vis > 4;
            if (sel - m < mu_top)
                mu_top = sel - m;
            if (sel + m > mu_top + vis - 1)
                mu_top = sel + m - vis + 1;
            mu_top = mu_top > n - vis ? n - vis : mu_top;
            mu_top = mu_top < 0 ? 0 : mu_top;
        }
        sm_mu = sm(sm_mu, (float)sel, dt, 18);
        sm_mutop = sm(sm_mutop, (float)mu_top, dt, 18);
        float view = (scroll ? vis : n) * rh;
        if (scroll) {
            float y0 = y - 7, y1 = y + view + 1;
            vb_flush();
            glEnable(GL_SCISSOR_TEST);
            ui_scissor(dx, y0, dw, y1 - y0);
        }
        int s = music_state(), ncol = 1;
        if (mu_level == 0)              /* the games: as many tags' room as the game with the most formats needs */
            for (int i = 0; i < nmu; i++)
                ncol = __builtin_popcount(mu[i].fmts) > ncol ? __builtin_popcount(mu[i].fmts) : ncol;
        for (int i = 0; i < n; i++) {
            float ry = y + (i - sm_mutop) * rh;
            if (ry < y - rh || ry > y + view)
                continue;
            char v[48] = "";
            const char *lab;
            int here;
            unsigned fm;
            if (mu_level == 0) {
                lab = GAMES[mu[i].g].name;
                fm = mu[i].fmts;
                here = mu_active() && np_g == mu[i].g;
                snprintf(v, sizeof v, "%d track%s", mu[i].n, mu[i].n == 1 ? "" : "s");
            } else {
                lab = mu[mu_gi].t[i].label;
                fm = 1u << music_format(&mu[mu_gi].t[i]) & ~1u;
                here = mu_active() && mu_is_np(mu_gi, i);
                if (here)
                    snprintf(v, sizeof v, "%s", s == MS_PAUSED ? "Paused" : s == MS_PLAYING ? "Playing" : "Loading");
            }
            mu_row(px, ry, iw, rh - 6, lab, v, fm, ncol, here, ca);
        }
        if (sfocus && !(mu_level == 1 && mu_btn))
            focus_box(px, y + (sm_mu - sm_mutop) * rh, iw, rh - 6, a, 1);
        else if (sfocus)
            ui_rect(px, y + (sm_mu - sm_mutop) * rh, iw, rh - 6, C(P_TEXT, 0.10f * a));
        if (scroll) {
            vb_flush();
            glDisable(GL_SCISSOR_TEST);
            float bx = dx + dw - 13, bh = view - 6, th = fmaxf(16, bh * vis / n);
            ui_rect(bx, y, 4, bh, C(P_TEXT, 0.12f * ca));
            ui_rect(bx, y + (bh - th) * sm_mutop / (n - vis), 4, th, C(P_ACCENT, ca));
        }
    }
    music_now(px, BOTTOM - foot, iw, foot - 16, a);
}

/* The themes that come by themselves (scene_season): Christmas at the first Sunday of Advent, the new
 * year's, which is in no list, on 31 December; after 1 January the theme from before is back. When a season
 * begins its theme is taken, once, and settings/season keeps the season's number and the theme to come back
 * to ("NUMBER ID"). A theme the player picks after that stays: the season is done with, and the new year's
 * theme ends that way too. When the season is over the theme from before comes back, if the season's own is
 * still the one in use. Looked at when Collection starts and again and again while it runs (the year's last
 * midnights); the files only when the season changes. A MiSTer without the date has no seasons. */
static int theme_index(const char *id)
{
    for (int i = 0; id && i < CSETTINGS[CSET_THEME].n; i++)
        if (!strcmp(CSETTINGS[CSET_THEME].val[i], id))
            return i;
    return -1;
}

/* the themes the list shows: the hidden ones come after them (ui.c) */
static int themes_shown(void)
{
    int n = 0;
    while (n < CSETTINGS[CSET_THEME].n && !ui_theme_of(CSETTINGS[CSET_THEME].val[n])->hidden)
        n++;
    return n;
}

static void theme_season(void)
{
    static int seen = -1;
    const char *id;
    int season = scene_season(&id);
    if (season == seen)
        return;
    seen = season;
    char p[1100], before[40] = "", keep[40];
    int was = 0, cur = csetv[CSET_THEME];
    snprintf(p, sizeof p, "%s/settings/season", root);
    FILE *f = fopen(p, "r");
    if (f) {
        if (fscanf(f, "%d %39s", &was, before) < 1)
            was = 0;
        fclose(f);
    }
    if (season == was)
        return;
    int own = theme_index(season_theme(was));       /* the last season's */
    if (season) {
        int to = theme_index(id);
        if (to < 0)
            return;
        /* what to come back to: the theme in use, or, where the season before still has its own on, that
         * season's (Christmas on the year's last day) */
        snprintf(keep, sizeof keep, "%s", was && cur == own && before[0] ? before : CSETTINGS[CSET_THEME].val[cur]);
        f = fopen(p, "w");
        if (!f)
            return;                     /* (not written: not taken either, or it would come again at every start) */
        fprintf(f, "%d %s\n", season, keep);
        fclose(f);
        if (cur != to) {
            csetv[CSET_THEME] = to;
            save_file("config", "Pinedra Collection", CSETTINGS, NCSET, csetv);
        }
    } else {
        int back = theme_index(before);
        if (cur == own && back >= 0 && back != cur) {
            csetv[CSET_THEME] = back;
            save_file("config", "Pinedra Collection", CSETTINGS, NCSET, csetv);
        }
        remove(p);
    }
    ui_theme_set(CSETTINGS[CSET_THEME].val[csetv[CSET_THEME]]);
}

/* The themes, one under the other: a small picture of each in its own colours (its background, its line
 * at the top, a button), its name and a few words. The one in use has the mark; inside the list the focus is
 * on it, since going up and down takes a theme at once. */
static void themes_panel(float px, float y, float iw, float ca, float a, float dt)
{
    int n = themes_shown(), cur = csetv[CSET_THEME];     /* (a hidden one in use: no check in the list) */
    float ih = compact ? 64 : 78, gap = 8, pw = compact ? 74 : 96, ph = ih - 20;
    sm_row = sm(sm_row, (float)(sfocus ? sidx : cur < n ? cur : 0), dt, 18);
    for (int i = 0; i < n; i++) {
        const ui_theme *t = ui_theme_of(CSETTINGS[CSET_THEME].val[i]);
        float ry = y + i * (ih + gap), bx = px + 14, by = ry + 10;
        ui_rect(px, ry, iw, ih, C(P_TEXT, (i == cur ? 0.10f : 0.04f) * ca));
        /* its picture */
        ui_rect(bx, by, pw, ph, C(t->background, ca));
        ui_rect_outline(bx, by, pw, ph, 1.5f, C(P_TEXT, 0.3f * ca));
        ui_rect(bx + 1.5f, by + ph * 0.30f, pw - 3, 3, C(t->accent, ca));
        ui_rect(bx + pw * 0.14f, by + ph * 0.52f, pw * 0.44f, ph * 0.26f, C(t->panel, ca));
        ui_rect(bx + pw * 0.62f, by + ph * 0.52f, pw * 0.24f, ph * 0.26f, C(t->button, 0.92f * ca));
        float tx = bx + pw + (compact ? 14 : 20), th = ui_line_height(F_ROW);
        ui_text(F_ROW, tx, ry + (compact ? 9 : 13), t->name, C(P_TEXT, ca), 0);
        ui_text(F_SMALL, tx, ry + (compact ? 9 : 13) + th + 2, fit(F_SMALL, t->about, iw - (tx - px) - 54),
                C(P_TEXT, 0.62f * ca), 0);
        if (i == cur) {                             /* in use: a check */
            float cs = 22, kx = px + iw - 40, ky = ry + (ih - cs) / 2;
            stroke(kx + cs * 0.12f, ky + cs * 0.52f, kx + cs * 0.40f, ky + cs * 0.80f, cs * 0.14f, C(P_ACCENT, ca));
            stroke(kx + cs * 0.40f, ky + cs * 0.80f, kx + cs * 0.92f, ky + cs * 0.20f, cs * 0.14f, C(P_ACCENT, ca));
        }
    }
    if (sfocus)
        focus_box(px, y + sm_row * (ih + gap), iw, ih, a, 1);
}

/* what the release brings: its changelog entry's lines, a small square before each, W wide with a scroll bar's
 * room at the right. The height of all of them */
static float su_items_height(float w)
{
    float h = 0;
    for (int i = 0; i < su_nitem; i++)
        h += ui_text_wrap_height(F_BODY, su_item[i], w - 36) + 7;
    return h;
}

/* ... in a window VIEW high: the lines from *SMV on, which follows SCROLL, cut at the window's edges, and where
 * there are more than fit a bar at the right as What's new has it. *MOST: how far it scrolls */
static void su_items_view(float x, float y, float w, float view, float scroll, float *smv, float *most, float dt, float a)
{
    float total = su_items_height(w), lh = ui_line_height(F_BODY);
    *most = fmaxf(0, total - view);
    *smv = sm(*smv, fminf(fmaxf(scroll, 0), *most), dt, 14);
    if (view < lh)
        return;
    float yy = y - *smv;
    vb_flush();
    glEnable(GL_SCISSOR_TEST);
    ui_scissor(x, y - 2, w, view + 2);
    for (int i = 0; i < su_nitem; i++) {
        float ih = ui_text_wrap_height(F_BODY, su_item[i], w - 36) + 7;
        if (yy + ih >= y && yy <= y + view) {
            ui_rect(x + 3, yy + lh * 0.40f, 6, 6, C(P_ACCENT, a));
            ui_text_wrap(F_BODY, x + 22, yy, su_item[i], C(P_TEXT, 0.9f * a), w - 36);
        }
        yy += ih;
    }
    vb_flush();
    glDisable(GL_SCISSOR_TEST);
    if (*most > 0) {
        float th = fmaxf(24, view * view / total);
        ui_rect(x + w - 4, y, 4, view, C(P_TEXT, 0.12f * a));
        ui_rect(x + w - 4, y + (view - th) * *smv / *most, 4, th, C(P_ACCENT, a));
    }
}

/* the update's steps in a line: those done with a check, the one at work lit, the ones to come faint */
static void su_steps(float x, float y, float w, int cur, float a)
{
    static const char *name[4] = { "Check", "Download", "Install", "Restart" };
    float r = compact ? 7 : 9, tw[4], sum = 0, lhs = ui_line_height(F_SMALL);
    for (int i = 0; i < 4; i++)
        sum += tw[i] = 2 * r + 8 + ui_text_width(F_SMALL, name[i]);
    float gap = fmaxf(16, (w - sum) / 3), cx = x, cy = y + r;
    for (int i = 0; i < 4; i++) {
        col on = C(P_ACCENT, a), off = C(P_TEXT, 0.30f * a), ink = C(P_BACKGROUND, a);
        if (i == cur) {
            float k = 0.5f + 0.5f * sinf(now * 4.2f);
            blend_add();
            ui_halo(cx + r * 0.4f, cy - r * 0.6f, r * 1.2f, r * 1.2f, r * (1.0f + 0.6f * k), C(P_ACCENT, (0.16f + 0.20f * k) * a));
            blend_alpha();
        }
        vb_texture(0);
        blend_alpha();
        if (i < cur) {
            ui_disc(cx + r, cy, r, on);
            vb_texture(0);
            stroke(cx + r * 0.52f, cy + r * 0.04f, cx + r * 0.86f, cy + r * 0.38f, r * 0.30f, ink);
            stroke(cx + r * 0.86f, cy + r * 0.38f, cx + r * 1.50f, cy - r * 0.34f, r * 0.30f, ink);
        } else if (i == cur) {
            arc(cx + r, cy, r - 2.6f, r, 0, 6.2832f, on, on, 1);
            ui_disc(cx + r, cy, r * 0.36f, on);
        } else
            arc(cx + r, cy, r - 2, r, 0, 6.2832f, off, off, 1);
        ui_text(F_SMALL, cx + 2 * r + 8, cy - lhs * 0.5f - 1, name[i], C(P_TEXT, (i == cur ? 1 : i < cur ? 0.8f : 0.45f) * a), 0);
        if (i < 3)
            ui_rect(cx + tw[i] + 10, cy - 1, gap - 20, 2, i < cur ? C(P_ACCENT, 0.8f * a) : C(P_TEXT, 0.18f * a));
        cx += tw[i] + gap;
    }
}

/* a title that names the release: BEFORE, "Pinedra Collection 20261225", AFTER, and where that is wider than MAXW
 * (640 x 480, a screen on its side) "release 20261225" between them */
static void su_named(char *t, size_t n, int font, float maxw, const char *before, const char *after)
{
    snprintf(t, n, "%sPinedra Collection %s%s", before, su_rel, after);
    if (ui_text_width(font, t) > maxw)
        snprintf(t, n, "%s%s %s%s", before, *before ? "release" : "Release", su_rel, after);
}

/* the notice: a release of Pinedra is out. What it brings, Update now and Later */
static void su_notice(float dt)
{
    static const char later_all[] = "You can also do it later, in Settings under Update, or with update_all as before.";
    static const char later_off[] = "You can also do it later, in Settings under Update, or install the next offline "
                                    "package as before.";
    /* a card without update_all's entry: what the button does there besides */
    static const char off[] = "This MiSTer was set up with the offline package. Update now also adds Pinedra to "
                              "update_all.";
    int noe = atomic_load(&su_noentry), of = compact ? F_SMALL : F_BODY;
    const char *later = noe ? later_off : later_all;
    float a = fminf(1, (now - t_su) / 0.2f);
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.6f * a));
    int tf = compact ? F_HEAD : F_TITLE;
    float w = fminf(ui_w - 2 * M, compact ? 600 : 860), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float iw = w - 2 * pad, bh = compact ? 44 : 56, gap = compact ? 24 : 36, r = compact ? 11 : 15;
    float th = ui_line_height(tf), rh = ui_line_height(F_ROW);
    char t[200];
    su_named(t, sizeof t, tf, iw - 2 * r - 14, "", " is out");
    float oh = noe ? ui_text_wrap_height(of, off, iw) + 8 : 0;
    float fixed = 2 * pad + th + 14 + (su_title[0] ? rh + 10 : 0) + 20 + oh + ui_text_wrap_height(F_SMALL, later, iw) + 20 + bh;
    /* its lines: all of them where they fit, else a window of them that scrolls (two lines at the least) */
    float room = compact ? BOTTOM - TOP - fixed - 8 : fminf(BOTTOM - TOP - fixed, 250);
    float ih = fminf(su_items_height(iw), fmaxf(room, 2 * ui_line_height(F_BODY)));
    float h = fixed + ih, y = TOP + (BOTTOM - TOP - h) / 2, yy = y + pad;
    ui_rect(x, y, w, h, C(P_BACKGROUND, a));     /* (nothing of the page shows through its text) */
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    su_badge(x + pad + r, yy + th * 0.52f, r, a);
    ui_text(tf, x + pad + 2 * r + 14, yy, fit(tf, t, iw - 2 * r - 14), C(P_TEXT, a), 0);
    yy += th + 14;
    if (su_title[0]) {
        ui_text(F_ROW, x + pad, yy, fit(F_ROW, su_title, iw), C(P_ACCENT, a), 0);
        yy += rh + 10;
    }
    su_items_view(x + pad, yy, iw, ih, su_scroll, &su_sm, &su_most, dt, a);
    ui_rect(x + pad, yy + ih + 8, iw, 2, C(P_TEXT, 0.14f * a));         /* (the lines end here: what follows is the notice's own) */
    yy += ih + 20;
    if (noe) {
        ui_text_wrap(of, x + pad, yy, off, C(P_TEXT, a), iw);
        yy += oh;
    }
    yy += ui_text_wrap(F_SMALL, x + pad, yy, later, C(P_TEXT, 0.62f * a), iw) + 20;
    float bw = fminf(compact ? 200 : 240, (iw - gap) / 2);
    button(x + pad, yy, bw, bh, "Update now", a, su_btn == 0);
    button(x + pad + bw + gap, yy, bw, bh, "Later", a, su_btn == 1);
}

/* the update's window: the install window's ring. A third of it for the look at the card's files, most of the
 * rest for the download, the last piece for putting the files in place. At the end the check, and Pinedra
 * Collection starts again by itself (su_frame). After a failure what the engine said, Try again and Close */
static void su_window(float dt)
{
    int st = atomic_load(&su_run), ph = atomic_load(&su_phase);
    float a = fminf(1, (now - t_su) / 0.25f);
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.78f * a));
    int tf = compact ? F_HEAD : F_TITLE;
    float pad = compact ? 20 : 34, R = compact ? 72 : 96, th = compact ? 13 : 17;
    float w = fminf(ui_w - 2 * M, compact ? 600 : 960), bh = compact ? 46 : 54;
    float lh = ui_line_height(F_BODY) * 1.38f, tl = ui_line_height(tf), ls = ui_line_height(F_SMALL);
    float foot = fmaxf(bh, 2 * (compact ? 7 : 9) + 14 + ls);      /* the steps and a line, or the buttons */
    float h = pad + tl * 1.5f + 2 * R + (compact ? 30 : 46) + foot + pad + (tate ? 5 * lh : 0);
    h = fminf(h, BOTTOM - TOP);
    float x = (ui_w - w) / 2, y = TOP + (BOTTOM - TOP - h) / 2, px = x + pad, ty = y + pad;
    ui_rect(x, y, w, h, C(P_BACKGROUND, a));     /* (nothing of the page shows through its text) */
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    /* Pinedra's mark in its corner, turning while the update runs, a shine over it at the end (not where the
     * title needs the whole width: 640 x 480) */
    float ms = compact ? 0 : 58, fin = t_su_end >= 0 ? now - t_su_end : 0;
    float shine = st == 2 ? fmaxf(0, 1 - fabsf(fin - 0.55f) / 0.45f) : st == 1 ? fmaxf(0, 1 - fabsf(fmodf(now, 4) - 0.6f) / 0.45f) : 0;
    if (ms > 0)
        scene_mark_a(x + w - pad - ms * 0.40f, ty + tl * 0.55f, ms, st == 1 ? 0.55f * sinf(now * 1.1f) : 0.2f, shine, a);
    char t[320], s1[64], s2[64];
    float tw = w - 2 * pad - (ms > 0 ? ms + 12 : 0);
    if (st == 2)
        su_named(t, sizeof t, tf, tw, "", " is installed");
    else if (st == 3)
        snprintf(t, sizeof t, "Couldn't update Pinedra");
    else if (st == 5)
        snprintf(t, sizeof t, "Pinedra is up to date");
    else
        su_named(t, sizeof t, tf, tw, "Updating to ", "");
    ui_text(tf, px, ty, fit(tf, t, tw), C(P_TEXT, a), 0);
    float cy0 = ty + tl * 1.5f, by = y + h - bh - pad;
    float gx = tate ? x + w / 2 : px + R + 12, gy = cy0 + R + (compact ? 8 : 14);
    int fi = atomic_load(&su_file), fn = atomic_load(&su_files);
    long long dn = atomic_load(&su_done), tot = atomic_load(&su_total);
    float part = tot > 0 ? fminf(1, (float)dn / (float)tot) : fn > 0 ? fminf(1, (float)fi / (float)fn) : 0;
    float target = st != 1 ? 1 : ph <= 1 ? 0.30f * part : ph == 2 ? 0.30f + 0.62f * part : 0.92f + 0.08f * part;
    int wait = st == 1 && ph == 0;      /* the database is being read: no part to show yet */
    ring_gauge(gx, gy, R, th, st == 3 ? 3 : st == 1 ? 1 : 2, target, wait, wait ? "..." : NULL,
               ph <= 1 ? "checking" : ph == 2 ? "downloading" : "installing", &su_gauge,
               t_su_end >= 0 ? now - t_su_end : 0, dt, a);

    float ix = gx + R + (compact ? 26 : 46), iw2 = x + w - ix - pad, yy = gy - R + 4;
    if (tate)
        ix = px, iw2 = w - 2 * pad, yy = gy + R + 24;
    if (st == 1) {
        const char *l1 = ph == 0 ? "Asking for the new release" : ph == 1 ? "Looking at Pinedra's files"
                         : ph == 2 ? "Downloading the new files" : "Putting the new files in place";
        const char *l2 = ph == 0 ? "Please wait" : ph == 1 ? "to see which of them the new release changes"
                         : ph == 2 ? "the same ones update_all would bring" : "Don't switch the MiSTer off now";
        yy += ui_text_wrap(F_ROW, ix, yy, l1, C(P_TEXT, a), iw2) + lh * 0.2f;
        yy += ui_text_wrap(F_BODY, ix, yy, l2, ph == 3 ? C(P_ACCENT, a) : C(P_TEXT, 0.62f * a), iw2) + lh * 0.3f;
        if (ph == 2 && tot > 0) {
            bytes_text(s1, sizeof s1, dn);
            bytes_text(s2, sizeof s2, tot);
            snprintf(t, sizeof t, "%s of %s", s1, s2);
            ui_text(F_BODY, ix, yy, t, C(P_TEXT, a), 0);
            yy += lh;
        }
        if (fn > 0) {
            snprintf(t, sizeof t, "%d of %d files", fi, fn);
            ui_text(F_BODY, ix, yy, t, C(P_TEXT, ph == 2 ? 0.85f * a : a), 0);
        }
    } else if (st == 2) {
        bytes_text(s1, sizeof s1, su_got_bytes);
        snprintf(t, sizeof t, "%d new file%s, %s", su_got_files, su_got_files == 1 ? "" : "s", s1);
        ui_text(F_ROW, ix, yy, t, C(P_ACCENT, a), 0);
        yy += lh * 1.3f;
        ui_text_wrap(F_BODY, ix, yy, su_entry ? "Pinedra Collection starts again by itself and shows you what is new. "
                     "Pinedra is in update_all now too." : "Pinedra Collection starts again by itself and shows you what is new.",
                     C(P_TEXT, a), iw2);
    }
    if (st == 1 || st == 2) {
        /* the steps along the bottom, under them what stays */
        float sy = y + h - pad - ls - 14 - 2 * (compact ? 7 : 9);
        su_steps(px, sy, fminf(w - 2 * pad, compact ? 560 : 720), st == 2 ? 3 : ph <= 1 ? 0 : ph == 2 ? 1 : 2, a);
        ui_text(F_SMALL, px, y + h - pad - ls, fit(F_SMALL, "Your games, saves and settings stay as they are.", w - 2 * pad),
                C(P_TEXT, 0.62f * a), 0);
    }
    if (st == 3) {
        snprintf(t, sizeof t, "%s", su_err[0] ? su_err : "It failed");
        t[0] = (char)toupper((unsigned char)t[0]);
        yy += ui_text_wrap(F_BODY, ix, yy, t, C(P_ACCENT, a), iw2) + 8;
        int noe = atomic_load(&su_noentry);
        ui_text_wrap(F_SMALL, ix, yy, ph < 3 ? noe ? "Nothing was changed. You can try again, or install the new offline package."
                     : "Nothing was changed. You can try again, or run update_all."
                     : noe ? "Some files are the new ones already. Try again, or install the new offline package, to finish it."
                     : "Some files are the new ones already. Try again, or run update_all, to finish it.",
                     C(P_TEXT, 0.62f * a), iw2);
        float bw = ui_text_width(F_ROW, "Try again") + 70;
        button(px, by, bw, bh, "Try again", a, su_btn == 0);
        button(px + bw + 24, by, ui_text_width(F_ROW, "Close") + 80, bh, "Close", a, su_btn == 1);
    } else if (st == 5) {
        ui_text_wrap(F_BODY, ix, yy, "The release that is installed is the newest one.", C(P_TEXT, a), iw2);
        button(px, by, ui_text_width(F_ROW, "Close") + 80, bh, "Close", a, 1);
    }
}

/* Settings, Update: the release that is out, what it brings, the button that takes it */
static void su_panel(float px, float y, float iw, float ca, float dt)
{
    static const char help_all[] = "Downloads the new files and starts Pinedra Collection again, with your games, saves "
                                   "and settings as they are. update_all brings the same update.";
    static const char help_off[] = "Downloads the new files and starts Pinedra Collection again, with your games, saves "
                                   "and settings as they are. This MiSTer was set up with the offline package, so "
                                   "Update now also adds Pinedra to update_all.";
    const char *help = atomic_load(&su_noentry) ? help_off : help_all;
    char t[200], here[32];
    float bh = compact ? 44 : 54, bw = ui_text_width(F_ROW, "Update now") + (compact ? 60 : 80);
    float hh = ui_text_wrap_height(F_SMALL, help, iw - 14), by = BOTTOM - 12 - hh - 14 - bh;
    versions_get("release", here, sizeof here);
    su_named(t, sizeof t, F_ROW, iw, "", " is out");
    ui_text(F_ROW, px, y, fit(F_ROW, t, iw), C(P_ACCENT, ca), 0);
    y += ui_line_height(F_ROW) + 4;
    if (here[0]) {
        snprintf(t, sizeof t, "This MiSTer has %s.", here);
        ui_text(F_BODY, px, y, t, C(P_TEXT, 0.62f * ca), 0);
        y += ui_line_height(F_BODY) + 4;
    }
    y += compact ? 8 : 14;
    if (su_title[0] && y + ui_line_height(F_BODY) < by - 10) {
        ui_text(F_BODY, px, y, fit(F_BODY, su_title, iw), C(P_TEXT, ca), 0);
        y += ui_line_height(F_BODY) + 8;
    }
    su_items_view(px, y, iw, fminf(su_items_height(iw), by - 12 - y), sup_scroll, &sup_sm, &sup_most, dt, ca);
    button(px, by, bw, bh, "Update now", ca, sfocus);
    ui_text_wrap(F_SMALL, px, by + bh + 14, help, C(P_TEXT, 0.62f * ca), iw - 14);
}

static void settings_page(float dt)
{
    float a = page_a(), ox = page_x();
    int ncat = nscat();
    if (scat >= ncat)                   /* (the category Update, and its release no longer known) */
        scat = ncat - 1, sfocus = 0;
    float lw = compact ? 200 : 300, lx = M + ox, lh = BOTTOM - TOP;
    int cf = compact ? F_BODY : F_ROW;
    float ch = compact ? 46 : 54, cy0 = TOP + 14;
    float dx, dw, ptop;                 /* the rows' panel */
    sm_cat = sm(sm_cat, (float)scat, dt, 18);
    if (tate) {
        /* a screen on its side: the categories in a line across it (left and right choose, down or A goes into
         * the rows), the rows' panel under it as wide as the screen */
        float sh = 46, xs[NSCAT], ws[NSCAT], sum = 0, x = lx + 12;
        lw = ui_w - 2 * M;
        panel(lx, TOP, lw, sh, a);
        for (int c = 0; c < ncat; c++)
            sum += ws[c] = ui_text_width(F_SMALL, SCATS[c].name) + (c == SCAT_MUSIC && mu_active() ? 22 : 0) +
                           (c == SCAT_UPDATE ? 22 : 0);
        float gap = fminf(30, (lw - 24 - sum) / (ncat - 1));
        for (int c = 0; c < ncat; c++)
            xs[c] = x, x += ws[c] + gap;
        int c0 = (int)sm_cat, c1 = c0 < ncat - 1 ? c0 + 1 : c0;
        float f = sm_cat - c0, fx = xs[c0] + (xs[c1] - xs[c0]) * f - 8, fw = ws[c0] + (ws[c1] - ws[c0]) * f + 16;
        if (!sfocus)
            focus_box(fx, TOP + 7, fw, sh - 14, a, 1);
        else
            ui_rect(fx, TOP + 7, fw, sh - 14, C(P_TEXT, 0.10f * a));
        for (int c = 0; c < ncat; c++) {
            float cw = ui_text(F_SMALL, xs[c], TOP + (sh - ui_line_height(F_SMALL)) / 2 - 1, SCATS[c].name,
                               C(P_TEXT, (c == scat ? 1 : 0.62f) * a), 0);
            if (c == SCAT_MUSIC && mu_active())
                eq_glyph(xs[c] + cw + 8, TOP + (sh - 12) / 2, 12, a, music_state() == MS_PLAYING);
            if (c == SCAT_UPDATE)
                su_badge(xs[c] + cw + 14, TOP + sh / 2, 7, a);
        }
        dx = lx, dw = lw, ptop = TOP + sh + 10;
    } else {
        panel(lx, TOP, lw, lh, a);
        for (int c = 0; c < ncat; c++) {
            float cw = ui_text(cf, lx + 26, cy0 + c * ch + (ch - 4 - ui_line_height(cf)) / 2, SCATS[c].name,
                               C(P_TEXT, (c == scat ? 1 : 0.62f) * a), 0);
            if (c == SCAT_MUSIC && mu_active())     /* the music plays */
                eq_glyph(lx + 26 + cw + 12, cy0 + c * ch + (ch - 4 - 14) / 2, 14, a, music_state() == MS_PLAYING);
            if (c == SCAT_UPDATE)                   /* a release of Pinedra is out */
                su_badge(lx + 26 + cw + (compact ? 16 : 20), cy0 + c * ch + (ch - 4) / 2, compact ? 8 : 10, a);
        }
        if (!sfocus)
            focus_box(lx + 10, cy0 + sm_cat * ch, lw - 20, ch - 4, a, 1);
        else
            ui_rect(lx + 10, cy0 + sm_cat * ch, lw - 20, ch - 4, C(P_TEXT, 0.10f * a));
        dx = lx + lw + (compact ? 16 : 24), dw = ui_w - M - dx + ox, ptop = TOP;
    }

    /* the category: its name, its rows; a new one slides in */
    panel(dx, ptop, dw, BOTTOM - ptop, a);
    float k = fminf(1, (now - t_scat) / 0.2f), ca = a * k, cx = 20 * expf(-(now - t_scat) * 12);
    int tf = compact ? F_HEAD : F_TITLE;
    float px = dx + (compact ? 20 : 32) + cx, y = ptop + (compact ? 16 : 24), iw = dw - (compact ? 40 : 64);
    if (scat == SCAT_MUSIC) {
        /* a game's tracks: its name as the title, sliding in as a category does */
        float km = fminf(1, (now - t_mu) / 0.2f), xm = 20 * expf(-(now - t_mu) * 12);
        int lv1 = sfocus && mu_level == 1 && mu_gi < nmu;
        ui_text(tf, px + (lv1 ? xm : 0), y, lv1 ? GAMES[mu[mu_gi].g].name : SCATS[scat].name,
                C(P_TEXT, ca * (lv1 ? km : 1)), 0);
        y += ui_line_height(tf) * 1.6f;
        music_panel(px, y, iw, dx, dw, ca, a, dt);
        return;
    }
    ui_text(tf, px, y, SCATS[scat].name, C(P_TEXT, ca), 0);
    y += ui_line_height(tf) * 1.6f;
    if (scat == SCAT_THEMES) {
        themes_panel(px, y, iw, ca, a, dt);
        return;
    }
    if (scat == SCAT_UPDATE) {
        su_panel(px, y, iw, ca, dt);
        return;
    }
    float rh2 = compact ? 39 : 48;
    sm_row = sm(sm_row, (float)sidx, dt, 18);
    int *v, n = scat_n(scat), slots = n + (scat == SCAT_BG);      /* (CPU Activity's button: a row's place) */

    /* the rows' view: what the help under them leaves, the most any row of the category needs, so
     * that the view keeps its size from row to row. Where the rows do not fit it scrolls by whole
     * rows, the chosen one with a row beyond it in view (as the value menu does) */
    float foot = 0;
    for (int i = 0; i < n; i++)
        foot = fmaxf(foot, srow_foot_h(scat_row(scat, i), iw));
    if (scat == SCAT_BG)
        foot = fmaxf(foot, ui_text_wrap_height(F_SMALL, PROC_HELP, iw - 14) + 10);
    int vis = (int)((BOTTOM - 10 - foot - y) / rh2);
    vis = vis < 1 ? 1 : vis;
    int scroll = slots > vis;
    if (!scroll)
        s_top = 0;
    else {
        int m = vis > 4;
        if (sfocus && sidx - m < s_top)
            s_top = sidx - m;
        if (sfocus && sidx + m > s_top + vis - 1)
            s_top = sidx + m - vis + 1;
        s_top = s_top > slots - vis ? slots - vis : s_top;
        s_top = s_top < 0 ? 0 : s_top;
    }
    sm_stop = sm(sm_stop, (float)s_top, dt, 18);
    float view = (scroll ? vis : slots) * rh2;
    if (scroll) {
        /* the rows' boxes and their gaps, the halo of the chosen one up to the gap's width */
        float y0 = y - 7, y1 = y + view + 1;
        vb_flush();
        glEnable(GL_SCISSOR_TEST);
        ui_scissor(dx, y0, dw, y1 - y0);
    }
    for (int i = 0; i < n; i++) {
        float ry = y + (i - sm_stop) * rh2;
        if (ry < y - rh2 || ry > y + view)
            continue;
        int r = scat_row(scat, i), foc = sfocus && sidx == i;
        const setting *st = srow(r, &v);
        float pop = foc ? 1 + 0.12f * expf(-(now - t_value) * 10) : 1;
        row_leaves = r == VR2W_ROW;
        setting_row(px, ry, iw, rh2 - 6, st->label, st->opt[*v], foc, pop, ca);
        row_leaves = 0;
    }
    if (scat == SCAT_BG) {
        /* Processes: a button in the place of a row, after the last */
        float bw = compact ? 170 : 200, ry = y + (n - sm_stop) * rh2;
        button_f(px + 14, ry + 2, bw, rh2 - 10, "Processes", ca, proc_btn() && !proc_open, F_SMALL);
    }
    if (sfocus && !proc_btn())
        focus_box(px, y + (sm_row - sm_stop) * rh2, iw, rh2 - 6, a, 1);
    if (scroll) {
        vb_flush();
        glDisable(GL_SCISSOR_TEST);
        /* the scroll bar: where the view is in the rows */
        float bx = dx + dw - 13, bh = view - 6, th = fmaxf(16, bh * vis / slots);
        ui_rect(bx, y, 4, bh, C(P_TEXT, 0.12f * ca));
        ui_rect(bx, y + (bh - th) * sm_stop / (slots - vis), 4, th, C(P_ACCENT, ca));
    }
    float hy = y + view + 10;
    if (!sfocus)
        return;
    if (proc_btn()) {
        ui_text_wrap(F_SMALL, px + 14, hy, PROC_HELP, C(P_TEXT, 0.62f * a), iw - 14);
        return;
    }
    hy += ui_text_wrap(F_SMALL, px + 14, hy, srow(crow, &v)->help, C(P_TEXT, 0.62f * a), iw - 14) + 10;
    if (crow >= HOLD_ROW(0) && crow < HOLD_ROW(BG_NKNOWN)) {
        /* whether it runs here */
        int k = crow - HOLD_ROW(0);
        ui_text(F_BODY, px + 14, hy + 4, bg_known_pid(k) ? "Running on this MiSTer" : "Not running on this MiSTer",
                C(P_TEXT, 0.9f * a), 0);
    }
    if (crow == MENU_ROW) {
        /* where it is: the menu's path as MiSTer's menu shows it */
        char where[256];
        const char *par = PSETTINGS[PSET_MENU].val[psetv[PSET_MENU]];
        snprintf(where, sizeof where, "In MiSTer's menu: %s%sPinedra Collection", par[0] ? par + 1 : "", par[0] ? " > " : "");
        ui_text(F_BODY, px + 14, hy + 4, where, C(P_TEXT, 0.9f * a), 0);
    }
    if (crow == GAMES_ROW) {
        /* the folder, the drive's room */
        char where[700], fr[32];
        long long r = room_at(games_root());
        bytes_text(fr, sizeof fr, r);
        snprintf(where, sizeof where, "%s%s%s%s", games_root(), r >= 0 ? " (" : "", r >= 0 ? fr : "",
                 r >= 0 ? " free)" : "");
        ui_text_wrap(F_BODY, px + 14, hy + 4, where, C(P_TEXT, 0.9f * a), iw - 14);
    }
    if (frame_due()) {
        if (!pk.open)
            area_frame(a);              /* (with a menu open: over its shade, picker) */
    } else if (crow == AREA_ROW)
        ui_text_wrap(F_SMALL, px + 14, hy, AREA_NOTE, C(P_ACCENT, a), iw - 14);
}

/* ---- the guide --------------------------------------------------------------------------------
 * The player's guide (release/README.md, which the package installs as pinedra/README.md) as a page:
 * the same text, so the two never differ. Its Markdown as far as the guide uses it: headings,
 * paragraphs, "- " and "1. " lists, the table of the games' files (a row an item, its header and
 * rule left out); `code` and **bold** marks left out, the few non-ASCII characters as ASCII (the
 * font holds ASCII). Up and down scroll, left and right a screen. */
enum { GB_TITLE, GB_HEAD, GB_TEXT, GB_ITEM };
typedef struct {
    int kind;
    char *text;
    char mark[8];       /* an item's: "" a bullet, else its number ("1.") */
    float h;            /* its height at gb_w */
} gblock;
static gblock *gb;
static int ngb;
static float gb_w = -1, gb_total, sm_guide;

static void guide_add(int kind, const char *text, const char *mark)
{
    gb = realloc(gb, (size_t)(ngb + 1) * sizeof *gb);
    gb[ngb].kind = kind;
    gb[ngb].text = strdup(text);
    snprintf(gb[ngb].mark, sizeof gb[ngb].mark, "%s", mark);
    gb[ngb].h = 0;
    ngb++;
}

/* the marks out, UTF-8 to ASCII (x for the multiplication sign, the dashes and quotes, (C) for the
 * copyright sign) */
static void guide_clean(char *d, const char *s, size_t n)
{
    size_t o = 0;
    while (*s && o + 1 < n) {
        unsigned char c = (unsigned char)*s;
        if (c == '`' || (c == '*' && s[1] == '*')) {
            s += c == '*' ? 2 : 1;
            continue;
        }
        if (c < 0x80) {
            d[o++] = (char)c;
            s++;
            continue;
        }
        unsigned u = 0;
        int len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        u = c & (len == 2 ? 0x1F : len == 3 ? 0x0F : 0x07);
        for (int i = 1; i < len && s[i]; i++)
            u = u << 6 | ((unsigned char)s[i] & 0x3F);
        s += len;
        if (u == 0xA9 && o + 3 < n) {
            d[o++] = '(', d[o++] = 'C', d[o++] = ')';
            continue;
        }
        if (u == 0x2026 && o + 3 < n) {    /* (an ellipsis, in an author's release notes) */
            d[o++] = '.', d[o++] = '.', d[o++] = '.';
            continue;
        }
        d[o++] = u == 0xD7 ? 'x' : u == 0x2013 || u == 0x2014 ? '-' : u == 0x2018 || u == 0x2019 ? '\''
               : u == 0x201C || u == 0x201D ? '"' : u == 0xA0 ? ' ' : '?';
    }
    d[o] = 0;
}

static void guide_load(void)
{
    char path[1100], line[1024], text[4096] = "", mark[8] = "";
    int kind = -1, table_row = 0, skip = 0;
    snprintf(path, sizeof path, "%s/README.md", root);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
#define FLUSH() do { if (kind >= 0 && text[0]) guide_add(kind, text, mark); kind = -1; text[0] = 0; mark[0] = 0; } while (0)
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char c[1024];
        guide_clean(c, line, sizeof c);
        const char *t = c;
        while (*t == ' ')
            t++;
        if (!*t) {
            FLUSH();
            table_row = 0;
            continue;
        }
        if (t[0] == '#') {
            FLUSH();
            int lv = 0;
            while (t[lv] == '#')
                lv++;
            /* the guide's "Installing" is for before the installation: whoever reads it here has
             * Pinedra installed, so it is left out, up to the next section */
            const char *ht = t + lv + (t[lv] == ' ');
            if (lv <= 2)
                skip = lv == 2 && !strcmp(ht, "Installing");
            if (!skip)
                guide_add(lv == 1 ? GB_TITLE : GB_HEAD, ht, "");
            continue;
        }
        if (skip)
            continue;
        if (t[0] == '|') {
            FLUSH();
            /* the cells; the first row (the header) and the rule left out */
            char cells[1024] = "";
            int nc = 0, rule = 1;
            char *row = strdup(t + 1), *save = NULL;
            for (char *cell = strtok_r(row, "|", &save); cell; cell = strtok_r(NULL, "|", &save)) {
                while (*cell == ' ')
                    cell++;
                for (char *e = cell + strlen(cell); e > cell && e[-1] == ' '; )
                    *--e = 0;
                if (strspn(cell, "-: ") != strlen(cell))
                    rule = 0;
                if (!*cell)
                    continue;
                snprintf(cells + strlen(cells), sizeof cells - strlen(cells), "%s%s", nc++ ? " - " : "", cell);
            }
            free(row);
            if (table_row++ > 0 && !rule && nc)
                guide_add(GB_ITEM, cells, "");
            continue;
        }
        const char *num = t;
        while (*num >= '0' && *num <= '9')
            num++;
        if ((t[0] == '-' && t[1] == ' ') || (num > t && num[0] == '.' && num[1] == ' ')) {
            FLUSH();
            kind = GB_ITEM;
            if (t[0] == '-')
                t += 2;
            else {
                snprintf(mark, sizeof mark, "%.*s", (int)(num - t + 1), t);
                t = num + 2;
            }
            snprintf(text, sizeof text, "%s", t);
            continue;
        }
        /* a paragraph's next line, or an item's */
        if (kind < 0)
            kind = GB_TEXT;
        snprintf(text + strlen(text), sizeof text - strlen(text), "%s%s", text[0] ? " " : "", t);
    }
    FLUSH();
#undef FLUSH
    fclose(f);
}

static int gb_font(int kind) { return kind == GB_TITLE ? (compact ? F_HEAD : F_TITLE) : kind == GB_HEAD ? F_ROW : F_BODY; }
static float gb_indent(void) { return compact ? 26 : 34; }

/* each block's height (its text and the space after it) at the text's width w */
static void guide_measure(float w)
{
    gb_w = w;
    gb_total = 0;
    for (int i = 0; i < ngb; i++) {
        int f = gb_font(gb[i].kind);
        float lh = ui_line_height(f);
        float tw = w - (gb[i].kind == GB_ITEM ? gb_indent() : 0);
        float h = ui_text_wrap_height(f, gb[i].text, tw);
        /* space before a heading, after a paragraph or a list's last item */
        float before = gb[i].kind == GB_HEAD && i ? lh * 1.1f : 0;
        float after = gb[i].kind == GB_TITLE ? lh * 0.5f : gb[i].kind == GB_HEAD ? lh * 0.35f
                    : gb[i].kind == GB_ITEM && i + 1 < ngb && gb[i + 1].kind == GB_ITEM ? lh * 0.25f : lh * 0.7f;
        gb[i].h = before + h + after;
        gb_total += gb[i].h;
    }
}

static void guide_page(float dt)
{
    float a = page_a(), ox = page_x();
    float x = M + ox, w = ui_w - 2 * M, h = BOTTOM - TOP;
    panel(x, TOP, w, h, a);
    float pad = compact ? 20 : 32, tx = x + pad, tw = w - 2 * pad - 18;
    float top = TOP + (compact ? 12 : 18), view = h - (compact ? 24 : 36);
    if (!ngb) {
        char t[1200];
        snprintf(t, sizeof t, "The guide is %s/README.md, which isn't on the card.", root);
        ui_text_wrap(F_BODY, tx, top + 8, t, C(P_TEXT, 0.8f * a), tw);
        return;
    }
    if (tw != gb_w)
        guide_measure(tw);
    float most = fmaxf(0, gb_total - view);
    guide_scroll = fminf(fmaxf(guide_scroll, 0), most);
    sm_guide = sm(sm_guide, guide_scroll, dt, 14);
    vb_flush();
    glEnable(GL_SCISSOR_TEST);
    ui_scissor(x, top, w, view);
    float y = top - sm_guide;
    for (int i = 0; i < ngb; i++) {
        const gblock *b = &gb[i];
        if (y + b->h >= top && y <= top + view) {
            int f = gb_font(b->kind);
            float lh = ui_line_height(f), yy = y + (b->kind == GB_HEAD && i ? lh * 1.1f : 0);
            if (b->kind == GB_ITEM) {
                if (b->mark[0])
                    ui_text(f, tx, yy, b->mark, C(P_ACCENT, a), 0);
                else
                    ui_rect(tx + 6, yy + lh * 0.45f, 7, 7, C(P_ACCENT, a));
                ui_text_wrap(f, tx + gb_indent(), yy, b->text, C(P_TEXT, 0.9f * a), tw - gb_indent());
            } else {
                ui_text_wrap(f, tx, yy, b->text, C(P_TEXT, (b->kind == GB_TEXT ? 0.9f : 1) * a), tw);
                if (b->kind == GB_HEAD)
                    ui_rect(tx, yy + lh * 1.25f, 36, 3, C(P_ACCENT, a));
            }
        }
        y += b->h;
    }
    vb_flush();
    glDisable(GL_SCISSOR_TEST);
    /* the scroll bar: where the view is in the guide */
    if (most > 0) {
        float bx = x + w - pad + 2, th = fmaxf(30, view * view / gb_total);
        ui_rect(bx, top, 4, view, C(P_TEXT, 0.12f * a));
        ui_rect(bx, top + (view - th) * sm_guide / most, 4, th, C(P_ACCENT, a));
    }
}

/* the System rows read again every two seconds while the page shows (0.32.1): the uptime, the free space
 * and memory, the processor's clock as they are now, not as they were when Collection started */
static float t_sys = -10;

static void system_page(void)
{
    if (now - t_sys >= 2.0f) {
        sys_scan();
        t_sys = now;
    }
    float a = page_a(), ox = page_x();
    float x = M + ox, w = ui_w - 2 * M, h = BOTTOM - TOP;
    panel(x, TOP, w, h, a);
    int tf = compact ? F_HEAD : F_TITLE;
    ui_text(tf, x + (compact ? 20 : 32), TOP + (compact ? 16 : 24), "System", C(P_TEXT, a), 0);
    float kx = x + (compact ? 24 : 40), vx = x + (compact ? 190 : 300), y = TOP + (compact ? 70 : 100);
    float step = compact ? 36 : 44;
    if (tate) {
        /* (a screen on its side: the values right after the widest name, the room is theirs) */
        vx = kx;
        for (int i = 0; i < nsys; i++)
            vx = fmaxf(vx, kx + ui_text_width(F_ROW, sys_key[i]) + 16);
    }
    for (int i = 0; i < nsys; i++) {
        ui_text(F_ROW, kx, y, sys_key[i], C(P_TEXT, 0.62f * a), 0);
        if (tate) {
            /* (a screen on its side: a long value goes on in the next lines) */
            float vw = x + w - 20 - vx, vh = ui_text_wrap_height(F_BODY, sys_val[i], vw);
            ui_text_wrap(F_BODY, vx, y + 2, sys_val[i], C(P_TEXT, a), vw);
            y += fmaxf(step, vh + 12);
            continue;
        }
        ui_text(F_BODY, vx, y + 2, sys_val[i], C(P_TEXT, a), 0);
        y += step;
    }
    char t[300];
    if (report_text(t, sizeof t))
        ui_text(F_SMALL, kx, TOP + h - (compact ? 34 : 48), fit(F_SMALL, t, w - 2 * (kx - x)),
                C(atomic_load(&rep_state) == 2 ? P_ACCENT : P_TEXT, a), 0);
}

static void about_page(void)
{
    float a = page_a(), ox = page_x();
    float x = M + ox, w = ui_w - 2 * M, h = BOTTOM - TOP;
    panel(x, TOP, w, h, a);
    float sweep = fmodf(now - t_page, 5.0f);
    float shine = sweep < 0.9f ? sinf(sweep / 0.9f * 3.14159f) : 0;
    /* the lockup, its mark turning (a turn in 6 s), the line under it, the project's page; the
     * games' source ports are not listed here (Games shows each one's) */
    float lw = fminf(compact ? 470 : 620, w - 80);
    float ly = TOP + h * 0.36f;
    scene_lockup(x + w / 2, ly, lw, (now - t_page) * 6.2832f / 6.0f, shine * a);
    float y = ly + lw * 0.19f;
    /* Pinedra Collection's page (0.32.0): what it is, drawn by Pinedra GPU */
    const char *desc = "Pinedra Collection: games, apps and demos for MiSTer, drawn by Pinedra GPU.";
    if (ui_text_width(F_BODY, desc) <= w - 60)
        ui_text(F_BODY, x + w / 2, y, desc, C(P_TEXT, a), 1);
    else
        ui_text_wrap(F_BODY, x + 30, y, desc, C(P_TEXT, a), w - 60);
    /* what Pinedra GPU is and where the two are on GitHub, then the Patreon page; the games' source
     * ports and the libraries are under their own licences (Games shows each port, pinedra/licenses) */
    if (tate) {
        /* (a screen on its side: what Pinedra GPU is and its address in a line each) */
        ui_text(F_SMALL, x + w / 2, BOTTOM - 170, "Pinedra GPU is a fixed-function GPU for MiSTer:", C(P_TEXT, 0.62f * a), 1);
        ui_text(F_SMALL, x + w / 2, BOTTOM - 148, "github.com/catallo/pinedra-gpu", C(P_TEXT, 0.62f * a), 1);
    } else
        ui_text(F_SMALL, x + w / 2, BOTTOM - (compact ? 144 : 186), "Pinedra GPU is a fixed-function GPU for MiSTer: github.com/catallo/pinedra-gpu", C(P_TEXT, 0.62f * a), 1);
    ui_text(F_SMALL, x + w / 2, BOTTOM - (compact ? 118 : 154), "Pinedra Collection: github.com/pinedra-collection/collection", C(P_TEXT, 0.62f * a), 1);
    ui_text(F_SMALL, x + w / 2, BOTTOM - (compact ? 92 : 122), "patreon.com/pinedragpu", C(P_ACCENT, a), 1);
    /* what changed, release by release (news_dialog): the page's one control, at its bottom */
    if (nnb) {
        /* half the other buttons' size: the small font */
        float bw = compact ? 110 : 130, bh = compact ? 24 : 28;
        button_f(x + (w - bw) / 2, BOTTOM - (compact ? 46 : 60), bw, bh, "Changelog", a, !news_open, F_SMALL);
    }
}

/* ---- what's new -------------------------------------------------------------------------- */

/* The changes a player sees, release by release: the file CHANGELOG.txt beside the guide
 * (release/CHANGELOG.txt, written for the players with each release, the newest first). A line
 * that is an ISO date and nothing else (YYYY-MM-DD) starts a release's entry; the line right below
 * it is the entry's title ("Smoothness Update"), then paragraphs (a blank line between them) and
 * items ("- "), ASCII as the guide's. It opens by itself at
 * Config's first start after an update, when the file's newest date is later than the one seen
 * last (settings/news: "SEEN BEFORE N", the newest date shown, the one before that update and the number
 * of entries the newest date had: a second release on one day opens it too, 0.39.1), and
 * from the About page. The entries later than BEFORE are the new ones: bright, with "NEW" beside
 * their date; the older ones are fainter, and stay so. They keep that until the next update, on the
 * About page too. On a card that has no settings/news yet the newest entry counts as new. */
enum { NB_DATE, NB_TITLE, NB_TEXT, NB_ITEM };
typedef struct {
    int kind, fresh;
    char date[11];      /* its entry's */
    char *text;
    float h;            /* its height at nb_w */
} nblock;
static nblock *nb;
static float nb_w = -1, nb_total, sm_news, t_news = -10;
static int news_unseen;                 /* opened by itself: closing it writes settings/news */
static float t_news_close;              /* when it began to roll up (news_closing) */
static char news_newest[11], news_before[11];
static int news_count;                  /* the entries of the newest date (several releases on one day) */

static int iso_date(const char *t)
{
    static const char *pat = "dddd-dd-dd";
    for (int i = 0; i < 10; i++)
        if (pat[i] == 'd' ? t[i] < '0' || t[i] > '9' : t[i] != '-')
            return 0;
    return t[10] == 0;
}

static void news_add(int kind, const char *date, const char *text)
{
    nb = realloc(nb, (size_t)(nnb + 1) * sizeof *nb);
    nb[nnb].kind = kind;
    nb[nnb].fresh = 0;
    snprintf(nb[nnb].date, sizeof nb[nnb].date, "%s", date);
    nb[nnb].text = strdup(text);
    nb[nnb].h = 0;
    nnb++;
}

/* the file, and what was seen: returns whether there is something not seen yet */
static int news_load(void)
{
    char path[1100], line[1024], text[4096] = "", date[11] = "", second[11] = "", seen[11] = "";
    int kind = -1, title = 0;       /* title: the line right below a date */
    snprintf(path, sizeof path, "%s/CHANGELOG.txt", root);
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
#define FLUSH() do { if (kind >= 0 && text[0]) news_add(kind, date, text); kind = -1; text[0] = 0; } while (0)
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char c[1024];
        guide_clean(c, line, sizeof c);
        for (char *e = c + strlen(c); e > c && e[-1] == ' '; )
            *--e = 0;
        const char *t = c;
        while (*t == ' ')
            t++;
        if (iso_date(t)) {
            FLUSH();
            snprintf(date, sizeof date, "%.10s", t);
            news_add(NB_DATE, date, date);
            title = 1;
            continue;
        }
        if (!date[0])
            continue;                       /* before the first date: not an entry's */
        if (!*t) {
            FLUSH();
            title = 0;
            continue;
        }
        if (title && !(t[0] == '-' && t[1] == ' ')) {
            news_add(NB_TITLE, date, t);
            title = 0;
            continue;
        }
        title = 0;
        if (t[0] == '-' && t[1] == ' ') {
            FLUSH();
            kind = NB_ITEM;
            snprintf(text, sizeof text, "%s", t + 2);
            continue;
        }
        if (kind < 0)
            kind = NB_TEXT;
        snprintf(text + strlen(text), sizeof text - strlen(text), "%s%s", text[0] ? " " : "", t);
    }
    FLUSH();
#undef FLUSH
    fclose(f);
    for (int i = 0; i < nnb; i++)
        if (nb[i].kind == NB_DATE && strcmp(nb[i].date, news_newest) > 0)
            snprintf(news_newest, sizeof news_newest, "%s", nb[i].date);
    for (int i = 0; i < nnb; i++)
        if (nb[i].kind == NB_DATE && strcmp(nb[i].date, news_newest) < 0 && strcmp(nb[i].date, second) > 0)
            snprintf(second, sizeof second, "%s", nb[i].date);
    if (!nnb)
        return 0;
    news_count = 0;
    for (int i = 0; i < nnb; i++)
        news_count += nb[i].kind == NB_DATE && !strcmp(nb[i].date, news_newest);
    int seen_n = 1;                     /* the seen date's entries shown (a file before 0.39.1: one) */
    snprintf(path, sizeof path, "%s/settings/news", root);
    if ((f = fopen(path, "r"))) {
        char a[16] = "", b[16] = "";
        int c = 0, n = fscanf(f, "%15s %15s %d", a, b, &c);
        if (n >= 1 && iso_date(a))
            snprintf(seen, sizeof seen, "%.10s", a);
        if (n >= 2 && iso_date(b))
            snprintf(news_before, sizeof news_before, "%.10s", b);
        if (n >= 3 && c > 0)
            seen_n = c;
        fclose(f);
    }
    int later = !seen[0] || strcmp(news_newest, seen) > 0;
    int unseen = later || (!strcmp(news_newest, seen) && news_count > seen_n);
    if (unseen)                         /* (another entry of the same day: that day's entries are the new ones) */
        snprintf(news_before, sizeof news_before, "%s", later && seen[0] ? seen : second);
    for (int i = 0; i < nnb; i++)
        nb[i].fresh = strcmp(nb[i].date, news_before) > 0;
    return unseen;
}

static void news_show(int unseen)
{
    if (!nnb)
        return;
    news_open = 1, news_closing = 0, news_unseen = unseen;
    news_scroll = sm_news = 0;
    t_news = now;
}

static void news_close(void)
{
    news_closing = 1, t_news_close = now;   /* it rolls up; news_dialog ends it */
    if (!news_unseen)
        return;
    news_unseen = 0;
    char path[1100];
    snprintf(path, sizeof path, "%s/settings", root);
    mkdir(path, 0755);
    snprintf(path, sizeof path, "%s/settings/news", root);
    FILE *f = fopen(path, "w");
    if (f) {
        fprintf(f, "%s %s %d\n", news_newest, news_before, news_count);
        fclose(f);
    }
}

/* gibletto's release notes in What's new's sheet (after an update: upd_dialog's Release Notes): his Markdown
 * as its blocks, headings as titles, "- " lines as items, the rest as paragraphs; the changelog's blocks set
 * aside until the sheet has rolled up again (notes_end) */
static const char *news_title = "What's new";
static nblock *nb_keep;
static int nnb_keep, notes_on;

/* a line of his notes for the screen: guide_clean's (the marks out, UTF-8 to ASCII), and of Markdown's links
 * their text alone, its pictures left out */
static void notes_clean(char *d, const char *s, size_t n)
{
    char c[1024];
    guide_clean(c, s, sizeof c);
    size_t o = 0;
    for (const char *p = c; *p && o + 1 < n; ) {
        int img = p[0] == '!' && p[1] == '[';
        const char *t = p + img, *te = *t == '[' ? strstr(t, "](") : NULL, *ue = te ? strchr(te + 2, ')') : NULL;
        if (te && ue) {
            if (!img)
                for (const char *q = t + 1; q < te && o + 1 < n; q++)
                    d[o++] = *q;
            p = ue + 1;
            continue;
        }
        d[o++] = *p++;
    }
    d[o] = 0;
}

static void notes_end(void)
{
    for (int i = 0; i < nnb; i++)
        free(nb[i].text);
    free(nb);
    nb = nb_keep, nnb = nnb_keep, nb_keep = NULL, nnb_keep = 0, notes_on = 0;
    news_title = "What's new";
    nb_w = -1;                          /* measured again */
}

static void notes_show(int g)
{
    const gl_rel *r = gl_of(g);
    const char *md = r ? r->notes : NULL;
    if (!md || notes_on || news_open)
        return;
    nb_keep = nb, nnb_keep = nnb, nb = NULL, nnb = 0, notes_on = 1;
    char line[1024], c[1024], text[4096] = "";
    int kind = -1;
#define FLUSH() do { if (kind >= 0 && text[0]) news_add(kind, "", text); kind = -1; text[0] = 0; } while (0)
    for (const char *p = md; *p; ) {
        size_t len = strcspn(p, "\n");
        snprintf(line, sizeof line, "%.*s", (int)(len < sizeof line - 1 ? len : sizeof line - 1), p);
        p += len + (p[len] == '\n');
        notes_clean(c, line, sizeof c);
        for (char *e = c + strlen(c); e > c && (e[-1] == ' ' || e[-1] == '\t'); )
            *--e = 0;
        const char *t = c;
        while (*t == ' ' || *t == '\t')
            t++;
        if (!*t || !strncmp(t, "```", 3)) {
            FLUSH();
            continue;
        }
        if (t[0] == '#') {
            FLUSH();
            while (*t == '#')
                t++;
            while (*t == ' ')
                t++;
            if (*t)
                news_add(NB_TITLE, "", t);
            continue;
        }
        if ((t[0] == '-' || t[0] == '*') && t[1] == ' ') {
            FLUSH();
            kind = NB_ITEM;
            snprintf(text, sizeof text, "%s", t + 2);
            continue;
        }
        if (kind < 0)
            kind = NB_TEXT;
        snprintf(text + strlen(text), sizeof text - strlen(text), "%s%s", text[0] ? " " : "", t);
    }
    FLUSH();
#undef FLUSH
    if (!nnb) {
        notes_end();
        return;
    }
    for (int i = 0; i < nnb; i++)
        nb[i].fresh = 1;
    static char title[160];
    snprintf(title, sizeof title, "Release notes: %s %s", GAMES[g].name, r->a.tag);
    news_title = title;
    nb_w = -1;
    news_show(0);
}

static int nb_font(int kind) { return kind == NB_DATE ? F_ROW : kind == NB_TITLE ? F_HEAD : F_BODY; }

static void news_measure(float w)
{
    nb_w = w;
    nb_total = 0;
    for (int i = 0; i < nnb; i++) {
        int f = nb_font(nb[i].kind);
        float lh = ui_line_height(f);
        float h = nb[i].kind == NB_DATE ? lh : ui_text_wrap_height(f, nb[i].text, w - (nb[i].kind == NB_ITEM ? gb_indent() : 0));
        float before = nb[i].kind == NB_DATE && i ? lh * 0.9f : 0;
        float after = nb[i].kind == NB_DATE ? lh * 0.55f : nb[i].kind == NB_TITLE ? lh * 0.35f
                    : nb[i].kind == NB_ITEM && i + 1 < nnb && nb[i + 1].kind == NB_ITEM ? lh * 0.25f : lh * 0.6f;
        nb[i].h = before + h + after;
        nb_total += nb[i].h;
    }
}

/* the paper's roll at its lower edge: a cylinder (light along its upper third), its yellow outline
 * and glow, and a seam that comes round as it turns (angle: the paper it has let go over its radius) */
static void paper_roll(float x, float yr, float w, float r, float angle, float a)
{
    float x0 = x - 10, w0 = w + 20;
    col dk = C(P_PANEL, a), md = mixcol(C(P_PANEL, a), C(P_TEXT, a), 0.10f), lt = mixcol(C(P_PANEL, a), C(P_TEXT, a), 0.30f);
    col sh = C(P_BACKGROUND, 0.5f * a), none = C(P_BACKGROUND, 0);
    ui_rect4(x0, yr + r, w0, r * 1.4f, sh, sh, none, none);            /* its shadow on the page behind */
    ui_rect4(x0, yr - r, w0, r * 0.7f, md, md, lt, lt);
    ui_rect4(x0, yr - r + r * 0.7f, w0, r * 1.3f, lt, lt, dk, dk);
    if (sinf(angle) > 0)                                               /* the seam, on the near side */
        ui_rect(x0 + 3, yr - r * cosf(angle) - 1, w0 - 6, 2, C(P_TEXT, 0.38f * sinf(angle) * a));
    blend_add();
    ui_halo(x0, yr - r, w0, 2 * r, 16, C(P_ACCENT, 0.20f * a));
    blend_alpha();
    ui_rect_outline(x0, yr - r, w0, 2 * r, 2, C(P_ACCENT, a));
}

/* the dialog's pixels from y0 down to y1, no lower than the paper's edge */
static int news_clip(float x, float w, float y0, float y1, float edge)
{
    y1 = fminf(y1, edge);
    vb_flush();
    if (y1 <= y0)
        return 0;
    glEnable(GL_SCISSOR_TEST);
    ui_scissor(x, y0, w, y1 - y0);
    return 1;
}

#ifndef NEWS_ANIM
#define NEWS_ANIM 1.0f          /* the animations' length, times this (captures of their middle) */
#endif

/* over the page: the title, the entries (the new ones bright, the others fainter), Close. It
 * opens as a sheet of paper unrolling from its top edge, the roll running down ahead of the text
 * (0.55 s, fast first), and closes by rolling up again (0.34 s, slow first). */
static void news_dialog(float dt)
{
    float p;                    /* how far it is unrolled */
    if (news_closing) {
        float u = (now - t_news_close) / (0.34f * NEWS_ANIM);
        if (u >= 1) {
            news_open = news_closing = 0;
            if (notes_on)
                notes_end();            /* the changelog's blocks back */
            return;
        }
        p = 1 - u * u;
    } else {
        float u = fminf(1, (now - t_news) / (0.55f * NEWS_ANIM));
        p = 1 - (1 - u) * (1 - u) * (1 - u);
    }
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.72f * fminf(1, p * 2.5f)));
    int tf = compact ? F_HEAD : F_TITLE;
    float w = fminf(ui_w - 2 * M, compact ? 700 : 900), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float y = TOP - (compact ? 26 : 34), h = BOTTOM - y - 4;
    float bh = compact ? 40 : 50, bw = compact ? 180 : 220;
    float hv = h * p, edge = y + hv;                    /* the paper so far, and its lower edge */
    float ab = fminf(1, fmaxf(0, (p - 0.85f) / 0.15f)); /* the button and the scroll bar: once it lies flat */
    ui_rect(x, y, w, hv, C(P_BACKGROUND, 0.94f));       /* the page behind stays out of the text */
    panel(x, y, w, hv, 1);
    ui_rect_outline(x, y, w, hv, 2, C(P_ACCENT, 1));
    if (news_clip(x, w, y, y + h, edge))
        ui_text(tf, x + pad, y + pad * 0.7f, fit(tf, news_title, w - 2 * pad), C(P_TEXT, 1), 0);
    float top = y + pad * 0.7f + ui_line_height(tf) + (compact ? 12 : 16);
    float view = y + h - pad * 0.7f - bh - (compact ? 12 : 16) - top;
    float tx = x + pad, tw = w - 2 * pad - 18;
    ui_rect(tx, top - 2, w - 2 * pad, 2, C(P_TEXT, 0.14f));
    top += 8, view -= 8;
    if (tw != nb_w)
        news_measure(tw);
    float most = fmaxf(0, nb_total - view);
    news_scroll = fminf(fmaxf(news_scroll, 0), most);
    sm_news = sm(sm_news, news_scroll, dt, 14);
    float yy = top - sm_news;
    int shown = news_clip(x, w, top, top + view, edge);
    for (int i = 0; i < nnb && shown; i++) {
        const nblock *b = &nb[i];
        if (yy + b->h >= top && yy <= top + view) {
            int f = nb_font(b->kind);
            float lh = ui_line_height(f);
            /* an older entry: fainter, still easy to read (white at 58 % on the panel's near black) */
            float ta = b->fresh ? 0.95f : 0.58f;
            col link = C(P_ACCENT, b->fresh ? 1 : 0.7f);        /* an address: the project's link's yellow */
            if (b->kind == NB_DATE) {
                float dy = yy + (i ? lh * 0.9f : 0);
                float dw = ui_text(f, tx, dy, b->text, C(P_TEXT, b->fresh ? 1 : 0.62f), 0);
                if (b->fresh) {
                    float cw = ui_text_width(F_SMALL, "NEW") + 18, ch = 24, cy = dy + (lh - ch) / 2 + 1;
                    ui_rect(tx + dw + 14, cy, cw, ch, C(P_ACCENT, 1));
                    ui_text(F_SMALL, tx + dw + 14 + cw / 2, cy + 3, "NEW", C(P_ON_ACCENT, 1), 1);
                }
                ui_rect(tx, dy + lh * 1.22f, 36, 3, C(b->fresh ? P_ACCENT : P_TEXT, b->fresh ? 1 : 0.3f));
            } else if (b->kind == NB_TITLE) {
                ui_text_wrap(f, tx, yy, b->text, C(P_TEXT, b->fresh ? 1 : 0.62f), tw);
            } else if (b->kind == NB_ITEM) {
                ui_rect(tx + 6, yy + lh * 0.45f, 7, 7, C(b->fresh ? P_ACCENT : P_TEXT, b->fresh ? 1 : 0.45f));
                ui_text_wrap_links(f, tx + gb_indent(), yy, b->text, C(P_TEXT, ta), link, tw - gb_indent());
            } else {
                ui_text_wrap_links(f, tx, yy, b->text, C(P_TEXT, ta), link, tw);
            }
        }
        yy += b->h;
    }
    vb_flush();
    glDisable(GL_SCISSOR_TEST);
    if (most > 0 && ab > 0) {
        float bx = x + w - pad + 2, th = fmaxf(30, view * view / nb_total);
        ui_rect(bx, top, 4, view, C(P_TEXT, 0.12f * ab));
        ui_rect(bx, top + (view - th) * sm_news / most, 4, th, C(P_ACCENT, ab));
    }
    if (ab > 0)
        button(x + w - pad - bw, y + h - pad * 0.7f - bh, bw, bh, "Close", ab, !news_closing);
    /* the roll: thick with the paper still on it, thin and gone into the lower edge at the end */
    if (p < 1) {
        float r0 = compact ? 15 : 19, r = 4 + (r0 - 4) * (1 - p);
        paper_roll(x, edge, w, r, hv / (r0 * 0.6f), fminf(1, (1 - p) / 0.12f));
    }
}

static float foot_x;                    /* where the footer's hints end: the update's line has the rest (bgu_line) */
static void hint(float *x, float y, const char *key, const char *what)
{
    if (tate && strcmp(key, "...") &&
        *x + ui_text_width(F_SMALL, key) + 30 + ui_text_width(F_SMALL, what) > ui_w - M + 8)
        return;                         /* (a screen on its side: the last hints, the least needed, give way) */
    if (!strcmp(key, "...")) {          /* not a key: the install that runs (outlined as the keys) */
        float w = ui_text_width(F_SMALL, key) + 22;
        ui_rect_outline(*x, y - 1, w, 26, 1.5f, C(P_TEXT, 0.3f));
        ui_text(F_SMALL, *x + w / 2, y + 3, key, C(P_TEXT, 0.5f), 1);
        *x += w + 8;
    } else {
        *x += key_box(*x, y - 1, key, 2, 0) + 8;
    }
    *x += ui_text(F_SMALL, *x, y + 3, what, C(P_TEXT, 0.85f), 0) + (compact ? 18 : 26);
    foot_x = *x;
}


/* the instruments' download: its progress, or why it failed */
static void ins_dialog(void)
{
    float a = fminf(1, (now - t_ins) / 0.2f);
    int st = atomic_load(&ins_state), tf = compact ? F_HEAD : F_TITLE;
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.6f * a));
    float w = fminf(ui_w - 2 * M, compact ? 660 : 780), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float iw = w - 2 * pad, bh2 = compact ? 18 : 22;
    char t[700], d1[32], d2[32];
    /* the title "Downloading new MIDI instruments", then what it is; the name: MIDI instruments (EAWPats is
     * a patch set, Gravis UltraSound .pat files, not a SoundFont) */
    if (st == 3)
        snprintf(t, sizeof t, "Couldn't download the new MIDI instruments: %s. The music plays with the old ones, "
                 "and Pinedra Collection tries again the next time it starts.", ins_err[0] ? ins_err : "it failed");
    else
        snprintf(t, sizeof t, "This downloads EAWPats by Eric A. Welsh, a patch set with all 128 instruments and "
                 "drum kits, 32 MB from Gentoo's mirrors.");
    float th = ui_text_wrap_height(F_BODY, t, iw);
    float h = 2 * pad + ui_line_height(tf) + 12 + th + (st == 3 ? 0 : ui_line_height(F_BODY) * 0.6f + bh2 + 12 +
                                                        ui_line_height(F_BODY));
    float y = (ui_h - h) / 2, yy = y + pad;
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    ui_text(tf, x + pad, yy, "Downloading new MIDI instruments", C(P_TEXT, a), 0);
    yy += ui_line_height(tf) + 12;
    if (st == 3) {
        ui_text_wrap(F_BODY, x + pad, yy, t, C(P_ACCENT, a), iw);
        return;
    }
    long long dn = atomic_load(&ins_done), tot = atomic_load(&ins_total);
    float k = tot > 0 ? (float)((double)dn / (double)tot) : 0;
    ui_text_wrap(F_BODY, x + pad, yy, t, C(P_TEXT, 0.85f * a), iw);
    yy += th + ui_line_height(F_BODY) * 0.6f;
    ui_rect_outline(x + pad, yy, iw, bh2, 2, C(P_TEXT, 0.5f * a));
    ui_rect(x + pad + 4, yy + 4, (iw - 8) * fminf(1, k), bh2 - 8, C(P_ACCENT, a));
    yy += bh2 + 12;
    bytes_text(d1, sizeof d1, dn);
    bytes_text(d2, sizeof d2, tot);
    snprintf(t, sizeof t, "%s of %s", d1, d2);
    ui_text(F_BODY, x + pad, yy, t, C(P_TEXT, 0.9f * a), 0);
}

/* Move game files: the drives with their room, the chosen one's place, the move's progress */
static void move_dialog(void)
{
    float a = fminf(1, (now - t_mv) / 0.2f);
    int g = mv_g, st = atomic_load(&mv.state), tf = compact ? F_HEAD : F_TITLE;
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.6f * a));
    float w = fminf(ui_w - 2 * M, compact ? 700 : 860), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float iw = w - 2 * pad, rh = compact ? 40 : 46, h = fminf(BOTTOM - TOP + 20, compact ? 440 : 520);
    float y = (ui_h - h) / 2, yy = y + pad;
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    char t[700], bt[32];
    snprintf(t, sizeof t, "Move %s's files", GAMES[g].name);
    ui_text(tf, x + pad, yy, fit(tf, t, iw), C(P_TEXT, a), 0);
    yy += ui_line_height(tf) + 10;
    long long b = atomic_load(&gs[g].bytes);
    bytes_text(bt, sizeof bt, b);
    int inpkg = !strncmp(gdata[g], root, strlen(root));
    snprintf(t, sizeof t, inpkg ? "Currently in %s: %s%s%s%s. Pinedra's own files stay there." : "Currently on %s: %s%s%s%s",
             files_where(g), gdata[g], b > 0 ? " (" : "", b > 0 ? bt : "", b > 0 ? ")" : "");
    yy += ui_text_wrap(F_BODY, x + pad, yy, t, C(P_TEXT, 0.85f * a), iw) + 4;
    /* the games of the same folder move with it */
    char others[200] = "";
    int no = 0;
    for (int h2 = 0; h2 < NGAMES; h2++)
        if (h2 != g && !strcmp(GAMES[h2].dir, GAMES[g].dir) && gs[h2].installed) {
            size_t l = strlen(others);
            snprintf(others + l, sizeof others - l, "%s%s", no ? ", " : "", GAMES[h2].name);
            no++;
        }
    if (no) {
        snprintf(t, sizeof t, "This folder also holds %s: %s along.", others, no > 1 ? "they move" : "it moves");
        yy += ui_text_wrap(F_SMALL, x + pad, yy, t, C(P_TEXT, 0.62f * a), iw) + 4;
    }
    yy += compact ? 8 : 12;
    if (st == 0) {
        for (int i = 0; i < nstores; i++) {
            float ry = yy + i * rh;
            const char *why = mv_refuse(g, i);
            char fr[32], right[96];
            bytes_text(fr, sizeof fr, stores[i].free);
            snprintf(right, sizeof right, "%s", why ? why : stores[i].free >= 0 ? fr : "");
            if (!why && stores[i].free >= 0)
                snprintf(right, sizeof right, "%s free", fr);
            int f = compact ? F_BODY : F_ROW;
            ui_text(f, x + pad + 14, ry + (rh - 6 - ui_line_height(f)) / 2, stores[i].name,
                    C(P_TEXT, (why ? 0.45f : 1) * a), 0);
            ui_text(F_SMALL, x + pad + iw - 14, ry + (rh - 6 - ui_line_height(F_SMALL)) / 2, right,
                    C(P_TEXT, (why ? 0.45f : 0.75f) * a), 2);
            if (i == mv_sel)
                focus_box(x + pad, ry, iw, rh - 6, a, 1);
        }
        yy += nstores * rh + 6;
        if (nstores > 0 && !mv_refuse(g, mv_sel)) {
            snprintf(t, sizeof t, "To %.400s/games/pinedra/%s", stores[mv_sel].mount, GAMES[g].dir);
            ui_text_wrap(F_SMALL, x + pad + 14, yy, t, C(P_TEXT, 0.62f * a), iw - 14);
        }
    } else if (st == 1) {
        long long d = atomic_load(&mv.done), tot = atomic_load(&mv.total);
        float k = tot > 0 ? (float)((double)d / (double)tot) : 0, bw = iw, bh2 = compact ? 18 : 22;
        ui_rect_outline(x + pad, yy, bw, bh2, 2, C(P_TEXT, 0.5f * a));
        ui_rect(x + pad + 4, yy + 4, (bw - 8) * fminf(1, k), bh2 - 8, C(P_ACCENT, a));
        yy += bh2 + 12;
        char d1[32], d2[32];
        bytes_text(d1, sizeof d1, d);
        bytes_text(d2, sizeof d2, tot);
        /* the rate since the first bytes, "(xx MB/s)", in place of a note to keep Config running,
         * which the footer gives */
        if (d > 0 && mv_t0 < 0)
            mv_t0 = now, mv_d0 = d;
        float el = mv_t0 < 0 ? 0 : now - mv_t0;
        if (el >= 1)
            snprintf(t, sizeof t, "Moving: %s of %s (%.1f MB/s)", d1, d2, (double)(d - mv_d0) / el / 1e6);
        else
            snprintf(t, sizeof t, "Moving: %s of %s", d1, d2);
        ui_text_wrap(F_BODY, x + pad, yy, t, C(P_TEXT, 0.9f * a), iw);
    } else if (st == 2) {
        snprintf(t, sizeof t, "Done: the files are now in %s.", mv.dst);
        ui_text_wrap(F_BODY, x + pad, yy, t, C(P_ACCENT, a), iw);
    } else {
        snprintf(t, sizeof t, "Move failed: %s", mv.err[0] ? mv.err : "it failed");
        ui_text_wrap(F_BODY, x + pad, yy, t, C(P_ACCENT, a), iw);
    }
}

/* Delete game files: what goes and how much, Cancel and Delete (Cancel first), the progress */
static void delete_dialog(void)
{
    float a = fminf(1, (now - t_del) / 0.2f);
    int g = del_g, st = atomic_load(&del.state), tf = compact ? F_HEAD : F_TITLE;
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.6f * a));
    float w = fminf(ui_w - 2 * M, compact ? 660 : 780), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float iw = w - 2 * pad, bh = compact ? 44 : 56, gap = compact ? 24 : 36;
    /* what goes: the folder, or the folder but the others' parts, or the game's own parts */
    char what[900], size[64], also[400] = "", t[1000], kept[200] = "";
    if (del.rest) {
        /* the others that stay, those with a folder there */
        int stay[NGAMES], nk = 0;
        for (int h = 0; h < NGAMES; h++)
            if (!strcmp(GAMES[h].dir, GAMES[g].dir) && !del_goes(g, h)) {
                char pn[DEL_MAX][64], pp[1300];
                int np = 0, there = 0;
                struct stat ps;
                parts_of(h, pn, &np);
                for (int i = 0; i < np; i++) {
                    snprintf(pp, sizeof pp, "%.600s/%.63s", del.dir, pn[i]);
                    there |= lstat(pp, &ps) == 0;
                }
                if (there)
                    stay[nk++] = h;
            }
        for (int i = 0; i < nk; i++) {
            size_t l = strlen(kept);
            snprintf(kept + l, sizeof kept - l, "%s%s", i == 0 ? "" : i == nk - 1 ? " and " : ", ",
                     GAMES[stay[i]].name);
        }
        if (nk)
            snprintf(what, sizeof what, "Removes everything in %s except %s's folder%s", del.dir, kept,
                     nk > 1 ? "s" : "");
        else
            snprintf(what, sizeof what, "Removes everything in %s", del.dir);
    } else if (del.n == 1)
        snprintf(what, sizeof what, "Removes %s/%s", del.dir, del.names[0]);
    else {
        snprintf(what, sizeof what, "Removes these folders in %s:", del.dir);
        for (int i = 0; i < del.n; i++) {
            size_t l = strlen(what);
            snprintf(what + l, sizeof what - l, "%s %s", i ? "," : "", del.names[i]);
        }
    }
    char bt[32];
    bytes_text(bt, sizeof bt, atomic_load(&del.bytes));
    if (st == 1)
        snprintf(size, sizeof size, "counting ...");
    else
        snprintf(size, sizeof size, "%s, %d file%s", bt, atomic_load(&del.files), atomic_load(&del.files) == 1 ? "" : "s");
    snprintf(t, sizeof t, "%s (%s, on %s). That's the game data plus any saves and settings in there.", what, size,
             files_where(g));
    snprintf(also, sizeof also, "%s", del_also);
    const char *note = "Pinedra's own settings for the game stay. There's no undo.";
    char end[300];                      /* the outcome, where the buttons were */
    if (st == 4)
        snprintf(end, sizeof end, "Done: %s freed.", bt);
    else
        snprintf(end, sizeof end, "Delete failed: %s", del.err[0] ? del.err : "it failed");
    float th = ui_text_wrap_height(F_BODY, t, iw) + (also[0] ? 6 + ui_text_wrap_height(F_SMALL, also, iw) : 0)
               + 6 + ui_text_wrap_height(F_SMALL, note, iw);
    float h = 2 * pad + ui_line_height(tf) + 12 + th + 22
              + (st >= 4 ? fmaxf(bh, ui_text_wrap_height(F_BODY, end, iw)) : bh);
    float y = (ui_h - h) / 2, yy = y + pad;
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    snprintf(t + 900, 100, "Delete %.60s's files", GAMES[g].name);
    ui_text(tf, x + pad, yy, fit(tf, t + 900, iw), C(P_TEXT, a), 0);
    yy += ui_line_height(tf) + 12;
    yy += ui_text_wrap(F_BODY, x + pad, yy, t, C(P_TEXT, 0.9f * a), iw);
    if (also[0])
        yy += 6 + ui_text_wrap(F_SMALL, x + pad, yy + 6, also, C(P_TEXT, 0.75f * a), iw);
    yy += 6 + ui_text_wrap(F_SMALL, x + pad, yy + 6, note, C(P_TEXT, 0.62f * a), iw) + 22;
    if (st <= 2) {
        float bw = fminf(compact ? 200 : 240, (iw - gap) / 2);
        button(x + pad, yy, bw, bh, "Cancel", a, del_btn == 0);
        button(x + pad + bw + gap, yy, bw, bh, "Delete", st == 2 ? a : 0.45f * a, del_btn == 1);
    } else if (st == 3) {
        int dn = atomic_load(&del.done), tot = atomic_load(&del.files);
        float k = tot > 0 ? (float)dn / (float)tot : 0, bh2 = compact ? 18 : 22;
        ui_rect_outline(x + pad, yy, iw, bh2, 2, C(P_TEXT, 0.5f * a));
        ui_rect(x + pad + 4, yy + 4, (iw - 8) * fminf(1, k), bh2 - 8, C(P_ACCENT, a));
        snprintf(t, sizeof t, "Deleting: %d of %d files", dn, tot);
        ui_text(F_BODY, x + pad, yy + bh2 + 10, t, C(P_TEXT, 0.9f * a), 0);
    } else
        ui_text_wrap(F_BODY, x + pad, yy, end, C(P_ACCENT, a), iw);
}

/* the warning over the page: what MiSTer would do, "Don't show this again", Back and Proceed */
static void warn_dialog(void)
{
    float a = fminf(1, (now - t_warn) / 0.2f);
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.6f * a));
    int tf = compact ? F_HEAD : F_TITLE;
    float w = fminf(ui_w - 2 * M, compact ? 660 : 780), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float iw = w - 2 * pad, bh = compact ? 44 : 56, gap = compact ? 24 : 36, cs = compact ? 22 : 26;
    float h = 2 * pad + ui_line_height(tf) + 12 + ui_text_wrap_height(F_BODY, warn_text, iw) + 18 + cs + 22 + bh;
    float y = (ui_h - h) / 2, yy = y + pad;
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    ui_text(tf, x + pad, yy, "The screen may stay black", C(P_TEXT, a), 0);
    yy += ui_line_height(tf) + 12;
    yy += ui_text_wrap(F_BODY, x + pad, yy, warn_text, C(P_TEXT, 0.9f * a), iw) + 18;
    /* the box: yellow with a black check when ticked */
    float bx = x + pad, label = ui_text_width(F_BODY, "Don't show this again");
    if (warn_check) {
        ui_rect(bx, yy, cs, cs, C(P_ACCENT, a));
        stroke(bx + cs * 0.22f, yy + cs * 0.52f, bx + cs * 0.42f, yy + cs * 0.72f, cs * 0.13f, C(P_ON_ACCENT, a));
        stroke(bx + cs * 0.42f, yy + cs * 0.72f, bx + cs * 0.80f, yy + cs * 0.28f, cs * 0.13f, C(P_ON_ACCENT, a));
    } else {
        ui_rect_outline(bx, yy, cs, cs, 2, C(P_TEXT, 0.85f * a));
    }
    ui_text(F_BODY, bx + cs + 12, yy + (cs - ui_line_height(F_BODY)) / 2, "Don't show this again", C(P_TEXT, a), 0);
    if (warn_btn == 0)
        focus_box(bx - 8, yy - 6, cs + 12 + label + 18, cs + 12, a, 0);
    yy += cs + 22;
    float bw = fminf(compact ? 200 : 240, (iw - gap) / 2);
    button(x + pad, yy, bw, bh, "Back", a, warn_btn == 1);
    button(x + pad + bw + gap, yy, bw, bh, "Proceed", a, warn_btn == 2);
}


/* gibletto's ports, before his setup runs the first time: what goes into MiSTer.ini, Back and Add */
static void ini_dialog(void)
{
    float a = fminf(1, (now - t_ini) / 0.2f);
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.6f * a));
    int tf = compact ? F_HEAD : F_TITLE;
    float w = fminf(ui_w - 2 * M, compact ? 660 : 780), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float iw = w - 2 * pad, bh = compact ? 44 : 56, gap = compact ? 24 : 36;
    char t[700], up[16];
    for (int i = 0; GAMES[ini_g].dir[i] && i < 15; i++)
        up[i] = (char)toupper((unsigned char)GAMES[ini_g].dir[i]), up[i + 1] = 0;
    snprintf(t, sizeof t, "%s runs through its own MiSTer main program, MiSTer_%s, made by its author with the "
             "game. A section in MiSTer.ini switches it on for this game alone: [%s], with the line "
             "main=MiSTer_%s. Pinedra Collection adds it now and keeps a copy of MiSTer.ini beside it. Nothing "
             "else in MiSTer.ini changes.", GAMES[ini_g].name, up, core_of(ini_g), up);
    float h = 2 * pad + ui_line_height(tf) + 12 + ui_text_wrap_height(F_BODY, t, iw) + 22 + bh;
    float y = (ui_h - h) / 2, yy = y + pad;
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    ui_text(tf, x + pad, yy, "A section in MiSTer.ini", C(P_TEXT, a), 0);
    yy += ui_line_height(tf) + 12;
    yy += ui_text_wrap(F_BODY, x + pad, yy, t, C(P_TEXT, 0.9f * a), iw) + 22;
    float bw = fminf(compact ? 200 : 240, (iw - gap) / 2);
    button(x + pad, yy, bw, bh, "Back", a, ini_btn == 1);
    button(x + pad + bw + gap, yy, bw, bh, "Add", a, ini_btn == 2);
}

/* after the page's Update: the version it brought, Launch and Release Notes (none without his notes) */
static void upd_dialog(void)
{
    float a = fminf(1, (now - t_upd) / 0.2f);
    int g = upd_g, notes = gl_of(g) && gl_of(g)->notes;
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.6f * a));
    int tf = compact ? F_HEAD : F_TITLE;
    float w = fminf(ui_w - 2 * M, compact ? 660 : 780), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float iw = w - 2 * pad, bh = compact ? 44 : 56, gap = compact ? 24 : 36;
    char t[200], b[300];
    snprintf(t, sizeof t, "Update to %s was successful", gs[g].hver);
    snprintf(b, sizeof b, "%s %s is installed, with your saves and settings.%s", GAMES[g].name, gs[g].hver,
             notes ? " Release Notes shows its author's notes for this version." : "");
    float h = 2 * pad + ui_line_height(tf) + 12 + ui_text_wrap_height(F_BODY, b, iw) + 22 + bh;
    float y = (ui_h - h) / 2, yy = y + pad;
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    ui_text(tf, x + pad, yy, fit(tf, t, iw), C(P_TEXT, a), 0);
    yy += ui_line_height(tf) + 12;
    yy += ui_text_wrap(F_BODY, x + pad, yy, b, C(P_TEXT, 0.9f * a), iw) + 22;
    float bw = fminf(compact ? 200 : 240, (iw - gap) / 2);
    button(x + pad, yy, bw, bh, "Launch", a, upd_btn == 0);
    if (notes)
        button(x + pad + bw + gap, yy, bw, bh, "Release Notes", a, upd_btn == 1);
}

/* the value before back (B, or the time up): saved, and held in the core again */
static void keep_back(void)
{
    int *v;
    srow(keep_row, &v);
    *v = keep_was;
    t_value = now;
    int ok = save_all();
    osd_apply();
    osd_files(1);
    say(ok ? "Set back" : "Couldn't save the settings");
    keep_closing = 1, t_keep_close = now;
}

static void keep_dialog(void)
{
    if (!keep_closing && now - t_keep >= KEEP_SECS)
        keep_back();
    float a = fminf(1, (now - t_keep) / DLG_FADE);
    if (keep_closing) {
        float out = (now - t_keep_close) / DLG_FADE;
        if (out >= 1) {
            keep_open = keep_closing = 0;
            return;
        }
        a *= 1 - out;
    }
    int *v;
    const setting *st = srow(keep_row, &v);
    char t1[256], t2[256];
    snprintf(t1, sizeof t1, "%s is now %s. If your screen shows this, press A to keep it.", st->label,
             st->opt[*v]);
    int left = (int)ceilf(KEEP_SECS - (now - t_keep));
    snprintf(t2, sizeof t2, "Otherwise it goes back to %s in %d second%s.", st->opt[keep_was], left < 0 ? 0 : left,
             left == 1 ? "" : "s");
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.6f * a));
    int tf = compact ? F_HEAD : F_TITLE;
    float w = fminf(ui_w - 2 * M, compact ? 560 : 680), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float iw = w - 2 * pad, bh = compact ? 44 : 56, para = compact ? 8 : 10;
    float th = ui_text_wrap_height(F_BODY, t1, iw) + para + ui_text_wrap_height(F_BODY, t2, iw);
    float h = 2 * pad + ui_line_height(tf) + 12 + th + 22 + bh;
    float y = (ui_h - h) / 2, yy = y + pad;
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    ui_text(tf, x + pad, yy, "Keep this setting?", C(P_TEXT, a), 0);
    yy += ui_line_height(tf) + 12;
    yy += ui_text_wrap(F_BODY, x + pad, yy, t1, C(P_TEXT, 0.9f * a), iw) + para;
    yy += ui_text_wrap(F_BODY, x + pad, yy, t2, C(P_TEXT, 0.9f * a), iw);
    yy += 22;
    button(x + pad, yy, fminf(compact ? 200 : 240, iw), bh, "Keep", a, 1);
}


/* a setting's menu (pk, above): its entries are boxes like the row's value box (setting_row: white,
 * the small text in black, 28 units high), PK_GAP apart, as many as the page's height takes between
 * the header and the footer */
#define PK_GAP 4
static float pk_bh(void) { return vbox_h > 0 ? vbox_h : 28; }
static float pk_ih(void) { return pk_bh() + PK_GAP; }
static int pk_rows(void)
{
    int vis = (int)((BOTTOM - TOP + PK_GAP) / pk_ih());
    return vis < 1 ? 1 : vis > pk.n ? pk.n : vis;
}

/* the menu over its row (the same size and colours as the buttons): a column of boxes as the row's value
 * box is one, white with the value in small black text, all as wide as the widest needs, their right edge
 * at the box's, the one in force over the box (as far as the page's height lets it; 0.11.2 to 0.11.4 marked
 * it with a yellow check left of it, dropped as redundant); the entry lit yellow with a glow, as a focused
 * button, the light gliding from box to box; the column on a panel's near black, the page shaded behind. It
 * opens over PK_OPEN (eased out): the boxes fan out of the row's box to their places, opaque, nearer the
 * one in force over farther ones, so that each comes out from behind the one before it, the light yellow a
 * third of the way on; it closes over PK_CLOSE back into the box (faster towards the end), fading out on
 * the last third, so that the row's box shows the value taken, which pops as at a change. A list longer
 * than the page scrolls, a bar right of the column */
static void picker(float dt)
{
    float e;
    if (pk.closing) {
        float u = (now - pk.t_close) / PK_CLOSE;
        if (u >= 1) {
            pk.open = pk.closing = 0;
            if (pk.chosen)
                t_value = now;
            return;
        }
        e = 1 - u * u;
    } else {
        float u = fminf(1, (now - pk.t) / PK_OPEN);
        e = 1 - (1 - u) * (1 - u) * (1 - u);
    }
    int vis = pk_rows();
    float bh = pk_bh(), ih = pk_ih(), tw = 0;
    for (int i = 0; i < pk.n; i++)
        tw = fmaxf(tw, ui_text_width(F_SMALL, pk.text[i]));
    float bw = fmaxf(vbox_w, tw + 26);                 /* (setting_row's room around a value) */
    float bx = fmaxf(M, vbox_x + vbox_w - bw);
    float wh = vis * ih - PK_GAP;                       /* the window the boxes show in */
    float wy = fmaxf(TOP, fminf(vbox_y - (pk.cur - pk.top0) * ih, BOTTOM - wh));
    pk.sm_sel = sm(pk.sm_sel, (float)pk.sel, dt, 22);
    pk.sm_top = sm(pk.sm_top, (float)pk.top, dt, 16);
    /* the way: the column's edges from the row's box's, the boxes out of it */
    float l0 = vbox_x + (bx - vbox_x) * e, r0 = vbox_x + vbox_w + (bx + bw - vbox_x - vbox_w) * e, w0 = r0 - l0;
    float y0 = vbox_y + (wy - vbox_y) * e, h0 = bh + (wh - bh) * e;
    float fa = pk.closing ? fminf(1, e * 3) : 1;        /* faded out on the last third of the way back */
    float k = (pk.closing ? 1 : fminf(1, e * 3)) * fa;  /* the light */

    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.45f * e));
    if (pk.g == -1 && frame_due())
        area_frame(1);                  /* the picture's frame stays clear: the value lit shows on it */
    /* the column on a panel's near black, as the rows' boxes are: the page stays out of the gaps */
    ui_halo(l0 - PK_GAP, y0 - PK_GAP, w0 + 2 * PK_GAP, h0 + 2 * PK_GAP, 22, C(P_BACKGROUND, 0.7f * e * fa));
    ui_rect(l0 - PK_GAP, y0 - PK_GAP, w0 + 2 * PK_GAP, h0 + 2 * PK_GAP, C(P_PANEL, 0.96f * e * fa));

    vb_flush();
    glEnable(GL_SCISSOR_TEST);
    ui_scissor(0, wy - 1 / ui_px, ui_w, wh + 1 / ui_px);
    /* nearer the one in force (closing: the one taken) over farther ones */
    int ref = pk.closing ? pk.sel : pk.cur;
    float iy[PK_MAX];
    for (int i = 0; i < pk.n; i++)
        iy[i] = vbox_y + (wy + (i - pk.sm_top) * ih - vbox_y) * e;
    for (int d = pk.n; d >= 0; d--)
        for (int i = 0; i < pk.n; i++) {
            if (abs(i - ref) != d || iy[i] + bh < wy || iy[i] > wy + wh)
                continue;
            /* opaque: the boxes come out from behind the nearer ones as cards of a deck */
            ui_rect(l0, iy[i], w0, bh, mixcol(C(P_PANEL, fa), C(P_BUTTON, fa), 0.92f));
            ui_text(F_SMALL, l0 + w0 / 2, iy[i] + 5 + (bh - 28) / 2, pk.text[i], C(P_ON_BUTTON, fa), 1);
        }
    /* the light, and the text of the boxes it lies over again on it */
    float hy = vbox_y + (wy + (pk.sm_sel - pk.sm_top) * ih - vbox_y) * e, glow = 0.5f + 0.5f * sinf(now * 3);
    blend_add();
    ui_halo(l0, hy, w0, bh, 9, C(P_ACCENT, (0.20f + 0.14f * glow) * k));
    blend_alpha();
    ui_rect(l0, hy, w0, bh, C(P_ACCENT, k));
    for (int i = 0; i < pk.n; i++)
        if (fabsf(pk.sm_sel - i) < 1 && iy[i] + bh >= wy && iy[i] <= wy + wh)
            ui_text(F_SMALL, l0 + w0 / 2, iy[i] + 5 + (bh - 28) / 2, pk.text[i], C(P_ON_ACCENT, fa), 1);
    vb_flush();
    glDisable(GL_SCISSOR_TEST);
    /* a list longer than the page: its place in it */
    if (pk.n > vis) {
        float th = fmaxf(24, wh * vis / pk.n), sx = r0 + 8;
        float sy = wy + (wh - th) * pk.sm_top / (pk.n - vis);
        ui_rect(sx, wy, 4, wh, C(P_TEXT, 0.15f * e * fa));
        ui_rect(sx, sy, 4, th, C(P_ACCENT, e * fa));
    }
}

/* ---- the processor clock (0.22.0, clock.c) -------------------------------------------------------
 * At the first start of a release with it (no cpu_mhz= in all.cfg), after What's new: a question that says
 * why 1000 MHz is a good idea (or more, on a lucky board with good cooling): no game named, only that it
 * helps upcoming titles, no figures. Test 1000, Test 1200 or Stay at 800: every answer writes the player's
 * clock, which Collection's games take from then on (the driver, 0.5.57/0.5.59). A test (clock.c) keeps the
 * highest clock passed; a test that did not end (a freeze) is found at the next start (clock_left) and
 * said. */
enum { CLK_NONE, CLK_ASK, CLK_TEST, CLK_RESULT, CLK_FROZE, CLK_GPU_NOTE, CLK_GPU_BACK, CLK_ARC };
static int clk_pending, clk_btn, clk_step, clk_good, clk_result;
/* the GPU clock's notices (0.39.1), in the same dialog after the processor's: what 125 MHz means, once
 * after the update, and that the daemon set 100 MHz after a game stopped at 125 */
static int gpu_pending;

static int gpu_note_due(void)
{
    char p[1100];
    gpu_file(p, sizeof p, "gpu125.froze");
    if (access(p, F_OK) == 0)
        return CLK_GPU_BACK;
    gpu_file(p, sizeof p, "gpu_notice");
    if (access(p, F_OK) == 0)
        return CLK_NONE;
    snprintf(p, sizeof p, "%s/%s.rbf", root, CORE_125);
    return access(p, F_OK) == 0 ? CLK_GPU_NOTE : CLK_NONE;
}

/* a notice read: not again */
static void gpu_note_done(void)
{
    char p[1100];
    gpu_file(p, sizeof p, "gpu125.froze");
    unlink(p);
    gpu_file(p, sizeof p, "gpu_notice");
    FILE *f = fopen(p, "w");
    if (f) {
        fputs("seen\n", f);
        fclose(f);
    }
}
static float t_clk;

static int clk_set_mhz(void) { return atoi(ASETTINGS[ASET_CPU].val[asetv[ASET_CPU]]); }

/* the player's clock from now on (MHz), saved */
static void clk_keep(int mhz)
{
    asetv[ASET_CPU] = mhz >= 1200 ? 2 : mhz >= 1000 ? 1 : 0;
    cpu_chosen = 1;
    if (!save_all())
        say("Couldn't save the settings");
}

static void clk_start(int target)
{
    char sd[1100];
    snprintf(sd, sizeof sd, "%s/settings", root);
    mkdir(sd, 0755);
    int good = cpu_chosen ? clk_set_mhz() : 800;
    t_clk = now, clk_step = target, clk_good = good;
    if (clock_test_start(sd, good, target))
        clk_mode = CLK_TEST;
    else {
        clk_mode = CLK_RESULT, clk_result = 3;
        if (!cpu_chosen)
            clk_keep(800);
    }
}

/* ---- MiSTer.ini's [arcade] and the titles with their own button names (0.54.0) ---------------------------
 * An entry of the arcade kind makes main read MiSTer.ini's section [arcade] for the title too, which a player
 * may have written for the arcade cores (another screen mode, a filter). padnames.c works out the lines that give
 * the titles back what they have without that section (ini_block), and Collection asks once whether it may put
 * them at the end of MiSTer.ini (CLK_ARC, in the notices' dialog). After a yes its block, between its two marks,
 * is kept up to date without a word (another title with an entry, a changed [arcade]) and taken out when nothing
 * wants it any more. After a "Not now" (settings/arcade_ini) the question stays away, and the row Arcade settings
 * in Settings, General opens it. The file as it was before Collection's last change: settings/MiSTer.ini.before.
 * PND_MISTER_INI names another file (the tests), and a test tree has its own beside its root: a test never
 * writes to the card's */
static char arc_block[6000], arc_games[300];
static int arc_ngames, arc_pending, arc_on;

static const char *arc_ini(void)
{
    static char p[1200];
    const char *e = getenv("PND_MISTER_INI");
    snprintf(p, sizeof p, "%s/MiSTer.ini", fat_base());
    return e && *e ? e : p;
}

/* MiSTer.ini whole, from malloc. NULL without the file, and for one that is left alone: larger than 1 MB, or with
 * a 0 byte in it */
static char *arc_read(void)
{
    enum { MAX = 1 << 20 };
    FILE *f = fopen(arc_ini(), "rb");
    char *t = f ? malloc(MAX + 2) : NULL;
    if (!t) {
        if (f)
            fclose(f);
        return NULL;
    }
    size_t k = fread(t, 1, MAX + 1, f);
    fclose(f);
    if (k > MAX || memchr(t, 0, k)) {
        free(t);
        return NULL;
    }
    t[k] = 0;
    return t;
}

/* the lines for the titles that have an entry of the arcade kind now: arc_block and the number of its settings
 * lines, the titles' names for the question. -1 when it cannot be said (no file, more lines than arc_block
 * holds). *TEXT: the file, from malloc */
static int arc_work(char **text)
{
    static ini_title t[512];
    int nt = 0, more = 0;
    arc_block[0] = arc_games[0] = 0;
    arc_ngames = 0;
    *text = arc_read();
    if (!*text)
        return -1;
    for (int g = 0; g < NGAMES && nt < 512; g++) {
        char p[1100];
        snprintf(p, sizeof p, "%s/%s.mra", menu_dir(), GAMES[g].name);
        if (access(p, F_OK) != 0)
            continue;
        const char *c = core_file_of(g);
        t[nt].set = core_of(g);
        t[nt].own = c ? mra_rbf(c) : CONFIG_CORE;      /* (the core's own name is its file's) */
        nt++;
        size_t l = strlen(arc_games);
        if (!more && l + strlen(GAMES[g].name) + 2 < sizeof arc_games - 24)
            snprintf(arc_games + l, sizeof arc_games - l, "%s%s", l ? ", " : "", GAMES[g].name);
        else
            more++;
    }
    if (more)
        snprintf(arc_games + strlen(arc_games), 24, " and %d more", more);
    arc_ngames = nt;
    int k = nt ? ini_block(*text, t, nt, arc_block, sizeof arc_block) : 0;
    if (k < 0) {
        arc_block[0] = 0;
        free(*text);
        *text = NULL;
    }
    return k;
}

/* MiSTer.ini with BLOCK in the place of Pinedra's ("": without one). The file as it is goes into settings/
 * first, the new one is written beside it and renamed over it. 1 when done */
static int arc_write(const char *text, const char *block)
{
    char bak[1200], tmp[1300];
    char *nw = ini_block_put(text, block);
    if (!nw)
        return 0;
    snprintf(bak, sizeof bak, "%s/settings", root);
    mkdir(bak, 0755);
    snprintf(bak, sizeof bak, "%s/settings/MiSTer.ini.before", root);
    snprintf(tmp, sizeof tmp, "%s.pinedra", arc_ini());
    int ok = text_put(bak, text) == 0;
    FILE *f = ok ? fopen(tmp, "wb") : NULL;
    if (f) {
        ok = fputs(nw, f) >= 0 && fflush(f) == 0 && fsync(fileno(f)) == 0;
        ok = fclose(f) == 0 && ok;
        ok = ok && rename(tmp, arc_ini()) == 0;
        if (!ok)
            unlink(tmp);
    } else
        ok = 0;
    free(nw);
    return ok;
}

/* looked at after the menu's entries were brought up to date. Pinedra's block there: kept up to date or taken
 * out, without a word. Not there and wanted: arc_lines, and with ASK the question, unless it was answered with
 * "Not now" before */
static void arc_check(int ask)
{
    char *s, p[1100];
    int k = arc_work(&s);
    arc_lines = 0;
    if (k < 0)
        return;
    if (ini_block_there(s)) {
        if (!ini_block_is(s, arc_block) && arc_write(s, arc_block))
            printf("MiSTer.ini: Pinedra Collection's arcade lines %s\n", k ? "brought up to date" : "taken out");
    } else if (k > 0) {
        gpu_file(p, sizeof p, "arcade_ini");
        arc_lines = k;
        if (ask && access(p, F_OK) != 0)
            arc_pending = 1;
    }
    free(s);
}

/* the row of Settings, General: the question again */
static void arc_open(void)
{
    arc_check(0);
    if (arc_lines > 0)
        clk_mode = CLK_ARC, clk_btn = 0, t_clk = now;
    else
        say("MiSTer.ini needs no lines now");
}

/* the question answered: closed, and the Settings page's row, which may have gone, no longer under the focus */
static void arc_close(void)
{
    clk_mode = CLK_NONE;
    if (page == PG_SETTINGS) {
        int n = scat_n(scat) + (scat == SCAT_BG);
        if (sidx > n - 1)
            sidx = n > 0 ? n - 1 : 0;
        crow = scat_row(scat, sfocus ? (sidx < scat_n(scat) ? sidx : scat_n(scat) - 1) : 0);
    }
}

static void arc_answer(int add)
{
    char *s = NULL, p[1100];
    gpu_file(p, sizeof p, "arcade_ini");
    if (!add) {
        text_put(p, "no\n");
        say("MiSTer.ini stays as it is");
    } else {
        int k = arc_work(&s);
        if (k > 0 && arc_write(s, arc_block)) {
            unlink(p);
            arc_lines = 0;
            say("Added to MiSTer.ini");
        } else if (k == 0) {
            arc_lines = 0;
            say("MiSTer.ini needs no lines now");
        } else
            say("Couldn't write MiSTer.ini");
        free(s);
    }
    arc_close();
}

/* each frame: the question when it is due and nothing else is open; a test's end; the dialog */
static void clk_dialog(void);
static void clk_frame(void)
{
    int quiet = !clk_mode && !news_open && !keep_open && !pk.open && eng_g < 0 && mv_g < 0 && del_g < 0 &&
                ini_g < 0 && warn_g < 0 && !vis_on && !err_mode && !ins_mode && !su_mode;
    if (clk_pending && quiet)
        clk_mode = clk_pending, clk_pending = 0, clk_btn = 0, t_clk = now;
    else if (gpu_pending && !clk_pending && quiet)
        clk_mode = gpu_pending, gpu_pending = 0, clk_btn = 0, t_clk = now;
    else if (arc_due && arc_on && quiet) {
        arc_due = 0;                    /* MiSTer.ini by the menu's entries: its question after the other notices */
        arc_check(1);
    } else if (arc_pending && quiet)
        clk_mode = CLK_ARC, arc_pending = 0, clk_btn = 0, t_clk = now;
    if (clk_mode == CLK_TEST) {
        int step, good;
        float k;
        int s = clock_test_state(&step, &good, &k);
        if (s > 0) {
            clock_test_done();
            clk_result = s, clk_step = step, clk_good = good, t_clk = now;
            clk_mode = CLK_RESULT;
            /* passed, or calculation errors at a step: the highest passed; else as it was (800 for
             * a player who had not chosen yet: the question was answered) */
            if (s == 1 || s == 2)
                clk_keep(good);
            else if (!cpu_chosen)
                clk_keep(800);
        }
    }
    if (clk_mode)
        clk_dialog();
}

static void clk_action(int a)
{
    int ok = a == A_OK || a == A_PLAY;
    if (clk_mode == CLK_ASK) {
        if (a == A_LEFT && clk_btn > 0)
            clk_btn--;
        else if (a == A_RIGHT && clk_btn < 2)
            clk_btn++;
        else if (ok && clk_btn < 2)
            clk_start(clk_btn ? 1200 : 1000);
        else if (ok || a == A_BACK) {
            clk_keep(800);
            clk_mode = CLK_NONE;
            say("The processor stays at 800 MHz");
        }
    } else if (clk_mode == CLK_TEST) {
        if (a == A_BACK)
            clock_test_stop();
    } else if (clk_mode == CLK_ARC) {
        if (a == A_LEFT && clk_btn > 0)
            clk_btn--;
        else if (a == A_RIGHT && clk_btn < 1)
            clk_btn++;
        else if (ok || a == A_BACK)
            arc_answer(ok && clk_btn == 0);
    } else if (ok || a == A_BACK) {
        if (clk_mode == CLK_GPU_NOTE || clk_mode == CLK_GPU_BACK)
            gpu_note_done();
        clk_mode = CLK_NONE;
    }
}

static void clk_hints(float *x, float y)
{
    if (clk_mode == CLK_ASK) {
        hint(x, y, "Left Right", "Choose");
        hint(x, y, "A", "OK");
        hint(x, y, "B", "Stay at 800 MHz");
    } else if (clk_mode == CLK_TEST)
        hint(x, y, "B", "Stop the test");
    else if (clk_mode == CLK_ARC) {
        hint(x, y, "Left Right", "Choose");
        hint(x, y, "A", "OK");
        hint(x, y, "B", "Not now");
    } else
        hint(x, y, "A", "OK");
}

static void clk_dialog(void)
{
    float a = fminf(1, (now - t_clk) / 0.2f);
    ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 0.6f * a));
    int tf = compact ? F_HEAD : F_TITLE;
    float w = fminf(ui_w - 2 * M, compact ? 660 : 820), x = (ui_w - w) / 2, pad = compact ? 20 : 32;
    float iw = w - 2 * pad, bh = compact ? 44 : 56, gap = compact ? 16 : 28, bh2 = compact ? 18 : 22;
    float pg = ui_line_height(F_BODY) * 0.5f;
    char title[96], p[5][400];
    int np = 0, step, good;
    float k = 0;
    if (clk_mode == CLK_TEST)
        clock_test_state(&step, &good, &k);
    else
        step = clk_step, good = clk_good;
    switch (clk_mode) {
    case CLK_ASK:
        snprintf(title, sizeof title, "Make your MiSTer faster");
        /* a case for 1000 MHz: more demanding titles are coming */
        snprintf(p[np++], 400, "Your MiSTer's processor runs at 800 MHz as it comes. Most boards also run at "
                 "1000 MHz, a quarter faster, and the more demanding titles coming soon will need it. We "
                 "recommend testing 1000 MHz.");
        snprintf(p[np++], 400, "Pinedra raises the clock only while one of its games runs and puts it back when "
                 "the game ends. Nothing on your MiSTer is changed for good, and your other cores are not "
                 "affected.");
        snprintf(p[np++], 400, "Some boards aren't up to it and freeze. Pinedra Collection tests the clock "
                 "first. If your MiSTer freezes during the test, turn it off and on again, and Pinedra "
                 "Collection goes back to 800 MHz by itself.");
        snprintf(p[np++], 400, "1200 MHz runs on fewer boards still, it's down to the silicon lottery, and it "
                 "needs good cooling: a heatsink with a fan.");
        snprintf(p[np++], 400, "You can change this any time in Settings.");
        break;
    case CLK_TEST:
        snprintf(title, sizeof title, "Testing %d MHz", step);
        snprintf(p[np++], 400, "Both processor cores work at full load, half a minute for each clock. If the "
                 "picture freezes, turn your MiSTer off and on again. Pinedra Collection then goes back to %d "
                 "MHz by itself.", good);
        break;
    case CLK_GPU_NOTE:
        snprintf(title, sizeof title, "Pinedra GPU at 125 MHz");
        snprintf(p[np++], 400, "Pinedra's games now run with the GPU at 125 MHz, about 20%% faster. Some MiSTers "
                 "can't keep up with that, and a game may freeze or show wrong pixels.");
        snprintf(p[np++], 400, "If a game freezes the first time it runs at 125 MHz, wait half a minute, or "
                 "switch your MiSTer off and on again. Pinedra then goes back to 100 MHz by itself.");
        snprintf(p[np++], 400, "You can switch to 100 MHz any time in Settings, General, GPU clock. Pinedra "
                 "Collection itself always runs at 100 MHz, so you can always get there.");
        break;
    case CLK_GPU_BACK:
        snprintf(title, sizeof title, "Games back at 100 MHz");
        snprintf(p[np++], 400, "A game at 125 MHz didn't get through its first half minute, most likely because "
                 "the GPU stopped. Pinedra's games run at 100 MHz now.");
        snprintf(p[np++], 400, "You can try 125 MHz again in Settings, General, GPU clock. Please let us know on "
                 "Patreon or GitHub which MiSTer board you have, so that 125 MHz can work on more of them.");
        break;
    case CLK_ARC:
        snprintf(title, sizeof title, "Arcade settings in MiSTer.ini");
        snprintf(p[np++], 400, "Your MiSTer.ini has a section for arcade cores, [arcade]. MiSTer also applies it "
                 "to %s: %s.", arc_ngames == 1 ? "this game" : "these games", arc_games);
        snprintf(p[np++], 400, "Pinedra Collection can add a few lines at the end of MiSTer.ini so %s now. You "
                 "can also do this later in Settings, General.",
                 arc_ngames == 1 ? "this game keeps the settings it has" : "these games keep the settings they have");
        break;
    case CLK_FROZE:
        snprintf(title, sizeof title, "Back to %d MHz", good);
        snprintf(p[np++], 400, "The test of %d MHz didn't finish, so your MiSTer probably froze. Pinedra's games "
                 "use %d MHz. You can test again any time in Settings, General.", step, good);
        break;
    default:
        if (clk_result == 1) {
            snprintf(title, sizeof title, "%d MHz it is", good);
            snprintf(p[np++], 400, "Your MiSTer passed the test at %d MHz. Pinedra's games use it from now on. "
                     "You can change it any time in Settings, General.", good);
        } else if (clk_result == 2) {
            snprintf(title, sizeof title, "Staying at %d MHz", good);
            if (good > 800)
                snprintf(p[np++], 400, "Your MiSTer made calculation errors at %d MHz, so Pinedra's games use %d "
                         "MHz, which it passed.", step, good);
            else
                snprintf(p[np++], 400, "Your MiSTer made calculation errors at %d MHz, so it stays at 800 MHz, "
                         "the clock it came with.", step);
        } else if (clk_result == 3) {
            snprintf(title, sizeof title, "The clock can't change");
            snprintf(p[np++], 400, "This MiSTer's Linux can't change the processor clock. Updating MiSTer with "
                     "update_all brings that. The clock stays at %d MHz.", clk_set_mhz());
        } else {
            snprintf(title, sizeof title, "Test stopped");
            snprintf(p[np++], 400, "Nothing changed. The clock stays at %d MHz. You can test again any time in "
                     "Settings, General.", clk_set_mhz());
        }
    }
    /* MiSTer.ini's question shows the lines it would add (without the marks): as many as fit */
    char al[11][100];
    int nal = 0, amore = 0;
    for (const char *s = arc_block; clk_mode == CLK_ARC && *s;) {
        size_t l = strcspn(s, "\r\n");
        if (l && *s != ';' && nal < (compact ? 6 : 10))
            snprintf(al[nal++], sizeof al[0], "%.*s", (int)l, s);
        else if (l && *s != ';')
            amore++;
        s += l;
        s += strspn(s, "\r\n");
    }
    if (amore)
        snprintf(al[nal++], sizeof al[0], "and %d more line%s", amore, amore == 1 ? "" : "s");
    /* the body's font: the smaller one where the text would not fit the screen (the question at 640 x
     * 480: its layout is 800 x 600, and the text runs to about 600 rows in the body's font) */
    int bf = F_BODY;
    float h;
    for (;;) {
        h = 2 * pad + ui_line_height(tf) + 12 + 22 + (clk_mode == CLK_TEST ? bh2 : bh);
        h += nal ? pg + nal * ui_line_height(F_SMALL) : 0;
        for (int i = 0; i < np; i++)
            h += ui_text_wrap_height(bf, p[i], iw) + (i ? pg : 0);
        if (h <= ui_h - 16 || bf == F_SMALL)
            break;
        bf = F_SMALL, pg = ui_line_height(F_SMALL) * 0.5f;
    }
    float y = (ui_h - h) / 2, yy = y + pad;
    panel(x, y, w, h, a);
    ui_rect_outline(x, y, w, h, 2, C(P_ACCENT, a));
    ui_text(tf, x + pad, yy, fit(tf, title, iw), C(P_TEXT, a), 0);
    yy += ui_line_height(tf) + 12;
    for (int i = 0; i < np; i++)
        yy += ui_text_wrap(bf, x + pad, yy, p[i], C(P_TEXT, 0.9f * a), iw) + (i < np - 1 ? pg : 0);
    if (nal)
        yy += pg;
    for (int i = 0; i < nal; i++, yy += ui_line_height(F_SMALL))
        ui_text(F_SMALL, x + pad + 24, yy, fit(F_SMALL, al[i], iw - 24), C(P_TEXT, 0.7f * a), 0);
    yy += 22;
    if (clk_mode == CLK_TEST) {
        ui_rect_outline(x + pad, yy, iw, bh2, 2, C(P_TEXT, 0.5f * a));
        ui_rect(x + pad + 4, yy + 4, (iw - 8) * fminf(1, k), bh2 - 8, C(P_ACCENT, a));
    } else if (clk_mode == CLK_ASK) {
        static const char *lab[3] = { "Test 1000 MHz", "Test 1200 MHz", "Stay at 800 MHz" };
        float bw = (iw - 2 * gap) / 3;
        for (int i = 0; i < 3; i++)
            button_f(x + pad + i * (bw + gap), yy, bw, bh, lab[i], a, clk_btn == i, compact ? F_SMALL : F_ROW);
    } else if (clk_mode == CLK_ARC) {
        static const char *lab[2] = { "Add", "Not now" };
        float bw = fminf(compact ? 200 : 240, (iw - gap) / 2);
        for (int i = 0; i < 2; i++)
            button_f(x + pad + i * (bw + gap), yy, bw, bh, lab[i], a, clk_btn == i, compact ? F_SMALL : F_ROW);
    } else {
        float bw = fminf(compact ? 200 : 240, iw);
        button(x + pad, yy, bw, bh, "OK", a, 1);
    }
}

/* what waited for the instruments' download: the game played, or the Music Player's track */
static void ins_go_on(void)
{
    int after = ins_after, g = ins_g;
    ins_after = 0, ins_g = -1;
    if (after == INS_GAME && g >= 0)
        play(g);
    else if (after == INS_TRACK && np_g >= 0)
        music_start(&np[np_i], mu_cfg());
}

/* each frame: the instruments' download's end, then the game or the tune it waited for */
static void ins_frame(void)
{
    if (ins_mode == 2 && atomic_load(&ins_state) == 2) {
        ins_mode = 0;
        atomic_store(&ins_state, 0);
        say("New MIDI instruments installed");
        ins_go_on();
    }
    if (ins_mode)
        ins_dialog();
}

/* each frame: the notice when a newer release has been found and nothing else is open (after What's new and the
 * clocks' questions), once for a release; the update's end; the notice or the window */
static void su_frame(float dt)
{
    static int taken;
    if (!taken && atomic_load(&su_state) == 2) {
        taken = 1;
        su_pending = su_auto && !su_seen();
    }
    int quiet = !su_mode && !clk_mode && !clk_pending && !gpu_pending && !news_open && !keep_open && !pk.open &&
                eng_g < 0 && mv_g < 0 && del_g < 0 && ini_g < 0 && warn_g < 0 && upd_g < 0 && dlg < 0 && !proc_open &&
                !vis_on && !err_mode && !ins_mode && !party && t_exit < 0;
    if (su_pending && quiet && su_known()) {
        su_pending = 0, su_mode = 1, su_btn = 0, t_su = now, su_scroll = su_sm = 0;
        su_seen_write();
    }
    int st = atomic_load(&su_run);
    if (su_mode == 2 && st == 4) {      /* cancelled: nothing was changed */
        su_close();
        say("Update cancelled");
    }
    if (su_mode == 2 && st >= 2 && t_su_end < 0)
        t_su_end = now, su_btn = 0;
    /* done: the check for a moment, then the new Pinedra Collection (main's end asks the daemon for it) */
    if (su_mode == 2 && st == 2 && su_auto && !su_restart && t_exit < 0 && now - t_su_end > 2.6f)
        su_restart = 1, t_exit = now;
    if (su_mode == 1)
        su_notice(dt);
    else if (su_mode == 2)
        su_window(dt);
}

/* A game's new program on its way (bgu_next): the footer's right end. A small ring with a piece that turns,
 * "Updating NAME", the part done and, with more than one game, the count. At the end the ring whole with a check
 * for a moment; after a failure a "!" in it and "Couldn't update NAME" (the reason is on the game's page). What
 * the hints leave of the footer's width decides how much of it is said. Returns 1 while it shows */
static int bgu_line(float dt)
{
    int st = atomic_load(&bgu_state), g = bgu_g;
    if (g < 0 || st == 0 || st == 4 || err_mode || t_exit >= 0)
        return 0;
    float a = fminf(1, (now - t_bgu) / 0.3f);
    if (st >= 2)
        a = fminf(a, fmaxf(0, ((st == 2 ? BGU_DONE_SECS : BGU_FAIL_SECS) - (now - t_bgu_end)) / 0.3f));
    long long dn = atomic_load(&bgu_done), tot = atomic_load(&bgu_total);
    bgu_part = sm(bgu_part, st == 2 ? 1 : tot > 0 ? (float)((double)dn / (double)tot) : 0, dt, 5);
    char name[96], pct[16] = "", of[24] = "";
    const char *alt;
    if (st == 1) {
        snprintf(name, sizeof name, "Updating %.60s", GAMES[g].name);
        alt = "Updating";
        if (tot > 0)
            snprintf(pct, sizeof pct, "%d%%", (int)(bgu_part * 100 + 0.5f));
        int left = bgu_left();
        if (bgu_nth + left > 1)
            snprintf(of, sizeof of, "%d of %d", bgu_nth, bgu_nth + left);
    } else if (st == 2) {
        snprintf(name, sizeof name, "%.60s is up to date", GAMES[g].name);
        alt = "Up to date";
    } else {
        snprintf(name, sizeof name, "Couldn't update %.60s", GAMES[g].name);
        alt = "Update failed";
    }
    float R = compact ? 9 : 10, th = 3, gap = 10, y = FOOT;
    float avail = ui_w - M - foot_x - (compact ? 6 : 14) - (2 * R + gap);
    if (avail < 0)
        return 0;                       /* (the hints fill the footer) */
    /* (the percent's place is as wide as it gets, from the start: the line stands still while the number grows) */
    float wp = st == 1 ? ui_text_width(F_SMALL, "100%") + 10 : 0, wo = of[0] ? ui_text_width(F_SMALL, of) + 12 : 0;
    const char *txt = name;
    if (ui_text_width(F_SMALL, txt) + wp + wo > avail)
        wo = 0;
    if (ui_text_width(F_SMALL, txt) + wp + wo > avail)
        txt = alt;
    if (ui_text_width(F_SMALL, txt) + wp > avail)
        txt = "";
    if (wp > avail)
        wp = 0;
    float wt = txt[0] ? ui_text_width(F_SMALL, txt) : 0;
    float x = ui_w - M - (wt + wp + wo), cx = x - gap - R, cy = y + 12;
    vb_texture(0);
    blend_alpha();
    arc(cx, cy, R - th, R, 0, 6.2832f, C(P_TEXT, 0.2f * a), C(P_TEXT, 0.2f * a), 1);
    if (st == 1) {
        float s0 = fmodf(now * 4.0f, 6.2832f);
        arc(cx, cy, R - th, R, s0, s0 + 2.4f, C(P_ACCENT, 0.1f * a), C(P_ACCENT, a), 1);
    } else if (st == 2) {
        /* whole, and the check drawn: a short stroke down, a long one up */
        float k = fminf(1, (now - t_bgu_end) / 0.35f), w2 = 2.4f;
        float x0 = cx - R * 0.40f, y0 = cy + R * 0.04f, x1 = cx - R * 0.12f, y1 = cy + R * 0.32f,
              x2 = cx + R * 0.42f, y2 = cy - R * 0.28f;
        float k1 = fminf(1, k / 0.35f), kk = fmaxf(0, (k - 0.35f) / 0.65f);
        col cm = C(P_ACCENT, a);
        arc(cx, cy, R - th, R, 0, 6.2832f, cm, cm, 1);
        stroke(x0, y0, x0 + (x1 - x0) * k1, y0 + (y1 - y0) * k1, w2, cm);
        if (kk > 0)
            stroke(x1, y1, x1 + (x2 - x1) * kk, y1 + (y2 - y1) * kk, w2, cm);
    } else {
        col cm = C(P_ACCENT, a);
        ui_rect(cx - 1.3f, cy - R * 0.50f, 2.6f, R * 0.62f, cm);
        ui_rect(cx - 1.3f, cy + R * 0.30f, 2.6f, 2.6f, cm);
    }
    if (wt > 0)
        ui_text(F_SMALL, x, y + 3, txt, C(P_TEXT, 0.85f * a), 0);
    if (wp > 0 && pct[0])
        ui_text(F_SMALL, x + wt + wp, y + 3, pct, C(P_ACCENT, a), 2);
    if (wo > 0)
        ui_text(F_SMALL, x + wt + wp + 12, y + 3, of, C(P_TEXT, 0.5f * a), 0);
    return 1;
}

static void footer(void)
{
    float x = M, y = FOOT;
    foot_x = x;
    if (err_mode) {
        hint(&x, y, "Left Right", "Choose");
        hint(&x, y, "A", "OK");
        hint(&x, y, "B", "Back to the menu");
        return;
    }
    if (su_mode == 1) {
        hint(&x, y, "Left Right", "Choose");
        hint(&x, y, "A", "OK");
        hint(&x, y, "B", "Later");
        if (su_most > 0)
            hint(&x, y, "Up Down", "Scroll");
        return;
    }
    if (su_mode == 2) {
        int st = atomic_load(&su_run);
        if (st == 1) {
            hint(&x, y, "...", "Updating: keep Pinedra Collection open until it's done");
            if (atomic_load(&su_phase) < 3)
                hint(&x, y, "B", "Cancel");
        } else if (st == 3) {
            hint(&x, y, "Left Right", "Choose");
            hint(&x, y, "A", "OK");
            hint(&x, y, "B", "Close");
        } else if (st == 5)
            hint(&x, y, "A", "Close");
        return;
    }
    if (news_open) {
        hint(&x, y, "Up Down", "Scroll");
        hint(&x, y, "A", "Close");
        return;
    }
    if (proc_open) {
        hint(&x, y, "A", "Close");
        return;
    }
    if (clk_mode) {
        clk_hints(&x, y);
        return;
    }
    if (keep_open) {
        hint(&x, y, "A", "Keep");
        hint(&x, y, "B", "Set back");
        return;
    }
    if (eng_g >= 0) {
        if (atomic_load(&eng_state) == 3)
            hint(&x, y, "A", "Close");
        else
            hint(&x, y, "...", eng_prep ? "Preparing: keep Pinedra Collection open until it's done"
                                         : "Installing: keep Pinedra Collection open until it's done");
        return;
    }
    if (mv_g >= 0) {
        int st = atomic_load(&mv.state);
        if (st == 1)
            hint(&x, y, "...", "Moving the files: keep Pinedra Collection open until it's done");
        else if (st >= 2)
            hint(&x, y, "A", "Close");
        else {
            hint(&x, y, "Up Down", "Choose");
            hint(&x, y, "A", "Move");
            hint(&x, y, "B", "Cancel");
        }
        return;
    }
    if (del_g >= 0) {
        int st = atomic_load(&del.state);
        if (st == 3)
            hint(&x, y, "...", "Deleting the files: keep Pinedra Collection open until it's done");
        else if (st >= 4)
            hint(&x, y, "A", "Close");
        else {
            hint(&x, y, "Left Right", "Choose");
            hint(&x, y, "A", "OK");
            hint(&x, y, "B", "Cancel");
        }
        return;
    }
    if (ins_mode) {
        if (atomic_load(&ins_state) == 3)
            hint(&x, y, "A", ins_after == INS_GAME ? "Play" : "Go on");
        else
            hint(&x, y, "...", "Downloading: keep Pinedra Collection open until it's done");
        return;
    }
    if (warn_g >= 0 || ini_g >= 0 || upd_g >= 0) {
        hint(&x, y, "Left Right", "Choose");
        hint(&x, y, "A", "OK");
        hint(&x, y, "B", "Back");
        return;
    }
    if (dlg >= 0) {
        int st = atomic_load(&iprog.state);
        if (pk.open) {                      /* the Language row's menu */
            hint(&x, y, "Up Down", "Choose");
            hint(&x, y, "A", "OK");
            hint(&x, y, "B", "Cancel");
            return;
        }
        if (st == 1)
            hint(&x, y, "...", dlg_demo ? "Downloading: keep Pinedra Collection open until it's done"
                                        : "Installing: keep Pinedra Collection open until it's done");
        else if (st == 2) {
            hint(&x, y, "A", "Play");
            hint(&x, y, "B", "Close");
        } else if (dlg_demo) {
            hint(&x, y, "A", st == 0 ? "Download" : "Try again");
            hint(&x, y, "B", "Cancel");
        } else if (st == 0 && dlg_ps1_launch) {
            if (!dlg_wait) {
                int can_import = ps1_media_in_plan(&plan) && !plan.ps1_multiple;
                if (can_import)
                    hint(&x, y, "Left Right", "Choose");
                hint(&x, y, "A", can_import && dlg_ps1_choice ? "Import PS1" : "Play now");
            }
            hint(&x, y, "B", "Back");
        } else if (st == 0 && plan.complete && (plan.nfiles || *plan.ps1_image)) {
            if (plan.nlang > 1)
                hint(&x, y, "Up Down", "Choose");
            hint(&x, y, "A", plan.nlang > 1 && dlg_row == 1 ? "Change" : "Install");
            hint(&x, y, "B", "Cancel");
        } else {
            if (dlg_most > 0)
                hint(&x, y, "Up Down", "Scroll");
            hint(&x, y, "A", "Check again");
            hint(&x, y, "B", "Close");
        }
        return;
    }
    if (pk.open) {
        hint(&x, y, "Up Down", "Choose");
        hint(&x, y, "A", "OK");
        hint(&x, y, "B", "Cancel");
        return;
    }
    if (page == PG_GAMES && gmode == 0) {
        if (nshown > 0) {
            hint(&x, y, "A", "Open");
            hint(&x, y, "Start", "Play");
        }
        /* the view shown now (0.29.1, after a player's "Installed Only doesn't respond": the hint named
         * what Y does next, and read as the state it was not in) */
        hint(&x, y, "Y", view_v[0] ? "Showing installed only" : "Showing all");
    } else if (page == PG_GAMES && gmode == 1) {
        hint(&x, y, "Left Right", "Choose");
        if (desc_most > 0)
            hint(&x, y, "Up Down", "Scroll");
        hint(&x, y, "A", "OK");
        hint(&x, y, "B", "Back");
    } else if (page == PG_GAMES) {
        /* a setting's row: A its menu; the rows Install and Game files: A does it */
        int set = nshown > 0 && row < nset(shown[sel]);
        if (nshown > 0 && row == row_files(shown[sel]))
            hint(&x, y, "Left Right", "Choose");
        hint(&x, y, "A", set ? "Open" : "OK");
        hint(&x, y, "Start", "Play");
        hint(&x, y, "B", "Back");
    } else if (page == PG_SETTINGS && !sfocus) {
        hint(&x, y, tate ? "Left Right" : "Up Down", "Choose");
        hint(&x, y, "A", "Open");
        if (scat == SCAT_MUSIC && np_g >= 0)
            hint(&x, y, "Start", "Stop");
        hint(&x, y, "B", "Games");
    } else if (page == PG_SETTINGS && scat == SCAT_MUSIC && mu_level == 1 && mu_btn) {
        hint(&x, y, "A", "Open");
        hint(&x, y, "Left", "Tracks");
        hint(&x, y, "Start", "Stop");
        hint(&x, y, "B", "Back");
    } else if (page == PG_SETTINGS && scat == SCAT_MUSIC) {
        int s = music_state(), cur = mu_level == 1 && mu_is_np(mu_gi, mu_ti);
        hint(&x, y, "Up Down", "Choose");
        if (nmu)
            hint(&x, y, "A", mu_level == 0 ? "Open" : cur && s == MS_PLAYING ? "Pause" : cur && s == MS_PAUSED ? "Resume" : "Play");
        if (mu_level == 1 && mu_active())
            hint(&x, y, "Right", "Visualizer");
        if (np_g >= 0)
            hint(&x, y, "Start", "Stop");
        hint(&x, y, "B", "Back");
    } else if (page == PG_SETTINGS && scat == SCAT_UPDATE) {
        hint(&x, y, "A", sfocus ? "Update now" : "Open");
        hint(&x, y, "B", "Back");
        if (sfocus && sup_most > 0)
            hint(&x, y, "Up Down", "Scroll");
    } else if (page == PG_SETTINGS && scat == SCAT_THEMES) {
        hint(&x, y, "Up Down", "Choose");
        hint(&x, y, "B", "Back");
    } else if (page == PG_SETTINGS) {
        hint(&x, y, "A", "Open");
        hint(&x, y, "B", "Back");
    } else if (page == PG_SYSTEM) {
        hint(&x, y, "A", "Save a bug report");
        hint(&x, y, "B", "Games");

    } else if (page == PG_GUIDE) {
        hint(&x, y, "Up Down", "Scroll");
        hint(&x, y, "B", "Games");
    } else {
        if (nnb)
            hint(&x, y, "A", "Changelog");
        hint(&x, y, "B", "Games");
    }
    hint(&x, y, "LB RB", "Pages");
    /* the music that plays, at the right, where the page does not show it */
    if (mu_active() && !(page == PG_SETTINGS && scat == SCAT_MUSIC)) {
        char line[200];
        snprintf(line, sizeof line, "%s: %s", GAMES[np_g].name, np[np_i].label);
        float room = ui_w - M - x - EQ_W - 10;
        if (room > 120) {
            const char *t = fit(F_SMALL, line, room);
            float rx = ui_w - M - ui_text_width(F_SMALL, t);
            ui_text(F_SMALL, rx, y + 3, t, C(P_TEXT, 0.62f), 0);
            eq_glyph(rx - EQ_W - 8, y + 5, 14, 1, music_state() == MS_PLAYING);
        }
    }
}

/* the visualizer's frame: projectM's picture, Collection's state saved around it, then what plays and
 * the keys for a few seconds */
static void vis_draw(void)
{
    if (vis_np != np_i)
        vis_np = np_i, t_vis_note = now;        /* a new track: its name again */
    {
        /* its frame rate in the log every 5 s (the launch log: the device's test runs) */
        static int frames;
        static float t0 = -1;
        if (t0 < 0 || now < t0)
            t0 = now, frames = 0;
        if (++frames, now - t0 >= 5) {
            char pre[160];
            v_preset(vis_pm, pre, sizeof pre);
            fprintf(stderr, "visualizer: %.1f fps at %d x %d, %d MHz (%s)\n", frames / (now - t0), ui_W, ui_H,
                    vis_clock(0), pre);
            t0 = now, frames = 0;
        }
    }
    glViewport(0, 0, ui_W, ui_H);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glColor4f(1, 1, 1, 1);
    static short pcm[512 * 2];
    music_pcm(pcm, 512);
    v_pcm(vis_pm, pcm, 512);
    v_render(vis_pm);
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glPopClientAttrib();
    glPopAttrib();
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    ui_begin(ui_W, ui_H);
    /* eight seconds, then a second's fade */
    float k = now - t_vis_note, a = k < 8 ? 1 : k < 9 ? 9 - k : 0;
    if (a > 0) {
        float h = compact ? 110 : 140, ty = ui_h - h;
        ui_rect4(0, ty - 40, ui_w, h + 40, C(0x000000, 0), C(0x000000, 0), C(0x000000, 0.8f * a), C(0x000000, 0.8f * a));
        char line[300], pre[160];
        if (np_g >= 0)
            snprintf(line, sizeof line, "%s: %s%s", GAMES[np_g].name, np[np_i].label,
                     music_state() == MS_PAUSED ? " (paused)" : "");
        else
            snprintf(line, sizeof line, "No music playing");
        ui_text(F_ROW, M, ty, fit(F_ROW, line, ui_w - 2 * M), C(P_TEXT, a), 0);
        v_preset(vis_pm, pre, sizeof pre);
        ui_text(F_SMALL, M, ty + ui_line_height(F_ROW) + 2, fit(F_SMALL, pre, ui_w - 2 * M), C(P_ACCENT, 0.9f * a), 0);
        if (a > 0.5f) {
            float x = M;
            int s = music_state();
            hint(&x, FOOT, "Left Right", "Presets");
            if (np_g >= 0)
                hint(&x, FOOT, "Up Down", "Tracks");
            if (s == MS_PLAYING || s == MS_PAUSED)
                hint(&x, FOOT, "A", s == MS_PLAYING ? "Pause" : "Resume");
            hint(&x, FOOT, "B", "Back");
        }
    }
    float in = (now - t_vis) / 0.35f;   /* in from black */
    if (in < 1)
        ui_rect(0, 0, ui_w, ui_h, C(0x000000, 1 - in));
    vb_flush();
}

static void draw(float t, float dt)
{
    now = t;
    ind_n = 0;
    if (area_due >= 0 && now >= area_due) {
        area_due = -1;
        apply_area();
    }
    pulse *= expf(-dt * 3);
    mu_tick();
    {
        static int faded;               /* leaving (a game starts): the music fades with the picture */
        if (t_exit >= 0 && !faded)
            faded = 1, music_fade(400);
    }
    layout();
    if (vis_on) {
        vis_draw();
        return;
    }
    glViewport(0, 0, ui_W, ui_H);
    {
        col bg = C(P_BACKGROUND, 1);    /* the theme's background behind the scene */
        glClearColor(bg.r, bg.g, bg.b, 1);
    }
    glClear(GL_COLOR_BUFFER_BIT);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    static int no_scene = -1;
    if (no_scene < 0)
        no_scene = getenv("PND_CONFIG_NOSCENE") != NULL;
    if (!no_scene) {
        /* the horizon halfway between the header (the pages' underline: header) and the pages'
         * panels */
        float lh = ui_line_height(tab_font()), hb = 62 * HEAD_Y + (tate ? TATE_TABS + 2 : 0) + 0.45f * lh + 12;
        scene_hz = (hb + TOP) / 2 / ui_h;
        if (!party)                     /* (the party draws it at the frame's end, over what is left) */
            scene_draw(t, pulse, scene_hz);
    }
    ui_begin(ui_W, ui_H);
    /* the seasons' themes while Collection runs (a midnight), and the new year in big in its first hour:
     * behind the page here, and over it after the page is drawn */
    static float t_look = -100, t_year;
    static int big_year, was_party;
    if (t - t_look > 15) {
        t_look = t;
        theme_season();
    }
    {
        int by = no_scene || theme->scene != SCENE_NEWYEAR || err_mode ? 0 : scene_big_year();
        if (by && !big_year)
            t_year = t, party = 1;      /* the year has turned, or Collection starts in its first hour */
        big_year = by;
        if (!big_year)
            party = 0;
        if (was_party && !party)
            t_year = t - 5;             /* back in the interface: the year over the page faint at once */
        was_party = party;
        if (big_year && !party)
            scene_year(big_year, ui_w / 2, ui_h * 0.54f, fminf(ui_h * 0.34f, ui_w * 0.80f / 2.86f), 0.9f);
    }

    /* the pages' underline follows the active page */
    float xs[NPAGES], ws[NPAGES];
    tabs_layout(xs, ws);
    if (sm_tab_w == 0)
        sm_tab_x = xs[page], sm_tab_w = ws[page];
    sm_tab_x = sm(sm_tab_x, xs[page], dt, 14);
    sm_tab_w = sm(sm_tab_w, ws[page], dt, 14);

    if (dlg >= 0 && atomic_load(&iprog.state) >= 2 && t_done < 0) {
        t_done = t;
        {
            /* the game folder's data folder recorded, where the install put its files */
            char key[64], v[600];
            snprintf(key, sizeof key, "data.%s", GAMES[dlg].dir);
            if (!main_game(dlg) && !paths_raw(key, v, sizeof v))   /* (gibletto's ports: found where they are) */
                paths_put(key, gdata[dlg]);
        }
        unsigned v_before = gmask[dlg];         /* the versions that were there before this install */
        games_scan();
        /* A version that this install brought becomes the one Launch starts (0.46.1), for a game with a Version
         * row: with the arcade version there and the Dreamcast version just installed, Launch started the arcade
         * version, and the player had to find the row first. The row's version stays where it is among the ones
         * just brought (a first install of both keeps the row's first) */
        {
            int s = vr2_two(dlg) >= 0 ? vr2_set(dlg) : main_game(dlg) ? main_set(dlg) : -1;
            unsigned added = gmask[dlg] & ~v_before;
            if (s >= 0 && added && atomic_load(&iprog.state) == 2 && !(added & (1u << setv[dlg][s])))
                for (int i = 0; i < SETTINGS[s].n; i++)
                    if (added & (1u << i)) {
                        setv[dlg][s] = i;
                        save_game(dlg);
                        break;
                    }
        }
        filter_sync();
        art_redo(dlg);
        char msg[128];
        if (cores_sync(msg, sizeof msg))
            say(msg);
        install_state();
        sizes_start();
        sys_scan();
        /* the files are there: the game's program now, when it is not yet; for a game on the SPEC VR2 core always,
         * so that what its program reads is made here and not at its first start, behind a black screen (0.44.1) */
        if (atomic_load(&iprog.state) == 2 && gs[dlg].data >= 0 && gs[dlg].avail &&
            (!gs[dlg].installed || vr2_game(dlg)))
            eng_start(dlg, ENG_NONE);
    }
    static int rep_seen;
    int rd = atomic_load(&rep_done);
    if (rd != rep_seen) {
        rep_seen = rd;
        say(atomic_load(&rep_state) == 2 ? "Bug report saved" : "Couldn't save a bug report");
    }
    if (party)
        ;                               /* (nothing of the interface: see the frame's end) */
    else if (header(), err_mode)
        error_screen();
    else if (dlg >= 0)
        install_dialog(dt);
    else if (page == PG_GAMES)
        games_page(dt);
    else if (page == PG_SETTINGS)
        settings_page(dt);
    else if (page == PG_SYSTEM)
        system_page();
    else if (page == PG_GUIDE)
        guide_page(dt);
    else
        about_page();
    if (!no_scene && !party) {
        scene_front(t);                 /* (Christmas: some of its snow over the page, under the dialogs) */
        ui_begin(ui_W, ui_H);
        if (big_year)                   /* the new year over the page too: bright as it comes, then faint */
            scene_year(big_year, ui_w / 2, ui_h * 0.54f, fminf(ui_h * 0.34f, ui_w * 0.80f / 2.86f), 0.20f + 0.80f * fmaxf(0, 1 - (t - t_year) / 5));
    }
    if (pk.open)
        picker(dt);
    if (warn_g >= 0)
        warn_dialog();
    if (ini_g >= 0)
        ini_dialog();
    if (upd_g >= 0)
        upd_dialog();
    if (mv_g >= 0)
        move_dialog();
    if (del_g >= 0)
        delete_dialog();
    bgu_frame();                        /* the games' new programs, in the background */
    if (eng_g >= 0 && atomic_load(&eng_state) == 2) {
        /* the engine is there: the games again, the menu, update_all's filter, then what was asked */
        int g = eng_g, next = eng_next;
        char m[128];
        games_scan();
        install_state();
        cores_sync(m, sizeof m);
        filter_sync();
        for (int h = 0; h < NGAMES; h++)
            if (!strcmp(GAMES[h].dir, GAMES[g].dir))
                art_redo(h);
        eng_g = -1;
        atomic_store(&eng_state, 0);
        /* the install window: "is ready" with Play, but where a Launch only had the game's files made (it goes on by
         * itself) and after an update (its own popup) */
        int in_dlg = dlg == g, stays = gs[g].installed && next != ENG_UPDATE && !(next == ENG_PLAY && eng_prep);
        if (in_dlg && stays)
            t_done = t, iprog.t1 = t;   /* its ring: the burst and the check now, the whole time */
        else if (in_dlg)
            dlg_close();
        if (!gs[g].installed)
            say("The engine data is incomplete: try again");
        else if (next == ENG_PLAY && eng_prep) {
            eng_played = g;
            play(g);
            eng_played = -1;
        } else if (next == ENG_UPDATE)
            upd_g = g, upd_btn = 0, t_upd = now;
        else if (!in_dlg)               /* (the install window says it itself) */
            say("Installed");
    }
    {
        /* a move ended: the games' places again, the picture and the size from there */
        static int mv_seen;
        int st = atomic_load(&mv.state);
        if (st != mv_seen) {
            mv_seen = st;
            if (st == 2) {
                games_scan();
                for (int g = 0; g < NGAMES; g++)
                    if (mv_g >= 0 && !strcmp(GAMES[g].dir, GAMES[mv_g].dir))
                        art_redo(g);
                sizes_start();
            }
        }
    }
    {
        /* a delete ended (or stopped part way): the games again, the menu, update_all's filter, the
         * pictures and the sizes; the row stays on Game files where the rows above it changed */
        static int del_seen;
        int st = atomic_load(&del.state);
        if (st != del_seen) {
            del_seen = st;
            if ((st == 4 || st == 5) && del_g >= 0) {
                char m[128];
                int g = del_g, onit = gmode == 2 && nshown > 0 && shown[sel] == g && row == row_files(g);
                games_scan();
                install_state();
                cores_sync(m, sizeof m);
                filter_sync();
                for (int h = 0; h < NGAMES; h++)
                    if (del_goes(g, h))
                        art_redo(h);    /* the others' pictures are as they were */
                sizes_start();
                if (onit && sel < nshown && shown[sel] == g)
                    row = row_files(g), sm_row = (float)row;
            }
        }
    }
    if (keep_open)
        keep_dialog();
    if (news_open)
        news_dialog(dt);
    if (proc_open)
        proc_dialog();
    clk_frame();
    ins_frame();
    su_frame(dt);
    footer();
    int upd_line = bgu_line(dt);        /* a game's new program on its way: the footer's right end */

    /* the toast (above that line while it shows) */
    float ta = now - t_toast;
    if (ta < 1.6f) {
        float a = fminf(1, fminf(ta / 0.15f, (1.6f - ta) / 0.3f));
        float w = ui_text_width(F_BODY, toast) + 44, x = ui_w - M - w;
        float y = FOOT - 12 + 10 * (1 - a) - (upd_line ? 40 : 0);
        ui_rect(x, y, w, 40, C(P_PANEL, 0.95f * a));
        ui_rect_outline(x, y, w, 40, 2, C(P_ACCENT, a));
        ui_text(F_BODY, x + w / 2, y + 20 - ui_line_height(F_BODY) * 0.6f, toast, C(P_TEXT, a), 1);
    }
    if (party) {
        /* the background alone: laid over whatever of the interface the frame has drawn (the footer, a
         * dialog), the year bright in its middle, breathing a little */
        ui_rect(0, 0, ui_w, ui_h, C(P_BACKGROUND, 1));
        scene_draw(t, pulse, scene_hz);
        ui_begin(ui_W, ui_H);
        /* (its four digits are 2.86 times their height wide: at most four fifths of the width, so that a
         * 4:3 screen, a CRT with its edges out of sight, shows them whole) */
        scene_year(big_year, ui_w / 2, ui_h * 0.52f, fminf(ui_h * 0.44f, ui_w * 0.80f / 2.86f),
                   0.90f + 0.10f * sinf(t * 1.7f));
        scene_front(t);
        ui_begin(ui_W, ui_H);
    }
    /* fades: in at the start, out when leaving */
    float black = fmaxf(0, 1 - t / 0.5f);
    if (t_exit >= 0)
        black = fmaxf(black, fminf(1, (t - t_exit) / 0.45f));
    if (black > 0)
        ui_rect(0, 0, ui_w, ui_h, C(0x000000, black));
    /* leaving waits for a package that is being unpacked (bgu_stop, BGU_LEAVE_SECS): after a second of black,
     * the reason, with the line's ring */
    if (t_exit >= 0 && bgu_busy() && bgu_g >= 0 && t - t_exit > 1.0f) {
        float a = fminf(1, (t - t_exit - 1.0f) / 0.4f), R = 13, th = 3.5f, cx = ui_w / 2, cy = ui_h / 2 - 26;
        float s0 = fmodf(t * 4.0f, 6.2832f);
        char m[128];
        snprintf(m, sizeof m, "Finishing the update of %.60s", GAMES[bgu_g].name);
        vb_texture(0);
        blend_alpha();
        arc(cx, cy, R - th, R, 0, 6.2832f, C(P_TEXT, 0.2f * a), C(P_TEXT, 0.2f * a), 1);
        arc(cx, cy, R - th, R, s0, s0 + 2.4f, C(P_ACCENT, 0.1f * a), C(P_ACCENT, a), 1);
        ui_text(compact ? F_SMALL : F_BODY, cx, cy + 30, m, C(P_TEXT, 0.85f * a), 1);
    }
    vb_flush();
}

/* ---- the program --------------------------------------------------------------------------- */

static int write_ppm(const char *path, int w, int h)
{
    unsigned char *px = malloc((size_t)w * h * 4);
    FILE *f = px ? fopen(path, "wb") : NULL;
    if (!f) {
        free(px);
        return 0;
    }
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h - 1; y >= 0; y--)
        for (int x = 0; x < w; x++)
            fwrite(px + ((size_t)y * w + x) * 4, 1, 3, f);
    fclose(f);
    free(px);
    return 1;
}

static int key_action(SDL_Keycode k, int shift)
{
    switch (k) {
    case SDLK_UP: return A_UP;
    case SDLK_DOWN: return A_DOWN;
    case SDLK_LEFT: return A_LEFT;
    case SDLK_RIGHT: return A_RIGHT;
    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: return A_OK;
    case SDLK_ESCAPE: case SDLK_BACKSPACE: return A_BACK;
    case SDLK_PAGEUP: case SDLK_q: return A_PREV;
    case SDLK_PAGEDOWN: case SDLK_e: return A_NEXT;
    case SDLK_TAB: return shift ? A_PREV : A_NEXT;
    case SDLK_p: return A_PLAY;
    case SDLK_f: return A_VIEW;
    default: return -1;
    }
}

static int pad_action(int b)
{
    switch (b) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return A_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return A_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return A_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return A_RIGHT;
    case SDL_CONTROLLER_BUTTON_A: return A_OK;
    case SDL_CONTROLLER_BUTTON_B: return A_BACK;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return A_PREV;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return A_NEXT;
    case SDL_CONTROLLER_BUTTON_START: return A_PLAY;
    case SDL_CONTROLLER_BUTTON_Y: return A_VIEW;
    default: return -1;
    }
}

static int demo_action(const char *tok)
{
    static const char *names[] = { "up", "down", "left", "right", "ok", "back", "prev", "next", "play", "view" };
    for (int i = 0; i < 10; i++)
        if (!strcmp(tok, names[i]))
            return i;
    return -1;
}

int main(int argc, char **argv)
{
    int w = 0, h = 0, sync_only = 0;
    const char *demo = NULL, *capture = NULL, *e = getenv("PND_ROOT");
    if (e)
        root = e;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--size") && i + 1 < argc)
            sscanf(argv[++i], "%dx%d", &w, &h);
        else if (!strcmp(argv[i], "--root") && i + 1 < argc)
            root = argv[++i];
        else if (!strcmp(argv[i], "--demo") && i + 1 < argc)
            demo = argv[++i];
        else if (!strcmp(argv[i], "--capture") && i + 1 < argc)
            capture = argv[++i];
        else if (!strcmp(argv[i], "--sync-menu"))
            sync_only = 1;
        else if (!strcmp(argv[i], "--error") && i + 3 < argc) {
            err_mode = 1;
            /* the core's name from the daemon: a game's without its p_ */
            const char *en = argv[++i];
            snprintf(err_name, sizeof err_name, "%s", strncmp(en, CORE_PREFIX, 2) ? en : en + 2);
            err_status = atoi(argv[++i]);
            err_load(argv[++i]);
        } else {
            fprintf(stderr, "usage: config [--size WxH] [--root DIR] [--demo KEYS --capture DIR]\n"
                            "       config --sync-menu [--root DIR]\n"
                            "       config --error NAME STATUS LOG [--size WxH]\n");
            return 2;
        }
    }
    setenv("PND_SPLASH", "0", 0);       /* Config has its own scene */
    paths_options();
    load_file("paths", PSETTINGS, NPSET, psetv);
    data_settle();                      /* the update's move of the games' files (0.9.0) */
    names_settle();                     /* the cores' names (0.10.0), the shared core (0.13.0) */
    install_dest(data_path);
    pw_available = exists("pilotwings64", "display.sh");
    for (int g = 0; g < NGAMES; g++)
    {
        uint64_t had = load_file(GAMES[g].id, SETTINGS, NSET, setv[g]);
        if (!(had & 1u << SET_FPS))
            setv[g][SET_FPS] = fps_default(g);
        if (!(had & 1u << SET_VSYNC))
            setv[g][SET_VSYNC] = vsync_default(g);
        if (setv[g][SET_HZ] > hz_top(g))    /* a file from before the game's list ended there */
            setv[g][SET_HZ] = hz_top(g);
        addon_load(g);
    }
    if (sync_only) {
        /* each game's shortcut into MiSTer's menu or out of it by its data, no window */
        games_scan();
        main_sync();                    /* the rows gibletto's files hold */
        all_options();
        osd_settle(load_file("all", ASETTINGS, NASET, asetv));
        gpu_mhz_now = atoi(ASETTINGS[ASET_GPU].val[asetv[ASET_GPU]]);  /* the games' shortcuts by it */
        char changed[128];
        cores_sync(changed, sizeof changed);
        arc_check(0);                   /* (MiSTer.ini's lines of Pinedra's, where the player said yes before) */
        filter_sync();                  /* update_all's filter: the games whose files are there */
        int n = 0;
        for (int g = 0; g < NGAMES; g++)
            n += ready(g);
        printf("%d of %d games ready to play\n", n, nshown);
        return 0;
    }
    load_file("config", CSETTINGS, NCSET, csetv);
    theme_season();
    ui_theme_set(getenv("PND_THEME") ? getenv("PND_THEME") : CSETTINGS[CSET_THEME].val[csetv[CSET_THEME]]);
    atomic_store(&gl_off, csetv[CSET_UPDCHK] == 1);    /* (option 1: Off) */
    load_file("input", ISETTINGS, 1, input_v);
    load_file("view", VSETTINGS, 1, view_v);
    all_options();
    unsigned all_held = load_file("all", ASETTINGS, NASET, asetv);
    cpu_chosen = all_held >> ASET_CPU & 1;
    turn_ini = ini_turn();
    ui_turn = turn_now();               /* (before the first ui_begin: the space and the fonts by it) */
    pos_options();
    gpu_mhz_now = atoi(ASETTINGS[ASET_GPU].val[asetv[ASET_GPU]]);  /* the games' shortcuts by it (0.39.1) */
    {
        char old[1100];                 /* 0.39.0's record of its copies: no copies since 0.39.1 */
        snprintf(old, sizeof old, "%s/settings/core_clock.txt", root);
        unlink(old);
    }
    /* a clock test that did not end (clock.c): its board froze, most likely; the last clock passed */
    int clk_froze = 0;
    {
        char sd[1100];
        snprintf(sd, sizeof sd, "%s/settings", root);
        int step, good;
        if (clock_left(sd, &step, &good)) {
            clk_keep(good);
            clk_froze = 1, clk_step = step, clk_good = good;
        }
    }
    /* the driver's visible area for Config's window (screen_size reduces it) */
    if (pnd_area_on(area_pct()))
        setenv("PND_SAFE", ASETTINGS[0].val[asetv[0]], 1);
    guide_load();
    int news_due = news_load();
    hdmi = hdmi_plugged();
    dvideo = direct_video();
    fixed_size = w > 0 && h > 0;
    if (!fixed_size)
        screen_size(&w, &h);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    win = SDL_CreateWindow("Pinedra Collection", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = win ? SDL_GL_CreateContext(win) : NULL;
    if (!ctx) {
        fprintf(stderr, "config: no window: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_GetDrawableSize(win, &w, &h);
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i))
            SDL_GameControllerOpen(i);
    ui_begin(w, h);
    if (!ui_fonts("fonts/DejaVuSans.ttf", "fonts/DejaVuSans-Bold.ttf"))
        return 1;
    scene_init();
    /* innoextract lies beside the program */
    char exe[1024];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n > 0) {
        exe[n] = 0;
        *strrchr(exe, '/') = 0;
        install_tools(exe);
    }
    games_scan();
    if (!err_mode)
        main_sync();                    /* the rows gibletto's files hold (0.24.0) */
    if (!err_mode) {
        pthread_t th;                   /* gibletto's latest releases on GitHub (0.30.0) */
        if (pthread_create(&th, NULL, gl_thread, NULL) == 0)
            pthread_detach(th);
        /* is a newer release of Pinedra out (0.53.0)? */
        su_auto = !demo;
        if (pthread_create(&th, NULL, su_check_thread, NULL) == 0)
            pthread_detach(th);
    }
    /* what else uses the processor (0.33.0): Settings, CPU Activity, Processes, and the bug report's list (bugreport.sh
     * takes the file); on the error screen too, for its bug report */
    bg_start("/tmp/pinedra_background.txt");
    area_games();
    if (!err_mode) {
        osd_settle(all_held);   /* the analog video settings (0.14.0): the first start's, the files */
        osd_apply();
    }
    art_init();                 /* (its tables before the threads) */
    if (!err_mode)
        art_kick();             /* the games' pictures, in a thread (art.c) */
    char moved[128];
    if (!err_mode && cores_sync(moved, sizeof moved))
        say(moved);
    install_state();
    sys_scan();
    if (!err_mode)
        filter_sync();
    if (!err_mode)
        sizes_start();          /* a few seconds over the card */
    tv_ask();                   /* what the TV on HDMI takes, for Frame rate */
    for (int n = 0; n < nshown; n++)
        if (ready(shown[n])) {
            sel = n;
            break;
        }
    /* the game that ran last (settings/last, "DIR SCRIPT": the daemon and launch.sh write it at every
     * game's start, from the menu's entries too) is the one selected */
    {
        char p[1100], d[64], sc[64];
        snprintf(p, sizeof p, "%s/settings/last", root);
        FILE *f = fopen(p, "r");
        if (f) {
            if (fscanf(f, "%63s %63s", d, sc) == 2)
                for (int n = 0; n < nshown; n++)
                    if (!strcmp(GAMES[shown[n]].dir, d) && !strcmp(GAMES[shown[n]].script, sc))
                        sel = n;
            fclose(f);
        }
    }

    /* what's new, by itself at the first start after an update; a demo opens it with "news" (its
     * keys are written for the pages) */
    if (news_due && !err_mode && !demo)
        news_show(1);
    /* (a game's programs of the pin before: the new ones are fetched from the first frame on, in the background:
     * bgu_frame) */
    /* then the processor clock's question (a first start with it), or what a test that did not end
     * left (clk_frame shows it once What's new is closed) */
    if (!err_mode && !demo) {
        arc_on = 1;                     /* (then MiSTer.ini's question, where it has something to ask) */
        clk_pending = clk_froze ? CLK_FROZE : !cpu_chosen ? CLK_ASK : CLK_NONE;
        gpu_pending = gpu_note_due();   /* then the GPU clock's notice (0.39.1) */
    }
    if (demo) {
        /* fixed steps: a key every 0.4 s, a frame every 1/30 s */
        char buf[2048];
        snprintf(buf, sizeof buf, "%s", demo);
        float t = 0, dt = 1 / 30.0f;
        int shot = 0;
        /* strtok_r: an install's rescan (music_here) splits lists too */
        char *save;
        for (char *tok = strtok_r(buf, ",", &save); tok; tok = strtok_r(NULL, ",", &save)) {
            int a = demo_action(tok);
            if (a >= 0) {
                now = t;
                action(a);
            } else if (!strcmp(tok, "pad") || !strcmp(tok, "keys")) {
                now = t;
                use_input(tok[0] == 'p');
            } else if (!strcmp(tok, "news")) {
                now = t;
                news_show(news_due);
            } else if (!strcmp(tok, "arcade")) {
                now = t;                /* MiSTer.ini's question (0.54.0), for pictures */
                snprintf(arc_games, sizeof arc_games, "Cave Story");
                snprintf(arc_block, sizeof arc_block, "[p_Cave Story]\nvideo_mode=6\nvscale_mode=0\n");
                arc_ngames = 1, arc_lines = 2, clk_mode = CLK_ARC, clk_btn = 0, t_clk = now;
            } else if (!strcmp(tok, "clock")) {
                now = t;                /* the processor clock's question (0.22.0), for pictures */
                clk_mode = CLK_ASK, clk_btn = 0, t_clk = now;
            } else if (!strcmp(tok, "update")) {
                now = t;                /* the notice of a release that is out (0.53.0), once the check has found it */
                for (int k = 0; k < 100 && atomic_load(&su_state) < 2; k++)
                    usleep(100 * 1000);
                if (su_known())
                    su_mode = 1, su_btn = 0, t_su = now - 1, su_scroll = su_sm = 0;
            } else if (!strncmp(tok, "updating", 8) && tok[8]) {
                /* the update's window at a step, for pictures: 1 to 3 the engine's phases, f a failure */
                now = t;
                su_mode = 2, t_su = now - 1, t_su_end = -1, su_btn = 0;
                atomic_store(&su_phase, tok[8] == 'f' ? 2 : tok[8] - '0');
                atomic_store(&su_file, tok[8] == '1' ? 402 : 14), atomic_store(&su_files, tok[8] == '1' ? 637 : 23);
                atomic_store(&su_done, tok[8] == '1' ? 71000000 : tok[8] == '2' ? 5347738 : 23),
                atomic_store(&su_total, tok[8] == '1' ? 107966479 : tok[8] == '2' ? 9123456 : 23);
                snprintf(su_err, sizeof su_err, "the download of pinedra/lib/libGL.so.1 failed (timed out): is the MiSTer online?");
                atomic_store(&su_run, tok[8] == 'f' ? 3 : 1);
            } else if (!strcmp(tok, "sleep"))
                usleep(1000 * 1000);    /* a second of real time for a thread (the music player's) */
            /* twelve frames a token; frame and fshot one, pad and keys none */
            int nk = !strcmp(tok, "frame") || !strcmp(tok, "fshot") ? 1 : !strcmp(tok, "pad") || !strcmp(tok, "keys") ? 0 : 12;
            for (int k = 0; k < nk; k++, t += dt) {
                draw(t, dt);
                SDL_GL_SwapWindow(win);
                frame_done();
                if (atomic_load(&iprog.state) == 1)
                    usleep(50 * 1000);      /* the pace while installing: 20 fps, as below */
            }
            if ((!strcmp(tok, "shot") || !strcmp(tok, "fshot")) && capture) {
                /* the driver reads the last finished frame, a desktop GL the one being drawn */
                draw(t, 0);
                char p[1024];
                snprintf(p, sizeof p, "%s/config_%02d.ppm", capture, shot++);
                write_ppm(p, ui_W, ui_H);
                SDL_GL_SwapWindow(win);
            }
        }
        if (area_due >= 0) {
            area_games();
            osd_files(1);               /* (0.27.0: the visible area in every game's settings file) */
        }
        install_abort();
        vis_quit();
        music_quit();
        SDL_GL_DeleteContext(ctx);
        SDL_Quit();
        return 0;
    }

    SDL_GL_SetSwapInterval(1);
    int interval = 1;
    Uint64 freq = SDL_GetPerformanceFrequency(), t0 = SDL_GetPerformanceCounter(), last = t0;
    int held = -1;
    float repeat_t = 0;
    for (;;) {
        Uint64 c = SDL_GetPerformanceCounter();
        float t = (float)(c - t0) / freq, dt = (float)(c - last) / freq;
        last = c;
        now = t;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            int a = -1;
            if (ev.type == SDL_QUIT)
                quit_code = 0, t_exit = t;
            else if (ev.type == SDL_KEYDOWN) {
                a = key_action(ev.key.keysym.sym, ev.key.keysym.mod & KMOD_SHIFT);
                if (a >= 0)
                    use_input(0);
            } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                use_input(1);
                a = pad_action(ev.cbutton.button);
                if (a >= A_UP && a <= A_RIGHT)
                    held = a, repeat_t = t + 0.4f;
            } else if (ev.type == SDL_CONTROLLERBUTTONUP) {
                if (pad_action(ev.cbutton.button) == held)
                    held = -1;
            } else if (ev.type == SDL_CONTROLLERAXISMOTION && ev.caxis.axis <= SDL_CONTROLLER_AXIS_LEFTY) {
                int v = ev.caxis.value, dir;
                if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX)
                    dir = v < -16000 ? A_LEFT : v > 16000 ? A_RIGHT : -1;
                else
                    dir = v < -16000 ? A_UP : v > 16000 ? A_DOWN : -1;
                if (dir >= 0)
                    use_input(1);
                if (dir >= 0 && dir != held)
                    a = dir, held = dir, repeat_t = t + 0.4f;
                else if (dir < 0 && (held == A_LEFT || held == A_RIGHT) == (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX))
                    held = -1;
            } else if (ev.type == SDL_CONTROLLERDEVICEADDED)
                SDL_GameControllerOpen(ev.cdevice.which);
            if (a >= 0)
                action(a);
        }
        if (held >= 0 && t >= repeat_t) {
            action(held);
            repeat_t = t + 0.11f;
        }
        /* while installing, 20 fps: innoextract unpacks on the ARM (3 MB/s alone) and needs the CPU
         * that the driver's threads, ahead of it in priority, would take at 60 */
        int want = atomic_load(&iprog.state) == 1 || su_busy() ? 3 : 1;     /* (and Pinedra's own update: its engine) */
        if (want != interval)
            SDL_GL_SetSwapInterval(interval = want);
        draw(t, dt);
        SDL_GL_SwapWindow(win);
        frame_done();
        if (t_exit >= 0) {
            /* a game's new program on its way ends first (bgu_stop): nothing is fetched under a game */
            bgu_stop();
            su_stop();                  /* (and the question about a release, or an update not yet in place) */
            if (t - t_exit >= 0.5f && ((!bgu_busy() && !su_busy()) || t - t_exit >= 0.5f + BGU_LEAVE_SECS))
                break;
        }
    }
    if (area_due >= 0) {
        area_games();
        osd_files(1);                   /* (0.27.0: the visible area in every game's settings file) */
    }           /* a change not applied yet: the games' sizes before one starts */
    install_abort();
    vis_quit();                 /* (the ARM's clock as it was) */
    music_quit();               /* the sound device free for the game */
    if (play_game >= 0) {
        FILE *f = fopen("/tmp/pinedra_next", "w");
        if (f && main_game(play_game)) {
            /* gibletto's ports: their shortcut in MiSTer's menu, the version the row chose, which the
             * daemon loads (pinedrad.sh: "mgl PATH"); his main starts the game */
            char mgl[1100];
            if (rate_row(play_game))
                main_rate_files(play_game);     /* the Frame rate of the version it starts, in his files */
            snprintf(mgl, sizeof mgl, "%s/%s.mgl", menu_dir(), GAMES[play_game].name);
            if (!mgl_names_f(mgl, core_of(play_game), main_path(play_game)))
                mgl_write_f(mgl, core_of(play_game), main_path(play_game));
            fprintf(f, "mgl %s\n", mgl);
            fclose(f);
        } else if (f) {
            fprintf(f, "%s %s\n", GAMES[play_game].dir, GAMES[play_game].script);
            fclose(f);
        }
    } else if (tool_next) {
        /* a core's adjust program: the daemon's next start, as a game's */
        FILE *f = fopen("/tmp/pinedra_next", "w");
        if (f) {
            fprintf(f, "%s\n", tool_next);
            fclose(f);
        }
    } else if (su_restart) {
        /* Pinedra was updated (0.53.0): the daemon loads Pinedra Collection's core again (its "mgl PATH" loads
         * the file as it is, the one it comes back to after a game), which starts the new program on the new
         * core and driver. A new daemon takes over at that load */
        FILE *f = fopen("/tmp/pinedra_next", "w");
        if (f) {
            fprintf(f, "mgl %s/config/Pinedra Collection.rbf\n", root);
            fclose(f);
        }
    }
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
