// Godot's 2D renderer on OpenGL 1.x. Godot's Compatibility renderer wants OpenGL ES 3 and its shaders; Pinedra GPU has
// OpenGL 1.4 without shaders. The GLES 3 canvas renderer still does its work on the CPU (culling, sorting, transforms)
// with OpenGL calls that do nothing (null_gl.h), and hands each canvas command here, where it becomes triangles for
// gl1_draw.h, by the arithmetic of drivers/gles3/shaders/canvas.glsl.
//
// It draws what Cash Cow DX uses: rectangles, polygons and primitives, all blend modes, clipping, and the game's one
// shader of its own (the hit flash). Nine-patches, meshes, lights and other shaders are not drawn; the log says so once.

#ifndef CANVAS_GL1_H
#define CANVAS_GL1_H

#ifdef GLES3_ENABLED

#include "core/io/image.h"
#include "core/math/color.h"
#include "core/math/rect2.h"
#include "core/math/transform_2d.h"
#include "core/templates/rid.h"

namespace CanvasGL1 {

// True between open() and close(). Every other call does nothing outside of it.
extern bool active;

// With the window's OpenGL context current; every later call comes from the same thread.
bool open(void *(*p_get_proc)(const char *), const Size2i &p_window);
void close();

// Texture pixels as they go to OpenGL (the first mip level).
void texture_set(uint32_t p_gl_id, const Ref<Image> &p_image);
void texture_free(uint32_t p_gl_id);

// Per canvas_render_items() call.
void begin_canvas(const Transform2D &p_canvas_transform, const Color &p_modulate, bool p_snap_vertices);
// Only a frame's first clear counts: the game's SubViewport is drawn first and the root over it, into the same picture.
void target_clear(const Color &p_color);

void rect(const float p_world[6], const float p_src_rect[4], const float p_dst_rect[4], bool p_transpose,
		const float p_modulation[4], RID p_texture, int p_blend_mode, RID p_material, const Rect2 *p_clip);
// GLES 3 keeps polygons only in its buffers, so there's a copy here.
void polygon_created(uint64_t p_id, const Vector<int> &p_indices, const Vector<Point2> &p_points, const Vector<Color> &p_colors, const Vector<Point2> &p_uvs);
void polygon_freed(uint64_t p_id);
void polygon(const float p_world[6], uint64_t p_polygon_id, const float p_modulation[4], RID p_texture, int p_blend_mode, RID p_material, const Rect2 *p_clip);
// One to four points: a point, a line, a triangle or a quad.
void primitive(const float p_world[6], const Vector2 *p_points, const Vector2 *p_uvs, const Color *p_colors, uint32_t p_count,
		const Color &p_modulation, RID p_texture, int p_blend_mode, RID p_material, const Rect2 *p_clip);
void not_drawn(const char *p_what);

// The finished picture to the window; the caller swaps.
void finish();

} // namespace CanvasGL1

#endif // GLES3_ENABLED

#endif // CANVAS_GL1_H
