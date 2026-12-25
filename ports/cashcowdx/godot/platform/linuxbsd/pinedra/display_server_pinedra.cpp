// See display_server_pinedra.h.

#include "display_server_pinedra.h"

#include "core/input/input.h"
#include "core/os/keyboard.h"
#include "drivers/gles3/canvas_gl1.h"
#include "drivers/gles3/rasterizer_gles3.h"
#include "scene/main/scene_tree.h"

#include <SDL2/SDL.h>

Vector<String> DisplayServerPinedra::get_rendering_drivers_func() {
	Vector<String> drivers;
	drivers.push_back("opengl3_es");
	return drivers;
}

DisplayServer *DisplayServerPinedra::create_func(const String &p_rendering_driver, WindowMode p_mode, VSyncMode p_vsync_mode, uint32_t p_flags, const Vector2i *p_position, const Vector2i &p_resolution, int p_screen, Context p_context, Error &r_error) {
	DisplayServerPinedra *ds = memnew(DisplayServerPinedra(p_resolution, r_error));
	if (r_error != OK) {
		memdelete(ds);
		return nullptr;
	}
	ds->vsync_mode = p_vsync_mode;
	return ds;
}

void DisplayServerPinedra::register_pinedra_driver() {
	register_create_function("pinedra", create_func, get_rendering_drivers_func);
}

Error DisplayServerPinedra::_open(const Size2i &p_window) {
	// SDL's own handlers for SIGTERM and SIGINT stay: they become SDL_QUIT, on which the game ends as if closed.
	ERR_FAIL_COND_V_MSG(SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0, ERR_CANT_CREATE, vformat("SDL can't start: %s.", SDL_GetError()));
	video = true;
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	window = SDL_CreateWindow("Cash Cow DX", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, p_window.x, p_window.y, SDL_WINDOW_OPENGL);
	ERR_FAIL_NULL_V_MSG(window, ERR_CANT_CREATE, vformat("SDL has no window: %s.", SDL_GetError()));
	context = SDL_GL_CreateContext(window);
	ERR_FAIL_NULL_V_MSG(context, ERR_CANT_CREATE, vformat("SDL has no OpenGL context: %s.", SDL_GetError()));
	SDL_GL_SetSwapInterval(1);
	SDL_ShowCursor(SDL_DISABLE);
	ERR_FAIL_COND_V(!CanvasGL1::open(&SDL_GL_GetProcAddress, p_window), ERR_CANT_CREATE);
	return OK;
}

DisplayServerPinedra::DisplayServerPinedra(const Size2i &p_window, Error &r_error) {
	r_error = _open(p_window);
	if (r_error != OK) {
		return;
	}
	RasterizerGLES3::make_current(false); // GLES, not desktop GL

	// One gamepad, always there: the game has one player and pauses when a gamepad goes. The id is in no mapping of
	// Godot's, so buttons and axes keep the numbers they're sent with (button_by_place).
	joy = Input::get_singleton()->get_unused_joy_id();
	Input::get_singleton()->joy_connection_changed(joy, true, "MiSTer gamepad", "4d695354657200000000000000000000");
}

DisplayServerPinedra::~DisplayServerPinedra() {
	CanvasGL1::close();
	if (context) {
		SDL_GL_DeleteContext(context);
	}
	if (window) {
		SDL_DestroyWindow(window);
	}
	if (video) {
		SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER);
	}
}

void DisplayServerPinedra::swap_buffers() {
	CanvasGL1::finish();
	SDL_GL_SwapWindow(window);
}

static Key godot_key(SDL_Scancode p_code) {
	if (p_code >= SDL_SCANCODE_A && p_code <= SDL_SCANCODE_Z) {
		return Key(int(Key::A) + (p_code - SDL_SCANCODE_A));
	}
	if (p_code >= SDL_SCANCODE_1 && p_code <= SDL_SCANCODE_9) {
		return Key(int(Key::KEY_1) + (p_code - SDL_SCANCODE_1));
	}
	if (p_code >= SDL_SCANCODE_F1 && p_code <= SDL_SCANCODE_F12) {
		return Key(int(Key::F1) + (p_code - SDL_SCANCODE_F1));
	}
	if (p_code >= SDL_SCANCODE_KP_1 && p_code <= SDL_SCANCODE_KP_9) {
		return Key(int(Key::KP_1) + (p_code - SDL_SCANCODE_KP_1));
	}
	switch (p_code) {
		case SDL_SCANCODE_0:
			return Key::KEY_0;
		case SDL_SCANCODE_KP_0:
			return Key::KP_0;
		case SDL_SCANCODE_KP_ENTER:
			return Key::KP_ENTER;
		case SDL_SCANCODE_KP_PLUS:
			return Key::KP_ADD;
		case SDL_SCANCODE_KP_MINUS:
			return Key::KP_SUBTRACT;
		case SDL_SCANCODE_KP_MULTIPLY:
			return Key::KP_MULTIPLY;
		case SDL_SCANCODE_KP_DIVIDE:
			return Key::KP_DIVIDE;
		case SDL_SCANCODE_KP_PERIOD:
			return Key::KP_PERIOD;
		case SDL_SCANCODE_RETURN:
			return Key::ENTER;
		case SDL_SCANCODE_ESCAPE:
			return Key::ESCAPE;
		case SDL_SCANCODE_BACKSPACE:
			return Key::BACKSPACE;
		case SDL_SCANCODE_TAB:
			return Key::TAB;
		case SDL_SCANCODE_SPACE:
			return Key::SPACE;
		case SDL_SCANCODE_LEFT:
			return Key::LEFT;
		case SDL_SCANCODE_RIGHT:
			return Key::RIGHT;
		case SDL_SCANCODE_UP:
			return Key::UP;
		case SDL_SCANCODE_DOWN:
			return Key::DOWN;
		case SDL_SCANCODE_HOME:
			return Key::HOME;
		case SDL_SCANCODE_END:
			return Key::END;
		case SDL_SCANCODE_PAGEUP:
			return Key::PAGEUP;
		case SDL_SCANCODE_PAGEDOWN:
			return Key::PAGEDOWN;
		case SDL_SCANCODE_INSERT:
			return Key::INSERT;
		case SDL_SCANCODE_DELETE:
			return Key::KEY_DELETE;
		case SDL_SCANCODE_LSHIFT:
		case SDL_SCANCODE_RSHIFT:
			return Key::SHIFT;
		case SDL_SCANCODE_LCTRL:
		case SDL_SCANCODE_RCTRL:
			return Key::CTRL;
		case SDL_SCANCODE_LALT:
		case SDL_SCANCODE_RALT:
			return Key::ALT;
		case SDL_SCANCODE_MINUS:
			return Key::MINUS;
		case SDL_SCANCODE_EQUALS:
			return Key::EQUAL;
		case SDL_SCANCODE_LEFTBRACKET:
			return Key::BRACKETLEFT;
		case SDL_SCANCODE_RIGHTBRACKET:
			return Key::BRACKETRIGHT;
		case SDL_SCANCODE_BACKSLASH:
			return Key::BACKSLASH;
		case SDL_SCANCODE_SEMICOLON:
			return Key::SEMICOLON;
		case SDL_SCANCODE_APOSTROPHE:
			return Key::APOSTROPHE;
		case SDL_SCANCODE_GRAVE:
			return Key::QUOTELEFT;
		case SDL_SCANCODE_COMMA:
			return Key::COMMA;
		case SDL_SCANCODE_PERIOD:
			return Key::PERIOD;
		case SDL_SCANCODE_SLASH:
			return Key::SLASH;
		default:
			return Key::NONE;
	}
}

void DisplayServerPinedra::_key(const SDL_Event &p_event) {
	const SDL_Keysym &sym = p_event.key.keysym;
	// The physical key by its place, the other by what the player's layout puts there.
	const Key physical = godot_key(sym.scancode);
	const Key key = godot_key(SDL_GetScancodeFromKey(SDL_GetKeyFromScancode(sym.scancode)));
	if (physical == Key::NONE) {
		return;
	}
	Ref<InputEventKey> ev;
	ev.instantiate();
	ev->set_pressed(p_event.type == SDL_KEYDOWN);
	ev->set_echo(p_event.key.repeat != 0);
	ev->set_keycode(key);
	ev->set_physical_keycode(physical);
	ev->set_key_label(key);
	ev->set_shift_pressed((sym.mod & KMOD_SHIFT) != 0);
	ev->set_ctrl_pressed((sym.mod & KMOD_CTRL) != 0);
	ev->set_alt_pressed((sym.mod & KMOD_ALT) != 0);
	Input::get_singleton()->parse_input_event(ev);
}

// Godot and the game go by a button's place: A is the lower one (it jumps), B the right one (it goes back). Pinedra's
// SDL goes by the names on a Super Nintendo pad, as MiSTer does, where the lower one is B and the right one A.
static JoyButton button_by_place(uint8_t p_button) {
	switch (p_button) {
		case SDL_CONTROLLER_BUTTON_A:
			return JoyButton::B;
		case SDL_CONTROLLER_BUTTON_B:
			return JoyButton::A;
		case SDL_CONTROLLER_BUTTON_X:
			return JoyButton::Y;
		case SDL_CONTROLLER_BUTTON_Y:
			return JoyButton::X;
		default:
			return JoyButton(p_button); // the other numbers are the same
	}
}

void DisplayServerPinedra::process_events() {
	Input *input = Input::get_singleton();
	SDL_Event e;
	while (SDL_PollEvent(&e)) {
		switch (e.type) {
			case SDL_QUIT:
				if (quit_countdown == 0) {
					quit_countdown = 60;
					if (window_event_callback.is_valid()) {
						window_event_callback.call(WINDOW_EVENT_CLOSE_REQUEST);
					}
				}
				break;
			case SDL_KEYDOWN:
			case SDL_KEYUP:
				_key(e);
				break;
			case SDL_CONTROLLERDEVICEADDED:
				SDL_GameControllerOpen(e.cdevice.which);
				break;
			case SDL_CONTROLLERDEVICEREMOVED:
				SDL_GameControllerClose(SDL_GameControllerFromInstanceID(e.cdevice.which));
				break;
			case SDL_CONTROLLERBUTTONDOWN:
			case SDL_CONTROLLERBUTTONUP:
				input->joy_button(joy, button_by_place(e.cbutton.button), e.cbutton.state == SDL_PRESSED);
				break;
			case SDL_CONTROLLERAXISMOTION:
				input->joy_axis(joy, JoyAxis(e.caxis.axis), MAX(-1.0f, e.caxis.value / 32767.0f));
				break;
		}
	}
	// The scene tree quits on the request by itself. In case a script holds it back, a second later all the same.
	if (quit_countdown > 1 && --quit_countdown == 1 && SceneTree::get_singleton()) {
		SceneTree::get_singleton()->quit();
	}
	DisplayServerHeadless::process_events(); // hands on the events that Input gathered
}
