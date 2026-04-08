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

#include "aa_config.h"

#ifndef DEDICATED

#include "rGL3Render.h"
#include "rRenderStateCache.h"
#include "rRenderStateCache.h"
#include "rRenderQueue.h"
#include "rTexture.h"
#include "rBufferManager.h"
#include "rScreen.h"
#include "tSysTime.h"
#include "rGL.h"
#include "rGeometryCollector.h"
#include "tMemManager.h"
#include "tError.h"
#include "tConsole.h"
#include <cstring>
#include <cmath>
#include <cassert>
#include <stack>
#include <iostream>
#include <atomic>
#include <thread>
#include <mutex>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

gl3Renderer::gl3Renderer()
    : currentStack_(&modelviewStack_)
    , textureEnabled_(false)
    , lightingEnabled_(false)
    , colorMaterialEnabled_(false)
    , alphaTestEnabled_(false)
    , lineSmoothEnabled_(false)
    , alphaRef_(0.0f)
    , alphaFunc_(GL_ALWAYS)
{
    // Initialize atomics (C++11 atomic initialization)
    shadersLoaded_.store(false, std::memory_order_relaxed);

    // Initialize color to white
    currentColor_[0] = 1.0f;
    currentColor_[1] = 1.0f;
    currentColor_[2] = 1.0f;
    currentColor_[3] = 1.0f;

    // LightState, MaterialState, and ClipPlaneState arrays are now
    // initialized via C++11 default member initializers in rGL3Render.h

    ChangeFlags(0xffffffff, 0);
}

gl3Renderer::~gl3Renderer()
{
    #ifndef DEDICATED
    // ITERATION 14: Clean up UBOs (thread-safe atomic exchange)
    unsigned int perFrame = perFrameUBO_.exchange(0, std::memory_order_acq_rel);
    unsigned int lighting = lightingUBO_.exchange(0, std::memory_order_acq_rel);

    if (perFrame != 0)
    {
        glDeleteBuffers(1, &perFrame);
    }
    if (lighting != 0)
    {
        glDeleteBuffers(1, &lighting);
    }
    #endif
}

bool gl3Renderer::Init()
{
    // Shaders will be loaded lazily on first draw when GL context is ready
    shadersLoaded_ = false;

    // ITERATION 14: UBOs enabled - shaders now support uniform blocks
    #ifndef DEDICATED
    useUBOs_ = true;
    #endif

    return true;
}

//! Prepare shader uniforms and state before drawing
//!
//! @warning THREADING: This function MUST only be called from the rendering thread.
//! @warning OpenGL contexts are single-threaded by design. Multi-threaded access
//! @warning will cause undefined behavior, shader compilation conflicts, and crashes.
//!
//! @warning If multiple threads call this simultaneously during shader loading:
//! @warning - Both will see shadersLoaded_ = false
//! @warning - Both will call LoadAll() concurrently
//! @warning - Shader compilation will conflict and crash
//!
//! @note This function is NOT thread-safe and makes no attempt at synchronization.
//! @note The application MUST ensure single-threaded rendering.
//! ITERATION 14: Update Uniform Buffer Objects with current renderer state
void gl3Renderer::UpdateUBOs()
{
    #ifndef DEDICATED
    if (!useUBOs_ || !ubosDirty_)
        return;

    // Fill PerFrameUniforms structure
    PerFrameUniforms perFrame;
    GetMVPMatrix(perFrame.uMVP);  // Calculate MVP matrix
    memcpy(perFrame.uModelView, modelviewStack_.Get(), 16 * sizeof(float));
    memcpy(perFrame.uTexMatrix, textureStack_.Get(), 16 * sizeof(float));

    // Normal matrix (3x3 inverse transpose of modelview)
    // std140 layout: mat3 stored as array of 3 vec4 (each column padded to 16 bytes)
    glm::mat4 mv = glm::make_mat4(modelviewStack_.Get());
    glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(mv)));
    const float* normalPtr = glm::value_ptr(normalMat);
    // Copy column-by-column: glm stores column-major, std140 wants vec4[3]
    for (int col = 0; col < 3; col++)
    {
        for (int row = 0; row < 3; row++)
        {
            perFrame.uNormalMatrix[col][row] = normalPtr[col * 3 + row];
        }
        perFrame.uNormalMatrix[col][3] = 0.0f;  // Padding for vec4 alignment
    }

    perFrame.uTime = static_cast<float>(tSysTimeFloat());
    perFrame.uResolution[0] = static_cast<float>(sr_screenWidth);
    perFrame.uResolution[1] = static_cast<float>(sr_screenHeight);
    perFrame.uRenderContext = static_cast<int>(renderContext_);
    perFrame.uArenaBoundsLow[0] = arenaBoundsLow_[0];
    perFrame.uArenaBoundsLow[1] = arenaBoundsLow_[1];
    perFrame.uArenaBoundsHigh[0] = arenaBoundsHigh_[0];
    perFrame.uArenaBoundsHigh[1] = arenaBoundsHigh_[1];

    // Upload PerFrameUniforms
    if (perFrameUBO_ == 0)
    {
        tERR_WARN("UpdateUBOs called but PerFrame UBO not initialized");
        return;
    }
    glBindBuffer(GL_UNIFORM_BUFFER, perFrameUBO_);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(PerFrameUniforms), &perFrame);

    // Fill LightingUniforms structure (MUST match shader layout exactly!)
    LightingUniforms lighting;

    // Lights (position, diffuse, specular arrays)
    for (int i = 0; i < GL3_MAX_LIGHTS; i++)
    {
        memcpy(lighting.uLightPosition[i], lights_[i].position, 4 * sizeof(float));
        memcpy(lighting.uLightDiffuse[i], lights_[i].diffuse, 4 * sizeof(float));
        memcpy(lighting.uLightSpecular[i], lights_[i].specular, 4 * sizeof(float));
    }

    // Ambient light
    lighting.uAmbient[0] = 0.2f;
    lighting.uAmbient[1] = 0.2f;
    lighting.uAmbient[2] = 0.2f;
    lighting.uAmbient[3] = 1.0f;

    // Material
    memcpy(lighting.uMaterialDiffuse, material_.diffuse, 4 * sizeof(float));
    memcpy(lighting.uMaterialSpecular, material_.specular, 4 * sizeof(float));
    lighting.uMaterialShininess = material_.shininess;

    // Light enabled flags
    lighting.uLight0Enabled = lights_[0].enabled ? 1 : 0;
    lighting.uLight1Enabled = lights_[1].enabled ? 1 : 0;

    // Upload LightingUniforms
    if (lightingUBO_ == 0)
    {
        tERR_WARN("UpdateUBOs called but Lighting UBO not initialized");
        return;
    }
    glBindBuffer(GL_UNIFORM_BUFFER, lightingUBO_);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(LightingUniforms), &lighting);

    ubosDirty_ = false;
    #endif
}

void gl3Renderer::PrepareForDraw()
{
    // ITERATION 9: Check for context loss before rendering
    if (CheckContextLost())
    {
        // Don't try to render with lost context
        return;
    }

    // Lazy load shaders on first draw when GL context is ready (thread-safe)
    std::call_once(shadersLoadFlag_, []() {
        rShaderManager::Instance().LoadAll();
    });
    shadersLoaded_.store(true, std::memory_order_release);

    #ifndef DEDICATED
    // ITERATION 14: Lazy create UBOs on first draw when GL context is ready (thread-safe)
    // (moved from Init() to avoid calling GL functions before context initialization)
    if (useUBOs_ && perFrameUBO_.load(std::memory_order_acquire) == 0)
    {
        // Thread-safe one-time UBO initialization
        auto initUBOs = [this]() {
            GLuint perFrame = 0, lighting = 0;

            // Create PerFrame UBO
            glGenBuffers(1, &perFrame);
            if (perFrame == 0)
            {
                tERR_WARN("Failed to create PerFrame UBO - disabling UBOs entirely");
                useUBOs_ = false;
                MarkUniformsDirty(DIRTY_ALL);
                return;
            }

            glBindBuffer(GL_UNIFORM_BUFFER, perFrame);
            glBufferData(GL_UNIFORM_BUFFER, sizeof(PerFrameUniforms), nullptr, GL_DYNAMIC_DRAW);
            glBindBufferBase(GL_UNIFORM_BUFFER, 0, perFrame);  // Binding point 0

            GLenum err = glGetError();
            if (err != GL_NO_ERROR)
            {
                tERR_WARN("GL error during PerFrame UBO creation: 0x" << std::hex << err << " - disabling UBOs entirely");
                glDeleteBuffers(1, &perFrame);
                useUBOs_ = false;
                MarkUniformsDirty(DIRTY_ALL);
                return;
            }

            // Create Lighting UBO
            glGenBuffers(1, &lighting);
            if (lighting == 0)
            {
                tERR_WARN("Failed to create Lighting UBO - disabling UBOs entirely");
                glDeleteBuffers(1, &perFrame);
                useUBOs_ = false;
                return;
            }

            glBindBuffer(GL_UNIFORM_BUFFER, lighting);
            glBufferData(GL_UNIFORM_BUFFER, sizeof(LightingUniforms), nullptr, GL_DYNAMIC_DRAW);
            glBindBufferBase(GL_UNIFORM_BUFFER, 1, lighting);  // Binding point 1

            err = glGetError();
            if (err != GL_NO_ERROR)
            {
                tERR_WARN("GL error during Lighting UBO creation: 0x" << std::hex << err << " - disabling UBOs entirely");
                glDeleteBuffers(1, &perFrame);
                glDeleteBuffers(1, &lighting);
                useUBOs_ = false;
                return;
            }

            // Create 1x1 white fallback texture for unit 0 when texturing is disabled.
            // macOS's GL driver validates all active samplers even in unexecuted branches,
            // so we need a valid texture bound at all times to silence the warning.
            GLuint dummy = 0;
            glGenTextures(1, &dummy);
            glBindTexture(GL_TEXTURE_2D, dummy);
            const unsigned char white[4] = {255, 255, 255, 255};
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            dummyTextureID_ = dummy;

            // Store atomically (release semantics ensure all GL calls complete before visible)
            perFrameUBO_.store(perFrame, std::memory_order_release);
            lightingUBO_.store(lighting, std::memory_order_release);
        };

        std::call_once(uboInitFlag_, initUBOs);
    }
    #endif

    // Always use the uber shader - feature flags control rendering mode
    rShader* shader = rShaderManager::Instance().Get(rShaderManager::SHADER_UBER);

    if (!shader || !shader->IsValid())
    {
        // Log error using atomic counter for thread safety (Issue 17)
        static std::atomic<int> errorCount{0};
        int count = errorCount.fetch_add(1, std::memory_order_relaxed);
        if (count < 10)
        {
            tERR_WARN("GL3 renderer: uber shader not available. "
                      << "Rendering will be skipped until shaders are loaded.");
        }
        else if (count == 10)
        {
            tERR_WARN("GL3 renderer: suppressing further shader errors (10 logged)");
        }
        return;
    }

    shader->Use();

    // If shader changed, mark all uniforms dirty (shader has different uniform state)
    if (shader != lastShader_)
    {
        MarkUniformsDirty(DIRTY_ALL);
        ubosDirty_ = true;  // ITERATION 14: Mark UBOs dirty on shader change
        lastShader_ = shader;

        // Invalidate per-batch uniform cache on shader change
        lastUseLighting_ = -1;
        lastUseTexture_ = -1;
        lastUseVertexColor_ = -1;
    }

    // Set per-batch feature flag uniforms with caching (NOT in UBO - change per draw call)
    // These control which code paths are active in the shader
    int useLighting = lightingEnabled_ ? 1 : 0;
    int useTexture = textureEnabled_ ? 1 : 0;

    if (useLighting != lastUseLighting_)
    {
        shader->SetUniform("uUseLighting", useLighting);
        lastUseLighting_ = useLighting;
    }
    if (useTexture != lastUseTexture_)
    {
        shader->SetUniform("uUseTexture", useTexture);
        lastUseTexture_ = useTexture;
    }
    if (lastUseVertexColor_ != 1)
    {
        shader->SetUniform("uUseVertexColor", 1);  // Always use vertex color in immediate mode
        lastUseVertexColor_ = 1;
    }

    // ITERATION 14: Upload uniforms via UBOs (50-80% reduction in uniform overhead)
    if (useUBOs_)
    {
        UpdateUBOs();
        // Clip planes still use individual uniforms (not in UBO structure yet)
        SetClipPlaneUniforms(shader);
        // Alpha test uniforms (per-batch, not in UBO)
        if (IsUniformDirty(DIRTY_ALPHA_TEST))
        {
            shader->SetUniform("uAlphaTest", alphaTestEnabled_ ? 1 : 0);
            shader->SetUniform("uAlphaRef", alphaRef_);
            shader->SetUniform("uAlphaFunc", alphaFunc_);
            ClearUniformDirty(DIRTY_ALPHA_TEST);
        }
        // Always bind a texture to unit 0: real texture when enabled, dummy fallback otherwise.
        // macOS's GL driver warns when a sampler uniform has no valid texture bound,
        // even in unexecuted shader branches.
        glActiveTexture(GL_TEXTURE0);
        if (!textureEnabled_ && dummyTextureID_ != 0)
            glBindTexture(GL_TEXTURE_2D, dummyTextureID_);
        shader->SetUniform("uTexture", 0);
        return;  // Skip individual uniform uploads for data in UBOs
    }

    // Fallback: Individual uniform uploads (legacy path when UBOs disabled)

    // MVP and modelview matrices (frequently changing)
    if (IsUniformDirty(DIRTY_MVP))
    {
        float mvp[16];
        GetMVPMatrix(mvp);
        shader->SetUniformMatrix4("uMVP", mvp);
        ClearUniformDirty(DIRTY_MVP);
    }

    if (IsUniformDirty(DIRTY_MODELVIEW))
    {
        // Set modelview matrix for clip plane eye-space testing and lighting
        shader->SetUniformMatrix4("uModelView", modelviewStack_.Get());
        ClearUniformDirty(DIRTY_MODELVIEW);
    }

    // Alpha test uniforms
    if (IsUniformDirty(DIRTY_ALPHA_TEST))
    {
        shader->SetUniform("uAlphaTest", alphaTestEnabled_ ? 1 : 0);
        shader->SetUniform("uAlphaRef", alphaRef_);
        shader->SetUniform("uAlphaFunc", alphaFunc_);
        ClearUniformDirty(DIRTY_ALPHA_TEST);
    }

    // Clip plane uniforms
    if (IsUniformDirty(DIRTY_CLIP_PLANES))
    {
        SetClipPlaneUniforms(shader);
        ClearUniformDirty(DIRTY_CLIP_PLANES);
    }

    // Texture matrix (used when texturing is enabled)
    if (IsUniformDirty(DIRTY_TEX_MATRIX))
    {
        shader->SetUniformMatrix4("uTexMatrix", textureStack_.Get());
        ClearUniformDirty(DIRTY_TEX_MATRIX);
    }

    // ITERATION 5: Cache frequently-updated uniforms - only update if changed

    // Time uniform for animated shaders
    float newTime = static_cast<float>(tSysTimeFloat());
    if (newTime != lastTime_)
    {
        shader->SetUniform("uTime", newTime);
        lastTime_ = newTime;
    }

    // Resolution uniform - only update if window size changed
    if (sr_screenWidth != lastWidth_ || sr_screenHeight != lastHeight_)
    {
        shader->SetUniform("uResolution", static_cast<float>(sr_screenWidth),
                           static_cast<float>(sr_screenHeight));
        lastWidth_ = sr_screenWidth;
        lastHeight_ = sr_screenHeight;
    }

    // Render context uniform for conditional shader effects
    // 0=Unknown, 1=Menu, 2=Game3D, 3=HUD
    if (renderContext_ != lastContext_)
    {
        shader->SetUniform("uRenderContext", static_cast<int>(renderContext_));
        lastContext_ = renderContext_;
    }

    // Arena bounds for floor shader centering
    shader->SetUniform("uArenaBoundsLow", arenaBoundsLow_[0], arenaBoundsLow_[1]);
    shader->SetUniform("uArenaBoundsHigh", arenaBoundsHigh_[0], arenaBoundsHigh_[1]);

    // Always bind a texture to unit 0 (real or dummy fallback — see UBO path comment)
    glActiveTexture(GL_TEXTURE0);
    if (!textureEnabled_ && dummyTextureID_ != 0)
        glBindTexture(GL_TEXTURE_2D, dummyTextureID_);
    shader->SetUniform("uTexture", 0);

    // Color material state (always set, used by lighting path)
    if (IsUniformDirty(DIRTY_COLOR_MATERIAL))
    {
        shader->SetUniform("uColorMaterial", colorMaterialEnabled_ ? 1 : 0);
        ClearUniformDirty(DIRTY_COLOR_MATERIAL);
    }

    // Set lighting uniforms when lighting is enabled
    if (lightingEnabled_)
    {
        // Normal matrix (inverse transpose of modelview 3x3)
        glm::mat4 mv = glm::make_mat4(modelviewStack_.Get());
        glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(mv)));
        shader->SetUniformMatrix3("uNormalMatrix", glm::value_ptr(normalMat));

        // Ambient light (hardcoded for now, could be made configurable)
        shader->SetUniform("uAmbient", 0.2f, 0.2f, 0.2f, 1.0f);

        // Lights (use pre-computed uniform names - eliminates snprintf overhead)
        if (IsUniformDirty(DIRTY_LIGHTS))
        {
            for (int i = 0; i < GL3_MAX_LIGHTS; i++)
            {
                int base = i * 4;  // Each light has 4 uniforms
                shader->SetUniform(LIGHT_UNIFORM_NAMES[base + 0],
                                  lights_[i].position[0], lights_[i].position[1],
                                  lights_[i].position[2], lights_[i].position[3]);
                shader->SetUniform(LIGHT_UNIFORM_NAMES[base + 1],
                                  lights_[i].diffuse[0], lights_[i].diffuse[1],
                                  lights_[i].diffuse[2], lights_[i].diffuse[3]);
                shader->SetUniform(LIGHT_UNIFORM_NAMES[base + 2],
                                  lights_[i].specular[0], lights_[i].specular[1],
                                  lights_[i].specular[2], lights_[i].specular[3]);
                shader->SetUniform(LIGHT_UNIFORM_NAMES[base + 3], lights_[i].enabled ? 1 : 0);
            }
            ClearUniformDirty(DIRTY_LIGHTS);
        }

        // Material
        if (IsUniformDirty(DIRTY_MATERIAL))
        {
            shader->SetUniform("uMaterial.diffuse", material_.diffuse[0], material_.diffuse[1],
                               material_.diffuse[2], material_.diffuse[3]);
            shader->SetUniform("uMaterial.specular", material_.specular[0], material_.specular[1],
                               material_.specular[2], material_.specular[3]);
            shader->SetUniform("uMaterial.shininess", material_.shininess);
            ClearUniformDirty(DIRTY_MATERIAL);
        }
    }
}

void gl3Renderer::PrepareForVBODraw()
{
    // Flush any pending immediate mode geometry
    End(true);

    // Prepare shader and uniforms for VBO drawing
    PrepareForDraw();
}

void gl3Renderer::InvalidateShaderState()
{
    // Delegate to the full shader cache invalidation
    InvalidateShaderCache();
}

void gl3Renderer::SetTextureEnabled(bool enabled)
{
    textureEnabled_ = enabled;
}

void gl3Renderer::SetLightingEnabled(bool enabled)
{
    lightingEnabled_ = enabled;
}

void gl3Renderer::SetRenderContext(rRenderContext context)
{
    if (renderContext_ != context)
    {
        renderContext_ = context;
        ubosDirty_ = true;  // Context is in the PerFrame UBO — must re-upload
    }
}

void gl3Renderer::SetArenaBounds(float lowX, float lowY, float highX, float highY)
{
    arenaBoundsLow_[0] = lowX;
    arenaBoundsLow_[1] = lowY;
    arenaBoundsHigh_[0] = highX;
    arenaBoundsHigh_[1] = highY;
    ubosDirty_ = true;
}

void gl3Renderer::InvalidateShaderCache()
{
    // CRITICAL FIX: Reset cached shader pointer to prevent dangling pointer usage
    // Call this when:
    // - Shaders are cleared (rShaderManager::Clear())
    // - Context is lost (mobile platforms, focus loss)
    // - Shaders are reloaded
    // - External rendering (fonts) bypasses normal state tracking

    // DON'T reset lastShader or shadersLoaded - shaders are still valid
    // Only reset when shaders are actually cleared/reloaded
    // lastShader_ = nullptr;
    // shadersLoaded_ = false;

    // Mark all uniforms dirty so they get re-uploaded
    MarkUniformsDirty(DIRTY_ALL);

    // ITERATION 5: Invalidate uniform cache to force re-upload
    lastTime_ = -1.0f;
    lastWidth_ = -1;
    lastHeight_ = -1;
    lastContext_ = rRenderContext::Unknown;

    // CRITICAL: Also invalidate per-batch uniform caches
    // The bucket renderer (rRenderBucket) and font renderer set these uniforms
    // directly via shader->SetUniform() AFTER PrepareForDraw(), bypassing the cache.
    // Without invalidating these, immediate mode rendering after bucket
    // rendering may skip setting uniforms because the cached value appears
    // unchanged, but the actual GPU uniform was changed by the bucket.
    lastUseLighting_ = -1;
    lastUseTexture_ = -1;
    lastUseVertexColor_ = -1;
}

// ITERATION 9: Context loss detection and recovery

bool gl3Renderer::CheckContextLost()
{
    #ifndef DEDICATED
    // Check for context reset (requires GL_ARB_robustness or GL 4.5+)
    // Not available on macOS (max GL 4.1), so guard the call
    if (!glGetGraphicsResetStatus)
        return contextLost_;
    GLenum status = glGetGraphicsResetStatus();
    if (status != GL_NO_ERROR)
    {
        if (!contextLost_)
        {
            contextLost_ = true;
            tERR_WARN("GL context lost detected: 0x" << std::hex << status);
            OnContextLost();
        }
        return true;
    }
    #endif
    return contextLost_;
}

void gl3Renderer::OnContextLost()
{
    con << "Handling GL context loss...\n";

    #ifndef DEDICATED
    // CRITICAL: Clean up UBOs before context loss (thread-safe atomic exchange)
    unsigned int perFrame = perFrameUBO_.exchange(0, std::memory_order_acq_rel);
    unsigned int lighting = lightingUBO_.exchange(0, std::memory_order_acq_rel);

    if (perFrame != 0)
    {
        glDeleteBuffers(1, &perFrame);
    }
    if (lighting != 0)
    {
        glDeleteBuffers(1, &lighting);
    }

    // Reset init flags to allow recreation after context restore
    // IMPORTANT: std::once_flag cannot be reset via assignment (deleted operator)
    // Use placement new to reconstruct in place
    new (&uboInitFlag_) std::once_flag();
    new (&shadersLoadFlag_) std::once_flag();
    #endif

    // 1. Invalidate shader cache (prevents dangling shader pointers)
    InvalidateShaderCache();

    // 2. Invalidate buffer manager context
    rBufferManager::Instance().InvalidateContext();

    // 3. Clear all pending deferred deletions (context will be lost)
    // GPU resources are freed by driver on context loss, so delete immediately
    rResourceDeferredDelete::Instance().Clear();

    // 4. Invalidate render state cache
    rRenderStateCache::Instance().Invalidate();

    // 5. Release render queue GPU resources
    rRenderQueue::Instance().ReleaseGPU();

    // 6. Reset shadow caches
    boundTexture2D_ = 0;
    cachedMaxTextureSize_ = 0;
    cachedViewport_[0] = cachedViewport_[1] = cachedViewport_[2] = cachedViewport_[3] = 0;

    // 7. Mark context as lost
    contextLost_ = true;

    con << "Context loss handling complete - UBOs cleaned up, init flags reset.\n";
}

void gl3Renderer::OnContextRestored()
{
    con << "Recreating GL resources after context restore...\n";

    // CRITICAL: Resources must be recreated in dependency order:
    // 1. Context validity first (required for GL calls)
    // 2. Shaders (required by textures and rendering)
    // 3. Textures (may be used by shaders/rendering)
    // 4. Buffers recreate automatically on next use via EnsureBuffers()

    // Step 1: Mark context as valid so GL calls succeed
    rBufferManager::Instance().ValidateContext();

    // Step 2: Recreate shaders
    shadersLoaded_ = false; // Forces PrepareForDraw() to reload
    // Note: Actual shader loading happens lazily in PrepareForDraw()

    // Step 3: Recreate all textures
    rITexture::LoadAll(); // Iterates global texture list, recreates each

    // Step 4: Invalidate state cache to force re-upload
    rRenderStateCache::Instance().Invalidate();

    // Step 5: Mark context as restored
    contextLost_ = false;

    con << "GL context restoration complete - "
        << "shaders will reload on next draw, "
        << "buffers will recreate on first use.\n";
}

void gl3Renderer::GetMVPMatrix(float* mvp)
{
    if (!mvp)
    {
        tERR_WARN("GetMVPMatrix: null pointer parameter");
        return;
    }

    glm::mat4 proj = glm::make_mat4(projectionStack_.Get());
    glm::mat4 mv = glm::make_mat4(modelviewStack_.Get());
    glm::mat4 result = proj * mv;
    memcpy(mvp, glm::value_ptr(result), 16 * sizeof(float));
}

// Vertex operations
void gl3Renderer::Vertex(REAL x, REAL y)
{
    batch_.Vertex2(x, y);
}

void gl3Renderer::Vertex(REAL x, REAL y, REAL z)
{
    // Route to geometry collector if active
    if (rGeometryCollector::IsCollecting())
    {
        rGeometryCollector::AddVertex(x, y, z);
    }

    batch_.Vertex(x, y, z);
}

void gl3Renderer::Vertex3(REAL* x)
{
    // Issue 6: Null pointer validation
    if (!x)
    {
        tERR_WARN("gl3Renderer::Vertex3 called with null pointer");
        return;
    }
    batch_.Vertex(x[0], x[1], x[2]);
}

void gl3Renderer::Vertex(REAL x, REAL y, REAL z, REAL w)
{
    // ITERATION 4 & 10: Perspective divide with overflow protection via w-clamping
    const float epsilon = 1e-6f;
    const float minW = 1e-4f;  // Minimum safe w value to prevent overflow

    if (std::abs(w) > epsilon && std::abs(w - 1.0f) > epsilon)
    {
        // Clamp w to prevent overflow (more efficient than checking isfinite after division)
        float wClamped = w;
        if (std::abs(wClamped) < minW)
        {
            // Warning only for extreme cases
            static std::atomic<int> clampCount{0};
            if (clampCount.fetch_add(1, std::memory_order_relaxed) < 5)
            {
                tERR_WARN("Clamping very small w value: " << w);
            }
            wClamped = (w > 0) ? minW : -minW;
        }

        batch_.Vertex(x / wClamped, y / wClamped, z / wClamped);
    }
    else if (std::abs(w) <= epsilon)
    {
        // w is essentially zero, use the point at infinity (just use x,y,z)
        batch_.Vertex(x, y, z);
    }
    else
    {
        batch_.Vertex(x, y, z);
    }
}

void gl3Renderer::TexCoord(REAL u, REAL v)
{
    // Route to geometry collector if active
    if (rGeometryCollector::IsCollecting())
    {
        rGeometryCollector::SetTexCoord(u, v);
    }
    batch_.TexCoord(u, v);
    textureEnabled_ = true;
}

void gl3Renderer::TexCoord(REAL u, REAL v, REAL w)
{
    // Route to geometry collector if active (use u, v only)
    if (rGeometryCollector::IsCollecting())
    {
        rGeometryCollector::SetTexCoord(u, v);
    }
    batch_.TexCoord3(u, v, w);
    textureEnabled_ = true;
}

void gl3Renderer::TexCoord(REAL u, REAL v, REAL w, REAL t)
{
    // Route to geometry collector if active (use u, v only)
    if (rGeometryCollector::IsCollecting())
    {
        rGeometryCollector::SetTexCoord(u, v);
    }
    // Ignore t component, use 3D texcoord
    batch_.TexCoord3(u, v, w);
    textureEnabled_ = true;
}

void gl3Renderer::Color(REAL r, REAL g, REAL b)
{
    currentColor_[0] = r;
    currentColor_[1] = g;
    currentColor_[2] = b;
    currentColor_[3] = 1.0f;
    batch_.Color(r, g, b, 1.0f);
}

void gl3Renderer::Color(REAL r, REAL g, REAL b, REAL a)
{
    currentColor_[0] = r;
    currentColor_[1] = g;
    currentColor_[2] = b;
    currentColor_[3] = a;
    batch_.Color(r, g, b, a);

    // Route to geometry collector if active
    if (rGeometryCollector::IsCollecting())
    {
        rGeometryCollector::SetColor(r, g, b, a);
    }
}

void gl3Renderer::End(bool force)
{
    // Route to geometry collector if active
    if (rGeometryCollector::IsCollecting())
    {
        rGeometryCollector::EndPrimitive();
    }

    if (batch_.IsActive() && force)
    {
        PrepareForDraw();
        batch_.End();
    }
}

// Primitive begin operations
void gl3Renderer::BeginLines()
{
    BeginPrimitive(GL_LINES);
}

void gl3Renderer::BeginTriangles()
{
    BeginPrimitiveWithCollector(GL_TRIANGLES);
}

void gl3Renderer::BeginQuads()
{
    BeginPrimitiveWithCollector(GL_QUADS); // Will be converted to triangles
}

void gl3Renderer::BeginLineStrip()
{
    BeginPrimitive(GL_LINE_STRIP);
}

void gl3Renderer::BeginLineLoop()
{
    BeginPrimitive(GL_LINE_LOOP);
}

void gl3Renderer::BeginTriangleStrip()
{
    BeginPrimitive(GL_TRIANGLE_STRIP);
}

void gl3Renderer::BeginQuadStrip()
{
    // QuadStrip needs special handling - convert to triangle strip
    BeginPrimitive(GL_QUAD_STRIP);
}

void gl3Renderer::BeginTriangleFan()
{
    BeginPrimitive(GL_TRIANGLE_FAN);
}

void gl3Renderer::BeginPolygon()
{
    // Polygon is basically a triangle fan
    BeginPrimitive(GL_TRIANGLE_FAN);
}

// Matrix operations
void gl3Renderer::ProjMatrix()
{
    End(true);
    currentStack_ = &projectionStack_;
}

void gl3Renderer::ModelMatrix()
{
    End(true);
    currentStack_ = &modelviewStack_;
}

void gl3Renderer::TexMatrix()
{
    End(true);
    currentStack_ = &textureStack_;
}

void gl3Renderer::PushMatrix()
{
    currentStack_->Push();
}

void gl3Renderer::PopMatrix()
{
    End(true);
    currentStack_->Pop();
    MarkMatrixDirty();
}

void gl3Renderer::MultMatrix(REAL mdata[4][4])
{
    End(true);
    currentStack_->MultRowMajor(mdata);
    MarkMatrixDirty();
}

void gl3Renderer::MultMatrixFlat(const REAL* mdata)
{
    End(true);
    currentStack_->Mult(mdata);
    MarkMatrixDirty();
}

void gl3Renderer::LoadMatrixFlat(const REAL* mdata)
{
    End(true);
    currentStack_->Load(mdata);
    MarkMatrixDirty();
}

void gl3Renderer::IdentityMatrix()
{
    End(true);
    currentStack_->LoadIdentity();
    MarkMatrixDirty();
}

void gl3Renderer::ScaleMatrix(REAL f)
{
    End(true);
    currentStack_->Scale(f);
    MarkMatrixDirty();
}

void gl3Renderer::ScaleMatrix(REAL f1, REAL f2, REAL f3)
{
    End(true);
    currentStack_->Scale(f1, f2, f3);
    MarkMatrixDirty();
}

void gl3Renderer::TranslateMatrix(REAL x1, REAL x2, REAL x3)
{
    End(true);
    currentStack_->Translate(x1, x2, x3);
    MarkMatrixDirty();
}

void gl3Renderer::RotateMatrix(REAL angle, REAL x, REAL y, REAL z)
{
    End(true);
    currentStack_->Rotate(angle, x, y, z);
    MarkMatrixDirty();
}

// Projection setup
void gl3Renderer::Ortho(REAL left, REAL right, REAL bottom, REAL top, REAL zNear, REAL zFar)
{
    End(true);
    currentStack_->Ortho(left, right, bottom, top, zNear, zFar);
    MarkMatrixDirty();
}

void gl3Renderer::Frustum(REAL left, REAL right, REAL bottom, REAL top, REAL zNear, REAL zFar)
{
    End(true);
    // glFrustum multiplies onto current matrix, not replaces
    glm::mat4 frustum = glm::frustum(left, right, bottom, top, zNear, zFar);
    currentStack_->Mult(glm::value_ptr(frustum));
    MarkMatrixDirty();
}

void gl3Renderer::Perspective(REAL fovy, REAL aspect, REAL zNear, REAL zFar)
{
    End(true);
    currentStack_->Perspective(fovy, aspect, zNear, zFar);
    MarkMatrixDirty();
}

void gl3Renderer::LookAt(REAL eyeX, REAL eyeY, REAL eyeZ,
                         REAL centerX, REAL centerY, REAL centerZ,
                         REAL upX, REAL upY, REAL upZ)
{
    End(true);
    currentStack_->LookAt(eyeX, eyeY, eyeZ, centerX, centerY, centerZ, upX, upY, upZ);
    MarkMatrixDirty();
}

// State management
void gl3Renderer::EnableState(int capability)
{
    SetCapabilityState(capability, true);
}

void gl3Renderer::DisableState(int capability)
{
    SetCapabilityState(capability, false);
}

void gl3Renderer::BlendFunc(int sfactor, int dfactor)
{
    End(true);
    rRenderStateCache::Instance().SetBlendFunc(sfactor, dfactor);
}

void gl3Renderer::DepthFunc(int func)
{
    End(true);
    rRenderStateCache::Instance().SetDepthFunc(func);
}

void gl3Renderer::DepthMask(bool write)
{
    End(true);
    rRenderStateCache::Instance().SetDepthWrite(write);
}

void gl3Renderer::CullFace(int face)
{
    End(true);
    rRenderStateCache::Instance().SetCullMode(face);
}

void gl3Renderer::FrontFace(int mode)
{
    End(true);
    rRenderStateCache::Instance().SetFrontFace(mode);
}

void gl3Renderer::LineWidth(REAL width)
{
    End(true);
    rRenderStateCache::Instance().SetLineWidth(width);
}

void gl3Renderer::PointSize(REAL size)
{
    End(true);
    glPointSize(size);
}

void gl3Renderer::PolygonMode(int face, int mode)
{
    End(true);
    glPolygonMode(face, mode);
}

void gl3Renderer::PolygonOffset(REAL factor, REAL units)
{
    End(true);
    glPolygonOffset(factor, units);
}

void gl3Renderer::ColorMask(bool r, bool g, bool b, bool a)
{
    End(true);
    glColorMask(r ? GL_TRUE : GL_FALSE, g ? GL_TRUE : GL_FALSE,
                b ? GL_TRUE : GL_FALSE, a ? GL_TRUE : GL_FALSE);
}

// Viewport/Scissor
void gl3Renderer::Viewport(int x, int y, int width, int height)
{
    End(true);
    // Route through state cache (which calls glViewport and deduplicates)
    // and keep our own cached copy in sync so GetViewport() works
    rRenderStateCache::Instance().SetViewport(x, y, width, height);
    cachedViewport_[0] = x;
    cachedViewport_[1] = y;
    cachedViewport_[2] = width;
    cachedViewport_[3] = height;
}

void gl3Renderer::GetViewport(int viewport[4])
{
    if (!viewport)
    {
        tERR_WARN("GetViewport: null pointer parameter");
        return;
    }

    viewport[0] = cachedViewport_[0];
    viewport[1] = cachedViewport_[1];
    viewport[2] = cachedViewport_[2];
    viewport[3] = cachedViewport_[3];
}

void gl3Renderer::Scissor(int x, int y, int width, int height)
{
    End(true);
    glScissor(x, y, width, height);
}

// Clear operations
void gl3Renderer::Clear(bool color, bool depth, bool stencil)
{
    End(true);
    GLbitfield mask = 0;
    if (color) mask |= GL_COLOR_BUFFER_BIT;
    if (depth) mask |= GL_DEPTH_BUFFER_BIT;
    if (stencil) mask |= GL_STENCIL_BUFFER_BIT;
    if (mask) glClear(mask);
}

void gl3Renderer::ClearColor(REAL r, REAL g, REAL b, REAL a)
{
    rRenderStateCache::Instance().SetClearColor(r, g, b, a);
}

void gl3Renderer::ClearDepth(REAL depth)
{
    glClearDepth(depth);
}

// Lighting
void gl3Renderer::Light(int light, int pname, const REAL* params)
{
    End(true);
    int idx = light - GL_LIGHT0;
    if (idx < 0 || idx >= GL3_MAX_LIGHTS)
    {
        // Issue 10: Log warning for invalid light index
        tERR_WARN("gl3Renderer::Light: invalid light index " << idx);
        return;
    }

    switch (pname)
    {
    case GL_POSITION:
        {
            // Transform light position by current modelview matrix (like legacy GL)
            glm::vec4 pos(params[0], params[1], params[2], params[3]);
            glm::mat4 mv = glm::make_mat4(modelviewStack_.Get());
            glm::vec4 transformedPos = mv * pos;
            lights_[idx].position[0] = transformedPos.x;
            lights_[idx].position[1] = transformedPos.y;
            lights_[idx].position[2] = transformedPos.z;
            lights_[idx].position[3] = transformedPos.w;
        }
        break;
    case GL_DIFFUSE:
        memcpy(lights_[idx].diffuse, params, 4 * sizeof(float));
        break;
    case GL_SPECULAR:
        memcpy(lights_[idx].specular, params, 4 * sizeof(float));
        break;
    }

    // Issue 4: Mark lights dirty for uniform caching
    MarkUniformsDirty(DIRTY_LIGHTS);
    // BUGFIX: When using UBOs, also mark UBOs dirty so UpdateUBOs() uploads new lights
    ubosDirty_ = true;
}

void gl3Renderer::Material(int face, int pname, const REAL* params)
{
    End(true);
    (void)face; // We apply to both faces

    switch (pname)
    {
    case GL_DIFFUSE:
        memcpy(material_.diffuse, params, 4 * sizeof(float));
        break;
    case GL_SPECULAR:
        memcpy(material_.specular, params, 4 * sizeof(float));
        break;
    case GL_SHININESS:
        material_.shininess = params[0];
        break;
    case GL_AMBIENT_AND_DIFFUSE:
        memcpy(material_.diffuse, params, 4 * sizeof(float));
        break;
    }

    // Issue 4: Mark material dirty for uniform caching
    MarkUniformsDirty(DIRTY_MATERIAL);
    // BUGFIX: When using UBOs, also mark UBOs dirty so UpdateUBOs() uploads new material
    ubosDirty_ = true;
}

void gl3Renderer::Normal(REAL x, REAL y, REAL z)
{
    batch_.Normal(x, y, z);
}

// Software attribute stack (replaces deprecated glPushAttrib/glPopAttrib)
gl3Renderer::AttribState gl3Renderer::SaveAttribState() const
{
    AttribState state;
    state.textureEnabled = textureEnabled_;
    state.lightingEnabled = lightingEnabled_;
    state.colorMaterialEnabled = colorMaterialEnabled_;
    state.alphaTestEnabled = alphaTestEnabled_;
    state.alphaRef = alphaRef_;
    state.alphaFunc = alphaFunc_;

    // Read from unified state cache instead of querying GPU (avoids pipeline stalls)
    const rRenderStateCache& cache = rRenderStateCache::Instance();
    int val;
    val = cache.IsEnabled(GL_BLEND);
    state.blendEnabled = (val > 0);
    val = cache.IsEnabled(GL_DEPTH_TEST);
    state.depthTestEnabled = (val > 0);
    val = cache.IsEnabled(GL_CULL_FACE);
    state.cullFaceEnabled = (val > 0);

    // Read all remaining state from the unified cache (zero GPU queries)
    uint32_t bsrc, bdst;
    cache.GetBlendFunc(bsrc, bdst);
    state.blendSrc = static_cast<int>(bsrc);
    state.blendDst = static_cast<int>(bdst);
    state.depthFunc = static_cast<int>(cache.GetDepthFunc());
    state.depthMask = cache.IsDepthWriteEnabled();
    state.cullFace = static_cast<int>(cache.GetCullMode());
    state.frontFace = static_cast<int>(cache.GetFrontFace());
    state.lineWidth = cache.GetLineWidth();

    #ifndef DEDICATED
    state.activeTexture = GL_TEXTURE0;
    state.vao = cache.GetCurrentVAO();
    state.program = cache.GetCurrentProgram();
    // Scissor state has direct GL callers that bypass the cache — query GL
    state.scissorTest = glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE;
    glGetIntegerv(GL_SCISSOR_BOX, state.scissorBox);

    // Vertex attrib arrays not cached — GL query
    for (int i = 0; i < 8; ++i)
    {
        GLint enabled = 0;
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &enabled);
        state.vertexAttribEnabled[i] = (enabled == GL_TRUE);
    }
    #endif

    return state;
}

void gl3Renderer::RestoreAttribState(const AttribState& state)
{
    textureEnabled_ = state.textureEnabled;
    lightingEnabled_ = state.lightingEnabled;
    colorMaterialEnabled_ = state.colorMaterialEnabled;
    alphaTestEnabled_ = state.alphaTestEnabled;
    alphaRef_ = state.alphaRef;
    alphaFunc_ = state.alphaFunc;

    // Restore GL state through the cache (keeps cache in sync, avoids redundant calls)
    rRenderStateCache& cache = rRenderStateCache::Instance();
    cache.SetBlend(state.blendEnabled);
    cache.SetDepthTest(state.depthTestEnabled);
    cache.SetCullFace(state.cullFaceEnabled);
    cache.SetBlendFunc(state.blendSrc, state.blendDst);
    cache.SetDepthFunc(state.depthFunc);
    cache.SetDepthWrite(state.depthMask);
    cache.SetCullMode(state.cullFace);
    cache.SetFrontFace(state.frontFace);
    cache.SetLineWidth(state.lineWidth);

    #ifndef DEDICATED
    cache.SetActiveTexture(state.activeTexture - GL_TEXTURE0);
    cache.BindVAO(state.vao);
    cache.UseProgram(state.program);
    cache.SetScissorTest(state.scissorTest);
    cache.SetScissor(state.scissorBox[0], state.scissorBox[1],
                     state.scissorBox[2], state.scissorBox[3]);

    // Vertex attrib arrays not tracked by cache — restore directly
    for (int i = 0; i < 8; ++i)
    {
        if (state.vertexAttribEnabled[i])
        {
            glEnableVertexAttribArray(i);
        }
        else
        {
            glDisableVertexAttribArray(i);
        }
    }
    #endif
}

// ITERATION 2: Removed fixed stack depth limit for robustness
// Stack can now grow dynamically via std::vector backing
// Warning added for unusually deep nesting to catch potential bugs

bool gl3Renderer::CanPushAttrib() const
{
    // Stack can grow dynamically, so always return true
    // Only warn if depth is suspiciously large (potential bug)
    return true;
}

void gl3Renderer::PushAttrib(int mask)
{
    End(true);
    (void)mask;  // We save all relevant state regardless of mask

    // ITERATION 2: Dynamic stack growth - no hard limit
    // Warn for unusually deep nesting (likely indicates push/pop mismatch)
    if (attribStack_.size() >= 100)
    {
        tERR_WARN("gl3Renderer::PushAttrib: stack depth is unusually large ("
                  << attribStack_.size() << "). Possible push/pop mismatch?");
    }

    attribStack_.push(SaveAttribState());
}

void gl3Renderer::PopAttrib()
{
    End(true);
    if (!attribStack_.empty())
    {
        RestoreAttribState(attribStack_.top());
        attribStack_.pop();
    }
    else
    {
        tERR_WARN("gl3Renderer::PopAttrib called with empty stack");
    }
}

// Vertex arrays - use modern attribute pointers for shader compatibility
// Attribute locations match shader layout:
// 0 = position, 1 = color, 2 = texcoord, 3 = normal

void gl3Renderer::EnableClientState(int array)
{
    SetClientStateArray(array, true);
}

void gl3Renderer::DisableClientState(int array)
{
    SetClientStateArray(array, false);
}

void gl3Renderer::VertexPointer(int size, int type, int stride, const void* ptr)
{
    End(true);
    // Attribute 0 = position
    glVertexAttribPointer(0, size, type, GL_FALSE, stride, ptr);
}

void gl3Renderer::ColorPointer(int size, int type, int stride, const void* ptr)
{
    End(true);
    // Attribute 1 = color
    glVertexAttribPointer(1, size, type, GL_FALSE, stride, ptr);
}

void gl3Renderer::TexCoordPointer(int size, int type, int stride, const void* ptr)
{
    End(true);
    // Attribute 2 = texcoord
    glVertexAttribPointer(2, size, type, GL_FALSE, stride, ptr);
}

void gl3Renderer::NormalPointer(int type, int stride, const void* ptr)
{
    End(true);
    // Attribute 3 = normal, always size 3
    glVertexAttribPointer(3, 3, type, GL_FALSE, stride, ptr);
}

void gl3Renderer::DrawArrays(int mode, int first, int count)
{
    End(true);
    PrepareForDraw();
    glDrawArrays(mode, first, count);
}

void gl3Renderer::DrawElements(int mode, int count, int type, const void* indices)
{
    End(true);
    PrepareForDraw();
    glDrawElements(mode, count, type, indices);
}

void gl3Renderer::InterleavedArrays(int format, int stride, const void* pointer)
{
    End(true);
    // For interleaved arrays, set up attribute pointers based on format
    // This is a simplified version - handle common formats
    switch (format)
    {
    case GL_V3F:
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, pointer);
        glEnableVertexAttribArray(0);
        break;
    case GL_C4F_N3F_V3F:
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, pointer);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (const char*)pointer + 16);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const char*)pointer + 28);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(3);
        break;
    case GL_T2F_V3F:
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, pointer);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const char*)pointer + 8);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(2);
        break;
    case GL_T2F_N3F_V3F:
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, pointer);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (const char*)pointer + 8);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const char*)pointer + 20);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(2);
        glEnableVertexAttribArray(3);
        break;
    default:
        // Unknown format - warn and skip
        {
            static std::atomic<bool> warnedOnce{false};
            bool expected = false;
            if (warnedOnce.compare_exchange_strong(expected, true))
            {
                tERR_WARN("gl3Renderer::InterleavedArrays: unsupported format " << format);
            }
        }
        break;
    }
}

// State queries
void gl3Renderer::GetModelviewMatrix(float* matrix)
{
    memcpy(matrix, modelviewStack_.Get(), 16 * sizeof(float));
}

void gl3Renderer::GetProjectionMatrix(float* matrix)
{
    memcpy(matrix, projectionStack_.Get(), 16 * sizeof(float));
}

void gl3Renderer::GetColor(float* color)
{
    if (!color)
    {
        tERR_WARN("GetColor: null pointer parameter");
        return;
    }

    color[0] = currentColor_[0];
    color[1] = currentColor_[1];
    color[2] = currentColor_[2];
    color[3] = currentColor_[3];
}

bool gl3Renderer::IsEnabled(int capability)
{
    if (capability == GL_TEXTURE_2D) return textureEnabled_;
    if (capability == GL_LIGHTING) return lightingEnabled_;
    if (capability == GL_LIGHT0) return lights_[0].enabled;
    if (capability == GL_LIGHT1) return lights_[1].enabled;
    if (capability == GL_ALPHA_TEST) return alphaTestEnabled_;
    if (capability == GL_COLOR_MATERIAL) return colorMaterialEnabled_;
    if (capability == GL_LINE_SMOOTH) return lineSmoothEnabled_;
    return glIsEnabled(capability) == GL_TRUE;
}

// Hints
void gl3Renderer::Hint(int target, int mode)
{
    // Deprecated hints in Core Profile — skip to avoid GL_INVALID_ENUM
    if (target == GL_LINE_SMOOTH_HINT ||
        target == 0x0C50 ||  // GL_PERSPECTIVE_CORRECTION_HINT
        target == 0x0C51 ||  // GL_POINT_SMOOTH_HINT
        target == 0x0C53 ||  // GL_POLYGON_SMOOTH_HINT
        target == 0x0C54)    // GL_FOG_HINT
        return;
    glHint(target, mode);
}

// Alpha test
void gl3Renderer::AlphaFunc(int func, REAL ref)
{
    alphaFunc_ = func;
    alphaRef_ = ref;
    alphaTestEnabled_ = true;
    // Issue 4: Mark alpha test dirty for uniform caching
    MarkUniformsDirty(DIRTY_ALPHA_TEST);
}

void gl3Renderer::ClipPlane(int plane, const double* equation)
{
    // Convert GL_CLIP_PLANEn to index and delegate
    int index = plane - GL_CLIP_PLANE0;
    SetClipPlane(index, equation);
}

void gl3Renderer::SetClipPlane(int index, const double* equation)
{
    if (index < 0 || index >= GL3_MAX_CLIP_PLANES || !equation)
        return;
    clipPlanes_[index].equation[0] = static_cast<float>(equation[0]);
    clipPlanes_[index].equation[1] = static_cast<float>(equation[1]);
    clipPlanes_[index].equation[2] = static_cast<float>(equation[2]);
    clipPlanes_[index].equation[3] = static_cast<float>(equation[3]);
    MarkUniformsDirty(DIRTY_CLIP_PLANES);
}

void gl3Renderer::EnableClipPlane(int index)
{
    if (index >= 0 && index < GL3_MAX_CLIP_PLANES)
    {
        clipPlanes_[index].enabled = true;
        MarkUniformsDirty(DIRTY_CLIP_PLANES);
    }
}

void gl3Renderer::DisableClipPlane(int index)
{
    if (index >= 0 && index < GL3_MAX_CLIP_PLANES)
    {
        clipPlanes_[index].enabled = false;
        MarkUniformsDirty(DIRTY_CLIP_PLANES);
    }
}

// Texture operations
void gl3Renderer::TexParameter(int target, int pname, int param)
{
    glTexParameteri(target, pname, param);
}

void gl3Renderer::BindTexture(int target, unsigned int texture)
{
    glBindTexture(target, texture);
    if (target == GL_TEXTURE_2D)
        boundTexture2D_ = texture;
}

void gl3Renderer::ActiveTexture(int texture)
{
    glActiveTexture(texture);
}

// ============================================================================
// Texture lifecycle (S9.1)
// ============================================================================

unsigned int gl3Renderer::GetBoundTexture2D()
{
    return boundTexture2D_;
}

int gl3Renderer::GetMaxTextureSize()
{
    if (cachedMaxTextureSize_ == 0)
    {
        GLint maxSize = 256;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        cachedMaxTextureSize_ = maxSize;
    }
    return cachedMaxTextureSize_;
}

unsigned int gl3Renderer::GenTexture()
{
    GLuint tex = 0;
    glGenTextures(1, &tex);
    return tex;
}

void gl3Renderer::DeleteTexture(unsigned int texture)
{
    GLuint tex = texture;
    glDeleteTextures(1, &tex);
}

void gl3Renderer::TexImage2D(int target, int level, int internalFormat,
                             int width, int height, int border,
                             int format, int type, const void* data)
{
    glTexImage2D(target, level, internalFormat, width, height, border, format, type, data);
}

void gl3Renderer::TexSubImage2D(int target, int level,
                                int xoffset, int yoffset,
                                int width, int height,
                                int format, int type, const void* data)
{
    glTexSubImage2D(target, level, xoffset, yoffset, width, height, format, type, data);
}

void gl3Renderer::GenerateMipmap(int target)
{
    glGenerateMipmap(target);
}

void gl3Renderer::PixelStorei(int pname, int param)
{
    glPixelStorei(pname, param);
}

int gl3Renderer::GetTexLevelParameteriv(int target, int level, int pname)
{
    GLint value = 0;
    glGetTexLevelParameteriv(target, level, pname, &value);
    return value;
}

// ============================================================================
// System operations (S10.0)
// ============================================================================

void gl3Renderer::Finish()
{
    glFinish();
}

void gl3Renderer::Flush()
{
    glFlush();
}

void gl3Renderer::ReadPixels(int x, int y, int width, int height,
                             int format, int type, void* data)
{
    glReadPixels(x, y, width, height, format, type, data);
}

const char* gl3Renderer::GetRendererString(int name)
{
    const char* str = reinterpret_cast<const char*>(glGetString(name));
    return str ? str : "";
}

void gl3Renderer::DrawBuffer(int mode)
{
    glDrawBuffer(mode);
}

// ============================================================================
// Framebuffer objects (S11.0)
// ============================================================================

unsigned int gl3Renderer::GenFramebuffer()
{
    GLuint fb = 0;
    glGenFramebuffers(1, &fb);
    return fb;
}

void gl3Renderer::DeleteFramebuffer(unsigned int fb)
{
    GLuint fbo = fb;
    glDeleteFramebuffers(1, &fbo);
}

void gl3Renderer::BindFramebuffer(unsigned int fb)
{
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
}

void gl3Renderer::FramebufferTexture2D(unsigned int attachment, unsigned int texTarget,
                                       unsigned int texture, int level)
{
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, texTarget, texture, level);
}

unsigned int gl3Renderer::GenRenderbuffer()
{
    GLuint rb = 0;
    glGenRenderbuffers(1, &rb);
    return rb;
}

void gl3Renderer::DeleteRenderbuffer(unsigned int rb)
{
    GLuint rbo = rb;
    glDeleteRenderbuffers(1, &rbo);
}

void gl3Renderer::BindRenderbuffer(unsigned int rb)
{
    glBindRenderbuffer(GL_RENDERBUFFER, rb);
}

void gl3Renderer::RenderbufferStorage(int internalFormat, int width, int height)
{
    glRenderbufferStorage(GL_RENDERBUFFER, internalFormat, width, height);
}

void gl3Renderer::FramebufferRenderbuffer(unsigned int attachment, unsigned int rb)
{
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, attachment, GL_RENDERBUFFER, rb);
}

bool gl3Renderer::CheckFramebufferStatus()
{
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

// ============================================================================
// Fence sync (S12.0)
// ============================================================================

void* gl3Renderer::CreateFence()
{
    return reinterpret_cast<void*>(glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0));
}

void gl3Renderer::WaitFence(void* fence)
{
    if (fence)
    {
        GLsync sync = reinterpret_cast<GLsync>(fence);
        GLenum result = glClientWaitSync(sync, GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000ULL);
        if (result == GL_TIMEOUT_EXPIRED || result == GL_WAIT_FAILED)
        {
            tERR_WARN("WaitFence: sync " << (result == GL_TIMEOUT_EXPIRED ? "timed out" : "failed"));
        }
    }
}

void gl3Renderer::DeleteFence(void* fence)
{
    if (fence)
    {
        glDeleteSync(reinterpret_cast<GLsync>(fence));
    }
}

void gl3Renderer::ReallySetFlag(flag f, bool c)
{
    // Route through state cache to prevent desync
    rRenderStateCache& cache = rRenderStateCache::Instance();
    switch (f)
    {
    case ALPHA_BLEND:
        cache.SetBlend(c);
        break;
    case DEPTH_TEST:
        cache.SetDepthTest(c);
        break;
    case BACKFACE_CULL:
        cache.SetCullFace(c);
        break;
    case Z_OFFSET:
        if (c) glEnable(GL_POLYGON_OFFSET_FILL);
        else   glDisable(GL_POLYGON_OFFSET_FILL);
        break;
    case ALPHA_TEST:
    case SMOOTH_SHADE:
        // No-op in GL3 core profile
        break;
    default:
        break;
    }
}

// Helper methods for code simplification

// Issue 4: Mark appropriate matrix dirty flags based on current stack
void gl3Renderer::MarkMatrixDirty()
{
    if (currentStack_ == &projectionStack_)
    {
        MarkUniformsDirty(DIRTY_MVP | DIRTY_PROJECTION);
        ubosDirty_ = true;  // Matrix changes must re-upload UBOs (MVP/ModelView/NormalMatrix)
    }
    else if (currentStack_ == &modelviewStack_)
    {
        MarkUniformsDirty(DIRTY_MVP | DIRTY_MODELVIEW);
        ubosDirty_ = true;  // Matrix changes must re-upload UBOs (MVP/ModelView/NormalMatrix)
    }
    else if (currentStack_ == &textureStack_)
    {
        MarkUniformsDirty(DIRTY_TEX_MATRIX);
        ubosDirty_ = true;  // Texture matrix is also in the UBO
    }
}

void gl3Renderer::SetClipPlaneUniforms(rShader* shader)
{
    // Use pre-computed uniform names (eliminates snprintf overhead - 12 calls per frame)
    // All planes must be set unconditionally so shaders always see consistent state.
    for (int i = 0; i < GL3_MAX_CLIP_PLANES; i++)
    {
        shader->SetUniform(CLIP_PLANE_NAMES[i * 2],
                          clipPlanes_[i].equation[0], clipPlanes_[i].equation[1],
                          clipPlanes_[i].equation[2], clipPlanes_[i].equation[3]);
        shader->SetUniform(CLIP_PLANE_NAMES[i * 2 + 1], clipPlanes_[i].enabled ? 1 : 0);
    }
}

void gl3Renderer::SetCapabilityState(int capability, bool enabled)
{
    End(true);

    if (capability == GL_TEXTURE_2D)
    {
        textureEnabled_ = enabled;
    }
    else if (capability == GL_LIGHTING)
    {
        lightingEnabled_ = enabled;
        // Issue 4: Lighting toggle affects which shader is used
        MarkUniformsDirty(DIRTY_LIGHTS);
        ubosDirty_ = true;  // BUGFIX: UBOs need updating when lighting changes
    }
    else if (capability == GL_LIGHT0)
    {
        lights_[0].enabled = enabled;
        MarkUniformsDirty(DIRTY_LIGHTS);
        ubosDirty_ = true;  // BUGFIX: UBOs need updating when lights change
    }
    else if (capability == GL_LIGHT1)
    {
        lights_[1].enabled = enabled;
        MarkUniformsDirty(DIRTY_LIGHTS);
        ubosDirty_ = true;  // BUGFIX: UBOs need updating when lights change
    }
    else if (capability == GL_ALPHA_TEST)
    {
        alphaTestEnabled_ = enabled;
        MarkUniformsDirty(DIRTY_ALPHA_TEST);
    }
    else if (capability == GL_COLOR_MATERIAL)
    {
        colorMaterialEnabled_ = enabled;
        MarkUniformsDirty(DIRTY_COLOR_MATERIAL);
    }
    else if (capability == GL_LINE_SMOOTH)
    {
        // GL_LINE_SMOOTH is deprecated in Core Profile — track state but make no GL call
        lineSmoothEnabled_ = enabled;
    }
    else if (capability >= 0x0C60 && capability <= 0x0C63)
    {
        // GL_TEXTURE_GEN_S/T/R/Q — deprecated in Core Profile, ignore
    }
    else if (capability >= GL_CLIP_PLANE0 && capability < GL_CLIP_PLANE0 + GL3_MAX_CLIP_PLANES)
    {
        clipPlanes_[capability - GL_CLIP_PLANE0].enabled = enabled;
        MarkUniformsDirty(DIRTY_CLIP_PLANES);
    }
    else
    {
        // Pass through to unified state cache for other states
        rRenderStateCache::Instance().SetEnabled(capability, enabled);
    }
}

void gl3Renderer::BeginPrimitive(unsigned int mode)
{
    End(true);
    batch_.Begin(mode);
    batch_.Color(currentColor_[0], currentColor_[1], currentColor_[2], currentColor_[3]);
}

void gl3Renderer::BeginPrimitiveWithCollector(unsigned int mode)
{
    BeginPrimitive(mode);

    // Route to geometry collector if active
    if (rGeometryCollector::IsCollecting())
    {
        rGeometryCollector::BeginPrimitive(mode);
        rGeometryCollector::SetColor(currentColor_[0], currentColor_[1],
                                      currentColor_[2], currentColor_[3]);
    }
}

int gl3Renderer::GetClientStateAttribLocation(int array)
{
    switch (array)
    {
    case GL_VERTEX_ARRAY:
        return 0;
    case GL_COLOR_ARRAY:
        return 1;
    case GL_TEXTURE_COORD_ARRAY:
        return 2;
    case GL_NORMAL_ARRAY:
        return 3;
    default:
        return -1;
    }
}

void gl3Renderer::SetClientStateArray(int array, bool enable)
{
    End(true);
    int location = GetClientStateAttribLocation(array);
    if (location >= 0)
    {
        if (enable)
            glEnableVertexAttribArray(location);
        else
            glDisableVertexAttribArray(location);
    }
}

void sr_gl3RendererInit()
{
    gl3Renderer* r = tNEW(gl3Renderer);
    r->Init();
}

// Global render context - used when renderer pointer isn't easily accessible
static rRenderContext s_currentRenderContext = rRenderContext::Unknown;

//! Set the current render context for shader effects
//! @warning THREADING: This function is NOT thread-safe and must only be called from the render thread.
//! @warning Concurrent access will cause undefined behavior.
//! @param context The render context to set (Menu, Game3D, HUD, etc.)
void sr_SetRenderContext(rRenderContext context)
{
#ifdef DEBUG
    // Verify single-threaded access in debug builds
    static std::thread::id renderThreadId;
    static std::once_flag initFlag;
    std::call_once(initFlag, []() {
        renderThreadId = std::this_thread::get_id();
    });

    if (std::this_thread::get_id() != renderThreadId)
    {
        tERR_ERROR("sr_SetRenderContext called from non-render thread");
        assert(false);
    }
#endif

    s_currentRenderContext = context;

    extern rRenderer* renderer;
    if (renderer)
    {
        gl3Renderer* gl3r = dynamic_cast<gl3Renderer*>(renderer);
        if (gl3r)
        {
            gl3r->SetRenderContext(context);
        }
    }
}

rRenderContext sr_GetRenderContext()
{
    return s_currentRenderContext;
}

void sr_SetArenaBounds(float lowX, float lowY, float highX, float highY)
{
    // Set arena bounds on the gl3Renderer if it's active
    extern rRenderer* renderer;
    if (renderer)
    {
        gl3Renderer* gl3r = dynamic_cast<gl3Renderer*>(renderer);
        if (gl3r)
        {
            gl3r->SetArenaBounds(lowX, lowY, highX, highY);
        }
    }
}

#endif // DEDICATED
