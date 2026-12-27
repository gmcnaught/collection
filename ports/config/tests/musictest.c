/* musictest.c - music.c's lists and its MUS converter on a PC, and its player on the MiSTer.
 *
 *     musictest list DIR ID [nomidi]   the game's tracks: label, format (the list's tag), kind, file
 *     musictest mid DIR ID N OUT.mid   track N's bytes as the player hands them on (a WAD's or a GRP's
 *                                      track: MUS as MIDI; a Godot 4 game's: the Ogg file made of its packets),
 *                                      for a MIDI player or a decoder to try
 *     musictest wav DIR ID N OUT.wav   an ADX track (gibletto's ports' discs, an AFS archive's), one of a port's
 *                                      music program (Ikaruga's, Under Defeat's), a Cave Story song or a Touhou 7
 *                                      piece as the player hands it to the mixer
 *     musictest play DIR ID N SECONDS [TIMIDITY_CFG]
 *                                      plays track N through SDL2_mixer for SECONDS, printing where it is
 *
 * OPLMUS=PATH plays Heretic's and Hexen's tracks through that OPL player (ports/hexen/oplmus.c), TYRMUS=PATH
 * Tyrian's through its port's tyrian-music (ports/tyrian/tyrian-music.c), HWMUS=PATH Homeworld's through its
 * port's homeworld-music (ports/homeworld/homeworld-music.c), which "wav" writes too.
 * Built with music.c included (its own functions are static) and art.c (stb_image's inflate). */
#define _GNU_SOURCE
#include <math.h>

#include "../music.c"

static int pick(const char *dir, const char *id, int n, mtrack *out)
{
    mtrack *t;
    int k = music_tracks(dir, id, 1, &t);
    if (n < 0 || n >= k) {
        fprintf(stderr, "no track %d (%d tracks)\n", n, k);
        return 0;
    }
    *out = t[n];
    free(t);
    return 1;
}

int main(int argc, char **argv)
{
    music_set_opl(getenv("OPLMUS"));    /* Heretic's and Hexen's tracks through oplmus */
    music_set_tyrian(getenv("TYRMUS"));  /* Tyrian's through tyrian-music */
    music_set_homeworld(getenv("HWMUS")); /* Homeworld's through homeworld-music */
    if (argc >= 4 && !strcmp(argv[1], "list")) {
        mtrack *t;
        int n = music_tracks(argv[2], argv[3], argc < 5, &t);
        for (int i = 0; i < n; i++)
            printf("%3d  %-40s %-4s %s %s%s off=%lu len=%u ulen=%u m=%d\n", i, t[i].label,
                   music_format_name(music_format(&t[i])),
                   t[i].kind == MT_FILE ? "file " : t[i].kind == MT_RANGE ? "range" : t[i].kind == MT_GD ? "disc " : "zip  ",
                   t[i].adx ? "adx " : t[i].aica ? "aica " : t[i].tyr ? "tyr " : t[i].org ? "org " : t[i].pcm ? "pcm " :
                   t[i].midi ? "midi " : "",
                   t[i].path, t[i].off, t[i].len, t[i].ulen, t[i].method);
        printf("%d tracks\n", n);
        free(t);
        return 0;
    }
    if (argc >= 6 && !strcmp(argv[1], "wav")) {
        mtrack t;
        if (!pick(argv[2], argv[3], atoi(argv[4]), &t) || (!t.adx && !t.aica && !t.tyr && !t.org && !t.pcm))
            return 1;
        SDL_RWops *rw = t.org ? org_rw(&t) : t.pcm ? pcm_rw(&t) : t.adx ? adx_rw(&t) : t.tyr ? tyr_rw(&t) : aica_rw(&t);
        FILE *o = rw ? fopen(argv[5], "wb") : NULL;
        if (!o)
            return 1;
        char buf[65536];
        size_t k;
        long long all = 0;
        while ((k = SDL_RWread(rw, buf, 1, sizeof buf)) > 0)
            all += (long long)fwrite(buf, 1, k, o);
        fclose(o);
        SDL_RWclose(rw);
        printf("%s: %lld bytes\n", t.label, all);
        return 0;
    }
    if (argc >= 6 && !strcmp(argv[1], "mid")) {
        mtrack t;
        if (!pick(argv[2], argv[3], atoi(argv[4]), &t) || t.kind != MT_RANGE)
            return 1;
        FILE *f = fopen(t.path, "rb");
        uint8_t *d = f ? read_at(f, t.off, t.len) : NULL;
        size_t n = t.len;
        if (f)
            fclose(f);
        if (d && !memcmp(d, "MUS\x1a", 4)) {
            uint8_t *m = mus2mid(d, n, &n);
            free(d);
            d = m;
        }
        if (d && n >= 4 && !memcmp(d, "RSRC", 4)) {
            uint8_t *m = gdp_ogg(d, n, &n);
            free(d);
            d = m;
        }
        FILE *o = d ? fopen(argv[5], "wb") : NULL;
        if (!o || fwrite(d, 1, n, o) != n)
            return 1;
        fclose(o);
        printf("%s: %zu bytes (%s)\n", argv[5], n, t.label);
        return 0;
    }
    if (argc >= 6 && !strcmp(argv[1], "play")) {
        mtrack t;
        if (!pick(argv[2], argv[3], atoi(argv[4]), &t))
            return 1;
        if (SDL_Init(0) != 0)
            return 1;
        music_start(&t, argc > 6 ? argv[6] : NULL);
        int secs = atoi(argv[5]);
        for (int i = 0; i < secs * 10; i++) {
            music_tick();
            int s = music_state();
            if (s == MS_FAILED) {
                printf("failed: %s\n", music_error());
                return 1;
            }
            if (music_ended()) {
                printf("ended\n");
                break;
            }
            if (i % 10 == 0) {
                float sc[256], peak = 0;
                music_scope(sc, 256);
                for (int k = 0; k < 256; k++)
                    peak = fmaxf(peak, fabsf(sc[k]));
                printf("state %d  %.1f / %.1f s  peak %.3f  title \"%s\"\n", s, music_pos(), music_len(), peak,
                       music_title());
                fflush(stdout);
            }
            SDL_Delay(100);
        }
        music_quit();
        SDL_Quit();
        return 0;
    }
    fprintf(stderr, "usage: musictest list DIR ID | mid DIR ID N OUT | play DIR ID N SECONDS [CFG]\n");
    return 2;
}
