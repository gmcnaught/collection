/* scene.c - The 3D scene behind Pinedra Collection's menus (scene.h), in the logo's linework: a faint
 * grid floor running toward a dim yellow horizon, wireframe polyhedra (Pinedra: Pineda and
 * polyhedra) turning above it, their edges yellow and white lines, the faces left open as the
 * mark's are, and dust. Cheap in pixels: the core fills about a pixel a clock, so the sky is the
 * clear colour and the large layers are kept to bands.
 *
 * That is the Pinedra theme's scene. The horizon's line and its glow, in the theme's accent, are every
 * theme's (ui.h, ui_theme). The Christmas theme has four candles and a snow of polygons in the grid's and
 * the polyhedra's place, the new year's theme stars, fireworks and the year in big digits. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "scene.h"
#include "season.h"
#include "splash_mesh.h"
#include "ui.h"

#define PI 3.14159265f

typedef struct { float x, y, z; } v3;
static v3 V(float x, float y, float z) { v3 r = { x, y, z }; return r; }
static v3 add(v3 a, v3 b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static v3 sub(v3 a, v3 b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static v3 scl(v3 a, float s) { return V(a.x * s, a.y * s, a.z * s); }
static float dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static v3 cross(v3 a, v3 b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static v3 norm(v3 a) { float l = sqrtf(dot(a, a)); return l > 0 ? scl(a, 1 / l) : a; }

typedef struct { float m[9]; } m3;
static m3 rot(v3 axis, float ang)
{
    v3 u = norm(axis);
    float c = cosf(ang), s = sinf(ang), t = 1 - c;
    m3 r = { { t * u.x * u.x + c, t * u.x * u.y - s * u.z, t * u.x * u.z + s * u.y,
               t * u.x * u.y + s * u.z, t * u.y * u.y + c, t * u.y * u.z - s * u.x,
               t * u.x * u.z - s * u.y, t * u.y * u.z + s * u.x, t * u.z * u.z + c } };
    return r;
}
static v3 mul(const m3 *m, v3 v)
{
    return V(m->m[0] * v.x + m->m[1] * v.y + m->m[2] * v.z, m->m[3] * v.x + m->m[4] * v.y + m->m[5] * v.z,
             m->m[6] * v.x + m->m[7] * v.y + m->m[8] * v.z);
}

static unsigned rng = 0x9E3779B9u;
static float rnd(void) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.0f; }

/* ---- the polyhedra ------------------------------------------------------------------------- */

#define MAXPV 12
#define MAXPF 20
typedef struct {
    int nv, nf, ne;
    v3 v[MAXPV];
    int f[MAXPF][3];
    int e[30][2];
} solid;
static solid solids[3];

static void solid_finish(solid *s)
{
    /* faces outward and counter-clockwise, the edges once each */
    s->ne = 0;
    for (int i = 0; i < s->nf; i++) {
        v3 a = s->v[s->f[i][0]], b = s->v[s->f[i][1]], c = s->v[s->f[i][2]];
        v3 n = cross(sub(b, a), sub(c, a));
        if (dot(n, add(add(a, b), c)) < 0) {
            int t = s->f[i][1];
            s->f[i][1] = s->f[i][2], s->f[i][2] = t;
        }
        for (int k = 0; k < 3; k++) {
            int p = s->f[i][k], q = s->f[i][(k + 1) % 3], dup = 0;
            for (int j = 0; j < s->ne; j++)
                if ((s->e[j][0] == p && s->e[j][1] == q) || (s->e[j][0] == q && s->e[j][1] == p))
                    dup = 1;
            if (!dup)
                s->e[s->ne][0] = p, s->e[s->ne][1] = q, s->ne++;
        }
    }
}

static void solids_init(void)
{
    solid *t = &solids[0];
    static const float tv[4][3] = { { 1, 1, 1 }, { -1, -1, 1 }, { -1, 1, -1 }, { 1, -1, -1 } };
    static const int tf[4][3] = { { 0, 1, 2 }, { 0, 3, 1 }, { 0, 2, 3 }, { 1, 3, 2 } };
    t->nv = 4, t->nf = 4;
    for (int i = 0; i < 4; i++)
        t->v[i] = scl(V(tv[i][0], tv[i][1], tv[i][2]), 0.62f);
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 3; k++)
            t->f[i][k] = tf[i][k];
    solid_finish(t);

    solid *o = &solids[1];
    o->nv = 6, o->nf = 8;
    o->v[0] = V(1, 0, 0), o->v[1] = V(-1, 0, 0), o->v[2] = V(0, 1, 0);
    o->v[3] = V(0, -1, 0), o->v[4] = V(0, 0, 1), o->v[5] = V(0, 0, -1);
    int n = 0;
    for (int a = 0; a < 2; a++)
        for (int b = 2; b < 4; b++)
            for (int c = 4; c < 6; c++)
                o->f[n][0] = a, o->f[n][1] = b, o->f[n][2] = c, n++;
    solid_finish(o);

    solid *ic = &solids[2];
    const float p = 1.618034f, k = 1 / sqrtf(1 + p * p);
    static const float iv[12][3] = { { -1, 1, 0 }, { 1, 1, 0 }, { -1, -1, 0 }, { 1, -1, 0 }, { 0, -1, 1 }, { 0, 1, 1 },
                                     { 0, -1, -1 }, { 0, 1, -1 }, { 1, 0, -1 }, { 1, 0, 1 }, { -1, 0, -1 }, { -1, 0, 1 } };
    static const int ifc[20][3] = { { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 },
                                    { 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
                                    { 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 },
                                    { 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 } };
    ic->nv = 12, ic->nf = 20;
    for (int i = 0; i < 12; i++) {
        float x = iv[i][0], y = iv[i][1], z = iv[i][2];
        /* (±1, ±p, 0) and its rotations, from the table's unit pattern */
        float vx = x == 0 ? 0 : x, vy = y == 0 ? 0 : y, vz = z == 0 ? 0 : z;
        if (i < 4)
            vy *= p;
        else if (i < 8)
            vz *= p;
        else
            vx *= p;
        ic->v[i] = scl(V(vx, vy, vz), k);
    }
    for (int i = 0; i < 20; i++)
        for (int j = 0; j < 3; j++)
            ic->f[i][j] = ifc[i][j];
    solid_finish(ic);
}

/* The horizon's line halfway between Config's header (the tabs and the logo) and its pages (the
 * games; 0.11.9): scene_draw's off-centre frustum puts it there. The polyhedra, which floated above
 * eye level (the camera 2.1 units up, they 1.4 to 6.9) and so above the horizon, would then be out
 * of the picture: the camera is 6 units up and they float 1 to 4.6 units over the floor, below eye
 * level, over the floor between the horizon and the middle of the screen. (Tried at 640 x 480 and
 * 1280 x 720: the camera at 4.5 kept them closer to the horizon; unchanged, they went into the
 * header.) */
#ifndef CAM_Y
#define CAM_Y 6.0f
#endif
#ifndef OBJ_Y0
#define OBJ_Y0 1.0f
#define OBJ_YR 3.6f
#endif
static const v3 CAM = { 0, CAM_Y, 6 };
static const float PITCH = 7;           /* degrees down */

#define NOBJ 9
static struct {
    int solid;
    v3 pos, axis;                       /* pos: where it starts, x then drifting */
    float size, spin, bob, phase;
    unsigned edge;
    float bright;
    float vx, range, wave;              /* the drift: sideways, within -range..range; the slow wave's rate */
} obj[NOBJ];
#define DRIFT_W 0.9f                    /* half a 16:9 screen's width at a distance of 1 (tan 26 x 16/9 = 0.87), and some */

#define NDUST 110                       /* the polyhedra's dust: the first 60; the snow: all */
static struct { v3 p; float s, a, sp; } dust[NDUST];

/* Christmas' snow of polygons: crystals with twigs, plain six-armed stars and hexagons, each tumbling as it
 * falls. Near ones large, far ones small and many. */
#define NFLAKE 230
#define FLAKE_FRONT 0.15f               /* this share of them falls in front of the pages (scene_front), anywhere */
static struct {
    v3 p, axis;                         /* where it starts (its height: how far down its way), what it turns about */
    float size, spin, phase, fall, sway, top, way, bright;     /* top: where its way begins; way: its length */
    int kind;                           /* 0: a crystal, 1: a star, 2: a hexagon */
    int front;
} flake[NFLAKE];

void scene_init(void)
{
    solids_init();
    for (int i = 0; i < NOBJ; i++) {
        obj[i].solid = i % 3;
        float side = (i % 2) ? 1 : -1;
        obj[i].pos = V(side * (3.5f + rnd() * 11), OBJ_Y0 + rnd() * OBJ_YR, -6 - rnd() * 26);
        obj[i].axis = V(rnd() - 0.5f, 1, rnd() - 0.5f);
        obj[i].size = 0.7f + rnd() * 1.5f;
        obj[i].spin = 0.15f + rnd() * 0.35f;
        obj[i].bob = 0.15f + rnd() * 0.3f;
        obj[i].phase = rnd() * 6.28f;
        obj[i].edge = (i % 3 == 2);         /* 1: white, 0: the accent */
        obj[i].bright = 0.6f + rnd() * 0.4f;
    }
    for (int i = 0; i < 60; i++) {
        dust[i].p = V((rnd() - 0.5f) * 50, rnd() * 12, -rnd() * 60);
        dust[i].s = 0.03f + rnd() * 0.06f;
        dust[i].a = 0.2f + rnd() * 0.5f;
        dust[i].sp = 0.1f + rnd() * 0.3f;
    }
    /* the drift (0.11.4: the polyhedra move slowly over the screen as they turn): each crosses the
     * screen sideways in 60 to 120 s, either way, out of sight at one side and in again at the
     * other, outside a 16:9 screen with room for its size; up and down a little in a slow wave.
     * Each starts anywhere along its way and goes its own direction: sent toward the middle first,
     * from both sides, they met there in a heap after 20 s */
    for (int i = 0; i < NOBJ; i++) {
        float d = CAM.z - obj[i].pos.z;
        obj[i].range = d * DRIFT_W + 2.5f * obj[i].size;
        obj[i].pos.x = (rnd() * 2 - 1) * obj[i].range;
        obj[i].vx = (rnd() < 0.5f ? -1 : 1) * 2 * 0.65f * d / (60 + rnd() * 60);
        obj[i].wave = 0.03f + rnd() * 0.04f;
    }
    /* the snow's further flakes, after everything the polyhedra's scene takes from the random numbers,
     * so that it stays as it was */
    for (int i = 60; i < NDUST; i++) {
        dust[i].p = V((rnd() - 0.5f) * 50, rnd() * 12, -rnd() * 60);
        dust[i].s = 0.03f + rnd() * 0.06f;
        dust[i].a = 0.2f + rnd() * 0.5f;
        dust[i].sp = 0.1f + rnd() * 0.3f;
    }
    /* the polygons: a sixth crystals, the rest stars and hexagons; spread over the depth so that as many
     * are near as far (the square root), each over the width and the height the camera sees there */
    for (int i = 0; i < NFLAKE; i++) {
        float d = 4 + 38 * powf(rnd(), 0.7f);               /* its distance from the camera */
        flake[i].kind = i % 6 == 0 ? 0 : i % 6 < 4 ? 1 : 2;
        /* its way: from above the picture's top edge to below its bottom edge at that distance (the camera
         * sees 0.2 of the distance up to the top and 0.9 down to the bottom), so the snow falls over the
         * whole picture whatever the depth */
        flake[i].top = CAM_Y + 0.22f * d + 1;
        flake[i].way = 1.14f * d + 2;
        flake[i].p = V((rnd() * 2 - 1) * (d * DRIFT_W + 1), rnd() * flake[i].way, CAM.z - d);
        flake[i].axis = V(rnd() - 0.5f, rnd() - 0.5f, rnd() - 0.5f);
        flake[i].size = flake[i].kind == 0 ? 0.30f + rnd() * 0.45f : 0.12f + rnd() * 0.24f;
        flake[i].spin = 0.4f + rnd() * 1.1f;
        flake[i].phase = rnd() * 6.28f;
        flake[i].fall = 0.35f + rnd() * 0.55f;
        flake[i].sway = 0.15f + rnd() * 0.35f;
        flake[i].bright = 0.55f + rnd() * 0.45f;
        flake[i].front = rnd() < FLAKE_FRONT;
    }
}

/* ---- drawing ------------------------------------------------------------------------------- */


static void put3(v3 p, col c) { vb_put(p.x, p.y, p.z, 0, 0, c); }

/* No line thinner on the screen than MIN_PX (the floor's lines coming from the horizon toward the
 * viewer flickered like noise in the middle of the screen). The core takes two samples a pixel: a
 * line thinner than their spacing lies between them or on them depending on where it is, and as it
 * moves it comes and goes, along all its length or in pieces. The floor's lines across, 0.045 units
 * wide, were under half a pixel high from about 10 units away, so the band below the horizon blinked
 * as they scrolled; the far edges of the polyhedra and the dust the same way. Where a line would be
 * thinner it is drawn MIN_PX wide and as much fainter (all three are added light: the same light
 * over more pixels), so it fades into the distance instead of flickering. */
#define MIN_PX 1.5f

/* the screen's pixels per world unit along dir at p (scene_draw's camera and projection), 0 near
 * or behind the camera */
static float px_per(v3 p, v3 dir)
{
    static float cp, sp, tn;     /* (once: Christmas' snow asks this some thousand times a frame) */
    if (tn == 0)
        cp = cosf(PITCH * PI / 180), sp = sinf(PITCH * PI / 180), tn = tanf(26 * PI / 180);
    float f = ui_H / 2 / tn;
    float sx[2], sy[2];
    for (int i = 0; i < 2; i++) {
        v3 e = sub(i ? add(p, scl(dir, 0.01f)) : p, CAM);
        float y = e.y * cp - e.z * sp, z = e.y * sp + e.z * cp;    /* glRotatef(PITCH, 1, 0, 0) */
        if (z > -0.2f)
            return 0;
        sx[i] = f * e.x / -z, sy[i] = f * y / -z;
    }
    return hypotf(sx[1] - sx[0], sy[1] - sy[0]) / 0.01f;
}

/* a width w along dir at p, at least MIN_PX on the screen; *a fainter by as much as it grew */
static float widen(v3 p, v3 dir, float w, float *a)
{
    float k = px_per(p, dir);
    if (k <= 0 || w * k >= MIN_PX)
        return w;
    float w2 = MIN_PX / k;
    *a *= w / w2;
    return w2;
}

static void quad3(v3 a, v3 b, v3 c, v3 d, col ca, col cb, col cc, col cd)
{
    put3(a, ca); put3(b, cb); put3(c, cc);
    put3(a, ca); put3(c, cc); put3(d, cd);
}

/* a line on the floor (y = 0) from a to b, w wide (at least MIN_PX on the screen: widen), its
 * colour fading with distance; in n short pieces: the core walks a triangle's whole bounding box,
 * and a long diagonal line's box is half the screen. A line across (along x) is seen in the middle
 * of the screen: its width there, where its ends far off to the sides would make it less */
static void floor_line(v3 a, v3 b, float w, col c, float fade_far, int n)
{
    v3 d = norm(sub(b, a)), side = V(-d.z, 0, d.x);
    int across = fabsf(d.x) > fabsf(d.z);
    for (int i = 0; i < n; i++) {
        v3 p = add(a, scl(sub(b, a), (float)i / n)), q = add(a, scl(sub(b, a), (float)(i + 1) / n));
        col cp = c, cq = c;
        cp.a *= fmaxf(0, 1 - (-p.z) / fade_far);
        cq.a *= fmaxf(0, 1 - (-q.z) / fade_far);
        float wp = widen(across ? V(CAM.x, p.y, p.z) : p, side, w, &cp.a);
        float wq = widen(across ? V(CAM.x, q.y, q.z) : q, side, w, &cq.a);
        v3 sp = scl(side, wp / 2), sq = scl(side, wq / 2);
        quad3(sub(p, sp), add(p, sp), add(q, sq), sub(q, sq), cp, cp, cq, cq);
    }
}

/* an edge as a strip facing the camera (short enough on the screen to stay whole: pieces cost
 * more in vertices than they save in walked area) */
static void edge_strip(v3 a, v3 b, float w, col c)
{
    v3 mid = scl(add(a, b), 0.5f);
    v3 side = norm(cross(sub(b, a), sub(mid, CAM)));
    col ca = c, cb = c;
    v3 sa = scl(side, widen(a, side, w, &ca.a) / 2), sb = scl(side, widen(b, side, w, &cb.a) / 2);
    quad3(sub(a, sa), add(a, sa), add(b, sb), sub(b, sb), ca, ca, cb, cb);
}

/* ---- Christmas: four candles and snow ------------------------------------------------------------ */

/* The date and the hour. PND_DATE=YYYY-MM-DD or YYYY-MM-DDTHH:MM says them, for a look and the tests
 * (without the time: noon). A MiSTer that never got the time (a year before 2024): 0. */
static int clock_now(int *y, int *m, int *d, int *hh)
{
    const char *e = getenv("PND_DATE");
    int mm;
    *hh = 12;
    if (!e || sscanf(e, "%d-%d-%dT%d:%d", y, m, d, hh, &mm) < 3) {
        static time_t at;                           /* (asked every frame: looked up once a second) */
        static struct tm t;
        time_t now = time(NULL);
        if (now != at && !localtime_r(&now, &t))
            return 0;
        at = now;
        *y = t.tm_year + 1900, *m = t.tm_mon + 1, *d = t.tm_mday, *hh = t.tm_hour;
    }
    return *y >= 2024;
}

/* the season's rules (season.c) by the clock */
int scene_advent(int *lit)
{
    int y, m, d, hh;
    *lit = 4;
    return clock_now(&y, &m, &d, &hh) ? season_advent(y, m, d, lit) : 0;
}

int scene_season(const char **id)
{
    int y, m, d, hh;
    *id = NULL;
    return clock_now(&y, &m, &d, &hh) ? season_of(y, m, d, id) : 0;
}

int scene_big_year(void)
{
    int y, m, d, hh;
    return clock_now(&y, &m, &d, &hh) ? season_big_year(y, m, d, hh) : 0;
}

/* the candles that burn: the season's; all four when the theme is used outside it. PND_ADVENT=N for a look */
static int candles_lit(void)
{
    const char *e = getenv("PND_ADVENT");
    int lit = 4;
    if (e)
        return atoi(e) < 0 ? 0 : atoi(e) > 4 ? 4 : atoi(e);
    scene_advent(&lit);
    return lit;
}

/* a point of the picture plane at p: right and up as the camera sees them (a billboard) */
static v3 bb(v3 p, float dx, float dy) { return V(p.x + dx, p.y + dy, p.z); }

/* a flame at p (its foot), h high: a drop of light, white at its heart, and a glow around it */
static void flame(v3 p, float h, float t, int k)
{
    float fl = 0.86f + 0.10f * sinf(t * 9.1f + k * 2.3f) + 0.06f * sinf(t * 23.7f + k * 5.1f);
    float sway = 0.10f * h * sinf(t * 2.7f + k * 1.9f) + 0.04f * h * sinf(t * 7.3f + k);
    h *= fl;
    float w = 0.30f * h;
    v3 tip = bb(p, sway, h), c = bb(p, sway * 0.25f, 0.34f * h);
    /* the glow: a fan fading out */
    col g0 = C(0xFFB24Au, 0.38f * fl), g1 = C(0xFF8A1Eu, 0);
    v3 gc = bb(p, sway * 0.4f, 0.45f * h);
    for (int i = 0; i < 10; i++) {
        float a0 = i * 2 * PI / 10, a1 = (i + 1) * 2 * PI / 10, r = 1.9f * h;
        put3(gc, g0); put3(bb(gc, cosf(a0) * r, sinf(a0) * r), g1); put3(bb(gc, cosf(a1) * r, sinf(a1) * r), g1);
    }
    /* the drop: round below, drawn out to its tip */
    col out = C(0xFF9A28u, 0.95f), in = C(0xFFF3C0u, 1);
    v3 rim[9];
    for (int i = 0; i <= 8; i++) {
        float a = PI + i * PI / 8;                  /* the lower half round */
        rim[i] = bb(c, cosf(a) * w, sinf(a) * w * 0.9f);
    }
    for (int i = 0; i < 8; i++) {
        put3(c, in); put3(rim[i], out); put3(rim[i + 1], out);
    }
    put3(c, in); put3(rim[8], out); put3(tip, out);
    put3(c, in); put3(tip, out); put3(rim[0], out);
}

/* a candle on the floor at (x, z), h high and w wide, in the linework: its sides and its top as
 * lines over a faint fill, the wick, and its flame when it burns */
static void candle(float x, float z, float h, float w, int lit, float t, int k, float pulse)
{
    v3 a = V(x - w / 2, 0, z), b = V(x + w / 2, 0, z), c = V(x + w / 2, h, z), d = V(x - w / 2, h, z);
    col fill = C(P_ACCENT, 0.16f + 0.05f * pulse), none = C(P_ACCENT, 0.03f);
    quad3(a, b, c, d, none, none, fill, fill);
    col ln = C(P_ACCENT, 0.85f + 0.15f * pulse), top = C(P_WHITE, 0.55f);
    edge_strip(a, d, 0.07f * w, ln);
    edge_strip(b, c, 0.07f * w, ln);
    edge_strip(d, c, 0.07f * w, top);
    v3 wick = V(x, h, z);
    edge_strip(wick, V(x, h + 0.16f * w, z), 0.05f * w, C(P_WHITE, 0.6f));
    if (lit)
        flame(V(x, h + 0.14f * w, z), 0.68f * w, t, k);
}

/* a snow crystal: six arms with two twigs each, in a plane that tumbles */
static void crystal(v3 c, float size, const m3 *r, col cl)
{
    for (int i = 0; i < 6; i++) {
        float a = i * PI / 3;
        v3 dir = V(cosf(a), sinf(a), 0), side = V(-sinf(a), cosf(a), 0);
        v3 tip = add(c, scl(mul(r, dir), size));
        edge_strip(c, tip, 0.05f * size, cl);
        for (int s = -1; s <= 1; s += 2) {
            v3 from = add(c, scl(mul(r, dir), 0.55f * size));
            v3 to = add(c, scl(mul(r, add(scl(dir, 0.80f), scl(side, 0.22f * s))), size));
            edge_strip(from, to, 0.04f * size, cl);
        }
    }
}

/* the snow of polygons, tumbling down: the far ones behind the pages, the near ones (front) over them */
static void flakes(float t, float pulse, int front)
{
    for (int i = 0; i < NFLAKE; i++) {
        float dist = CAM.z - flake[i].p.z;
        if (flake[i].front != front)
            continue;
        float gone = fmodf(flake[i].p.y + t * flake[i].fall, flake[i].way), y = flake[i].top - gone;
        v3 c = V(flake[i].p.x + flake[i].sway * sinf(t * 0.5f + flake[i].phase), y, flake[i].p.z);
        m3 r = rot(flake[i].axis, t * flake[i].spin + flake[i].phase);
        /* (in front, a near one at a little over half its size: it would cover a title's picture) */
        float size = flake[i].size * (front && dist < 9 ? 0.55f : 1);
        /* in and out at the ends of its way, fainter far away, and faint over the pages */
        float edge = fminf(1, fminf(gone, flake[i].way - gone) / 0.8f);
        float al = (0.50f + 0.25f * pulse) * flake[i].bright * (1 - 0.45f * dist / 42) * fmaxf(0, edge);
        col cl = C(P_WHITE, front ? 0.55f * al : al);
        if (flake[i].kind == 0)
            crystal(c, size, &r, cl);
        else if (flake[i].kind == 1)
            for (int k = 0; k < 3; k++) {                   /* a star: three lines through its middle */
                v3 d = scl(mul(&r, V(cosf(k * PI / 3), sinf(k * PI / 3), 0)), size);
                edge_strip(sub(c, d), add(c, d), 0.16f * size, cl);
            }
        else
            for (int k = 0; k < 6; k++) {                   /* a hexagon's sides */
                v3 p = add(c, scl(mul(&r, V(cosf(k * PI / 3), sinf(k * PI / 3), 0)), size));
                v3 q = add(c, scl(mul(&r, V(cosf((k + 1) * PI / 3), sinf((k + 1) * PI / 3), 0)), size));
                edge_strip(p, q, 0.14f * size, cl);
            }
    }
}

static void christmas(float t, float pulse)
{
    /* the four candles, in a row across the floor: the first to burn the shortest by now */
    static const float cx[4] = { -10.5f, -3.5f, 3.5f, 10.5f }, ch[4] = { 0.905f, 0.937f, 0.968f, 1.0f };
    /* their tops just under the horizon's line, so that the flames stand in the band between the header's
     * text and the page, whatever the page. (The line is the floor's far edge, which the camera, CAM_Y up,
     * sees below its own height: CAM_Y x 22 / 96 units lower at the candles' distance.) */
    float cz = -16, H = CAM_Y * (1 - 22.0f / 96) - 0.2f, W = 1.15f;
    int lit = candles_lit();
    for (int i = 0; i < 4; i++)
        candle(cx[i] * (CAM.z - cz) / 22, cz, H * ch[i], W, i < lit, t, i, pulse);
    flakes(t, pulse, 0);
    /* snow, falling */
    for (int i = 0; i < NDUST; i++) {
        v3 p = dust[i].p;
        p.y = 12 - fmodf(p.y + t * (0.5f + 2.2f * dust[i].sp), 12);
        p.x += 0.6f * sinf(t * 0.4f + i);
        float k = 1, s = widen(p, V(1, 0, 0), 2.4f * dust[i].s, &k) / 2;
        col dc = C(P_WHITE, dust[i].a * 0.9f * k * k);
        put3(V(p.x - s, p.y - s, p.z), dc); put3(V(p.x + s, p.y - s, p.z), dc); put3(V(p.x, p.y + s, p.z), dc);
    }
}

/* ---- the new year's: fireworks, and the year in big --------------------------------------------- */

static unsigned mix32(unsigned x)
{
    x ^= x >> 16, x *= 0x7FEB352Du, x ^= x >> 15, x *= 0x846CA68Bu, x ^= x >> 16;
    return x;
}
static float hrnd(unsigned *h) { *h = mix32(*h + 0x9E3779B9u); return (*h >> 8) / 16777216.0f; }

/* Rockets, each in its own rhythm: a streak climbs from below the picture, then a ball of sparks opens, sinks
 * and goes out. What a rocket does in a round comes from its number and the round's (the same at every frame
 * of the round, another in the next). Two rockets of the twelve burst in front of the pages (front), fainter. */
#define NROCKET 12
#define NSPARK 44
static void fireworks(float t, int front)
{
    static const unsigned COLS[] = { 0xFFD24Au, 0xFFFFFFu, 0xFF5A4Au, 0x5BE37Au, 0x5AA8FFu, 0xFF6AD5u, 0xFFA030u };
    for (int r = 0; r < NROCKET; r++) {
        if ((r % 6 == 5) != front)
            continue;
        float period = 3.1f + 0.29f * r, tt = t + r * 1.37f + 20;
        int round = (int)(tt / period);
        float u = tt / period - round;
        unsigned h = mix32((unsigned)r * 7919u + (unsigned)round * 104729u + 17u);
        float d = 14 + 24 * hrnd(&h);                   /* its distance; the picture there: 0.2 d up, 0.9 d down */
        float x = (hrnd(&h) * 2 - 1) * d * 0.78f, y = CAM_Y + 0.14f * d - hrnd(&h) * 0.70f * d;
        v3 c = V(x, y, CAM.z - d);
        unsigned c1 = COLS[(int)(hrnd(&h) * 7) % 7], c2 = COLS[(int)(hrnd(&h) * 7) % 7];
        float size = (0.12f + 0.11f * hrnd(&h)) * d, al = front ? 0.5f : 1, rise = 0.26f;
        if (u < rise) {
            float k = u / rise, e = 1 - (1 - k) * (1 - k), y0 = CAM_Y - 0.95f * d;
            v3 head = V(x, y0 + (y - y0) * e, c.z), tail = V(x, y0 + (y - y0) * fmaxf(0, e - 0.09f), c.z);
            edge_strip(tail, head, 0.011f * d, C(0xFFE9A8u, 0.85f * al));
            continue;
        }
        float k = (u - rise) / (1 - rise), grow = 1 - powf(1 - k, 3), grew = 1 - powf(1 - fmaxf(0, k - 0.09f), 3);
        float fade = k < 0.15f ? 1 : fmaxf(0, 1 - (k - 0.15f) / 0.85f);
        if (k < 0.12f) {                                /* the flash it opens with */
            col f0 = C(P_WHITE, 0.55f * (1 - k / 0.12f) * al), f1 = C(c1, 0);
            for (int i = 0; i < 10; i++) {
                float a0 = i * 2 * PI / 10, a1 = (i + 1) * 2 * PI / 10, rr = 0.6f * size;
                put3(c, f0);
                put3(V(c.x + cosf(a0) * rr, c.y + sinf(a0) * rr, c.z), f1);
                put3(V(c.x + cosf(a1) * rr, c.y + sinf(a1) * rr, c.z), f1);
            }
        }
        for (int i = 0; i < NSPARK; i++) {
            /* a ball's directions, seen flat: more of them toward its rim */
            float ang = hrnd(&h) * 2 * PI, zc = hrnd(&h) * 2 - 1, rr = sqrtf(1 - zc * zc), sp = 0.72f + 0.28f * hrnd(&h);
            float r1 = size * sp * rr * grow, r0 = size * sp * rr * grew, sink = 0.30f * size * k * k;
            v3 p1 = V(c.x + cosf(ang) * r1, c.y + sinf(ang) * r1 - sink, c.z);
            v3 p0 = V(c.x + cosf(ang) * r0, c.y + sinf(ang) * r0 - 0.8f * sink, c.z);
            float tw = 0.72f + 0.28f * sinf(t * 31 + i * 2.1f);
            edge_strip(p0, p1, 0.010f * d, C(i % 4 ? c1 : c2, fade * fade * tw * al));
        }
    }
}

/* the year's digits as seven lines each, the mark's way of drawing: a glow under each line, the line on it */
void scene_year(int year, float x, float y, float h, float a)
{
    static const unsigned char SEG[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
    /* the segments a to g between the corners: top left, top right, middle left, middle right, bottom left, bottom right */
    static const unsigned char E[7][2] = { { 0, 1 }, { 1, 3 }, { 3, 5 }, { 4, 5 }, { 2, 4 }, { 0, 2 }, { 2, 3 } };
    float w = 0.52f * h, gap = 0.26f * h, total = 4 * w + 3 * gap, x0 = x - total / 2, y0 = y - h / 2;
    blend_add();
    for (int pass = 0; pass < 2; pass++) {
        float lw = pass ? 0.035f * h : 0.11f * h;
        col cl = pass ? C(0xFFF4C8u, a) : C(P_ACCENT, 0.22f * a);
        int n = year;
        for (int k = 3; k >= 0; k--, n /= 10) {
            float dx = x0 + k * (w + gap);
            float cx[6] = { dx, dx + w, dx, dx + w, dx, dx + w }, cy[6] = { y0, y0, y0 + h / 2, y0 + h / 2, y0 + h, y0 + h };
            for (int g = 0; g < 7; g++) {
                if (!(SEG[n % 10] >> g & 1))
                    continue;
                float ax = cx[E[g][0]], ay = cy[E[g][0]], bx = cx[E[g][1]], by = cy[E[g][1]];
                float ux = bx - ax, uy = by - ay, l = hypotf(ux, uy);
                ux /= l, uy /= l;
                /* a little short of the corners, so that the lines stand apart as the mark's do not: digits */
                float in = pass ? 0.05f * h : 0.02f * h;
                ax += ux * in, ay += uy * in, bx -= ux * in, by -= uy * in;
                float nx = -uy * lw / 2, ny = ux * lw / 2;
                vb_put(ax + nx, ay + ny, 0, 0, 0, cl); vb_put(bx + nx, by + ny, 0, 0, 0, cl); vb_put(bx - nx, by - ny, 0, 0, 0, cl);
                vb_put(ax + nx, ay + ny, 0, 0, 0, cl); vb_put(bx - nx, by - ny, 0, 0, 0, cl); vb_put(ax - nx, ay - ny, 0, 0, 0, cl);
            }
        }
    }
    vb_flush();
    blend_alpha();
}

static float cam_horizon;       /* scene_draw's last, for scene_front */

static void camera(float horizon)
{
    vb_flush();
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float n = 0.1f, f = 200, th = n * tanf(26 * PI / 180), s = 0;
    if (horizon > 0) {
        /* the horizon's line straight ahead: where the camera puts it (NDC), moved to where it is
         * wanted by an off-centre frustum, the picture shifted, not turned */
        float cp = cosf(PITCH * PI / 180), sp = sinf(PITCH * PI / 180);
        v3 e = sub(V(CAM.x, 0, -89.8f), CAM);
        float y = e.y * cp - e.z * sp, z = e.y * sp + e.z * cp;
        s = (1 - 2 * horizon) - y / -z / tanf(26 * PI / 180);
    }
    glFrustum(-th * ui_W / ui_H, th * ui_W / ui_H, -th - s * th, th - s * th, n, f);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(PITCH, 1, 0, 0);
    glTranslatef(-CAM.x, -CAM.y, -CAM.z);
    glDisable(GL_DEPTH_TEST);
    vb_texture(0);
}

/* what a theme lays over the pages, after they are drawn (the caller sets up its own projection again):
 * Christmas' flakes that fall in front, the new year's rockets that burst in front */
void scene_front(float t)
{
    if (theme->scene != SCENE_CHRISTMAS && theme->scene != SCENE_NEWYEAR)
        return;
    camera(cam_horizon);
    blend_add();
    if (theme->scene == SCENE_CHRISTMAS)
        flakes(t, 0, 1);
    else
        fireworks(t, 1);
    vb_flush();
    blend_alpha();
}

void scene_draw(float t, float pulse, float horizon)
{
    camera(cam_horizon = horizon);

    /* the horizon: a dim band of yellow light behind everything, and its reflection on the floor */
    blend_add();
    float glow = 0.16f + 0.06f * pulse;
    col hv = C(P_ACCENT, glow), hz = C(P_ACCENT, 0), hm = C(P_WHITE, 0.06f + 0.06f * pulse);
    quad3(V(-160, 0, -90), V(160, 0, -90), V(160, 10, -90), V(-160, 10, -90), hv, hv, hz, hz);
    quad3(V(-160, 0, -89.9f), V(160, 0, -89.9f), V(160, 3, -89.9f), V(-160, 3, -89.9f), hm, hm, hz, hz);
    col fv = C(P_ACCENT, 0.10f + 0.04f * pulse);
    quad3(V(-160, 0, -90), V(160, 0, -90), V(160, 0, -40), V(-160, 0, -40), fv, fv, hz, hz);
    /* the grid, the Pinedra theme's alone: lines toward the horizon, and across, coming closer */
    col gl = C(P_WHITE, 0.20f + 0.08f * pulse);
    /* toward the horizon: short pieces near the camera, where a piece is large on the screen */
    for (int i = -16; i <= 16 && theme->scene == SCENE_POLYHEDRA; i++) {
        static const float zs[] = { 4, 2, 0, -2, -4.5f, -7.5f, -11, -16, -23, -33, -50, -90 };
        for (int k = 0; k + 1 < (int)(sizeof zs / sizeof zs[0]); k++)
            floor_line(V(i * 2.5f, 0, zs[k]), V(i * 2.5f, 0, zs[k + 1]), 0.045f, gl, 90, 1);
    }
    /* across: horizontal on the screen, so their boxes are thin whole */
    float scroll = fmodf(t * 1.1f, 2.5f);
    for (int k = 0; k < 36 && theme->scene == SCENE_POLYHEDRA; k++) {
        float z = 4 - k * 2.5f + scroll;
        floor_line(V(-40, 0, z), V(40, 0, z), 0.045f, gl, 90, 1);
    }
    /* the horizon's line */
    col hl = C(P_ACCENT, 0.50f + 0.25f * pulse);
    quad3(V(-160, 0.0f, -89.8f), V(160, 0.0f, -89.8f), V(160, 0.35f, -89.8f), V(-160, 0.35f, -89.8f), hl, hl, hz, hz);
    vb_flush();

    /* the polyhedra, wireframes: their edges as strips facing the camera, an edge between two
     * faces turned away fainter (the far side, seen through the open faces) */
    static v3 w[MAXPV];
    blend_add();
    if (theme->scene == SCENE_CHRISTMAS) {
        christmas(t, pulse);
        vb_flush();
        blend_alpha();
        return;
    }
    if (theme->scene == SCENE_NEWYEAR) {
        /* the night's stars, still: the dust's first sixty */
        for (int i = 0; i < 60; i++) {
            v3 p = dust[i].p;
            float k = 1, sz = widen(p, V(1, 0, 0), 2 * dust[i].s, &k) / 2;
            col dc = C(P_WHITE, dust[i].a * (0.55f + 0.25f * sinf(t * (0.6f + dust[i].sp) + i)) * k * k);
            put3(V(p.x - sz, p.y - sz, p.z), dc); put3(V(p.x + sz, p.y - sz, p.z), dc); put3(V(p.x, p.y + sz, p.z), dc);
        }
        fireworks(t, 0);
        vb_flush();
        blend_alpha();
        return;
    }
    for (int i = 0; i < NOBJ; i++) {
        const solid *s = &solids[obj[i].solid];
        m3 r = rot(obj[i].axis, t * obj[i].spin + obj[i].phase);
        float r2 = 2 * obj[i].range, x = fmodf(obj[i].pos.x + obj[i].vx * t + obj[i].range, r2);
        x = (x < 0 ? x + r2 : x) - obj[i].range;
        v3 c = V(x, obj[i].pos.y + sinf(t * obj[i].bob + obj[i].phase) * 0.35f
                    + sinf(t * obj[i].wave + obj[i].phase * 1.7f) * 0.6f, obj[i].pos.z);
        for (int k = 0; k < s->nv; k++)
            w[k] = add(c, scl(mul(&r, s->v[k]), obj[i].size));
        int front[MAXPF];
        for (int fi = 0; fi < s->nf; fi++) {
            v3 a = w[s->f[fi][0]], b = w[s->f[fi][1]], cc = w[s->f[fi][2]];
            front[fi] = dot(cross(sub(b, a), sub(cc, a)), sub(CAM, a)) > 0;
        }
        float al = (0.38f + 0.22f * pulse) * obj[i].bright;
        for (int e = 0; e < s->ne; e++) {
            int p = s->e[e][0], q = s->e[e][1], seen = 0;
            for (int fi = 0; fi < s->nf; fi++) {
                int has = 0;
                for (int k = 0; k < 3; k++)
                    has += s->f[fi][k] == p || s->f[fi][k] == q;
                if (has == 2 && front[fi])
                    seen = 1;
            }
            edge_strip(w[p], w[q], 0.035f * obj[i].size, C(obj[i].edge ? P_WHITE : P_ACCENT, (seen ? 1 : 0.35f) * al));
        }
    }

    /* dust, rising */
    blend_add();
    for (int i = 0; i < 60; i++) {
        v3 p = dust[i].p;
        p.y = fmodf(p.y + t * dust[i].sp, 12);
        float k = 1, s = widen(p, V(1, 0, 0), 2 * dust[i].s, &k) / 2;
        col dc = C(i % 3 ? P_WHITE : P_ACCENT, dust[i].a * 0.7f * k * k);     /* (a speck: k both ways) */
        put3(V(p.x - s, p.y - s, p.z), dc); put3(V(p.x + s, p.y - s, p.z), dc); put3(V(p.x, p.y + s, p.z), dc);
    }
    vb_flush();
    blend_alpha();
}

/* ---- the logo ------------------------------------------------------------------------------ */

static void shape(int k, float cx, float cy, float s, float yaw, float ox, float oy, col c)
{
    const mesh_shape *m = &mesh_shapes[k];
    float cyw = cosf(yaw), syw = sinf(yaw), D = 4 * (mesh_shapes[0].box[3] - mesh_shapes[0].box[1]);
    for (int i = 0; i < m->ntri * 3; i++) {
        float x = m->tri[2 * i] - ox, y = m->tri[2 * i + 1] - oy;
        float X = x * cyw, Z = x * syw, p = D / (D - Z);
        vb_put(cx + X * p * s, cy - y * p * s, 0, 0, 0, c);
    }
}

/* the mark: its lines (shape 0, stroked and joined in splash_mesh.h), turning about its upright
 * axis; a shine passes over them as light */
void scene_mark_a(float x, float y, float h, float yaw, float shine, float a)
{
    const float *b = mesh_shapes[0].box;
    float ox = (b[0] + b[2]) / 2, oy = (b[1] + b[3]) / 2, s = h / (b[3] - b[1]);
    vb_texture(0);
    blend_alpha();
    shape(0, x, y, s, yaw, ox, oy, C(mesh_shapes[0].rgb, a));
    if (shine > 0) {
        blend_add();
        shape(0, x, y, s, yaw, ox, oy, C(P_WHITE, 0.55f * shine * a));
        blend_alpha();
    }
}

void scene_mark(float x, float y, float h, float yaw, float shine) { scene_mark_a(x, y, h, yaw, shine, 1); }

/* the lockup: the mark's lines and the letters, in the artwork's colours; the mark (shape 0) turns
 * about the upright through its own centre, where it stands in the lockup */
void scene_lockup(float x, float y, float w, float yaw, float shine)
{
    float s = w / MESH_LOCKUP_W;
    const float *b = mesh_shapes[0].box;
    float mx = (b[0] + b[2]) / 2, my = (b[1] + b[3]) / 2;
    int n = (int)(sizeof mesh_shapes / sizeof mesh_shapes[0]);
    vb_texture(0);
    blend_alpha();
    shape(0, x + mx * s, y - my * s, s, yaw, mx, my, C(mesh_shapes[0].rgb, 1));
    for (int k = 1; k < n; k++)
        shape(k, x, y, s, 0, 0, 0, C(mesh_shapes[k].rgb, 1));
    if (shine > 0) {
        blend_add();
        shape(0, x + mx * s, y - my * s, s, yaw, mx, my, C(P_WHITE, 0.5f * shine));
        for (int k = 1; k < n; k++)
            shape(k, x, y, s, 0, 0, 0, C(P_WHITE, 0.5f * shine));
        blend_alpha();
    }
}
