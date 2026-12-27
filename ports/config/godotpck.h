/* godotpck.h - a Godot game's music for music.c (Donut Dodo, Cash Cow DX): the Ogg Vorbis pieces inside the
 * game's .pck, which holds no .ogg file but what the engine's import made of each.
 *
 * The .pck: "GDPC", the format, the engine's version (three numbers). Format 1 (Godot 3) then has 64 bytes unused,
 * format 2 (Godot 4) the flags (1: the directory is encrypted), where the files start (8 bytes) and the 64 unused.
 * The count follows, then an entry each: its name's length, the name ("res://.import/NAME.ogg-HASH.oggstr", zeros
 * after it), its place (in format 2 from the files' start) and its size (8 bytes each), an MD5 and in format 2 its
 * flags (1: encrypted).
 *
 * Godot 3's .oggstr is a resource ("RSRC") that holds the .ogg file whole, as a byte array: its length in four
 * bytes, then the file. It is found by its first page's "OggS" among the resource's first bytes.
 *
 * Godot 4's .oggvorbisstr holds no Ogg file: the import took the Vorbis packets out of their pages. The resource
 * ("RSRC"): whether its numbers are big-endian and its reals 64 bits wide, the engine's version (two numbers), the
 * format's, the type's name (a string: its length, then its bytes with a zero), 8 bytes, the flags (2: the entries
 * of other files carry an ID, 8: a class's name follows the next 8 bytes), 8 bytes and 11 words unused. Then the
 * names (a count, a string each), the entries of other files (a count, a type and a path each, an ID with flag 2)
 * and the resources inside (a count, a path and a place each). At its place a resource: its type's name, a count
 * of properties, each a name's number and a value. A value is a kind's number and its bytes: 30 an array (a count,
 * the values), 31 a byte array (a length, the bytes, filled up to four), 48 an array of 64-bit numbers. The piece
 * is the "OggPacketSequence": packet_data, an array of pages, each an array of the packets that ended in it, and
 * granule_positions, each page's position in samples.
 *
 * gdp_ogg makes an Ogg file of them again: each page's packets in a page of their own (a packet in segments of 255
 * bytes and a shorter last one, 255 segments a page at most, what does not fit goes on in the next page), with the
 * page's position, Ogg's checksum (a CRC-32 with the polynomial 0x04c11db7, not reflected, from 0), the first page
 * marked as the first and the last as the last. The first page comes out as Vorbis asks for it, the identification
 * packet alone, because the import kept the pages apart.
 *
 * Needs rd32 (music.c). */
#ifndef PND_GODOTPCK_H
#define PND_GODOTPCK_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef GDP_MIN
#define GDP_MIN 32768                   /* shorter pieces are a game's sounds (music.c's MIN_AUDIO) */
#endif

typedef struct {
    char name[64];                      /* the piece's own name: "construction_site_loop" */
    unsigned long off;                  /* its bytes in the .pck: Godot 3's the Ogg file, Godot 4's the resource */
    unsigned len;
    int v4;                             /* Godot 4's: an Ogg file once gdp_ogg has made one of it */
} gdp_piece;

/* the Ogg Vorbis pieces of the .pck F, each given to FOUND; their number, -1 when F is no .pck read here */
static int gdp_scan(FILE *f, void (*found)(const gdp_piece *, void *), void *ctx)
{
    uint8_t h[100], e[36], b[1024];
    char nm[1024];
    if (fseek(f, 0, SEEK_END) != 0)
        return -1;
    long fsz = ftell(f);
    if (fsz < 88 || fseek(f, 0, SEEK_SET) != 0 || fread(h, 1, 88, f) != 88 || memcmp(h, "GDPC", 4))
        return -1;
    unsigned fmt = rd32(h + 4), cnt = rd32(h + 84);
    uint64_t base = 0;
    if (fmt == 2) {
        if (fread(h + 88, 1, 12, f) != 12 || (rd32(h + 20) & 1))
            return -1;
        base = rd32(h + 24) | (uint64_t)rd32(h + 28) << 32, cnt = rd32(h + 96);
    } else if (fmt != 1)
        return -1;
    const char *end = fmt == 2 ? ".oggvorbisstr" : ".oggstr";
    size_t el = strlen(end), en = fmt == 2 ? 36 : 32;
    long dir = ftell(f);
    int n = 0;
    for (; cnt; cnt--) {
        unsigned nl;
        if (fseek(f, dir, SEEK_SET) != 0 || fread(e, 1, 4, f) != 4 || (nl = rd32(e)) >= sizeof nm ||
            fread(nm, 1, nl, f) != nl || fread(e, 1, en, f) != en)
            break;
        dir = ftell(f);
        nm[nl] = 0;
        nl = (unsigned)strlen(nm);
        uint64_t off = base + (rd32(e) | (uint64_t)rd32(e + 4) << 32), len = rd32(e + 8) | (uint64_t)rd32(e + 12) << 32;
        if (nl <= el || strcmp(nm + nl - el, end) || (en == 36 && (rd32(e + 32) & 1)) || len < GDP_MIN ||
            len > (64u << 20) || off > 0x7fffffffu - len || off + len > (uint64_t)fsz)
            continue;
        size_t bn = len < sizeof b ? (size_t)len : sizeof b;
        if (fseek(f, (long)off, SEEK_SET) != 0 || fread(b, 1, bn, f) != bn || memcmp(b, "RSRC", 4))
            continue;
        gdp_piece p = { .off = (unsigned long)off, .len = (unsigned)len, .v4 = fmt == 2 };
        if (fmt == 1) {
            /* the .ogg file: after its length, from its first page */
            size_t o = 8;
            while (o + 4 <= bn && memcmp(b + o, "OggS", 4))
                o++;
            unsigned ol;
            if (o + 4 > bn || (ol = rd32(b + o - 4)) < GDP_MIN || ol > len - o)
                continue;
            p.off += o, p.len = ol;
        }
        /* its own name: the file's that was imported, without the folders, ".ogg" and what the import put after */
        const char *s = strrchr(nm, '/'), *dot;
        s = s ? s + 1 : nm;
        if (!(dot = strstr(s, ".ogg")))
            dot = s + strlen(s);
        snprintf(p.name, sizeof p.name, "%.*s", (int)(dot - s), s);
        found(&p, ctx);
        n++;
    }
    return n;
}

/* ---- a Godot 4 resource's packets as an Ogg file ---- */

typedef struct {
    const uint8_t *d;
    size_t n, p;
    int bad;                            /* read past the end, or a value of a kind not read here */
} gdp_rd;

static uint32_t gdp_u32(gdp_rd *r)
{
    if (r->bad || r->n - r->p < 4) {
        r->bad = 1;
        return 0;
    }
    r->p += 4;
    return rd32(r->d + r->p - 4);
}

static void gdp_skip(gdp_rd *r, uint64_t k)
{
    if (r->bad || k > r->n - r->p)
        r->bad = 1;
    else
        r->p += (size_t)k;
}

/* steps over a string; whether it is S */
static int gdp_str(gdp_rd *r, const char *s)
{
    uint32_t l = gdp_u32(r);
    size_t at = r->p, sl = s ? strlen(s) : 0;
    gdp_skip(r, l);
    return s && !r->bad && (l == sl || (l == sl + 1 && !r->d[at + sl])) && !memcmp(r->d + at, s, sl);
}

/* steps over a value */
static void gdp_value(gdp_rd *r, int depth)
{
    uint32_t c;
    switch (gdp_u32(r)) {
    case 1:                             /* nothing */
        break;
    case 2: case 3: case 4:             /* yes or no, a number, a real */
        gdp_skip(r, 4);
        break;
    case 40: case 41:                   /* the same in 64 bits */
        gdp_skip(r, 8);
        break;
    case 5: case 44:                    /* a string, a name */
        gdp_str(r, NULL);
        break;
    case 24:                            /* an object: none, another file's (a type and a path), one inside or
                                         * another file's by its number */
        c = gdp_u32(r);
        if (c == 1)
            gdp_str(r, NULL), gdp_str(r, NULL);
        else if (c == 2 || c == 3)
            gdp_skip(r, 4);
        else if (c)
            r->bad = 1;
        break;
    case 30:                            /* an array (the count's top bit says it is shared) */
        c = gdp_u32(r) & 0x7fffffffu;
        if (depth > 3)
            r->bad = 1;
        while (c-- && !r->bad)
            gdp_value(r, depth + 1);
        break;
    case 31:                            /* bytes, filled up to four */
        c = gdp_u32(r);
        gdp_skip(r, ((uint64_t)c + 3) & ~(uint64_t)3);
        break;
    case 32:                            /* 32-bit numbers */
        c = gdp_u32(r);
        gdp_skip(r, (uint64_t)c * 4);
        break;
    case 48:                            /* 64-bit numbers */
        c = gdp_u32(r);
        gdp_skip(r, (uint64_t)c * 8);
        break;
    default:
        r->bad = 1;
    }
}

typedef struct {
    uint8_t *d;
    size_t n, cap, last;                /* (last: where the latest page starts) */
    uint32_t seq;
    int bad;
} gdp_out;

static uint32_t gdp_crc(const uint8_t *p, size_t n)
{
    static uint32_t tab[256];
    if (!tab[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i << 24;
            for (int k = 0; k < 8; k++)
                c = c & 0x80000000u ? c << 1 ^ 0x04c11db7u : c << 1;
            tab[i] = c;
        }
    uint32_t c = 0;
    while (n--)
        c = c << 8 ^ tab[(c >> 24 ^ *p++) & 0xff];
    return c;
}

static void gdp_put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

/* a page: NS segments (LAC their lengths) of BN bytes. GRANULE its position's 8 bytes, NULL none (no packet ends in
 * it). CONT: its first segment goes on with the page before's packet */
static void gdp_page(gdp_out *o, const uint8_t *lac, unsigned ns, const uint8_t *body, size_t bn,
                     const uint8_t *granule, int cont)
{
    size_t need = 27 + ns + bn;
    if (o->bad)
        return;
    if (o->cap - o->n < need) {
        size_t cap = o->cap ? o->cap * 2 : (size_t)1 << 20;
        while (cap - o->n < need)
            cap *= 2;
        uint8_t *d = realloc(o->d, cap);
        if (!d) {
            o->bad = 1;
            return;
        }
        o->d = d, o->cap = cap;
    }
    uint8_t *h = o->d + o->n;
    memcpy(h, "OggS", 4);
    h[4] = 0;
    h[5] = (uint8_t)((cont ? 1 : 0) | (o->seq ? 0 : 2));
    if (granule)
        memcpy(h + 6, granule, 8);
    else
        memset(h + 6, 0xff, 8);
    gdp_put32(h + 14, 0x50434b47);      /* the stream's number: any */
    gdp_put32(h + 18, o->seq++);
    gdp_put32(h + 22, 0);
    h[26] = (uint8_t)ns;
    memcpy(h + 27, lac, ns);
    memcpy(h + 27 + ns, body, bn);
    gdp_put32(h + 22, gdp_crc(h, need));
    o->last = o->n;
    o->n += need;
}

/* the Ogg file of the pages at PD (packet_data's value) with the positions at GP (granule_positions') */
static uint8_t *gdp_pages(const uint8_t *d, size_t n, size_t pd, size_t gp, size_t *on)
{
    gdp_rd g = { d, n, gp, 0 }, q = { d, n, pd, 0 };
    if (gdp_u32(&g) != 48)
        return NULL;
    uint32_t ng = gdp_u32(&g);
    size_t g0 = g.p;
    gdp_skip(&g, (uint64_t)ng * 8);
    if (g.bad || gdp_u32(&q) != 30)
        return NULL;
    uint32_t np = gdp_u32(&q) & 0x7fffffffu;
    uint8_t lac[255], *body = malloc(255 * 255);
    if (q.bad || !np || np != ng || !body) {
        free(body);
        return NULL;
    }
    gdp_out o = { 0 };
    for (uint32_t i = 0; i < np && !q.bad && !o.bad; i++) {
        const uint8_t *gr = d + g0 + 8 * (size_t)i;
        unsigned ns = 0;
        size_t bn = 0;
        int cont = 0, ended = 0;
        if (gdp_u32(&q) != 30)
            q.bad = 1;
        for (uint32_t k = gdp_u32(&q) & 0x7fffffffu; k && !q.bad; k--) {
            if (gdp_u32(&q) != 31)
                q.bad = 1;
            uint32_t pl = gdp_u32(&q), done = 0;
            size_t at = q.p;
            gdp_skip(&q, ((uint64_t)pl + 3) & ~(uint64_t)3);
            while (!q.bad) {            /* its segments: 255 bytes each, then one that is shorter (or empty) */
                if (ns == 255) {
                    gdp_page(&o, lac, ns, body, bn, ended ? gr : NULL, cont);
                    ns = 0, bn = 0, ended = 0, cont = done > 0;
                }
                uint32_t s = pl - done < 255 ? pl - done : 255;
                memcpy(body + bn, d + at + done, s);
                bn += s, done += s, lac[ns++] = (uint8_t)s;
                if (s < 255) {
                    ended = 1;
                    break;
                }
            }
        }
        if (ns && !q.bad)
            gdp_page(&o, lac, ns, body, bn, gr, cont);
    }
    free(body);
    if (q.bad || o.bad || !o.n) {
        free(o.d);
        return NULL;
    }
    /* the last page says so */
    uint8_t *h = o.d + o.last;
    h[5] |= 4;
    gdp_put32(h + 22, 0);
    gdp_put32(h + 22, gdp_crc(h, o.n - o.last));
    *on = o.n;
    return o.d;
}

/* a Godot 4 Ogg Vorbis resource (D, N bytes: "RSRC"...) as an Ogg file: malloc'd, *ON its length. NULL when it is
 * none, or not laid out as the ones read here */
static uint8_t *gdp_ogg(const uint8_t *d, size_t n, size_t *on)
{
    gdp_rd r = { d, n, 4, 0 };
    if (n < 64 || memcmp(d, "RSRC", 4) || gdp_u32(&r))      /* (big-endian ones: none seen) */
        return NULL;
    gdp_skip(&r, 16);
    gdp_str(&r, NULL);
    gdp_skip(&r, 8);
    uint32_t flags = gdp_u32(&r), pdn = UINT32_MAX, gpn = UINT32_MAX;
    gdp_skip(&r, 8);
    if (flags & 8)
        gdp_str(&r, NULL);
    gdp_skip(&r, 44);
    uint32_t c = gdp_u32(&r);
    for (uint32_t i = 0; i < c && !r.bad; i++) {            /* the names: which numbers the two have */
        size_t at = r.p;
        if (gdp_str(&r, "packet_data"))
            pdn = i;
        r.p = at;
        if (gdp_str(&r, "granule_positions"))
            gpn = i;
    }
    for (c = gdp_u32(&r); c && !r.bad; c--) {
        gdp_str(&r, NULL), gdp_str(&r, NULL);
        if (flags & 2)
            gdp_skip(&r, 8);
    }
    c = gdp_u32(&r);
    for (size_t tab = r.p; c && !r.bad; c--) {
        r.p = tab;
        gdp_str(&r, NULL);
        uint64_t off = gdp_u32(&r);
        off |= (uint64_t)gdp_u32(&r) << 32;
        tab = r.p;
        if (r.bad || off >= n)
            break;
        r.p = (size_t)off;
        if (!gdp_str(&r, "OggPacketSequence"))
            continue;
        size_t pd = 0, gp = 0;
        for (uint32_t k = gdp_u32(&r); k && !r.bad; k--) {
            uint32_t nm = gdp_u32(&r);
            if (nm & 0x80000000u)                           /* a name written out here: none of the two */
                gdp_skip(&r, nm & 0x7fffffffu);
            else if (nm == pdn)
                pd = r.p;
            else if (nm == gpn)
                gp = r.p;
            gdp_value(&r, 0);
        }
        return r.bad || !pd || !gp ? NULL : gdp_pages(d, n, pd, gp, on);
    }
    return NULL;
}

#endif
