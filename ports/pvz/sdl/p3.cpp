/* p3.cpp - SDL 3's window, events and pointer for PvZ-Portable over the runtime's SDL2 (p3.h says why).
 *
 * The game has controls of its own for a gamepad (VirtualCursor.cpp), which take SDL 3's gamepad events. A mouse works
 * too: the game shows its pad's pointer while the gamepad is in use, and the one drawn from here after a mouse was moved.
 *
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
 * distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/. */
#include "p3.h"
#include <SDL2/SDL.h>
#include <algorithm>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <time.h>

struct P3_Window { SDL_Window *w; };
struct P3_Cursor { P3_SystemCursor id; };
struct P3_Surface { int w, h; };

static SDL_Window *win;
static bool text_on;

/* ---- the small things ---- */

bool P3_InitSubSystem(uint32_t flags) { return P3_Init(flags); }
bool P3_Init(uint32_t flags) {
    Uint32 f = SDL_INIT_EVENTS | SDL_INIT_JOYSTICK;
    if (flags & P3_INIT_VIDEO) f |= SDL_INIT_VIDEO;
    return SDL_InitSubSystem(f) == 0;
}
void P3_Quit(void) { SDL_Quit(); }
const char *P3_GetError(void) { return SDL_GetError(); }
uint64_t P3_GetTicks(void) { return SDL_GetTicks64(); }
uint64_t P3_GetPerformanceCounter(void) { return SDL_GetPerformanceCounter(); }
uint64_t P3_GetPerformanceFrequency(void) { return SDL_GetPerformanceFrequency(); }
void P3_Delay(uint32_t ms) { SDL_Delay(ms); }
void P3_DelayNS(uint64_t ns) {
    struct timespec t = {(time_t)(ns / 1000000000u), (long)(ns % 1000000000u)};
    nanosleep(&t, nullptr);
}
size_t P3_strlcpy(char *d, const char *s, size_t n) { return SDL_strlcpy(d, s, n); }
char *P3_iconv_string(const char *to, const char *from, const char *in, size_t n) {
    return SDL_iconv_string(to, from, in, n);
}
void P3_free(void *p) { SDL_free(p); }
void P3_LogMessage(int, int prio, const char *fmt, ...) {
    va_list a;
    va_start(a, fmt);
    vfprintf(prio >= P3_LOG_PRIORITY_ERROR ? stderr : stdout, fmt, a);
    va_end(a);
    fputc('\n', prio >= P3_LOG_PRIORITY_ERROR ? stderr : stdout);
}
bool P3_ShowSimpleMessageBox(uint32_t, const char *title, const char *msg, P3_Window *) {
    fprintf(stderr, "%s: %s\n", title, msg); /* the last lines of the log are what Pinedra Collection shows */
    return true;
}
bool P3_SetHint(const char *, const char *) { return true; }
const char *P3_GetBasePath(void) {
    static std::string s;
    if (s.empty()) {
        char *p = SDL_GetBasePath();
        s = p ? p : "./";
        SDL_free(p);
    }
    return s.c_str();
}
char *P3_GetPrefPath(const char *o, const char *a) { return SDL_GetPrefPath(o, a); }
char *P3_GetClipboardText(void) { return SDL_GetClipboardText(); }
bool P3_SetClipboardText(const char *t) { return SDL_SetClipboardText(t) == 0; }

/* ---- the window ---- */

static float px, py;        /* the pointer, in the window */
static bool seen;           /* it was moved once: a player with a keyboard alone sees none */

P3_Window *P3_CreateWindow(const char *title, int w, int h, P3_WindowFlags) {
    /* the size: Pinedra Collection's (run.sh), not the game's 800 x 600 */
    const char *e = getenv("PVZ_SIZE");
    if (e) sscanf(e, "%dx%d", &w, &h);
    SDL_Window *s = SDL_CreateWindow(title, 0, 0, w, h, SDL_WINDOW_OPENGL);
    if (!s) return nullptr;
    win = s;
    SDL_GetWindowSize(s, &w, &h);
    px = w / 2;
    py = h / 2;
    SDL_ShowCursor(SDL_DISABLE);
    return new P3_Window{s};
}
void P3_DestroyWindow(P3_Window *w) {
    if (!w) return;
    if (win == w->w) win = nullptr;
    SDL_DestroyWindow(w->w);
    delete w;
}
/* always full screen and in front: there is one program on the core */
P3_WindowFlags P3_GetWindowFlags(P3_Window *) { return P3_WINDOW_FULLSCREEN | P3_WINDOW_INPUT_FOCUS; }
bool P3_SetWindowFullscreen(P3_Window *, bool) { return true; }
bool P3_SetWindowTitle(P3_Window *, const char *) { return true; }
bool P3_GetWindowSize(P3_Window *w, int *x, int *y) { SDL_GetWindowSize(w->w, x, y); return true; }
bool P3_GetWindowSizeInPixels(P3_Window *w, int *x, int *y) { SDL_GL_GetDrawableSize(w->w, x, y); return true; }
bool P3_GL_SetAttribute(P3_GLAttr a, int v) {
    static const SDL_GLattr m[] = {SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_MAJOR_VERSION,
                                   SDL_GL_CONTEXT_MINOR_VERSION};
    return SDL_GL_SetAttribute(m[a], v) == 0;
}
P3_GLContext P3_GL_CreateContext(P3_Window *w) {
    SDL_GLContext c = SDL_GL_CreateContext(w->w);
    if (!c) return nullptr;
    /* without the core Mesa draws in software and shows nothing: end with a line that says so (es2core/README.md) */
    const char *want = getenv("PVZ_GL_RENDERER");
    typedef const unsigned char *(*GetString)(unsigned);
    GetString gs = (GetString)SDL_GL_GetProcAddress("glGetString");
    const char *r = gs ? (const char *)gs(0x1F01) : nullptr;
    printf("GL renderer: %s\n", r ? r : "?");
    if (want && *want && (!r || !strstr(r, want))) {
        fprintf(stderr, "The game needs the core Pinedra ES2, and what draws here is: %s\n", r ? r : "nothing");
        exit(1);
    }
    return c;
}
bool P3_GL_DestroyContext(P3_GLContext c) { SDL_GL_DeleteContext(c); return true; }
bool P3_GL_SetSwapInterval(int n) {
    const char *e = getenv("PND_VSYNC");
    return SDL_GL_SetSwapInterval(e && *e == '0' ? 0 : n) == 0;
}
bool P3_GL_SwapWindow(P3_Window *w) { SDL_GL_SwapWindow(w->w); return true; }
void *P3_GL_GetProcAddress(const char *n) { return SDL_GL_GetProcAddress(n); }

/* ---- the pointer ---- */

static bool pad_mode; /* the gamepad is in use: the game shows its pointer */
static P3_Cursor cursors[10];
static P3_Cursor *cursor = &cursors[0];
static bool shown = true;

P3_Surface *P3_CreateSurfaceFrom(int w, int h, int, void *, int) { return new P3_Surface{w, h}; }
void P3_DestroySurface(P3_Surface *s) { delete s; }
P3_Cursor *P3_CreateColorCursor(P3_Surface *, int, int) { return &cursors[0]; }
P3_Cursor *P3_CreateSystemCursor(P3_SystemCursor id) { cursors[id].id = id; return &cursors[id]; }
P3_Cursor *P3_GetDefaultCursor(void) { return &cursors[0]; }
void P3_DestroyCursor(P3_Cursor *) {}
bool P3_SetCursor(P3_Cursor *c) { cursor = c; return true; }
bool P3_ShowCursor(void) { shown = true; return true; }
bool P3_HideCursor(void) { shown = false; return true; }
bool P3_PointerAt(float *x, float *y, bool *hand) {
    *x = px;
    *y = py;
    *hand = cursor->id == P3_SYSTEM_CURSOR_POINTER;
    return shown && seen && !pad_mode;
}

/* our own drawings: # the outline, . the inside */
static const char *const ARROW[] = {
    "#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#", "#.......#", "#........#", "#.........#",
    "#..........#", "#...........#", "#............#", "#.............#", "#........#######", "#....#...#", "#...##...#",
    "#..#  #...#", "#.#   #...#", "##     #...#", "#      #...#", "        #...#", "        #...#", "         ###"};
static const char *const HAND[] = {
    "      ##", "     #..#", "     #..#", "     #..#", "     #..#", "     #..#", "     #..###", "     #..#..###",
    "     #..#..#..##", "     #..#..#..#.#", " ##  #..#..#..#..#", "#..# #........#..#", "#...##...........#",
    " #...#...........#", "  #..............#", "   #.............#", "   #.............#", "    #...........#",
    "    #...........#", "     #.........#", "     #.........#", "     ###########"};

const uint32_t *P3_PointerPicture(bool hand, int *hx, int *hy) {
    static uint32_t pic[2][P3_POINTER_W * P3_POINTER_H];
    static bool made;
    if (!made) {
        made = true;
        for (int k = 0; k < 2; k++) {
            const char *const *a = k ? HAND : ARROW;
            int n = k ? sizeof HAND / sizeof *HAND : sizeof ARROW / sizeof *ARROW;
            for (int y = 0; y < n; y++)
                for (int x = 0; a[y][x]; x++) /* one pixel from the edge, for the filter */
                    if (a[y][x] != ' ')
                        pic[k][(y + 1) * P3_POINTER_W + x + 1] = a[y][x] == '#' ? 0xFF202020u : 0xFFFFFFFFu;
        }
    }
    *hx = hand ? 7 : 1;
    *hy = 1;
    return pic[hand];
}

/* ---- the events ---- */

static std::deque<P3_Event> q;
static std::deque<std::string> texts; /* what the text events point to: the last few */

static void push(P3_Event e) { q.push_back(e); }

static void move_to(float x, float y) {
    int w = 640, h = 480;
    if (win) SDL_GetWindowSize(win, &w, &h);
    x = std::min(std::max(x, 0.f), w - 1.f);
    y = std::min(std::max(y, 0.f), h - 1.f);
    if (x == px && y == py) return;
    px = x;
    py = y;
    seen = true;
    if (!q.empty() && q.back().type == P3_EVENT_MOUSE_MOTION) { /* one a picture is enough */
        q.back().motion.x = x;
        q.back().motion.y = y;
        return;
    }
    P3_Event e{};
    e.motion = {P3_EVENT_MOUSE_MOTION, x, y};
    push(e);
}
static void button(int b, bool down, int clicks) {
    P3_Event e{};
    seen = true;
    e.button = {down ? (uint32_t)P3_EVENT_MOUSE_BUTTON_DOWN : (uint32_t)P3_EVENT_MOUSE_BUTTON_UP, 0, (uint8_t)b,
                (uint8_t)clicks, px, py};
    push(e);
}
static void key(P3_Keycode k, P3_Keymod mod, bool down, bool repeat) {
    P3_Event e{};
    e.key = {down ? (uint32_t)P3_EVENT_KEY_DOWN : (uint32_t)P3_EVENT_KEY_UP, k, mod, down, repeat};
    push(e);
}
static void simple(uint32_t t) {
    P3_Event e{};
    e.type = t;
    push(e);
}

/* The gamepad. By the places of the buttons, as in the other titles of these ports: MiSTer's B, the lower one, is the
 * main button. The numbers are those of "MiSTer gamepad". Start and Select are the game's own keys: Escape opens the
 * menu and closes it, the space bar pauses */
enum { NBUTTONS = 8 };
static const int PLACE[NBUTTONS] = {P3_GAMEPAD_BUTTON_EAST, P3_GAMEPAD_BUTTON_SOUTH, P3_GAMEPAD_BUTTON_NORTH,
                                    P3_GAMEPAD_BUTTON_WEST, P3_GAMEPAD_BUTTON_LEFT_SHOULDER,
                                    P3_GAMEPAD_BUTTON_RIGHT_SHOULDER, -' ', -27};
static SDL_Joystick *pad;
static bool held[NBUTTONS];
static Uint8 hat;
static Sint16 axis[2];

static void set_pad_mode(bool on) {
    if (pad_mode == on) return;
    pad_mode = on;
    P3_Event e{};
    e.gdevice = {on ? (uint32_t)P3_EVENT_GAMEPAD_ADDED : (uint32_t)P3_EVENT_GAMEPAD_REMOVED, 1};
    push(e);
}
static void pad_button(int place, bool down) {
    set_pad_mode(true);
    if (place < 0) {
        key(-place, 0, down, false);
        return;
    }
    P3_Event e{};
    e.gbutton = {down ? (uint32_t)P3_EVENT_GAMEPAD_BUTTON_DOWN : (uint32_t)P3_EVENT_GAMEPAD_BUTTON_UP, 1, (uint8_t)place,
                 down};
    push(e);
}
static void poll_pad(void) {
    if (!pad) {
        if (SDL_NumJoysticks() < 1 || !(pad = SDL_JoystickOpen(0))) return;
        set_pad_mode(true);
    }
    for (int b = 0; b < NBUTTONS; b++) {
        bool d = SDL_JoystickGetButton(pad, b);
        if (d != held[b]) pad_button(PLACE[b], held[b] = d);
    }
    Uint8 h = SDL_JoystickGetHat(pad, 0), c = h ^ hat;
    hat = h;
    if (c & SDL_HAT_UP) pad_button(P3_GAMEPAD_BUTTON_DPAD_UP, h & SDL_HAT_UP);
    if (c & SDL_HAT_DOWN) pad_button(P3_GAMEPAD_BUTTON_DPAD_DOWN, h & SDL_HAT_DOWN);
    if (c & SDL_HAT_LEFT) pad_button(P3_GAMEPAD_BUTTON_DPAD_LEFT, h & SDL_HAT_LEFT);
    if (c & SDL_HAT_RIGHT) pad_button(P3_GAMEPAD_BUTTON_DPAD_RIGHT, h & SDL_HAT_RIGHT);
    for (int i = 0; i < 2; i++) {
        Sint16 v = SDL_JoystickGetAxis(pad, i);
        if (v == axis[i]) continue;
        axis[i] = v;
        if (v > 8000 || v < -8000) set_pad_mode(true); /* not for a stick that trembles */
        P3_Event e{};
        e.gaxis = {P3_EVENT_GAMEPAD_AXIS_MOTION, 1, (uint8_t)i, v};
        push(e);
    }
}
bool P3_IsGamepad(P3_JoystickID) { return true; }
P3_Gamepad *P3_OpenGamepad(P3_JoystickID) { return (P3_Gamepad *)pad; }
const char *P3_GetGamepadName(P3_Gamepad *g) { return SDL_JoystickName((SDL_Joystick *)g); }

static void take(const SDL_Event &e) {
    P3_Event o{};
    switch (e.type) {
    case SDL_QUIT: simple(P3_EVENT_QUIT); break;
    case SDL_WINDOWEVENT:
        if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) simple(P3_EVENT_WINDOW_PIXEL_SIZE_CHANGED);
        if (e.window.event == SDL_WINDOWEVENT_EXPOSED) simple(P3_EVENT_WINDOW_EXPOSED);
        break;
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        key((P3_Keycode)e.key.keysym.sym, e.key.keysym.mod, e.type == SDL_KEYDOWN, e.key.repeat != 0);
        break;
    case SDL_TEXTINPUT:
        if (!text_on) break;
        texts.push_back(e.text.text);
        if (texts.size() > 64) texts.pop_front();
        o.text = {P3_EVENT_TEXT_INPUT, texts.back().c_str()};
        push(o);
        break;
    case SDL_MOUSEMOTION: set_pad_mode(false); move_to(px + e.motion.xrel, py + e.motion.yrel); break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        set_pad_mode(false);
        button(e.button.button, e.type == SDL_MOUSEBUTTONDOWN, e.button.clicks); break;
    case SDL_MOUSEWHEEL:
        o.wheel = {P3_EVENT_MOUSE_WHEEL, e.wheel.y};
        push(o);
        break;
    }
}

void P3_PumpEvents(void) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) take(e);
    poll_pad();
}
bool P3_PollEvent(P3_Event *e) {
    if (q.empty()) P3_PumpEvents();
    if (q.empty()) return false;
    *e = q.front();
    q.pop_front();
    return true;
}
bool P3_PushEvent(P3_Event *e) { push(*e); return true; }
bool P3_HasEvents(uint32_t, uint32_t) { return !q.empty(); }
uint32_t P3_GetMouseState(float *x, float *y) {
    if (x) *x = px;
    if (y) *y = py;
    return 0;
}
bool P3_StartTextInput(P3_Window *) { text_on = true; SDL_StartTextInput(); return true; }
bool P3_StopTextInput(P3_Window *) { text_on = false; SDL_StopTextInput(); return true; }
bool P3_TextInputActive(P3_Window *) { return text_on; }
bool P3_SetTextInputArea(P3_Window *, const P3_Rect *, int) { return true; }
