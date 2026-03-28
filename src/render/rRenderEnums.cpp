/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2000  Manuel Moos (manuel@moosnet.de)

**************************************************************************

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

***************************************************************************

*/

#include "gl3/rRenderEnumsGL.h"

#ifndef DEDICATED

GLenum ToGL(rCapability cap)
{
    switch (cap)
    {
    case rCapability::AlphaTest:
        return GL_ALPHA_TEST;
    case rCapability::Blend:
        return GL_BLEND;
    case rCapability::CullFace:
        return GL_CULL_FACE;
    case rCapability::DepthTest:
        return GL_DEPTH_TEST;
    case rCapability::Lighting:
        return GL_LIGHTING;
    case rCapability::Light0:
        return GL_LIGHT0;
    case rCapability::Light1:
        return GL_LIGHT1;
    case rCapability::Texture2D:
        return GL_TEXTURE_2D;
    case rCapability::LineSmooth:
        return GL_LINE_SMOOTH;
    case rCapability::ClipPlane0:
        return GL_CLIP_PLANE0;
    case rCapability::ClipPlane1:
        return GL_CLIP_PLANE1;
    case rCapability::ClipPlane2:
        return GL_CLIP_PLANE2;
    case rCapability::ClipPlane3:
        return GL_CLIP_PLANE3;
    case rCapability::ClipPlane4:
        return GL_CLIP_PLANE4;
    case rCapability::ClipPlane5:
        return GL_CLIP_PLANE5;
    case rCapability::PolygonOffsetFill:
        return GL_POLYGON_OFFSET_FILL;
    case rCapability::PolygonOffsetLine:
        return GL_POLYGON_OFFSET_LINE;
    case rCapability::PolygonOffsetPoint:
        return GL_POLYGON_OFFSET_POINT;
    default:
        return GL_NONE;
    }
}

GLenum ToGL(rBlendFactor factor)
{
    switch (factor)
    {
    case rBlendFactor::Zero:
        return GL_ZERO;
    case rBlendFactor::One:
        return GL_ONE;
    case rBlendFactor::SrcAlpha:
        return GL_SRC_ALPHA;
    case rBlendFactor::OneMinusSrcAlpha:
        return GL_ONE_MINUS_SRC_ALPHA;
    case rBlendFactor::DstColor:
        return GL_DST_COLOR;
    case rBlendFactor::SrcColor:
        return GL_SRC_COLOR;
    case rBlendFactor::OneMinusSrcColor:
        return GL_ONE_MINUS_SRC_COLOR;
    case rBlendFactor::OneMinusDstColor:
        return GL_ONE_MINUS_DST_COLOR;
    case rBlendFactor::DstAlpha:
        return GL_DST_ALPHA;
    case rBlendFactor::OneMinusDstAlpha:
        return GL_ONE_MINUS_DST_ALPHA;
    default:
        return GL_ONE;
    }
}

GLenum ToGL(rCompareFunc func)
{
    switch (func)
    {
    case rCompareFunc::Less:
        return GL_LESS;
    case rCompareFunc::LEqual:
        return GL_LEQUAL;
    case rCompareFunc::Greater:
        return GL_GREATER;
    case rCompareFunc::GEqual:
        return GL_GEQUAL;
    case rCompareFunc::Equal:
        return GL_EQUAL;
    case rCompareFunc::NotEqual:
        return GL_NOTEQUAL;
    case rCompareFunc::Always:
        return GL_ALWAYS;
    case rCompareFunc::Never:
        return GL_NEVER;
    default:
        return GL_LESS;
    }
}

GLenum ToGL(rFrontFace face)
{
    switch (face)
    {
    case rFrontFace::CW:
        return GL_CW;
    case rFrontFace::CCW:
        return GL_CCW;
    default:
        return GL_CCW;
    }
}

GLenum ToGL(rMaterialFace face)
{
    switch (face)
    {
    case rMaterialFace::Front:
        return GL_FRONT;
    case rMaterialFace::Back:
        return GL_BACK;
    case rMaterialFace::FrontAndBack:
        return GL_FRONT_AND_BACK;
    default:
        return GL_FRONT_AND_BACK;
    }
}

GLenum ToGL(rMaterialProperty prop)
{
    switch (prop)
    {
    case rMaterialProperty::Ambient:
        return GL_AMBIENT;
    case rMaterialProperty::Diffuse:
        return GL_DIFFUSE;
    case rMaterialProperty::Specular:
        return GL_SPECULAR;
    case rMaterialProperty::Emission:
        return GL_EMISSION;
    case rMaterialProperty::Shininess:
        return GL_SHININESS;
    case rMaterialProperty::AmbientAndDiffuse:
        return GL_AMBIENT_AND_DIFFUSE;
    default:
        return GL_DIFFUSE;
    }
}

GLenum ToGL(rTexFilter filter)
{
    switch (filter)
    {
    case rTexFilter::Nearest:
        return GL_NEAREST;
    case rTexFilter::Linear:
        return GL_LINEAR;
    case rTexFilter::NearestMipmapNearest:
        return GL_NEAREST_MIPMAP_NEAREST;
    case rTexFilter::LinearMipmapNearest:
        return GL_LINEAR_MIPMAP_NEAREST;
    case rTexFilter::NearestMipmapLinear:
        return GL_NEAREST_MIPMAP_LINEAR;
    case rTexFilter::LinearMipmapLinear:
        return GL_LINEAR_MIPMAP_LINEAR;
    default:
        return GL_LINEAR;
    }
}

GLenum ToGL(rPixelFormat format)
{
    switch (format)
    {
    case rPixelFormat::R8:
        return GL_RED;
    case rPixelFormat::RGB8:
        return GL_RGB;
    case rPixelFormat::RGBA8:
        return GL_RGBA;
    case rPixelFormat::BGR8:
        return GL_BGR;
    case rPixelFormat::BGRA8:
        return GL_BGRA;
    case rPixelFormat::L8:
        return GL_LUMINANCE;
    case rPixelFormat::LA8:
        return GL_LUMINANCE_ALPHA;
    default:
        return GL_RGBA;
    }
}

GLenum ToGL(rTexWrap wrap)
{
    switch (wrap)
    {
    case rTexWrap::Repeat:
        return GL_REPEAT;
    case rTexWrap::ClampToEdge:
        return GL_CLAMP_TO_EDGE;
    case rTexWrap::MirroredRepeat:
        return GL_MIRRORED_REPEAT;
    default:
        return GL_REPEAT;
    }
}

GLenum ToGL(rPolygonMode mode)
{
    switch (mode)
    {
    case rPolygonMode::Point:
        return GL_POINT;
    case rPolygonMode::Line:
        return GL_LINE;
    case rPolygonMode::Fill:
        return GL_FILL;
    default:
        return GL_FILL;
    }
}

GLenum ToGL(rShadeModel model)
{
    switch (model)
    {
    case rShadeModel::Flat:
        return GL_FLAT;
    case rShadeModel::Smooth:
        return GL_SMOOTH;
    default:
        return GL_SMOOTH;
    }
}

GLenum ToGL(rLightParam param)
{
    switch (param)
    {
    case rLightParam::Ambient:
        return GL_AMBIENT;
    case rLightParam::Diffuse:
        return GL_DIFFUSE;
    case rLightParam::Specular:
        return GL_SPECULAR;
    case rLightParam::Position:
        return GL_POSITION;
    case rLightParam::SpotDirection:
        return GL_SPOT_DIRECTION;
    case rLightParam::SpotExponent:
        return GL_SPOT_EXPONENT;
    case rLightParam::SpotCutoff:
        return GL_SPOT_CUTOFF;
    case rLightParam::ConstantAttenuation:
        return GL_CONSTANT_ATTENUATION;
    case rLightParam::LinearAttenuation:
        return GL_LINEAR_ATTENUATION;
    case rLightParam::QuadraticAttenuation:
        return GL_QUADRATIC_ATTENUATION;
    default:
        return GL_DIFFUSE;
    }
}

GLenum ToGL(rHintTarget target)
{
    switch (target)
    {
    case rHintTarget::LineSmoothHint:
        return GL_LINE_SMOOTH_HINT;
    case rHintTarget::PolygonSmoothHint:
        return GL_POLYGON_SMOOTH_HINT;
    case rHintTarget::FogHint:
        return GL_FOG_HINT;
    case rHintTarget::GenerateMipmapHint:
        return GL_GENERATE_MIPMAP_HINT;
    default:
        return GL_LINE_SMOOTH_HINT;
    }
}

GLenum ToGL(rHintMode mode)
{
    switch (mode)
    {
    case rHintMode::Fastest:
        return GL_FASTEST;
    case rHintMode::Nicest:
        return GL_NICEST;
    case rHintMode::DontCare:
        return GL_DONT_CARE;
    default:
        return GL_FASTEST;
    }
}

// Reverse conversions
rCapability FromGLCapability(GLenum cap)
{
    switch (cap)
    {
    case GL_ALPHA_TEST:
        return rCapability::AlphaTest;
    case GL_BLEND:
        return rCapability::Blend;
    case GL_CULL_FACE:
        return rCapability::CullFace;
    case GL_DEPTH_TEST:
        return rCapability::DepthTest;
    case GL_LIGHTING:
        return rCapability::Lighting;
    case GL_LIGHT0:
        return rCapability::Light0;
    case GL_LIGHT1:
        return rCapability::Light1;
    case GL_TEXTURE_2D:
        return rCapability::Texture2D;
    case GL_LINE_SMOOTH:
        return rCapability::LineSmooth;
    case GL_CLIP_PLANE0:
        return rCapability::ClipPlane0;
    case GL_CLIP_PLANE1:
        return rCapability::ClipPlane1;
    case GL_CLIP_PLANE2:
        return rCapability::ClipPlane2;
    case GL_CLIP_PLANE3:
        return rCapability::ClipPlane3;
    case GL_CLIP_PLANE4:
        return rCapability::ClipPlane4;
    case GL_CLIP_PLANE5:
        return rCapability::ClipPlane5;
    default:
        return rCapability::DepthTest;
    }
}

rBlendFactor FromGLBlendFactor(GLenum factor)
{
    switch (factor)
    {
    case GL_ZERO:
        return rBlendFactor::Zero;
    case GL_ONE:
        return rBlendFactor::One;
    case GL_SRC_ALPHA:
        return rBlendFactor::SrcAlpha;
    case GL_ONE_MINUS_SRC_ALPHA:
        return rBlendFactor::OneMinusSrcAlpha;
    case GL_DST_COLOR:
        return rBlendFactor::DstColor;
    case GL_SRC_COLOR:
        return rBlendFactor::SrcColor;
    case GL_ONE_MINUS_SRC_COLOR:
        return rBlendFactor::OneMinusSrcColor;
    case GL_ONE_MINUS_DST_COLOR:
        return rBlendFactor::OneMinusDstColor;
    case GL_DST_ALPHA:
        return rBlendFactor::DstAlpha;
    case GL_ONE_MINUS_DST_ALPHA:
        return rBlendFactor::OneMinusDstAlpha;
    default:
        return rBlendFactor::One;
    }
}

rCompareFunc FromGLCompareFunc(GLenum func)
{
    switch (func)
    {
    case GL_LESS:
        return rCompareFunc::Less;
    case GL_LEQUAL:
        return rCompareFunc::LEqual;
    case GL_GREATER:
        return rCompareFunc::Greater;
    case GL_GEQUAL:
        return rCompareFunc::GEqual;
    case GL_EQUAL:
        return rCompareFunc::Equal;
    case GL_NOTEQUAL:
        return rCompareFunc::NotEqual;
    case GL_ALWAYS:
        return rCompareFunc::Always;
    case GL_NEVER:
        return rCompareFunc::Never;
    default:
        return rCompareFunc::Less;
    }
}

rTexFilter FromGLTexFilter(GLenum filter)
{
    switch (filter)
    {
    case GL_NEAREST:
        return rTexFilter::Nearest;
    case GL_LINEAR:
        return rTexFilter::Linear;
    case GL_NEAREST_MIPMAP_NEAREST:
        return rTexFilter::NearestMipmapNearest;
    case GL_LINEAR_MIPMAP_NEAREST:
        return rTexFilter::LinearMipmapNearest;
    case GL_NEAREST_MIPMAP_LINEAR:
        return rTexFilter::NearestMipmapLinear;
    case GL_LINEAR_MIPMAP_LINEAR:
        return rTexFilter::LinearMipmapLinear;
    default:
        return rTexFilter::Linear;
    }
}

rPixelFormat FromGLPixelFormat(GLenum format)
{
    switch (format)
    {
    case GL_RED:
        return rPixelFormat::R8;
    case GL_RGB:
        return rPixelFormat::RGB8;
    case GL_RGBA:
        return rPixelFormat::RGBA8;
    case GL_BGR:
        return rPixelFormat::BGR8;
    case GL_BGRA:
        return rPixelFormat::BGRA8;
    case GL_LUMINANCE:
        return rPixelFormat::L8;
    case GL_LUMINANCE_ALPHA:
        return rPixelFormat::LA8;
    default:
        return rPixelFormat::RGBA8;
    }
}

#endif // DEDICATED

