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
#endif

#include <algorithm>
#include <cstring>

//=============================================================================
// Phase configuration
//=============================================================================

static const rPhaseConfig s_phaseConfigs[] = {
    // Sky: no depth, background
    {false, false, false, false, "Sky"},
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

    // Clear depth if needed (no caching for glClear)
    if (config.clearDepth)
    {
        glClear(GL_DEPTH_BUFFER_BIT);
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
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(state.textureId));
    }
    else
    {
        glBindTexture(GL_TEXTURE_2D, 0);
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

    // Build sorted bucket list if needed
    if (phaseData.sortedBuckets.empty())
    {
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
    }

    if (phaseData.sortedBuckets.empty())
    {
        return;
    }

    // Apply phase state
    ApplyPhaseState(phase);

    // Render all buckets
    for (rRenderBucket* bucket : phaseData.sortedBuckets)
    {
        // Apply render state
        ApplyRenderState(bucket->GetState());

        // Upload geometry
        bucket->Upload();

        // Render triangles
        if (bucket->GetTriangleVertexCount() > 0)
        {
            bucket->RenderTriangles();
            frameStats_.totalDrawCalls++;
            frameStats_.totalTriangles += bucket->GetTriangleCount();
            frameStats_.totalVertices += bucket->GetTriangleVertexCount();
        }

        // Render lines
        if (bucket->GetLineVertexCount() > 0)
        {
            bucket->RenderLines();
            frameStats_.totalDrawCalls++;
            frameStats_.totalLines += bucket->GetLineCount();
            frameStats_.totalVertices += bucket->GetLineVertexCount();
        }
    }

    frameStats_.totalBuckets += phaseData.sortedBuckets.size();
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
