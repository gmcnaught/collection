/* ui.c - Pinedra Collection's drawing (ui.h). */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_truetype.h"
#pragma GCC diagnostic pop

#include "ui.h"
#include "fade.h"

float ui_w, ui_h, ui_px;
int ui_W, ui_H;

/* the themes: Pinedra's own first, the palette as it is */
const ui_theme UI_THEMES[] = {
    { "pinedra", "Pinedra", "Yellow lines on black, polyhedra over a moving grid.",
      P_YELLOW, P_BLACK, P_BLACK, 0x0A0A0Au, P_WHITE, P_BLACK, SCENE_POLYHEDRA, 0 },
    /* Christmas: a red line and red buttons on the green of a fir at night, four candles and snow */
    { "christmas", "Christmas", "Four candles for Advent, and snow.",
      0xE0222Du, P_WHITE, 0x03120Au, 0x08190Fu, 0xE0222Du, P_WHITE, SCENE_CHRISTMAS, 0 },
    /* the new year's, hidden: a golden line on the night's blue, fireworks, and the year in big in its
     * first hour. The hidden ones come last: the list shows the ones before them */
    { "newyear", "New Year", "",
      0xFFC83Du, P_BLACK, 0x02030Bu, 0x070A14u, 0xFFC83Du, P_BLACK, SCENE_NEWYEAR, 1 },
};
const int UI_NTHEMES = (int)(sizeof UI_THEMES / sizeof UI_THEMES[0]);
const ui_theme *theme = &UI_THEMES[0];

const ui_theme *ui_theme_of(const char *id)
{
    for (int i = 0; id && i < UI_NTHEMES; i++)
        if (!strcmp(id, UI_THEMES[i].id))
            return &UI_THEMES[i];
    return &UI_THEMES[0];
}

void ui_theme_set(const char *id) { theme = ui_theme_of(id); }

col C(unsigned rgb, float a)
{
    col c = { ((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f, (rgb & 255) / 255.0f, a };
    return c;
}

col mixcol(col a, col b, float t)
{
    col c = { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t };
    return c;
}

/* ---- the batch ----------------------------------------------------------------------------- */

typedef struct { float x, y, z, u, v; GLubyte c[4]; } vert;
#define MAXV 12288
static vert vb[MAXV];
static int nv;
static GLuint cur_tex;

static GLubyte u8(float v) { return (GLubyte)(v < 0 ? 0 : v > 1 ? 255 : v * 255.0f + 0.5f); }

void vb_flush(void)
{
    if (!nv)
        return;
    glVertexPointer(3, GL_FLOAT, sizeof(vert), &vb[0].x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(vert), &vb[0].u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(vert), vb[0].c);
    glDrawArrays(GL_TRIANGLES, 0, nv);
    nv = 0;
}

static void vb_raw(float x, float y, float z, float u, float v, col c)
{
    if (nv >= MAXV - 3 && nv % 3 == 0)
        vb_flush();
    vert *p = &vb[nv++];
    p->x = x, p->y = y, p->z = z, p->u = u, p->v = v;
    p->c[0] = u8(c.r), p->c[1] = u8(c.g), p->c[2] = u8(c.b), p->c[3] = u8(c.a);
}

/* the fade band (ui_fade_band, fade.c): a triangle's three corners gathered, then cut and faded there */
static int fd_n;
static fd_vert fd_tri[3];

static void fd_out(const fd_vert *p)
{
    col c = { p->r, p->g, p->b, p->a };
    vb_raw(p->x, p->y, p->z, p->u, p->v, c);
}

void ui_fade_band(float y0, float y1, float s)
{
    fade_bottom(y0, y1, s);
    fd_n = 0;
}

void ui_fade_top(float y0, float y1, float s)
{
    fade_top(y0, y1, s);
    fd_n = 0;
}

void ui_fade_off(void)
{
    fade_off();
    fd_n = 0;
}

void vb_put(float x, float y, float z, float u, float v, col c)
{
    if (!fade_on()) {
        vb_raw(x, y, z, u, v, c);
        return;
    }
    fd_tri[fd_n++] = (fd_vert){ x, y, z, u, v, c.r, c.g, c.b, c.a };
    if (fd_n == 3) {
        fd_n = 0;
        fade_triangle(fd_tri, fd_out);
    }
}

void vb_texture(GLuint tex)
{
    if (tex == cur_tex)
        return;
    vb_flush();
    cur_tex = tex;
    if (tex) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, tex);
    } else {
        glDisable(GL_TEXTURE_2D);
    }
}

void blend_alpha(void)
{
    vb_flush();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void blend_add(void)
{
    vb_flush();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
}

/* ---- the 2D layer -------------------------------------------------------------------------- */

void ui_begin(int width, int height)
{
    vb_flush();
    ui_W = width, ui_H = height;
    ui_h = height >= 600 ? 720 : 600;
    ui_w = ui_h * width / height;
    ui_px = height / ui_h;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, ui_w, ui_h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    vb_texture(0);
    blend_alpha();
}

float snap(float v) { return floorf(v * ui_px + 0.5f) / ui_px; }

static void quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3,
                 col c0, col c1, col c2, col c3)
{
    vb_put(x0, y0, 0, 0, 0, c0); vb_put(x1, y1, 0, 0, 0, c1); vb_put(x2, y2, 0, 0, 0, c2);
    vb_put(x0, y0, 0, 0, 0, c0); vb_put(x2, y2, 0, 0, 0, c2); vb_put(x3, y3, 0, 0, 0, c3);
}

void ui_rect(float x, float y, float w, float h, col c)
{
    vb_texture(0);
    quad(x, y, x + w, y, x + w, y + h, x, y + h, c, c, c, c);
}

void ui_rect4(float x, float y, float w, float h, col tl, col tr, col br, col bl)
{
    vb_texture(0);
    quad(x, y, x + w, y, x + w, y + h, x, y + h, tl, tr, br, bl);
}

void ui_image(GLuint tex, float x, float y, float w, float h, float u1, float v1, col c)
{
    vb_texture(tex);
    vb_put(x, y, 0, 0, 0, c); vb_put(x + w, y, 0, u1, 0, c); vb_put(x + w, y + h, 0, u1, v1, c);
    vb_put(x, y, 0, 0, 0, c); vb_put(x + w, y + h, 0, u1, v1, c); vb_put(x, y + h, 0, 0, v1, c);
}

void ui_tri(float x0, float y0, float x1, float y1, float x2, float y2, col c)
{
    vb_texture(0);
    vb_put(x0, y0, 0, 0, 0, c); vb_put(x1, y1, 0, 0, 0, c); vb_put(x2, y2, 0, 0, 0, c);
}

/* the corners of a rectangle inset by d (negative: outward): top left, top right, bottom right,
 * bottom left. Square corners: the edges' pieces meet mitred. */
static void corners(float x, float y, float w, float h, float d, float *px, float *py)
{
    px[0] = px[3] = x + d, px[1] = px[2] = x + w - d;
    py[0] = py[1] = y + d, py[2] = py[3] = y + h - d;
}

static void band(float *ax, float *ay, float *bx, float *by, col ca, col cb)
{
    vb_texture(0);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        quad(ax[i], ay[i], ax[j], ay[j], bx[j], by[j], bx[i], by[i], ca, ca, cb, cb);
    }
}

void ui_rect_outline(float x, float y, float w, float h, float t, col c)
{
    float ax[4], ay[4], bx[4], by[4];
    corners(x, y, w, h, 0, ax, ay);
    corners(x, y, w, h, t, bx, by);
    band(ax, ay, bx, by, c, c);
}

/* a soft light around a rectangle, fading outward over spread */
void ui_halo(float x, float y, float w, float h, float spread, col c)
{
    float ax[4], ay[4], bx[4], by[4];
    corners(x, y, w, h, 0, ax, ay);
    corners(x, y, w, h, -spread, bx, by);
    col o = c;
    o.a = 0;
    band(ax, ay, bx, by, c, o);
}

void ui_disc(float x, float y, float r, col c)
{
    vb_texture(0);
    for (int i = 0; i < 24; i++) {
        float a0 = 2 * 3.14159265f * i / 24, a1 = 2 * 3.14159265f * (i + 1) / 24;
        vb_put(x, y, 0, 0, 0, c);
        vb_put(x + r * cosf(a0), y + r * sinf(a0), 0, 0, 0, c);
        vb_put(x + r * cosf(a1), y + r * sinf(a1), 0, 0, 0, c);
    }
}

/* ---- text ---------------------------------------------------------------------------------- */

static const struct { float size; int bold; } FONT_SPEC[F_COUNT] = {
    [F_SMALL] = { 17, 0 }, [F_BODY] = { 22, 0 }, [F_ROW] = { 25, 1 }, [F_HEAD] = { 30, 1 }, [F_TITLE] = { 40, 1 },
    [F_HERO] = { 60, 1 },
};

static struct {
    GLuint tex;
    int tw, th;
    float px;                   /* the pixel height it was rasterised at */
    float ascent;               /* pixels */
    stbtt_bakedchar ch[96];
} fonts[F_COUNT];

static unsigned char *load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc((size_t)n);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        b = NULL;
    }
    fclose(f);
    return b;
}

int ui_fonts(const char *regular, const char *bold)
{
    unsigned char *ttf[2] = { load(regular), load(bold) };
    if (!ttf[0] || !ttf[1]) {
        fprintf(stderr, "config: cannot read the fonts (%s, %s)\n", regular, bold);
        return 0;
    }
    for (int f = 0; f < F_COUNT; f++) {
        if (fonts[f].tex)
            glDeleteTextures(1, &fonts[f].tex);
        fonts[f].tex = 0;
        const unsigned char *t = ttf[FONT_SPEC[f].bold];
        float px = floorf(FONT_SPEC[f].size * ui_px + 0.5f);
        stbtt_fontinfo info;
        stbtt_InitFont(&info, t, stbtt_GetFontOffsetForIndex(t, 0));
        int asc, desc, gap;
        stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
        fonts[f].ascent = asc * stbtt_ScaleForPixelHeight(&info, px);
        fonts[f].px = px;
        /* the smallest square atlas the 95 printable characters fit in */
        for (int s = 128; s <= 2048; s *= 2) {
            unsigned char *bm = calloc((size_t)s, (size_t)s);
            int r = stbtt_BakeFontBitmap(t, 0, px, bm, s, s, 32, 95, fonts[f].ch);
            if (r > 0) {
                fonts[f].tw = fonts[f].th = s;
                glGenTextures(1, &fonts[f].tex);
                glBindTexture(GL_TEXTURE_2D, fonts[f].tex);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, s, s, 0, GL_ALPHA, GL_UNSIGNED_BYTE, bm);
                free(bm);
                break;
            }
            free(bm);
        }
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    cur_tex = (GLuint)-1;
    vb_texture(0);
    free(ttf[0]);
    free(ttf[1]);
    return 1;
}

float ui_text_width(int font, const char *s)
{
    float w = 0;
    for (; *s; s++) {
        int c = (unsigned char)*s;
        if (c < 32 || c > 126)
            c = '?';
        w += fonts[font].ch[c - 32].xadvance;
    }
    return w / ui_px;
}

float ui_line_height(int font) { return fonts[font].px / ui_px; }

/* an address in running text: a word with a dot inside a name and a slash (patreon.com/pinedragpu) */
static int is_link(const char *w, int n)
{
    int dot = 0, slash = 0;
    for (int i = 0; i < n; i++) {
        if (w[i] == '/')
            slash = 1;
        if (w[i] == '.' && i > 0 && i + 1 < n && isalnum((unsigned char)w[i - 1]) && isalpha((unsigned char)w[i + 1]))
            dot = 1;
    }
    return dot && slash;
}

/* ui_text_wrap's lines, drawn or (draw 0) only counted; link: the colour of addresses, or NULL */
static float wrap(int font, float x, float y, const char *s, col c, float maxw, int draw, const col *link)
{
    char line[512];
    float y0 = y, lh = ui_line_height(font) * 1.3f;
    while (*s) {
        /* the longest prefix up to a space that fits, or the first word if none does */
        int best = 0, i = 0;
        for (;; i++) {
            if (s[i] == ' ' || s[i] == 0) {
                if (i >= (int)sizeof line)
                    break;
                memcpy(line, s, (size_t)i);
                line[i] = 0;
                if (best && ui_text_width(font, line) > maxw)
                    break;
                best = i;
                if (!s[i])
                    break;
            }
        }
        memcpy(line, s, (size_t)best);
        line[best] = 0;
        /* a word wider than the line alone (a file's name, Capcom vs. SNK 2's patch file: 0.22.1) is
         * broken after a dot, hyphen, underscore or slash that leaves it fitting (not a dot between two
         * digits), else where it fits; it went on whole before, past the edge */
        if (best > 1 && ui_text_width(font, line) > maxw) {
            char part[512];
            int cut = 0;
            for (int pass = 0; pass < 2 && !cut; pass++)
                for (int k = best - 1; k > 0 && !cut; k--) {
                    /* not inside a number's dot (v1.2 stays whole) */
                    if (!pass && (!strchr(".-_/", s[k - 1]) ||
                                  (k >= 2 && s[k] >= '0' && s[k] <= '9' && s[k - 2] >= '0' && s[k - 2] <= '9')))
                        continue;
                    memcpy(part, s, (size_t)k);
                    part[k] = 0;
                    if (ui_text_width(font, part) <= maxw)
                        cut = k;
                }
            best = cut ? cut : 1;
            memcpy(line, s, (size_t)best);
            line[best] = 0;
        }
        if (draw && !link)
            ui_text(font, x, y, line, c, 0);
        else if (draw) {
            /* word by word, each with the spaces after it */
            float xx = x;
            for (const char *p = line; *p; ) {
                int n = 0, m;
                while (p[n] && p[n] != ' ')
                    n++;
                m = n;
                while (p[m] == ' ')
                    m++;
                char seg[512];
                memcpy(seg, p, (size_t)m);
                seg[m] = 0;
                xx += ui_text(font, xx, y, seg, is_link(p, n) ? *link : c, 0);
                p += m;
            }
        }
        y += lh;
        s += best;
        while (*s == ' ')
            s++;
    }
    return y - y0;
}

float ui_text_wrap(int font, float x, float y, const char *s, col c, float maxw)
{
    return wrap(font, x, y, s, c, maxw, 1, NULL);
}

float ui_text_wrap_links(int font, float x, float y, const char *s, col c, col link, float maxw)
{
    return wrap(font, x, y, s, c, maxw, 1, &link);
}

float ui_text_wrap_height(int font, const char *s, float maxw)
{
    col none = { 0, 0, 0, 0 };
    return wrap(font, 0, 0, s, none, maxw, 0, NULL);
}

float ui_text(int font, float x, float y, const char *s, col c, int align)
{
    float w = ui_text_width(font, s);
    if (align == 1)
        x -= w / 2;
    else if (align == 2)
        x -= w;
    /* in pixels from here: the glyphs land on the pixel grid */
    float pxx = floorf(x * ui_px + 0.5f), pxy = floorf(y * ui_px + 0.5f) + floorf(fonts[font].ascent + 0.5f);
    vb_texture(fonts[font].tex);
    for (; *s; s++) {
        int ch = (unsigned char)*s;
        if (ch < 32 || ch > 126)
            ch = '?';
        stbtt_aligned_quad q;
        stbtt_GetBakedQuad(fonts[font].ch, fonts[font].tw, fonts[font].th, ch - 32, &pxx, &pxy, &q, 1);
        float x0 = q.x0 / ui_px, y0 = q.y0 / ui_px, x1 = q.x1 / ui_px, y1 = q.y1 / ui_px;
        vb_put(x0, y0, 0, q.s0, q.t0, c); vb_put(x1, y0, 0, q.s1, q.t0, c); vb_put(x1, y1, 0, q.s1, q.t1, c);
        vb_put(x0, y0, 0, q.s0, q.t0, c); vb_put(x1, y1, 0, q.s1, q.t1, c); vb_put(x0, y1, 0, q.s0, q.t1, c);
    }
    return w;
}
