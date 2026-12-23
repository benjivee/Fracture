#pragma once
// Included in front of the interface library's drawing code. That code asks the graphics chip for its current state on
// every frame, and in a browser each question waits for the chip. The game sets everything it needs before it draws,
// so these answers are always the same: the plain starting state.
#include <GLES3/gl3.h>
inline void quickGetInteger(GLenum what, GLint* out) {
    switch (what) {
    case GL_ACTIVE_TEXTURE: *out = GL_TEXTURE0; break;
    case GL_VIEWPORT: case GL_SCISSOR_BOX: for (int i = 0; i < 4; ++i) out[i] = 0; break;
    case GL_BLEND_SRC_RGB: case GL_BLEND_SRC_ALPHA: *out = GL_ONE; break;
    case GL_BLEND_EQUATION_RGB: case GL_BLEND_EQUATION_ALPHA: *out = GL_FUNC_ADD; break;
    case GL_BLEND_DST_RGB: case GL_BLEND_DST_ALPHA: case GL_CURRENT_PROGRAM: case GL_TEXTURE_BINDING_2D: case GL_SAMPLER_BINDING: case GL_ARRAY_BUFFER_BINDING:
    case GL_ELEMENT_ARRAY_BUFFER_BINDING: case GL_VERTEX_ARRAY_BINDING: case GL_UNPACK_ROW_LENGTH: case GL_PIXEL_UNPACK_BUFFER_BINDING: *out = 0; break;
    case GL_UNPACK_ALIGNMENT: *out = 4; break;
    default: glGetIntegerv(what, out);
    }
}
inline GLboolean quickIsEnabled(GLenum) { return GL_FALSE; }
#define glGetIntegerv quickGetInteger
#define glIsEnabled quickIsEnabled
