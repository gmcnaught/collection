// See canvas_gl1.h.

#include "canvas_gl1.h"

#ifdef GLES3_ENABLED

#include "gl1_draw.h"
#include "storage/material_storage.h"
#include "storage/texture_storage.h"

#include "core/string/print_string.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "core/templates/local_vector.h"

namespace CanvasGL1 {

bool active = false;

namespace {

Transform2D canvas_xform;
Color canvas_modulate(1, 1, 1, 1);
bool snap_vertices = false;
bool cleared_this_frame = false;

struct Polygon {
	Vector<int> indices;
	Vector<Point2> points;
	Vector<Color> colors;
	Vector<Point2> uvs;
};
HashMap<uint64_t, Polygon> polygons;
LocalVector<GL1Draw::Vertex> vertices; // a polygon's, kept between calls for its memory

HashSet<String> reported;

// floorf without the call into libm (ARMv7 has no instruction for it, and a rectangle needs eight). Values of 2^23 and
// more, infinities and NaN have no fraction and come back as they are.
inline float floor_fast(float x) {
	if (!(Math::abs(x) < 8388608.0f)) {
		return x;
	}
	const float t = float(int32_t(x));
	return t > x ? t - 1.0f : t;
}

inline uint8_t to_byte(float p_value) {
	return uint8_t(CLAMP(p_value, 0.0f, 1.0f) * 255.0f + 0.5f);
}

// canvas.glsl: the item's transform, then the snap to whole pixels, then the canvas transform.
inline Vector2 to_picture(const float w[6], const Vector2 &p_v) {
	Vector2 v(w[0] * p_v.x + w[2] * p_v.y + w[4], w[1] * p_v.x + w[3] * p_v.y + w[5]);
	if (snap_vertices) {
		v = Vector2(floor_fast(v.x + 0.5f), floor_fast(v.y + 0.5f));
	}
	return canvas_xform.xform(v);
}

struct Source {
	GL1Draw::State state;
	int height = 1;
	int pieces = 1;
	bool own_shader = false; // the flash material, whose shader leaves the item's own colour out
};

// The texture as RasterizerCanvasGLES3::_bind_canvas_texture finds it, the material and the blend mode.
// False: nothing to draw.
bool find_source(RID p_texture, RID p_material, int p_blend_mode, const Rect2 *p_clip, Source &r) {
	if (p_texture.is_valid()) {
		GLES3::TextureStorage *ts = GLES3::TextureStorage::get_singleton();
		GLES3::Texture *t = ts->get_texture(p_texture);
		if (!t) {
			GLES3::CanvasTexture *ct = ts->get_canvas_texture(p_texture);
			t = ct ? ts->get_texture(ct->diffuse) : nullptr;
		}
		if (t && t->render_target) {
			return false; // The SubViewport on the root canvas: its pixels are in the picture already.
		}
		if (!t || !GL1Draw::texture_pieces(t->tex_id, r.height, r.pieces)) {
			not_drawn("a texture wider than 2048 or without pixels");
			return false;
		}
		r.state.texture = t->tex_id;
	}

	// The game's one shader for sprites: COLOR = mix(texture, white, opacity), alpha the texture's.
	if (r.state.texture != 0 && p_material.is_valid()) {
		const Variant opacity = GLES3::MaterialStorage::get_singleton()->material_get_param(p_material, SNAME("opacity"));
		if (opacity.get_type() == Variant::FLOAT) {
			r.own_shader = true;
			r.state.white = CLAMP(float(opacity), 0.0f, 1.0f);
		}
	}

	switch (p_blend_mode) {
		case GLES3::CanvasShaderData::BLEND_MODE_ADD:
			r.state.blend = GL1Draw::BLEND_ADD;
			break;
		case GLES3::CanvasShaderData::BLEND_MODE_SUB:
			r.state.blend = GL1Draw::BLEND_SUB;
			break;
		case GLES3::CanvasShaderData::BLEND_MODE_MUL:
			r.state.blend = GL1Draw::BLEND_MUL;
			break;
		case GLES3::CanvasShaderData::BLEND_MODE_PMALPHA:
			r.state.blend = GL1Draw::BLEND_PMALPHA;
			break;
		case GLES3::CanvasShaderData::BLEND_MODE_DISABLED:
			r.state.blend = GL1Draw::BLEND_DISABLED;
			break;
		default: // MIX, and LCD text, which this display has no use for
			r.state.blend = GL1Draw::BLEND_MIX;
			break;
	}

	if (p_clip) {
		r.state.clip = true;
		r.state.clip_x = int(p_clip->position.x);
		r.state.clip_y = int(p_clip->position.y);
		r.state.clip_w = int(p_clip->size.x);
		r.state.clip_h = int(p_clip->size.y);
	}
	return true;
}

inline GL1Draw::Vertex make_vertex(const Vector2 &p_v, const Vector2 &p_uv, const Color &p_c) {
	return { float(p_v.x), float(p_v.y), float(p_uv.x), float(p_uv.y), to_byte(p_c.r), to_byte(p_c.g), to_byte(p_c.b), to_byte(p_c.a) };
}

} // namespace

bool open(void *(*p_get_proc)(const char *), const Size2i &p_window) {
	if (!GL1Draw::open(p_get_proc, p_window.x, p_window.y)) {
		ERR_PRINT(vformat("The picture can't be set up: %s.", GL1Draw::error()));
		return false;
	}
	active = true;
	return true;
}

void close() {
	active = false;
	GL1Draw::close();
	polygons.clear();
	reported.clear();
}

void texture_set(uint32_t p_gl_id, const Ref<Image> &p_image) {
	if (!active || p_image.is_null() || p_image->is_compressed()) {
		return;
	}
	Ref<Image> img = p_image;
	if (img->has_mipmaps() || img->get_format() != Image::FORMAT_RGBA8) {
		if (img->get_width() > GL1Draw::MAX_TEXTURE) {
			GL1Draw::texture_free(p_gl_id); // Not kept anyway: spare the conversion.
			return;
		}
		img = p_image->duplicate();
		img->clear_mipmaps();
		img->convert(Image::FORMAT_RGBA8);
	}
	const Vector<uint8_t> pixels = img->get_data();
	GL1Draw::texture_set(p_gl_id, pixels.ptr(), img->get_width(), img->get_height());
}

void texture_free(uint32_t p_gl_id) {
	if (active) {
		GL1Draw::texture_free(p_gl_id);
	}
}

void begin_canvas(const Transform2D &p_canvas_transform, const Color &p_modulate, bool p_snap_vertices) {
	canvas_xform = p_canvas_transform;
	canvas_modulate = p_modulate;
	snap_vertices = p_snap_vertices;
}

void target_clear(const Color &p_color) {
	if (!active || cleared_this_frame) {
		return;
	}
	cleared_this_frame = true;
	GL1Draw::clear(to_byte(p_color.r), to_byte(p_color.g), to_byte(p_color.b));
}

void rect(const float p_world[6], const float p_src_rect[4], const float p_dst_rect[4], bool p_transpose,
		const float p_modulation[4], RID p_texture, int p_blend_mode, RID p_material, const Rect2 *p_clip) {
	Source src;
	if (!find_source(p_texture, p_material, p_blend_mode, p_clip, src)) {
		return;
	}
	const Color c = src.own_shader ? canvas_modulate : Color(p_modulation[0], p_modulation[1], p_modulation[2], p_modulation[3]) * canvas_modulate;

	// canvas.glsl, with b one of the corners (0,0) (0,1) (1,1) (1,0):
	//   uv     = src.xy + |src.zw| * (transpose ? b.yx : b)
	//   vertex = dst.xy + |dst.zw| * (src.zw < 0 ? 1 - b : b)
	const float dx = p_dst_rect[0], dy = p_dst_rect[1], dw = Math::abs(p_dst_rect[2]), dh = Math::abs(p_dst_rect[3]);
	const float sx = p_src_rect[0], sy = p_src_rect[1], sw = Math::abs(p_src_rect[2]), sh = Math::abs(p_src_rect[3]);
	const bool flip_x = p_src_rect[2] < 0, flip_y = p_src_rect[3] < 0;
	auto corner = [&](float bx, float by) {
		const Vector2 v(dx + dw * (flip_x ? 1.0f - bx : bx), dy + dh * (flip_y ? 1.0f - by : by));
		const Vector2 uv(sx + sw * (p_transpose ? by : bx), sy + sh * (p_transpose ? bx : by));
		return make_vertex(to_picture(p_world, v), uv, c);
	};
	const GL1Draw::Vertex q[4] = { corner(0, 0), corner(0, 1), corner(1, 1), corner(1, 0) };

	const float x0 = MIN(MIN(q[0].x, q[1].x), MIN(q[2].x, q[3].x)), x1 = MAX(MAX(q[0].x, q[1].x), MAX(q[2].x, q[3].x));
	const float y0 = MIN(MIN(q[0].y, q[1].y), MIN(q[2].y, q[3].y)), y1 = MAX(MAX(q[0].y, q[1].y), MAX(q[2].y, q[3].y));
	if (x1 <= 0 || y1 <= 0 || x0 >= GL1Draw::PICTURE_W || y0 >= GL1Draw::PICTURE_H) {
		return;
	}

	if (src.pieces == 1) {
		const GL1Draw::Vertex tris[6] = { q[0], q[1], q[2], q[0], q[2], q[3] };
		GL1Draw::draw(tris, 6, src.state);
		return;
	}
	// A texture kept in pieces (the title's logo, 320x3072): the part of the rectangle in each piece.
	for (int i = 0; i < src.pieces; i++) {
		const float top = float(i * GL1Draw::MAX_TEXTURE) / src.height;
		const float bottom = i == src.pieces - 1 ? 1.0f : float((i + 1) * GL1Draw::MAX_TEXTURE) / src.height;
		const float b0 = sh > 0 ? CLAMP((top - sy) / sh, 0.0f, 1.0f) : 0.0f;
		const float b1 = sh > 0 ? CLAMP((bottom - sy) / sh, 0.0f, 1.0f) : 1.0f;
		if (b1 <= b0) {
			continue;
		}
		const GL1Draw::Vertex a = p_transpose ? corner(b0, 0) : corner(0, b0), b = p_transpose ? corner(b0, 1) : corner(0, b1);
		const GL1Draw::Vertex d = p_transpose ? corner(b1, 1) : corner(1, b1), e = p_transpose ? corner(b1, 0) : corner(1, b0);
		const GL1Draw::Vertex tris[6] = { a, b, d, a, d, e };
		src.state.piece = i;
		GL1Draw::draw(tris, 6, src.state);
	}
}

void polygon_created(uint64_t p_id, const Vector<int> &p_indices, const Vector<Point2> &p_points, const Vector<Color> &p_colors, const Vector<Point2> &p_uvs) {
	if (active) {
		polygons[p_id] = { p_indices, p_points, p_colors, p_uvs };
	}
}

void polygon_freed(uint64_t p_id) {
	if (active) {
		polygons.erase(p_id);
	}
}

void polygon(const float p_world[6], uint64_t p_polygon_id, const float p_modulation[4], RID p_texture, int p_blend_mode, RID p_material, const Rect2 *p_clip) {
	const Polygon *p = polygons.getptr(p_polygon_id);
	Source src;
	if (!p || !find_source(p_texture, p_material, p_blend_mode, p_clip, src)) {
		return;
	}
	if (src.pieces > 1) {
		not_drawn("a polygon with a texture taller than 2048");
		return;
	}
	const Color modulate = src.own_shader ? canvas_modulate : Color(p_modulation[0], p_modulation[1], p_modulation[2], p_modulation[3]) * canvas_modulate;
	const int n = p->points.size();
	const bool colors = p->colors.size() == n;
	const Color single = p->colors.size() == 1 ? p->colors[0] : Color(1, 1, 1, 1);
	const bool uvs = p->uvs.size() == n;
	const int count = p->indices.is_empty() ? n - n % 3 : p->indices.size() - p->indices.size() % 3;
	vertices.resize(count);
	for (int i = 0; i < count; i++) {
		const int at = p->indices.is_empty() ? i : p->indices[i];
		ERR_FAIL_INDEX(at, n);
		vertices[i] = make_vertex(to_picture(p_world, p->points[at]), uvs ? p->uvs[at] : Vector2(), (colors ? p->colors[at] : single) * modulate);
	}
	const int part = 3000; // whole triangles, below what one draw holds
	for (int i = 0; i < count; i += part) {
		GL1Draw::draw(&vertices[i], MIN(part, count - i), src.state);
	}
}

void primitive(const float p_world[6], const Vector2 *p_points, const Vector2 *p_uvs, const Color *p_colors, uint32_t p_count,
		const Color &p_modulation, RID p_texture, int p_blend_mode, RID p_material, const Rect2 *p_clip) {
	if (p_count < 3) {
		not_drawn("a point or a line one pixel wide");
		return;
	}
	Source src;
	if (!find_source(p_texture, p_material, p_blend_mode, p_clip, src)) {
		return;
	}
	if (src.pieces > 1) {
		not_drawn("a primitive with a texture taller than 2048");
		return;
	}
	const Color modulate = src.own_shader ? canvas_modulate : p_modulation * canvas_modulate;
	GL1Draw::Vertex tris[6];
	static const int order[6] = { 0, 1, 2, 0, 2, 3 };
	const int count = p_count == 3 ? 3 : 6;
	for (int i = 0; i < count; i++) {
		const int at = order[i];
		tris[i] = make_vertex(to_picture(p_world, p_points[at]), p_uvs[at], p_colors[at] * modulate);
	}
	GL1Draw::draw(tris, count, src.state);
}

void not_drawn(const char *p_what) {
	if (active && !reported.has(p_what)) {
		reported.insert(p_what);
		print_line(vformat("Not drawn: %s.", p_what));
	}
}

void finish() {
	GL1Draw::finish();
	cleared_this_frame = false;
}

} // namespace CanvasGL1

#endif // GLES3_ENABLED
