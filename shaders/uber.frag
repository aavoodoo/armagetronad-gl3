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
