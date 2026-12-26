/* padnames.h - a title's own names for the pad's buttons, and what comes with them.
 *
 * MiSTer's main program names the buttons in its "Define buttons" dialog after the core: A, B, X, Y and so on
 * for every game on Pinedra's cores. A menu entry of the arcade kind (.mra) may carry its own names, and main
 * takes them in place of the core's. A title says its names in buttons.txt in its folder (pad_parse), Pinedra
 * Collection writes the entry (pad_mra), and main looks for the entry's core in a folder "cores" beside the
 * first menu folder of the entry's path (pad_cores_dir), where Collection keeps a copy of the core.
 *
 * An entry of that kind makes main read MiSTer.ini's section [arcade] for the title as well. The lines that
 * give the title the settings it has without that section are worked out here (ini_block) and put at the end
 * of the file (ini_block_put), with the player's yes. tests/padtest.c tries all of it. */
#ifndef PADNAMES_H
#define PADNAMES_H

#include <stddef.h>

#define PAD_N 12                        /* the buttons past the four directions, in the core's order */
#define PAD_NAME 21                     /* a name: 20 characters */

typedef struct {
    char names[PAD_N][PAD_NAME];        /* each button's name in the game; "-" for one the game does not use */
    int given;                          /* the buttons the file names */
} pad_names;

/* a button's standard name: A B X Y L R Select Start L2 R2 L3 R3 */
const char *pad_std(int i);
/* a title's buttons.txt: 0, or -1 with what is wrong in ERR. A line is a button's standard name and the
 * game's name for it, or "-" for a button the game does not use; a button without a line keeps its standard
 * name; '#' starts a comment line */
int pad_parse(const char *text, pad_names *p, char *err, size_t n);
/* the entry's text: the core file's name as main looks it up (RBF, without folder and .rbf), the set name
 * and the buttons. Each named button lands on the pad's button of its standard name, as without the file.
 * The text's length, or -1 when OUT is too small */
int pad_mra(char *out, size_t n, const char *rbf, const char *setname, const pad_names *p);
/* where main looks for the core of the entry at PATH: OUT (CARD: the card's top folder, /media/fat) */
void pad_cores_dir(const char *path, const char *card, char *out, size_t n);

/* a title for MiSTer.ini: its set name and its core's own name, the two a section's name is held against */
typedef struct {
    const char *set, *own;
} ini_title;

#define INI_MARK_START "; Pinedra Collection, arcade settings: start (these lines are written by Pinedra Collection)"
#define INI_MARK_END "; Pinedra Collection, arcade settings: end"

/* the lines that keep [arcade]'s settings from the titles, with their marks, in the file's line ends: BLOCK.
 * The number of settings lines in it, 0 when the file needs none (BLOCK is empty then), -1 when BLOCK is too
 * small. Pinedra's block already in TEXT does not count */
int ini_block(const char *text, const ini_title *t, int nt, char *block, size_t n);
/* 1 when TEXT has Pinedra's block */
int ini_block_there(const char *text);
/* 1 when TEXT ends with exactly BLOCK (for "": when it has no block) */
int ini_block_is(const char *text, const char *block);
/* TEXT without Pinedra's block and with BLOCK ("" for none) at its end; from malloc, NULL without memory */
char *ini_block_put(const char *text, const char *block);

#endif
