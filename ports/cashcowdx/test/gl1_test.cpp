// Draws with gl1_draw on a PC and compares the window's pixels with the values worked out by hand:
//
//     g++ -O2 -o gl1_test test/gl1_test.cpp godot/drivers/gles3/gl1_draw.cpp $(sdl2-config --cflags --libs) -lGL
//     SDL_VIDEODRIVER=x11 LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a ./gl1_test [PICTURE.ppm]

#include "../godot/drivers/gles3/gl1_draw.h"

#include <GL/gl.h>
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>

using namespace GL1Draw;

static int failures = 0;
static int win_w, win_h;
static std::vector<uint8_t> screen;

struct RGB {
	int r, g, b;
};

static RGB at(int x, int y) { // the window, y down
	const uint8_t *p = &screen[((win_h - 1 - y) * win_w + x) * 4];
	return { p[0], p[1], p[2] };
}

static void grab() {
	finish();
	screen.resize(win_w * win_h * 4);
	glReadPixels(0, 0, win_w, win_h, GL_RGBA, GL_UNSIGNED_BYTE, screen.data());
}

static void expect(const char *what, int x, int y, RGB want, int slack = 1) {
	const RGB got = at(x, y);
	if (abs(got.r - want.r) > slack || abs(got.g - want.g) > slack || abs(got.b - want.b) > slack) {
		printf("FAIL %s at %d,%d: %d %d %d, not %d %d %d\n", what, x, y, got.r, got.g, got.b, want.r, want.g, want.b);
		failures++;
	}
}

static void quad(const State &s, float x, float y, float w, float h, uint8_t r = 255, uint8_t g = 255, uint8_t b = 255, uint8_t a = 255,
		float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1, float angle = 0) {
	const float cx = x + w / 2, cy = y + h / 2, c = cosf(angle), n = sinf(angle);
	auto corner = [&](float px, float py, float u, float v) {
		const float dx = px - cx, dy = py - cy;
		return Vertex{ angle == 0 ? px : cx + dx * c - dy * n, angle == 0 ? py : cy + dx * n + dy * c, u, v, r, g, b, a };
	};
	const Vertex q[4] = { corner(x, y, u0, v0), corner(x, y + h, u0, v1), corner(x + w, y + h, u1, v1), corner(x + w, y, u1, v0) };
	const Vertex t[6] = { q[0], q[1], q[2], q[0], q[2], q[3] };
	draw(t, 6, s);
}

static RGB level(int x, int y) { // every texel of the level art is its own colour
	return { x & 255, y, (x >> 8) * 40 };
}

int main(int argc, char **argv) {
	if (SDL_Init(SDL_INIT_VIDEO) != 0) {
		printf("SDL: %s\n", SDL_GetError());
		return 2;
	}
	const int sizes[3][2] = { { 320, 240 }, { 640, 480 }, { 848, 480 } };
	for (auto &size : sizes) {
		win_w = size[0];
		win_h = size[1];
		SDL_Window *window = SDL_CreateWindow("gl1_test", 0, 0, win_w, win_h, SDL_WINDOW_OPENGL);
		SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
		if (!context) {
			printf("SDL: %s\n", SDL_GetError());
			return 2;
		}
		if (!open(&SDL_GL_GetProcAddress, win_w, win_h)) {
			printf("FAIL open: %s\n", error());
			return 1;
		}

		// 1: 4x4 texels, each its own colour, the last column clear; 2: the level art; 3: half alpha; 4: a tall sheet
		std::vector<uint8_t> px(4 * 4 * 4);
		auto texel = [](int x, int y) { return RGB{ 40 + x * 60, 30 + y * 70, 200 - x * 30 }; };
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++) {
				const RGB c = texel(x, y);
				uint8_t *p = &px[(y * 4 + x) * 4];
				p[0] = c.r, p[1] = c.g, p[2] = c.b, p[3] = x == 3 ? 0 : 255;
			}
		}
		texture_set(1, px.data(), 4, 4);
		const int LW = 1472;
		px.assign(LW * 240 * 4, 255);
		for (int y = 0; y < 240; y++) {
			for (int x = 0; x < LW; x++) {
				const RGB c = level(x, y);
				uint8_t *p = &px[(y * LW + x) * 4];
				p[0] = c.r, p[1] = c.g, p[2] = c.b;
			}
		}
		texture_set(2, px.data(), LW, 240);
		px.assign({ 200, 100, 50, 128 });
		texture_set(3, px.data(), 1, 1);
		px.assign(20 * 3072 * 4, 255);
		for (int i = 0; i < 20 * 3072; i++) {
			const int y = i / 20;
			px[i * 4] = y & 255, px[i * 4 + 1] = (y >> 8) * 20, px[i * 4 + 2] = 7;
		}
		texture_set(4, px.data(), 20, 3072);
		int h = 0, pieces = 0;
		if (!texture_pieces(4, h, pieces) || h != 3072 || pieces != 2) {
			printf("FAIL a tall texture's pieces: %d %d\n", h, pieces);
			failures++;
		}
		if (texture_set(5, px.data(), 2049, 1) || texture_pieces(5, h, pieces)) {
			printf("FAIL a texture wider than the limit was taken\n");
			failures++;
		}

		// frame 1: the level art, scrolled; frame 2: the rest. Two frames, so that the state between them is seen too.
		clear(0, 0, 0);
		State s;
		s.texture = 2;
		quad(s, -700, 0, LW, 240);
		grab();
		const int zoom = win_h / 240, ox = (win_w - 320 * zoom) / 2;
		for (int y = 0; y < 240; y++) {
			for (int x = 0; x < 320; x++) {
				for (int sub = 0; sub < zoom * zoom; sub++) {
					expect("level art", ox + x * zoom + sub % zoom, y * zoom + sub / zoom, level(x + 700, y), 0);
				}
			}
		}

		clear(100, 60, 20);
		const RGB back = { 100, 60, 20 };
		s = State();
		s.texture = 1;
		quad(s, 10, 10, 4, 4); // opaque, with clear texels
		quad(s, 20, 10, 4, 4, 128, 255, 64); // times a colour
		quad(s, 30, 10, 4, 4, 255, 255, 255, 255, 1, 0, 0, 1); // left and right swapped
		quad(s, 40, 10, 4, 4, 255, 255, 255, 255, 0, 1, 1, 0); // upside down
		quad(s, 50, 10, 4, 4, 255, 255, 255, 255, 0, 0, 1, 1, float(M_PI / 2)); // a quarter turn
		s.white = 1.0f;
		quad(s, 60, 10, 4, 4); // the hit flash, full
		s.white = 0.5f;
		quad(s, 70, 10, 4, 4); // and half
		s.white = 0.0f;
		quad(s, 80, 10, 4, 4); // and off again
		s.texture = 3;
		quad(s, 10, 30, 8, 8); // half alpha
		quad(s, 20, 30, 8, 8, 255, 255, 255, 128); // times half
		s.blend = BLEND_ADD;
		quad(s, 30, 30, 8, 8);
		s.blend = BLEND_SUB;
		quad(s, 40, 30, 8, 8);
		s.blend = BLEND_MUL;
		quad(s, 50, 30, 8, 8);
		s.blend = BLEND_PMALPHA;
		quad(s, 60, 30, 8, 8);
		s.blend = BLEND_DISABLED;
		quad(s, 70, 30, 8, 8);
		s = State();
		quad(s, 80, 30, 8, 8, 1, 2, 3); // no texture
		s.clip = true;
		s.clip_x = 100, s.clip_y = 32, s.clip_w = 4, s.clip_h = 2;
		quad(s, 90, 20, 40, 40, 255, 0, 0); // clipped
		s.clip = false;
		const Vertex poly[6] = {
			// a polygon with a colour at each corner: black at the left, blue at the right
			{ 10, 50, 0, 0, 0, 0, 0, 255 }, { 10, 60, 0, 0, 0, 0, 0, 255 }, { 110, 60, 0, 0, 0, 0, 250, 255 },
			{ 10, 50, 0, 0, 0, 0, 0, 255 }, { 110, 60, 0, 0, 0, 0, 250, 255 }, { 110, 50, 0, 0, 0, 0, 250, 255 }
		};
		draw(poly, 6, s);
		quad(s, 200, 100, 40, 40, 0, 255, 0, 255, 0, 0, 1, 1, float(M_PI / 4)); // on its corner
		s.texture = 4;
		s.piece = 1;
		quad(s, 150, 10, 20, 100, 255, 255, 255, 255, 0, 2100 / 3072.0f, 1, 2200 / 3072.0f);
		grab();

		auto pic = [&](const char *what, int x, int y, RGB want, int slack = 1) { expect(what, ox + x * zoom, y * zoom, want, slack); };
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++) {
				const RGB c = texel(x, y);
				const bool clear_texel = x == 3;
				pic("opaque", 10 + x, 10 + y, clear_texel ? back : c, 0);
				pic("coloured", 20 + x, 10 + y, clear_texel ? back : RGB{ c.r * 128 / 255, c.g, c.b * 64 / 255 });
				pic("swapped", 30 + 3 - x, 10 + y, clear_texel ? back : c, 0);
				pic("upside down", 40 + x, 10 + 3 - y, clear_texel ? back : c, 0);
				pic("quarter turn", 50 + 3 - y, 10 + x, clear_texel ? back : c, 0);
				pic("flash", 60 + x, 10 + y, clear_texel ? back : RGB{ 255, 255, 255 }, 0);
				pic("half flash", 70 + x, 10 + y, clear_texel ? back : RGB{ (c.r + 255) / 2, (c.g + 255) / 2, (c.b + 255) / 2 }, 2);
				pic("flash off", 80 + x, 10 + y, clear_texel ? back : c, 0);
			}
		}
		pic("half alpha", 14, 34, { 150, 80, 35 });
		pic("quarter alpha", 24, 34, { 125, 70, 28 });
		pic("add", 34, 34, { 200, 110, 45 });
		pic("subtract", 44, 34, { 0, 10, 0 });
		pic("multiply", 54, 34, { 78, 24, 4 });
		pic("premultiplied", 64, 34, { 250, 130, 60 });
		pic("no blending", 74, 34, { 200, 100, 50 }, 0);
		pic("no texture", 84, 34, { 1, 2, 3 }, 0);
		pic("clip inside", 100, 32, { 255, 0, 0 }, 0);
		pic("clip inside", 103, 33, { 255, 0, 0 }, 0);
		pic("clip left", 99, 32, back, 0);
		pic("clip right", 104, 32, back, 0);
		pic("clip above", 101, 31, back, 0);
		pic("clip below", 101, 34, back, 0);
		for (int x = 0; x < 100; x += 9) {
			pic("polygon", 10 + x, 55, { 0, 0, int((x + 0.5f) * 2.5f) }, 2);
		}
		int green = 0;
		for (int y = 80; y < 160; y++) {
			for (int x = 180; x < 260; x++) {
				green += at(ox + x * zoom, y * zoom).g == 255;
			}
		}
		if (abs(green - 1600) > 40) {
			printf("FAIL turned by 45 degrees: %d pixels, not about 1600\n", green);
			failures++;
		}
		for (int y = 0; y < 100; y++) {
			pic("tall sheet", 160, 10 + y, { (2100 + y) & 255, ((2100 + y) >> 8) * 20, 7 }, 0);
		}
		if (ox > 0) {
			expect("side bar", ox - 1, 100, { 0, 0, 0 }, 0);
			expect("side bar", ox + 320 * zoom, 100, { 0, 0, 0 }, 0);
		}
		if (glGetError() != GL_NO_ERROR) {
			printf("FAIL OpenGL reports an error\n");
			failures++;
		}
		if (argc > 1 && win_w == 640) {
			FILE *f = fopen(argv[1], "wb");
			fprintf(f, "P6\n%d %d\n255\n", win_w, win_h);
			for (int y = 0; y < win_h; y++) {
				for (int x = 0; x < win_w; x++) {
					const RGB c = at(x, y);
					const uint8_t b[3] = { uint8_t(c.r), uint8_t(c.g), uint8_t(c.b) };
					fwrite(b, 1, 3, f);
				}
			}
			fclose(f);
		}
		close();
		SDL_GL_DeleteContext(context);
		SDL_DestroyWindow(window);
		printf("%dx%d done\n", win_w, win_h);
	}
	SDL_Quit();
	printf(failures ? "%d failures\n" : "all as expected\n", failures);
	return failures != 0;
}
