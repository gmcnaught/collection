/* p3mix.cpp - the part of SDL3_mixer that PvZ-Portable uses, over SDL2's audio device (p3.h says why).
 *
 * The sounds are mixed here at the MiSTer's 48 kHz, with their pitch, from 16 bits. An Ogg Vorbis sound stays as it is
 * in the game's file until it is played the first time: then a thread decodes it, and the mixer plays what is there
 * already. All of them at the start took 12 s of a processor and 46 MB. The music is libopenmpt's: a stream that is
 * asked for what the next buffer needs.
 *
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
 * distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/. */
#include "p3.h"
#include <SDL2/SDL.h>
#include <vorbis/vorbisfile.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

static const int HZ = 48000;
static std::recursive_mutex mx; /* the tracks: the game's threads and the device's callback */

struct P3_IOStream { const uint8_t *p; size_t n; };
struct P3_AudioStream {
    P3_AudioStreamCallback cb = nullptr;
    void *user = nullptr;
    std::vector<float> buf; /* stereo at HZ */
};
struct MIX_Audio {
    std::vector<int16_t> pcm;
    int ch = 1, hz = HZ;
    std::atomic<int> refs{1};
    std::vector<uint8_t> ogg;     /* not decoded yet: the file */
    int64_t total = 0;            /* its frames */
    std::atomic<int64_t> done{0}; /* those that are decoded */
    bool asked = false;           /* the decoder has it */
    int64_t frames() const { return total; }
};
struct MIX_Track {
    MIX_Audio *audio = nullptr;
    P3_AudioStream *stream = nullptr;
    float gain = 1, ratio = 1;
    bool playing = false, paused = false;
    int loops = 0;
    uint64_t pos = 0; /* 32.32, in the sound's own frames */
};
struct MIX_Mixer {
    SDL_AudioDeviceID dev = 0;
    float gain = 1;
    std::vector<MIX_Track *> tracks;
    std::vector<int32_t> acc;
};
static MIX_Mixer *mixer;

static void unref(MIX_Audio *a) {
    if (a && --a->refs == 0) delete a;
}

/* ---- mixing ---- */

static void mix_audio(MIX_Track *t, int32_t *out, int n, float master) {
    const MIX_Audio *a = t->audio;
    const int64_t len = a->frames(), done = a->done.load(std::memory_order_acquire);
    const uint64_t step = (uint64_t)((double)a->hz / HZ * t->ratio * 4294967296.0);
    const int32_t g = (int32_t)std::min(t->gain * master * 4096.f, 32767.f);
    const int16_t *s = a->pcm.data();
    uint64_t pos = t->pos;
    if (len < 1) { t->playing = false; return; }
    for (int i = 0; i < n; i++) {
        int64_t k = (int64_t)(pos >> 32);
        if (k >= len) {
            if (t->loops == 0) { t->playing = false; break; }
            if (t->loops > 0) t->loops--;
            pos -= (uint64_t)len << 32;
            k = (int64_t)(pos >> 32);
            if (k >= len) { pos = 0; k = 0; }
        }
        if (k + 1 >= done && done < len) break; /* the decoder is not there yet: goes on in the next buffer */
        const int64_t k1 = k + 1 < len ? k + 1 : (t->loops ? 0 : k);
        const int32_t f = (int32_t)((pos >> 17) & 0x7FFF);
        if (a->ch == 1) {
            const int32_t v = ((s[k] + (((s[k1] - s[k]) * f) >> 15)) * g) >> 12;
            out[2 * i] += v;
            out[2 * i + 1] += v;
        } else {
            const int16_t *p = s + 2 * k, *p1 = s + 2 * k1;
            out[2 * i] += ((p[0] + (((p1[0] - p[0]) * f) >> 15)) * g) >> 12;
            out[2 * i + 1] += ((p[1] + (((p1[1] - p[1]) * f) >> 15)) * g) >> 12;
        }
        pos += step;
    }
    t->pos = pos;
}

static void mix_stream(MIX_Track *t, int32_t *out, int n, float master) {
    P3_AudioStream *s = t->stream;
    const size_t want = (size_t)n * 2;
    if (s->buf.size() < want && s->cb) {
        const int need = (int)((want - s->buf.size()) * sizeof(float));
        s->cb(s->user, s, need, need);
    }
    const size_t have = std::min(want, s->buf.size());
    const float g = t->gain * master * 32767.f;
    for (size_t i = 0; i < have; i++) out[i] += (int32_t)(s->buf[i] * g);
    s->buf.erase(s->buf.begin(), s->buf.begin() + (long)have);
    if (have < want) t->playing = false; /* the song is over */
}

static void SDLCALL callback(void *user, Uint8 *data, int bytes) {
    MIX_Mixer *m = (MIX_Mixer *)user;
    int16_t *o = (int16_t *)data;
    const int n = bytes / 4;
    std::lock_guard<std::recursive_mutex> l(mx);
    m->acc.assign((size_t)n * 2, 0);
    for (MIX_Track *t : m->tracks) {
        if (!t->playing || t->paused) continue;
        if (t->audio) mix_audio(t, m->acc.data(), n, m->gain);
        else if (t->stream) mix_stream(t, m->acc.data(), n, m->gain);
        else t->playing = false;
    }
    for (int i = 0; i < n * 2; i++) o[i] = (int16_t)std::min(std::max(m->acc[i], -32768), 32767);
}

/* ---- decoding: Ogg Vorbis, .au (two sounds of the game) and WAV ---- */

struct Mem { const uint8_t *p; size_t n, at; };
static size_t vread(void *d, size_t s, size_t c, void *u) {
    Mem *m = (Mem *)u;
    size_t n = std::min(s * c, m->n - m->at);
    memcpy(d, m->p + m->at, n);
    m->at += n;
    return s ? n / s : 0;
}
static int vseek(void *u, ogg_int64_t o, int w) {
    Mem *m = (Mem *)u;
    int64_t a = w == SEEK_SET ? o : w == SEEK_CUR ? (int64_t)m->at + o : (int64_t)m->n + o;
    if (a < 0 || a > (int64_t)m->n) return -1;
    m->at = (size_t)a;
    return 0;
}
static long vtell(void *u) { return (long)((Mem *)u)->at; }

/* the decoder's thread: the sounds that were played for the first time, one after the other */
static std::vector<MIX_Audio *> todo;
static std::condition_variable_any todo_cv;

static void decode_ogg(MIX_Audio *a) {
    Mem m = {a->ogg.data(), a->ogg.size(), 0};
    OggVorbis_File f;
    ov_callbacks c = {vread, vseek, nullptr, vtell};
    int64_t at = 0;
    if (ov_open_callbacks(&m, &f, nullptr, 0, c) == 0) {
        int bs;
        long r;
        while (at < a->total && (r = ov_read(&f, (char *)(a->pcm.data() + at * a->ch),
                                             (int)std::min<int64_t>((a->total - at) * a->ch * 2, 4096), 0, 2, 1, &bs)) > 0) {
            at += r / 2 / a->ch;
            a->done.store(at, std::memory_order_release);
        }
        ov_clear(&f);
    }
    /* many of the game's sounds are stereo with twice the same: half the memory as one channel */
    std::vector<int16_t> o;
    if (a->ch == 2 && at) {
        bool same = true;
        for (int64_t k = 0; same && k < at; k++) same = a->pcm[2 * k] == a->pcm[2 * k + 1];
        if (same) {
            o.resize((size_t)at);
            for (int64_t k = 0; k < at; k++) o[k] = a->pcm[2 * k];
        }
    }
    std::lock_guard<std::recursive_mutex> l(mx);
    if (!o.empty()) a->pcm.swap(o), a->ch = 1;
    a->total = at;
    a->done = at;
    std::vector<uint8_t>().swap(a->ogg);
}
static void decoder() {
    setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 0); /* not before the game or the driver */
    std::unique_lock<std::recursive_mutex> l(mx);
    for (;;) {
        todo_cv.wait(l, [] { return !todo.empty(); });
        MIX_Audio *a = todo.front();
        todo.erase(todo.begin());
        l.unlock();
        decode_ogg(a);
        l.lock();
        unref(a);
    }
}
static void ask(MIX_Audio *a) { /* with the lock */
    if (a->ogg.empty() || a->asked) return;
    static bool runs = false;
    if (!runs) std::thread(decoder).detach(), runs = true;
    a->asked = true;
    a->pcm.resize((size_t)a->total * a->ch);
    a->refs++;
    todo.push_back(a);
    todo_cv.notify_one();
}

/* what a sound is, from its first page, and how long, from its last */
static bool dec_ogg(const uint8_t *p, size_t n, MIX_Audio *a) {
    static const uint8_t id[] = {1, 'v', 'o', 'r', 'b', 'i', 's'}, page[] = {'O', 'g', 'g', 'S'};
    const uint8_t *i = std::search(p, p + std::min<size_t>(n, 256), id, id + 7);
    const uint8_t *e = std::find_end(p, p + n, page, page + 4);
    if (i + 16 > p + n || e + 14 > p + n) return false;
    a->ch = i[11];
    a->hz = i[12] | i[13] << 8 | i[14] << 16 | i[15] << 24;
    a->total = 0;
    for (int k = 0; k < 6; k++) a->total |= (int64_t)e[6 + k] << (8 * k);
    if (a->ch < 1 || a->ch > 2 || a->hz < 1000 || a->total < 1 || a->total > 48000 * 600) return false;
    a->ogg.assign(p, p + n);
    return true;
}

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static int16_t ulaw(uint8_t u) {
    u = ~u;
    int t = (((u & 15) << 3) + 0x84) << ((u >> 4) & 7);
    return (int16_t)(u & 0x80 ? 0x84 - t : t - 0x84);
}
static bool dec_au(const uint8_t *p, size_t n, MIX_Audio *a) {
    if (n < 24) return false;
    const uint32_t at = be32(p + 4), enc = be32(p + 12);
    a->hz = (int)be32(p + 16);
    a->ch = (int)be32(p + 20);
    if (at > n || a->ch < 1 || a->ch > 2 || a->hz < 1000) return false;
    if (enc == 1) for (size_t i = at; i < n; i++) a->pcm.push_back(ulaw(p[i]));
    else if (enc == 2) for (size_t i = at; i < n; i++) a->pcm.push_back((int16_t)((int8_t)p[i] * 256));
    else if (enc == 3) for (size_t i = at; i + 1 < n; i += 2) a->pcm.push_back((int16_t)(p[i] << 8 | p[i + 1]));
    else return false;
    a->pcm.resize(a->pcm.size() / a->ch * a->ch);
    return !a->pcm.empty();
}
static bool dec_wav(const uint8_t *p, size_t n, MIX_Audio *a) {
    SDL_AudioSpec s;
    Uint8 *b;
    Uint32 len;
    if (!SDL_LoadWAV_RW(SDL_RWFromConstMem(p, (int)n), 1, &s, &b, &len)) return false;
    SDL_AudioCVT c;
    a->hz = s.freq;
    a->ch = s.channels > 1 ? 2 : 1;
    const bool ok = SDL_BuildAudioCVT(&c, s.format, s.channels, s.freq, AUDIO_S16SYS, (Uint8)a->ch, s.freq) >= 0;
    if (ok) {
        std::vector<Uint8> t((size_t)len * (c.needed ? c.len_mult : 1));
        memcpy(t.data(), b, len);
        c.len = (int)len;
        c.buf = t.data();
        if (c.needed) SDL_ConvertAudio(&c);
        const size_t z = c.needed ? (size_t)c.len_cvt : len;
        a->pcm.assign((int16_t *)t.data(), (int16_t *)t.data() + z / 2);
    }
    SDL_FreeWAV(b);
    return ok && !a->pcm.empty();
}

static MIX_Audio *decode(const uint8_t *p, size_t n) {
    MIX_Audio *a = new MIX_Audio;
    const bool ok = n > 4 && (!memcmp(p, "OggS", 4) ? dec_ogg(p, n, a) : !memcmp(p, ".snd", 4) ? dec_au(p, n, a)
                                                                                              : dec_wav(p, n, a));
    if (ok) {
        if (a->ogg.empty()) a->total = (int64_t)a->pcm.size() / a->ch, a->done = a->total;
        return a;
    }
    delete a;
    return nullptr;
}

/* ---- the interface ---- */

P3_IOStream *P3_IOFromConstMem(const void *p, size_t n) { return new P3_IOStream{(const uint8_t *)p, n}; }
P3_AudioStream *P3_CreateAudioStream(const P3_AudioSpec *, const P3_AudioSpec *) { return new P3_AudioStream; }
void P3_DestroyAudioStream(P3_AudioStream *s) {
    if (!s) return;
    std::lock_guard<std::recursive_mutex> l(mx);
    if (mixer) for (MIX_Track *t : mixer->tracks) if (t->stream == s) t->stream = nullptr, t->playing = false;
    delete s;
}
bool P3_SetAudioStreamGetCallback(P3_AudioStream *s, P3_AudioStreamCallback cb, void *user) {
    s->cb = cb;
    s->user = user;
    return true;
}
bool P3_PutAudioStreamData(P3_AudioStream *s, const void *p, int bytes) {
    const float *f = (const float *)p;
    s->buf.insert(s->buf.end(), f, f + bytes / (int)sizeof(float));
    return true;
}
bool P3_ClearAudioStream(P3_AudioStream *s) { s->buf.clear(); return true; }

static std::map<P3_PropertiesID, std::map<std::string, int64_t>> props;
static P3_PropertiesID next_prop = 1;
P3_PropertiesID P3_CreateProperties(void) {
    std::lock_guard<std::recursive_mutex> l(mx);
    props[next_prop];
    return next_prop++;
}
void P3_DestroyProperties(P3_PropertiesID p) { std::lock_guard<std::recursive_mutex> l(mx); props.erase(p); }
bool P3_SetNumberProperty(P3_PropertiesID p, const char *n, int64_t v) {
    std::lock_guard<std::recursive_mutex> l(mx);
    props[p][n] = v;
    return true;
}
int64_t P3_GetNumberProperty(P3_PropertiesID p, const char *n, int64_t v) {
    std::lock_guard<std::recursive_mutex> l(mx);
    auto i = props.find(p);
    if (i == props.end()) return v;
    auto j = i->second.find(n);
    return j == i->second.end() ? v : j->second;
}
bool P3_PauseAudioDevice(P3_AudioDeviceID d) { SDL_PauseAudioDevice(d, 1); return true; }
bool P3_ResumeAudioDevice(P3_AudioDeviceID d) { SDL_PauseAudioDevice(d, 0); return true; }

bool MIX_Init(void) { return SDL_InitSubSystem(SDL_INIT_AUDIO) == 0; }
void MIX_Quit(void) { SDL_QuitSubSystem(SDL_INIT_AUDIO); }
MIX_Mixer *MIX_CreateMixerDevice(P3_AudioDeviceID, const P3_AudioSpec *) {
    MIX_Mixer *m = new MIX_Mixer;
    SDL_AudioSpec w{}, h;
    w.freq = HZ;
    w.format = AUDIO_S16SYS;
    w.channels = 2;
    w.samples = 1024;
    w.callback = callback;
    w.userdata = m;
    m->tracks.reserve(64);
    m->dev = SDL_OpenAudioDevice(nullptr, 0, &w, &h, 0);
    if (!m->dev) { delete m; return nullptr; }
    mixer = m;
    SDL_PauseAudioDevice(m->dev, 0);
    return m;
}
void MIX_DestroyMixer(MIX_Mixer *m) {
    SDL_CloseAudioDevice(m->dev);
    mixer = nullptr;
    delete m;
}
P3_PropertiesID MIX_GetMixerProperties(MIX_Mixer *m) {
    static P3_PropertiesID p;
    if (!p) p = P3_CreateProperties();
    P3_SetNumberProperty(p, MIX_PROP_MIXER_DEVICE_NUMBER, m->dev);
    return p;
}
bool MIX_GetMixerFormat(MIX_Mixer *, P3_AudioSpec *s) { *s = {P3_AUDIO_F32, 2, HZ}; return true; }
bool MIX_SetMixerGain(MIX_Mixer *m, float g) { m->gain = g; return true; }
float MIX_GetMixerGain(MIX_Mixer *m) { return m->gain; }
void MIX_LockMixer(MIX_Mixer *) { mx.lock(); }
void MIX_UnlockMixer(MIX_Mixer *) { mx.unlock(); }

MIX_Audio *MIX_LoadAudio(MIX_Mixer *, const char *path, bool) {
    size_t n = 0;
    uint8_t *p = (uint8_t *)SDL_LoadFile(path, &n);
    MIX_Audio *a = p ? decode(p, n) : nullptr;
    SDL_free(p);
    return a;
}
MIX_Audio *MIX_LoadAudio_IO(MIX_Mixer *, P3_IOStream *io, bool, bool closeio) {
    MIX_Audio *a = decode(io->p, io->n);
    if (closeio) delete io;
    return a;
}
void MIX_DestroyAudio(MIX_Audio *a) { std::lock_guard<std::recursive_mutex> l(mx); unref(a); }
int64_t MIX_GetAudioDuration(MIX_Audio *a) { return a->frames(); }
int64_t MIX_AudioFramesToMS(MIX_Audio *a, int64_t f) { return f * 1000 / a->hz; }
bool MIX_GetAudioFormat(MIX_Audio *a, P3_AudioSpec *s) { *s = {P3_AUDIO_F32, a->ch, a->hz}; return true; }

#define LOCK std::lock_guard<std::recursive_mutex> l(mx)
MIX_Track *MIX_CreateTrack(MIX_Mixer *m) { LOCK; MIX_Track *t = new MIX_Track; m->tracks.push_back(t); return t; }
void MIX_DestroyTrack(MIX_Track *t) {
    if (!t) return;
    LOCK;
    if (mixer) mixer->tracks.erase(std::remove(mixer->tracks.begin(), mixer->tracks.end(), t), mixer->tracks.end());
    unref(t->audio);
    delete t;
}
bool MIX_SetTrackAudio(MIX_Track *t, MIX_Audio *a) {
    LOCK;
    if (a) a->refs++;
    unref(t->audio);
    t->audio = a;
    t->pos = 0;
    if (!a) t->playing = false;
    return true;
}
bool MIX_SetTrackAudioStream(MIX_Track *t, P3_AudioStream *s) { LOCK; t->stream = s; return true; }
bool MIX_TagTrack(MIX_Track *, const char *) { return true; }
bool MIX_SetTrackGain(MIX_Track *t, float g) { LOCK; t->gain = std::max(g, 0.f); return true; }
bool MIX_SetTrackFrequencyRatio(MIX_Track *t, float r) { LOCK; t->ratio = std::min(std::max(r, 0.01f), 100.f); return true; }
bool MIX_PlayTrack(MIX_Track *t, P3_PropertiesID o) {
    LOCK;
    if (!t->audio && !t->stream) return false;
    if (t->audio) ask(t->audio);
    t->loops = (int)P3_GetNumberProperty(o, MIX_PROP_PLAY_LOOPS_NUMBER, 0);
    t->pos = 0;
    t->paused = false;
    t->playing = true;
    return true;
}
bool MIX_StopTrack(MIX_Track *t, int64_t) { LOCK; t->playing = t->paused = false; return true; }
bool MIX_PauseTrack(MIX_Track *t) { LOCK; if (t->playing) t->paused = true; return true; }
bool MIX_ResumeTrack(MIX_Track *t) { LOCK; t->paused = false; return true; }
bool MIX_TrackPlaying(MIX_Track *t) { LOCK; return t->playing && !t->paused; }
bool MIX_TrackPaused(MIX_Track *t) { LOCK; return t->playing && t->paused; }
const char *P3_GetCurrentAudioDriver(void) { return SDL_GetCurrentAudioDriver(); }
bool P3_GetAudioDeviceFormat(P3_AudioDeviceID, P3_AudioSpec *s, int *frames) {
    *s = {P3_AUDIO_F32, 2, HZ};
    if (frames) *frames = 1024;
    return true;
}
