/* GL/gl.h for Neverball's OpenGL ES 1.1 build: the game includes <GL/gl.h> on Linux, and builds for OpenGL ES
 * when that header defines GL_VERSION_ES_CM_1_0 (share/glext.h), its desktop-only calls then left out. */
#ifndef PND_NEVERBALL_GL_H
#define PND_NEVERBALL_GL_H
#include <GLES/gl.h>
#include <GLES/glext.h>
#endif
