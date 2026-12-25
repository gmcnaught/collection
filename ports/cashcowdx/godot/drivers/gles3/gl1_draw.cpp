// See gl1_draw.h.

#include "gl1_draw.h"

#include <string.h>

#include <unordered_map>
#include <vector>

namespace GL1Draw {

namespace {

// OpenGL's own names, without a GL header: Godot's glad header (GLES 3) can't share a file with GL/gl.h.
typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef float GLfloat;
typedef double GLdouble;

enum : GLenum {
	GL_TRIANGLES = 0x0004,
	GL_ZERO = 0,
	GL_ONE = 1,
	GL_SRC_ALPHA = 0x0302,
	GL_ONE_MINUS_SRC_ALPHA = 0x0303,
	GL_DST_COLOR = 0x0306,
	GL_SCISSOR_TEST = 0x0C11,
	GL_BLEND = 0x0BE2,
	GL_DEPTH_TEST = 0x0B71,
	GL_CULL_FACE = 0x0B44,
	GL_DITHER = 0x0BD0,
	GL_TEXTURE_2D = 0x0DE1,
	GL_UNSIGNED_BYTE = 0x1401,
	GL_FLOAT = 0x1406,
	GL_MODELVIEW = 0x1700,
	GL_PROJECTION = 0x1701,
	GL_RGBA = 0x1908,
	GL_RGBA8 = 0x8058,
	GL_MODULATE = 0x2100,
	GL_REPLACE = 0x1E01,
	GL_NEAREST = 0x2600,
	GL_TEXTURE_ENV = 0x2300,
	GL_TEXTURE_ENV_MODE = 0x2200,
	GL_TEXTURE_ENV_COLOR = 0x2201,
	GL_TEXTURE_MAG_FILTER = 0x2800,
	GL_TEXTURE_MIN_FILTER = 0x2801,
	GL_TEXTURE_WRAP_S = 0x2802,
	GL_TEXTURE_WRAP_T = 0x2803,
	GL_CLAMP_TO_EDGE = 0x812F,
	GL_VERTEX_ARRAY = 0x8074,
	GL_COLOR_ARRAY = 0x8076,
	GL_TEXTURE_COORD_ARRAY = 0x8078,
	GL_COLOR_BUFFER_BIT = 0x4000,
	GL_FUNC_ADD = 0x8006,
	GL_FUNC_REVERSE_SUBTRACT = 0x800B,
	GL_COMBINE = 0x8570,
	GL_COMBINE_RGB = 0x8571,
	GL_COMBINE_ALPHA = 0x8572,
	GL_INTERPOLATE = 0x8575,
	GL_CONSTANT = 0x8576,
	GL_PRIMARY_COLOR = 0x8577,
	GL_SOURCE0_RGB = 0x8580,
	GL_SOURCE1_RGB = 0x8581,
	GL_SOURCE2_RGB = 0x8582,
	GL_SOURCE0_ALPHA = 0x8588,
	GL_SOURCE1_ALPHA = 0x8589,
	GL_OPERAND0_RGB = 0x8590,
	GL_OPERAND1_RGB = 0x8591,
	GL_OPERAND2_RGB = 0x8592,
	GL_OPERAND0_ALPHA = 0x8598,
	GL_OPERAND1_ALPHA = 0x8599,
	GL_SRC_COLOR = 0x0300,
	GL_TEXTURE = 0x1702,
	GL_FRAMEBUFFER = 0x8D40,
	GL_COLOR_ATTACHMENT0 = 0x8CE0,
	GL_FRAMEBUFFER_COMPLETE = 0x8CD5,
	GL_UNPACK_ALIGNMENT = 0x0CF5,
};

#define GL1_FUNCTIONS(X) \
	X(void, glEnable, (GLenum)) \
	X(void, glDisable, (GLenum)) \
	X(void, glBlendFunc, (GLenum, GLenum)) \
	X(void, glBlendEquation, (GLenum)) \
	X(void, glScissor, (GLint, GLint, GLsizei, GLsizei)) \
	X(void, glViewport, (GLint, GLint, GLsizei, GLsizei)) \
	X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
	X(void, glClear, (GLenum)) \
	X(void, glMatrixMode, (GLenum)) \
	X(void, glLoadIdentity, ()) \
	X(void, glOrtho, (GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble)) \
	X(void, glGenTextures, (GLsizei, GLuint *)) \
	X(void, glDeleteTextures, (GLsizei, const GLuint *)) \
	X(void, glBindTexture, (GLenum, GLuint)) \
	X(void, glTexParameteri, (GLenum, GLenum, GLint)) \
	X(void, glTexEnvi, (GLenum, GLenum, GLint)) \
	X(void, glTexEnvfv, (GLenum, GLenum, const GLfloat *)) \
	X(void, glPixelStorei, (GLenum, GLint)) \
	X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
	X(void, glTexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
	X(void, glEnableClientState, (GLenum)) \
	X(void, glVertexPointer, (GLint, GLenum, GLsizei, const void *)) \
	X(void, glTexCoordPointer, (GLint, GLenum, GLsizei, const void *)) \
	X(void, glColorPointer, (GLint, GLenum, GLsizei, const void *)) \
	X(void, glDrawArrays, (GLenum, GLint, GLsizei))

#define GL1_FRAMEBUFFER_FUNCTIONS(X) \
	X(void, glGenFramebuffersEXT, (GLsizei, GLuint *)) \
	X(void, glDeleteFramebuffersEXT, (GLsizei, const GLuint *)) \
	X(void, glBindFramebufferEXT, (GLenum, GLuint)) \
	X(void, glFramebufferTexture2DEXT, (GLenum, GLenum, GLenum, GLuint, GLint)) \
	X(GLenum, glCheckFramebufferStatusEXT, (GLenum))

#define GL1_DECLARE(m_ret, m_name, m_args) m_ret(*m_name) m_args = nullptr;
GL1_FUNCTIONS(GL1_DECLARE)
GL1_FRAMEBUFFER_FUNCTIONS(GL1_DECLARE)
#undef GL1_DECLARE

struct Texture {
	std::vector<GLuint> pieces;
	int w = 0;
	int h = 0;
};
std::unordered_map<uint32_t, Texture> textures;

const char *error_text = "";
bool opened = false;
int window_w = 0, window_h = 0;
int out_x = 0, out_y = 0, out_w = 0, out_h = 0; // the picture in the window
GLuint picture = 0; // the texture that the frame is drawn into
GLuint framebuffer = 0;
bool in_picture = false; // else OpenGL draws to the window, as it does from finish() on, through the caller's swap

// The triangles not sent yet, all with one state.
const int MAX_PENDING = 3072;
Vertex pending[MAX_PENDING];
int pending_count = 0;
State pending_state;

// What OpenGL has now, so that a draw sends only what changed.
GLuint now_texture = 0;
int now_blend = -1;
float now_white = -1.0f;
bool now_clip = false;

int piece_height(const Texture &p_t, int p_piece) {
	const int left = p_t.h - p_piece * MAX_TEXTURE;
	return left < MAX_TEXTURE ? left : MAX_TEXTURE;
}

void bind(GLuint p_name) {
	if (now_texture != p_name) {
		if (p_name == 0) {
			glDisable(GL_TEXTURE_2D);
		} else {
			if (now_texture == 0) {
				glEnable(GL_TEXTURE_2D);
			}
			glBindTexture(GL_TEXTURE_2D, p_name);
		}
		now_texture = p_name;
	}
}

void set_blend(int p_blend) {
	if (now_blend == p_blend) {
		return;
	}
	if (p_blend == BLEND_DISABLED) {
		glDisable(GL_BLEND);
	} else {
		if (now_blend == BLEND_DISABLED || now_blend < 0) {
			glEnable(GL_BLEND);
		}
		if (p_blend == BLEND_SUB || now_blend == BLEND_SUB || now_blend < 0) {
			glBlendEquation(p_blend == BLEND_SUB ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD);
		}
		switch (p_blend) {
			case BLEND_ADD:
			case BLEND_SUB:
				glBlendFunc(GL_SRC_ALPHA, GL_ONE);
				break;
			case BLEND_MUL:
				glBlendFunc(GL_DST_COLOR, GL_ZERO);
				break;
			case BLEND_PMALPHA:
				glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
				break;
			default:
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				break;
		}
	}
	now_blend = p_blend;
}

// The texture times the vertex colour, or, for a flash, the texture's colour mixed with the vertex colour by `p_white`.
// The combiner's operands are set once, in open(): only the mode and the constant change here.
void set_white(float p_white) {
	if (now_white == p_white) {
		return;
	}
	if (p_white <= 0.0f) {
		glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	} else {
		const GLfloat constant[4] = { 0.0f, 0.0f, 0.0f, p_white };
		if (now_white <= 0.0f) {
			glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
		}
		glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, constant);
	}
	now_white = p_white;
}

void to_picture() {
	if (in_picture) {
		return;
	}
	in_picture = true;
	glBindFramebufferEXT(GL_FRAMEBUFFER, framebuffer);
	glViewport(0, 0, PICTURE_W, PICTURE_H);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, PICTURE_W, PICTURE_H, 0, -1, 1);
	glMatrixMode(GL_MODELVIEW);
}

void flush() {
	if (pending_count == 0) {
		return;
	}
	to_picture();
	const State &s = pending_state;
	GLuint name = 0;
	if (s.texture != 0) {
		name = textures[s.texture].pieces[s.piece];
	}
	bind(name);
	set_blend(s.blend);
	set_white(name ? s.white : 0.0f);
	if (s.clip) {
		if (!now_clip) {
			glEnable(GL_SCISSOR_TEST);
		}
		glScissor(s.clip_x, PICTURE_H - (s.clip_y + s.clip_h), s.clip_w, s.clip_h);
	} else if (now_clip) {
		glDisable(GL_SCISSOR_TEST);
	}
	now_clip = s.clip;
	glDrawArrays(GL_TRIANGLES, 0, pending_count);
	pending_count = 0;
}

bool same_state(const State &a, const State &b) {
	return a.texture == b.texture && a.piece == b.piece && a.blend == b.blend && a.white == b.white && a.clip == b.clip &&
			(!a.clip || (a.clip_x == b.clip_x && a.clip_y == b.clip_y && a.clip_w == b.clip_w && a.clip_h == b.clip_h));
}

// Nearest, and clamped at the edges. Set before the pixels arrive: Pinedra keeps a texture whose sides aren't powers of
// two pixel for pixel only when it's clamped, and resamples it otherwise.
void texture_parameters() {
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void delete_pieces(Texture &r_t) {
	for (GLuint name : r_t.pieces) {
		if (now_texture == name) {
			bind(0);
		}
	}
	if (!r_t.pieces.empty()) {
		glDeleteTextures(GLsizei(r_t.pieces.size()), r_t.pieces.data());
		r_t.pieces.clear();
	}
}

} // namespace

const char *error() {
	return error_text;
}

bool open(GetProc p_get_proc, int p_window_w, int p_window_h) {
#define GL1_LOAD(m_ret, m_name, m_args) \
	*(void **)&m_name = p_get_proc(#m_name); \
	if (!m_name) { \
		error_text = "OpenGL has no " #m_name; \
		return false; \
	}
	GL1_FUNCTIONS(GL1_LOAD)
	GL1_FRAMEBUFFER_FUNCTIONS(GL1_LOAD)
#undef GL1_LOAD

	now_texture = 0;
	now_blend = -1;
	now_white = -1.0f;
	now_clip = false;
	pending_count = 0;

	window_w = p_window_w;
	window_h = p_window_h;
	out_w = window_w;
	out_h = window_w * PICTURE_H / PICTURE_W;
	if (out_h > window_h) {
		out_h = window_h;
		out_w = window_h * PICTURE_W / PICTURE_H;
	}
	out_x = (window_w - out_w) / 2;
	out_y = (window_h - out_h) / 2;

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_DITHER);
	glDisable(GL_SCISSOR_TEST);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	// The flash: colour = vertex colour * c + texture * (1 - c), alpha = texture * vertex colour.
	glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_INTERPOLATE);
	glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_PRIMARY_COLOR);
	glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
	glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_TEXTURE);
	glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);
	glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE2_RGB, GL_CONSTANT);
	glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND2_RGB, GL_SRC_ALPHA);
	glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
	glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_TEXTURE);
	glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
	glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_ALPHA, GL_PRIMARY_COLOR);
	glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);

	glGenTextures(1, &picture);
	bind(picture);
	texture_parameters();
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, PICTURE_W, PICTURE_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	bind(0);
	glGenFramebuffersEXT(1, &framebuffer);
	glBindFramebufferEXT(GL_FRAMEBUFFER, framebuffer);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture, 0);
	if (glCheckFramebufferStatusEXT(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		error_text = "OpenGL can't draw into a 320x240 texture";
		return false;
	}

	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	glVertexPointer(2, GL_FLOAT, sizeof(Vertex), &pending[0].x);
	glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &pending[0].u);
	glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), &pending[0].r);

	in_picture = false;
	opened = true;
	clear(0, 0, 0);
	return true;
}

void close() {
	if (!opened) {
		return;
	}
	opened = false;
	pending_count = 0;
	for (auto &t : textures) {
		delete_pieces(t.second);
	}
	textures.clear();
	glBindFramebufferEXT(GL_FRAMEBUFFER, 0);
	glDeleteFramebuffersEXT(1, &framebuffer);
	glDeleteTextures(1, &picture);
}

bool texture_set(uint32_t p_id, const uint8_t *p_rgba, int p_w, int p_h) {
	if (!opened || p_id == 0 || p_w <= 0 || p_h <= 0) {
		return false;
	}
	if (pending_count > 0 && pending_state.texture == p_id) {
		flush(); // It still wants the old pixels.
	}
	if (p_w > MAX_TEXTURE) {
		texture_free(p_id);
		return false;
	}
	Texture &t = textures[p_id];
	const bool replace = !t.pieces.empty() && t.w == p_w && t.h == p_h;
	if (!replace) {
		delete_pieces(t);
		t.w = p_w;
		t.h = p_h;
		t.pieces.resize((p_h + MAX_TEXTURE - 1) / MAX_TEXTURE);
		glGenTextures(GLsizei(t.pieces.size()), t.pieces.data());
	}
	for (size_t i = 0; i < t.pieces.size(); i++) {
		const uint8_t *pixels = p_rgba + size_t(i) * MAX_TEXTURE * p_w * 4;
		const int h = piece_height(t, int(i));
		bind(t.pieces[i]);
		if (replace) {
			glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, p_w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		} else {
			texture_parameters();
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, p_w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		}
	}
	return true;
}

void texture_free(uint32_t p_id) {
	if (!opened) {
		return;
	}
	auto it = textures.find(p_id);
	if (it == textures.end()) {
		return;
	}
	if (pending_count > 0 && pending_state.texture == p_id) {
		flush();
	}
	delete_pieces(it->second);
	textures.erase(it);
}

bool texture_pieces(uint32_t p_id, int &r_height, int &r_pieces) {
	auto it = textures.find(p_id);
	if (it == textures.end()) {
		return false;
	}
	r_height = it->second.h;
	r_pieces = int(it->second.pieces.size());
	return true;
}

void clear(uint8_t p_r, uint8_t p_g, uint8_t p_b) {
	if (!opened) {
		return;
	}
	pending_count = 0; // All of it would be painted over.
	to_picture();
	if (now_clip) {
		glDisable(GL_SCISSOR_TEST);
		now_clip = false;
	}
	glClearColor(p_r / 255.0f, p_g / 255.0f, p_b / 255.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
}

void draw(const Vertex *p_vertices, int p_count, const State &p_state) {
	if (!opened || p_count <= 0 || p_count > MAX_PENDING) {
		return;
	}
	if (p_state.clip && (p_state.clip_w <= 0 || p_state.clip_h <= 0)) {
		return;
	}
	float v_offset = 0.0f, v_scale = 1.0f;
	if (p_state.texture != 0) {
		auto it = textures.find(p_state.texture);
		if (it == textures.end() || p_state.piece < 0 || p_state.piece >= int(it->second.pieces.size())) {
			return;
		}
		if (it->second.pieces.size() > 1) {
			v_scale = float(it->second.h) / float(piece_height(it->second, p_state.piece));
			v_offset = float(p_state.piece * MAX_TEXTURE) / float(it->second.h);
		}
	}
	if (pending_count > 0 && (pending_count + p_count > MAX_PENDING || !same_state(pending_state, p_state))) {
		flush();
	}
	if (pending_count == 0) {
		pending_state = p_state;
	}
	Vertex *to = pending + pending_count;
	memcpy(to, p_vertices, sizeof(Vertex) * p_count);
	if (v_scale != 1.0f) {
		for (int i = 0; i < p_count; i++) {
			to[i].v = (to[i].v - v_offset) * v_scale;
		}
	}
	pending_count += p_count;
}

void finish() {
	if (!opened) {
		return;
	}
	flush();
	if (now_clip) {
		glDisable(GL_SCISSOR_TEST);
		now_clip = false;
	}
	glBindFramebufferEXT(GL_FRAMEBUFFER, 0);
	in_picture = false;
	glViewport(0, 0, window_w, window_h);
	if (out_w != window_w || out_h != window_h) {
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
	}
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, window_w, window_h, 0, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	const float x0 = float(out_x), y0 = float(out_y), x1 = float(out_x + out_w), y1 = float(out_y + out_h);
	// OpenGL's first row is the bottom one: the picture's top is at v = 1.
	const Vertex quad[4] = {
		{ x0, y0, 0, 1, 255, 255, 255, 255 },
		{ x0, y1, 0, 0, 255, 255, 255, 255 },
		{ x1, y1, 1, 0, 255, 255, 255, 255 },
		{ x1, y0, 1, 1, 255, 255, 255, 255 },
	};
	const int order[6] = { 0, 1, 2, 0, 2, 3 };
	for (int i = 0; i < 6; i++) {
		pending[i] = quad[order[i]];
	}
	bind(picture);
	set_blend(BLEND_DISABLED);
	set_white(0.0f);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	bind(0); // The next frame draws into it.
}

} // namespace GL1Draw
