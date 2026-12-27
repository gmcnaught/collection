/* godottest.c - godotpck.h on a PC: the Ogg Vorbis pieces of a Godot game's .pck, with files made here.
 *
 *     cc -I STB -DGDT_VORBIS -o godottest tests/godottest.c -lm && ./godottest DIR
 *
 * The music is a tone made for this test (godot_tone.h, an Ogg Vorbis file of seven pages).
 *   - A .pck of Godot 3: the file whole inside a resource. The scan gives its place, and not the entries that are
 *     no music, too short or of another ending.
 *   - A .pck of Godot 4: the tone's packets as the engine's import stores them, page by page with each page's
 *     position, in a resource written as the engine writes it. The scan gives the resource and gdp_ogg an Ogg file:
 *     read here page by page (the checksums, the marks of the first and the last page, the positions), its packets
 *     are the tone's, and with GDT_VORBIS stb_vorbis (the mixer's decoder; STB's stb_vorbis.c) makes the same
 *     samples of it as of the tone's file and finds its length.
 *   - Packets made up: more than 255 segments in one of the import's pages, a packet longer than a page, one of
 *     255 bytes and one of 510, whose last segment is empty. Read back, they are the same.
 *   - A resource cut short at every length, one with big-endian numbers, one with a value of a kind not read: no
 *     Ogg file, and no fault. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static unsigned rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
#define GDP_MIN 1024                    /* the tone is short */
#include "../godotpck.h"
#include "godot_tone.h"

#ifdef GDT_VORBIS
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_NO_STDIO
#include "stb_vorbis.c"
#endif

static int fails;
#define EXPECT(c, ...) do { if (!(c)) { fails++; printf("FAILED  " __VA_ARGS__); printf("\n"); } } while (0)

/* ---- bytes ---- */
typedef struct {
    uint8_t *d;
    size_t n, cap;
} buf;

static void put(buf *b, const void *p, size_t n)
{
    if (b->cap - b->n < n) {
        b->cap = (b->cap + n) * 2;
        b->d = realloc(b->d, b->cap);
    }
    if (n)
        memcpy(b->d + b->n, p, n);
    b->n += n;
}
static void w32(buf *b, uint32_t v) { uint8_t x[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) }; put(b, x, 4); }
static void w64(buf *b, uint64_t v) { w32(b, (uint32_t)v), w32(b, (uint32_t)(v >> 32)); }
static void wstr(buf *b, const char *s) { w32(b, (uint32_t)strlen(s) + 1), put(b, s, strlen(s) + 1); }

/* ---- packets: a list, each with the number of the page it ended in ---- */
typedef struct {
    const uint8_t *p;
    uint32_t n;
    int page;
} pkt;
typedef struct {
    pkt *v;
    int n, pages;
    int64_t gr[1024];                   /* each page's position */
    uint8_t *own;                       /* (the bytes of packets that were put together) */
} pkts;

/* Ogg's checksum, bit by bit */
static uint32_t crc_slow(const uint8_t *p, size_t n, size_t zero_at)
{
    uint32_t c = 0;
    for (size_t i = 0; i < n; i++) {
        c ^= (uint32_t)(i >= zero_at && i < zero_at + 4 ? 0 : p[i]) << 24;
        for (int k = 0; k < 8; k++)
            c = c & 0x80000000u ? c << 1 ^ 0x04c11db7u : c << 1;
    }
    return c;
}

/* an Ogg file's packets, and what its pages must be: "OggS", the checksum, the numbers in a row, the first page
 * marked and no other, the last one too, "goes on" where the page before ended inside a packet, no position where
 * no packet ends. GROUPS: each page is one of the import's (the tone's file). 0 when it is not well made */
static int ogg_read(const char *what, const uint8_t *d, size_t n, pkts *out, int groups)
{
    memset(out, 0, sizeof *out);
    out->v = calloc(n / 2 + 16, sizeof *out->v);
    out->own = malloc(n + 1);
    size_t p = 0, on = 0, cur = 0;
    int open = 0, seq = 0, ok = 1, last_seen = 0;
    while (p < n) {
        if (n - p < 27 || memcmp(d + p, "OggS", 4) || d[p + 4]) {
            printf("FAILED  %s: no page at %zu\n", what, p);
            return 0;
        }
        unsigned ns = d[p + 26], fl = d[p + 5];
        size_t bl = 0;
        for (unsigned i = 0; i < ns && p + 27 + i < n; i++)
            bl += d[p + 27 + i];
        size_t len = 27 + ns + bl;
        if (len > n - p) {
            printf("FAILED  %s: page %d goes past the end\n", what, seq);
            return 0;
        }
        if (crc_slow(d + p, len, 22) != rd32(d + p + 22))
            printf("FAILED  %s: page %d: checksum\n", what, seq), ok = 0;
        if (rd32(d + p + 18) != (unsigned)seq)
            printf("FAILED  %s: page %d has the number %u\n", what, seq, rd32(d + p + 18)), ok = 0;
        if (!!(fl & 2) != (seq == 0) || !!(fl & 1) != open || last_seen || (fl & ~7u) || !ns)
            printf("FAILED  %s: page %d: flags %u (a packet open before it: %d)\n", what, seq, fl, open), ok = 0;
        last_seen = fl & 4;
        int64_t gr = (int64_t)(rd32(d + p + 6) | (uint64_t)rd32(d + p + 10) << 32);
        int ended = 0;
        const uint8_t *b = d + p + 27 + ns;
        for (unsigned i = 0; i < ns; i++) {
            unsigned s = d[p + 27 + i];
            if (!open)
                cur = on, open = 1;
            memcpy(out->own + on, b, s);
            on += s, b += s;
            if (s < 255) {
                out->v[out->n++] = (pkt){ out->own + cur, (uint32_t)(on - cur), out->pages };
                open = 0, ended = 1;
            }
        }
        if (ended != (gr != -1))
            printf("FAILED  %s: page %d: position %lld, a packet ends in it: %d\n", what, seq, (long long)gr, ended), ok = 0;
        if (ended && groups) {          /* one of the import's pages: its packets belong to it, and its position */
            if (out->pages < 1024)
                out->gr[out->pages] = gr;
            out->pages++;
        }
        p += len, seq++;
    }
    if (open || !last_seen)
        printf("FAILED  %s: the end: a packet open %d, the last page marked %d\n", what, open, !!last_seen), ok = 0;
    if (!groups)
        out->pages = seq;
    return ok;
}

static int same_packets(const char *what, const pkts *a, const pkts *b)
{
    if (a->n != b->n) {
        printf("FAILED  %s: %d packets, not %d\n", what, b->n, a->n);
        return 0;
    }
    for (int i = 0; i < a->n; i++)
        if (a->v[i].n != b->v[i].n || memcmp(a->v[i].p, b->v[i].p, a->v[i].n)) {
            printf("FAILED  %s: packet %d differs (%u bytes, not %u)\n", what, i, b->v[i].n, a->v[i].n);
            return 0;
        }
    return 1;
}

/* ---- a Godot 4 Ogg Vorbis resource of the packets, written as the engine writes it ---- */
enum { RS_BIG = 1, RS_KIND = 2, RS_COUNT = 4, RS_NAMED = 8 };
static size_t rs_second;                /* where the second resource starts: the packets are whole before it */
static void resource(buf *b, const pkts *k, int how)
{
    static const char *NM[] = { "resource_local_to_scene", "resource_name", "packet_data", "granule_positions",
                                "sampling_rate", "script", "packet_sequence", "bpm", "beat_count", "bar_beats", "loop",
                                "loop_offset" };
    put(b, "RSRC", 4);
    w32(b, how & RS_BIG ? 1 : 0), w32(b, 0), w32(b, 4), w32(b, 3), w32(b, 6);
    wstr(b, "AudioStreamOggVorbis");
    w64(b, 0), w32(b, 3), w64(b, 0x123456789abcdefull);
    for (int i = 0; i < 11; i++)
        w32(b, 0);
    w32(b, 12);
    for (int i = 0; i < 12; i++)
        wstr(b, NM[i]);
    w32(b, 0);
    w32(b, 2);
    wstr(b, "local://OggPacketSequence_es3in");
    size_t at1 = b->n;
    w64(b, 0);
    wstr(b, "local://AudioStreamOggVorbis_2aa6t");
    size_t at2 = b->n;
    w64(b, 0);
    uint64_t o = b->n;
    memcpy(b->d + at1, &o, 8);          /* (a PC's byte order is the file's) */
    wstr(b, "OggPacketSequence");
    w32(b, how & RS_NAMED ? 5 : 4);
    if (how & RS_NAMED)                 /* a property whose name is written out in its place */
        w32(b, 0x80000000u | 5), put(b, "extra", 5), w32(b, 3), w32(b, 7);
    w32(b, 2), w32(b, 30), w32(b, (uint32_t)k->pages);
    for (int pg = 0, i = 0; pg < k->pages; pg++) {
        int c = 0;
        while (i + c < k->n && k->v[i + c].page == pg)
            c++;
        w32(b, 30), w32(b, (uint32_t)c);
        for (; c; c--, i++) {
            w32(b, how & RS_KIND && i == 3 ? 20 : 31), w32(b, k->v[i].n);
            put(b, k->v[i].p, k->v[i].n);
            put(b, "\0\0\0", (4 - k->v[i].n % 4) % 4);
        }
    }
    w32(b, 3), w32(b, 48), w32(b, (uint32_t)k->pages - (how & RS_COUNT ? 1 : 0));
    for (int pg = 0; pg < k->pages - (how & RS_COUNT ? 1 : 0); pg++)
        w64(b, (uint64_t)k->gr[pg]);
    w32(b, 4), w32(b, 4), w32(b, 0x45fa0000);       /* 8000.0 */
    w32(b, 5), w32(b, 24), w32(b, 0);
    o = b->n;
    rs_second = b->n;
    memcpy(b->d + at2, &o, 8);
    wstr(b, "AudioStreamOggVorbis");
    w32(b, 3);
    w32(b, 6), w32(b, 24), w32(b, 2), w32(b, 0);
    w32(b, 10), w32(b, 2), w32(b, 1);
    w32(b, 5), w32(b, 24), w32(b, 0);
    put(b, "RSRC", 4);
}

/* ---- a .pck ---- */
typedef struct {
    const char *name;
    const uint8_t *d;
    size_t n;
    int enc;
} entry;

static void pck_write(const char *path, int fmt, const entry *e, int n)
{
    buf b = { 0 };
    put(&b, "GDPC", 4);
    w32(&b, (uint32_t)fmt), w32(&b, fmt == 2 ? 4 : 3), w32(&b, fmt == 2 ? 3 : 5), w32(&b, fmt == 2 ? 0 : 2);
    size_t base_at = b.n + 4;
    if (fmt == 2)
        w32(&b, 0), w64(&b, 0);
    for (int i = 0; i < 16; i++)
        w32(&b, 0);
    w32(&b, (uint32_t)n);
    size_t at[16];
    for (int i = 0; i < n; i++) {
        uint32_t l = ((uint32_t)strlen(e[i].name) + 3) / 4 * 4;
        w32(&b, l), put(&b, e[i].name, strlen(e[i].name));
        put(&b, "\0\0\0", l - strlen(e[i].name));
        at[i] = b.n;
        w64(&b, 0), w64(&b, e[i].n);
        for (int k = 0; k < 4; k++)
            w32(&b, 0);
        if (fmt == 2)
            w32(&b, (uint32_t)e[i].enc);
    }
    put(&b, "\0\0\0\0\0\0\0", 7);                    /* (the files start somewhere after the directory) */
    uint64_t base = fmt == 2 ? b.n : 0;
    if (fmt == 2)
        memcpy(b.d + base_at, &base, 8);
    for (int i = 0; i < n; i++) {
        uint64_t o = b.n - base;
        memcpy(b.d + at[i], &o, 8);
        put(&b, e[i].d, e[i].n);
    }
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(b.d, 1, b.n, f) != b.n)
        printf("FAILED  can't write %s\n", path), fails++;
    if (f)
        fclose(f);
    free(b.d);
}

static gdp_piece got[16];
static int ngot;
static void found(const gdp_piece *p, void *ctx)
{
    (void)ctx;
    if (ngot < 16)
        got[ngot] = *p;
    ngot++;
}

static uint8_t *slurp(const char *path, unsigned long off, size_t n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *d = malloc(n ? n : 1);
    if (!f || fseek(f, (long)off, SEEK_SET) != 0 || fread(d, 1, n, f) != n) {
        free(d);
        d = NULL;
    }
    if (f)
        fclose(f);
    return d;
}

int main(int argc, char **argv)
{
    char path[1024];
    const char *dir = argc > 1 ? argv[1] : ".";
    mkdir(dir, 0755);
    pkts tone;
    EXPECT(ogg_read("the tone", GODOT_TONE, sizeof GODOT_TONE, &tone, 1), "the tone's own file");
    EXPECT(tone.n == 20 && tone.pages == 7 && tone.gr[6] == 4000, "the tone: %d packets in %d pages, to %lld", tone.n,
          tone.pages, (long long)tone.gr[6]);

    /* Godot 3: the file whole in a resource */
    {
        buf r = { 0 }, s = { 0 }, w = { 0 };
        put(&r, "RSRC", 4);
        for (int i = 0; i < 271; i++)
            put(&r, i % 7 ? "\0" : "d", 1);
        w32(&r, sizeof GODOT_TONE), put(&r, GODOT_TONE, sizeof GODOT_TONE), put(&r, "\0\1\0\0\0RSRC", 9);
        put(&s, "RSRC", 4), w32(&s, 100), put(&s, GODOT_TONE, 100);          /* too short */
        put(&w, "RSRC", 4);                                                   /* no Ogg file in it */
        for (int i = 0; i < 3000; i++)
            put(&w, "sample", 6);
        entry e[] = { { "res://icon.png", (const uint8_t *)"png", 3, 0 },
                      { "res://.import/short.ogg-00.oggstr", s.d, s.n, 0 },
                      { "res://.import/construction_site_loop.ogg-53cbc9bf7fa593c7e65b6cb12a61bf59.oggstr", r.d, r.n, 0 },
                      { "res://.import/jump.wav-11.sample", r.d, r.n, 0 },
                      { "res://.import/empty.ogg-22.oggstr", w.d, w.n, 0 } };
        snprintf(path, sizeof path, "%s/three.pck", dir);
        pck_write(path, 1, e, 5);
        FILE *f = fopen(path, "rb");
        ngot = 0;
        int n = f ? gdp_scan(f, found, NULL) : -2;
        if (f)
            fclose(f);
        EXPECT(n == 1 && ngot == 1 && !got[0].v4 && got[0].len == sizeof GODOT_TONE &&
              !strcmp(got[0].name, "construction_site_loop"), "Godot 3's .pck: %d pieces, the first \"%s\", %u bytes", n,
              got[0].name, got[0].len);
        uint8_t *d = n == 1 ? slurp(path, got[0].off, got[0].len) : NULL;
        EXPECT(d && !memcmp(d, GODOT_TONE, sizeof GODOT_TONE), "Godot 3's piece is not the file");
        free(d), free(r.d), free(s.d), free(w.d);
    }

    /* Godot 4: the packets in a resource */
    {
        buf r = { 0 }, x = { 0 };
        resource(&r, &tone, 0);
        size_t whole = rs_second;       /* r's packets are whole in its first bytes up to here */
        resource(&x, &tone, RS_NAMED);
        entry e[] = { { "res://.godot/imported/secret.ogg-00.oggvorbisstr", r.d, r.n, 1 },      /* encrypted */
                      { "res://project.binary", (const uint8_t *)"ECFG", 4, 0 },
                      { "res://.godot/imported/barrel_blast_loop.ogg-0300826e90d7442a3c84df9796b73cd3.oggvorbisstr",
                        r.d, r.n, 0 },
                      { "res://.godot/imported/old.ogg-33.oggstr", r.d, r.n, 0 } };
        snprintf(path, sizeof path, "%s/four.pck", dir);
        pck_write(path, 2, e, 4);
        FILE *f = fopen(path, "rb");
        ngot = 0;
        int n = f ? gdp_scan(f, found, NULL) : -2;
        if (f)
            fclose(f);
        EXPECT(n == 1 && ngot == 1 && got[0].v4 && got[0].len == r.n && !strcmp(got[0].name, "barrel_blast_loop"),
              "Godot 4's .pck: %d pieces, the first \"%s\", %u bytes of %zu", n, got[0].name, got[0].len, r.n);
        uint8_t *d = n == 1 ? slurp(path, got[0].off, got[0].len) : NULL;
        EXPECT(d && !memcmp(d, r.d, r.n), "Godot 4's piece is not the resource");
        for (int v = 0; v < 2; v++) {
            const buf *res = v ? &x : &r;
            size_t on = 0;
            uint8_t *o = gdp_ogg(res->d, res->n, &on);
            pkts back;
            EXPECT(o, "no Ogg file of the resource (%d)", v);
            if (!o)
                continue;
            EXPECT(ogg_read("the Ogg file made", o, on, &back, 1), "the Ogg file made of the resource (%d)", v);
            EXPECT(same_packets("the Ogg file made", &tone, &back), "its packets (%d)", v);
            EXPECT(back.pages == tone.pages && !memcmp(back.gr, tone.gr, sizeof(int64_t) * (size_t)tone.pages),
                  "its pages' positions (%d): %d pages, the last to %lld", v, back.pages,
                  (long long)back.gr[back.pages ? back.pages - 1 : 0]);
#ifdef GDT_VORBIS
            int c1 = 0, c2 = 0, r1 = 0, r2 = 0, err = 0;
            short *p1 = NULL, *p2 = NULL;
            int n1 = stb_vorbis_decode_memory(GODOT_TONE, (int)sizeof GODOT_TONE, &c1, &r1, &p1);
            int n2 = stb_vorbis_decode_memory(o, (int)on, &c2, &r2, &p2);
            EXPECT(n1 == 4000 && n2 == n1 && c1 == 1 && c2 == 1 && r1 == 8000 && r2 == 8000 && p1 && p2 &&
                  !memcmp(p1, p2, (size_t)n1 * sizeof(short)),
                  "stb_vorbis: %d samples of the tone's file, %d of the one made (%d Hz, %d channels)", n1, n2, r2, c2);
            /* its length, which the decoder takes from the last page, and a seek, which goes by the pages'
             * checksums and positions: as in the tone's own file */
            stb_vorbis *sv = stb_vorbis_open_memory(o, (int)on, &err, NULL);
            stb_vorbis *st = stb_vorbis_open_memory(GODOT_TONE, (int)sizeof GODOT_TONE, &err, NULL);
            unsigned len = sv ? stb_vorbis_stream_length_in_samples(sv) : 0;
            EXPECT(sv && st && len == 4000, "stb_vorbis: the length it finds: %u (error %d)", len, err);
            for (unsigned to = 0; sv && st && to < 4000; to += 700) {
                short a[512], b[512];
                int s1 = stb_vorbis_seek(st, to), s2 = stb_vorbis_seek(sv, to);
                int o1 = stb_vorbis_get_sample_offset(st), o2 = stb_vorbis_get_sample_offset(sv);
                int g1 = stb_vorbis_get_samples_short_interleaved(st, 1, a, 512);
                int g2 = stb_vorbis_get_samples_short_interleaved(sv, 1, b, 512);
                EXPECT(s1 && s2 == s1 && o2 == o1 && g2 == g1 && !memcmp(a, b, (size_t)g1 * sizeof(short)),
                       "stb_vorbis: a seek to %u: %d at %d with %d samples, the tone's file %d at %d with %d", to, s2, o2,
                       g2, s1, o1, g1);
            }
            if (sv)
                stb_vorbis_close(sv);
            if (st)
                stb_vorbis_close(st);
            free(p1), free(p2);
#endif
            free(back.v), free(back.own), free(o);
        }
        /* cut short: nothing or a file, never a fault */
        int made = 0;
        for (size_t k = 0; k < r.n; k++) {
            uint8_t *c = malloc(k ? k : 1);
            size_t on = 0;
            memcpy(c, r.d, k);
            uint8_t *o = gdp_ogg(c, k, &on);
            made += o != NULL;
            free(o), free(c);
        }
        EXPECT(made == (int)(r.n - whole), "an Ogg file of a resource cut short before its packets' end (%d lengths, "
               "%d after the packets)", made, (int)(r.n - whole));
        for (int how = RS_BIG; how <= RS_COUNT; how *= 2) {
            buf w = { 0 };
            size_t on = 0;
            resource(&w, &tone, how);
            uint8_t *o = gdp_ogg(w.d, w.n, &on);
            EXPECT(!o, "an Ogg file of a resource that is not as the ones read (%d)", how);
            free(o), free(w.d);
        }
        free(d), free(r.d), free(x.d);
    }

    /* packets made up: what the tone has none of */
    {
        pkts k = { 0 }, back;
        size_t total = 30 + 600 * 41 + 70000 + 255 + 510 + 9, on = 0;
        uint8_t *bytes = malloc(total), *p = bytes;
        k.v = calloc(700, sizeof *k.v);
        for (size_t i = 0; i < total; i++)
            bytes[i] = (uint8_t)(i * 131 + i / 251);
#define PK(len, pg) (k.v[k.n++] = (pkt){ p, (uint32_t)(len), pg }, p += (len))
        PK(30, 0);
        for (int i = 0; i < 600; i++)                /* 600 packets in one of the import's pages */
            PK(1 + i % 40, 1);
        PK(70000, 2);                               /* longer than a page holds */
        PK(255, 3), PK(510, 3), PK(9, 3);           /* the last segment of the first two is empty */
#undef PK
        k.pages = 4;
        k.gr[0] = 0, k.gr[1] = 1000, k.gr[2] = 3000, k.gr[3] = 3500;
        buf r = { 0 };
        resource(&r, &k, 0);
        uint8_t *o = gdp_ogg(r.d, r.n, &on);
        EXPECT(o, "no Ogg file of the packets made up");
        if (o) {
            EXPECT(ogg_read("the packets made up", o, on, &back, 0), "the Ogg file of the packets made up");
            EXPECT(same_packets("the packets made up", &k, &back), "the packets made up, read back");
            EXPECT(back.pages > 4 + 2, "the packets made up: %d pages", back.pages);
            unsigned most = 0;
            for (size_t q = 0; q + 27 <= on;) {
                unsigned ns = o[q + 26];
                size_t bl = 0;
                for (unsigned i = 0; i < ns; i++)
                    bl += o[q + 27 + i];
                if (ns > most)
                    most = ns;
                q += 27 + ns + bl;
            }
            EXPECT(most == 255, "the packets made up: %u segments in the fullest page", most);
            free(back.v), free(back.own);
        }
        free(o), free(r.d), free(k.v), free(bytes);
    }
    free(tone.v), free(tone.own);
    if (!fails)
        printf("godotpck.h: a Godot 3 and a Godot 4 .pck read, the packets back in an Ogg file%s\n",
#ifdef GDT_VORBIS
               ", which stb_vorbis plays as the tone's own"
#else
               " (not decoded: no stb_vorbis.c)"
#endif
        );
    return fails != 0;
}
