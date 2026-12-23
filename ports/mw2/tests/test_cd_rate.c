/* test_cd_rate.c - glview.c's cd_resampled (CD music at the mixer's 48 kHz) on sine waves: the error against the wave itself
 * and against a wave asked for in blocks of changing sizes. run.sh takes the function out of the patch. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define CDA_SAMPLE_RATE 44100
typedef struct { double hz; long at, len; } cdaudio;
static size_t cdaudio_render(cdaudio *cd, float *out, size_t frames)
{
    size_t i;
    for (i = 0; i < frames && cd->at < cd->len; i++, cd->at++) {
        out[i * 2] = (float)(0.5 * sin(2 * 3.14159265358979 * cd->hz * (double)cd->at / 44100));
        out[i * 2 + 1] = -out[i * 2];
    }
    return i;
}
#include "cd_resampled.inc"

int main(void)
{
    static const double hz[] = {100, 1000, 5000, 10000};
    static const double limit[] = {1e-5, 5e-4, 5e-2, 0.35};   /* (a cubic's own droop near the top) */
    static cdaudio cd[4];
    static float out[48000 * 2];
    int bad = 0;
    for (int k = 0; k < 4; k++) {
        size_t n = 0, block = 1024;
        double worst = 0;
        cd[k].hz = hz[k]; cd[k].len = 1000000;
        while (n + 2048 <= 48000) { n += cd_resampled(&cd[k], out + n * 2, block, 48000); block = block == 1024 ? 512 : block == 512 ? 2047 : 1024; }
        for (size_t i = 100; i < n; i++) {   /* output frame i lies at i x 0.91875 - 3 of the disc's (the window's 4 frames) */
            const double want = 0.5 * sin(2 * 3.14159265358979 * hz[k] * ((double)i * 44100 / 48000 - 3) / 44100);
            const double e = fabs(out[i * 2] - want), e2 = fabs(out[i * 2 + 1] + want);
            if (e > worst) worst = e;
            if (e2 > worst) worst = e2;
        }
        printf("cd rate: %5.0f Hz, worst error %.2e of 0.5%s\n", hz[k], worst, worst > limit[k] * 0.5 ? "  FAIL" : "");
        bad |= worst > limit[k] * 0.5;
    }
    cd[3].len = cd[3].at;   /* the track's end: silence, then nothing */
    cd_resampled(&cd[3], out, 1024, 48000);
    if (cd_resampled(&cd[3], out, 1024, 48000) != 0) { printf("cd rate: goes on after the track's end  FAIL\n"); bad = 1; }
    return bad;
}
