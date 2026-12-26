/* padtest.c - a title's own button names (padnames.c): the file a title brings, the menu entry made from
 * it, the folder main takes the entry's core from, and MiSTer.ini's lines that keep [arcade] from such a
 * title, on files laid out as players' are. Run by tests/run.sh. */
#include "../padnames.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;

#define CHECK(c, ...) \
    do { \
        if (!(c)) { \
            printf("FAIL %s:%d: ", __FILE__, __LINE__); \
            printf(__VA_ARGS__); \
            printf("\n"); \
            fails++; \
        } \
    } while (0)

static void eq(const char *what, const char *got, const char *want)
{
    if (strcmp(got, want)) {
        printf("FAIL %s:\n--- got\n%s\n--- wanted\n%s\n", what, got, want);
        fails++;
    }
}

static void buttons(void)
{
    pad_names p;
    char err[200] = "", out[1024];
    /* a flight game's file: two unused buttons, a comment, the rest by their standard names */
    CHECK(pad_parse("# the pad\nA  N64 A\nb\tN64 B\r\nL   Z trigger\nR R button\nstart Start (pause)\nSelect -\nX -\n",
                    &p, err, sizeof err) == 0, "a good file refused: %s", err);
    CHECK(p.given == 7, "given %d", p.given);
    eq("a named button", p.names[4], "Z trigger");
    eq("an unused button", p.names[2], "-");
    eq("a button without a line", p.names[3], "Y");
    eq("the last button", p.names[11], "R3");
    CHECK(pad_mra(out, sizeof out, "Pinedra Collection 125 MHz", "p_Cave Story", &p) > 0, "no entry");
    eq("the entry", out,
       "<misterromdescription>\n  <setname>p_Cave Story</setname>\n  <rbf>Pinedra Collection 125 MHz</rbf>\n"
       "  <buttons names=\"N64 A,N64 B,-,Y,Z trigger,R button,-,Start (pause),L2,R2,L3,R3\""
       " default=\"A,B,Y,L,R,Start,L2,R2,L3,R3\"/>\n</misterromdescription>\n");
    CHECK(pad_mra(out, 40, "x", "y", &p) == -1, "a short buffer taken");
    /* what a file may not have */
    CHECK(pad_parse("A Jump\nZ Fire\n", &p, err, sizeof err) == -1 && strstr(err, "line 2"), "an unknown button: %s", err);
    CHECK(pad_parse("A Jump\na Fire\n", &p, err, sizeof err) == -1, "a button twice");
    CHECK(pad_parse("A Jump, fire\n", &p, err, sizeof err) == -1, "a comma in a name");
    CHECK(pad_parse("A \"Jump\"\n", &p, err, sizeof err) == -1, "a quote in a name");
    CHECK(pad_parse("A\n", &p, err, sizeof err) == -1, "a button without a name");
    CHECK(pad_parse("A A name of twenty-one!\n", &p, err, sizeof err) == -1, "a name too long");
    CHECK(pad_parse("A A name of twenty !!\n", &p, err, sizeof err) == 0, "a name of twenty characters: %s", err);
    CHECK(pad_parse("# nothing\n\n", &p, err, sizeof err) == -1, "a file without a button");
    /* the cores' folder, as main finds it */
    pad_cores_dir("/media/fat/_Pinedra Collection/Cave Story.mra", "/media/fat", out, sizeof out);
    eq("the menu folder at the top", out, "/media/fat/_Pinedra Collection/cores");
    pad_cores_dir("/media/fat/_Other/_Pinedra Collection/Cave Story.mra", "/media/fat", out, sizeof out);
    eq("the menu folder inside another", out, "/media/fat/_Other/cores");
    pad_cores_dir("/media/usb0/menu/Cave Story.mra", "/media/fat", out, sizeof out);
    eq("no menu folder in the path", out, "/media/fat/cores");
}

/* a card's file with a section of the player's own for Pinedra, lines ending CR LF, [arcade] last */
static const char CARD[] =
    "[MiSTer]\r\n"
    "video_mode=6              ; 640 x 480\r\n"
    "vscale_mode=0\r\n"
    "vsync_adjust=1\r\n"
    "\r\n"
    "[menu]\r\n"
    "vga_scaler=1\r\n"
    "\r\n"
    "[Pinedra GPU]\r\n"
    "+Pinedra*\r\n"
    "+p_*\r\n"
    "video_mode=1920,1080,60,cvt\r\n"
    "vsync_adjust=1\r\n"
    "\r\n"
    "[arcade]\r\n"
    "video_mode=8\r\n"
    "vscale_mode = 1\r\n"
    "video_brightness=60\r\n"
    "vsync_adjust=1\r\n"
    "no_merge_vidpid=0x12345678\r\n"
    "some_new_setting=3\r\n";

static void ini(void)
{
    static const ini_title pw = { "p_Cave Story", "Pinedra Collection" }, cvs = { "p_Quake II", "Pinedra Collection" };
    static const ini_title vf = { "p_Crazy Taxi", "Pinedra SPEC VR2" };
    char b[4096], b2[4096];
    /* the value a title has without [arcade]: the player's own section's, [MiSTer]'s, or main's own. A setting
     * [arcade] leaves as it is gets no line, nor does a list or a setting this version does not know */
    CHECK(ini_block(CARD, &pw, 1, b, sizeof b) == 3, "lines for one title");
    eq("one title's block", b,
       INI_MARK_START "\r\n[p_Cave Story]\r\nvideo_mode=1920,1080,60,cvt\r\nvscale_mode=0\r\nvideo_brightness=50\r\n"
       INI_MARK_END "\r\n");
    /* two titles with the same lines share a section */
    ini_title two[2] = { pw, cvs };
    CHECK(ini_block(CARD, two, 2, b, sizeof b) == 3, "lines for two titles");
    eq("two titles' block", b,
       INI_MARK_START "\r\n[p_Cave Story]\r\n+p_Quake II\r\nvideo_mode=1920,1080,60,cvt\r\nvscale_mode=0\r\n"
       "video_brightness=50\r\n" INI_MARK_END "\r\n");
    /* no [arcade], no title: nothing to write */
    CHECK(ini_block("[MiSTer]\nvideo_mode=8\n", &pw, 1, b, sizeof b) == 0 && !b[0], "a block without [arcade]");
    CHECK(ini_block(CARD, &pw, 0, b, sizeof b) == 0 && !b[0], "a block without a title");
    CHECK(ini_block(CARD, &pw, 1, b, 40) == -1 && !b[0], "a short buffer taken");
    /* a title's own section after [arcade] already wins: its settings need no line. Another title's differ,
     * so each has its section. A text without a value before [arcade] is emptied */
    static const char own_after[] =
        "[MiSTer]\nvscale_mode=2\n[arcade]\nvideo_mode=8\nvscale_mode=1\nvfilter_default=scan.txt\n"
        "[p_Cave Story]\nvideo_mode=5\nvscale_mode=3\n";
    CHECK(ini_block(own_after, two, 2, b, sizeof b) == 4, "lines with a section after [arcade]");
    eq("a section after [arcade]", b,
       INI_MARK_START "\n[p_Cave Story]\nvfilter_default=\n[p_Quake II]\nvideo_mode=\nvscale_mode=2\n"
       "vfilter_default=\n" INI_MARK_END "\n");
    /* a "+arcade" line gives a section to the arcade entries, and a core's own name is held against sections too */
    static const char incl[] = "[CRT]\n+arcade\n+Pinedra SPEC*\nvga_scaler=1\n[other]\n+arcade\nforced_scandoubler=1\n";
    ini_title three[3] = { pw, cvs, vf };
    CHECK(ini_block(incl, three, 3, b, sizeof b) == 3, "lines with +arcade");
    eq("+arcade", b,
       INI_MARK_START "\n[p_Cave Story]\n+p_Quake II\nvga_scaler=0\nforced_scandoubler=0\n"
       "[p_Crazy Taxi]\nforced_scandoubler=0\n" INI_MARK_END "\n");
    /* a name with a character main drops is cut before it */
    static const ini_title odd = { "p_Bobby's Game", "Pinedra Collection" }, tiny = { "p_R'n", "Pinedra Collection" };
    CHECK(ini_block("[arcade]\nvscale_mode=1\n", &odd, 1, b, sizeof b) == 1, "a name with an apostrophe");
    eq("a name with an apostrophe", b, INI_MARK_START "\n[p_Bobby*]\nvscale_mode=0\n" INI_MARK_END "\n");
    CHECK(ini_block("[arcade]\nvscale_mode=1\n", &tiny, 1, b, sizeof b) == 0 && !b[0], "a name too short to cut");
    /* into the file and out of it again: the file is the same before and after, its line ends kept */
    ini_block(CARD, two, 2, b, sizeof b);
    char *with = ini_block_put(CARD, b);
    CHECK(with && ini_block_there(with) && ini_block_is(with, b), "the block is not at the file's end");
    CHECK(!strncmp(with, CARD, strlen(CARD)) && !strcmp(with + strlen(CARD), strcat(strcpy(b2, "\r\n"), b)),
          "the file before the block changed");
    /* the block in the file does not count when it is worked out again, and putting it twice changes nothing */
    CHECK(ini_block(with, two, 2, b2, sizeof b2) == 3 && !strcmp(b, b2), "the block changed by its own lines");
    char *again = ini_block_put(with, b);
    eq("the block put twice", again, with);
    char *without = ini_block_put(with, "");
    eq("the block taken out", without, CARD);
    CHECK(!ini_block_there(without) && ini_block_is(without, "") && !ini_block_is(with, ""), "block_is without a block");
    /* lines a player or a program added after the block: it is no longer the last word, and moves to the end */
    char later[8192];
    snprintf(later, sizeof later, "%s\r\n[arcade]\r\nvideo_mode=9\r\n", with);
    CHECK(ini_block_there(later) && !ini_block_is(later, b), "a block with lines after it taken as current");
    char *moved = ini_block_put(later, b);
    CHECK(ini_block_is(moved, b), "the block did not move to the end");
    char *plain = ini_block_put(moved, "");
    snprintf(later, sizeof later, "%s\r\n[arcade]\r\nvideo_mode=9\r\n", CARD);
    eq("the lines added after the block stay", plain, later);
    /* a file without a line end at its end, and an empty one */
    char *e1 = ini_block_put("[MiSTer]\nvideo_mode=6", "X\n");
    eq("no line end at the end", e1, "[MiSTer]\nvideo_mode=6\n\nX\n");
    char *e2 = ini_block_put("", "X\n");
    eq("an empty file", e2, "X\n");
    free(with), free(again), free(without), free(moved), free(plain), free(e1), free(e2);
}

int main(void)
{
    buttons();
    ini();
    if (fails)
        printf("%d checks failed\n", fails);
    return fails != 0;
}
