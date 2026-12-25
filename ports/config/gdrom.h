/* gdrom.h - a Dreamcast GD-ROM's files, read from the disc's image in a folder (gdrom.c): the
 * pictures (art.c) and the music (music.c) of gibletto's ports of NAOMI games, from the player's
 * disc */
#ifndef PND_GDROM_H
#define PND_GDROM_H

#include <stddef.h>
#include <stdint.h>

typedef struct gd gd;

/* a file of the disc: where it lies */
typedef struct {
    uint32_t lba, size;         /* in the image: its first sector, its bytes */
    char path[600];             /* the disc's files as they are (a folder with 1ST_READ.BIN): its file */
} gd_file;

/* the disc in DIR: a .cue or .gdi with the high-density area's first data track (LBA 45000, raw
 * 2352-byte sectors or 2048), an .iso of that track, or the disc's files themselves (1ST_READ.BIN);
 * NULL for none or a .chd alone (compressed: not read here) */
gd *gd_open(const char *dir);
/* the folder DIR as a disc's files, whatever it holds (an arcade GD-ROM's files have no 1ST_READ.BIN); NULL
 * when it is no folder */
gd *gd_files(const char *dir);
void gd_close(gd *g);
/* the file PATH ("DPWWW/TITLE.GIF", '/' between, any case); 1 when it is there */
int gd_find(gd *g, const char *path, gd_file *f);
/* N bytes from OFF of the file into BUF; the bytes read */
size_t gd_read(gd *g, const gd_file *f, uint64_t off, void *buf, size_t n);
/* the whole file, malloc'd (its size into *N); NULL when it is not there */
uint8_t *gd_load(gd *g, const char *path, size_t *n);
/* each file of the folder DIR ("" the top) whose name matches PAT (fnmatch, any case): CB(name, file,
 * ctx) in the disc's order; the number found */
int gd_each(gd *g, const char *dir, const char *pat, void (*cb)(const char *name, const gd_file *f, void *ctx),
            void *ctx);

#endif
