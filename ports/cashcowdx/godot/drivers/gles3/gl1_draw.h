// The picture of a 2D game through OpenGL 1.x: coloured, textured triangles into a small picture, then that picture
// scaled to the window. No Godot in here, so that test/gl1_test.cpp draws with it on a PC too.
//
// Every call has to come from the thread that made the GL context current.

#ifndef GL1_DRAW_H
#define GL1_DRAW_H

#include <stdint.h>

namespace GL1Draw {

const int PICTURE_W = 320;
const int PICTURE_H = 240;
const int MAX_TEXTURE = 2048; // Pinedra's limit. A taller texture is kept as several, see texture_piece_height

struct Vertex {
	float x, y; // pixels of the picture, y down
	float u, v; // 0..1 of the whole texture
	uint8_t r, g, b, a;
};

enum Blend {
	BLEND_MIX,
	BLEND_ADD,
	BLEND_SUB,
	BLEND_MUL,
	BLEND_PMALPHA,
	BLEND_DISABLED,
};

struct State {
	uint32_t texture = 0; // the id of texture_set, 0: none
	int piece = 0; // which piece of a tall texture
	Blend blend = BLEND_MIX;
	float white = 0.0f; // 0..1: how far the texture's colour goes to the vertex colour (the game's hit flash)
	bool clip = false;
	int clip_x = 0, clip_y = 0, clip_w = 0, clip_h = 0;
};

typedef void *(*GetProc)(const char *p_name);

// False when OpenGL lacks something; error() says what.
bool open(GetProc p_get_proc, int p_window_w, int p_window_h);
const char *error();
void close();

// RGBA, 8 bits each. Same id again: the new pixels replace the old ones. False: wider than MAX_TEXTURE, not kept.
bool texture_set(uint32_t p_id, const uint8_t *p_rgba, int p_w, int p_h);
void texture_free(uint32_t p_id);
// The texture's height and its number of pieces (1 for nearly all); each is MAX_TEXTURE high, the last one what's left.
// A draw's v runs over the whole texture and has to stay inside the piece that the state names. False: unknown id.
bool texture_pieces(uint32_t p_id, int &r_height, int &r_pieces);

void clear(uint8_t p_r, uint8_t p_g, uint8_t p_b);
// Triangles. Consecutive calls with an equal state go to OpenGL as one draw.
void draw(const Vertex *p_vertices, int p_count, const State &p_state);
// The finished picture to the window, as large as fits at 4:3. The caller swaps.
void finish();

} // namespace GL1Draw

#endif // GL1_DRAW_H
