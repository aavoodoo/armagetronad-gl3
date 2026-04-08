#version 330 core

// ITERATION 14: Uniform Buffer Objects for frame-level data
layout(std140) uniform PerFrameData
{
    mat4 uMVP;              // offset 0 (64 bytes)
    mat4 uModelView;        // offset 64 (64 bytes) - For eye-space transforms
    mat4 uTexMatrix;        // offset 128 (64 bytes) - For texture transforms
    mat3 uNormalMatrix;     // offset 192 (48 bytes, padded to vec4 columns) - For lighting
    float uTime;            // offset 240 - Animation time (Shadertoy-style)
    float _pad0;            // offset 244 - padding (vec2 requires 8-byte alignment)
    vec2 uResolution;       // offset 248 - Screen resolution
    int uRenderContext;     // offset 256 - Render context ID
    // (4 bytes implicit padding to align next vec2 to offset 264)
    vec2 uArenaBoundsLow;  // offset 264 - Arena lower bound (world XY)
    vec2 uArenaBoundsHigh; // offset 272 - Arena upper bound (world XY)
    // Total: 288 bytes (aligned)
    // Render context values: 0=Unknown, 1=TitleScreen, 2=Menu, 3=Game3D,
    // 4=Sky, 5=Floor, 6=RimWalls, 7=PlayerWalls, 8=Cycles, 9=Zones, 10=Effects, 11=HUD
};

// Feature flags (set per-batch, NOT in UBO - change per draw call)
uniform bool uUseLighting;
uniform bool uUseTexture;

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
