#ifndef ArmageTron_RENDER_ENUMS_GL_H
#define ArmageTron_RENDER_ENUMS_GL_H

// GL conversion functions for type-safe enums.
// Only needed by GL3 renderer internals and rRender.h enum-overloaded wrappers.

#include "rRenderEnums.h"

#ifndef DEDICATED
#include "rGL.h"

GLenum ToGL(rCapability cap);
GLenum ToGL(rBlendFactor factor);
GLenum ToGL(rCompareFunc func);
GLenum ToGL(rFrontFace face);
GLenum ToGL(rMaterialFace face);
GLenum ToGL(rMaterialProperty prop);
GLenum ToGL(rTexFilter filter);
GLenum ToGL(rPixelFormat format);
GLenum ToGL(rTexWrap wrap);
GLenum ToGL(rPolygonMode mode);
GLenum ToGL(rShadeModel model);
GLenum ToGL(rLightParam param);
GLenum ToGL(rHintTarget target);
GLenum ToGL(rHintMode mode);

// Reverse conversions (from GL to enum)
rCapability FromGLCapability(GLenum cap);
rBlendFactor FromGLBlendFactor(GLenum factor);
rCompareFunc FromGLCompareFunc(GLenum func);
rTexFilter FromGLTexFilter(GLenum filter);
rPixelFormat FromGLPixelFormat(GLenum format);
#endif

#endif // ArmageTron_RENDER_ENUMS_GL_H
