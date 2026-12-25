/* homeworld-music.c - Homeworld's music for Pinedra Collection's Music Player, decoded as the game decodes it:
 * the streams of the game's HW_Music.wxd through the engine's own decoder (fquant.c, fqcodec.c, dct.c), at
 * the rate and in the mode the game plays at.
 *
 *   homeworld-music HW_MUSIC.WXD -l                 the pieces, a line each: "NUMBER LENGTH FADE NAME", the
 *                                                   length and the fade in ms, NUMBER the stream's place in
 *                                                   the file from 1, NAME "Track NN" (the file has no names)
 *   homeworld-music HW_MUSIC.WXD NUMBER MS FADE     the piece as 16-bit stereo at 22050 Hz on stdout, MS long,
 *                                                   its last FADE ms fading out
 *
 * HW_Music.wxd, in the game's folder, is "WXD1", a checksum, and the streams one after the other, each
 * "DATA", its size and its blocks: a block is a fixed number of bytes (its bit rate / 8) and makes 256
 * samples of one channel, the left one's block before the right one's. What a stream's bit rate is, how many
 * channels it has and whether the game repeats it stands in HW_Music.wxh ("WXH1", the same checksum, the
 * number of streams, 12 bytes a stream), which is a file in the game's archive beside it (homeworld.big:
 * "RBF1.23", a table of entries of 32 bytes, or 36 in the archive of the game's 2015 edition, each file
 * behind its name, small ones packed with LZSS), or a file of its own in SoundFX/.
 *
 * A stream the game repeats (a mission's or a battle's music) plays once and fades out over 8 s into its
 * repeat, the others (cutscenes, the animatics between the missions) play to their end. A stream that is
 * in the file a second time is listed once.
 *
 * The decoder is the engine's and trusts its file: a damaged block can make fqDequantBlock write its
 * exponents anywhere within 64 KB of their start, so they get that much room here (EXP_ROOM), and a block
 * is copied into a buffer with room for the four bytes at a time it is read with.
 *
 * Built with the engine's sources (build.sh), which are under Relic's licence for the source, as the
 * game's program beside it. */
#include "fqcodec.h"
#include "fquant.h"

#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define RATE 22050
#define FRAMES 256                              /* a block's frames (FQ_SIZE) */
#define FADE_MS 8000                            /* a repeating piece's fade into its repeat */
#define MAX_STREAMS 256
#define EXP_ROOM (65536 + FQ_SIZE)

typedef struct {
    uint32_t off, size;                         /* its blocks in the file */
    unsigned block;                             /* a channel's bytes a block */
    unsigned ch, loop, vol;
    unsigned same;                              /* 1 when an earlier stream holds the same bytes */
} stream;

static stream st[MAX_STREAMS];
static unsigned nst;
static FILE *wxd;

static uint32_t rd32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* DIR's entry of this name, whatever its letters' case, as a path: 0 none */
static int find_in(const char *dir, const char *name, char *out, size_t n)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    struct dirent *e;
    int found = 0;
    while (!found && (e = readdir(d)))
        if (!strcasecmp(e->d_name, name))
            found = snprintf(out, n, "%s/%s", dir, e->d_name) < (int)n;
    closedir(d);
    return found;
}

static uint8_t *slurp(const char *path, size_t max, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    uint8_t *b = malloc(max + 1);
    *n = b ? fread(b, 1, max + 1, f) : 0;
    fclose(f);
    if (!b || *n == 0 || *n > max) {
        free(b);
        return NULL;
    }
    return b;
}

/* an archive's packed entry (LZSS with a window of 4096 bytes: a bit says whether a byte follows or 12
 * bits of a place in the window, 0 for the end, and 4 bits of a length less 2), real bytes at most */
static size_t unlzss(const uint8_t *s, size_t sn, uint8_t *o, size_t real)
{
    uint8_t win[4096] = { 0 };
    unsigned cur = 1;
    size_t pos = 0, on = 0;
    unsigned mask = 0x80;
#define BITS(n, v)                                                     \
    do {                                                               \
        v = 0;                                                         \
        for (int k_ = 0; k_ < (n); k_++) {                             \
            if (pos >= sn)                                             \
                return on;                                             \
            v = v << 1 | ((s[pos] & mask) != 0);                       \
            if (!(mask >>= 1))                                         \
                mask = 0x80, pos++;                                    \
        }                                                              \
    } while (0)
    while (on < real) {
        unsigned flag, v, len;
        BITS(1, flag);
        if (flag) {
            BITS(8, v);
            o[on++] = win[cur] = (uint8_t)v;
            cur = (cur + 1) & 4095;
            continue;
        }
        BITS(12, v);
        if (!v)
            break;
        BITS(4, len);
        for (len += 2; len && on < real; len--, v++) {
            uint8_t c = win[v & 4095];
            o[on++] = win[cur] = c;
            cur = (cur + 1) & 4095;
        }
    }
#undef BITS
    return on;
}

/* the archive's file of this name (lower case, the game's backslashes), NULL none: at most max bytes */
static uint8_t *big_file(const char *path, const char *want, size_t max, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    uint8_t h[15], *toc = NULL, *out = NULL;
    size_t wl = strlen(want);
    if (fread(h, 1, 15, f) != 15 || memcmp(h, "RBF1.23", 7) || fseeko(f, 0, SEEK_END))
        goto done;
    uint64_t size = (uint64_t)ftello(f);
    uint32_t files = rd32(h + 7);
    if (!files || files > 200000 || !(toc = malloc((size_t)files * 36)))
        goto done;
    /* the entries' size: the one at which the first ones lie in the file, behind the table */
    unsigned es = 0;
    for (unsigned t = 36; t >= 32 && !es; t -= 4) {
        if (fseeko(f, 15, SEEK_SET) || fread(toc, t, files, f) != files)
            continue;
        unsigned ok = 1;
        for (uint32_t i = 0; i < files && i < 64 && ok; i++) {
            const uint8_t *e = toc + (size_t)i * t;
            uint64_t off = rd32(e + 20), stored = rd32(e + 12);
            unsigned nl = e[8] | (unsigned)e[9] << 8;
            ok = off >= 15 + (uint64_t)files * t && nl < 128 && off + nl + 1 + stored <= size && e[t - 4] <= 1
                 && stored <= rd32(e + 16);
        }
        if (ok)
            es = t;
    }
    for (uint32_t i = 0; es && i < files && !out; i++) {
        const uint8_t *e = toc + (size_t)i * es;
        uint64_t off = rd32(e + 20);
        uint32_t stored = rd32(e + 12), real = rd32(e + 16);
        unsigned nl = e[8] | (unsigned)e[9] << 8;
        if (nl != wl || !real || real > max || stored > real || off + nl + 1 + stored > size)
            continue;
        /* its name, each byte under the letter before it */
        uint8_t nm[128], mask = 213;
        if (fseeko(f, (off_t)off, SEEK_SET) || fread(nm, 1, nl, f) != nl)
            continue;
        for (unsigned k = 0; k < nl; k++)
            mask = nm[k] ^= mask;
        if (strncasecmp((const char *)nm, want, nl))
            continue;
        uint8_t *s = malloc(stored + 1u), *o = malloc(real);
        if (s && o && fseeko(f, (off_t)(off + nl + 1), SEEK_SET) == 0 && fread(s, 1, stored, f) == stored) {
            if (e[es - 4])
                *n = unlzss(s, stored, o, real);
            else
                memcpy(o, s, stored), *n = stored;
            if (*n == real)
                out = o, o = NULL;
        }
        free(s);
        free(o);
    }
done:
    free(toc);
    fclose(f);
    return out;
}

/* the music file's streams, its table from the folder it is in: 0 when it is no readable music */
static int load(const char *music)
{
    char dir[1024], p[1024], sub[1024];
    uint8_t h[8], *x = NULL;
    size_t xn = 0;
    if (snprintf(dir, sizeof dir, "%s", music) >= (int)sizeof dir || !(wxd = fopen(music, "rb")))
        return 0;
    char *sl = strrchr(dir, '/');
    if (sl)
        sl[sl == dir] = 0;
    else
        strcpy(dir, ".");
    if (fread(h, 1, 8, wxd) != 8 || memcmp(h, "WXD1", 4) || fseeko(wxd, 0, SEEK_END))
        return 0;
    uint64_t size = (uint64_t)ftello(wxd);
    /* its table: a file of its own, or the archive's */
    if (find_in(dir, "SoundFX", sub, sizeof sub) && find_in(sub, "HW_Music.wxh", p, sizeof p))
        x = slurp(p, 12 + 12 * MAX_STREAMS, &xn);
    if (x && (xn < 24 || memcmp(x, "WXH1", 4) || memcmp(x + 4, h + 4, 4)))
        free(x), x = NULL;
    DIR *d = x ? NULL : opendir(dir);
    struct dirent *e;
    while (d && !x && (e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (l < 5 || strcasecmp(e->d_name + l - 4, ".big")
            || snprintf(p, sizeof p, "%s/%s", dir, e->d_name) >= (int)sizeof p)
            continue;
        x = big_file(p, "soundfx\\hw_music.wxh", 12 + 12 * MAX_STREAMS, &xn);
        if (x && (xn < 24 || memcmp(x, "WXH1", 4) || memcmp(x + 4, h + 4, 4)))
            free(x), x = NULL;          /* (another game's or edition's table) */
    }
    if (d)
        closedir(d);
    if (!x)
        return 0;
    uint32_t n = rd32(x + 8);
    if (n > MAX_STREAMS || 12 + 12 * (size_t)n > xn)
        n = (uint32_t)((xn - 12) / 12);
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *m = x + 12 + 12 * i;
        stream *s = &st[nst];
        uint64_t off = rd32(m);
        unsigned rate = m[6] | (unsigned)m[7] << 8;
        s->loop = (m[4] & 1) != 0, s->vol = m[8], s->ch = m[9], s->block = rate >> 3;
        s->size = 0;
        /* a stream this program cannot play keeps its number and is left out of the list */
        if (s->block >= 8 && s->block <= FQ_LEN && (s->ch == 1 || s->ch == 2) && off + 8 <= size
            && fseeko(wxd, (off_t)off, SEEK_SET) == 0 && fread(h, 1, 8, wxd) == 8 && !memcmp(h, "DATA", 4)
            && rd32(h + 4) <= size - off - 8) {
            s->off = (uint32_t)off + 8;
            s->size = rd32(h + 4) / (s->block * s->ch) * (s->block * s->ch);
        }
        nst++;
    }
    free(x);
    /* the same bytes a second time (the opening's music stands there once for each of its three parts) */
    for (unsigned i = 1; i < nst; i++)
        for (unsigned k = 0; k < i && !st[i].same; k++) {
            if (!st[i].size || st[k].size != st[i].size || st[k].block != st[i].block || st[k].ch != st[i].ch)
                continue;
            uint8_t a[4096], b[4096];
            uint32_t at = 0;
            int eq = 1;
            while (eq && at < st[i].size) {
                size_t want = st[i].size - at < sizeof a ? st[i].size - at : sizeof a;
                eq = fseeko(wxd, (off_t)(st[i].off + at), SEEK_SET) == 0 && fread(a, 1, want, wxd) == want
                     && fseeko(wxd, (off_t)(st[k].off + at), SEEK_SET) == 0 && fread(b, 1, want, wxd) == want
                     && !memcmp(a, b, want);
                at += (uint32_t)want;
            }
            st[i].same = (unsigned)eq;
        }
    return nst > 0;
}

static uint64_t frames_of(const stream *s)
{
    return (uint64_t)(s->size / (s->block * s->ch)) * FRAMES;
}

static void list(void)
{
    for (unsigned i = 0; i < nst; i++) {
        const stream *s = &st[i];
        uint64_t ms = frames_of(s) * 1000 / RATE;
        if (!s->size || s->same || ms < 1000)
            continue;
        /* a repeating one: once, and 8 s of its repeat fading out */
        if (s->loop)
            printf("%u %llu %u Track %02u\n", i + 1, (unsigned long long)ms + FADE_MS, FADE_MS, i + 1);
        else
            printf("%u %llu 0 Track %02u\n", i + 1, (unsigned long long)ms, i + 1);
    }
}

/* the decoder's state for one channel: the two halves of a block's frequencies, the samples made of them
 * and the half kept for the next block, the exponents that go on from block to block */
typedef struct {
    float f1[FQ_DSIZE], f2[FQ_DSIZE], t[FQ_DSIZE], keep[FQ_DSIZE];
    unsigned char *exp;
} chan;

static int play(const stream *s, unsigned ms, unsigned fade)
{
    static chan c[2];
    static uint8_t in[2 * FQ_LEN];
    char q[FQ_LEN + 8];
    int16_t pcm[FRAMES * 2];
    uint64_t total = (uint64_t)ms * RATE / 1000, fade_n = (uint64_t)fade * RATE / 1000, done = 0;
    uint32_t at = 0;
    if (!s->size || !total)
        return 2;
    if (fade_n > total)
        fade_n = total;
    for (int k = 0; k < 2; k++)
        if (!(c[k].exp = calloc(1, EXP_ROOM)))
            return 1;
    fqInitDequant();
    fqDecBlock(c[0].f1, c[0].f2, c[0].t, c[0].keep, FQ_MINIT, FQ_MINIT);
    fqDecBlock(c[1].f1, c[1].f2, c[1].t, c[1].keep, FQ_MINIT, FQ_MINIT);
    if (fseeko(wxd, (off_t)s->off, SEEK_SET))
        return 1;
    while (done < total) {
        if (at >= s->size) {            /* its end: a repeating one from the start, the others are over */
            if (!s->loop || fseeko(wxd, (off_t)s->off, SEEK_SET))
                break;
            at = 0;
        }
        if (fread(in, 1, s->block * s->ch, wxd) != s->block * s->ch)
            break;
        at += s->block * s->ch;
        for (unsigned k = 0; k < s->ch; k++) {
            memset(q, 0, sizeof q);
            memcpy(q, in + k * s->block, s->block);
            /* as the game's mixer: the lower half of the frequencies, 256 samples a block at 22050 Hz */
            fqDequantBlock(q, c[k].f1, c[k].f2, c[k].exp, FQ_LEN, s->block * 8, FQ_HSIZE);
            fqDecBlock(c[k].f1, c[k].f2, c[k].t, c[k].keep, FQ_MNORM, FQ_MNORM);
        }
        fqWriteTBlock(c[0].t, c[s->ch - 1].t, 2, pcm, FRAMES * 2, NULL, 0);
        unsigned n = total - done < FRAMES ? (unsigned)(total - done) : FRAMES;
        for (unsigned i = 0; i < n; i++) {
            uint64_t f = done + i;
            /* the stream's own level, and the fade at the end */
            int g = (int)(s->vol * 256 / 255);
            if (f >= total - fade_n)
                g = (int)((uint64_t)g * (total - f) / fade_n);
            pcm[2 * i] = (int16_t)(pcm[2 * i] * g / 256), pcm[2 * i + 1] = (int16_t)(pcm[2 * i + 1] * g / 256);
        }
        if (fwrite(pcm, 4, n, stdout) != n)
            return 1;
        done += n;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 3 || !load(argv[1])) {
        fprintf(stderr, "usage: homeworld-music HW_MUSIC.WXD -l | NUMBER MS FADE (the game's music file, its "
                        "archive beside it)\n");
        return 2;
    }
    if (!strcmp(argv[2], "-l")) {
        list();
        return 0;
    }
    if (argc < 5)
        return 2;
    unsigned n = (unsigned)strtoul(argv[2], NULL, 10);
    if (n < 1 || n > nst)
        return 2;
    return play(&st[n - 1], (unsigned)strtoul(argv[3], NULL, 10), (unsigned)strtoul(argv[4], NULL, 10));
}
