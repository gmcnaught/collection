// The window, the OpenGL context, the keyboard and the gamepads through Pinedra's SDL2. What a full-screen game on a
// MiSTer has no use for (other windows, the clipboard, a mouse) stays as in DisplayServerHeadless.

#ifndef DISPLAY_SERVER_PINEDRA_H
#define DISPLAY_SERVER_PINEDRA_H

#include "servers/display_server_headless.h"

struct SDL_Window;
union SDL_Event;

class DisplayServerPinedra : public DisplayServerHeadless {
	static Vector<String> get_rendering_drivers_func();
	static DisplayServer *create_func(const String &p_rendering_driver, WindowMode p_mode, VSyncMode p_vsync_mode, uint32_t p_flags, const Vector2i *p_position, const Vector2i &p_resolution, int p_screen, Context p_context, Error &r_error);

	// What Godot sees: the game's picture. canvas_gl1 scales it to the window.
	const Size2i size = Size2i(320, 240);

	SDL_Window *window = nullptr;
	void *context = nullptr;
	bool video = false;
	VSyncMode vsync_mode = VSYNC_ENABLED;
	Callable window_event_callback;
	int quit_countdown = 0;
	int joy = -1;

	Error _open(const Size2i &p_window);
	void _key(const SDL_Event &p_event);

public:
	String get_name() const override { return "pinedra"; }

	int get_screen_count() const override { return 1; }
	Size2i screen_get_size(int p_screen = SCREEN_OF_MAIN_WINDOW) const override { return size; }
	Rect2i screen_get_usable_rect(int p_screen = SCREEN_OF_MAIN_WINDOW) const override { return Rect2i(Point2i(), size); }
	float screen_get_refresh_rate(int p_screen = SCREEN_OF_MAIN_WINDOW) const override { return 60.0; }

	// Kept for the game to read back, no more: the player's vertical sync setting is Pinedra Collection's (PND_VSYNC).
	void window_set_vsync_mode(VSyncMode p_vsync_mode, WindowID p_window = MAIN_WINDOW_ID) override { vsync_mode = p_vsync_mode; }
	VSyncMode window_get_vsync_mode(WindowID p_window = MAIN_WINDOW_ID) const override { return vsync_mode; }

	void window_set_window_event_callback(const Callable &p_callable, WindowID p_window = MAIN_WINDOW_ID) override { window_event_callback = p_callable; }
	Size2i window_get_size(WindowID p_window = MAIN_WINDOW_ID) const override { return size; }
	Size2i window_get_size_with_decorations(WindowID p_window = MAIN_WINDOW_ID) const override { return size; }
	WindowMode window_get_mode(WindowID p_window = MAIN_WINDOW_ID) const override { return WINDOW_MODE_FULLSCREEN; }
	bool window_can_draw(WindowID p_window = MAIN_WINDOW_ID) const override { return true; }
	bool can_any_window_draw() const override { return true; } // else Main::iteration() never draws

	void swap_buffers() override;
	void process_events() override;

	static void register_pinedra_driver();

	DisplayServerPinedra(const Size2i &p_window, Error &r_error);
	~DisplayServerPinedra();
};

#endif // DISPLAY_SERVER_PINEDRA_H
