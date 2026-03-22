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

MSDF font shader sources

*/

#ifndef RMSDFSHADER_H
#define RMSDFSHADER_H

//! @file rMSDFShader.h
//! Embedded GLSL shader sources for MSDF font rendering.
//!
//! Two shader variants:
//! - MSDF: Multi-channel signed distance field (RGB texture)
//! - MTSDF: Multi-channel + true SDF in alpha (RGBA texture, supports outlines)

namespace rMSDFShader
{

//=============================================================================
// VERTEX SHADER (shared by both MSDF and MTSDF)
//=============================================================================

const char* const vertexSource = R"GLSL(
#version 330 core

// Matrices
uniform mat4 uMVP;
uniform mat4 uTexMatrix;

// Attributes
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aColor;
layout(location = 2) in vec2 aTexCoord;

// Varyings
out vec4 vColor;
out vec2 vTexCoord;

void main()
{
    gl_Position = uMVP * vec4(aPosition, 1.0);
    vColor = aColor;

    // Apply texture matrix transform
    vec4 tc = uTexMatrix * vec4(aTexCoord, 0.0, 1.0);
    vTexCoord = tc.xy / tc.w;
}
)GLSL";

//=============================================================================
// MSDF FRAGMENT SHADER
//=============================================================================

const char* const msdfFragmentSource = R"GLSL(
#version 330 core

// MSDF texture (RGB)
uniform sampler2D uTexture;

// Screen pixel range for anti-aliasing
// Computed as: range * (fontSize / atlasGlyphSize)
uniform float uScreenPxRange;

// Varyings
in vec4 vColor;
in vec2 vTexCoord;

out vec4 fragColor;

// Median of three values - core MSDF operation
float median(float r, float g, float b)
{
    return max(min(r, g), min(max(r, g), b));
}

void main()
{
    // Sample the MSDF texture
    vec3 msd = texture(uTexture, vTexCoord).rgb;

    // Compute signed distance from median of RGB
    float sd = median(msd.r, msd.g, msd.b);

    // Convert to screen-space distance
    float screenPxDistance = uScreenPxRange * (sd - 0.5);

    // Anti-aliased alpha (smoothstep equivalent)
    float alpha = clamp(screenPxDistance + 0.5, 0.0, 1.0);

    // Output with vertex color
    fragColor = vec4(vColor.rgb, vColor.a * alpha);
}
)GLSL";

//=============================================================================
// MTSDF FRAGMENT SHADER (with outline support)
//=============================================================================

const char* const mtsdfFragmentSource = R"GLSL(
#version 330 core

// MTSDF texture (RGBA - RGB for multi-channel, A for true SDF)
uniform sampler2D uTexture;

// Screen pixel range for anti-aliasing
uniform float uScreenPxRange;

// Outline settings
uniform bool uEnableOutline;
uniform vec4 uOutlineColor;
uniform float uOutlineWidth;  // In SDF units (0.0 - 0.5)

// Varyings
in vec4 vColor;
in vec2 vTexCoord;

out vec4 fragColor;

// Median of three values
float median(float r, float g, float b)
{
    return max(min(r, g), min(max(r, g), b));
}

void main()
{
    // Sample the MTSDF texture
    vec4 mtsdf = texture(uTexture, vTexCoord);

    // Multi-channel signed distance (median of RGB)
    float msd = median(mtsdf.r, mtsdf.g, mtsdf.b);

    // True signed distance from alpha channel
    float sd = mtsdf.a;

    // Convert to screen-space distances
    float screenPxDistanceMSD = uScreenPxRange * (msd - 0.5);
    float screenPxDistanceSD = uScreenPxRange * (sd - 0.5);

    // Glyph fill alpha (from multi-channel for sharp edges)
    float fillAlpha = clamp(screenPxDistanceMSD + 0.5, 0.0, 1.0);

    if (uEnableOutline && uOutlineWidth > 0.0)
    {
        // Use true SDF for outline (smoother for distance operations)
        float outlineOuter = uScreenPxRange * (sd - 0.5 + uOutlineWidth);
        float outlineAlpha = clamp(outlineOuter + 0.5, 0.0, 1.0);

        // Blend outline behind fill
        vec4 outlineResult = vec4(uOutlineColor.rgb, uOutlineColor.a * outlineAlpha);
        vec4 fillResult = vec4(vColor.rgb, vColor.a * fillAlpha);

        // Standard alpha blending: fill over outline
        float finalAlpha = fillResult.a + outlineResult.a * (1.0 - fillResult.a);
        vec3 finalColor = (fillResult.rgb * fillResult.a +
                          outlineResult.rgb * outlineResult.a * (1.0 - fillResult.a)) /
                          max(finalAlpha, 0.001);

        fragColor = vec4(finalColor, finalAlpha);
    }
    else
    {
        // No outline - just use fill
        fragColor = vec4(vColor.rgb, vColor.a * fillAlpha);
    }
}
)GLSL";

//=============================================================================
// SDF FRAGMENT SHADER (single channel fallback)
//=============================================================================

const char* const sdfFragmentSource = R"GLSL(
#version 330 core

// SDF texture (single channel, stored in red)
uniform sampler2D uTexture;

// Screen pixel range for anti-aliasing
uniform float uScreenPxRange;

// Varyings
in vec4 vColor;
in vec2 vTexCoord;

out vec4 fragColor;

void main()
{
    // Sample the SDF texture (value in red channel)
    float sd = texture(uTexture, vTexCoord).r;

    // Convert to screen-space distance
    float screenPxDistance = uScreenPxRange * (sd - 0.5);

    // Anti-aliased alpha
    float alpha = clamp(screenPxDistance + 0.5, 0.0, 1.0);

    // Output with vertex color
    fragColor = vec4(vColor.rgb, vColor.a * alpha);
}
)GLSL";

//=============================================================================
// Uniform locations (for caching)
//=============================================================================

struct UniformLocations
{
    // Matrices
    int uMVP;
    int uTexMatrix;

    // Texture
    int uTexture;

    // MSDF-specific
    int uScreenPxRange;

    // MTSDF outline (optional)
    int uEnableOutline;
    int uOutlineColor;
    int uOutlineWidth;

    UniformLocations()
        : uMVP(-1)
        , uTexMatrix(-1)
        , uTexture(-1)
        , uScreenPxRange(-1)
        , uEnableOutline(-1)
        , uOutlineColor(-1)
        , uOutlineWidth(-1)
    {
    }
};

}  // namespace rMSDFShader

#endif  // RMSDFSHADER_H
