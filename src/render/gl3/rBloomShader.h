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

Bloom effect shader sources - Sascha Willems style Gaussian blur

*/

#ifndef RBLOOMSHADER_H
#define RBLOOMSHADER_H

//! @file rBloomShader.h
//! Embedded GLSL shader sources for bloom/glow effect.
//!
//! Two shader programs:
//! - Blur shader: 9-tap separable Gaussian blur (Sascha Willems reference)
//! - Composite shader: Additive blending of bloom texture onto scene

namespace rBloomShader
{

//=============================================================================
// BLUR VERTEX SHADER
//=============================================================================

const char* const blurVertexSource = R"GLSL(
#version 330 core

layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aTexCoord;

out vec2 vTexCoord;

void main()
{
    gl_Position = vec4(aPosition, 0.0, 1.0);
    vTexCoord = aTexCoord;
}
)GLSL";

//=============================================================================
// BLUR FRAGMENT SHADER (Sascha Willems style 9-tap Gaussian)
//=============================================================================

const char* const blurFragmentSource = R"GLSL(
#version 330 core

uniform sampler2D uTexture;
uniform int uBlurDirection;    // 1 = horizontal, 0 = vertical
uniform float uBlurScale;      // Blur kernel scale factor
uniform float uBlurStrength;   // Weight multiplier for blur taps

in vec2 vTexCoord;

out vec4 fragColor;

void main()
{
    // Sascha Willems' Gaussian weights for 9-tap blur
    // These weights sum to 1.0 when combined (center + 2*each side tap)
    float weight[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

    // Calculate texel offset based on texture size
    vec2 tex_offset = 1.0 / textureSize(uTexture, 0) * uBlurScale;

    // Start with center sample
    vec3 result = texture(uTexture, vTexCoord).rgb * weight[0];

    // Sample in blur direction (horizontal or vertical)
    for (int i = 1; i < 5; ++i)
    {
        vec2 offset;
        if (uBlurDirection == 1)
        {
            // Horizontal blur
            offset = vec2(tex_offset.x * float(i), 0.0);
        }
        else
        {
            // Vertical blur
            offset = vec2(0.0, tex_offset.y * float(i));
        }

        // Accumulate weighted samples from both directions
        result += texture(uTexture, vTexCoord + offset).rgb * weight[i] * uBlurStrength;
        result += texture(uTexture, vTexCoord - offset).rgb * weight[i] * uBlurStrength;
    }

    fragColor = vec4(result, 1.0);
}
)GLSL";

//=============================================================================
// COMPOSITE VERTEX SHADER
//=============================================================================

const char* const compositeVertexSource = R"GLSL(
#version 330 core

layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aTexCoord;

out vec2 vTexCoord;

void main()
{
    gl_Position = vec4(aPosition, 0.0, 1.0);
    vTexCoord = aTexCoord;
}
)GLSL";

//=============================================================================
// COMPOSITE FRAGMENT SHADER (additive blend with intensity control)
//=============================================================================

const char* const compositeFragmentSource = R"GLSL(
#version 330 core

uniform sampler2D uBloomTexture;
uniform float uBloomIntensity;

in vec2 vTexCoord;

out vec4 fragColor;

void main()
{
    vec3 bloomColor = texture(uBloomTexture, vTexCoord).rgb;

    // Output bloom contribution with intensity multiplier
    // This will be additively blended with the scene
    fragColor = vec4(bloomColor * uBloomIntensity, 1.0);
}
)GLSL";

//=============================================================================
// Uniform locations (for caching)
//=============================================================================

struct BlurUniformLocations
{
    int uTexture;
    int uBlurDirection;
    int uBlurScale;
    int uBlurStrength;

    BlurUniformLocations()
        : uTexture(-1)
        , uBlurDirection(-1)
        , uBlurScale(-1)
        , uBlurStrength(-1)
    {
    }
};

struct CompositeUniformLocations
{
    int uBloomTexture;
    int uBloomIntensity;

    CompositeUniformLocations()
        : uBloomTexture(-1)
        , uBloomIntensity(-1)
    {
    }
};

}  // namespace rBloomShader

#endif  // RBLOOMSHADER_H
