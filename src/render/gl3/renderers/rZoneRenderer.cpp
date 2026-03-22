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

#include "rZoneRenderer.h"

#ifndef DEDICATED

#include "rRenderQueue.h"
#include "rVertex.h"
#include "tConfiguration.h"

#include <cmath>
#include <vector>

//=============================================================================
// Configuration
//=============================================================================

bool sr_useBatchedZones = false;
static tSettingItem<bool> conf_useBatchedZones("USE_BATCHED_ZONES", sr_useBatchedZones);

//=============================================================================
// Statistics tracking
//=============================================================================

namespace
{

struct ZoneStats
{
    size_t zonesSubmitted;
    size_t verticesGenerated;
    size_t trianglesGenerated;

    ZoneStats() : zonesSubmitted(0), verticesGenerated(0), trianglesGenerated(0) {}

    void Reset()
    {
        zonesSubmitted = 0;
        verticesGenerated = 0;
        trianglesGenerated = 0;
    }
};

ZoneStats sg_zoneStats;

} // anonymous namespace

//=============================================================================
// Helper functions
//=============================================================================

namespace
{

//! Generate circular zone geometry as triangles (for filled mode).
//! Creates quads around the circumference connecting bottom to top.
//! @return Number of vertices generated
size_t GenerateCircularZoneQuads(std::vector<rVertex20>& vertices, float posX, float posY,
                                  float radius, float bottom, float top, float rotationAngle,
                                  float r, float g, float b, float a, int segments)
{
    // Convert color to bytes
    uint8_t rb = static_cast<uint8_t>(r * 255.0f);
    uint8_t gb = static_cast<uint8_t>(g * 255.0f);
    uint8_t bb = static_cast<uint8_t>(b * 255.0f);
    uint8_t ab = static_cast<uint8_t>(a * 255.0f);

    float angleStep = 2.0f * 3.14159265358979f / segments;
    size_t startIdx = vertices.size();

    for (int i = 0; i < segments; ++i)
    {
        float angle1 = rotationAngle + i * angleStep;
        float angle2 = rotationAngle + (i + 1) * angleStep;

        float cos1 = std::cos(angle1);
        float sin1 = std::sin(angle1);
        float cos2 = std::cos(angle2);
        float sin2 = std::sin(angle2);

        // Calculate positions
        float x1 = posX + radius * cos1;
        float y1 = posY + radius * sin1;
        float x2 = posX + radius * cos2;
        float y2 = posY + radius * sin2;

        // Create quad as two triangles
        // Triangle 1: bottom-left, top-left, top-right
        rVertex20 v0, v1, v2;
        v0.SetPosition(x1, y1, bottom);
        v0.SetColor(rb, gb, bb, ab);
        v1.SetPosition(x1, y1, top);
        v1.SetColor(rb, gb, bb, ab);
        v2.SetPosition(x2, y2, top);
        v2.SetColor(rb, gb, bb, ab);

        vertices.push_back(v0);
        vertices.push_back(v1);
        vertices.push_back(v2);

        // Triangle 2: bottom-left, top-right, bottom-right
        rVertex20 v3, v4, v5;
        v3.SetPosition(x1, y1, bottom);
        v3.SetColor(rb, gb, bb, ab);
        v4.SetPosition(x2, y2, top);
        v4.SetColor(rb, gb, bb, ab);
        v5.SetPosition(x2, y2, bottom);
        v5.SetColor(rb, gb, bb, ab);

        vertices.push_back(v3);
        vertices.push_back(v4);
        vertices.push_back(v5);
    }

    return vertices.size() - startIdx;
}

//! Generate circular zone wireframe as lines.
//! Creates lines for top and bottom edges plus vertical edges.
//! @return Number of vertices generated
size_t GenerateCircularZoneLines(std::vector<rVertex20>& vertices, float posX, float posY,
                                  float radius, float bottom, float top, float rotationAngle,
                                  float r, float g, float b, float a, int segments)
{
    // Convert color to bytes
    uint8_t rb = static_cast<uint8_t>(r * 255.0f);
    uint8_t gb = static_cast<uint8_t>(g * 255.0f);
    uint8_t bb = static_cast<uint8_t>(b * 255.0f);
    uint8_t ab = static_cast<uint8_t>(a * 255.0f);

    float angleStep = 2.0f * 3.14159265358979f / segments;
    size_t startIdx = vertices.size();

    for (int i = 0; i < segments; ++i)
    {
        float angle1 = rotationAngle + i * angleStep;
        float angle2 = rotationAngle + (i + 1) * angleStep;

        float cos1 = std::cos(angle1);
        float sin1 = std::sin(angle1);
        float cos2 = std::cos(angle2);
        float sin2 = std::sin(angle2);

        float x1 = posX + radius * cos1;
        float y1 = posY + radius * sin1;
        float x2 = posX + radius * cos2;
        float y2 = posY + radius * sin2;

        // Top edge
        rVertex20 topA, topB;
        topA.SetPosition(x1, y1, top);
        topA.SetColor(rb, gb, bb, ab);
        topB.SetPosition(x2, y2, top);
        topB.SetColor(rb, gb, bb, ab);
        vertices.push_back(topA);
        vertices.push_back(topB);

        // Bottom edge
        rVertex20 botA, botB;
        botA.SetPosition(x1, y1, bottom);
        botA.SetColor(rb, gb, bb, ab);
        botB.SetPosition(x2, y2, bottom);
        botB.SetColor(rb, gb, bb, ab);
        vertices.push_back(botA);
        vertices.push_back(botB);

        // Vertical edge (one per segment)
        rVertex20 vertA, vertB;
        vertA.SetPosition(x1, y1, bottom);
        vertA.SetColor(rb, gb, bb, ab);
        vertB.SetPosition(x1, y1, top);
        vertB.SetColor(rb, gb, bb, ab);
        vertices.push_back(vertA);
        vertices.push_back(vertB);
    }

    return vertices.size() - startIdx;
}

//! Generate zone floor disc as triangle fan converted to triangles.
//! @return Number of vertices generated
size_t GenerateZoneFloorDisc(std::vector<rVertex20>& vertices, float posX, float posY,
                              float radius, float rotationAngle, float r, float g, float b,
                              float a, int segments)
{
    // Convert color to bytes
    uint8_t rb = static_cast<uint8_t>(r * 255.0f);
    uint8_t gb = static_cast<uint8_t>(g * 255.0f);
    uint8_t bb = static_cast<uint8_t>(b * 255.0f);
    uint8_t ab = static_cast<uint8_t>(a * 255.0f);

    float angleStep = 2.0f * 3.14159265358979f / segments;
    size_t startIdx = vertices.size();

    // Create triangles from center
    for (int i = 0; i < segments; ++i)
    {
        float angle1 = rotationAngle + i * angleStep;
        float angle2 = rotationAngle + (i + 1) * angleStep;

        float cos1 = std::cos(angle1);
        float sin1 = std::sin(angle1);
        float cos2 = std::cos(angle2);
        float sin2 = std::sin(angle2);

        // Center vertex
        rVertex20 center;
        center.SetPosition(posX, posY, 0.0f);
        center.SetColor(rb, gb, bb, ab);

        // Edge vertices
        rVertex20 edge1, edge2;
        edge1.SetPosition(posX + radius * cos1, posY + radius * sin1, 0.0f);
        edge1.SetColor(rb, gb, bb, ab);
        edge2.SetPosition(posX + radius * cos2, posY + radius * sin2, 0.0f);
        edge2.SetColor(rb, gb, bb, ab);

        vertices.push_back(center);
        vertices.push_back(edge1);
        vertices.push_back(edge2);
    }

    return vertices.size() - startIdx;
}

//! Generate polygon zone geometry as triangles.
//! @return Number of vertices generated
size_t GeneratePolygonZoneQuads(std::vector<rVertex20>& vertices, float posX, float posY,
                                 float scaleX, float scaleY, float bottom, float top,
                                 float rotationAngle, const float* points, size_t numPoints,
                                 float r, float g, float b, float a)
{
    if (numPoints < 2)
        return 0;

    // Convert color to bytes
    uint8_t rb = static_cast<uint8_t>(r * 255.0f);
    uint8_t gb = static_cast<uint8_t>(g * 255.0f);
    uint8_t bb = static_cast<uint8_t>(b * 255.0f);
    uint8_t ab = static_cast<uint8_t>(a * 255.0f);

    float cosR = std::cos(rotationAngle);
    float sinR = std::sin(rotationAngle);

    size_t startIdx = vertices.size();

    for (size_t i = 0; i < numPoints; ++i)
    {
        size_t j = (i + 1) % numPoints;

        // Get local coordinates
        float lx1 = points[i * 2] * scaleX;
        float ly1 = points[i * 2 + 1] * scaleY;
        float lx2 = points[j * 2] * scaleX;
        float ly2 = points[j * 2 + 1] * scaleY;

        // Apply rotation and translation
        float x1 = posX + lx1 * cosR - ly1 * sinR;
        float y1 = posY + lx1 * sinR + ly1 * cosR;
        float x2 = posX + lx2 * cosR - ly2 * sinR;
        float y2 = posY + lx2 * sinR + ly2 * cosR;

        // Create quad as two triangles
        rVertex20 v0, v1, v2, v3, v4, v5;

        v0.SetPosition(x1, y1, bottom);
        v0.SetColor(rb, gb, bb, ab);
        v1.SetPosition(x1, y1, top);
        v1.SetColor(rb, gb, bb, ab);
        v2.SetPosition(x2, y2, top);
        v2.SetColor(rb, gb, bb, ab);

        v3.SetPosition(x1, y1, bottom);
        v3.SetColor(rb, gb, bb, ab);
        v4.SetPosition(x2, y2, top);
        v4.SetColor(rb, gb, bb, ab);
        v5.SetPosition(x2, y2, bottom);
        v5.SetColor(rb, gb, bb, ab);

        vertices.push_back(v0);
        vertices.push_back(v1);
        vertices.push_back(v2);
        vertices.push_back(v3);
        vertices.push_back(v4);
        vertices.push_back(v5);
    }

    return vertices.size() - startIdx;
}

} // anonymous namespace

//=============================================================================
// Public API
//=============================================================================

void rSubmitCircularZone(float posX, float posY, float radius, float bottom, float height,
                         float rotationAngle, float r, float g, float b, float a, int segments,
                         rZoneRenderMode mode)
{
    if (!sr_useBatchedZones)
        return;

    float top = bottom + height;

    // Create render state for additive blending (zones use GL_SRC_ALPHA, GL_ONE)
    rRenderStateKey state = rRenderStateKey::Colored(rBlendMode::Additive);

    std::vector<rVertex20> vertices;
    vertices.reserve(segments * 6); // 2 triangles per segment, 3 verts each

    if (mode == rZoneRenderMode::Filled)
    {
        size_t verts = GenerateCircularZoneQuads(vertices, posX, posY, radius, bottom, top,
                                                  rotationAngle, r, g, b, a, segments);

        rRenderQueue::Instance().Submit(rRenderPhase::Transparent, state, vertices.data(), verts);

        sg_zoneStats.trianglesGenerated += verts / 3;
    }
    else
    {
        size_t verts = GenerateCircularZoneLines(vertices, posX, posY, radius, bottom, top,
                                                  rotationAngle, r, g, b, a, segments);

        // Use alpha blend for wireframe
        state = rRenderStateKey::Colored(rBlendMode::Alpha);
        rRenderQueue::Instance().SubmitLines(rRenderPhase::Transparent, state, vertices.data(),
                                             verts);
    }

    sg_zoneStats.zonesSubmitted++;
    sg_zoneStats.verticesGenerated += vertices.size();
}

void rSubmitCircularZoneProximity(float posX, float posY, float radius, float bottom, float height,
                                  float heightMult, float rotationAngle, float r, float g, float b,
                                  float a, int segments, rZoneRenderMode mode)
{
    // Apply height multiplier
    float effectiveHeight = height * heightMult;
    rSubmitCircularZone(posX, posY, radius, bottom, effectiveHeight, rotationAngle, r, g, b, a,
                        segments, mode);
}

void rSubmitPolygonZone(float posX, float posY, float scaleX, float scaleY, float bottom,
                        float height, float rotationAngle, const float* points, size_t numPoints,
                        float r, float g, float b, float a, rZoneRenderMode mode)
{
    if (!sr_useBatchedZones || numPoints < 2)
        return;

    float top = bottom + height;

    // Create render state for additive blending
    rRenderStateKey state = rRenderStateKey::Colored(rBlendMode::Additive);

    std::vector<rVertex20> vertices;
    vertices.reserve(numPoints * 6);

    size_t verts = GeneratePolygonZoneQuads(vertices, posX, posY, scaleX, scaleY, bottom, top,
                                             rotationAngle, points, numPoints, r, g, b, a);

    if (verts > 0)
    {
        rRenderQueue::Instance().Submit(rRenderPhase::Transparent, state, vertices.data(), verts);

        sg_zoneStats.zonesSubmitted++;
        sg_zoneStats.verticesGenerated += verts;
        sg_zoneStats.trianglesGenerated += verts / 3;
    }
}

void rSubmitZoneFloor(float posX, float posY, float radius, float radiusScale, float rotationAngle,
                      float r, float g, float b, float a, int segments)
{
    if (!sr_useBatchedZones)
        return;

    float scaledRadius = radius * radiusScale;

    // Create render state for additive blending
    rRenderStateKey state = rRenderStateKey::Colored(rBlendMode::Additive);

    std::vector<rVertex20> vertices;
    vertices.reserve(segments * 3);

    size_t verts =
        GenerateZoneFloorDisc(vertices, posX, posY, scaledRadius, rotationAngle, r, g, b, a, segments);

    if (verts > 0)
    {
        rRenderQueue::Instance().Submit(rRenderPhase::Transparent, state, vertices.data(), verts);

        sg_zoneStats.verticesGenerated += verts;
        sg_zoneStats.trianglesGenerated += verts / 3;
    }
}

void rZoneRendererBeginFrame()
{
    sg_zoneStats.Reset();
}

rZoneRenderStats rZoneRendererGetStats()
{
    rZoneRenderStats stats;
    stats.zonesSubmitted = sg_zoneStats.zonesSubmitted;
    stats.verticesGenerated = sg_zoneStats.verticesGenerated;
    stats.trianglesGenerated = sg_zoneStats.trianglesGenerated;
    return stats;
}

#else // DEDICATED

// Stub implementations for dedicated server

bool sr_useBatchedZones = false;

void rSubmitCircularZone(float, float, float, float, float, float, float, float, float, float, int,
                         rZoneRenderMode)
{
}
void rSubmitCircularZoneProximity(float, float, float, float, float, float, float, float, float,
                                  float, float, int, rZoneRenderMode)
{
}
void rSubmitPolygonZone(float, float, float, float, float, float, float, const float*, size_t,
                        float, float, float, float, rZoneRenderMode)
{
}
void rSubmitZoneFloor(float, float, float, float, float, float, float, float, float, int) {}
void rZoneRendererBeginFrame() {}
rZoneRenderStats rZoneRendererGetStats()
{
    rZoneRenderStats stats = {0, 0, 0};
    return stats;
}

#endif // DEDICATED
