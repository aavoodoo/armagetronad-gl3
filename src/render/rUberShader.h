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

#ifndef RUBERSHADER_H
#define RUBERSHADER_H

//! @file rUberShader.h
//! Unified shader sources for the modern GL3 renderer.
//!
//! Single uber-shader with feature flags controlled by uniforms.
//! Benefits:
//! - Zero shader program switches during frame
//! - Uniform caching eliminates redundant updates
//! - Branch coherency within draw calls
//!
//! The uber-shader handles all rendering modes:
//! - Colored (vertex color only)
//! - Textured (texture * vertex color)
//! - Lit (Blinn-Phong with optional texture)
//!
//! Features:
//! - Clip planes (8 planes for UI widget clipping)
//! - Color material mode (vertex color replaces material)
//! - Alpha testing with configurable function

namespace rUberShader
{

//=============================================================================
// VERTEX SHADER
//=============================================================================

const char* const vertexSource = R"GLSL(
#version 330 core

// Feature flags (set per-batch)
uniform bool uUseLighting;
uniform bool uUseTexture;

// Animation uniforms (Shadertoy-style)
uniform float uTime;
uniform vec2 uResolution;

// Render context - identifies what's being rendered
// 0=Unknown, 1=TitleScreen, 2=Menu, 3=Game3D (generic),
// 4=Sky, 5=Floor, 6=RimWalls, 7=PlayerWalls, 8=Cycles, 9=Zones, 10=Effects, 11=HUD
uniform int uRenderContext;

// Matrices
uniform mat4 uMVP;
uniform mat4 uModelView;        // For eye-space transforms (clip planes, lighting)
uniform mat3 uNormalMatrix;     // Only used when uUseLighting
uniform mat4 uTexMatrix;        // Only used when uUseTexture

// Attributes - interpretation depends on vertex format
// rVertex20:    location 0 = position, 1 = color,  2 = texcoord
// rVertexLit32: location 0 = position, 1 = color,  2 = texcoord, 3 = normal
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aColor;
layout(location = 2) in vec2 aTexCoord;
layout(location = 3) in vec3 aNormal;

// Varyings
out vec4 vColor;
out vec2 vTexCoord;
out vec3 vNormal;
out vec3 vEyePosition;  // Eye-space position for clip planes and lighting

void main()
{
    gl_Position = uMVP * vec4(aPosition, 1.0);

    // Always compute eye-space position for clip plane testing
    vec4 eyePos = uModelView * vec4(aPosition, 1.0);
    vEyePosition = eyePos.xyz;

    // Pass vertex color
    vColor = aColor;

    // Normal transform for lighting
    if (uUseLighting)
    {
        vNormal = uNormalMatrix * aNormal;
    }
    else
    {
        vNormal = vec3(0.0, 0.0, 1.0);
    }

    // Texture coordinate transform
    if (uUseTexture)
    {
        vec4 tc = uTexMatrix * vec4(aTexCoord, 0.0, 1.0);
        vTexCoord = tc.xy / tc.w;
    }
    else
    {
        vTexCoord = vec2(0.0);
    }
}
)GLSL";

//=============================================================================
// FRAGMENT SHADER
//=============================================================================

const char* const fragmentSource = R"GLSL(
#version 330 core

// Feature flags
uniform bool uUseLighting;
uniform bool uUseTexture;
uniform bool uUseVertexColor;
uniform bool uColorMaterial;    // When true, vertex color replaces material (GL_COLOR_MATERIAL)
uniform bool uAlphaTest;
uniform float uAlphaRef;
uniform int uAlphaFunc;

// Animation uniforms (Shadertoy-style)
uniform float uTime;
uniform vec2 uResolution;

// Render context - identifies what's being rendered
// 0=Unknown, 1=TitleScreen, 2=Menu, 3=Game3D (generic),
// 4=Sky, 5=Floor, 6=RimWalls, 7=PlayerWalls, 8=Cycles, 9=Zones, 10=Effects, 11=HUD
uniform int uRenderContext;

// Clip plane uniforms (up to 8 planes for circular map widget)
// Clip planes are in eye space (after modelview transform)
uniform vec4 uClipPlane0;
uniform vec4 uClipPlane1;
uniform vec4 uClipPlane2;
uniform vec4 uClipPlane3;
uniform vec4 uClipPlane4;
uniform vec4 uClipPlane5;
uniform vec4 uClipPlane6;
uniform vec4 uClipPlane7;
uniform bool uClipPlane0Enabled;
uniform bool uClipPlane1Enabled;
uniform bool uClipPlane2Enabled;
uniform bool uClipPlane3Enabled;
uniform bool uClipPlane4Enabled;
uniform bool uClipPlane5Enabled;
uniform bool uClipPlane6Enabled;
uniform bool uClipPlane7Enabled;

// Lighting uniforms (only used when uUseLighting)
struct Light
{
    vec4 position;
    vec4 diffuse;
    vec4 specular;
    bool enabled;
};

struct Material
{
    vec4 diffuse;
    vec4 specular;
    float shininess;
};

uniform Light uLights[2];
uniform Material uMaterial;
uniform vec4 uAmbient;

// Texture
uniform sampler2D uTexture;

// Varyings
in vec4 vColor;
in vec2 vTexCoord;
in vec3 vNormal;
in vec3 vEyePosition;  // Eye-space position for clip planes and lighting

out vec4 fragColor;

// Alpha function constants (match GL enums)
const int ALPHA_NEVER = 512;
const int ALPHA_LESS = 513;
const int ALPHA_EQUAL = 514;
const int ALPHA_LEQUAL = 515;
const int ALPHA_GREATER = 516;
const int ALPHA_NOTEQUAL = 517;
const int ALPHA_GEQUAL = 518;
const int ALPHA_ALWAYS = 519;

bool alphaTest(float alpha, float ref, int func)
{
    if (func == ALPHA_NEVER) return false;
    if (func == ALPHA_LESS) return alpha < ref;
    if (func == ALPHA_EQUAL) return alpha == ref;
    if (func == ALPHA_LEQUAL) return alpha <= ref;
    if (func == ALPHA_GREATER) return alpha > ref;
    if (func == ALPHA_NOTEQUAL) return alpha != ref;
    if (func == ALPHA_GEQUAL) return alpha >= ref;
    return true; // ALPHA_ALWAYS
}

// Test clip planes and discard if any enabled plane clips the fragment
void testClipPlanes(vec3 eyePosition)
{
    if (uClipPlane0Enabled && dot(eyePosition, uClipPlane0.xyz) + uClipPlane0.w < 0.0) discard;
    if (uClipPlane1Enabled && dot(eyePosition, uClipPlane1.xyz) + uClipPlane1.w < 0.0) discard;
    if (uClipPlane2Enabled && dot(eyePosition, uClipPlane2.xyz) + uClipPlane2.w < 0.0) discard;
    if (uClipPlane3Enabled && dot(eyePosition, uClipPlane3.xyz) + uClipPlane3.w < 0.0) discard;
    if (uClipPlane4Enabled && dot(eyePosition, uClipPlane4.xyz) + uClipPlane4.w < 0.0) discard;
    if (uClipPlane5Enabled && dot(eyePosition, uClipPlane5.xyz) + uClipPlane5.w < 0.0) discard;
    if (uClipPlane6Enabled && dot(eyePosition, uClipPlane6.xyz) + uClipPlane6.w < 0.0) discard;
    if (uClipPlane7Enabled && dot(eyePosition, uClipPlane7.xyz) + uClipPlane7.w < 0.0) discard;
}

void main()
{
    // Clip plane test in eye space
    testClipPlanes(vEyePosition);

    vec4 color = vec4(1.0);

    // Start with vertex color if enabled (or always for non-lit paths)
    if (uUseVertexColor || !uUseLighting)
    {
        color = vColor;
    }

    // Apply texture if enabled
    if (uUseTexture)
    {
        vec4 texColor = texture(uTexture, vTexCoord);
        color *= texColor;
    }

    // Apply lighting if enabled
    if (uUseLighting)
    {
        vec3 N = normalize(vNormal);
        vec3 V = normalize(-vEyePosition);

        vec4 ambient = uAmbient;
        vec4 diffuseSum = vec4(0.0);
        vec4 specularSum = vec4(0.0);

        for (int i = 0; i < 2; i++)
        {
            if (!uLights[i].enabled) continue;

            vec3 L;
            if (uLights[i].position.w == 0.0)
            {
                // Directional light
                L = normalize(uLights[i].position.xyz);
            }
            else
            {
                // Point light
                L = normalize(uLights[i].position.xyz - vEyePosition);
            }

            vec3 H = normalize(L + V);

            float diff = max(dot(N, L), 0.0);
            float spec = 0.0;
            if (diff > 0.0)
            {
                spec = pow(max(dot(N, H), 0.0), uMaterial.shininess);
            }

            diffuseSum += uLights[i].diffuse * diff;
            specularSum += uLights[i].specular * spec;
        }

        // When uColorMaterial is enabled, vertex color REPLACES both ambient and diffuse material
        // This emulates legacy GL_COLOR_MATERIAL behavior (default GL_AMBIENT_AND_DIFFUSE tracking)
        vec4 effectiveMaterial = uColorMaterial ? vColor : uMaterial.diffuse;

        // Lighting equation: material * (ambient + diffuse) + specular
        // effectiveMaterial multiplies both ambient and diffuse terms (GL_AMBIENT_AND_DIFFUSE behavior)
        vec4 texColor = uUseTexture ? texture(uTexture, vTexCoord) : vec4(1.0);
        color = texColor * effectiveMaterial * (ambient + diffuseSum) +
                uMaterial.specular * specularSum;
        color.a = texColor.a * effectiveMaterial.a;
    }

    // Alpha test
    if (uAlphaTest && !alphaTest(color.a, uAlphaRef, uAlphaFunc))
    {
        discard;
    }

    fragColor = color;
}
)GLSL";

//=============================================================================
// INSTANCED VERTEX SHADER (for batched cycles)
//=============================================================================

const char* const instancedVertexSource = R"GLSL(
#version 330 core

// Feature flags
uniform bool uUseLighting;
uniform bool uUseTexture;

// View/Projection matrices (model comes from instance)
uniform mat4 uView;
uniform mat4 uProjection;
uniform mat4 uTexMatrix;

// Per-vertex attributes
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoord;

// Per-instance attributes (model matrix as 4 vec4s + color)
layout(location = 4) in vec4 aModelCol0;
layout(location = 5) in vec4 aModelCol1;
layout(location = 6) in vec4 aModelCol2;
layout(location = 7) in vec4 aModelCol3;
layout(location = 8) in vec4 aInstanceColor;

// Varyings (must match fragment shader)
out vec4 vColor;
out vec2 vTexCoord;
out vec3 vNormal;
out vec3 vEyePosition;  // Eye-space position for clip planes and lighting

void main()
{
    // Reconstruct model matrix from instance attributes
    mat4 model = mat4(aModelCol0, aModelCol1, aModelCol2, aModelCol3);

    mat4 modelView = uView * model;
    mat3 normalMatrix = transpose(inverse(mat3(modelView)));

    vec4 viewPos = modelView * vec4(aPosition, 1.0);
    vEyePosition = viewPos.xyz;
    vNormal = normalMatrix * aNormal;
    vColor = aInstanceColor;

    if (uUseTexture)
    {
        vec4 tc = uTexMatrix * vec4(aTexCoord, 0.0, 1.0);
        vTexCoord = tc.xy / tc.w;
    }
    else
    {
        vTexCoord = vec2(0.0);
    }

    gl_Position = uProjection * viewPos;
}
)GLSL";

// Instanced fragment shader is the same as regular fragment shader
const char* const instancedFragmentSource = fragmentSource;

//=============================================================================
// Uniform locations (cached for performance)
//=============================================================================

struct UniformLocations
{
    // Matrices
    int uMVP;
    int uModelView;
    int uNormalMatrix;
    int uTexMatrix;
    int uView;
    int uProjection;

    // Feature flags
    int uUseLighting;
    int uUseTexture;
    int uUseVertexColor;
    int uColorMaterial;
    int uAlphaTest;
    int uAlphaRef;
    int uAlphaFunc;

    // Clip planes (8 planes for UI widget clipping)
    int uClipPlane[8];
    int uClipPlaneEnabled[8];

    // Lighting
    int uLights[2]; // Base location for array
    int uMaterial;
    int uAmbient;

    // Texture
    int uTexture;

    //! Initialize all to -1 (invalid)
    UniformLocations()
        : uMVP(-1), uModelView(-1), uNormalMatrix(-1), uTexMatrix(-1)
        , uView(-1), uProjection(-1)
        , uUseLighting(-1), uUseTexture(-1), uUseVertexColor(-1)
        , uColorMaterial(-1)
        , uAlphaTest(-1), uAlphaRef(-1), uAlphaFunc(-1)
        , uMaterial(-1), uAmbient(-1), uTexture(-1)
    {
        uLights[0] = -1;
        uLights[1] = -1;
        for (int i = 0; i < 8; ++i)
        {
            uClipPlane[i] = -1;
            uClipPlaneEnabled[i] = -1;
        }
    }
};

} // namespace rUberShader

#endif // RUBERSHADER_H
