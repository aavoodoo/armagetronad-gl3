#version 330 core

// ITERATION 14: Uniform Buffer Objects for frame-level data
layout(std140) uniform PerFrameData
{
    mat4 uMVP;              // offset 0 (not used in fragment shader)
    mat4 uModelView;        // offset 64 (not used in fragment shader)
    mat4 uTexMatrix;        // offset 128 (not used in fragment shader)
    mat3 uNormalMatrix;     // offset 192 (not used in fragment shader)
    float uTime;            // offset 240 - Animation time
    float _pad0;            // offset 244 - padding (vec2 requires 8-byte alignment)
    vec2 uResolution;       // offset 248 - Screen resolution
    int uRenderContext;     // offset 256 - Render context ID
    // (4 bytes implicit padding to align next vec2 to offset 264)
    vec2 uArenaBoundsLow;  // offset 264 - Arena lower bound (world XY)
    vec2 uArenaBoundsHigh; // offset 272 - Arena upper bound (world XY)
    // Render context values: 0=Unknown, 1=TitleScreen, 2=Menu, 3=Game3D,
    // 4=Sky, 5=Floor, 6=RimWalls, 7=PlayerWalls, 8=Cycles, 9=Zones, 10=Effects, 11=HUD
};

// ITERATION 14: Lighting uniforms in UBO (std140 layout)
layout(std140) uniform LightingData
{
    vec4 uLightPosition[2];     // offset 0 (32 bytes)
    vec4 uLightDiffuse[2];      // offset 32 (32 bytes)
    vec4 uLightSpecular[2];     // offset 64 (32 bytes)
    vec4 uAmbient;              // offset 96 (16 bytes)
    vec4 uMaterialDiffuse;      // offset 112 (16 bytes)
    vec4 uMaterialSpecular;     // offset 128 (16 bytes)
    float uMaterialShininess;   // offset 144 (4 bytes)
    bool uLight0Enabled;        // offset 148 (4 bytes)
    bool uLight1Enabled;        // offset 152 (4 bytes)
    // Total: 156 bytes (padded to 160)
};

// Clip plane uniforms (per-draw, not in UBO - change frequently)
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

// Feature flags (per-batch, NOT in UBO - change per draw call)
uniform bool uUseLighting;
uniform bool uUseTexture;
uniform bool uUseVertexColor;
uniform bool uColorMaterial;    // When true, vertex color replaces material
uniform bool uAlphaTest;
uniform float uAlphaRef;
uniform int uAlphaFunc;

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

        // Light 0
        if (uLight0Enabled)
        {
            vec3 L;
            if (uLightPosition[0].w == 0.0)
            {
                // Directional light
                L = normalize(uLightPosition[0].xyz);
            }
            else
            {
                // Point light
                L = normalize(uLightPosition[0].xyz - vEyePosition);
            }

            vec3 H = normalize(L + V);

            float diff = max(dot(N, L), 0.0);
            float spec = 0.0;
            if (diff > 0.0)
            {
                spec = pow(max(dot(N, H), 0.0), uMaterialShininess);
            }

            diffuseSum += uLightDiffuse[0] * diff;
            specularSum += uLightSpecular[0] * spec;
        }

        // Light 1
        if (uLight1Enabled)
        {
            vec3 L;
            if (uLightPosition[1].w == 0.0)
            {
                // Directional light
                L = normalize(uLightPosition[1].xyz);
            }
            else
            {
                // Point light
                L = normalize(uLightPosition[1].xyz - vEyePosition);
            }

            vec3 H = normalize(L + V);

            float diff = max(dot(N, L), 0.0);
            float spec = 0.0;
            if (diff > 0.0)
            {
                spec = pow(max(dot(N, H), 0.0), uMaterialShininess);
            }

            diffuseSum += uLightDiffuse[1] * diff;
            specularSum += uLightSpecular[1] * spec;
        }

        // When uColorMaterial is enabled, vertex color REPLACES both ambient and diffuse material
        // This emulates legacy GL_COLOR_MATERIAL behavior (default GL_AMBIENT_AND_DIFFUSE tracking)
        vec4 effectiveMaterial = uColorMaterial ? vColor : uMaterialDiffuse;

        // Lighting equation: material * (ambient + diffuse) + specular
        // effectiveMaterial multiplies both ambient and diffuse terms (GL_AMBIENT_AND_DIFFUSE behavior)
        vec4 texColor = uUseTexture ? texture(uTexture, vTexCoord) : vec4(1.0);
        color = texColor * effectiveMaterial * (ambient + diffuseSum) +
                uMaterialSpecular * specularSum;
        color.a = texColor.a * effectiveMaterial.a;
    }

    // Alpha test
    if (uAlphaTest && !alphaTest(color.a, uAlphaRef, uAlphaFunc))
    {
        discard;
    }

    fragColor = color;
}
