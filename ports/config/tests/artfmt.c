/* artfmt.c - art.c's containers and pictures on files made here: for each kind a game's tree as its
 * recipe reads it (a PAK with an LMP and the palette, a WAD with a Doom patch or a full screen, a
 * GRP with ART tiles, a ZIP with stored and deflated entries, a BIG, PCX, TGA, a name in other letters than
 * the recipe's), the picture made, and its colours checked where the recipe puts them. Built and run
 * on the PC (STB: a folder with stb_image.h and stb_image_write.h at build.sh's pin):
 *
 *     cc -O1 -I STB -o /tmp/artfmt ports/config/tests/artfmt.c ports/config/gdrom.c -lm && /tmp/artfmt /tmp/artfmt.d
 */
#include "../art.c"

static int bad;
static char base[512];

static void mkdirs(const char *rel)
{
    char p[1024];
    snprintf(p, sizeof p, "%s/%s", base, rel);
    for (char *s = p + strlen(base) + 1; *s; s++)
        if (*s == '/') {
            *s = 0;
            mkdir(p, 0755);
            *s = '/';
        }
    mkdir(p, 0755);
}

static void put_file(const char *rel, const void *d, size_t n)
{
    char p[1024];
    snprintf(p, sizeof p, "%s/%s", base, rel);
    FILE *f = fopen(p, "wb");
    if (!f || fwrite(d, 1, n, f) != n) {
        printf("FAIL: cannot write %s\n", p);
        exit(1);
    }
    fclose(f);
}

typedef struct { uint8_t b[1 << 20]; size_t n; } buf;
static void w8(buf *b, unsigned v) { b->b[b->n++] = (uint8_t)v; }
static void w16(buf *b, unsigned v) { w8(b, v & 255), w8(b, v >> 8 & 255); }
static void w32(buf *b, unsigned v) { w16(b, v & 0xFFFF), w16(b, v >> 16); }
static void wbytes(buf *b, const void *d, size_t n) { memcpy(b->b + b->n, d, n), b->n += n; }
static void wname(buf *b, const char *s, size_t n)
{
    char z[64] = { 0 };
    snprintf(z, sizeof z, "%s", s);
    wbytes(b, z, n);
}

/* a palette: index i is (i, 255 - i, 7) but 255 is magenta (6-bit for Build when b6) */
static void palette(uint8_t *p, int b6)
{
    for (int i = 0; i < 256; i++)
        p[3 * i] = (uint8_t)i, p[3 * i + 1] = (uint8_t)(255 - i), p[3 * i + 2] = 7;
    p[765] = 255, p[766] = 0, p[767] = 255;
    if (b6)
        for (int i = 0; i < 768; i++)
            p[i] >>= 2;
}

/* the made picture's pixel at (fx, fy) of its size, against r, g, b within tol */
static void check(const char *what, const uint8_t *px, float fx, float fy, int r, int g, int b, int tol)
{
    const uint8_t *p = px + 4 * ((size_t)(int)(fy * ART_H) * ART_W + (int)(fx * ART_W));
    if (abs(p[0] - r) > tol || abs(p[1] - g) > tol || abs(p[2] - b) > tol) {
        printf("FAIL: %s at %.2f,%.2f: %d %d %d, not %d %d %d\n", what, fx, fy, p[0], p[1], p[2], r, g, b);
        bad++;
    }
}

static uint8_t px[ART_W * ART_H * 4];

static int make(const char *dir, const char *id)
{
    char d[1024];
    snprintf(d, sizeof d, "%s/%s", base, dir);
    int ok = art_make(d, id, px);
    if (!ok) {
        printf("FAIL: %s: no picture\n", id);
        bad++;
    }
    return ok;
}

/* a PAK of the entries given */
static void pak(const char *rel, int n, const char **names, const buf **data)
{
    static buf b;
    b.n = 0;
    wbytes(&b, "PACK", 4);
    size_t at = b.n;
    w32(&b, 0), w32(&b, 0);
    unsigned off[8];
    for (int i = 0; i < n; i++)
        off[i] = (unsigned)b.n, wbytes(&b, data[i]->b, data[i]->n);
    unsigned dir = (unsigned)b.n;
    for (int i = 0; i < n; i++)
        wname(&b, names[i], 56), w32(&b, off[i]), w32(&b, (unsigned)data[i]->n);
    b.b[at] = dir & 255, b.b[at + 1] = dir >> 8 & 255, b.b[at + 2] = dir >> 16 & 255, b.b[at + 3] = dir >> 24;
    unsigned len = (unsigned)n * 64;
    b.b[at + 4] = len & 255, b.b[at + 5] = len >> 8 & 255;
    put_file(rel, b.b, b.n);
}

static void wad(const char *rel, int n, const char **names, const buf **data)
{
    static buf b;
    b.n = 0;
    wbytes(&b, "IWAD", 4);
    w32(&b, (unsigned)n);
    size_t at = b.n;
    w32(&b, 0);
    unsigned off[8];
    for (int i = 0; i < n; i++)
        off[i] = (unsigned)b.n, wbytes(&b, data[i]->b, data[i]->n);
    unsigned dir = (unsigned)b.n;
    for (int i = 0; i < n; i++)
        w32(&b, off[i]), w32(&b, (unsigned)data[i]->n), wname(&b, names[i], 8);
    b.b[at] = dir & 255, b.b[at + 1] = dir >> 8 & 255, b.b[at + 2] = dir >> 16 & 255;
    put_file(rel, b.b, b.n);
}

/* a ZIP: deflated where deflate, else stored */
static void zip(const char *rel, int n, const char **names, const buf **data, int deflate)
{
    static buf b, cd;
    b.n = cd.n = 0;
    for (int i = 0; i < n; i++) {
        int clen = (int)data[i]->n;
        unsigned char *c = NULL;
        const uint8_t *src = data[i]->b;
        if (deflate) {
            c = stbi_zlib_compress((unsigned char *)data[i]->b, (int)data[i]->n, &clen, 8);
            src = c + 2, clen -= 6;     /* zlib's header and Adler-32 off: raw deflate */
        }
        unsigned lho = (unsigned)b.n, nl = (unsigned)strlen(names[i]);
        wbytes(&b, "PK\3\4", 4), w16(&b, 20), w16(&b, 0), w16(&b, deflate ? 8 : 0), w32(&b, 0), w32(&b, 0);
        w32(&b, (unsigned)clen), w32(&b, (unsigned)data[i]->n), w16(&b, nl), w16(&b, 0), wbytes(&b, names[i], nl);
        wbytes(&b, src, (size_t)clen);
        wbytes(&cd, "PK\1\2", 4), w16(&cd, 20), w16(&cd, 20), w16(&cd, 0), w16(&cd, deflate ? 8 : 0), w32(&cd, 0);
        w32(&cd, 0), w32(&cd, (unsigned)clen), w32(&cd, (unsigned)data[i]->n), w16(&cd, nl), w16(&cd, 0), w16(&cd, 0);
        w16(&cd, 0), w16(&cd, 0), w32(&cd, 0), w32(&cd, lho), wbytes(&cd, names[i], nl);
        free(c);
    }
    unsigned cdo = (unsigned)b.n;
    wbytes(&b, cd.b, cd.n);
    wbytes(&b, "PK\5\6", 4), w16(&b, 0), w16(&b, 0), w16(&b, (unsigned)n), w16(&b, (unsigned)n), w32(&b, (unsigned)cd.n);
    w32(&b, cdo), w16(&b, 0);
    put_file(rel, b.b, b.n);
}

/* an 8-bit PCX, w x h: the left half index 40, the right half 200 (runs of 63 and single bytes) */
static void pcx(buf *b, int w, int h)
{
    b->n = 0;
    uint8_t hd[128] = { 10, 5, 1, 8 };
    hd[8] = (uint8_t)((w - 1) & 255), hd[9] = (uint8_t)((w - 1) >> 8), hd[10] = (uint8_t)((h - 1) & 255);
    hd[11] = (uint8_t)((h - 1) >> 8), hd[65] = 1, hd[66] = (uint8_t)(w & 255), hd[67] = (uint8_t)(w >> 8);
    wbytes(b, hd, 128);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w;) {
            int c = x < w / 2 ? 40 : 200, run = 1;
            while (x + run < w && run < 63 && ((x + run < w / 2) == (x < w / 2)))
                run++;
            if (run > 1 || (c & 0xC0) == 0xC0)
                w8(b, 0xC0 | (unsigned)run);
            w8(b, (unsigned)c);
            x += run;
        }
    uint8_t pal[768];
    palette(pal, 0);
    w8(b, 12), wbytes(b, pal, 768);
}

int main(int argc, char **argv)
{
    snprintf(base, sizeof base, "%s", argc > 1 ? argv[1] : "/tmp/artfmt.d");
    mkdir(base, 0755);
    static buf a, p, c;
    uint8_t pal[768];
    palette(pal, 0);

    /* Quake: an LMP (left 40, right 200) and the palette in id1/pak0.pak, named in capitals */
    a.n = 0, w32(&a, 64), w32(&a, 40);
    for (int i = 0; i < 64 * 40; i++)
        w8(&a, i % 64 < 32 ? 40 : 200);
    p.n = 0, wbytes(&p, pal, 768);
    mkdirs("quake/id1");
    {
        const char *nm[] = { "gfx/palette.lmp", "gfx/conback.lmp" };
        const buf *d[] = { &p, &a };
        pak("quake/id1/PAK0.PAK", 2, nm, d);
    }
    if (make("quake", "quake"))
        check("quake left", px, 0.2f, 0.5f, 40, 215, 7, 2), check("quake right", px, 0.8f, 0.5f, 200, 55, 7, 2),
            check("quake's first pixel", px, 0, 0, 40, 215, 7, 0);

    /* Doom: a patch of two columns' kinds in three posts, the third's top counted from the second's
     * (a tall patch's rule: a top not below the last one's is relative to it) */
    a.n = 0;
    {
        int w = 32, h = 20;
        w16(&a, (unsigned)w), w16(&a, (unsigned)h), w16(&a, 0), w16(&a, 0);
        size_t ofs = a.n;
        for (int x = 0; x < w; x++)
            w32(&a, 0);
        for (int x = 0; x < w; x++) {
            unsigned o = (unsigned)a.n;
            a.b[ofs + 4 * x] = o & 255, a.b[ofs + 4 * x + 1] = o >> 8 & 255, a.b[ofs + 4 * x + 2] = o >> 16 & 255;
            /* rows 0..9; 10..14 (10 > 0: absolute); 15..19 (5 <= 10: 10 + 5) */
            w8(&a, 0), w8(&a, 10), w8(&a, 0);
            for (int y = 0; y < 10; y++)
                w8(&a, x < 16 ? 90 : 150);
            w8(&a, 0);
            w8(&a, 10), w8(&a, 5), w8(&a, 0);
            for (int y = 0; y < 5; y++)
                w8(&a, 60);
            w8(&a, 0);
            w8(&a, 5), w8(&a, 5), w8(&a, 0);
            for (int y = 0; y < 5; y++)
                w8(&a, 120);
            w8(&a, 0);
            w8(&a, 0xFF);
        }
    }
    mkdirs("doom/shareware");
    {
        const char *nm[] = { "PLAYPAL", "TITLEPIC" };
        const buf *d[] = { &p, &a };
        wad("doom/shareware/doom1.wad", 2, nm, d);
    }
    if (make("doom", "doom"))
        check("doom top left", px, 0.2f, 0.2f, 90, 165, 7, 2), check("doom top right", px, 0.8f, 0.2f, 150, 105, 7, 2),
            check("doom middle", px, 0.5f, 0.62f, 60, 195, 7, 2), check("doom bottom", px, 0.5f, 0.9f, 120, 135, 7, 2);

    /* Hexen's full screen with Deathkings' palette from hexen.wad */
    a.n = 0;
    for (int i = 0; i < 64000; i++)
        w8(&a, (i / 320) < 100 ? 30 : 220);
    mkdirs("hexen/deathkings");
    {
        const char *nm[] = { "PLAYPAL", "TITLE" };
        const buf *d[] = { &p, &a };
        wad("hexen/hexen.wad", 2, nm, d);
        const char *nm2[] = { "TITLE" };
        const buf *d2[] = { &a };
        wad("hexen/deathkings/hexdd.wad", 1, nm2, d2);
    }
    if (make("hexen", "deathkings"))
        check("deathkings top", px, 0.5f, 0.25f, 30, 225, 7, 2), check("deathkings bottom", px, 0.5f, 0.75f, 220, 35, 7, 2);

    /* Duke: index 1 is purple in the game and gold in TITLEPAL. Two remaps precede the
     * palettes here. A short or missing LOOKUP.DAT falls back to this GRP's PALETTE.DAT. */
    {
        uint8_t game[768] = { 0 }, lookup[1 + 2 * 257 + 3 * 768] = { 2 };
        uint8_t *title = lookup + 1 + 2 * 257 + 2 * 768;
        game[3] = 32, game[5] = 63;
        title[3] = 63, title[4] = 40;
        /* TILES009.ART: a background (2493) and both words of the logo (2497, 2498). */
        a.n = 0;
        w32(&a, 1), w32(&a, 6), w32(&a, 2493), w32(&a, 2498);
        for (int i = 0; i < 2; i++)
            w16(&a, 16), w16(&a, 0), w16(&a, 0), w16(&a, 0), w16(&a, 16), w16(&a, 16);
        for (int i = 0; i < 6; i++)
            w32(&a, 0);
        for (int i = 0; i < 3 * 16 * 16; i++)
            w8(&a, i < 16 * 16 ? 0 : 1);
        const char *dirs[] = { "duke", "duke_short", "duke_base" };
        for (int i = 0; i < 3; i++) {
            size_t len = sizeof lookup - (i == 1);
            c.n = 0;
            wbytes(&c, "KenSilverman", 12), w32(&c, i == 2 ? 2 : 3);
            wname(&c, "TILES009.ART", 12), w32(&c, (unsigned)a.n);
            wname(&c, "PALETTE.DAT", 12), w32(&c, sizeof game);
            if (i != 2)
                wname(&c, "LOOKUP.DAT", 12), w32(&c, (unsigned)len);
            wbytes(&c, a.b, a.n), wbytes(&c, game, sizeof game);
            if (i != 2)
                wbytes(&c, lookup, len);
            char rel[128];
            mkdirs(dirs[i]);
            snprintf(rel, sizeof rel, "%s/DUKE3D.GRP", dirs[i]);
            put_file(rel, c.b, c.n);
            if (make(dirs[i], "duke3d")) {
                check(dirs[i], px, 0.5f, 0.52f, i ? 130 : 255, i ? 0 : 162, i ? 255 : 0, 2);
                check(dirs[i], px, 0.5f, 0.645f, i ? 130 : 255, i ? 0 : 162, i ? 255 : 0, 2);
            }
        }
    }

    /* Quake II: a PCX in the demo's pak (the full game's not there) */
    pcx(&c, 80, 60);
    mkdirs("q2/q2demo");
    {
        const char *nm[] = { "pics/conback.pcx" };
        const buf *d[] = { &c };
        pak("q2/q2demo/pak0.pak", 1, nm, d);
    }
    if (make("q2", "q2"))
        check("q2 left", px, 0.2f, 0.5f, 40, 215, 7, 2), check("q2 right", px, 0.8f, 0.5f, 200, 55, 7, 2);

    /* Tomb Raider: the PCX as a file of its own, named in small letters on the card */
    mkdirs("openlara/data");
    put_file("openlara/data/titleh.pcx", c.b, c.n);
    if (make("openlara", "openlara"))
        check("openlara left", px, 0.2f, 0.5f, 40, 215, 7, 2);

#ifdef PND_OVERLAY
#include "../overlay/tests/artfmt_overlay.inc"
#endif

    /* a TGA (stb) stored in a ZIP: Team Arena's menu picture */
    {
        static buf t;
        t.n = 0;
        uint8_t hd[18] = { 0, 0, 2 };
        hd[12] = 16, hd[14] = 12, hd[16] = 24, hd[17] = 0x20;     /* 16 x 12, 24 bits, rows from the top */
        wbytes(&t, hd, 18);
        for (int i = 0; i < 16 * 12; i++)
            w8(&t, 33), w8(&t, 66), w8(&t, 99);                 /* BGR */
        const char *nm[] = { "ui/assets/backscreen.tga" };
        const buf *d[] = { &t };
        mkdirs("q3/missionpack");
        zip("q3/missionpack/pak0.pk3", 1, nm, d, 0);
    }
    if (make("q3", "teamarena"))
        check("teamarena", px, 0.5f, 0.5f, 99, 66, 33, 2);

    /* a TGA stored in a BIG (Relic's, Homeworld's): its names XORed, one entry before it packed (not read)
     * with a name as long, the file's name in capitals */
    {
        static buf t, b;
        t.n = b.n = 0;
        uint8_t hd[18] = { 0, 0, 2 };
        hd[12] = 16, hd[14] = 12, hd[16] = 24, hd[17] = 0x20;
        wbytes(&t, hd, 18);
        for (int i = 0; i < 16 * 12; i++)
            w8(&t, 20), w8(&t, 140), w8(&t, 230);               /* BGR */
        const char *nm[] = { "screenshots\\r2mothership.jpg", "screenshots\\R1Mothership.jpg" };
        unsigned at = 15 + 2 * 32;
        wbytes(&b, "RBF1.23", 7), w32(&b, 2), w32(&b, 0);
        for (int e = 0; e < 2; e++) {
            unsigned ln = (unsigned)strlen(nm[e]);
            w32(&b, 0), w32(&b, 0), w16(&b, ln), w16(&b, 0), w32(&b, (unsigned)t.n), w32(&b, e ? (unsigned)t.n : 999);
            w32(&b, at), w32(&b, 0), w32(&b, e ? 0 : 1);
            at += ln + 1 + (unsigned)t.n;
        }
        for (int e = 0; e < 2; e++) {
            unsigned m = 213;
            for (const char *c = nm[e]; *c; c++)
                w8(&b, (uint8_t)*c ^ m), m = (uint8_t)*c;
            w8(&b, 0);
            if (e)
                wbytes(&b, t.b, t.n);
            else
                for (size_t i = 0; i < t.n; i++)
                    w8(&b, 0x55);                               /* the packed one: not a picture */
        }
        mkdirs("homeworld");
        put_file("homeworld/HOMEWORLD.BIG", b.b, b.n);
    }
    if (make("homeworld", "homeworld"))
        check("homeworld", px, 0.5f, 0.5f, 230, 140, 20, 2), check("homeworld's corner", px, 0.02f, 0.02f, 230, 140, 20, 2);

    /* the Homeworld Remastered Collection's BIG: 36 bytes an entry (the time 8 bytes, the packed mark after it),
     * no screenshot in it: the second recipe's loading screens, the last mission's packed (not read), the one
     * before stored, its folder's name with a capital; the file's name in lower case */
    {
        static buf t, b;
        t.n = b.n = 0;
        uint8_t hd[18] = { 0, 0, 2 };
        hd[12] = 16, hd[14] = 12, hd[16] = 24, hd[17] = 0x20;
        wbytes(&t, hd, 18);
        for (int i = 0; i < 16 * 12; i++)
            w8(&t, 200), w8(&t, 60), w8(&t, 30);                /* BGR */
        const char *nm[] = { "singleplayer\\mission16\\loading.jpg", "singleplayer\\Mission15\\loading.jpg" };
        unsigned at = 15 + 2 * 36;
        wbytes(&b, "RBF1.23", 7), w32(&b, 2), w32(&b, 1);
        for (int e = 0; e < 2; e++) {
            unsigned ln = (unsigned)strlen(nm[e]);
            w32(&b, 0), w32(&b, 0), w16(&b, ln), w16(&b, 0), w32(&b, (unsigned)t.n), w32(&b, e ? (unsigned)t.n : 999);
            w32(&b, at), w32(&b, 0x571e9419), w32(&b, 0), w32(&b, e ? 0 : 1);
            at += ln + 1 + (unsigned)t.n;
        }
        for (int e = 0; e < 2; e++) {
            unsigned m = 213;
            for (const char *c = nm[e]; *c; c++)
                w8(&b, (uint8_t)*c ^ m), m = (uint8_t)*c;
            w8(&b, 0);
            if (e)
                wbytes(&b, t.b, t.n);
            else
                for (size_t i = 0; i < t.n; i++)
                    w8(&b, 0x55);
        }
        mkdirs("homeworld36");
        put_file("homeworld36/homeworld.big", b.b, b.n);
    }
    if (make("homeworld36", "homeworld"))
        check("homeworld (the Remastered Collection's archive)", px, 0.5f, 0.5f, 30, 60, 200, 2);

    /* a PNG stored in Godot 3's .pck (Donut Dodo's icon): an entry before it, the names filled up with zeros, the places
     * counted from the file's start */
    {
        static buf b;
        static const char *nm[] = { "res://icon.png.import", "res://Art/Icons/DonutDodo_Icon_256x256.png" };
        membuf png = { 0 };
        uint8_t rgb[16 * 16 * 3];
        for (int i = 0; i < 16 * 16; i++)
            rgb[3 * i] = 240, rgb[3 * i + 1] = 130, rgb[3 * i + 2] = 30;
        stbi_write_png_to_func(mem_put, &png, 16, 16, 3, rgb, 16 * 3);
        unsigned len[2] = { 7, (unsigned)png.n }, at = 88;
        for (int i = 0; i < 2; i++)
            at += 4 + ((unsigned)strlen(nm[i]) + 3) / 4 * 4 + 32;
        b.n = 0;
        wbytes(&b, "GDPC", 4), w32(&b, 1), w32(&b, 3), w32(&b, 5), w32(&b, 2);
        for (int i = 0; i < 16; i++)
            w32(&b, 0);
        w32(&b, 2);
        for (int i = 0; i < 2; i++) {
            unsigned l = ((unsigned)strlen(nm[i]) + 3) / 4 * 4;
            w32(&b, l), wname(&b, nm[i], (int)l);
            w32(&b, at + (i ? len[0] : 0)), w32(&b, 0), w32(&b, len[i]), w32(&b, 0);
            for (int k = 0; k < 4; k++)     /* the MD5, not read */
                w32(&b, 0);
        }
        wbytes(&b, "[remap]", 7), wbytes(&b, png.b, png.n);
        free(png.b);
        mkdirs("donutdodo");
        put_file("donutdodo/DonutDodo.pck", b.b, b.n);
        if (make("donutdodo", "donutdodo"))
            check("donutdodo", px, 0.5f, 0.5f, 240, 130, 30, 2);
    }

    /* a picture in Plants vs. Zombies' main.pak: an entry before it, every byte XORed with F7h */
    {
        static buf b;
        static const char *nm[] = { "images\\other.png", "images\\TitleScreen.jpg" };
        membuf png = { 0 };
        uint8_t rgb[16 * 12 * 3];
        for (int i = 0; i < 16 * 12; i++)
            rgb[3 * i] = 40, rgb[3 * i + 1] = 160, rgb[3 * i + 2] = 60;
        stbi_write_png_to_func(mem_put, &png, 16, 12, 3, rgb, 16 * 3);
        b.n = 0;
        wbytes(&b, "\xc0\x4a\xc0\xba\0\0\0\0", 8);
        for (int i = 0; i < 2; i++) {
            w8(&b, 0), w8(&b, (int)strlen(nm[i])), wbytes(&b, nm[i], (int)strlen(nm[i]));
            w32(&b, i ? (unsigned)png.n : 5), w32(&b, 0), w32(&b, 0);
        }
        w8(&b, 0x80), wbytes(&b, "other", 5), wbytes(&b, png.b, png.n);
        for (size_t i = 0; i < (size_t)b.n; i++)
            b.b[i] ^= 0xf7;
        free(png.b);
        mkdirs("pvz");
        put_file("pvz/main.pak", b.b, b.n);
        if (make("pvz", "pvz"))
            check("pvz", px, 0.5f, 0.5f, 40, 160, 60, 2);
    }

    /* a PNG stored in Godot 4's .pck (Cash Cow DX's icon): an entry before it, the names filled up with zeros, the
     * places counted from the files' start */
    {
        static buf b;
        static const char *nm[] = { "res://icon.svg.import", "res://icons/cash_cow_icon_256x256_01.png" };
        membuf png = { 0 };
        uint8_t rgb[16 * 16 * 3];
        for (int i = 0; i < 16 * 16; i++)
            rgb[3 * i] = 250, rgb[3 * i + 1] = 220, rgb[3 * i + 2] = 20;
        stbi_write_png_to_func(mem_put, &png, 16, 16, 3, rgb, 16 * 3);
        unsigned len[2] = { 7, (unsigned)png.n }, dir = 0;
        for (int i = 0; i < 2; i++)
            dir += 4 + ((unsigned)strlen(nm[i]) + 3) / 4 * 4 + 36;
        b.n = 0;
        wbytes(&b, "GDPC", 4), w32(&b, 2), w32(&b, 4), w32(&b, 3), w32(&b, 0), w32(&b, 0);
        w32(&b, 100 + dir), w32(&b, 0);
        for (int i = 0; i < 16; i++)
            w32(&b, 0);
        w32(&b, 2);
        for (int i = 0; i < 2; i++) {
            unsigned l = ((unsigned)strlen(nm[i]) + 3) / 4 * 4;
            w32(&b, l), wname(&b, nm[i], (int)l);
            w32(&b, i ? len[0] : 0), w32(&b, 0), w32(&b, len[i]), w32(&b, 0);
            for (int k = 0; k < 5; k++)     /* the MD5, not read, and the flags */
                w32(&b, 0);
        }
        wbytes(&b, "[remap]", 7), wbytes(&b, png.b, png.n);
        free(png.b);
        mkdirs("cashcowdx");
        put_file("cashcowdx/CashCowDX.pck", b.b, b.n);
        if (make("cashcowdx", "cashcowdx"))
            check("cashcowdx", px, 0.5f, 0.5f, 250, 220, 20, 2);
    }

    /* Abuse: an icon alone under data/, then the game's title screen beside it. Adding the
     * archive must replace the kept icon. A truncated archive still leaves the icon usable. */
    {
        char dir[1024], cache[1024], path[1100];
        snprintf(dir, sizeof dir, "%s/abuse", base);
        snprintf(cache, sizeof cache, "%s/cache", base);
        snprintf(path, sizeof path, "%s/data/art/title.spe", dir);
        mkdirs("abuse/data/art");
        unlink(path);
        membuf icon = { 0 };
        uint8_t rgb[] = { 30, 60, 90 };
        stbi_write_bmp_to_func(mem_put, &icon, 1, 1, 3, rgb);
        put_file("abuse/data/icon.bmp", icon.b, icon.n);
        mkdirs("abuse_icon");
        put_file("abuse_icon/icon.bmp", icon.b, icon.n);
        free(icon.b);
        if (make("abuse_icon", "abuse"))
            check("abuse top-level icon", px, 0.5f, 0.5f, 30, 60, 90, 2);
        if (art_get(cache, dir, "abuse", px))
            check("abuse icon", px, 0.5f, 0.5f, 30, 60, 90, 2);
        else
            printf("FAIL: abuse icon under data/\n"), bad++;

        a.n = 0;
        wname(&a, "SPEC1.0", 8), w16(&a, 2);
        unsigned start = 10 + 11 + sizeof "title_screen" + 11 + sizeof "palette";
        w8(&a, 4), w8(&a, sizeof "title_screen"), wname(&a, "title_screen", sizeof "title_screen");
        w8(&a, 0), w32(&a, 64004), w32(&a, start);
        w8(&a, 2), w8(&a, sizeof "palette"), wname(&a, "palette", sizeof "palette");
        w8(&a, 0), w32(&a, 770), w32(&a, start + 64004);
        w16(&a, 320), w16(&a, 200);
        for (int i = 0; i < 64000; i++)
            w8(&a, 200);
        w16(&a, 256), wbytes(&a, pal, 768);
        put_file("abuse/data/art/title.spe", a.b, a.n);
        if (art_get(cache, dir, "abuse", px))
            check("abuse title under data/", px, 0.5f, 0.5f, 200, 55, 7, 2);
        else
            printf("FAIL: abuse title under data/\n"), bad++;
        put_file("abuse/data/art/title.spe", a.b, a.n - 1);
        if (make("abuse", "abuse"))
            check("abuse truncated", px, 0.5f, 0.5f, 30, 60, 90, 2);
        mkdirs("abuse_top/art");
        put_file("abuse_top/art/title.spe", a.b, a.n);
        if (make("abuse_top", "abuse"))
            check("abuse title", px, 0.5f, 0.5f, 200, 55, 7, 2);
    }

    /* a picture as a PNG for other programs (art_png): read back, its pixels are the picture's without the alpha */
    {
        static uint8_t src[ART_W * ART_H * 4];
        char png[1100];
        for (int i = 0; i < ART_W * ART_H; i++)
            src[4 * i] = (uint8_t)(i % ART_W), src[4 * i + 1] = (uint8_t)(i / ART_W), src[4 * i + 2] = 77,
            src[4 * i + 3] = (uint8_t)i;
        snprintf(png, sizeof png, "%s/tile.png", base);
        int w = 0, h = 0, c = 0, same = 0;
        size_t fn = 0;
        uint8_t *file = art_png(png, src) ? file_all(png, &fn) : NULL;
        uint8_t *back = file ? stbi_load_from_memory(file, (int)fn, &w, &h, &c, 0) : NULL;
        free(file);
        if (back && w == ART_W && h == ART_H && c == 3) {
            same = 1;
            for (int i = 0; i < ART_W * ART_H && same; i++)
                same = back[3 * i] == src[4 * i] && back[3 * i + 1] == src[4 * i + 1] && back[3 * i + 2] == src[4 * i + 2];
        }
        if (!same)
            printf("FAILED: art_png: the PNG read back is %d x %d with %d channels%s\n", w, h, c, back ? ", other pixels" : ", not there"), bad = 1;
        stbi_image_free(back);
    }

    /* a game without its files: no picture, and art_get keeps nothing */
    {
        char d[1024], cache[1024];
        snprintf(d, sizeof d, "%s/none", base);
        snprintf(cache, sizeof cache, "%s/cache", base);
        mkdir(d, 0755);
        if (art_get(cache, d, "quake", px)) {
            printf("FAIL: a picture without files\n");
            bad++;
        }
    }
    /* kept and read again: the same picture (within JPEG's error) */
    {
        char d[1024], cache[1024];
        snprintf(d, sizeof d, "%s/hexen", base);
        snprintf(cache, sizeof cache, "%s/cache", base);
        static uint8_t first[ART_W * ART_H * 4];
        if (!art_get(cache, d, "hexen", first) || !art_get(cache, d, "hexen", px)) {
            printf("FAIL: art_get hexen\n");
            bad++;
        } else
            check("hexen kept", px, 0.5f, 0.25f, first[4 * (ART_H / 4 * ART_W + ART_W / 2)],
                  first[4 * (ART_H / 4 * ART_W + ART_W / 2) + 1], first[4 * (ART_H / 4 * ART_W + ART_W / 2) + 2], 8);
    }
    printf("%s\n", bad ? "artfmt: FAILED" : "artfmt: ok");
    return bad != 0;
}
