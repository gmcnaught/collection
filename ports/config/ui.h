/* ui.h - Pinedra Collection's drawing: one vertex batch for shapes and text, in a virtual space 720
 * units high (as wide as the window's aspect makes it), DejaVu Sans rasterised at the window's own
 * pixel size by stb_truetype, the palette's roles (assets/branding/palette.json). GL 1.x only. */
#ifndef UI_H
#define UI_H

#include <GL/gl.h>

typedef struct { float r, g, b, a; } col;

/* the palette: Pinedra Yellow Linework (assets/branding/palette.json) */
#define P_YELLOW 0xFEF100u
#define P_WHITE 0xFFFFFFu
#define P_BLACK 0x000000u
/* its roles: white text (fainter for labels, help and outlines), yellow for the accents (focus,
 * the primary action, progress, a success), black on a yellow or white fill. A theme gives the
 * roles colours of its own (ui_theme); the Pinedra theme is the palette as it is. The text stays
 * white and the logo keeps the palette's yellow in every theme. */
typedef struct {
    const char *id, *name;      /* config.cfg's theme=, and what the list shows */
    const char *about;          /* a few words for the list */
    unsigned accent;            /* the line at the top, the focus, the primary action, progress */
    unsigned on_accent;         /* text and marks on an accent fill */
    unsigned background;        /* behind everything, and the shades laid over a page */
    unsigned panel;             /* panels: near the background */
    unsigned button;            /* a value's box, a ready game's chip, a key's box */
    unsigned on_button;         /* its text */
    int scene;                  /* what stands in the background (SCENE_) */
    int hidden;                 /* not in the list: it comes by itself (config.c, theme_season) */
} ui_theme;
enum { SCENE_POLYHEDRA, SCENE_CHRISTMAS, SCENE_NEWYEAR };
extern const ui_theme UI_THEMES[];
extern const int UI_NTHEMES;
extern const ui_theme *theme;       /* the one in use: never NULL */
void ui_theme_set(const char *id);  /* by its id; an unknown one: the Pinedra theme */
const ui_theme *ui_theme_of(const char *id);    /* the same without taking it into use */
#define P_TEXT P_WHITE
#define P_ACCENT (theme->accent)
#define P_ON_ACCENT (theme->on_accent)
#define P_BACKGROUND (theme->background)
#define P_PANEL (theme->panel)
#define P_BUTTON (theme->button)
#define P_ON_BUTTON (theme->on_button)

col C(unsigned rgb, float a);
col mixcol(col a, col b, float t);

extern float ui_w, ui_h;        /* the virtual space: ui_h = 720 */
extern float ui_px;             /* pixels per unit */
extern int ui_W, ui_H;          /* the framebuffer */

/* the batch: shapes and text in the current projection */
void vb_put(float x, float y, float z, float u, float v, col c);
void vb_flush(void);
/* a band where what is drawn fades out toward the bottom, as drawn above y0, gone at y1 (y down, the current
 * projection's y), till ui_fade_off: each triangle is cut at the band's edges, so the fade is the band's whatever
 * the shape. s, 0 to 1, how far: at y1 the alpha is 1 - s (0: no fade), and stays so below. Taken as the shapes
 * are put, so it may change between two shapes without a flush. ui_fade_top: the same toward the top, gone at
 * y0, as drawn below y1 */
void ui_fade_band(float y0, float y1, float s);
void ui_fade_top(float y0, float y1, float s);
void ui_fade_off(void);
void vb_texture(GLuint tex);    /* 0: none */
void blend_alpha(void);
void blend_add(void);

/* the 2D layer: y down, units; 720 units high, 600 below 600 pixels (a CRT's 480 lines: larger
 * text) */
void ui_begin(int width, int height);
float snap(float v);            /* to the pixel grid */
void ui_rect(float x, float y, float w, float h, col c);
void ui_rect4(float x, float y, float w, float h, col tl, col tr, col br, col bl);
void ui_rect_outline(float x, float y, float w, float h, float t, col c);
void ui_halo(float x, float y, float w, float h, float spread, col c);
void ui_tri(float x0, float y0, float x1, float y1, float x2, float y2, col c);
void ui_disc(float x, float y, float r, col c);
/* a texture's part (0, 0) to (u1, v1) over x, y, w x h, its colours times c */
void ui_image(GLuint tex, float x, float y, float w, float h, float u1, float v1, col c);

/* text: x, y the top left of the line (align: 0 left, 1 centre, 2 right) */
enum { F_SMALL, F_BODY, F_ROW, F_HEAD, F_TITLE, F_HERO, F_COUNT };
/* rasterised for the current ui_px (again after a change of size) */
int ui_fonts(const char *regular, const char *bold);
float ui_text(int font, float x, float y, const char *s, col c, int align);
/* broken into lines at spaces to fit maxw; returns the height used */
float ui_text_wrap(int font, float x, float y, const char *s, col c, float maxw);
/* the same, an address in the text (patreon.com/pinedragpu) in the colour link */
float ui_text_wrap_links(int font, float x, float y, const char *s, col c, col link, float maxw);
/* the height ui_text_wrap would use, nothing drawn */
float ui_text_wrap_height(int font, const char *s, float maxw);
float ui_text_width(int font, const char *s);
float ui_line_height(int font);

#endif
