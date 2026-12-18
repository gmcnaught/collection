/* fsbfad.c: an FMOD Studio bank's samples re-encoded as FADPCM, on the machine that plays them (FMOD 1.10 libfmod
 * decodes; the encoder, the 2:1 resampler and the FSB5 writer are ours: FMOD's own encoder, libfsbank, is for x86 only).
 *
 *   fsbfad convert IN.bank OUT.bank [THREADS]   (2 by default) IN's FSB5 re-encoded: 48 kHz samples at 24 kHz, others at their rate; the
 *                                     sample headers' other chunks (sync points, peak volume) and the name table kept,
 *                                     sync points moved with the rate; everything else of the bank as it was
 *   fsbfad weight BANK                "CODEC WEIGHT": vorbis, fadpcm or other, and its frames times channels (the
 *                                     unit of convert's "progress DONE TOTAL" lines on stdout); exit 4 without samples
 *   fsbfad decode IN.fsb DIR          an FADPCM FSB5 decoded by our decoder: DIR/NNNNN.raw (16-bit, interleaved), to
 *                                     compare with FMOD's own decoding (fsbconv extract)
 *
 * FADPCM (FMOD's codec 16; its layout as vgmstream's decoder reads it): per channel, frames of 0x8c bytes for 256
 * samples: u32 coefficient indexes and u32 shifts, 4 bits each for the frame's 8 groups of 32 samples, the history
 * (s16 hist1, s16 hist2), then 0x80 bytes of 4-bit residuals, 8 per u32, lowest first. A sample is
 * clamp16(((n << 28 >> (22 - shift)) + hist1 * c1 - hist2 * c2) >> 6). Channels' frames alternate. FSB5 sample data
 * is aligned to 32 bytes; a sample's length is padded to its frame, its real end kept in a loop chunk (as fsbank does) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <signal.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
#include "fmod.h"
#include "fmod_errors.h"

#define CHECK(r, what) do { FMOD_RESULT r_ = (r); if (r_ != FMOD_OK) { fprintf(stderr, "fsbfad: %s: %s\n", what, FMOD_ErrorString(r_)); exit(1); } } while (0)
#define DIE(...) do { fprintf(stderr, "fsbfad: " __VA_ARGS__); fputc('\n', stderr); exit(1); } while (0)

static const int COEF[7][2] = { { 0, 0 }, { 60, 0 }, { 122, 60 }, { 115, 52 }, { 98, 55 }, { 0, 0 }, { 0, 0 } };
static const int RATES[] = { 4000, 8000, 11000, 11025, 16000, 22050, 24000, 32000, 44100, 48000, 96000 };
enum { FRAME = 0x8c, FRAME_SAMPLES = 256, CODEC_FADPCM = 16 };

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static uint64_t rd64(const uint8_t *p) { return rd32(p) | (uint64_t)rd32(p + 4) << 32; }
static void wr64(uint8_t *p, uint64_t v) { wr32(p, (uint32_t)v); wr32(p + 4, (uint32_t)(v >> 32)); }
static int16_t clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

/* ---- the encoder: per group of 32 samples, the coefficient pair and shift with the smallest error, as the decoder
 * will rebuild them (its clamping and its history included) */
typedef struct { int h1, h2; } fad_state;

/* The decoder's sample is (n << sh) + (pred >> 6) exactly (n << sh << 6 is a multiple of 64), so the best residual
 * is one rounding: n = round((x - (pred >> 6)) / 2^sh), kept to -8..7. Stops once it is worse than `limit` */
static int64_t group_try(const int16_t *x, int h1, int h2, int ci, int sh, uint8_t *nib, int *o1, int *o2, int64_t limit)
{
    int c1 = COEF[ci][0], c2 = COEF[ci][1], rnd = (1 << sh) >> 1;
    int64_t err = 0;
    for (int k = 0; k < 32; k++) {
        int p6 = (h1 * c1 - h2 * c2) >> 6;
        int n = (x[k] - p6 + rnd) >> sh;
        if (n > 7) n = 7; else if (n < -8) n = -8;
        int y = clamp16((n << sh) + p6);
        int d = y - x[k];
        err += d * d;
        if (err >= limit) return err;
        nib[k] = n & 15;
        h2 = h1; h1 = y;
    }
    *o1 = h1; *o2 = h2;
    return err;
}

/* 256 samples of one channel to one frame. Per group of 32: the coefficient pairs ranked by their open-loop
 * residual (prediction from the input itself); the closed-loop trial, as the decoder rebuilds the samples, for the
 * best `keep` of them at the shift their residual's peak needs, and one larger (fast); or for all at three (full) */
static int search_full, search_keep = 2, search_below = 1;
static void fad_frame(fad_state *st, const int16_t *x, uint8_t *out)
{
    uint32_t coefs = 0, shifts = 0;
    memset(out, 0, FRAME);
    out[8] = st->h1; out[9] = st->h1 >> 8; out[10] = st->h2; out[11] = st->h2 >> 8;
    for (int g = 0; g < 8; g++) {
        const int16_t *gx = x + g * 32;
        uint8_t nib[32], bnib[32];
        int64_t best = INT64_MAX; int bc = 0, bs = 0, b1 = 0, b2 = 0;
        int64_t ol[5]; int s0of[5], order[5];
        for (int ci = 0; ci < 5; ci++) {
            int peak = 0, p1 = st->h1, p2 = st->h2;
            int64_t e = 0;
            for (int k = 0; k < 32; k++) {
                int r = gx[k] - ((p1 * COEF[ci][0] - p2 * COEF[ci][1]) >> 6);
                e += (int64_t)r * r;
                if (r < 0) r = -r;
                if (r > peak) peak = r;
                p2 = p1; p1 = gx[k];
            }
            int s0 = 0;
            while (s0 < 15 && (7 << s0) < peak) s0++;
            ol[ci] = e; s0of[ci] = s0; order[ci] = ci;
        }
        for (int a = 1; a < 5; a++)                     /* by open-loop error, smallest first */
            for (int b = a; b > 0 && ol[order[b]] < ol[order[b - 1]]; b--) { int t = order[b]; order[b] = order[b - 1]; order[b - 1] = t; }
        int keep = search_full ? 5 : search_keep;
        for (int q = 0; q < keep; q++) {
            int ci = order[q], s0 = s0of[ci];
            int lo = (search_full || search_below) && s0 > 0 ? s0 - 1 : s0, hi = s0 + 1 > 15 ? 15 : s0 + 1;
            for (int sh = lo; sh <= hi; sh++) {
                int o1, o2;
                int64_t e = group_try(gx, st->h1, st->h2, ci, sh, nib, &o1, &o2, best);
                if (e < best) { best = e; bc = ci; bs = sh; b1 = o1; b2 = o2; memcpy(bnib, nib, 32); }
            }
        }
        coefs |= (uint32_t)bc << (g * 4);
        shifts |= (uint32_t)bs << (g * 4);
        for (int k = 0; k < 32; k++) out[12 + g * 16 + k / 2] |= bnib[k] << ((k & 1) * 4);
        st->h1 = b1; st->h2 = b2;
    }
    wr32(out, coefs); wr32(out + 4, shifts);
}

/* our decoder, for the check against FMOD's */
static void fad_decode(const uint8_t *f, int16_t *y)
{
    uint32_t coefs = rd32(f), shifts = rd32(f + 4);
    int h1 = (int16_t)(f[8] | f[9] << 8), h2 = (int16_t)(f[10] | f[11] << 8);
    for (int g = 0; g < 8; g++) {
        int ci = ((coefs >> g * 4) & 15) % 7, sh = 22 - ((shifts >> g * 4) & 15);
        for (int k = 0; k < 32; k++) {
            int n = (f[12 + g * 16 + k / 2] >> ((k & 1) * 4)) & 15;
            int s = (int32_t)((uint32_t)n << 28) >> sh;
            int v = clamp16((s - h2 * COEF[ci][1] + h1 * COEF[ci][0]) >> 6);
            *y++ = v;
            h2 = h1; h1 = v;
        }
    }
}

/* ---- 2:1 resampling: a 95-tap halfband low-pass (windowed sinc at 12 kHz of 48, Kaiser beta 9), every second
 * output. Its taps at even distances from the centre are zero: the 48 at odd distances (the even indexes, as HALF is
 * odd) are kept in `evens`, the centre apart */
enum { TAPS = 95, HALF = TAPS / 2, NEVEN = (TAPS + 1) / 2 };
static float taps[TAPS], evens[NEVEN + 4];
static double bessel0(double x) { double s = 1, t = 1; for (int k = 1; k < 30; k++) { t *= (x / 2 / k) * (x / 2 / k); s += t; } return s; }
static void taps_init(void)
{
    double fc = 0.25, sum = 0, beta = 9.0;
    for (int i = 0; i < TAPS; i++) {
        double n = i - HALF, r = n / HALF;
        double s = n == 0 ? 2 * fc : sin(2 * M_PI * fc * n) / (M_PI * n);
        if (n != 0 && ((int)n % 2) == 0) s = 0;
        taps[i] = (float)(s * bessel0(beta * sqrt(1 - r * r)) / bessel0(beta));
        sum += taps[i];
    }
    for (int i = 0; i < TAPS; i++) taps[i] /= (float)sum;
    for (int j = 0; j < NEVEN; j++) evens[j] = taps[2 * j];
}
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
/* one output from xp[0 .. TAPS-1] */
static inline float halfband(const float *xp)
{
#ifdef __ARM_NEON
    float32x4_t a = vdupq_n_f32(0), b = vdupq_n_f32(0);
    int j = 0;
    for (; j + 8 <= NEVEN; j += 8) {                    /* xp[2j], xp[2j+2], ... from interleaved loads */
        float32x4x2_t v0 = vld2q_f32(xp + 2 * j), v1 = vld2q_f32(xp + 2 * j + 8);
        a = vmlaq_f32(a, v0.val[0], vld1q_f32(evens + j));
        b = vmlaq_f32(b, v1.val[0], vld1q_f32(evens + j + 4));
    }
    a = vaddq_f32(a, b);
    float32x2_t s2 = vadd_f32(vget_low_f32(a), vget_high_f32(a));
    float v = vget_lane_f32(vpadd_f32(s2, s2), 0);
    for (; j < NEVEN; j++) v += xp[2 * j] * evens[j];
#else
    float v = 0;
    for (int j = 0; j < NEVEN; j++) v += xp[2 * j] * evens[j];
#endif
    return v + xp[HALF] * taps[HALF];
}

/* ---- the bank */
typedef struct { uint8_t *b; size_t n; size_t snd, sndh, fsb, fsb_n; } bank;

/* 1: a bank without sample data (no SND chunk: "Master Bank.strings.bank") */
static int bank_read(const char *path, bank *k)
{
    FILE *f = fopen(path, "rb");
    if (!f) DIE("%s: cannot open", path);
    fseek(f, 0, SEEK_END); k->n = ftell(f); fseek(f, 0, SEEK_SET);
    /* only the part before the sample data is kept in memory: libfmod reads the samples from the file itself */
    uint8_t head[12];
    if (fread(head, 1, 12, f) != 12 || memcmp(head, "RIFF", 4) || memcmp(head + 8, "FEV ", 4) || rd32(head + 4) + 8 != k->n)
        DIE("%s: not an FMOD Studio bank", path);
    size_t off = 12; k->snd = k->sndh = 0;
    uint8_t c[12];
    while (off + 8 <= k->n) {
        fseek(f, off, SEEK_SET);
        if (fread(c, 1, 12, f) < 8) break;
        uint32_t n = rd32(c + 4);
        if (!memcmp(c, "SND ", 4)) k->snd = off;
        if (!memcmp(c, "LIST", 4) && !memcmp(c + 8, "PROJ", 4)) {
            uint8_t *l = malloc(n);
            fseek(f, off + 12, SEEK_SET);
            if (fread(l, 1, n - 4, f) != n - 4) DIE("%s: short", path);
            for (size_t i = 0; i + 20 <= n - 4; i++)
                if (!memcmp(l + i, "SNDH", 4)) { if (k->sndh) DIE("%s: two SNDH", path); k->sndh = off + 12 + i; }
            free(l);
        }
        off += 8 + n + (n & 1);
    }
    if (!k->snd || !k->sndh) { fclose(f); return 1; }
    fseek(f, k->sndh, SEEK_SET);
    uint8_t h[20];
    if (fread(h, 1, 20, f) != 20 || rd32(h + 4) != 12) DIE("%s: SNDH", path);
    k->fsb = rd32(h + 12); k->fsb_n = rd32(h + 16);
    fseek(f, k->snd + 4, SEEK_SET);
    uint8_t s[4];
    if (fread(s, 1, 4, f) != 4) DIE("%s: short", path);
    if (k->fsb % 32 || k->fsb < k->snd + 8 || k->fsb >= k->snd + 40 || k->fsb + k->fsb_n != k->snd + 8 + rd32(s) ||
        k->snd + 8 + rd32(s) != k->n) DIE("%s: SND layout", path);
    /* everything up to the FSB's sample data: the bank before the FSB, its header, sample headers and names */
    uint8_t fh[0x3c];
    fseek(f, k->fsb, SEEK_SET);
    if (fread(fh, 1, 0x3c, f) != 0x3c || memcmp(fh, "FSB5", 4) || rd32(fh + 4) != 1) DIE("%s: not an FSB5 version 1", path);
    size_t keep = k->fsb + 0x3c + rd32(fh + 12) + rd32(fh + 16);
    k->b = malloc(keep);
    fseek(f, 0, SEEK_SET);
    if (fread(k->b, 1, keep, f) != keep) DIE("%s: short", path);
    fclose(f);
    return 0;
}

typedef struct { int rate_in, rate_out, ch; uint32_t len_in, len_out, frames; uint64_t data_off, data_n;
                 const uint8_t *chunks; uint32_t chunks_n; } sample;

/* ---- one process's share: samples first..last-1, each through its own libfmod system, into o from the data offset
 * of `first` on */
typedef struct { const char *in; size_t fsb, fsb_n; sample *sm; uint32_t first, last, ns; FILE *o; const char *dump;
                 FILE *dumplist; } work;
static uint32_t progress;
static volatile uint64_t *shared_done;          /* input frames times channels done, all parts (mmap shared) */

static void *worker(void *arg)
{
    work *w = arg;
    FILE *o = w->o;
    const char *dump = w->dump;
    FILE *dumplist = w->dumplist;
    FMOD_SYSTEM *sys;
    CHECK(FMOD_System_Create(&sys), "System_Create");
    CHECK(FMOD_System_SetOutput(sys, FMOD_OUTPUTTYPE_NOSOUND_NRT), "SetOutput");
    CHECK(FMOD_System_Init(sys, 4, FMOD_INIT_NORMAL, NULL), "Init");
    FMOD_CREATESOUNDEXINFO ex;
    memset(&ex, 0, sizeof ex);
    ex.cbsize = sizeof ex;
    ex.fileoffset = (unsigned)w->fsb;
    ex.length = (unsigned)w->fsb_n;
    FMOD_SOUND *fsb;
    CHECK(FMOD_System_CreateSound(sys, w->in, FMOD_OPENONLY | FMOD_CREATESTREAM | FMOD_ACCURATETIME, &ex, &fsb), "CreateSound");
    int nsub;
    CHECK(FMOD_Sound_GetNumSubSounds(fsb, &nsub), "GetNumSubSounds");
    if ((uint32_t)nsub != w->ns) DIE("libfmod sees %d samples, the header %u", nsub, w->ns);
    enum { CHUNK = 16384 };
    float *raw = malloc((size_t)CHUNK * 8 * 4);
    uint8_t *frame = malloc((size_t)FRAME * 8);
    uint8_t zero[32] = { 0 };
    uint64_t written = w->sm[w->first].data_off;
    for (uint32_t i = w->first; i < w->last; i++) {
        sample *s = &w->sm[i];
        FMOD_SOUND *sub;
        CHECK(FMOD_Sound_GetSubSound(fsb, i, &sub), "GetSubSound");
        FMOD_SOUND_TYPE type; FMOD_SOUND_FORMAT fmt; int ch, bits;
        CHECK(FMOD_Sound_GetFormat(sub, &type, &fmt, &ch, &bits), "GetFormat");
        if (ch != s->ch) DIE("sample %u: libfmod says %d channels, the header %d", i, ch, s->ch);
        if (fmt != FMOD_SOUND_FORMAT_PCMFLOAT && fmt != FMOD_SOUND_FORMAT_PCM16) DIE("sample %u: format %d", i, fmt);
        int bps = fmt == FMOD_SOUND_FORMAT_PCMFLOAT ? 4 : 2;
        CHECK(FMOD_Sound_SeekData(sub, 0), "SeekData");
        /* per channel: the input with the filter's history before it, the output waiting for a whole frame */
        int half = s->rate_in == 48000;
        size_t cap = CHUNK + TAPS + 4;
        float *xin[8]; int16_t *y[8]; fad_state st[8];
        size_t have = 0, yn = 0, frames_done = 0;
        uint64_t pos = 0;                               /* input samples consumed into xin, per channel */
        uint64_t out_pos = 0;                           /* output samples made */
        int16_t *dumpbuf = dump ? malloc((size_t)s->len_out * ch * 2 + 16) : NULL;
        for (int c = 0; c < ch; c++) {
            xin[c] = calloc(cap + 8, sizeof(float));   /* the NEON loads read one past the window */ y[c] = malloc((FRAME_SAMPLES + CHUNK) * 2); st[c].h1 = st[c].h2 = 0;
        }
        /* xin[c][j] holds input sample (base + j); outputs need input up to 2 * out + HALF */
        int64_t base = -HALF;                           /* zeros before the start */
        have = HALF;
        int eof = 0;
        while (out_pos < s->len_out) {
            /* fill */
            if (!eof && have < cap - 1) {
                size_t want = cap - have; if (want > CHUNK) want = CHUNK;
                unsigned int r = 0;
                FMOD_RESULT e = FMOD_Sound_ReadData(sub, raw, (unsigned)(want * ch * bps), &r);
                size_t got = r / (ch * bps);
                if (pos + got > s->len_in) got = s->len_in - pos;
                for (size_t j = 0; j < got; j++)
                    for (int c = 0; c < ch; c++)
                        xin[c][have + j] = bps == 4 ? raw[j * ch + c] : ((int16_t *)raw)[j * ch + c] / 32768.0f;
                have += got; pos += got;
                if (e == FMOD_ERR_FILE_EOF || got == 0 || pos >= s->len_in) eof = 1;
                else CHECK(e, "ReadData");
            }
            if (eof) {                                  /* zeros after the end, enough for the last outputs */
                while (have < cap && (int64_t)have + base < (int64_t)s->len_in + TAPS) {
                    for (int c = 0; c < ch; c++) xin[c][have] = 0;
                    have++;
                }
            }
            /* make what the input allows */
            int step = half ? 2 : 1;
            while (out_pos < s->len_out) {
                int64_t centre = (int64_t)out_pos * step;   /* input index */
                int64_t lo = centre - HALF - base, hi = centre + HALF - base;
                if (!half) lo = hi = centre - base;
                if (hi >= (int64_t)have) break;
                for (int c = 0; c < ch; c++) {
                    float v;
                    if (half) v = halfband(xin[c] + lo);
                    else v = xin[c][lo];
                    int q = (int)lrintf(v * 32768.0f);
                    y[c][yn] = clamp16(q);
                }
                if (dump) for (int c = 0; c < ch; c++) dumpbuf[(size_t)out_pos * ch + c] = y[c][yn];
                yn++; out_pos++;
                if (yn == FRAME_SAMPLES) {
                    for (int c = 0; c < ch; c++) fad_frame(&st[c], y[c], frame + c * FRAME);
                    fwrite(frame, 1, (size_t)FRAME * ch, o); written += (size_t)FRAME * ch;
                    frames_done++; yn = 0;
                }
            }
            if (out_pos >= s->len_out) break;
            /* drop input no longer needed */
            int64_t need = (int64_t)out_pos * step - (half ? HALF : 0) - base;
            if (need > 0) {
                for (int c = 0; c < ch; c++) memmove(xin[c], xin[c] + need, (have - need) * sizeof(float));
                have -= need; base += need;
            }
            if (eof && have + base >= (uint64_t)s->len_in + TAPS && out_pos < s->len_out) DIE("sample %u: ran out", i);
        }
        if (dump) {                                     /* FSBFAD_DUMP=DIR: the input of the encoder, as a WAV */
            char dp[4096];
            snprintf(dp, sizeof dp, "%s/%05u.wav", dump, i);
            FILE *d = fopen(dp, "wb");
            uint8_t w[44]; uint32_t dn = s->len_out * ch * 2;
            memcpy(w, "RIFF", 4); wr32(w + 4, 36 + dn); memcpy(w + 8, "WAVEfmt ", 8); wr32(w + 16, 16);
            wr32(w + 20, 1 | ch << 16); wr32(w + 24, s->rate_out); wr32(w + 28, s->rate_out * ch * 2);
            wr32(w + 32, (ch * 2) | 16 << 16); memcpy(w + 36, "data", 4); wr32(w + 40, dn);
            fwrite(w, 1, 44, d); fwrite(dumpbuf, 2, (size_t)s->len_out * ch, d); fclose(d);
            fprintf(dumplist, "%u %d %d\n", i, s->rate_out, ch);
            free(dumpbuf);
        }
        if (yn) {                                       /* the last frame, padded with silence */
            for (int c = 0; c < ch; c++) { memset(y[c] + yn, 0, (FRAME_SAMPLES - yn) * 2); fad_frame(&st[c], y[c], frame + c * FRAME); }
            fwrite(frame, 1, (size_t)FRAME * ch, o); written += (size_t)FRAME * ch;
            frames_done++;
        }
        if (frames_done != s->frames) DIE("sample %u: %zu frames, expected %u", i, frames_done, s->frames);
        if (written % 32) { fwrite(zero, 1, 32 - written % 32, o); written += 32 - written % 32; }
        if (written != s->data_off + ((s->data_n + 31) & ~31ull)) DIE("sample %u: data at %llu", i, (unsigned long long)written);
        for (int c = 0; c < ch; c++) { free(xin[c]); free(y[c]); }
        FMOD_Sound_Release(sub);
        ++progress;
        __sync_fetch_and_add(shared_done, (uint64_t)s->len_in * s->ch);
    }
    if (fflush(o)) DIE("write failed");
    FMOD_Sound_Release(fsb);
    FMOD_System_Release(sys);
    free(raw); free(frame);
    return NULL;
}

static int convert(const char *in, const char *out, int threads)
{
    bank k;
    if (bank_read(in, &k)) { fprintf(stderr, "fsbfad: %s: no sample data\n", in); exit(4); }
    const uint8_t *fh = k.b + k.fsb;
    uint32_t ns = rd32(fh + 8), shs = rd32(fh + 12), nts = rd32(fh + 16);
    if (rd32(fh + 24) == CODEC_FADPCM) { fprintf(stderr, "fsbfad: %s: FADPCM already\n", in); exit(3); }
    sample *sm = calloc(ns, sizeof *sm);
    /* the new sample headers: the mode word made anew; chunks kept but the codec's own (Vorbis 11, and the loop,
     * which ours replaces) and the old rate's (2) and channels' (1, made anew) */
    uint8_t *hdr = malloc((size_t)shs * 2 + ns * 64), *hp = hdr;
    const uint8_t *p = fh + 0x3c;
    uint64_t data = 0;
    for (uint32_t i = 0; i < ns; i++) {
        uint64_t m = rd64(p); p += 8;
        int next = m & 1, fi = (m >> 1) & 15, chi = (m >> 5) & 3;
        sample *s = &sm[i];
        s->rate_in = fi < 11 ? RATES[fi] : 0;
        s->ch = chi == 0 ? 1 : chi == 1 ? 2 : chi == 2 ? 6 : 8;
        s->len_in = (uint32_t)(m >> 34);
        uint8_t *mode = hp; hp += 8;
        uint8_t *last = NULL;
        while (next) {
            uint32_t c = rd32(p); p += 4;
            next = c & 1;
            uint32_t size = (c >> 1) & 0xffffff, t = c >> 25;
            if (t == 1) s->ch = p[0];
            if (t == 2) s->rate_in = rd32(p);
            if (t != 1 && t != 2 && t != 3 && t != 11) {
                last = hp;
                wr32(hp, size << 1 | t << 25 | 1); memcpy(hp + 4, p, size);
                if (t == 4 && s->rate_in == 48000)      /* sync points: u32 position in samples, 256 bytes of name */
                    for (uint32_t q = 0; q + 260 <= size; q += 260) wr32(hp + 4 + q, rd32(p + q) / 2);
                hp += 4 + size;
            }
            p += size;
        }
        if (!s->rate_in || s->ch > 8) DIE("sample %u: rate %d, %d channels", i, s->rate_in, s->ch);
        s->rate_out = s->rate_in == 48000 ? 24000 : s->rate_in;
        s->len_out = s->rate_in == 48000 ? (s->len_in + 1) / 2 : s->len_in;
        s->frames = (s->len_out + FRAME_SAMPLES - 1) / FRAME_SAMPLES;
        if (s->frames * FRAME_SAMPLES != s->len_out) {
            last = hp;                                  /* the real end, as fsbank marks it */
            wr32(hp, 8 << 1 | 3u << 25 | 1); wr32(hp + 4, 0); wr32(hp + 8, s->len_out - 1); hp += 12;
        }
        int ri = -1;
        for (int r = 0; r < 11; r++) if (RATES[r] == s->rate_out) ri = r;
        if (ri < 0) DIE("sample %u: rate %d is not one FSB5 names", i, s->rate_out);
        if (s->ch != 1 && s->ch != 2 && s->ch != 6 && s->ch != 8) DIE("sample %u: %d channels", i, s->ch);
        if (last) last[0] &= ~1;                        /* no chunk after the last */
        s->data_off = data;
        s->data_n = (uint64_t)s->frames * s->ch * FRAME;
        data += (s->data_n + 31) & ~31ull;
        if (s->data_off % 32 || s->data_off / 32 >= 1u << 27) DIE("data too large");
        uint64_t nm = (last ? 1 : 0) | (uint64_t)ri << 1 | (uint64_t)(s->ch == 1 ? 0 : s->ch == 2 ? 1 : s->ch == 6 ? 2 : 3) << 5 |
                      (s->data_off / 32) << 7 | (uint64_t)(s->frames * FRAME_SAMPLES) << 34;
        wr64(mode, nm);
    }
    if (p != fh + 0x3c + shs) DIE("%s: sample headers end at %ld, not %u", in, (long)(p - fh - 0x3c), shs);
    uint32_t nshs = (uint32_t)(hp - hdr);
    /* the FSB header: version 1, the new sizes, codec 16; flags 0 as fsbank writes them; the old hash kept */
    uint8_t nfh[0x3c];
    memcpy(nfh, fh, 0x3c);
    wr32(nfh + 12, nshs); wr32(nfh + 20, (uint32_t)data); wr32(nfh + 24, CODEC_FADPCM); wr32(nfh + 28, 0);
    if (data > 0xffffffffu - 0x3c - nshs - nts) DIE("too large");
    uint32_t fsb_n = 0x3c + nshs + nts + (uint32_t)data;

    /* the bank: as it was up to the FSB, its sizes made anew */
    char tmp[4096];
    snprintf(tmp, sizeof tmp, "%s", out);
    FILE *o = fopen(tmp, "wb");
    if (!o) DIE("%s: cannot write", out);
    setvbuf(o, NULL, _IOFBF, 4 << 20);
    uint32_t snd_n = (uint32_t)(k.fsb + fsb_n - (k.snd + 8));
    wr32(k.b + k.sndh + 16, fsb_n);
    wr32(k.b + k.snd + 4, snd_n);
    wr32(k.b + 4, (uint32_t)(k.fsb + fsb_n + (fsb_n & 1) - 8));
    fwrite(k.b, 1, k.fsb, o);
    fwrite(nfh, 1, 0x3c, o);
    fwrite(hdr, 1, nshs, o);
    fwrite(fh + 0x3c + shs, 1, nts, o);

    /* the samples: split in `threads` runs of about the same input (length times channels); the first run goes
     * straight into the bank, the others into part files appended after */
    taps_init();
    search_full = getenv("FSBFAD_FULL") != NULL;
    if (getenv("FSBFAD_KEEP")) search_keep = atoi(getenv("FSBFAD_KEEP"));
    if (getenv("FSBFAD_BELOW")) search_below = atoi(getenv("FSBFAD_BELOW"));
    const char *dump = getenv("FSBFAD_DUMP");
    FILE *dumplist = NULL;
    if (dump) { char dp[4096]; mkdir(dump, 0755); snprintf(dp, sizeof dp, "%s/list.txt", dump); dumplist = fopen(dp, "w"); threads = 1; }
    if (threads < 1) threads = 1;
    if (threads > 8) threads = 8;
    if ((uint32_t)threads > ns) threads = ns ? ns : 1;
    uint64_t total = 0;
    for (uint32_t i = 0; i < ns; i++) total += (uint64_t)sm[i].len_in * sm[i].ch;
    shared_done = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared_done == MAP_FAILED) DIE("mmap");
    *shared_done = 0;
    work wk[8]; pid_t th[8]; char part[8][4096];
    uint32_t at = 0; uint64_t acc = 0;
    for (int t = 0; t < threads; t++) {
        wk[t] = (work){ in, k.fsb, k.fsb_n, sm, at, at, ns, o, dump, dumplist };
        while (wk[t].last < ns && (t == threads - 1 || acc < total * (t + 1) / threads)) {
            acc += (uint64_t)sm[wk[t].last].len_in * sm[wk[t].last].ch; wk[t].last++;
        }
        at = wk[t].last;
        if (t > 0) {
            snprintf(part[t], sizeof part[t], "%s.part%d", out, t);
            if (!(wk[t].o = fopen(part[t], "wb+"))) DIE("%s: cannot write", part[t]);
            setvbuf(wk[t].o, NULL, _IOFBF, 4 << 20);
        }
    }
    for (int t = 1; t < threads; t++) if (wk[t].first == wk[t].last) wk[t].first = wk[t].last = ns;
    /* one process per share: libfmod systems in two threads of one process have deadlocked; o's buffer is empty
     * before the fork, and only the first child writes to it, at the shared file position */
    if (fflush(o)) DIE("%s: write failed", out);
    for (int t = 0; t < threads; t++) {
        if (wk[t].first >= wk[t].last) { th[t] = 0; continue; }
        fflush(stderr);
        th[t] = fork();
        if (th[t] < 0) DIE("fork");
        if (th[t] == 0) { worker(&wk[t]); exit(0); }
    }
    /* until every part ends: "progress DONE TOTAL" (input frames times channels) each second, on stdout */
    int left = 0;
    for (int t = 0; t < threads; t++) left += th[t] != 0;
    uint64_t said = (uint64_t)-1;
    while (left) {
        for (int t = 0; t < threads; t++) {
            int st = 0;
            if (!th[t]) continue;
            pid_t r = waitpid(th[t], &st, WNOHANG);
            if (r == 0) continue;
            if (r < 0 || !WIFEXITED(st) || WEXITSTATUS(st)) {
                for (int u = 0; u < threads; u++) if (th[u] && u != t) kill(th[u], SIGTERM);
                DIE("part %d of %s failed", t, in);
            }
            th[t] = 0; left--;
        }
        uint64_t d = *shared_done;
        if (d != said) { printf("progress %llu %llu\n", (unsigned long long)d, (unsigned long long)total); fflush(stdout); said = d; }
        if (left) usleep(500000);
    }
    if (fseek(o, 0, SEEK_END)) DIE("%s: seek", out);
    char *cp = malloc(4 << 20);
    for (int t = 1; t < threads; t++) {
        rewind(wk[t].o);
        size_t r;
        while ((r = fread(cp, 1, 4 << 20, wk[t].o)) > 0) if (fwrite(cp, 1, r, o) != r) DIE("%s: write failed", out);
        fclose(wk[t].o);
        remove(part[t]);
    }
    free(cp);
    if (dumplist) fclose(dumplist);
    if (fsb_n & 1) fputc(0, o);
    if (fflush(o) || fclose(o)) DIE("%s: write failed", out);
    fprintf(stderr, "fsbfad: %s: %u samples, FSB %zu -> %u bytes\n", out, ns, k.fsb_n, fsb_n);
    return 0;
}

static int decode(const char *in, const char *dir)
{
    FILE *f = fopen(in, "rb");
    if (!f) DIE("%s", in);
    fseek(f, 0, SEEK_END); size_t n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n);
    if (fread(b, 1, n, f) != n) DIE("short");
    fclose(f);
    uint32_t ns = rd32(b + 8), shs = rd32(b + 12), nts = rd32(b + 16);
    if (rd32(b + 24) != CODEC_FADPCM) DIE("not FADPCM");
    const uint8_t *p = b + 0x3c, *data = b + 0x3c + shs + nts;
    mkdir(dir, 0755);
    int16_t y[FRAME_SAMPLES * 8];
    for (uint32_t i = 0; i < ns; i++) {
        uint64_t m = rd64(p); p += 8;
        int next = m & 1, chi = (m >> 5) & 3, ch = chi == 0 ? 1 : chi == 1 ? 2 : chi == 2 ? 6 : 8;
        uint64_t off = ((m >> 7) & 0x7ffffff) * 32; uint32_t len = (uint32_t)(m >> 34);
        while (next) { uint32_t c = rd32(p); p += 4; next = c & 1; if ((c >> 25) == 1) ch = p[0]; p += (c >> 1) & 0xffffff; }
        char path[4096];
        snprintf(path, sizeof path, "%s/%05u.raw", dir, i);
        FILE *o = fopen(path, "wb");
        for (uint32_t fr = 0; fr < len / FRAME_SAMPLES; fr++) {
            int16_t one[FRAME_SAMPLES];
            for (int c = 0; c < ch; c++) {
                fad_decode(data + off + ((uint64_t)fr * ch + c) * FRAME, one);
                for (int k = 0; k < FRAME_SAMPLES; k++) y[k * ch + c] = one[k];
            }
            fwrite(y, 2, (size_t)FRAME_SAMPLES * ch, o);
        }
        fclose(o);
    }
    return 0;
}

/* weight BANK: "CODEC WEIGHT" on stdout, WEIGHT the frames times channels of its samples (the progress's
 * unit), from the headers alone; "none 0" and exit 4 for a bank without sample data */
static int weight(const char *in)
{
    bank k;
    if (bank_read(in, &k)) { printf("none 0\n"); return 4; }
    const uint8_t *fh = k.b + k.fsb, *p = fh + 0x3c;
    uint32_t ns = rd32(fh + 8);
    uint64_t w = 0;
    for (uint32_t i = 0; i < ns; i++) {
        uint64_t m = rd64(p); p += 8;
        int next = m & 1, chi = (m >> 5) & 3, ch = chi == 0 ? 1 : chi == 1 ? 2 : chi == 2 ? 6 : 8;
        while (next) { uint32_t c = rd32(p); p += 4; next = c & 1; if ((c >> 25) == 1) ch = p[0]; p += (c >> 1) & 0xffffff; }
        w += (m >> 34) * (uint64_t)ch;
    }
    uint32_t codec = rd32(fh + 24);
    printf("%s %llu\n", codec == CODEC_FADPCM ? "fadpcm" : codec == 15 ? "vorbis" : "other", (unsigned long long)w);
    return 0;
}

int main(int argc, char **argv)
{
    if ((argc == 4 || argc == 5) && !strcmp(argv[1], "convert")) return convert(argv[2], argv[3], argc == 5 ? atoi(argv[4]) : 2);
    if (argc == 2 && !strcmp(argv[1], "bench")) {      /* the filter, the rounding and the encoder alone */
        taps_init();
        search_full = getenv("FSBFAD_FULL") != NULL;
        if (getenv("FSBFAD_KEEP")) search_keep = atoi(getenv("FSBFAD_KEEP"));
        if (getenv("FSBFAD_BELOW")) search_below = atoi(getenv("FSBFAD_BELOW"));
        enum { N = 1 << 20 };
        float *x = malloc((N + TAPS + 8) * 4); int16_t *y = malloc(N * 2); uint8_t fr[FRAME]; fad_state st = { 0, 0 };
        for (int i = 0; i < N + TAPS + 8; i++) x[i] = 0.3f * sinf(i * 0.05f) + 0.1f * sinf(i * 0.71f);
        double t0 = now(); float acc = 0;
        for (int i = 0; i < N / 2; i++) acc += halfband(x + 2 * i);
        double t1 = now();
        for (int i = 0; i < N / 2; i++) y[i] = clamp16((int)lrintf(halfband(x + 2 * i) * 32768.0f));
        double t2 = now();
        for (int i = 0; i + FRAME_SAMPLES <= N / 2; i += FRAME_SAMPLES) fad_frame(&st, y + i, fr);
        double t3 = now();
        double t4 = now(); for (int i = 0; i < 100000; i++) acc += (float)now(); double t5 = now();
        printf("per output: halfband %.0f ns, with rounding %.0f ns, encode %.0f ns; clock read %.0f ns (%g)\n",
               (t1 - t0) / (N / 2) * 1e9, (t2 - t1) / (N / 2) * 1e9, (t3 - t2) / (N / 2) * 1e9, (t5 - t4) / 100000 * 1e9, acc > 0 ? 1.0 : 0.0);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "weight")) return weight(argv[2]);
    if (argc == 4 && !strcmp(argv[1], "decode")) return decode(argv[2], argv[3]);
    fprintf(stderr, "fsbfad convert IN.bank OUT.bank | fsbfad decode IN.fsb DIR\n");
    return 2;
}
