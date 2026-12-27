/* music.h - Pinedra Collection's music player (Settings, Music Player; 0.20.0): each game's own
 * music, read from its files on the card where the game keeps it, and played through the runtime's
 * SDL2_mixer (/media/fat/pinedra/lib, opened at the first track: Collection starts without it).
 *
 * Where the music lies (music.c's table): folders of Ogg Vorbis, MP3 or WAV files (Quake's and Quake
 * II's games, Tomb Raider), the music/ folder inside a game's zip archives (Quake III's and Team
 * Arena's .pk3), the music lumps of the Doom engine's WADs (MUS, which music.c turns into MIDI, or
 * MIDI) and Duke Nukem 3D's .MID files in its GRP. MIDI plays through SDL2_mixer's Timidity with the
 * instruments in pinedra/timidity (installed with Doom, Hexen or Duke Nukem 3D). Single games' own
 * formats too: a Dreamcast disc's CRI ADX songs, alone or in an AFS archive, GameMaker's game.droid,
 * Touhou 7's thbgm.dat, Cave Story's Organya songs (organya.h), the Ogg Vorbis pieces inside a Godot game's
 * .pck (godotpck.h).
 *
 * The list shows a track by its title where the piece has one (music.c's titles' tables). */
#ifndef PND_MUSIC_H
#define PND_MUSIC_H

enum { MT_FILE, MT_RANGE, MT_ZIP, MT_GD };      /* how a track is read (MT_GD: a file of a disc's image,
                                                 * gdrom.c: path the disc's folder, off its LBA, len its size) */

typedef struct {
    char label[80];                     /* as the list shows it */
    char path[600];                     /* the file, or the archive that holds it */
    unsigned long off;                  /* in the archive: its bytes (a zip's: its local header) */
    unsigned len, ulen;                 /* its length (a zip's: packed), unpacked (a zip's) */
    unsigned char kind, method, midi;   /* MT_*, a zip's method (0 stored, 8 deflated), MIDI */
    unsigned char opl;                  /* a WAD's MUS played by the engine's OPL player (music_set_opl) */
    unsigned char adx;                  /* CRI ADX, decoded here (gibletto's ports' discs, 0.21.0) */
    unsigned char fmt;                  /* an audio file's MF_* by its name (music_format) */
    unsigned char aica;                 /* Ikaruga's music, played by its port's ikaruga-music (the game's own
                                         * sound driver on the arcade's sound chip, emulated): path the disc's
                                         * folder, off the piece's number, len its length, ulen its fade (ms).
                                         * 2: Under Defeat's, which its port's underdefeat-music plays the same
                                         * way from the disc's ADX files */
    unsigned char tyr;                  /* Tyrian's music, played by its port's tyrian-music (OpenTyrian's player on
                                         * its OPL emulator): path the game's music.mus, off the song's number,
                                         * len its length, ulen its fade (ms). 2: Homeworld's, which its port's
                                         * homeworld-music plays the same way from the game's HW_Music.wxd (the
                                         * engine's own decoder) */
    unsigned char pcm;                  /* sound without a header, 16-bit stereo at 44100 Hz (Touhou 7's
                                         * thbgm.dat): off and len its bytes in the file, ulen those before its
                                         * loop */
    unsigned char org;                  /* Cave Story's song (path its .org), made by music.c's Organya player */
} mtrack;

/* what a track holds, as the list's tag names it (0.24.5): Ogg Vorbis, MP3, WAV, MIDI (Doom's MUS too,
 * which plays as MIDI), CRI ADX, OPL for Heretic's and Hexen's MUS through their engine's player and
 * Tyrian's songs through OpenTyrian's, AICA for Ikaruga's sequences on the arcade's sound chip, and ORG for
 * Cave Story's Organya songs */
enum { MF_NONE, MF_OGG, MF_MP3, MF_WAV, MF_MIDI, MF_ADX, MF_OPL, MF_AICA, MF_ORG, MF_WXD, MF_N };
/* the track's MF_* */
int music_format(const mtrack *t);
/* an MF_*'s tag: "OGG", "MP3", "WAV", "MIDI", "ADX", "OPL", "AICA", "ORG", "WXD", "" for MF_NONE */
const char *music_format_name(int f);

/* the tracks of the game ID whose files lie in DIR (its data folder), in the game's order; MIDI ones
 * only with midi_ok (the instruments there). Their number, 0 none (*out NULL); *out is malloc'd */
int music_tracks(const char *dir, const char *id, int midi_ok, mtrack **out);
/* whether the table names a place for ID's music */
int music_known(const char *id);
/* the OPL player Heretic's and Hexen's tracks play through (ports/hexen/oplmus.c: their music as the
 * engine plays it), "" or NULL none (they play through Timidity then). Set before music_tracks */
void music_set_opl(const char *exe);
/* the program Tyrian's songs play through (ports/tyrian/tyrian-music.c, beside the engine), "" or NULL none
 * (no Tyrian music then). Set before music_tracks */
void music_set_tyrian(const char *exe);
/* the program Homeworld's music plays through (ports/homeworld/homeworld-music.c, beside the engine), "" or
 * NULL none (no Homeworld music then). Set before music_tracks */
void music_set_homeworld(const char *exe);

/* the player: one track at a time, read and opened in a thread, then played once */
enum { MS_IDLE, MS_LOADING, MS_PLAYING, MS_PAUSED, MS_FAILED };
/* play t (copied); timidity: the instruments' timidity.cfg, NULL none. A track still loading is
 * replaced by this one when it is done */
void music_start(const mtrack *t, const char *timidity);
/* each frame (the drawing thread): a track read starts playing, one at its end is reported */
void music_tick(void);
int music_state(void);
/* a track played to its end since the last call (1 once) */
int music_ended(void);
/* why the last track did not play */
const char *music_error(void);
void music_pause(int on);
/* stops, and closes the sound device until the next track */
void music_stop(void);
/* fades out over ms (leaving Collection: a game starts) */
void music_fade(int ms);
/* the track's place and length in seconds, < 0 unknown */
double music_pos(void);
double music_len(void);
/* the file's own title (its tags), "" none */
const char *music_title(void);
/* the latest n samples of what plays, mono, -1 to 1 (silence while paused); n at most 1024 */
void music_scope(float *out, int n);
/* the latest n frames of what plays as 16-bit stereo, interleaved (silence while paused); n at most
 * 2048: the visualizer's sound */
void music_pcm(short *out, int n);
/* at the end: stopped, the device closed, the thread waited for */
void music_quit(void);

#endif
