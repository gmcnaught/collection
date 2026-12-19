/* scene.h - The 3D scene behind Pinedra Collection's menus, and the logo drawn from the start
 * animation's geometry (assets/branding/splash_mesh.h). */
#ifndef SCENE_H
#define SCENE_H

void scene_init(void);
/* the background at time t (seconds); pulse: 0..1, a short brightening (a page change); horizon:
 * where the horizon's line lies on the screen, a fraction of its height from the top (0: where the
 * camera puts it) */
void scene_draw(float t, float pulse, float horizon);
/* what the theme lays over the pages, after they are drawn and before the dialogs (Christmas: its nearest
 * snow); it leaves its own projection, the caller sets up the 2D layer again (ui_begin) */
void scene_front(float t);
/* Advent by the date: 0 outside it, else its year (the first Sunday of Advent to 30 December); *lit: the
 * candles that burn */
int scene_advent(int *lit);
/* the seasons that bring a theme by themselves: 0 none, else a number of its own for each season of each
 * year, and *id its theme's id (Christmas from the first Sunday of Advent to 30 December; the new year's on
 * 31 December and 1 January) */
int scene_season(const char **id);
/* the year to show in big: the new one in its first hour, else 0 */
int scene_big_year(void);
/* the year in big digits of lines, in the 2D layer: its middle at x, y, the digits h high, at alpha a */
void scene_year(int year, float x, float y, float h, float a);
/* the mark (its lines) in the 2D layer: centre x, y, height h (units), turned by yaw
 * (radians, about the vertical), shine 0..1 brightens it */
void scene_mark(float x, float y, float h, float yaw, float shine);
/* the same at alpha a (a game's picture before it is there, or without one) */
void scene_mark_a(float x, float y, float h, float yaw, float shine, float a);
/* the lockup (the mark and "Pinedra GPU") centred at x, y, width w; the mark turned by yaw (radians,
 * about its own upright axis), the letters standing */
void scene_lockup(float x, float y, float w, float yaw, float shine);

#endif
