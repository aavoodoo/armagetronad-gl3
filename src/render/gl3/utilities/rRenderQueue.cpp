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

#include "rRenderQueue.h"

#ifndef DEDICATED
#include "rGL.h"
#include "rRenderStateCache.h"  // ITERATION 14: State cache consolidation
#include "rRenderState.h"        // For state invalidation
#include "rRender.h"              // For rRenderer
#include "rScreen.h"              // For sr_screenWidth/Height
#endif

#include <algorithm>
#include <cstring>

//=============================================================================
// Utility: viewport remapping
//=============================================================================

void rRemapVerticesToFullscreen(rVertex20* verts, size_t count)
{
#ifndef DEDICATED
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    float fx = float(vp[0]) / sr_screenWidth;
    float fy = float(vp[1]) / sr_screenHeight;
    float fw = float(vp[2]) / sr_screenWidth;
    float fh = float(vp[3]) / sr_screenHeight;
    for (size_t i = 0; i < count; ++i)
    {
        verts[i].position[0] = (fx + (verts[i].position[0] + 1.0f) * 0.5f * fw) * 2.0f - 1.0f;
        verts[i].position[1] = (fy + (verts[i].position[1] + 1.0f) * 0.5f * fh) * 2.0f - 1.0f;
    }
#endif
}

//=============================================================================
// Phase configuration
//=============================================================================

static const rPhaseConfig s_phaseConfigs[] = {
    // Sky: no depth, blend enabled (floor needs alpha blend for mirror compositing)
    {false, false, true, false, "Sky"},
    // OpaqueStatic: depth on, write on
    {true, true, false, true, "OpaqueStatic"},
    // OpaqueDynamic: depth on, write on
    {true, true, false, false, "OpaqueDynamic"},
    // Transparent: depth test on, write off, blend on
    {true, false, true, false, "Transparent"},
    // Effects: depth test on, write off, blend on (additive)
    {true, false, true, false, "Effects"},
    // HUD: no depth, blend on
    {false, false, true, false, "HUD"},
};

static_assert(sizeof(s_phaseConfigs) / sizeof(s_phaseConfigs[0]) ==
                  static_cast<size_t>(rRenderPhase::COUNT),
              "Phase config count mismatch");

const char* rRenderPhaseName(rRenderPhase phase)
{
    return s_phaseConfigs[static_cast<size_t>(phase)].name;
}

const rPhaseConfig& rGetPhaseConfig(rRenderPhase phase)
{
    return s_phaseConfigs[static_cast<size_t>(phase)];
}

//=============================================================================
// rRenderQueue implementation
//=============================================================================

rRenderQueue& rRenderQueue::Instance()
{
    static rRenderQueue instance;
    return instance;
}

rRenderQueue::rRenderQueue()
    : stateInitialized_(false)
    , currentPhase_(rRenderPhase::Sky)
{
    std::memset(&frameStats_, 0, sizeof(frameStats_));
}

rRenderQueue::~rRenderQueue()
{
    ReleaseGPU();
}

void rRenderQueue::BeginFrame()
{
    // Clear all buckets
    for (size_t i = 0; i < static_cast<size_t>(rRenderPhase::COUNT); ++i)
    {
        for (auto& pair : phases_[i].buckets)
        {
            pair.second->Clear();
        }
        phases_[i].sortedBuckets.clear();
    }

    stateInitialized_ = false;
    std::memset(&frameStats_, 0, sizeof(frameStats_));
}

rRenderBucket* rRenderQueue::GetBucket(rRenderPhase phase, const rRenderStateKey& state)
{
    auto& phaseData = phases_[static_cast<size_t>(phase)];
    auto it = phaseData.buckets.find(state);

    if (it != phaseData.buckets.end())
    {
        return it->second.get();
    }

    // Create new bucket (C++11 compatible - no make_unique)
    std::unique_ptr<rRenderBucket> bucket(new rRenderBucket(state));
    rRenderBucket* ptr = bucket.get();
    phaseData.buckets[state] = std::move(bucket);
    return ptr;
}

void rRenderQueue::Submit(rRenderPhase phase, const rRenderStateKey& state,
                          const rVertex20* vertices, size_t count)
{
    if (count == 0)
        return;

    rRenderBucket* bucket = GetBucket(phase, state);
    bucket->AddTriangles(vertices, count);
}

void rRenderQueue::SubmitQuad(rRenderPhase phase, const rRenderStateKey& state,
                              const rVertex20& v0, const rVertex20& v1, const rVertex20& v2,
                              const rVertex20& v3)
{
    rRenderBucket* bucket = GetBucket(phase, state);
    bucket->AddQuad(v0, v1, v2, v3);
}

void rRenderQueue::SubmitTriangleFan(rRenderPhase phase, const rRenderStateKey& state,
                                     const rVertex20* vertices, size_t count)
{
    if (count < 3)
        return;

    rRenderBucket* bucket = GetBucket(phase, state);
    bucket->AddTriangleFan(vertices, count);
}

void rRenderQueue::SubmitLines(rRenderPhase phase, const rRenderStateKey& state,
                               const rVertex20* vertices, size_t count)
{
    if (count == 0)
        return;

    rRenderBucket* bucket = GetBucket(phase, state);
    bucket->AddLines(vertices, count);
}

void rRenderQueue::SubmitLineStrip(rRenderPhase phase, const rRenderStateKey& state,
                                   const rVertex20* vertices, size_t count)
{
    if (count < 2)
        return;

    rRenderBucket* bucket = GetBucket(phase, state);
    bucket->AddLineStrip(vertices, count);
}

void rRenderQueue::ApplyPhaseState(rRenderPhase phase)
{
#ifndef DEDICATED
    const rPhaseConfig& config = rGetPhaseConfig(phase);

    // ITERATION 14: Use state cache instead of direct GL calls
    rRenderStateCache& cache = rRenderStateCache::Instance();

    // Depth test
    cache.SetDepthTest(config.depthTest);

    // Depth write
    cache.SetDepthWrite(config.depthWrite);

    // Blending
    cache.SetBlend(config.blend);

    // Disable face culling for batch rendering (floor needs both sides visible)
    // Immediate mode rendering doesn't use culling for these phases
    if (phase == rRenderPhase::OpaqueStatic || phase == rRenderPhase::Sky)
    {
        cache.SetCullFace(false);
    }

    // Clear depth if needed (no caching for glClear)
    if (config.clearDepth)
    {
        glClear(GL_DEPTH_BUFFER_BIT);
    }

    // HUD phase always uses fullscreen viewport and identity matrices (NDC -1..1).
    // During gameplay, glViewport is set to the camera's sub-region by rViewport::Select().
    // Per-frame tasks (console, cockpit) render to the full screen, so we must
    // reset the viewport and matrices before executing HUD geometry.
    if (phase == rRenderPhase::HUD)
    {
        glViewport(0, 0, sr_screenWidth, sr_screenHeight);
        ModelMatrix();
        IdentityMatrix();
        ProjMatrix();
        IdentityMatrix();
    }

    currentPhase_ = phase;
#endif
}

void rRenderQueue::ApplyRenderState(const rRenderStateKey& state)
{
#ifndef DEDICATED
    // Skip if state unchanged
    if (stateInitialized_ && state == currentState_)
    {
        return;
    }

    // ITERATION 14: Use state cache for blend function
    rRenderStateCache& cache = rRenderStateCache::Instance();

    // Texture
    if (state.flags & rRenderStateKey::UseTexture)
    {
        // CRITICAL: Must activate texture unit 0 BEFORE binding
        // Otherwise texture may be bound to wrong unit
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(state.textureId));
        sr_SetTextureEnabled(true);  // Tell shader to sample texture
    }
    else
    {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);
        sr_SetTextureEnabled(false);
    }

    // Blend function based on blend mode (use state cache)
    switch (state.blendMode)
    {
    case rBlendMode::Opaque:
        cache.SetBlendFunc(GL_ONE, GL_ZERO);
        break;
    case rBlendMode::Alpha:
        cache.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case rBlendMode::Additive:
        cache.SetBlendFunc(GL_SRC_ALPHA, GL_ONE);
        // GL_LEQUAL allows additive overdraw at the same depth as the base pass.
        // Only effective when the phase has depth test enabled (e.g. OpaqueStatic).
        cache.SetDepthFunc(GL_LEQUAL);
        break;
    case rBlendMode::Multiply:
        cache.SetBlendFunc(GL_DST_COLOR, GL_ZERO);
        break;
    case rBlendMode::PremultipliedAlpha:
        cache.SetBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        break;
    }

    currentState_ = state;
    stateInitialized_ = true;
    frameStats_.stateChanges++;
#endif
}

void rRenderQueue::ExecutePhase(rRenderPhase phase)
{
#ifndef DEDICATED
    auto& phaseData = phases_[static_cast<size_t>(phase)];

    // ALWAYS rebuild sorted bucket list - ExecutePhase may be called multiple times per frame
    // (e.g., menu background floor, then logo, each calling ExecutePhase separately)
    phaseData.sortedBuckets.clear();
    for (auto& pair : phaseData.buckets)
    {
        if (!pair.second->IsEmpty())
        {
            phaseData.sortedBuckets.push_back(pair.second.get());
        }
    }

    // Sort by state key (opaque first, then by texture)
    std::sort(phaseData.sortedBuckets.begin(), phaseData.sortedBuckets.end(),
              [](const rRenderBucket* a, const rRenderBucket* b) {
                  return a->GetState() < b->GetState();
              });

    if (phaseData.sortedBuckets.empty())
    {
        return;
    }

    // Apply phase state
    ApplyPhaseState(phase);

    // Render all buckets
    for (rRenderBucket* bucket : phaseData.sortedBuckets)
    {
        // Apply render state (textures, blending)
        ApplyRenderState(bucket->GetState());

        // Upload geometry
        bucket->Upload();

        // Render triangles (sr_PrepareForVBODraw called inside)
        if (bucket->GetTriangleVertexCount() > 0)
        {
            bucket->RenderTriangles();
            frameStats_.totalDrawCalls++;
            frameStats_.totalTriangles += bucket->GetTriangleCount();
            frameStats_.totalVertices += bucket->GetTriangleVertexCount();
        }

        // Render lines (sr_PrepareForVBODraw called inside)
        if (bucket->GetLineVertexCount() > 0)
        {
            bucket->RenderLines();
            frameStats_.totalDrawCalls++;
            frameStats_.totalLines += bucket->GetLineCount();
            frameStats_.totalVertices += bucket->GetLineVertexCount();
        }

        // Clear bucket after rendering to prevent re-rendering on next ExecutePhase call
        bucket->Clear();
    }

    frameStats_.totalBuckets += phaseData.sortedBuckets.size();

    // Restore state after phase rendering (match original zone rendering cleanup)
    rRenderStateCache& cache = rRenderStateCache::Instance();

    // Restore depth write to true (zones disable it for transparency)
    cache.SetDepthWrite(true);

    // Restore depth func to standard (additive blend sets GL_LEQUAL)
    cache.SetDepthFunc(GL_LESS);

    // Restore blend func to standard alpha blending (zones may use additive)
    cache.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Restore face culling to off — rRenderStateCache and rRenderState are separate
    // caches; RenderEnableState(CullFace) updates rRenderState but not rRenderStateCache,
    // so we must explicitly re-sync here to prevent stale cullFaceEnabled_ state.
    cache.SetCullFace(false);

    // Invalidate render state cache after rendering (like walls do)
    rRenderState::Get().Invalidate();

    // CRITICAL: Invalidate shader uniform cache after bucket rendering
    // The bucket renderer sets uniforms (uUseTexture, uUseLighting, uUseVertexColor)
    // directly via shader->SetUniform() AFTER PrepareForDraw(), which bypasses the
    // gl3Renderer's uniform cache. Without this invalidation, subsequent immediate
    // mode rendering may skip setting uniforms.
    // NOTE: This does NOT reset lastShader_ or shadersLoaded_, only the per-batch caches
    sr_InvalidateShaderState();
#endif
}

void rRenderQueue::Execute()
{
    for (size_t i = 0; i < static_cast<size_t>(rRenderPhase::COUNT); ++i)
    {
        ExecutePhase(static_cast<rRenderPhase>(i));
    }
}

rRenderQueue::PhaseStats rRenderQueue::GetPhaseStats(rRenderPhase phase) const
{
    PhaseStats stats = {};
    const auto& phaseData = phases_[static_cast<size_t>(phase)];

    for (const auto& pair : phaseData.buckets)
    {
        if (!pair.second->IsEmpty())
        {
            stats.bucketCount++;
            stats.triangleCount += pair.second->GetTriangleCount();
            stats.lineCount += pair.second->GetLineCount();
            stats.vertexCount +=
                pair.second->GetTriangleVertexCount() + pair.second->GetLineVertexCount();

            // Each non-empty primitive type = 1 draw call
            if (pair.second->GetTriangleVertexCount() > 0)
                stats.drawCalls++;
            if (pair.second->GetLineVertexCount() > 0)
                stats.drawCalls++;
        }
    }

    return stats;
}

rRenderQueue::FrameStats rRenderQueue::GetFrameStats() const
{
    return frameStats_;
}

bool rRenderQueue::IsEmpty() const
{
    for (size_t i = 0; i < static_cast<size_t>(rRenderPhase::COUNT); ++i)
    {
        for (const auto& pair : phases_[i].buckets)
        {
            if (!pair.second->IsEmpty())
            {
                return false;
            }
        }
    }
    return true;
}

void rRenderQueue::ReleaseGPU()
{
    for (size_t i = 0; i < static_cast<size_t>(rRenderPhase::COUNT); ++i)
    {
        for (auto& pair : phases_[i].buckets)
        {
            pair.second->ReleaseGPU();
        }
    }
}
