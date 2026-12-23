/* test_vertex_fog.c - the bound in gl12_fog_at_corners (01-gl12-fast-path.patch): for every triangle it accepts, the PowerVR fog
 * from an index interpolated between the corners stays within GL12_FOG_STEPS (+1 for the table's rounding) of the fog
 * from the index at each pixel. FOG_FN is the function's text, taken out of the patch by run.sh. */
#include <math.h>
#include <stdio.h>
#include FOG_FN

static double fog(double index)
{
    int i = (int)floor(index), k, s;
    if (i > 2047) i = 2047;   /* the texture clamps to its edge */
    k = i % 128; s = i / 128;
    return s >= 9 ? 0.0 : floor((k ? floor(256.0 * pow(2.0, -k / 128.0)) : 255.0) / pow(2.0, s));
}
static unsigned rng = 1;
static double frand(void) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.0; }

int main(void)
{
    double worst = 0, worst_all = 0;
    int accepted = 0, total = 0, t, s;
    for (t = 0; t < 400000; t++) {
        const double density = exp(log(1e3) + frand() * log(1e5));   /* 1e3 .. 1e8 */
        const double a = exp(frand() * log(5e4)), ratio = 1.0 + pow(frand(), 3) * 9.0;
        float z[3];
        int ok;
        z[t % 3] = (float)a; z[(t + 1) % 3] = (float)(a * ratio); z[(t + 2) % 3] = (float)(a * (1 + (ratio - 1) * frand()));
        ok = gl12_fog_at_corners((float)density, z);
        total++; accepted += ok;
        for (s = 0; s <= 32; s++) {
            const double u = s / 32.0, zp = a * (1 + (ratio - 1) * u);
            const double at = density / a * (1 - u) + density / (a * ratio) * u, e = fabs(fog(at) - fog(density / zp));
            if (e > worst_all) worst_all = e;
            if (ok && e > worst) worst = e;
        }
    }
    {
        const float behind[3] = {-5, 100, 200}, flat[3] = {500, 500, 500};
        if (gl12_fog_at_corners(1e6f, behind) || !gl12_fog_at_corners(1e6f, flat)) { puts("FAIL: edge cases"); return 1; }
    }
    printf("accepted %d of %d; worst error accepted %.0f, over all %.0f (steps of 256)\n", accepted, total, worst, worst_all);
    if (worst > GL12_FOG_STEPS + 1 || !accepted || accepted == total) { puts("FAIL"); return 1; }
    puts("PASS");
    return 0;
}
