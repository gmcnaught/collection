/* art.h - a game's picture for Pinedra Collection's Games page, made from the game's own files on the
 * card: its title screen, menu background or logo, as the game itself shows them. Nothing of the
 * games comes with Pinedra; a game without its files has no picture (art.c). */
#ifndef PND_ART_H
#define PND_ART_H

#include <stdint.h>

#define ART_W 512                       /* the picture: 4:3, as the games' screens */
#define ART_H 384

/* the picture of the game ID (config.c's GAMES) whose files lie below DIR, into rgba (ART_W x
 * ART_H x 4, opaque); 0 when none of its pieces is found. Reads the card: call it off the drawing
 * thread */
int art_make(const char *dir, const char *id, uint8_t *rgba);

/* the same through a folder of kept pictures, CACHE (made when missing): one made from the same
 * files (their sizes and times) is read from there, else it is made and kept (ID.art: a line with
 * what it was made from, then a JPEG); 0 when none */
int art_get(const char *cache, const char *dir, const char *id, uint8_t *rgba);

/* the same, its files in DIR or else in ALT (a game's data folder, then its package folder) */
int art_get2(const char *cache, const char *dir, const char *alt, const char *id, uint8_t *rgba);

/* whether art_make knows a picture for ID at all */
int art_known(const char *id);
/* an ART_W x ART_H picture as a PNG at PATH, without its alpha (the pictures are opaque): written beside it
 * and renamed into place, for other programs (config.c's pnd_titles.json); 1 when it is there */
int art_png(const char *path, const uint8_t *rgba);
/* scaling in linear light with a Lanczos filter (0.35.0): art_init makes its tables (once, before threads);
 * art_scale an RGBA picture SW x SH to DW x DH (OUT, its own buffer: opaque black under it); art_mip the next mipmap
 * level of the S x S RGBA image LV into OUT (S / 2 a side; OUT may be LV) */
void art_init(void);
void art_scale(const uint8_t *rgba, int sw, int sh, uint8_t *out, int dw, int dh);
void art_mip(const uint8_t *lv, int s, uint8_t *out);
/* the kept picture of ID (art_get's, CACHE/ID.art) valid for the game's files as they are, without reading its pixels:
 * 1 and the file's hash, else 0 */
int art_kept(const char *cache, const char *dir, const char *alt, const char *id, uint64_t *hash);
/* an ART_W x ART_H picture at DW x DH kept beside it (CACHE/ID.WxH) for the kept picture of that HASH: read (1, else 0),
 * or made from RGBA and kept (HASH 0: made, not kept) */
int art_scaled_read(const char *cache, const char *id, uint64_t hash, uint8_t *out, int dw, int dh);
void art_scaled_make(const char *cache, const char *id, uint64_t hash, const uint8_t *rgba, uint8_t *out, int dw, int dh);
/* the address of the title screen libretro-thumbnails has for a game whose own files may give no picture,
 * NULL none (its picture: ID@thumb from that file, downloaded as ID.png into a folder) */
const char *art_thumb(const char *id);
/* 1 for a game whose title screen goes before the picture from its own files, which stays for a MiSTer that
 * cannot download it */
int art_thumb_first(const char *id);

#endif
