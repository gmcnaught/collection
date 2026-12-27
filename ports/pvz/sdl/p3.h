/* p3.h - the part of SDL 3 and SDL3_mixer that PvZ-Portable uses, over the runtime's SDL2 (p3.cpp, p3mix.cpp).
 *
 * Pinedra's SDL2 has the window, the core's input and the sound of the MiSTer; there is no SDL 3 for it. The game
 * includes <SDL3/SDL.h> and <SDL3_mixer/SDL_mixer.h>, which are the two headers beside this one: they take the
 * names from here. Everything has a prefix of its own (P3_, and the macros below give the game SDL 3's names), because
 * SDL2 has functions of the same names with other parameters, and both are in one program.
 *
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
 * distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct P3_Window P3_Window;
typedef struct P3_Cursor P3_Cursor;
typedef struct P3_Surface P3_Surface;
typedef struct P3_AudioStream P3_AudioStream;
typedef void *P3_GLContext;
typedef uint32_t P3_PropertiesID;
typedef uint32_t P3_AudioDeviceID;
typedef uint64_t P3_WindowFlags;
typedef struct { int x, y, w, h; } P3_Rect;

enum {
    P3_INIT_VIDEO = 1, P3_INIT_EVENTS = 2, P3_INIT_GAMEPAD = 4, P3_INIT_AUDIO = 8,
    P3_WINDOW_FULLSCREEN = 1, P3_WINDOW_OPENGL = 2, P3_WINDOW_RESIZABLE = 4, P3_WINDOW_HIGH_PIXEL_DENSITY = 8,
    P3_WINDOW_INPUT_FOCUS = 16
};
typedef enum { P3_GL_CONTEXT_PROFILE_MASK, P3_GL_CONTEXT_MAJOR_VERSION, P3_GL_CONTEXT_MINOR_VERSION } P3_GLAttr;
enum { P3_GL_CONTEXT_PROFILE_COMPATIBILITY = 2, P3_GL_CONTEXT_PROFILE_ES = 4 };
typedef enum {
    P3_SYSTEM_CURSOR_DEFAULT, P3_SYSTEM_CURSOR_POINTER, P3_SYSTEM_CURSOR_TEXT, P3_SYSTEM_CURSOR_NOT_ALLOWED,
    P3_SYSTEM_CURSOR_MOVE, P3_SYSTEM_CURSOR_NESW_RESIZE, P3_SYSTEM_CURSOR_NS_RESIZE, P3_SYSTEM_CURSOR_NWSE_RESIZE,
    P3_SYSTEM_CURSOR_EW_RESIZE, P3_SYSTEM_CURSOR_WAIT
} P3_SystemCursor;
enum { P3_LOG_CATEGORY_APPLICATION = 0, P3_LOG_PRIORITY_INFO = 3, P3_LOG_PRIORITY_ERROR = 5 };
enum { P3_MESSAGEBOX_ERROR = 16 };
enum { P3_PIXELFORMAT_BGRA32 = 1 };

/* the events: SDL 3's numbers, whose order the game does not depend on */
enum {
    P3_EVENT_FIRST = 0, P3_EVENT_QUIT = 0x100, P3_EVENT_WILL_ENTER_BACKGROUND = 0x103,
    P3_EVENT_DID_ENTER_FOREGROUND = 0x106, P3_EVENT_WINDOW_EXPOSED = 0x204, P3_EVENT_WINDOW_RESIZED = 0x206,
    P3_EVENT_WINDOW_PIXEL_SIZE_CHANGED, P3_EVENT_WINDOW_MINIMIZED = 0x209, P3_EVENT_WINDOW_RESTORED = 0x20B,
    P3_EVENT_WINDOW_MOUSE_ENTER, P3_EVENT_WINDOW_MOUSE_LEAVE, P3_EVENT_WINDOW_FOCUS_GAINED,
    P3_EVENT_WINDOW_FOCUS_LOST, P3_EVENT_WINDOW_CLOSE_REQUESTED, P3_EVENT_KEY_DOWN = 0x300, P3_EVENT_KEY_UP,
    P3_EVENT_TEXT_INPUT = 0x303, P3_EVENT_MOUSE_MOTION = 0x400, P3_EVENT_MOUSE_BUTTON_DOWN,
    P3_EVENT_MOUSE_BUTTON_UP, P3_EVENT_MOUSE_WHEEL, P3_EVENT_GAMEPAD_AXIS_MOTION = 0x650,
    P3_EVENT_GAMEPAD_BUTTON_DOWN, P3_EVENT_GAMEPAD_BUTTON_UP, P3_EVENT_GAMEPAD_ADDED, P3_EVENT_GAMEPAD_REMOVED,
    P3_EVENT_LAST = 0xFFFF
};
enum { P3_BUTTON_LEFT = 1, P3_BUTTON_MIDDLE = 2, P3_BUTTON_RIGHT = 3 };
typedef uint32_t P3_Keycode;
typedef uint16_t P3_Keymod;
enum { P3_KMOD_SHIFT = 0x0003, P3_KMOD_CTRL = 0x00C0, P3_KMOD_ALT = 0x0300, P3_KMOD_GUI = 0x0C00 };
typedef struct { uint32_t type; P3_Keycode key; P3_Keymod mod; bool down, repeat; } P3_KeyboardEvent;
typedef struct { uint32_t type; float x, y; } P3_MouseMotionEvent;
typedef struct { uint32_t type, which; uint8_t button, clicks; float x, y; } P3_MouseButtonEvent;
typedef struct { uint32_t type; int32_t integer_y; } P3_MouseWheelEvent;
typedef struct { uint32_t type; const char *text; } P3_TextInputEvent;
/* the gamepad: the buttons by their places */
typedef uint32_t P3_JoystickID;
typedef struct P3_Gamepad P3_Gamepad;
typedef enum {
    P3_GAMEPAD_BUTTON_SOUTH, P3_GAMEPAD_BUTTON_EAST, P3_GAMEPAD_BUTTON_WEST, P3_GAMEPAD_BUTTON_NORTH,
    P3_GAMEPAD_BUTTON_BACK, P3_GAMEPAD_BUTTON_GUIDE, P3_GAMEPAD_BUTTON_START, P3_GAMEPAD_BUTTON_LEFT_STICK,
    P3_GAMEPAD_BUTTON_RIGHT_STICK, P3_GAMEPAD_BUTTON_LEFT_SHOULDER, P3_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    P3_GAMEPAD_BUTTON_DPAD_UP, P3_GAMEPAD_BUTTON_DPAD_DOWN, P3_GAMEPAD_BUTTON_DPAD_LEFT, P3_GAMEPAD_BUTTON_DPAD_RIGHT
} P3_GamepadButton;
enum { P3_GAMEPAD_AXIS_LEFTX, P3_GAMEPAD_AXIS_LEFTY, P3_GAMEPAD_AXIS_RIGHTX, P3_GAMEPAD_AXIS_RIGHTY,
       P3_GAMEPAD_AXIS_LEFT_TRIGGER, P3_GAMEPAD_AXIS_RIGHT_TRIGGER };
typedef struct { uint32_t type; P3_JoystickID which; } P3_GamepadDeviceEvent;
typedef struct { uint32_t type; P3_JoystickID which; uint8_t button; bool down; } P3_GamepadButtonEvent;
typedef struct { uint32_t type; P3_JoystickID which; uint8_t axis; int16_t value; } P3_GamepadAxisEvent;
typedef union {
    uint32_t type;
    P3_KeyboardEvent key;
    P3_MouseMotionEvent motion;
    P3_MouseButtonEvent button;
    P3_MouseWheelEvent wheel;
    P3_TextInputEvent text;
    P3_GamepadDeviceEvent gdevice;
    P3_GamepadButtonEvent gbutton;
    P3_GamepadAxisEvent gaxis;
} P3_Event;

bool P3_Init(uint32_t flags);
bool P3_InitSubSystem(uint32_t flags);
void P3_Quit(void);
const char *P3_GetError(void);
uint64_t P3_GetTicks(void);
uint64_t P3_GetPerformanceCounter(void);
uint64_t P3_GetPerformanceFrequency(void);
void P3_Delay(uint32_t ms);
void P3_DelayNS(uint64_t ns);
size_t P3_strlcpy(char *dst, const char *src, size_t size);
char *P3_iconv_string(const char *to, const char *from, const char *in, size_t bytes);
void P3_free(void *p);
void P3_LogMessage(int category, int priority, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
bool P3_ShowSimpleMessageBox(uint32_t flags, const char *title, const char *message, P3_Window *w);
bool P3_SetHint(const char *name, const char *value);
const char *P3_GetBasePath(void);
char *P3_GetPrefPath(const char *org, const char *app);
char *P3_GetClipboardText(void);
bool P3_SetClipboardText(const char *text);

P3_Window *P3_CreateWindow(const char *title, int w, int h, P3_WindowFlags flags);
void P3_DestroyWindow(P3_Window *w);
P3_WindowFlags P3_GetWindowFlags(P3_Window *w);
bool P3_SetWindowFullscreen(P3_Window *w, bool on);
bool P3_SetWindowTitle(P3_Window *w, const char *title);
bool P3_GetWindowSize(P3_Window *w, int *x, int *y);
bool P3_GetWindowSizeInPixels(P3_Window *w, int *x, int *y);
bool P3_GL_SetAttribute(P3_GLAttr a, int v);
P3_GLContext P3_GL_CreateContext(P3_Window *w);
bool P3_GL_DestroyContext(P3_GLContext c);
bool P3_GL_SetSwapInterval(int n);
bool P3_GL_SwapWindow(P3_Window *w);
void *P3_GL_GetProcAddress(const char *name);

/* the pointer: the MiSTer shows none of its own, the game draws it (P3_PointerAt, pvz-pinedra.patch) */
P3_Surface *P3_CreateSurfaceFrom(int w, int h, int format, void *pixels, int pitch);
void P3_DestroySurface(P3_Surface *s);
P3_Cursor *P3_CreateColorCursor(P3_Surface *s, int x, int y);
P3_Cursor *P3_CreateSystemCursor(P3_SystemCursor id);
P3_Cursor *P3_GetDefaultCursor(void);
void P3_DestroyCursor(P3_Cursor *c);
bool P3_SetCursor(P3_Cursor *c);
bool P3_ShowCursor(void);
bool P3_HideCursor(void);
/* true while there is one to draw; its place in the window, and the hand (over something to press) or the arrow */
bool P3_PointerAt(float *x, float *y, bool *hand);
#define P3_POINTER_W 24
#define P3_POINTER_H 32
/* the pictures of both, ARGB, their hot spot at (hx, hy) */
const uint32_t *P3_PointerPicture(bool hand, int *hx, int *hy);

bool P3_PollEvent(P3_Event *e);
bool P3_PushEvent(P3_Event *e);
bool P3_IsGamepad(P3_JoystickID id);
P3_Gamepad *P3_OpenGamepad(P3_JoystickID id);
const char *P3_GetGamepadName(P3_Gamepad *g);
void P3_PumpEvents(void);
bool P3_HasEvents(uint32_t first, uint32_t last);
uint32_t P3_GetMouseState(float *x, float *y);
bool P3_StartTextInput(P3_Window *w);
bool P3_StopTextInput(P3_Window *w);
bool P3_TextInputActive(P3_Window *w);
bool P3_SetTextInputArea(P3_Window *w, const P3_Rect *r, int cursor);

/* the mixer, p3mix.cpp */
enum { P3_AUDIO_F32 = 1 };
#define P3_AUDIO_BYTESIZE(f) 2 /* what a decoded sound takes here: 16 bits */
#define P3_AUDIO_DEVICE_DEFAULT_PLAYBACK 0xFFFFFFFFu
typedef struct { int format, channels, freq; } P3_AudioSpec;
const char *P3_GetCurrentAudioDriver(void);
bool P3_GetAudioDeviceFormat(P3_AudioDeviceID d, P3_AudioSpec *spec, int *frames);
typedef struct P3_IOStream P3_IOStream;
typedef void (*P3_AudioStreamCallback)(void *user, P3_AudioStream *s, int additional, int total);
P3_IOStream *P3_IOFromConstMem(const void *p, size_t n);
P3_AudioStream *P3_CreateAudioStream(const P3_AudioSpec *in, const P3_AudioSpec *out);
void P3_DestroyAudioStream(P3_AudioStream *s);
bool P3_SetAudioStreamGetCallback(P3_AudioStream *s, P3_AudioStreamCallback cb, void *user);
bool P3_PutAudioStreamData(P3_AudioStream *s, const void *p, int bytes);
bool P3_ClearAudioStream(P3_AudioStream *s);
P3_PropertiesID P3_CreateProperties(void);
void P3_DestroyProperties(P3_PropertiesID p);
bool P3_SetNumberProperty(P3_PropertiesID p, const char *name, int64_t v);
int64_t P3_GetNumberProperty(P3_PropertiesID p, const char *name, int64_t v);
bool P3_PauseAudioDevice(P3_AudioDeviceID d);
bool P3_ResumeAudioDevice(P3_AudioDeviceID d);

typedef struct MIX_Mixer MIX_Mixer;
typedef struct MIX_Audio MIX_Audio;
typedef struct MIX_Track MIX_Track;
#define MIX_PROP_PLAY_LOOPS_NUMBER "loops"
#define MIX_PROP_MIXER_DEVICE_NUMBER "device"
bool MIX_Init(void);
void MIX_Quit(void);
MIX_Mixer *MIX_CreateMixerDevice(P3_AudioDeviceID d, const P3_AudioSpec *spec);
void MIX_DestroyMixer(MIX_Mixer *m);
P3_PropertiesID MIX_GetMixerProperties(MIX_Mixer *m);
bool MIX_GetMixerFormat(MIX_Mixer *m, P3_AudioSpec *spec);
bool MIX_SetMixerGain(MIX_Mixer *m, float g);
float MIX_GetMixerGain(MIX_Mixer *m);
void MIX_LockMixer(MIX_Mixer *m);
void MIX_UnlockMixer(MIX_Mixer *m);
MIX_Audio *MIX_LoadAudio(MIX_Mixer *m, const char *path, bool predecode);
MIX_Audio *MIX_LoadAudio_IO(MIX_Mixer *m, P3_IOStream *io, bool predecode, bool closeio);
void MIX_DestroyAudio(MIX_Audio *a);
int64_t MIX_GetAudioDuration(MIX_Audio *a);
int64_t MIX_AudioFramesToMS(MIX_Audio *a, int64_t frames);
bool MIX_GetAudioFormat(MIX_Audio *a, P3_AudioSpec *spec);
MIX_Track *MIX_CreateTrack(MIX_Mixer *m);
void MIX_DestroyTrack(MIX_Track *t);
bool MIX_SetTrackAudio(MIX_Track *t, MIX_Audio *a);
bool MIX_SetTrackAudioStream(MIX_Track *t, P3_AudioStream *s);
bool MIX_TagTrack(MIX_Track *t, const char *tag);
bool MIX_SetTrackGain(MIX_Track *t, float g);
bool MIX_SetTrackFrequencyRatio(MIX_Track *t, float r);
bool MIX_PlayTrack(MIX_Track *t, P3_PropertiesID options);
bool MIX_StopTrack(MIX_Track *t, int64_t fade);
bool MIX_PauseTrack(MIX_Track *t);
bool MIX_ResumeTrack(MIX_Track *t);
bool MIX_TrackPlaying(MIX_Track *t);
bool MIX_TrackPaused(MIX_Track *t);

#ifdef __cplusplus
}
#endif
