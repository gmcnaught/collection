/* art.c - the games' pictures for the Games page (art.h), read from each game's own files on the
 * card: a title screen, a menu background, a logo, as the game shows them, drawn into a 4:3
 * picture. Nothing of the games comes with Pinedra; the player's copy is the only source.
 *
 * The containers: Quake's PAK, Doom's WAD, Duke Nukem 3D's GRP and the ZIP of Quake III's archives
 * (stored and deflated entries). The pictures: PCX (8 bits), Quake's LMP, Doom's patches and
 * Heretic's and Hexen's full screens with the WAD's palette, Build's ART tiles, and JPEG, PNG, TGA
 * and BMP through stb_image. */
#define _GNU_SOURCE
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_TGA
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF                   /* gibletto's ports' discs: Marvel vs. Capcom 2's logo (0.21.0) */
#define STBI_NO_STDIO
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

#include "gdrom.h"

#include "art.h"

/* the recipes' version: a change of RECIPES or of the drawing makes every kept picture again */
#define ART_VERSION 2

typedef struct { int w, h; uint8_t *px; } img;     /* RGBA, rows from the top */

static unsigned rd16(const uint8_t *p) { return p[0] | p[1] << 8; }
static unsigned rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
#include "dfgob.h"

/* ---- files ------------------------------------------------------------------------------------ */

/* REL below DIR, each name matched without case where it is not there as written (a CD's
 * DATA/TITLEH.PCX copied in small letters) */
static int find_ci(const char *dir, const char *rel, char *out, size_t n)
{
    char cur[1300];
    snprintf(cur, sizeof cur, "%s", dir);
    const char *p = rel;
    while (*p) {
        const char *e = strchr(p, '/');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        char part[256], trial[1600];
        struct stat st;
        if (len == 0 || len >= sizeof part)
            return 0;
        memcpy(part, p, len);
        part[len] = 0;
        snprintf(trial, sizeof trial, "%s/%s", cur, part);
        if (stat(trial, &st) != 0) {
            DIR *d = opendir(cur);
            struct dirent *de;
            int found = 0;
            if (!d)
                return 0;
            while ((de = readdir(d)))
                if (!strcasecmp(de->d_name, part)) {
                    snprintf(trial, sizeof trial, "%s/%s", cur, de->d_name);
                    found = 1;
                    break;
                }
            closedir(d);
            if (!found)
                return 0;
        }
        if (strlen(trial) >= sizeof cur)
            return 0;
        memcpy(cur, trial, strlen(trial) + 1);
        p = e ? e + 1 : p + len;
    }
    snprintf(out, n, "%s", cur);
    return 1;
}

static uint8_t *read_at(FILE *f, long off, size_t n)
{
    uint8_t *b = malloc(n ? n : 1);
    if (!b || fseek(f, off, SEEK_SET) != 0 || fread(b, 1, n, f) != n) {
        free(b);
        return NULL;
    }
    return b;
}

static uint8_t *file_all(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    uint8_t *b = NULL;
    if (fseek(f, 0, SEEK_END) == 0) {
        long len = ftell(f);
        if (len > 0 && len < (64L << 20)) {
            b = read_at(f, 0, (size_t)len);
            *n = (size_t)len;
        }
    }
    fclose(f);
    return b;
}

static int name_eq(const char *a, size_t alen, const char *b)
{
    /* without case, '\' as '/' */
    size_t i;
    for (i = 0; i < alen && b[i]; i++) {
        char x = a[i] == '\\' ? '/' : a[i], y = b[i] == '\\' ? '/' : b[i];
        if (x >= 'A' && x <= 'Z')
            x += 32;
        if (y >= 'A' && y <= 'Z')
            y += 32;
        if (x != y)
            return 0;
    }
    return i == alen && !b[i];
}

static uint8_t *pak_entry(FILE *f, const uint8_t *h, const char *name, size_t *n)
{
    unsigned off = rd32(h + 4), len = rd32(h + 8);
    if (len > (16u << 20))
        return NULL;
    uint8_t *d = read_at(f, off, len), *r = NULL;
    for (unsigned i = 0; d && i + 64 <= len; i += 64)
        if (name_eq((char *)d + i, strnlen((char *)d + i, 56), name)) {
            *n = rd32(d + i + 60);
            r = *n < (64u << 20) ? read_at(f, rd32(d + i + 56), *n) : NULL;
            break;
        }
    free(d);
    return r;
}

static uint8_t *wad_entry(FILE *f, const uint8_t *h, const char *name, size_t *n)
{
    unsigned cnt = rd32(h + 4), off = rd32(h + 8);
    if (cnt > 65536)
        return NULL;
    uint8_t *d = read_at(f, off, cnt * 16), *r = NULL;
    for (unsigned i = 0; d && i < cnt; i++)
        if (name_eq((char *)d + 16 * i + 8, strnlen((char *)d + 16 * i + 8, 8), name)) {
            *n = rd32(d + 16 * i + 4);
            r = *n < (16u << 20) ? read_at(f, rd32(d + 16 * i), *n) : NULL;
            break;
        }
    free(d);
    return r;
}

static uint8_t *grp_entry(FILE *f, const uint8_t *h, const char *name, size_t *n)
{
    unsigned cnt = rd32(h + 12);
    if (cnt > 65536)
        return NULL;
    uint8_t *d = read_at(f, 16, cnt * 16), *r = NULL;
    unsigned long off = 16 + cnt * 16UL;
    for (unsigned i = 0; d && i < cnt; i++) {
        unsigned len = rd32(d + 16 * i + 12);
        if (name_eq((char *)d + 16 * i, strnlen((char *)d + 16 * i, 12), name)) {
            *n = len;
            r = len < (32u << 20) ? read_at(f, (long)off, len) : NULL;
            break;
        }
        off += len;
    }
    free(d);
    return r;
}

/* Relic's BIG (Homeworld): "RBF1.23", the count, the flags, then 32 bytes an entry (two CRCs, the
 * name's length, its stored and real sizes, its offset, a time, whether packed). At the offset the
 * name, each byte XORed with the one before it (213 for the first), a 0, then the data. Only stored
 * entries (not packed): the names are read only of entries whose length is the one asked for.
 * The Homeworld Remastered Collection's classic game has 36 bytes an entry (its time is 8 bytes, the
 * packed mark after it). The table ends where the first file begins: the archive's entry size is
 * the one whose smallest offset is the table's end (neither: 32, as the CD's) */
static unsigned big_esize(FILE *f, unsigned cnt)
{
    for (unsigned es = 36; es >= 32; es -= 4) {
        uint8_t *d = read_at(f, 15, cnt * es);
        unsigned lo = 0xffffffffu;
        for (unsigned i = 0; d && i < cnt; i++) {
            unsigned off = rd32(d + es * i + 20);
            if (off < lo)
                lo = off;
        }
        free(d);
        if (lo == 15 + cnt * es)
            return es;
    }
    return 32;
}

static uint8_t *big_entry(FILE *f, const uint8_t *h, const char *name, size_t *n)
{
    unsigned cnt = rd32(h + 7);
    size_t want = strlen(name);
    if (cnt == 0 || cnt > 65536 || want == 0 || want > 255)
        return NULL;
    unsigned es = big_esize(f, cnt);
    uint8_t *d = read_at(f, 15, cnt * es), *r = NULL;
    for (unsigned i = 0; d && i < cnt; i++) {
        const uint8_t *e = d + es * i;
        unsigned nlen = rd16(e + 8), stored = rd32(e + 12), real = rd32(e + 16), off = rd32(e + 20);
        if (nlen != want || e[es - 4] || stored != real)
            continue;
        uint8_t *nm = read_at(f, off, nlen);
        if (!nm)
            continue;
        for (unsigned j = 0, m = 213; j < nlen; j++)
            m = nm[j] ^= (uint8_t)m;
        int hit = name_eq((char *)nm, nlen, name);
        free(nm);
        if (hit) {
            *n = stored;
            r = stored < (16u << 20) ? read_at(f, (long)off + nlen + 1, stored) : NULL;
            break;
        }
    }
    free(d);
    return r;
}

#ifdef PND_OVERLAY
#include "overlay/art_containers.inc"
#endif
static uint8_t *zip_entry(FILE *f, const char *name, size_t *n)
{
    if (fseek(f, 0, SEEK_END) != 0)
        return NULL;
    long size = ftell(f), tail = size < 65557 ? size : 65557;
    uint8_t *t = read_at(f, size - tail, (size_t)tail), *r = NULL;
    if (!t)
        return NULL;
    long e = -1;
    for (long i = tail - 22; i >= 0; i--)
        if (!memcmp(t + i, "PK\5\6", 4)) {
            e = i;
            break;
        }
    if (e < 0) {
        free(t);
        return NULL;
    }
    unsigned cdlen = rd32(t + e + 12), cdoff = rd32(t + e + 16);
    free(t);
    if (cdlen > (32u << 20))
        return NULL;
    uint8_t *cd = read_at(f, cdoff, cdlen);
    for (unsigned i = 0; cd && i + 46 <= cdlen && !memcmp(cd + i, "PK\1\2", 4);) {
        unsigned meth = rd16(cd + i + 10), csz = rd32(cd + i + 20), usz = rd32(cd + i + 24);
        unsigned nl = rd16(cd + i + 28), xl = rd16(cd + i + 30), cl = rd16(cd + i + 32), lho = rd32(cd + i + 42);
        if (i + 46 + nl <= cdlen && name_eq((char *)cd + i + 46, nl, name)) {
            uint8_t lh[30];
            if (usz < (64u << 20) && csz < (64u << 20) && fseek(f, lho, SEEK_SET) == 0 && fread(lh, 1, 30, f) == 30 &&
                !memcmp(lh, "PK\3\4", 4)) {
                uint8_t *c = read_at(f, lho + 30 + rd16(lh + 26) + rd16(lh + 28), csz);
                if (c && meth == 0) {
                    r = c, c = NULL;
                    *n = csz;
                } else if (c && meth == 8) {
                    r = malloc(usz ? usz : 1);
                    if (r && stbi_zlib_decode_noheader_buffer((char *)r, (int)usz, (char *)c, (int)csz) == (int)usz)
                        *n = usz;
                    else {
                        free(r);
                        r = NULL;
                    }
                }
                free(c);
            }
            break;
        }
        i += 46 + nl + xl + cl;
    }
    free(cd);
    return r;
}

/* Godot's .pck: "GDPC", the format, the engine's version (three numbers). Format 1 (Godot 3, Donut Dodo) then has 64
 * bytes unused, format 2 (Godot 4, Cash Cow DX) the flags (1: the directory is encrypted), where the files start (8
 * bytes) and the 64 unused. The count follows, then an entry each: its name's length, the name ("res://...", zeros after
 * it), its place (in format 2 from the files' start) and its size (8 bytes each), an MD5 and in format 2 its flags (1:
 * encrypted). NAME goes without the res:// */
static uint8_t *pck_entry(FILE *f, const char *name, size_t *n)
{
    uint8_t h[100], e[36] = { 0 };
    char nm[1024];
    if (fseek(f, 0, SEEK_SET) || fread(h, 1, 88, f) != 88)
        return NULL;
    unsigned fmt = rd32(h + 4), cnt = rd32(h + 84);
    uint64_t base = 0;
    if (fmt == 2) {
        if (fread(h + 88, 1, 12, f) != 12 || (rd32(h + 20) & 1))
            return NULL;
        base = rd32(h + 24) | (uint64_t)rd32(h + 28) << 32, cnt = rd32(h + 96);
    } else if (fmt != 1)
        return NULL;
    for (size_t en = fmt == 2 ? 36 : 32; cnt; cnt--) {
        unsigned nl;
        if (fread(e, 1, 4, f) != 4 || (nl = rd32(e)) >= sizeof nm || fread(nm, 1, nl, f) != nl ||
            fread(e, 1, en, f) != en)
            return NULL;
        nm[nl] = 0;
        if (strncmp(nm, "res://", 6) || !name_eq(nm + 6, strlen(nm + 6), name))
            continue;
        uint64_t off = base + (rd32(e) | (uint64_t)rd32(e + 4) << 32), len = rd32(e + 8) | (uint64_t)rd32(e + 12) << 32;
        if ((en == 36 && (rd32(e + 32) & 1)) || off > 0x7fffffff || len > (64u << 20))
            return NULL;
        *n = (size_t)len;
        return read_at(f, (long)off, *n);
    }
    return NULL;
}

/* Plants vs. Zombies' main.pak: every byte XORed with F7h. After its first 8 (C0 4A C0 BA, the version 0) an entry a file:
 * its flags (80h: the end of them), its name's length, the name, its size (4 bytes) and its date (8). The files follow
 * in the entries' order */
static uint8_t *pvz_entry(FILE *f, const char *name, size_t *n)
{
    long off = 0, at = -1;
    int c;
    if (fseek(f, 8, SEEK_SET))
        return NULL;
    while ((c = getc(f)) != EOF && !((c ^ 0xf7) & 0x80)) {
        uint8_t nm[256], e[12];
        int nl = getc(f);
        if (nl == EOF || (nl ^= 0xf7, fread(nm, 1, (size_t)nl, f) != (size_t)nl) || fread(e, 1, 12, f) != 12)
            return NULL;
        for (int i = 0; i < nl; i++)
            nm[i] ^= 0xf7;
        for (int i = 0; i < 4; i++)
            e[i] ^= 0xf7;
        unsigned len = rd32(e);
        if (len > (64u << 20) || off > 0x40000000)
            return NULL;
        if (at < 0 && name_eq((char *)nm, (size_t)nl, name))
            at = off, *n = len;
        off += (long)len;
    }
    if (c == EOF || at < 0)
        return NULL;
    uint8_t *r = read_at(f, ftell(f) + at, *n);
    for (size_t i = 0; r && i < *n; i++)
        r[i] ^= 0xf7;
    return r;
}

/* the entry NAME of the archive at PATH, whichever kind it is by its first bytes */
static uint8_t *arc_entry(const char *path, const char *name, size_t *n)
{
    struct stat st;
    if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
        /* a folder holding a Dreamcast disc's image (gdrom.c: gibletto's ports, games/DIR/disc), its
         * entries the disc's files ("DPWWW/TITLE.GIF") */
        gd *g = gd_open(path);
        uint8_t *r = g ? gd_load(g, name, n) : NULL;
        gd_close(g);
        return r;
    }
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    uint8_t h[16] = { 0 };
    size_t hn = fread(h, 1, sizeof h, f);
    uint8_t *r = NULL;
    if (hn >= 12 && !memcmp(h, "PACK", 4))
        r = pak_entry(f, h, name, n);
    else if (hn >= 12 && (!memcmp(h, "IWAD", 4) || !memcmp(h, "PWAD", 4)))
        r = wad_entry(f, h, name, n);
    else if (hn >= 8 && !memcmp(h, "GOB\n", 4)) {
        unsigned count;
        df_entry *entries = df_directory(f, &count);
        for (unsigned i = 0; i < count; i++) {
            df_entry *e = entries + i;
            if (!strcasecmp(e->name, name) && e->len <= 64032) {
                r = read_at(f, e->off, e->len);
                *n = e->len;
                break;
            }
        }
        free(entries);
    }
    else if (hn >= 16 && !memcmp(h, "KenSilverman", 12))
        r = grp_entry(f, h, name, n);
    else if (hn >= 15 && !memcmp(h, "RBF1.23", 7))
        r = big_entry(f, h, name, n);
    else if (hn >= 4 && !memcmp(h, "GDPC", 4))
        r = pck_entry(f, name, n);
    else if (hn >= 8 && !memcmp(h, "\x37\xbd\x37\x4d\xf7\xf7\xf7\xf7", 8))
        r = pvz_entry(f, name, n);
#ifdef PND_OVERLAY
#include "overlay/art_container_dispatch.inc"
#endif
    else if (hn >= 4 && !memcmp(h, "PK\3\4", 4))
        r = zip_entry(f, name, n);
    fclose(f);
    return r;
}

/* the game's package folder (art_get's ALT), searched after its data folder: files the package
 * brings (Quake II's demo); the art thread's alone */
static const char *alt_dir;

static uint8_t *find_entry1(const char *dir, const char *archs, const char *entries, size_t *n, char *where,
                            size_t wn);

/* the first of the entries ENTRIES ('|' between) in the first of the archives ARCHS below DIR that
 * holds one ("" for ARCHS: the entries are files of their own), then the same below the package's
 * folder; where tells which archive */
static uint8_t *find_entry(const char *dir, const char *archs, const char *entries, size_t *n, char *where,
                           size_t wn)
{
    uint8_t *b = find_entry1(dir, archs, entries, n, where, wn);
    if (!b && alt_dir && strcmp(alt_dir, dir))
        b = find_entry1(alt_dir, archs, entries, n, where, wn);
    return b;
}

static uint8_t *find_entry1(const char *dir, const char *archs, const char *entries, size_t *n, char *where,
                            size_t wn)
{
    char al[512], el[512], path[1300];
    snprintf(al, sizeof al, "%s", archs);
    for (char *as, *a = strtok_r(al, "|", &as); a || !archs[0]; a = strtok_r(NULL, "|", &as)) {
        if (archs[0] && !find_ci(dir, a, path, sizeof path))
            continue;
        snprintf(el, sizeof el, "%s", entries);
        for (char *es, *e = strtok_r(el, "|", &es); e; e = strtok_r(NULL, "|", &es)) {
            uint8_t *b = NULL;
            if (archs[0])
                b = arc_entry(path, e, n);
            else if (find_ci(dir, e, path, sizeof path))
                b = file_all(path, n);
            if (b) {
                if (where)
                    snprintf(where, wn, "%s", archs[0] ? a : "");
                return b;
            }
        }
        if (!archs[0])
            break;
    }
    return NULL;
}

/* ---- pictures --------------------------------------------------------------------------------- */

static int img_new(img *m, int w, int h)
{
    m->w = w, m->h = h;
    m->px = (w > 0 && h > 0 && w <= 8192 && h <= 8192) ? calloc((size_t)w * h, 4) : NULL;
    return m->px != NULL;
}

static void put_pal(img *m, int i, const uint8_t *pal, int idx, int alpha)
{
    m->px[4 * i] = pal[3 * idx], m->px[4 * i + 1] = pal[3 * idx + 1], m->px[4 * i + 2] = pal[3 * idx + 2];
    m->px[4 * i + 3] = (uint8_t)alpha;
}

static int pcx_decode(const uint8_t *b, size_t n, img *m)
{
    if (n < 128 + 769 || b[0] != 10 || b[2] != 1 || b[3] != 8 || b[65] != 1 || b[n - 769] != 12)
        return 0;
    int w = (int)rd16(b + 8) - (int)rd16(b + 4) + 1, h = (int)rd16(b + 10) - (int)rd16(b + 6) + 1;
    int bpl = (int)rd16(b + 66);
    if (bpl < w || !img_new(m, w, h))
        return 0;
    const uint8_t *pal = b + n - 768, *p = b + 128, *end = b + n - 769;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < bpl;) {
            if (p >= end)
                return 1;               /* short: the rest black */
            int c = *p++, k = 1;
            if ((c & 0xC0) == 0xC0) {
                k = c & 0x3F;
                if (p >= end)
                    return 1;
                c = *p++;
            }
            for (; k > 0 && x < bpl; k--, x++)
                if (x < w)
                    put_pal(m, y * w + x, pal, c, 255);
        }
    return 1;
}

static int lmp_decode(const uint8_t *b, size_t n, const uint8_t *pal, img *m)
{
    if (n < 8 || !pal)
        return 0;
    int w = (int)rd32(b), h = (int)rd32(b + 4);
    if (w <= 0 || h <= 0 || (size_t)w * h + 8 > n || !img_new(m, w, h))
        return 0;
    for (int i = 0; i < w * h; i++)
        put_pal(m, i, pal, b[8 + i], 255);
    return 1;
}

/* Doom's picture format: columns of posts; the top of a post past 254 counts from the last
 * (tall patches) */
static int doompic_decode(const uint8_t *b, size_t n, const uint8_t *pal, img *m, int see_through)
{
    if (n < 8 || !pal)
        return 0;
    int w = (int)(int16_t)rd16(b), h = (int)(int16_t)rd16(b + 2);
    if (w <= 0 || h <= 0 || 8 + 4 * (size_t)w > n || !img_new(m, w, h))
        return 0;
    for (int i = 0; i < w * h; i++)             /* (an overlay's columns leave the rest see-through) */
        put_pal(m, i, pal, 0, see_through ? 0 : 255);
    for (int x = 0; x < w; x++) {
        size_t o = rd32(b + 8 + 4 * x);
        int top = -1;
        while (o < n && b[o] != 0xFF) {
            int td = b[o];
            top = td <= top ? top + td : td;
            if (o + 3 > n)
                break;
            int len = b[o + 1];
            for (int i = 0; i < len && o + 3 + i < n; i++)
                if (top + i >= 0 && top + i < h)
                    put_pal(m, (top + i) * w + x, pal, b[o + 3 + i], 255);
            o += (size_t)len + 4;
        }
    }
    return 1;
}

/* GLExcess's textures (the .raw files in data/, its Texture.cpp): two digits, the width's and the height's power of two
 * ("86": 256 x 64), then the RGB pixels, rows from the bottom as OpenGL takes them */
static int glxs_decode(const uint8_t *b, size_t n, img *m)
{
    if (n < 2 || b[0] < '0' || b[0] > '0' + 12 || b[1] < '0' || b[1] > '0' + 12)
        return 0;
    int w = 1 << (b[0] - '0'), h = 1 << (b[1] - '0');
    if (n < 2 + (size_t)w * h * 3 || !img_new(m, w, h))
        return 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint8_t *s = b + 2 + 3 * ((size_t)(h - 1 - y) * w + x);
            uint8_t *d = m->px + 4 * ((size_t)y * w + x);
            d[0] = s[0], d[1] = s[1], d[2] = s[2], d[3] = 255;
        }
    return 1;
}

/* WAIT.BM is uncompressed, bottom-up by columns. WAIT.PAL uses six bits per channel. */
static int df_wait_decode(const uint8_t *b, size_t n, const uint8_t *pal, img *m)
{
    if (!pal || n != 64032 || memcmp(b, "BM \036", 4) || rd16(b + 4) != 320 || rd16(b + 6) != 200 ||
        rd16(b + 14) || !img_new(m, 320, 200))
        return 0;
    uint8_t rgb[768];
    for (int i = 0; i < 768; i++)
        rgb[i] = (pal[i] << 2) | (pal[i] >> 4);
    for (int y = 0; y < 200; y++)
        for (int x = 0; x < 320; x++)
            put_pal(m, y * 320 + x, rgb, b[32 + 200 * x + 199 - y], 255);
    return 1;
}

static int raw320_decode(const uint8_t *b, size_t n, const uint8_t *pal, img *m)
{
    if (n < 64000 || !pal || !img_new(m, 320, 200))
        return 0;
    for (int i = 0; i < 64000; i++)
        put_pal(m, i, pal, b[i], 255);
    return 1;
}

/* Abuse's art/title.spe: the 320 x 200 title_screen named by startup.lsp and its own palette.
 * The separate _hires pair is a portrait picture for the Macintosh version. */
static int abuse_decode(const uint8_t *b, size_t n, img *m)
{
    if (n < 10 || memcmp(b, "SPEC1.0", 8))
        return 0;
    const uint8_t *pic = NULL, *pal = NULL;
    size_t at = 10;
    for (unsigned left = rd16(b + 8); left; left--) {
        /* type, name length including NUL, name, flags, size and offset */
        if (n - at < 11)
            return 0;
        unsigned type = b[at], len = b[at + 1];
        const uint8_t *name = b + at + 2;
        if (!len || len > n - at - 11 || name[len - 1])
            return 0;
        size_t size = rd32(name + len + 1), off = rd32(name + len + 5);
        if (off > n || size > n - off)
            return 0;
        const uint8_t *p = b + off;
        if (type == 4 && name_eq((const char *)name, len - 1, "title_screen") && size == 4 + 64000 &&
            rd16(p) == 320 && rd16(p + 2) == 200)
            pic = p + 4;
        if (type == 2 && name_eq((const char *)name, len - 1, "palette") && size == 2 + 768 && rd16(p) == 256)
            pal = p + 2;
        at += 11 + len;
    }
    return pic && pal && raw320_decode(pic, 64000, pal, m);
}

#ifdef PND_OVERLAY
#include "overlay/art_decoders.inc"
#endif
#ifndef OVERLAY_DECODE
#define OVERLAY_DECODE(b, n, m) 0   /* the overlay's picture formats (overlay/art_decoders.inc) */
#endif
/* a Dreamcast texture (PowerVR's .PVR: an optional GBIX chunk, then PVRT with the pixel format, the
 * layout, the size and the pixels): ARGB1555, RGB565 and ARGB4444, twiddled (its pixels in the order
 * of a Z curve, the x bits at the odd places), with mipmaps (the smallest first, the full size last;
 * 2 bytes before the 1 x 1 one) or as rows. gibletto's ports' discs (0.21.0) */
static unsigned tw_index(unsigned x, unsigned y)
{
    unsigned r = 0;
    for (int b = 0; b < 11; b++)
        r |= ((y >> b) & 1) << (2 * b) | ((x >> b) & 1) << (2 * b + 1);
    return r;
}

static int pvr_decode(const uint8_t *b, size_t n, img *m)
{
    size_t i = 0;
    if (n >= 16 && !memcmp(b, "GBIX", 4))
        i = 8 + rd32(b + 4);
    if (i + 16 > n || memcmp(b + i, "PVRT", 4))
        return 0;
    int fmt = b[i + 8], kind = b[i + 9], w = (int)rd16(b + i + 12), h = (int)rd16(b + i + 14);
    const uint8_t *px = b + i + 16;
    size_t have = n - i - 16, skip = 0;
    if ((kind != 1 && kind != 2 && kind != 9) || fmt > 2 || w > 1024 || h > 1024)
        return 0;                       /* (VQ, palettes, YUV: none of the pictures taken) */
    if ((kind == 1 || kind == 2) && w != h)
        return 0;
    if (kind == 2) {
        skip = 2;
        for (int s = 1; s < w; s *= 2)
            skip += (size_t)s * s * 2;
    }
    if (skip + (size_t)w * h * 2 > have || !img_new(m, w, h))
        return 0;
    px += skip;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned k = kind == 9 ? (unsigned)(y * w + x) : tw_index((unsigned)x, (unsigned)y);
            unsigned v = rd16(px + 2 * k);
            uint8_t *o = m->px + 4 * (y * w + x);
            if (fmt == 0)
                o[0] = (uint8_t)((v >> 10 & 31) * 255 / 31), o[1] = (uint8_t)((v >> 5 & 31) * 255 / 31),
                o[2] = (uint8_t)((v & 31) * 255 / 31), o[3] = v >> 15 ? 255 : 0;
            else if (fmt == 1)
                o[0] = (uint8_t)((v >> 11 & 31) * 255 / 31), o[1] = (uint8_t)((v >> 5 & 63) * 255 / 63),
                o[2] = (uint8_t)((v & 31) * 255 / 31), o[3] = 255;
            else
                o[0] = (uint8_t)((v >> 8 & 15) * 17), o[1] = (uint8_t)((v >> 4 & 15) * 17), o[2] = (uint8_t)((v & 15) * 17),
                o[3] = (uint8_t)((v >> 12 & 15) * 17);
        }
    return 1;
}

static int std_decode(const uint8_t *b, size_t n, img *m)
{
    int w, h, c;
    uint8_t *p = stbi_load_from_memory(b, (int)n, &w, &h, &c, 4);
    if (!p)
        return 0;
    m->w = w, m->h = h, m->px = p;      /* stb's malloc: freed with free (STBI_FREE) */
    return 1;
}

static int ends(const char *s, const char *suf)
{
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && !strcasecmp(s + a - b, suf);
}

/* ---- drawing into the picture ----------------------------------------------------------------- */

typedef struct { float x0, y0, x1, y1; } rect;

/* ---- scaling in linear light (0.35.0) ----------------------------------------------------------
 * Pictures are scaled with a Lanczos filter (three lobes) on the colours as light, not as their sRGB codes:
 * averaging codes darkens fine bright detail and thins light text on dark. art_init makes the two tables
 * (Pinedra Collection calls it before its threads start; each function here calls it as well, for the
 * single-threaded tools). */
#define LIN_STEPS 16384
static float lin_of[256];               /* an sRGB code's light, 0 to 1 */
static uint16_t lin16[256];             /* the same in 0 to 65535 (art_mip's opaque pixels) */
static uint8_t srgb_of[LIN_STEPS + 1];  /* light in LIN_STEPS steps: its sRGB code */
static int lin_ready;

void art_init(void)
{
    if (lin_ready)
        return;
    for (int i = 0; i < 256; i++) {
        float c = i / 255.0f;
        lin_of[i] = c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
        lin16[i] = (uint16_t)(lin_of[i] * 65535 + 0.5f);
    }
    for (int i = 0; i <= LIN_STEPS; i++) {
        float l = (float)i / LIN_STEPS, c = l <= 0.0031308f ? l * 12.92f : 1.055f * powf(l, 1 / 2.4f) - 0.055f;
        srgb_of[i] = (uint8_t)(c * 255 + 0.5f);
    }
    lin_ready = 1;
}

static uint8_t enc(float l) { return srgb_of[l <= 0 ? 0 : l >= 1 ? LIN_STEPS : (int)(l * LIN_STEPS + 0.5f)]; }

static float lanczos3(float x)
{
    x = fabsf(x);
    if (x < 1e-6f)
        return 1;
    if (x >= 3)
        return 0;
    float px = 3.14159265f * x;
    return 3 * sinf(px) * sinf(px / 3) / (px * px);
}

/* one direction's weights: output pixels a to b (their centres + 0.5) from the source span s0..s1 laid on the output
 * span d0..d1, the source's pixels lo to hi (taken at the nearer end beyond them); per output pixel *n taps from
 * idx/wt at (pixel - a) * *n, the weights summing to 1. Wider than a source pixel when minified (the filter's
 * width the scale) */
static int taps_make(int a, int b, float s0, float s1, float d0, float d1, int lo, int hi, int **idx, float **wt)
{
    float k = (s1 - s0) / (d1 - d0), f = k > 1 ? k : 1, sup = 3 * f;
    int n = (int)ceilf(2 * sup) + 2;
    *idx = malloc(sizeof(int) * (size_t)n * (size_t)(b - a));
    *wt = malloc(sizeof(float) * (size_t)n * (size_t)(b - a));
    if (!*idx || !*wt) {
        free(*idx), free(*wt);
        return 0;
    }
    for (int o = a; o < b; o++) {
        float u = s0 + (o + 0.5f - d0) * k, sum = 0;
        int *ix = *idx + (size_t)(o - a) * n, i0 = (int)floorf(u - sup);
        float *w = *wt + (size_t)(o - a) * n;
        for (int t = 0; t < n; t++) {
            int i = i0 + t;
            w[t] = lanczos3((i + 0.5f - u) / f);
            ix[t] = i < lo ? lo : i > hi ? hi : i;
            sum += w[t];
        }
        for (int t = 0; t < n; t++)
            w[t] = sum != 0 ? w[t] / sum : (t == 0);
    }
    return n;
}

/* SRC's part S (its pixels) into DST's part D (DW x DH, its pixels), over what is there by the source's alpha (the
 * part of an edge pixel inside D its share): in two passes, across then down, the source's light premultiplied by
 * its alpha (no dark fringes at alpha's edges). DST's alpha stays as it was */
static void scale_over(uint8_t *dst, int DW, int DH, const img *src, rect s, rect d)
{
    float dw = d.x1 - d.x0, dh = d.y1 - d.y0;
    if (dw < 1 || dh < 1 || s.x1 - s.x0 <= 0 || s.y1 - s.y0 <= 0)
        return;
    art_init();
    int X0 = (int)floorf(d.x0), X1 = (int)ceilf(d.x1), Y0 = (int)floorf(d.y0), Y1 = (int)ceilf(d.y1);
    X0 = X0 < 0 ? 0 : X0, Y0 = Y0 < 0 ? 0 : Y0, X1 = X1 > DW ? DW : X1, Y1 = Y1 > DH ? DH : Y1;
    if (X1 <= X0 || Y1 <= Y0)
        return;
    int lx = (int)floorf(s.x0), hx = (int)ceilf(s.x1) - 1, ly = (int)floorf(s.y0), hy = (int)ceilf(s.y1) - 1;
    lx = lx < 0 ? 0 : lx, ly = ly < 0 ? 0 : ly, hx = hx >= src->w ? src->w - 1 : hx, hy = hy >= src->h ? src->h - 1 : hy;
    int *ix = NULL, *iy = NULL;
    float *wx = NULL, *wy = NULL, *tmp = NULL;
    int nx = taps_make(X0, X1, s.x0, s.x1, d.x0, d.x1, lx, hx, &ix, &wx);
    int ny = nx ? taps_make(Y0, Y1, s.y0, s.y1, d.y0, d.y1, ly, hy, &iy, &wy) : 0;
    int W = X1 - X0, R0 = hy, R1 = ly, SW = hx - lx + 1;
    for (int t = 0; ny && t < ny * (Y1 - Y0); t++)
        R0 = iy[t] < R0 ? iy[t] : R0, R1 = iy[t] > R1 ? iy[t] : R1;
    float *lrow = ny ? malloc(sizeof(float) * 4 * (size_t)SW) : NULL;
    if (lrow)
        tmp = malloc(sizeof(float) * 4 * (size_t)W * (size_t)(R1 - R0 + 1));
    if (tmp) {
        /* across: the source's rows the downward taps reach, each first as light premultiplied by its alpha (once a
         * pixel, not once a tap) */
        for (int t = 0; t < nx * W; t++)
            ix[t] -= lx;
        for (int r = R0; r <= R1; r++) {
            const uint8_t *row = src->px + ((size_t)r * src->w + lx) * 4;
            for (int i = 0; i < SW; i++) {
                const uint8_t *p = row + 4 * i;
                float a = p[3] / 255.0f;
                lrow[4 * i] = lin_of[p[0]] * a, lrow[4 * i + 1] = lin_of[p[1]] * a, lrow[4 * i + 2] = lin_of[p[2]] * a;
                lrow[4 * i + 3] = a;
            }
            float *o = tmp + (size_t)(r - R0) * W * 4;
            for (int x = 0; x < W; x++, o += 4) {
                const int *xi = ix + (size_t)x * nx;
                const float *xw = wx + (size_t)x * nx;
                float a0 = 0, a1 = 0, a2 = 0, a3 = 0;
                for (int t = 0; t < nx; t++) {
                    const float *p = lrow + 4 * xi[t], w = xw[t];
                    a0 += p[0] * w, a1 += p[1] * w, a2 += p[2] * w, a3 += p[3] * w;
                }
                o[0] = a0, o[1] = a1, o[2] = a2, o[3] = a3;
            }
        }
        /* down, and over the picture */
        for (int y = Y0; y < Y1; y++) {
            float cy = fminf(y + 1, d.y1) - fmaxf(y, d.y0);
            const int *yi = iy + (size_t)(y - Y0) * ny;
            const float *yw = wy + (size_t)(y - Y0) * ny;
            for (int x = X0; x < X1; x++) {
                float cov = (fminf(x + 1, d.x1) - fmaxf(x, d.x0)) * cy;
                if (cov <= 0)
                    continue;
                float acc[4] = { 0, 0, 0, 0 };
                for (int t = 0; t < ny; t++) {
                    const float *p = tmp + ((size_t)(yi[t] - R0) * W + (x - X0)) * 4;
                    acc[0] += p[0] * yw[t], acc[1] += p[1] * yw[t], acc[2] += p[2] * yw[t], acc[3] += p[3] * yw[t];
                }
                /* the filter's lobes can overshoot: alpha to 0..1, the light to 0..alpha */
                float A = acc[3] < 0 ? 0 : acc[3] > 1 ? 1 : acc[3];
                uint8_t *q = dst + 4 * ((size_t)y * DW + x);
                for (int c = 0; c < 3; c++) {
                    float v = acc[c] < 0 ? 0 : acc[c] > A ? A : acc[c];
                    q[c] = enc(v * cov + lin_of[q[c]] * (1 - A * cov));
                }
            }
        }
    }
    free(lrow), free(tmp), free(ix), free(wx), free(iy), free(wy);
}

/* SRC's part S into the picture's part D */
static void blit(uint8_t *dst, const img *src, rect s, rect d) { scale_over(dst, ART_W, ART_H, src, s, d); }

void art_scale(const uint8_t *rgba, int sw, int sh, uint8_t *out, int dw, int dh)
{
    img m = { sw, sh, (uint8_t *)rgba };
    for (size_t i = 0; i < (size_t)dw * dh; i++)
        out[4 * i] = out[4 * i + 1] = out[4 * i + 2] = 0, out[4 * i + 3] = 255;
    scale_over(out, dw, dh, &m, (rect){ 0, 0, (float)sw, (float)sh }, (rect){ 0, 0, (float)dw, (float)dh });
}

/* the picture at another size kept beside it (CACHE/ID.WxH): a header with the size and the hash of the kept picture it
 * was made from (art_kept: a picture made again makes it again), then the pixels raw, a small file read at once */
static int scaled_head(char *head, size_t n, int dw, int dh, uint64_t hash)
{
    return snprintf(head, n, "PNDSIZE 2 %dx%d %016llx\n", dw, dh, (unsigned long long)hash);
}

int art_scaled_read(const char *cache, const char *id, uint64_t hash, uint8_t *out, int dw, int dh)
{
    char head[80], path[1200];
    int hn = scaled_head(head, sizeof head, dw, dh, hash);
    snprintf(path, sizeof path, "%s/%s.%dx%d", cache, id, dw, dh);
    size_t n, px = (size_t)dw * dh * 4;
    uint8_t *b = file_all(path, &n);
    int ok = b && n == (size_t)hn + px && !memcmp(b, head, (size_t)hn);
    if (ok)
        memcpy(out, b + hn, px);
    free(b);
    return ok;
}

void art_scaled_make(const char *cache, const char *id, uint64_t hash, const uint8_t *rgba, uint8_t *out, int dw, int dh)
{
    char head[80], path[1200], tmp[1300];
    int hn = scaled_head(head, sizeof head, dw, dh, hash);
    size_t px = (size_t)dw * dh * 4;
    art_scale(rgba, ART_W, ART_H, out, dw, dh);
    if (!hash)
        return;
    snprintf(path, sizeof path, "%s/%s.%dx%d", cache, id, dw, dh);
    snprintf(tmp, sizeof tmp, "%s.new", path);
    FILE *f = fopen(tmp, "wb");
    if (f) {
        int ok = fwrite(head, 1, (size_t)hn, f) == (size_t)hn && fwrite(out, 1, px, f) == px;
        ok = fclose(f) == 0 && ok;
        if (!ok || rename(tmp, path) != 0)
            unlink(tmp);
    }
}

void art_mip(const uint8_t *lv, int s, uint8_t *out)
{
    art_init();
    int h = s / 2;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < h; x++) {
            const uint8_t *p[4] = { lv + ((size_t)2 * y * s + 2 * x) * 4, lv + ((size_t)2 * y * s + 2 * x + 1) * 4,
                                    lv + ((size_t)(2 * y + 1) * s + 2 * x) * 4, lv + ((size_t)(2 * y + 1) * s + 2 * x + 1) * 4 };
            uint8_t *q = out + ((size_t)y * h + x) * 4;
            if ((p[0][3] & p[1][3] & p[2][3] & p[3][3]) == 255) {
                /* opaque, as the pictures are: in integers (the average's top 14 bits index the code table) */
                for (int k = 0; k < 3; k++)
                    q[k] = srgb_of[((unsigned)lin16[p[0][k]] + lin16[p[1][k]] + lin16[p[2][k]] + lin16[p[3][k]]) >> 4];
                q[3] = 255;
                continue;
            }
            float a = 0, c[3] = { 0, 0, 0 };
            for (int i = 0; i < 4; i++) {
                float w = p[i][3] / 255.0f;
                a += w;
                for (int k = 0; k < 3; k++)
                    c[k] += lin_of[p[i][k]] * w;
            }
            for (int k = 0; k < 3; k++)
                q[k] = a > 0 ? enc(c[k] / a) : 0;
            q[3] = (uint8_t)(a / 4 * 255 + 0.5f);
        }
}

/* FIT_TILE: the part repeated, two across, darkened to a backdrop for what goes over it (Marvel vs.
 * Capcom 2's wallpaper, 0.21.0) */
enum { FIT_STRETCH, FIT_COVER, FIT_CONTAIN, FIT_TILE };
#define FIT_DIM 0x10                    /* with a fit: the part darkened to half, a backdrop (0.21.0) */
#define FIT_OPAQUE 0x20                 /* with a fit: its alpha left out (a mask over another texture in the
                                         * game, its colours whole) */

/* SRC's part SN (0 to 1 of it; all 0: the whole) into the picture's part DN (0 to 1), stretched,
 * cut to DN's shape (cover) or whole inside it (contain) */
static void place(uint8_t *dst, const img *src, rect sn, rect dn, int fit)
{
    int dim = fit & FIT_DIM;
    fit &= ~FIT_DIM;
    if (sn.x1 <= sn.x0 || sn.y1 <= sn.y0)
        sn = (rect){ 0, 0, 1, 1 };
    if (dn.x1 <= dn.x0 || dn.y1 <= dn.y0)
        dn = (rect){ 0, 0, 1, 1 };
    rect s = { sn.x0 * src->w, sn.y0 * src->h, sn.x1 * src->w, sn.y1 * src->h };
    rect d = { dn.x0 * ART_W, dn.y0 * ART_H, dn.x1 * ART_W, dn.y1 * ART_H };
    float sa = (s.x1 - s.x0) / (s.y1 - s.y0), da = (d.x1 - d.x0) / (d.y1 - d.y0);
    if (fit == FIT_TILE) {
        float tw = (d.x1 - d.x0) / 2, th = tw / sa;
        for (float ty = d.y0; ty < d.y1; ty += th)
            for (float tx = d.x0; tx < d.x1; tx += tw) {
                rect t = { tx, ty, fminf(tx + tw, d.x1), fminf(ty + th, d.y1) };
                rect ts = { s.x0, s.y0, s.x0 + (s.x1 - s.x0) * (t.x1 - t.x0) / tw,
                            s.y0 + (s.y1 - s.y0) * (t.y1 - t.y0) / th };
                blit(dst, src, ts, t);
            }
        for (int y = (int)d.y0; y < (int)d.y1; y++)
            for (int x = (int)d.x0; x < (int)d.x1; x++)
                for (int c = 0; c < 3; c++)
                    dst[4 * (y * ART_W + x) + c] = (uint8_t)(dst[4 * (y * ART_W + x) + c] * 55 / 100);
        return;
    }
    if (fit == FIT_COVER) {
        if (sa > da) {
            float w = (s.y1 - s.y0) * da, c = (s.x0 + s.x1) / 2;
            s.x0 = c - w / 2, s.x1 = c + w / 2;
        } else {
            float h = (s.x1 - s.x0) / da, c = (s.y0 + s.y1) / 2;
            s.y0 = c - h / 2, s.y1 = c + h / 2;
        }
    } else if (fit == FIT_CONTAIN) {
        if (sa > da) {
            float h = (d.x1 - d.x0) / sa, c = (d.y0 + d.y1) / 2;
            d.y0 = c - h / 2, d.y1 = c + h / 2;
        } else {
            float w = (d.y1 - d.y0) * sa, c = (d.x0 + d.x1) / 2;
            d.x0 = c - w / 2, d.x1 = c + w / 2;
        }
    }
    blit(dst, src, s, d);
    if (dim) {
        rect c = { fmaxf(d.x0, 0), fmaxf(d.y0, 0), fminf(d.x1, ART_W), fminf(d.y1, ART_H) };
        for (int y = (int)c.y0; y < (int)c.y1; y++)
            for (int x = (int)c.x0; x < (int)c.x1; x++)
                for (int k = 0; k < 3; k++)
                    dst[4 * (y * ART_W + x) + k] = (uint8_t)(dst[4 * (y * ART_W + x) + k] / 2);
    }
}

/* ---- the games' own compositions -------------------------------------------------------------- */

/* Duke Nukem 3D's title as the game draws it (EDuke32's screens.cpp): BETASCREEN over the whole
 * screen, DUKENUKEM at (160, 104) and THREEDEE at (160, 129), both at 60/64 size, centred by their
 * own offsets; palette index 255 is see-through */
static int duke_tile(const uint8_t *b, size_t n, int t, const uint8_t *pal, img *m, int *xo, int *yo)
{
    int ok = 0;
    if (b && n >= 16) {
        int t0 = (int)rd32(b + 8), t1 = (int)rd32(b + 12), cnt = t1 - t0 + 1;
        if (t >= t0 && t <= t1 && cnt > 0 && cnt < 4096 && 16 + (size_t)cnt * 8 <= n) {
            size_t o = 16 + (size_t)cnt * 8;
            for (int i = 0; i < t - t0; i++)
                o += (size_t)(int16_t)rd16(b + 16 + 2 * i) * (int16_t)rd16(b + 16 + 2 * cnt + 2 * i);
            int i = t - t0, w = (int16_t)rd16(b + 16 + 2 * i), h = (int16_t)rd16(b + 16 + 2 * cnt + 2 * i);
            unsigned anm = rd32(b + 16 + 4 * cnt + 4 * i);
            *xo = (int8_t)(anm >> 8 & 0xFF), *yo = (int8_t)(anm >> 16 & 0xFF);
            if (w > 0 && h > 0 && o + (size_t)w * h <= n && img_new(m, w, h)) {
                for (int x = 0; x < w; x++)         /* stored in columns */
                    for (int y = 0; y < h; y++) {
                        int c = b[o + (size_t)x * h + y];
                        put_pal(m, y * w + x, pal, c, c == 255 ? 0 : 255);
                    }
                ok = 1;
            }
        }
    }
    return ok;
}

/* EDuke32's G_LoadLookups: after the count and that many remaps (number and 256 indices),
 * TITLEPAL is the third palette on disk, after water and slime. */
static int duke_palette(const char *dir, const char *arch, uint8_t *pal)
{
    size_t n;
    uint8_t *p = find_entry(dir, arch, "LOOKUP.DAT", &n, NULL, 0);
    size_t off = p && n ? 1 + p[0] * 257 + 2 * 768 : 0;
    if (!off || n < off + 768) {
        free(p);
        p = find_entry(dir, arch, "PALETTE.DAT", &n, NULL, 0);
        off = 0;
        if (!p || n < 768) {
            free(p);
            return 0;
        }
    }
    for (int i = 0; i < 768; i++)
        pal[i] = (uint8_t)(p[off + i] << 2 | p[off + i] >> 4);     /* 6 bits a channel */
    free(p);
    return 1;
}

static int duke_title(const char *dir, const char *archs, uint8_t *rgba)
{
    /* All three tiles are in TILES009.ART. Take the palette from the same GRP. */
    char arch[256];
    size_t n;
    uint8_t *tiles = find_entry(dir, archs, "TILES009.ART", &n, arch, sizeof arch), pal[768];
    img m;
    int xo, yo, ok = 0;
    if (tiles && duke_palette(dir, arch, pal) && duke_tile(tiles, n, 2493, pal, &m, &xo, &yo)) {   /* BETASCREEN */
        place(rgba, &m, (rect){ 0 }, (rect){ 0 }, FIT_STRETCH);
        free(m.px);
        ok = 1;
    }
    static const struct { int tile, y; } LOGO[] = { { 2497, 104 }, { 2498, 129 } };   /* DUKENUKEM, THREEDEE */
    for (int k = 0; ok && k < 2; k++)
        if (duke_tile(tiles, n, LOGO[k].tile, pal, &m, &xo, &yo)) {
            float s = 60 / 64.0f, x0 = 160 - (m.w / 2 + xo) * s, y0 = LOGO[k].y - (m.h / 2 + yo) * s;
            place(rgba, &m, (rect){ 0 }, (rect){ x0 / 320, y0 / 200, (x0 + m.w * s) / 320, (y0 + m.h * s) / 200 },
                  FIT_STRETCH);
            free(m.px);
        }
    free(tiles);
    return ok;
}

#ifdef PND_OVERLAY
#include "overlay/art_code.inc"
#endif
/* ---- what each game's picture is ------------------------------------------------------------- */

/* K_DOOMLOGO: a Doom picture, see-through where its columns have no pixels */
enum { K_PIC, K_DOOMPIC, K_RAW320, K_GLXS, K_DOOMLOGO, K_ABUSE, K_DF_WAIT };
typedef struct {
    const char *arch, *entry;       /* archives and entries, '|' between: the first found (arch "": files) */
    int kind;
    const char *pal_arch, *pal;     /* the palette: an entry of PAL_ARCH (NULL: the picture's archive) */
    rect src, dst;                  /* parts, 0 to 1 (all 0: the whole) */
    int fit;
} layer;

enum { SP_NONE, SP_DUKE, SP_FIRST, SP_OVERLAY };  /* SP_OVERLAY: the first of the overlay's own (overlay/art_code.inc) */
typedef struct { const char *id; int special; layer l[3]; } recipe;

#define WHOLE { 0, 0, 0, 0 }
static const recipe RECIPES[] = {
    /* the console's background: the game's mark (Quake's and the mission packs' own) */
    { "quake", SP_NONE, { { "id1/pak0.pak", "gfx/conback.lmp", K_PIC, "id1/pak0.pak", "gfx/palette.lmp", WHOLE, WHOLE, FIT_STRETCH } } },
    { "armagon", SP_NONE, { { "hipnotic/pak0.pak", "gfx/conback.lmp", K_PIC, "id1/pak0.pak", "gfx/palette.lmp", WHOLE, WHOLE, FIT_STRETCH } } },
    { "dissolution", SP_NONE, { { "rogue/pak0.pak", "gfx/conback.lmp", K_PIC, "id1/pak0.pak", "gfx/palette.lmp", WHOLE, WHOLE, FIT_STRETCH } } },
    { "q2", SP_NONE, { { "baseq2/pak0.pak|q2demo/pak0.pak", "pics/conback.pcx", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_STRETCH } } },
    { "reckoning", SP_NONE, { { "xatrix/pak0.pak", "pics/conback.pcx", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_STRETCH } } },
    { "groundzero", SP_NONE, { { "rogue/pak0.pak", "pics/conback.pcx", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_STRETCH } } },
    /* Quake III: its mark, the name from the arena's banner under it */
    { "q3", SP_NONE, { { "baseq3/pak0.pk3|demoq3/pak0.pk3", "textures/sfx/logo512.jpg", K_PIC, NULL, NULL, WHOLE,
                { 0.1f, 0.0f, 0.9f, 0.78f }, FIT_CONTAIN },
              { "baseq3/pak0.pk3|demoq3/pak0.pk3", "textures/base_wall/main_q3abanner.tga", K_PIC, NULL, NULL, WHOLE,
                { 0.18f, 0.77f, 0.82f, 0.97f }, FIT_CONTAIN } } },
    { "teamarena", SP_NONE, { { "missionpack/pak0.pk3", "ui/assets/backscreen.tga", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_STRETCH } } },
    /* the title screens */
    { "doom", SP_NONE, { { "doom.wad|shareware/doom1.wad", "TITLEPIC", K_DOOMPIC, NULL, "PLAYPAL", WHOLE, WHOLE, FIT_STRETCH } } },
    { "doom2", SP_NONE, { { "doom2/doom2.wad", "TITLEPIC", K_DOOMPIC, NULL, "PLAYPAL", WHOLE, WHOLE, FIT_STRETCH } } },
    /* a recipe's second entry is tried when the first makes nothing (art_make). Doom 3: BFG Edition's
     * doom2.wad has no TITLEPIC (a player's tile stayed empty: 14,691,821 bytes): its menu's
     * picture instead, the logo (M_DOOM) twice its size over the background (DMENUPIC), as its menu has
     * them. Its doom.wad keeps its TITLEPIC; the entry is there for one without */
    { "doom2", SP_NONE, { { "doom2/doom2.wad", "DMENUPIC", K_DOOMPIC, NULL, "PLAYPAL", WHOLE, WHOLE, FIT_STRETCH },
                          { "doom2/doom2.wad", "M_DOOM", K_DOOMLOGO, NULL, "PLAYPAL", WHOLE,
                            { 0.14f, 0.20f, 0.86f, 0.72f }, FIT_CONTAIN } } },
    { "doom", SP_NONE, { { "doom.wad", "DMENUPIC", K_DOOMPIC, NULL, "PLAYPAL", WHOLE, WHOLE, FIT_STRETCH },
                         { "doom.wad", "M_DOOM", K_DOOMLOGO, NULL, "PLAYPAL", WHOLE,
                           { 0.14f, 0.20f, 0.86f, 0.72f }, FIT_CONTAIN } } },
    { "plutonia", SP_NONE, { { "plutonia/plutonia.wad", "TITLEPIC", K_DOOMPIC, NULL, "PLAYPAL", WHOLE, WHOLE, FIT_STRETCH } } },
    { "tnt", SP_NONE, { { "tnt/tnt.wad", "TITLEPIC", K_DOOMPIC, NULL, "PLAYPAL", WHOLE, WHOLE, FIT_STRETCH } } },
    { "hexen", SP_NONE, { { "hexen.wad", "TITLE", K_RAW320, NULL, "PLAYPAL", WHOLE, WHOLE, FIT_STRETCH } } },
    { "deathkings", SP_NONE, { { "deathkings/hexdd.wad", "TITLE", K_RAW320, "hexen.wad", "PLAYPAL", WHOLE, WHOLE, FIT_STRETCH } } },
    { "heretic", SP_NONE, { { "heretic/heretic.wad|heretic/shareware/heretic1.wad", "TITLE", K_RAW320, NULL, "PLAYPAL", WHOLE, WHOLE,
                     FIT_STRETCH } } },
    { "duke3d", SP_DUKE, { { .arch = "DUKE3D.GRP|shareware/DUKE3D.GRP" } } },
    { "openlara", SP_NONE, { { "", "DATA/TITLEH.PCX", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_STRETCH } } },
    /* Cave Story: the moonlit sky of its ending's balcony, the title's name over it (the left part of
     * the title's sheet, its own black background on the sky's) */
    { "cavestory", SP_NONE, { { "", "data/bkMoon.pbm", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_STRETCH },
              { "", "data/Title.pbm", K_PIC, NULL, NULL, { 0.0f, 0.0f, 0.43f, 0.69f }, { 0.12f, 0.06f, 0.88f, 0.40f },
                FIT_CONTAIN } } },
    /* The game files may be under data/ on a manual install. Keep the icon as a fallback. */
    { "abuse", SP_FIRST, { { "", "art/title.spe|data/art/title.spe", K_ABUSE, NULL, NULL, WHOLE, WHOLE, FIT_STRETCH },
                           { "", "icon.bmp|data/icon.bmp", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_CONTAIN } } },
    /* Tyrian: the painting of the player's ship in flight that the freeware's ship editor shows */
    { "tyrian", SP_NONE, { { "", "tshp2.pcx", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_STRETCH } } },
    /* GLExcess (0.25.0): the demo's title, the blue face with its logo (data/logoxs.raw, 512 x 512) */
    { "glexcess", SP_NONE, { { "", "data/logoxs.raw", K_GLXS, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Super Geometry Dust (Turbochop's port, 0.29.0): the game's own logo (sgd.png, see-through) over one
     * of its preview pictures, a planet in play (screen2.png), darkened; both from its Pandora package */
    { "super-geometry-dust", SP_NONE, { { "", "screen2.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER | FIT_DIM },
              { "", "sgd.png", K_PIC, NULL, NULL, { 0.03f, 0.30f, 0.97f, 0.68f }, { 0.06f, 0.22f, 0.94f, 0.78f },
                FIT_CONTAIN } } },
    /* Marvel vs. Capcom 2 (gibletto's port, 0.21.0): from its Dreamcast disc, the game's logo of
     * its web pages over its wallpaper's tile (the texture's lower left quarter), repeated and
     * darkened */
    { "mvc2", SP_NONE, { { "disc", "DPTEX/WALLPAPER.PVR", K_PIC, NULL, NULL, { 0.0f, 0.5f, 0.5f, 1.0f }, WHOLE, FIT_TILE },
              { "disc", "DPWWW/TITLE.GIF", K_PIC, NULL, NULL, WHOLE, { 0.08f, 0.15f, 0.92f, 0.85f }, FIT_CONTAIN } } },
    /* Capcom vs. SNK 2 (gibletto's port): from its Dreamcast disc, the game's logo of its web pages
     * over Shinkiro's art of its fighters from the same pages (its upper part: their faces),
     * darkened */
    { "cvs2", SP_NONE, { { "disc", "DPWWW/SHINKIRO1.GIF", K_PIC, NULL, NULL, { 0.0f, 0.0f, 1.0f, 0.82f }, WHOLE,
                FIT_COVER | FIT_DIM },
              { "disc", "DPWWW/LOGO.GIF", K_PIC, NULL, NULL, WHOLE, { 0.08f, 0.13f, 0.92f, 0.87f }, FIT_CONTAIN } } },
    /* Ikaruga (hust's port): the arcade game's title screen, which its first start unpacks from the GD-ROM
     * (data/romfs/MISC/TITLE01.PVR: 480 x 640 of a 512 x 1024 texture, the game's screen standing), a 4:3
     * band of it around the logo and the ship */
    { "ikaruga", SP_NONE, { { "", "data/romfs/MISC/TITLE01.PVR", K_PIC, NULL, NULL, { 0.0f, 0.1025f, 0.9375f, 0.4541f }, WHOLE,
                FIT_COVER } } },
    /* the title screens libretro-thumbnails has (0.35.0: art_thumb), for a game whose own files give no picture:
     * ID@thumb, made from the file downloaded into the pictures' folder (config.c, art_thumb_get) as the
     * others are. Marvel vs. Capcom 2's and Capcom vs. SNK 2's are the picture's size; Ikaruga's stands (480 x
     * 640): the band of its own recipe's. Voodoo Lights' is this repository's own (its textures are .3df
     * files, which the pictures do not read): its title screen on the Pinedra GPU, 800 x 600 */
    { "mvc2@thumb", SP_NONE, { { "", "mvc2.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    { "cvs2@thumb", SP_NONE, { { "", "cvs2.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    { "ikaruga@thumb", SP_NONE, { { "", "ikaruga.png", K_PIC, NULL, NULL, { 0.0f, 0.164f, 1.0f, 0.727f }, WHOLE,
                FIT_COVER } } },
    /* Under Defeat (hust's port): its title screen stands too (480 x 640), a 4:3 band around its logo. Its own
     * files give none (its title is in a .PVK, which the pictures do not read) */
    { "underdefeat@thumb", SP_NONE, { { "", "underdefeat.png", K_PIC, NULL, NULL, { 0.0f, 0.06f, 1.0f, 0.6225f }, WHOLE,
                FIT_COVER } } },
    /* Crazy Taxi (Pinedra's ports for the SPEC VR2 core): the arcade game's title screen, whole. The arcade's ROM
     * set gives none that is read here, and the Dreamcast's files are there only after the first start */
    { "crazytaxi@thumb", SP_NONE, { { "", "crazytaxi.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Maldita Castilla: the title in the game's Android build, the 4:3 part around it */
    { "maldita", SP_NONE, { { "mygame.apk", "assets/splash.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Cursed Castilla: the runner's file holds no picture and the game's data is not read here: the game's logo from
     * libretro-thumbnails (art_thumb), 500 x 300 on black, whole */
    { "cursedcastilla@thumb", SP_NONE, { { "", "cursedcastilla.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_CONTAIN } } },
    /* Donut Dodo: the game's icon, 256 x 256, whole. Its logo is a WebP in Godot's own texture file, which is not read
     * here */
    { "donutdodo", SP_NONE, { { "DonutDodo.pck", "Art/Icons/DonutDodo_Icon_256x256.png", K_PIC, NULL, NULL, WHOLE, WHOLE,
                FIT_CONTAIN } } },
    /* Cash Cow DX: the game's icon, 256 x 256, whole. The logo of its menu is a WebP in Godot's own texture file, which
     * is not read here */
    { "cashcowdx", SP_NONE, { { "CashCowDX.pck", "icons/cash_cow_icon_256x256_01.png", K_PIC, NULL, NULL, WHOLE, WHOLE,
                FIT_CONTAIN } } },
    /* Plants vs. Zombies: the picture its title screen has behind the logo, whole. The logo is in two files, its colours
     * and its transparency, which are not put together here */
    { "pvz", SP_NONE, { { "main.pak", "images/titlescreen.jpg", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    { "pilotwings64@thumb", SP_NONE, { { "", "pilotwings64.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Animal Crossing (kimchiman52's port): the title screen from libretro-thumbnails */
    { "animalcrossing@thumb", SP_NONE, { { "", "animalcrossing.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Touhou 6 and 7 (kimchiman52's ports): title.jpg, which the port's package installs beside the game */
    { "th06", SP_NONE, { { "", "title.jpg", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    { "th07", SP_NONE, { { "", "title.jpg", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Giga Wing 2 (Tourniquet's port for the SPEC VR2 core): its title screen, whole. The ROM set gives none that is
     * read here */
    { "gigawing2@thumb", SP_NONE, { { "", "gigawing2.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Zero Gunner 2 (Tourniquet's port for the SPEC VR2 core): as Giga Wing 2 */
    { "zerogunner2@thumb", SP_NONE, { { "", "zerogunner2.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* KOF Neowave (Tourniquet's port for the SPEC VR2 core): as Giga Wing 2 */
    { "kofneowave@thumb", SP_NONE, { { "", "kofneowave.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Chaos Field (hust's port for the SPEC VR2 core): its title screen, whole, as Crazy Taxi's */
    { "chaosfield@thumb", SP_NONE, { { "", "chaosfield.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Virtua Tennis 2 (Tourniquet's port for the SPEC VR2 core): as Giga Wing 2 */
    { "virtuatennis2@thumb", SP_NONE, { { "", "virtuatennis2.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Lumines and Lumines II: the games' boxes, libretro has no title pictures */
    { "lumines@thumb", SP_NONE, { { "", "lumines.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    { "lumines2@thumb", SP_NONE, { { "", "lumines2.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Virtua Fighter 4 FT (Tourniquet's port for the SPEC VR2 core): the game's box, libretro has no title picture */
    { "virtuafighter4@thumb", SP_NONE, { { "", "virtuafighter4.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Border Down (hust's port for the SPEC VR2 core): as Chaos Field */
    { "borderdown@thumb", SP_NONE, { { "", "borderdown.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* Power Stone 2 (kimchiman52's port for the SPEC VR2 core): the game's logo, from its web pages' title picture on
     * the disc (DPWWW/GIF/TITLE.GIF, 250 x 175, its "HOME PAGE" line below cut off), in the disc's files prepare.sh
     * takes out */
    { "powerstone2", SP_NONE, { { "", "data/DPWWW/GIF/TITLE.GIF", K_PIC, NULL, NULL, { 0.0f, 0.0f, 1.0f, 0.77f }, WHOLE,
                FIT_CONTAIN } } },
    /* Homeworld: one of the game's own screenshots, the Mothership with a fighter wing (Homeworld.big's
     * screenshots/r1mothership.jpg, 800 x 600, stored) */
    { "homeworld", SP_NONE, { { "Homeworld.big", "screenshots/r1mothership.jpg", K_PIC, NULL, NULL, WHOLE, WHOLE,
                FIT_STRETCH } } },
    /* the Homeworld Remastered Collection's classic game has no screenshots in its archive: the galaxy
     * map of a mission's loading screen (640 x 480, the map in its right panel), the last mission's
     * with the whole journey drawn in, or the one before where that one is packed */
    { "homeworld", SP_NONE, { { "Homeworld.big", "singleplayer/mission16/loading.jpg|singleplayer/mission15/loading.jpg|"
                "singleplayer/mission14/loading.jpg", K_PIC, NULL, NULL, { 0.36f, 0.275f, 0.935f, 0.685f }, WHOLE,
                FIT_COVER } } },
    { "voodoo-lights@thumb", SP_NONE, { { "", "voodoo-lights.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    { "sunstreak@thumb", SP_NONE, { { "", "sunstreak.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    { "darkforces", SP_NONE, { { "TEXTURES.GOB", "WAIT.BM", K_DF_WAIT, "DARK.GOB", "WAIT.PAL",
                                 WHOLE, WHOLE, FIT_STRETCH } } },
    { "mdk", SP_NONE, { { "", "MISC/MDKS_001.GIF", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    /* MDK's and Dark Forces' title screens from libretro-thumbnails, which go before the pictures above
     * (art_thumb_first: those are a credits screen and the "loading mission" screen). MDK's is 320 x 240, whole;
     * Dark Forces' 320 x 200, a 4:3 screen's as its own picture: stretched */
    { "mdk@thumb", SP_NONE, { { "", "mdk.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_COVER } } },
    { "darkforces@thumb", SP_NONE, { { "", "darkforces.png", K_PIC, NULL, NULL, WHOLE, WHOLE, FIT_STRETCH } } },
#ifdef PND_OVERLAY
#include "overlay/art_recipes.inc"
#endif
};
#define NRECIPES ((int)(sizeof RECIPES / sizeof RECIPES[0]))

static const recipe *recipe_of(const char *id)
{
    for (int i = 0; i < NRECIPES; i++)
        if (!strcmp(RECIPES[i].id, id))
            return &RECIPES[i];
    return NULL;
}

int art_known(const char *id) { return recipe_of(id) != NULL; }

/* where libretro-thumbnails keeps a game's title screen (its own name for the arcade set Pinedra Collection
 * installs), NULL none: the games whose own files may give no picture (gibletto's ports with their arcade
 * version alone, Ikaruga before its first start, Under Defeat, Animal Crossing, Cursed Castilla, whose logo it
 * is), and MDK and Dark Forces
 * (art_thumb_first). Voodoo Lights': this repository's ports/voodoo-lights/title.png, as no file of the game
 * gives one, and Sunstreak's ports/sunstreak/title.png, which its author made for it */
const char *art_thumb(const char *id)
{
    static const struct { const char *id, *url; } T[] = {
        { "mvc2", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                  "Marvel%20Vs.%20Capcom%202_%20New%20Age%20of%20Heroes%20%28Export%2C%20Korea%2C%20Rev%20A%29.png" },
        { "cvs2", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                  "Capcom%20Vs.%20SNK%202_%20Mark%20Of%20The%20Millennium%202001%20%28USA%29%20%28GDL-0008%29.png" },
        { "ikaruga", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                     "Ikaruga%20%28GDL-0010%29.png" },
        { "underdefeat", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                         "Under%20Defeat%20%28Japan%29%20%28GDL-0035%29.png" },
        { "voodoo-lights", "https://raw.githubusercontent.com/pinedra-collection/collection/main/ports/voodoo-lights/"
                           "title.png" },
        { "sunstreak", "https://raw.githubusercontent.com/pinedra-collection/collection/main/ports/sunstreak/title.png" },
        { "crazytaxi", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                       "Crazy%20Taxi.png" },
        { "pilotwings64", "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Nintendo_64/master/"
                          "Named_Titles/Pilotwings%2064%20%28USA%29.png" },
        { "animalcrossing", "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_GameCube/master/"
                            "Named_Titles/Animal%20Crossing%20%28USA%29.png" },
        { "gigawing2", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                       "Giga%20Wing%202.png" },
        { "zerogunner2", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                         "Zero%20Gunner%202.png" },
        { "kofneowave", "https://raw.githubusercontent.com/libretro-thumbnails/Atomiswave/master/Named_Titles/"
                        "The%20King%20of%20Fighters%20Neowave.png" },
        { "chaosfield", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                        "Chaos%20Field%20%28Japan%29%20%28GDL-0025%29.png" },
        { "mdk", "https://raw.githubusercontent.com/libretro-thumbnails/DOS/master/Named_Titles/MDK.png" },
        { "darkforces", "https://raw.githubusercontent.com/libretro-thumbnails/DOS/master/Named_Titles/"
                        "Star%20Wars_%20Dark%20Forces.png" },
        { "virtuatennis2", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                           "Virtua%20Tennis%202%20_%20Power%20Smash%202%20%28Rev%20A%29%20%28GDS-0015A%29.png" },
        { "lumines", "https://raw.githubusercontent.com/libretro-thumbnails/Sony_-_PlayStation_Portable/master/"
                     "Named_Boxarts/Lumines%20%28USA%29%20%28v1.01%29.png" },
        { "lumines2", "https://raw.githubusercontent.com/libretro-thumbnails/Sony_-_PlayStation_Portable/master/"
                      "Named_Boxarts/Lumines%20II%20%28USA%29.png" },
        { "virtuafighter4", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Boxarts/"
                            "Virtua%20Fighter%204_%20Final%20Tuned%20%28Ver.%20B%29%20%28GDS-0036F%29.png" },
        { "borderdown", "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Naomi/main/Named_Titles/"
                        "Border%20Down%20%28Rev%20A%29%20%28GDL-0023A%29.png" },
        { "cursedcastilla", "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Nintendo_3DS/master/"
                            "Named_Boxarts/Cursed%20Castilla%20EX%20%28USA%29.png" },
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++)
        if (!strcmp(T[i].id, id))
            return T[i].url;
    return NULL;
}

/* a game whose title screen (art_thumb) goes before the picture from its own files: MDK and Dark Forces, whose
 * own files give a credits screen and the "loading mission" screen and no title screen that is read here. Their
 * own picture stays for a MiSTer that cannot download the title screen */
int art_thumb_first(const char *id)
{
    return !strcmp(id, "mdk") || !strcmp(id, "darkforces");
}

static int layer_draw(const char *dir, const layer *l, uint8_t *rgba)
{
    size_t n, pn = 0;
    char where[256];
    uint8_t *b = find_entry(dir, l->arch, l->entry, &n, where, sizeof where), *pal = NULL;
    if (!b)
        return 0;
    if (l->pal) {
        pal = l->pal_arch ? find_entry(dir, l->pal_arch, l->pal, &pn, NULL, 0) : find_entry(dir, where, l->pal, &pn, NULL, 0);
        if (pal && pn < 768) {
            free(pal);
            pal = NULL;
        }
    }
    img m = { 0 };
    int ok;
    if (l->kind == K_DOOMPIC || l->kind == K_DOOMLOGO)
        ok = doompic_decode(b, n, pal, &m, l->kind == K_DOOMLOGO);
    else if (l->kind == K_DF_WAIT)
        ok = df_wait_decode(b, n, pal, &m);
    else if (l->kind == K_RAW320)
        ok = raw320_decode(b, n, pal, &m);
    else if (l->kind == K_ABUSE)
        ok = abuse_decode(b, n, &m);
    else if (l->kind == K_GLXS)
        ok = glxs_decode(b, n, &m);
    else {
        /* by the name the entry was asked for: the first of the list that matches its kind is enough
         * (alternatives share one) */
        const char *e = l->entry;
        ok = ends(strchr(e, '|') ? "" : e, ".lmp") ? lmp_decode(b, n, pal, &m)
             : pcx_decode(b, n, &m) || OVERLAY_DECODE(b, n, &m) || pvr_decode(b, n, &m) ||
               std_decode(b, n, &m);
    }
    if (ok && (l->fit & FIT_OPAQUE))
        for (size_t i = 0; i < (size_t)m.w * m.h; i++)
            m.px[4 * i + 3] = 255;
    if (ok)
        place(rgba, &m, l->src, l->dst, l->fit & ~FIT_OPAQUE);
    free(m.px);
    free(pal);
    free(b);
    return ok;
}

static int art_make1(const char *dir, const recipe *r, uint8_t *rgba);

/* the game's recipes in their order (RECIPES: a second entry of an id when the first makes nothing) */
int art_make(const char *dir, const char *id, uint8_t *rgba)
{
    for (int k = 0; k < NRECIPES; k++)
        if (!strcmp(RECIPES[k].id, id) && art_make1(dir, &RECIPES[k], rgba))
            return 1;
    return 0;
}

static int art_make1(const char *dir, const recipe *r, uint8_t *rgba)
{
    for (int i = 0; i < ART_W * ART_H; i++)
        rgba[4 * i] = rgba[4 * i + 1] = rgba[4 * i + 2] = 0, rgba[4 * i + 3] = 255;
    if (r->special == SP_DUKE)
        return duke_title(dir, r->l[0].arch, rgba);
    /* Alternatives: draw only the first layer that gives a picture. */
    if (r->special == SP_FIRST) {
        for (int i = 0; i < 3 && r->l[i].arch; i++)
            if (layer_draw(dir, &r->l[i], rgba))
                return 1;
        return 0;
    }
#ifdef PND_OVERLAY
#include "overlay/art_make.inc"
#endif
    /* the first layer makes the picture; the others are drawn over it where found */
    if (!layer_draw(dir, &r->l[0], rgba))
        return 0;
    for (int i = 1; i < 3 && r->l[i].arch; i++)
        layer_draw(dir, &r->l[i], rgba);
    return 1;
}

/* ---- kept on the card ------------------------------------------------------------------------- */

/* what a picture is made from: every file its recipe may read, with its size and time (a game's
 * files replaced or added make it again) */
static void key_add(char *key, size_t n, const char *dir, const char *rel)
{
    char p[1300];
    struct stat st;
    size_t k = strlen(key);
    if (k < n && ((find_ci(dir, rel, p, sizeof p) && stat(p, &st) == 0) ||
                  (alt_dir && find_ci(alt_dir, rel, p, sizeof p) && stat(p, &st) == 0)))
        snprintf(key + k, n - k, " %s:%lld:%lld", rel, (long long)st.st_size, (long long)st.st_mtime);
}

static void key_alts(char *key, size_t n, const char *dir, const char *list)
{
    char l[512];
    snprintf(l, sizeof l, "%s", list);
    for (char *sv, *a = strtok_r(l, "|", &sv); a; a = strtok_r(NULL, "|", &sv))
        key_add(key, n, dir, a);
}

/* the key; "" when none of the files is there */
static void art_key(const char *dir, const recipe *r, char *key, size_t n)
{
    key[0] = 0;
#ifdef PND_OVERLAY
#include "overlay/art_key.inc"
#endif
    if (r->special == SP_DUKE) {
        key_alts(key, n, dir, r->l[0].arch);
        /* Replace pictures made with the gameplay palette without expiring other games. */
        size_t k = strlen(key);
        if (k && k < n)
            snprintf(key + k, n - k, " TITLEPAL");
    } else {
        for (int i = 0; i < 3 && r->l[i].arch; i++) {
            size_t before = strlen(key);
            key_alts(key, n, dir, r->l[i].arch[0] ? r->l[i].arch : r->l[i].entry);
            if (i == 0 && r->special != SP_FIRST && strlen(key) == before)
                return;             /* the picture's own file is not there */
            if (r->l[i].pal_arch)
                key_alts(key, n, dir, r->l[i].pal_arch);
        }
    }
}

typedef struct { uint8_t *b; size_t n, cap; } membuf;

static void mem_put(void *ctx, void *data, int size)
{
    membuf *m = ctx;
    if (m->n + (size_t)size > m->cap) {
        size_t cap = (m->cap ? m->cap * 2 : 65536) + (size_t)size;
        uint8_t *b = realloc(m->b, cap);
        if (!b)
            return;
        m->b = b, m->cap = cap;
    }
    memcpy(m->b + m->n, data, (size_t)size);
    m->n += (size_t)size;
}

int art_png(const char *path, const uint8_t *rgba)
{
    uint8_t *rgb = malloc((size_t)ART_W * ART_H * 3);
    if (!rgb)
        return 0;
    for (size_t i = 0; i < (size_t)ART_W * ART_H; i++)
        rgb[3 * i] = rgba[4 * i], rgb[3 * i + 1] = rgba[4 * i + 1], rgb[3 * i + 2] = rgba[4 * i + 2];
    membuf m = { 0 };
    int ok = stbi_write_png_to_func(mem_put, &m, ART_W, ART_H, 3, rgb, ART_W * 3) && m.b;
    free(rgb);
    if (ok) {
        char tmp[1400];
        snprintf(tmp, sizeof tmp, "%s.new", path);
        FILE *f = fopen(tmp, "wb");
        ok = f != NULL;
        if (f) {
            ok = fwrite(m.b, 1, m.n, f) == m.n;
            ok = fclose(f) == 0 && ok;
            if (!ok || rename(tmp, path) != 0) {
                unlink(tmp);
                ok = 0;
            }
        }
    }
    free(m.b);
    return ok;
}

int art_kept(const char *cache, const char *dir, const char *alt, const char *id, uint64_t *hash)
{
    const recipe *r = recipe_of(id);
    char key[2048], line[2200], path[1100];
    if (!r)
        return 0;
    alt_dir = alt;
    art_key(dir, r, key, sizeof key);
    alt_dir = NULL;
    if (!key[0])
        return 0;
    snprintf(line, sizeof line, "PNDART %d%s\n", ART_VERSION, key);
    snprintf(path, sizeof path, "%s/%s.art", cache, id);
    size_t n, ln = strlen(line);
    uint8_t *b = file_all(path, &n);
    int ok = b && n > ln && !memcmp(b, line, ln);
    if (ok) {
        uint64_t h = 1469598103934665603ull;
        for (size_t i = 0; i < n; i++)
            h = (h ^ b[i]) * 1099511628211ull;
        *hash = h ? h : 1;
    }
    free(b);
    return ok;
}

int art_get2(const char *cache, const char *dir, const char *alt, const char *id, uint8_t *rgba)
{
    alt_dir = alt;
    int r = art_get(cache, dir, id, rgba);
    alt_dir = NULL;
    return r;
}

int art_get(const char *cache, const char *dir, const char *id, uint8_t *rgba)
{
    const recipe *r = recipe_of(id);
    char key[2048], line[2200], path[1100], tmp[1200];
    if (!r)
        return 0;
    art_key(dir, r, key, sizeof key);
    if (!key[0])
        return 0;
    snprintf(line, sizeof line, "PNDART %d%s\n", ART_VERSION, key);
    snprintf(path, sizeof path, "%s/%s.art", cache, id);
    /* kept: the key's line, then the picture as a JPEG (quality 95: stb keeps the colours at full resolution above
     * 90, and halves them at 90 and below, which blurred red and yellow edges; version 2 of the files) */
    size_t n;
    uint8_t *b = file_all(path, &n);
    size_t ln = strlen(line);
    if (b && n > ln && !memcmp(b, line, ln)) {
        int w, h, c;
        uint8_t *p = stbi_load_from_memory(b + ln, (int)(n - ln), &w, &h, &c, 4);
        free(b);
        if (p && w == ART_W && h == ART_H) {
            memcpy(rgba, p, (size_t)ART_W * ART_H * 4);
            free(p);
            return 1;
        }
        free(p);
    } else
        free(b);
    if (!art_make(dir, id, rgba))
        return 0;
    /* keep it (a folder that cannot be made, a full card: made again next time) */
    membuf m = { 0 };
    mem_put(&m, line, (int)ln);
    mkdir(cache, 0755);
    if (stbi_write_jpg_to_func(mem_put, &m, ART_W, ART_H, 4, rgba, 95) && m.b) {
        snprintf(tmp, sizeof tmp, "%s.new", path);
        FILE *f = fopen(tmp, "wb");
        if (f) {
            int ok = fwrite(m.b, 1, m.n, f) == m.n;
            ok = fclose(f) == 0 && ok;
            if (!ok || rename(tmp, path) != 0)
                unlink(tmp);
        }
    }
    free(m.b);
    return 1;
}
