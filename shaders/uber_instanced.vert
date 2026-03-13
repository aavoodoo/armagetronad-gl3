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
