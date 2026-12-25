/* gdrom.c - a Dreamcast GD-ROM's files (gdrom.h), for gibletto's ports of NAOMI games (Pinedra
 * Collection 0.21.0): the player's own disc, as his launchers take it, in games/DIR/disc.
 *
 * A GD-ROM's files are in its high-density area, an ISO 9660 file system whose sectors are numbered
 * from 45000 on (the area's first sector is LBA 45000; the directories name absolute LBAs). Its
 * images: a .cue sheet or a .gdi list naming the area's first data track (track 3, a file of raw
 * 2352-byte sectors, each a mode 1 sector's 16 bytes of sync and header before its 2048 of data, or
 * of 2048-byte sectors), an .iso of that track, or the disc's files copied out (1ST_READ.BIN beside
 * the rest). An .iso can also be a file system made anew from the files, numbered from 0 (a Capcom vs.
 * SNK 2 download: its top folder at 261): its top folder's place tells. A .chd is compressed
 * (MAME's format) and not read here. Read-only, nothing is cached:
 * a file's sectors are read when asked for. */
#define _GNU_SOURCE
#include <dirent.h>
#include <fnmatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "gdrom.h"

/* the paths are joined into buffers of the card's paths' size: far below them */
#pragma GCC diagnostic ignored "-Wformat-truncation"

#define GD_BASE 45000                   /* the high-density area's first sector */

struct gd {
    FILE *f;                            /* the area's first data track; NULL: the disc's files */
    int sec;                            /* its sectors' size, 2352 or 2048 */
    long long toff;                     /* where the track starts in its file (a .cue of one file) */
    uint32_t base;                      /* its first sector's number: GD_BASE, or 0 (an .iso made anew) */
    char dir[600];                      /* the disc's folder */
    uint32_t root_lba, root_size;       /* the file system's top folder */
};

static int sector(gd *g, uint32_t lba, uint8_t *out)
{
    if (lba < g->base)
        return 0;
    long long off = g->toff + (long long)(lba - g->base) * g->sec + (g->sec == 2352 ? 16 : 0);
    return fseeko(g->f, off, SEEK_SET) == 0 && fread(out, 1, 2048, g->f) == 2048;
}

/* a name in DIR in any case into OUT (DIR/name); 1 when there */
static int find_ci(const char *dir, const char *name, char *out, size_t n)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    struct dirent *e;
    int r = 0;
    while (!r && (e = readdir(d)))
        if (!strcasecmp(e->d_name, name))
            r = snprintf(out, n, "%s/%s", dir, e->d_name) < (int)n;
    closedir(d);
    return r;
}

/* the first file in DIR whose name ends in SUF (any case) into OUT */
static int find_suffix(const char *dir, const char *suf, char *out, size_t n)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    struct dirent *e;
    int r = 0;
    size_t sl = strlen(suf);
    while (!r && (e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (l > sl && !strcasecmp(e->d_name + l - sl, suf) && e->d_name[0] != '.')
            r = snprintf(out, n, "%s/%s", dir, e->d_name) < (int)n;
    }
    closedir(d);
    return r;
}

/* a .gdi's track at LBA 45000: "N LBA TYPE SECTORSIZE FILE OFFSET" (FILE quoted when it has spaces) */
static int open_gdi(gd *g, const char *gdi)
{
    FILE *f = fopen(gdi, "r");
    char line[700];
    int ok = 0;
    while (f && !ok && fgets(line, sizeof line, f)) {
        int n, type, ss;
        unsigned lba;
        char name[600] = "";
        const char *p = line;
        if (sscanf(p, "%d %u %d %d", &n, &lba, &type, &ss) != 4 || lba != GD_BASE || type != 4)
            continue;
        for (int k = 0; k < 4; k++) {           /* past the four numbers */
            while (*p == ' ' || *p == '\t')
                p++;
            while (*p && *p != ' ' && *p != '\t')
                p++;
        }
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '"') {
            const char *q = strchr(p + 1, '"');
            if (q)
                snprintf(name, sizeof name, "%.*s", (int)(q - p - 1), p + 1);
        } else
            sscanf(p, "%599s", name);
        char path[1300];
        if (name[0] && (ss == 2352 || ss == 2048) && find_ci(g->dir, name, path, sizeof path) &&
            (g->f = fopen(path, "rb")) != NULL)
            g->sec = ss, g->toff = 0, ok = 1;
    }
    if (f)
        fclose(f);
    return ok;
}

/* a .cue sheet's track 3: its FILE, MODE1/2352 or MODE1/2048, its INDEX 01 (MM:SS:FF) in the file */
static int open_cue(gd *g, const char *cue)
{
    FILE *f = fopen(cue, "r");
    char line[700], file[600] = "";
    int track = 0, ss = 0, ok = 0;
    while (f && !ok && fgets(line, sizeof line, f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t')
            p++;
        if (!strncasecmp(p, "FILE ", 5)) {
            char *q = strchr(p, '"'), *e = q ? strchr(q + 1, '"') : NULL;
            if (q && e)
                snprintf(file, sizeof file, "%.*s", (int)(e - q - 1), q + 1);
            else
                sscanf(p + 5, "%599s", file);
        } else if (!strncasecmp(p, "TRACK ", 6)) {
            char mode[32] = "";
            if (sscanf(p + 6, "%d %31s", &track, mode) != 2)
                track = 0;
            ss = !strcasecmp(mode, "MODE1/2352") ? 2352 : !strcasecmp(mode, "MODE1/2048") ? 2048 : 0;
        } else if (!strncasecmp(p, "INDEX 01", 8) && track == 3 && ss) {
            int m, s, fr;
            char path[1300];
            if (sscanf(p + 8, "%d:%d:%d", &m, &s, &fr) == 3 && find_ci(g->dir, file, path, sizeof path) &&
                (g->f = fopen(path, "rb")) != NULL)
                g->sec = ss, g->toff = ((long long)m * 60 * 75 + s * 75 + fr) * ss, ok = 1;
        }
    }
    if (f)
        fclose(f);
    return ok;
}

gd *gd_open(const char *dir)
{
    gd *g = calloc(1, sizeof *g);
    if (!g)
        return NULL;
    snprintf(g->dir, sizeof g->dir, "%s", dir);
    g->base = GD_BASE;
    char p[1300];
    int ok = (find_suffix(dir, ".gdi", p, sizeof p) && open_gdi(g, p)) ||
             (find_suffix(dir, ".cue", p, sizeof p) && open_cue(g, p));
    if (!ok && find_suffix(dir, ".iso", p, sizeof p) && (g->f = fopen(p, "rb")) != NULL)
        g->sec = 2048, ok = 1;
    if (ok) {
        uint8_t pvd[2048];
        if (!sector(g, GD_BASE + 16, pvd) || pvd[0] != 1 || memcmp(pvd + 1, "CD001", 5)) {
            gd_close(g);
            return NULL;
        }
        memcpy(&g->root_lba, pvd + 156 + 2, 4);         /* (both little-endian, as the ARM) */
        memcpy(&g->root_size, pvd + 156 + 10, 4);
        if (g->root_lba < GD_BASE)
            g->base = 0;                /* an .iso made anew from the files: numbered from 0 */
        return g;
    }
    if (find_ci(dir, "1ST_READ.BIN", p, sizeof p))
        return g;                       /* the disc's files */
    free(g);
    return NULL;
}

gd *gd_files(const char *dir)
{
    struct stat st;
    if (stat(dir, &st) || !S_ISDIR(st.st_mode))
        return NULL;
    gd *g = calloc(1, sizeof *g);
    if (!g)
        return NULL;
    snprintf(g->dir, sizeof g->dir, "%s", dir);
    g->base = GD_BASE;
    return g;
}

void gd_close(gd *g)
{
    if (!g)
        return;
    if (g->f)
        fclose(g->f);
    free(g);
}

/* the entries of the folder at LBA (SIZE bytes): CB for each, until it returns 1; 1 then */
static int dir_walk(gd *g, uint32_t lba, uint32_t size, int (*cb)(const char *name, int isdir, uint32_t lba,
                                                                   uint32_t size, void *ctx), void *ctx)
{
    uint8_t s[2048];
    for (uint32_t done = 0; done < size; done += 2048) {
        if (!sector(g, lba + done / 2048, s))
            return 0;
        for (int i = 0; i < 2048 && s[i];) {
            int n = s[i], nl = s[i + 32];
            if (n < 34 || i + n > 2048)
                break;
            char name[256];
            if (nl > 0 && !(nl == 1 && (s[i + 33] == 0 || s[i + 33] == 1))) {
                snprintf(name, sizeof name, "%.*s", nl, (const char *)s + i + 33);
                char *semi = strchr(name, ';');
                if (semi)
                    *semi = 0;
                size_t l = strlen(name);
                if (l && name[l - 1] == '.')
                    name[l - 1] = 0;
                uint32_t el, es;
                memcpy(&el, s + i + 2, 4);
                memcpy(&es, s + i + 10, 4);
                if (cb(name, s[i + 25] & 2, el, es, ctx))
                    return 1;
            }
            i += n;
        }
    }
    return 0;
}

typedef struct { const char *want; int isdir; uint32_t lba, size; int found; } look;

static int look_cb(const char *name, int isdir, uint32_t lba, uint32_t size, void *ctx)
{
    look *l = ctx;
    if (strcasecmp(name, l->want))
        return 0;
    l->isdir = isdir, l->lba = lba, l->size = size, l->found = 1;
    return 1;
}

/* the folder or file PATH ("" the top) in the image */
static int image_find(gd *g, const char *path, int *isdir, uint32_t *lba, uint32_t *size)
{
    char p[600];
    snprintf(p, sizeof p, "%s", path);
    uint32_t cl = g->root_lba, cs = g->root_size;
    int cd = 1;
    char *save;
    for (char *t = strtok_r(p, "/", &save); t; t = strtok_r(NULL, "/", &save)) {
        if (!cd)
            return 0;
        look l = { t, 0, 0, 0, 0 };
        if (!dir_walk(g, cl, cs, look_cb, &l) || !l.found)
            return 0;
        cl = l.lba, cs = l.size, cd = l.isdir;
    }
    *isdir = cd, *lba = cl, *size = cs;
    return 1;
}

/* the folder or file PATH below the disc's folder, each name in any case */
static int loose_find(gd *g, const char *path, char *out, size_t n)
{
    char p[600], cur[1300];
    snprintf(p, sizeof p, "%s", path);
    snprintf(cur, sizeof cur, "%s", g->dir);
    char *save;
    for (char *t = strtok_r(p, "/", &save); t; t = strtok_r(NULL, "/", &save)) {
        char next[1300];
        if (!find_ci(cur, t, next, sizeof next))
            return 0;
        snprintf(cur, sizeof cur, "%s", next);
    }
    return snprintf(out, n, "%s", cur) < (int)n;
}

int gd_find(gd *g, const char *path, gd_file *f)
{
    memset(f, 0, sizeof *f);
    if (!g->f) {
        struct stat st;
        if (!loose_find(g, path, f->path, sizeof f->path) || stat(f->path, &st) != 0 || !S_ISREG(st.st_mode))
            return 0;
        f->size = (uint32_t)st.st_size;
        return 1;
    }
    int isdir;
    return image_find(g, path, &isdir, &f->lba, &f->size) && !isdir;
}

size_t gd_read(gd *g, const gd_file *f, uint64_t off, void *buf, size_t n)
{
    if (off >= f->size)
        return 0;
    if (n > f->size - off)
        n = (size_t)(f->size - off);
    if (!g->f) {
        FILE *h = fopen(f->path, "rb");
        size_t r = h && fseeko(h, (off_t)off, SEEK_SET) == 0 ? fread(buf, 1, n, h) : 0;
        if (h)
            fclose(h);
        return r;
    }
    size_t done = 0;
    uint8_t s[2048];
    while (done < n) {
        uint64_t at = off + done;
        if (!sector(g, f->lba + (uint32_t)(at / 2048), s))
            break;
        size_t k = 2048 - at % 2048;
        if (k > n - done)
            k = n - done;
        memcpy((uint8_t *)buf + done, s + at % 2048, k);
        done += k;
    }
    return done;
}

uint8_t *gd_load(gd *g, const char *path, size_t *n)
{
    gd_file f;
    if (!gd_find(g, path, &f) || f.size > (64u << 20))
        return NULL;
    uint8_t *b = malloc(f.size ? f.size : 1);
    if (b && gd_read(g, &f, 0, b, f.size) != f.size) {
        free(b);
        b = NULL;
    }
    if (b)
        *n = f.size;
    return b;
}

typedef struct {
    gd *g;
    const char *pat, *dir;
    void (*cb)(const char *, const gd_file *, void *);
    void *ctx;
    int n;
} each;

static int each_cb(const char *name, int isdir, uint32_t lba, uint32_t size, void *ctx)
{
    each *e = ctx;
    if (isdir || fnmatch(e->pat, name, FNM_CASEFOLD))
        return 0;
    gd_file f = { lba, size, "" };
    e->cb(name, &f, e->ctx);
    e->n++;
    return 0;
}

static int name_cmp(const void *a, const void *b) { return strcasecmp(*(char *const *)a, *(char *const *)b); }

int gd_each(gd *g, const char *dir, const char *pat, void (*cb)(const char *name, const gd_file *f, void *ctx),
            void *ctx)
{
    each e = { g, pat, dir, cb, ctx, 0 };
    if (g->f) {
        int isdir;
        uint32_t lba, size;
        if (image_find(g, dir, &isdir, &lba, &size) && isdir)
            dir_walk(g, lba, size, each_cb, &e);
        return e.n;
    }
    /* the disc's files: in name order (a folder's order is the file system's) */
    char d[1300];
    if (!loose_find(g, dir, d, sizeof d))
        return 0;
    DIR *dd = opendir(d);
    char **names = NULL;
    int nn = 0;
    struct dirent *de;
    while (dd && (de = readdir(dd)))
        if (de->d_name[0] != '.' && !fnmatch(pat, de->d_name, FNM_CASEFOLD)) {
            names = realloc(names, (size_t)(nn + 1) * sizeof *names);
            names[nn++] = strdup(de->d_name);
        }
    if (dd)
        closedir(dd);
    if (nn)
        qsort(names, (size_t)nn, sizeof *names, name_cmp);
    for (int i = 0; i < nn; i++) {
        gd_file f = { 0, 0, "" };
        struct stat st;
        snprintf(f.path, sizeof f.path, "%s/%s", d, names[i]);
        if (stat(f.path, &st) == 0 && S_ISREG(st.st_mode)) {
            f.size = (uint32_t)st.st_size;
            cb(names[i], &f, ctx);
            e.n++;
        }
        free(names[i]);
    }
    free(names);
    return e.n;
}
