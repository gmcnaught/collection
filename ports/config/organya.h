/* organya.h - Cave Story's music for music.c: Organya, Studio Pixel's own sequencer, whose songs (.org) the
 * game plays on sixteen tracks, eight of melody and eight of drums. No audio is stored: a song is notes, and
 * the sound is made here as the game makes it, from the files its engine's nxextract takes out of
 * Doukutsu.exe at the first start (ports/cavestory): data/org/NAME.org, data/wavetable.dat (the melody's
 * hundred waves of 256 samples) and the drums' PixTone sounds in data/pxt.
 *
 * A song: "Org-01" to "Org-03", a step's length in ms, two bytes of the bar, the loop's first step and its
 * end; sixteen tracks of a pitch offset (1000 none), a wave's or drum's number, the "pi" flag and a note
 * count; then per track the notes' steps (32 bits each), keys, lengths, volumes and pans, a byte each (0xFF:
 * as before).
 *
 * A melody note loops its wave, at the octave's size (OCT: 256 samples in the lowest two octaves down to 8
 * in the highest, every 256/size-th sample of the wave) and at size * FREQ[key] * par / 8 + pitch - 1000
 * samples a second. At its end it plays the wave it is in to the end, so nothing clicks; the next note takes
 * the track's other voice meanwhile. A "pi" track's wave is several of them long (OCT's third number), so its
 * notes end later. A drum track plays its sound once at key * 800 + 100 samples a second: the sound of the
 * track's place among the eight, not of the drum the file names. Volume v is (v * 100 / 127 - 255) * 8
 * hundredths of a decibel, pan p takes PAN[p] - 256 tenths of one from the other side: the game's sound card
 * calls, done here as arithmetic.
 *
 * A PixTone sound (.pxt, a text of "name :value" lines) is up to four parts added up, each a wave (sine,
 * triangle, saw up, saw down, square, noise) whose pitch and volume two more such waves bend, under an
 * envelope of three points, at 22050 Hz.
 *
 * Needs rd16 and rd32 (music.c). */
#ifndef PND_ORGANYA_H
#define PND_ORGANYA_H
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ORG_RATE 44100
#define ORG_MELODY 8
#define ORG_TRACKS 16
#define ORG_DRUMS (ORG_TRACKS - ORG_MELODY)

typedef struct {
    int32_t x;
    uint8_t y, len, vol, pan;
} org_note;

typedef struct {                        /* a sound as it plays */
    const int8_t *d;                    /* its samples */
    unsigned n, step;                   /* how many it plays, the samples between two of them (1 a drum's) */
    double pos, inc;                    /* where it is, what a frame adds */
    int on, loop, wave;                 /* playing, around and around, a melody's wave (not a drum) */
} org_voice;

typedef struct {
    unsigned wait, repeat, end;         /* a step's ms, the loop's first step, its end */
    struct {
        unsigned freq, wave, pipi, n;
        org_note *notes;
    } tr[ORG_TRACKS];
    int8_t wave[100][256];
    int8_t *drum[ORG_DRUMS];
    unsigned drum_n[ORG_DRUMS];
    int loops;                          /* notes lie in the loop: it plays on (a fanfare's does not) */
    /* as it plays */
    unsigned step, spt, left;           /* the step, a step's frames, the frames left of it */
    unsigned next[ORG_TRACKS];          /* each track's next note */
    int key[ORG_MELODY], twin[ORG_MELODY], len[ORG_MELODY];     /* the key sounding (-1 none), its voice, its steps left */
    int vol[ORG_TRACKS], pan[ORG_TRACKS];
    float gl[ORG_TRACKS], gr[ORG_TRACKS];
    org_voice v[ORG_MELODY][2], dv[ORG_TRACKS - ORG_MELODY];
} org_song;

/* ---- PixTone ---------------------------------------------------------------------------------- */

static int8_t org_model[6][256];
static int org_model_ok;

static void org_models(void)
{
    if (org_model_ok)
        return;
    int i, a;
    for (i = 0; i < 256; i++)
        org_model[0][i] = (int8_t)(sin(i * 6.283184 / 256.0) * 64.0);
    for (a = 0, i = 0; i < 0x40; i++, a++)
        org_model[1][i] = (int8_t)a;
    for (a = 0; i < 0xC0; i++, a++)
        org_model[1][i] = (int8_t)(0x40 - a);
    for (a = 0; i < 0x100; i++, a++)
        org_model[1][i] = (int8_t)(a - 0x40);
    for (i = 0; i < 256; i++)
        org_model[2][i] = (int8_t)(i / 2 - 0x40);
    for (i = 0; i < 256; i++)
        org_model[3][i] = (int8_t)(0x40 - i / 2);
    for (i = 0; i < 256; i++)
        org_model[4][i] = (int8_t)(i < 0x80 ? 0x40 : -0x40);
    /* the noise: the numbers of the C library the game was built with, from the seed 0 */
    uint32_t seed = 0;
    for (i = 0; i < 256; i++) {
        seed = seed * 214013u + 2531011u;
        org_model[5][i] = (int8_t)((int8_t)((seed >> 16) & 0xFF) / 2);
    }
    org_model_ok = 1;
}

/* a .pxt file's sound: its 8-bit samples (22050 Hz) and their number, NULL none */
static int8_t *org_pxt(const char *path, unsigned *outn)
{
    *outn = 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return NULL;
    double v[4][21];
    int nv = 0;
    char line[160];
    while (nv < 84 && fgets(line, sizeof line, f)) {
        if (strchr(line, '{'))
            break;
        char *c = strchr(line, ':');
        if (c)
            v[nv / 21][nv % 21] = atof(c + 1), nv++;
    }
    fclose(f);
    int parts = nv / 21;
    unsigned size = 0;
    for (int p = 0; p < parts; p++)
        if (v[p][0] != 0 && v[p][1] > size && v[p][1] <= 200000)
            size = (unsigned)v[p][1];
    if (!size)
        return NULL;
    int *mix = calloc(size, sizeof *mix);
    int8_t *out = malloc(size);
    if (!mix || !out) {
        free(mix);
        free(out);
        return NULL;
    }
    org_models();
    for (int p = 0; p < parts; p++) {
        const double *q = v[p];
        int n = (int)q[1];
        int mm = (int)q[2], pm = (int)q[6], vm = (int)q[10];
        if (q[0] == 0 || n <= 0 || n > (int)size || mm < 0 || mm > 5 || pm < 0 || pm > 5 || vm < 0 || vm > 5)
            continue;
        /* the envelope: from its first value through three points to 0 at the end */
        int8_t env[256];
        int ini = (int)q[14], ax = (int)q[15], ay = (int)q[16], bx = (int)q[17], by = (int)q[18], cx = (int)q[19], cy = (int)q[20];
        double e = ini;
        int i = 0;
        for (; i < ax && i < 256; i++)
            env[i] = (int8_t)e, e += ((double)ay - ini) / ax;
        for (e = ay; i < bx && i < 256; i++)
            env[i] = (int8_t)e, e += ((double)by - ay) / (double)(bx - ax);
        for (e = by; i < cx && i < 256; i++)
            env[i] = (int8_t)e, e += ((double)cy - by) / (double)(cx - bx);
        for (e = cy; i < 256; i++)
            env[i] = (int8_t)e, e -= cy / (double)(256 - cx);
        double dm = q[5], dp = q[9], dv = q[13];
        double d1 = q[3] == 0 ? 0 : 256.0 / (n / q[3]), d2 = q[7] == 0 ? 0 : 256.0 / (n / q[7]);
        double d3 = q[11] == 0 ? 0 : 256.0 / (n / q[11]);
        int mt = (int)q[4], pt = (int)q[8], vt = (int)q[12];
        for (i = 0; i < n; i++) {
            int a = (int)dm & 255, b = (int)dp & 255, c = (int)dv & 255, d = (int)((double)(i * 256) / n);
            mix[i] += org_model[mm][a] * mt / 64 * (org_model[vm][c] * vt / 64 + 64) / 64 * env[d] / 64;
            int pv = org_model[pm][b];
            if (pv < 0)
                dm += d1 - d1 * 0.5 * -pv * pt / 64.0 / 64.0;
            else
                dm += d1 + d1 * 2 * pv * pt / 64.0 / 64.0;
            dp += d2, dv += d3;
        }
    }
    for (unsigned i = 0; i < size; i++)
        out[i] = (int8_t)(mix[i] > 127 ? 127 : mix[i] < -127 ? -127 : mix[i]);
    free(mix);
    *outn = size;
    return out;
}

/* ---- a song ------------------------------------------------------------------------------------ */

static void org_free(org_song *s)
{
    if (!s)
        return;
    for (int i = 0; i < ORG_TRACKS; i++)
        free(s->tr[i].notes);
    for (int i = 0; i < ORG_DRUMS; i++)
        free(s->drum[i]);
    free(s);
}

/* the song of the file path, its waves and drums from the folder two above it (data/), NULL none */
static org_song *org_load(const char *path)
{
    /* the drums: the game gives each drum track its sound by the track's place (bass, snare, the two hi-hats,
     * tom, percussion, and none for the last two), whatever drum the song's file names for it */
    static const unsigned char DRUM_PXT[ORG_DRUMS] = { 0x96, 0x97, 0x98, 0x99, 0x9a, 0x9b, 0, 0 };
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    uint8_t h[18 + 6 * ORG_TRACKS];
    org_song *s = calloc(1, sizeof *s);
    if (!s || fread(h, 1, sizeof h, f) != sizeof h || memcmp(h, "Org-0", 5) || h[5] < '1' || h[5] > '3')
        goto bad;
    s->wait = rd16(h + 6), s->repeat = rd32(h + 10), s->end = rd32(h + 14);
    if (!s->wait || s->wait > 2000 || !s->end || s->end > 1000000 || s->repeat >= s->end)
        goto bad;
    for (int i = 0; i < ORG_TRACKS; i++) {
        const uint8_t *t = h + 18 + 6 * i;
        s->tr[i].freq = rd16(t), s->tr[i].wave = t[2], s->tr[i].pipi = h[5] == '1' ? 0 : t[3], s->tr[i].n = rd16(t + 4);
    }
    for (int i = 0; i < ORG_TRACKS; i++) {
        unsigned n = s->tr[i].n;
        if (!n)
            continue;
        uint8_t *d = malloc(n * 8u);
        org_note *o = s->tr[i].notes = calloc(n, sizeof *o);
        if (!d || !o || fread(d, 1, n * 8u, f) != n * 8u) {
            free(d);
            goto bad;
        }
        for (unsigned k = 0; k < n; k++) {
            o[k].x = (int32_t)rd32(d + 4 * k);
            o[k].y = d[4 * n + k], o[k].len = d[5 * n + k], o[k].vol = d[6 * n + k], o[k].pan = d[7 * n + k];
            if (o[k].y != 0xFF && (unsigned)o[k].x >= s->repeat && (unsigned)o[k].x < s->end)
                s->loops = 1;
        }
        free(d);
    }
    fclose(f);
    f = NULL;
    /* data/org/NAME.org: the waves and the drums beside its folder */
    char dir[600], p[700];
    snprintf(dir, sizeof dir, "%s", path);
    for (int k = 0; k < 2; k++) {
        char *sl = strrchr(dir, '/');
        if (sl)
            *sl = 0;
    }
    snprintf(p, sizeof p, "%s/wavetable.dat", dir);
    if (!(f = fopen(p, "rb")) || fread(s->wave, 1, sizeof s->wave, f) != sizeof s->wave)
        goto bad;
    fclose(f);
    for (int i = 0; i < ORG_DRUMS; i++)
        if (DRUM_PXT[i]) {
            snprintf(p, sizeof p, "%s/pxt/fx%02x.pxt", dir, DRUM_PXT[i]);
            s->drum[i] = org_pxt(p, &s->drum_n[i]);
        }
    s->spt = (unsigned)((uint64_t)ORG_RATE * s->wait / 1000);
    if (!s->spt)
        s->spt = 1;
    return s;
bad:
    if (f)
        fclose(f);
    org_free(s);
    return NULL;
}

/* the song's frames played on its own: to the loop's end, the loop once more and fade more of it (the
 * fade out is the caller's), a song without a loop once with a second for its last notes */
static uint64_t org_frames(const org_song *s, unsigned fade)
{
    uint64_t steps = s->loops ? (uint64_t)s->end + (s->end - s->repeat) : s->end;
    return steps * s->spt + (s->loops ? fade : ORG_RATE);
}

static void org_reset(org_song *s)
{
    s->step = 0, s->left = 0;
    memset(s->next, 0, sizeof s->next);
    memset(s->v, 0, sizeof s->v);
    memset(s->dv, 0, sizeof s->dv);
    for (int i = 0; i < ORG_TRACKS; i++)
        s->vol[i] = 200, s->pan[i] = 6;
    for (int i = 0; i < ORG_MELODY; i++)
        s->key[i] = -1, s->twin[i] = 0, s->len[i] = 0;
}

static void org_gain(org_song *s, int i)
{
    static const int PAN[13] = { 0, 43, 86, 129, 172, 215, 256, 297, 340, 383, 426, 469, 512 };
    float g = powf(10.0f, (s->vol[i] * 100 / 0x7F - 255) * 8 / 2000.0f);
    int p = (PAN[s->pan[i] > 12 ? 6 : s->pan[i]] - 256) * 10;
    s->gl[i] = p > 0 ? g * powf(10.0f, -p / 2000.0f) : g;
    s->gr[i] = p < 0 ? g * powf(10.0f, p / 2000.0f) : g;
}

/* one step of the song: the notes that start on it, the ones that end */
static void org_step(org_song *s)
{
    static const struct { unsigned size, par, cycles; } OCT[8] = { { 256, 1, 4 }, { 256, 2, 8 }, { 128, 4, 12 }, { 128, 8, 16 },
                                                                 { 64, 16, 20 }, { 32, 32, 24 }, { 16, 64, 28 }, { 8, 128, 32 } };
    static const unsigned FREQ[12] = { 262, 277, 294, 311, 330, 349, 370, 392, 415, 440, 466, 494 };
    if (s->step >= s->end) {
        if (!s->loops)
            return;                     /* played once: the voices ring out */
        s->step = s->repeat;
        for (int i = 0; i < ORG_TRACKS; i++) {
            unsigned k = 0;
            while (k < s->tr[i].n && (unsigned)s->tr[i].notes[k].x < s->repeat)
                k++;
            s->next[i] = k;
        }
    }
    for (int i = 0; i < ORG_TRACKS; i++) {
        const org_note *o = s->next[i] < s->tr[i].n ? &s->tr[i].notes[s->next[i]] : NULL;
        if (o && (unsigned)o->x == s->step) {
            if (o->pan != 0xFF)
                s->pan[i] = o->pan;
            if (o->vol != 0xFF)
                s->vol[i] = o->vol;
            if (o->y != 0xFF && i < ORG_MELODY && s->tr[i].wave < 100 && o->y < 96) {
                if (s->key[i] >= 0) {   /* the one sounding ends with its wave, the other voice starts */
                    s->v[i][s->twin[i]].loop = 0;
                    s->twin[i] ^= 1;
                }
                unsigned oc = o->y / 12u;
                org_voice *v = &s->v[i][s->twin[i]];
                v->d = s->wave[s->tr[i].wave];
                v->step = 256 / OCT[oc].size;
                v->n = OCT[oc].size * (s->tr[i].pipi ? OCT[oc].cycles : 1);
                double hz = (double)(OCT[oc].size * FREQ[o->y % 12u]) * OCT[oc].par / 8 + ((double)s->tr[i].freq - 1000);
                v->inc = (hz < 100 ? 100 : hz) / ORG_RATE;
                v->pos = 0, v->on = 1, v->loop = 1, v->wave = 1;
                s->key[i] = o->y, s->len[i] = o->len;
            } else if (o->y != 0xFF && i >= ORG_MELODY && s->drum[i - ORG_MELODY]) {
                org_voice *v = &s->dv[i - ORG_MELODY];
                v->d = s->drum[i - ORG_MELODY], v->n = s->drum_n[i - ORG_MELODY], v->step = 1;
                v->inc = (o->y * 800.0 + 100.0) / ORG_RATE;
                v->pos = 0, v->on = 1, v->loop = 0, v->wave = 0;
            }
            s->next[i]++;
        }
        if (i < ORG_MELODY) {
            if (s->len[i] == 0 && s->key[i] >= 0) {
                s->v[i][s->twin[i]].loop = 0;
                s->key[i] = -1;
            }
            if (s->len[i] > 0)
                s->len[i]--;
        }
        org_gain(s, i);
    }
    s->step++;
}

static inline void org_voice_mix(org_voice *v, float gl, float gr, float *l, float *r)
{
    if (!v->on)
        return;
    unsigned i0 = (unsigned)v->pos, i1 = i0 + 1;
    float fr = (float)(v->pos - i0), a, b;
    if (v->wave) {                      /* around its 256 samples */
        a = v->d[(i0 * v->step) & 255], b = v->d[(i1 * v->step) & 255];
    } else {
        a = v->d[i0], b = i1 < v->n ? v->d[i1] : 0;
    }
    float x = a + (b - a) * fr;
    *l += x * gl, *r += x * gr;
    v->pos += v->inc;
    if (v->pos >= v->n) {
        if (v->loop)
            v->pos -= v->n * floor(v->pos / v->n);
        else
            v->on = 0;
    }
}

/* the song's next frames: 16-bit stereo, interleaved */
static void org_make(org_song *s, int16_t *out, int frames)
{
    for (int f = 0; f < frames; f++) {
        if (!s->left) {
            org_step(s);
            s->left = s->spt;
        }
        s->left--;
        float l = 0, r = 0;
        for (int i = 0; i < ORG_MELODY; i++) {
            org_voice_mix(&s->v[i][0], s->gl[i], s->gr[i], &l, &r);
            org_voice_mix(&s->v[i][1], s->gl[i], s->gr[i], &l, &r);
        }
        for (int i = ORG_MELODY; i < ORG_TRACKS; i++)
            org_voice_mix(&s->dv[i - ORG_MELODY], s->gl[i], s->gr[i], &l, &r);
        /* eight bits to sixteen, with room for the tracks together: the game's loudest songs (its last battle,
         * Gravity) come to nine tenths of full scale */
        l *= 180.0f, r *= 180.0f;
        out[2 * f] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        out[2 * f + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
}
#endif
