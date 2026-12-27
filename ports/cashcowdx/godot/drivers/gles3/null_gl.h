// An OpenGL ES 3 that does nothing: object names are counters, shaders always compile, mapped buffers are scratch memory.
// It lets Godot's GLES 3 renderer run where there's no such OpenGL; canvas_gl1.h does the drawing.

#ifndef NULL_GL_H
#define NULL_GL_H

namespace NullGL {

// A glad load function: the null implementation of a GL entry point.
void *get_proc(const char *p_name);

} // namespace NullGL

#endif // NULL_GL_H
