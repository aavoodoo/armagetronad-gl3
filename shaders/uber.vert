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
