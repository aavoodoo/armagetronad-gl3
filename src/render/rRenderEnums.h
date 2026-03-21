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

#ifndef ArmageTron_RENDER_ENUMS_H
#define ArmageTron_RENDER_ENUMS_H

// Capability enums for Enable/Disable state
enum class rCapability : int
{
    AlphaTest,
    Blend,
    CullFace,
    DepthTest,
    Lighting,
    Light0,
    Light1,
    Texture2D,
    LineSmooth,
    ClipPlane0,
    ClipPlane1,
    ClipPlane2,
    ClipPlane3,
    ClipPlane4,
    ClipPlane5,
    PolygonOffsetFill,
    PolygonOffsetLine,
    PolygonOffsetPoint
};

// Blend factor enums
enum class rBlendFactor : int
{
    Zero,
    One,
    SrcAlpha,
    OneMinusSrcAlpha,
    DstColor,
    SrcColor,
    OneMinusSrcColor,
    OneMinusDstColor,
    DstAlpha,
    OneMinusDstAlpha
};

// Depth/Alpha comparison functions
enum class rCompareFunc : int
{
    Less,
    LEqual,
    Greater,
    GEqual,
    Equal,
    NotEqual,
    Always,
    Never
};

// Face winding
enum class rFrontFace : int
{
    CW,
    CCW
};

// Material face
enum class rMaterialFace : int
{
    Front,
    Back,
    FrontAndBack
};

// Material property
enum class rMaterialProperty : int
{
    Ambient,
    Diffuse,
    Specular,
    Emission,
    Shininess,
    AmbientAndDiffuse
};

// Texture filter modes
enum class rTexFilter : int
{
    Nearest,
    Linear,
    NearestMipmapNearest,
    LinearMipmapNearest,
    NearestMipmapLinear,
    LinearMipmapLinear
};

// Pixel formats for rSurface
enum class rPixelFormat : int
{
    R8,
    RGB8,
    RGBA8,
    BGR8,
    BGRA8,
    L8,
    LA8
};

// Texture wrap modes
enum class rTexWrap : int
{
    Repeat,
    ClampToEdge,
    MirroredRepeat
};

// Polygon modes
enum class rPolygonMode : int
{
    Point,
    Line,
    Fill
};

// Shade models
enum class rShadeModel : int
{
    Flat,
    Smooth
};

// Light parameters
enum class rLightParam : int
{
    Ambient,
    Diffuse,
    Specular,
    Position,
    SpotDirection,
    SpotExponent,
    SpotCutoff,
    ConstantAttenuation,
    LinearAttenuation,
    QuadraticAttenuation
};

// Hint targets
enum class rHintTarget : int {
    LineSmoothHint,
    PolygonSmoothHint,
    FogHint,
    GenerateMipmapHint
};

// Hint modes
enum class rHintMode : int {
    Fastest,
    Nicest,
    DontCare
};

// Conversion functions (implementation in rRenderEnums.cpp, only for non-DEDICATED)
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

#endif // ArmageTron_RENDER_ENUMS_H
