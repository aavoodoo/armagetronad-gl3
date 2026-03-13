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

#include "rCycleRenderer.h"

#ifndef DEDICATED

#include "rRender.h"
#include "rGL.h"
#include "tConfiguration.h"

#include <vector>

//=============================================================================
// Configuration
//=============================================================================

bool sr_useBatchedCycles = false;
static tSettingItem<bool> conf_useBatchedCycles("USE_BATCHED_CYCLES", sr_useBatchedCycles);

//=============================================================================
// Statistics
//=============================================================================

namespace
{

struct CycleStats
{
    size_t cyclesSubmitted;
    size_t cyclesRendered;
    size_t drawCalls;

    CycleStats() : cyclesSubmitted(0), cyclesRendered(0), drawCalls(0) {}

    void Reset()
    {
        cyclesSubmitted = 0;
        cyclesRendered = 0;
        drawCalls = 0;
    }
};

CycleStats sg_cycleStats;

// Collected cycle instances for batched rendering
std::vector<rCycleInstance> sg_cycleInstances;
bool sg_cycleRenderingActive = false;

} // anonymous namespace

//=============================================================================
// Lighting setup
//=============================================================================

void rSetupCycleLighting()
{
    // Guard against null renderer (dedicated server or uninitialized state)
    if (!renderer)
        return;

    // Standard cycle lighting: two directional lights
    // Light A: Reddish, from upper-right-front
    static GLfloat lightAPos[4] = { 320.0f, 240.0f, 200.0f, 0.0f }; // w=0 for directional
    static GLfloat lightADiffuse[4] = { 1.0f, 0.7f, 0.7f, 1.0f };
    static GLfloat lightASpecular[4] = { 1.0f, 0.7f, 0.7f, 1.0f };

    // Light B: Bluish, from lower-left-back
    static GLfloat lightBPos[4] = { -240.0f, -100.0f, 200.0f, 0.0f };
    static GLfloat lightBDiffuse[4] = { 0.7f, 0.7f, 1.0f, 1.0f };
    static GLfloat lightBSpecular[4] = { 0.7f, 0.7f, 1.0f, 1.0f };

    // Set light A (GL_LIGHT0)
    RenderLight(GL_LIGHT0, GL_POSITION, lightAPos);
    RenderLight(GL_LIGHT0, GL_DIFFUSE, lightADiffuse);
    RenderLight(GL_LIGHT0, GL_SPECULAR, lightASpecular);

    // Set light B (GL_LIGHT1)
    RenderLight(GL_LIGHT1, GL_POSITION, lightBPos);
    RenderLight(GL_LIGHT1, GL_DIFFUSE, lightBDiffuse);
    RenderLight(GL_LIGHT1, GL_SPECULAR, lightBSpecular);
}

void rSetupCycleMaterial()
{
    // Guard against null renderer (dedicated server or uninitialized state)
    if (!renderer)
        return;

    // White material for proper texture color blending
    static GLfloat matDiffuse[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    static GLfloat matSpecular[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

    RenderMaterial(GL_FRONT_AND_BACK, GL_DIFFUSE, matDiffuse);
    RenderMaterial(GL_FRONT_AND_BACK, GL_SPECULAR, matSpecular);
}

//=============================================================================
// Cycle instance collection
//=============================================================================

void rBeginCycleRendering()
{
    sg_cycleRenderingActive = true;
    sg_cycleInstances.clear();
    sg_cycleInstances.reserve(16); // Typical max players

    // Set up lighting once for all cycles
    rSetupCycleLighting();
    rSetupCycleMaterial();
}

void rEndCycleRendering()
{
    sg_cycleRenderingActive = false;

    if (!sr_useBatchedCycles)
    {
        // Legacy rendering - cycles rendered themselves
        return;
    }

    // Future: Instanced rendering would happen here
    // For now, the instances are collected but not rendered via this path
    // Each cycle still renders itself via the legacy path

    // Update statistics
    sg_cycleStats.cyclesRendered = sg_cycleInstances.size();
}

void rSubmitCycleInstance(const rCycleInstance& instance)
{
    if (!sr_useBatchedCycles || !sg_cycleRenderingActive)
    {
        return;
    }

    sg_cycleInstances.push_back(instance);
    sg_cycleStats.cyclesSubmitted++;
}

//=============================================================================
// Statistics
//=============================================================================

rCycleRenderStats rGetCycleRenderStats()
{
    rCycleRenderStats stats;
    stats.cyclesSubmitted = sg_cycleStats.cyclesSubmitted;
    stats.cyclesRendered = sg_cycleStats.cyclesRendered;
    stats.drawCalls = sg_cycleStats.drawCalls;
    return stats;
}

//=============================================================================
// Frame lifecycle
//=============================================================================

void rCycleRendererBeginFrame()
{
    sg_cycleStats.Reset();
    sg_cycleInstances.clear();
    sg_cycleRenderingActive = false;
}

#else // DEDICATED

// Stub implementations for dedicated server

bool sr_useBatchedCycles = false;

void rSetupCycleLighting() {}
void rSetupCycleMaterial() {}
void rBeginCycleRendering() {}
void rEndCycleRendering() {}
void rSubmitCycleInstance(const rCycleInstance&) {}
rCycleRenderStats rGetCycleRenderStats()
{
    rCycleRenderStats stats = {0, 0, 0};
    return stats;
}
void rCycleRendererBeginFrame() {}

#endif // DEDICATED
