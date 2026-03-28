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
#include "rWallGeometryBufferGL3.h"

#ifndef DEDICATED

#include "rGL.h"
#include "rBufferManager.h"
#include "rRender.h"
#include "rRenderStateCache.h"

rWallGeometryBufferGL3::rWallGeometryBufferGL3(rBufferUsage usage)
    : usage_(usage)
    , capacityFactor_(1.25f)
    , quadVAO_(0)
    , quadVBO_(0)
    , quadVBOCapacity_(0)
    , quadVBOUsed_(0)
    , lineVAO_(0)
    , lineVBO_(0)
    , lineVBOCapacity_(0)
    , lineVBOUsed_(0)
    , uploaded_(false)
{
}

rWallGeometryBufferGL3::~rWallGeometryBufferGL3()
{
    Release();
}

void rWallGeometryBufferGL3::Reserve(size_t quadVertexCount, size_t lineVertexCount)
{
    quadVertices_.reserve(quadVertexCount);
    lineVertices_.reserve(lineVertexCount);
}

void rWallGeometryBufferGL3::Clear()
{
    quadVertices_.clear();
    lineVertices_.clear();
    uploaded_ = false;
    // Note: GPU resources (VAO/VBO) are kept for reuse
}

void rWallGeometryBufferGL3::AddQuad(const rPackedWallVertex& v0, const rPackedWallVertex& v1,
                                      const rPackedWallVertex& v2, const rPackedWallVertex& v3)
{
    // Convert quad to 2 triangles (CCW winding)
    // Triangle 1: v0, v1, v2
    quadVertices_.push_back(v0);
    quadVertices_.push_back(v1);
    quadVertices_.push_back(v2);

    // Triangle 2: v0, v2, v3
    quadVertices_.push_back(v0);
    quadVertices_.push_back(v2);
    quadVertices_.push_back(v3);

    uploaded_ = false;
}

void rWallGeometryBufferGL3::AddLine(const rPackedLineVertex& v0, const rPackedLineVertex& v1)
{
    lineVertices_.push_back(v0);
    lineVertices_.push_back(v1);
    uploaded_ = false;
}

void rWallGeometryBufferGL3::AddQuadStrip(const rPackedWallVertex* vertices, size_t count)
{
    if (count < 4 || count % 2 != 0)
    {
        return;
    }

    // Quad strip: pairs of vertices form quads
    // vertices[0], vertices[1] = first edge (bottom, top)
    // vertices[2], vertices[3] = second edge (bottom, top)
    // etc.
    for (size_t i = 0; i + 3 < count; i += 2)
    {
        // Each pair of edges forms a quad
        const rPackedWallVertex& bl = vertices[i];      // bottom-left
        const rPackedWallVertex& tl = vertices[i + 1];  // top-left
        const rPackedWallVertex& br = vertices[i + 2];  // bottom-right
        const rPackedWallVertex& tr = vertices[i + 3];  // top-right

        AddQuad(bl, tl, tr, br);
    }
}

void rWallGeometryBufferGL3::AddLineStrip(const rPackedLineVertex* vertices, size_t count)
{
    if (count < 2)
    {
        return;
    }

    // Convert line strip to individual line segments
    for (size_t i = 0; i + 1 < count; i++)
    {
        AddLine(vertices[i], vertices[i + 1]);
    }
}

void rWallGeometryBufferGL3::SetupQuadVAO()
{
    if (!quadVAO_)
    {
        return;
    }

    const int stride = sizeof(rPackedWallVertex);

    glBindVertexArray(quadVAO_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO_);

    // Position attribute (location 0) - 3 floats
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(rPackedWallVertex, position)));

    // Color attribute (location 1) - 4 unsigned bytes, normalized
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride,
                          reinterpret_cast<void*>(offsetof(rPackedWallVertex, color)));

    // Texcoord attribute (location 2) - 2 floats
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(rPackedWallVertex, texcoord)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void rWallGeometryBufferGL3::SetupLineVAO()
{
    if (!lineVAO_)
    {
        return;
    }

    const int stride = sizeof(rPackedLineVertex);

    glBindVertexArray(lineVAO_);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO_);

    // Position attribute (location 0) - 3 floats
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(rPackedLineVertex, position)));

    // Color attribute (location 1) - 4 unsigned bytes, normalized
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride,
                          reinterpret_cast<void*>(offsetof(rPackedLineVertex, color)));

    // Texcoord not used for lines - disable attribute
    glDisableVertexAttribArray(2);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

bool rWallGeometryBufferGL3::Upload()
{
    if (quadVertices_.empty() && lineVertices_.empty())
    {
        return true;  // Nothing to upload is still success
    }

    GLenum glUsage = (usage_ == rBufferUsage::Static) ? GL_STATIC_DRAW : GL_STREAM_DRAW;

    // Upload quad vertices
    if (!quadVertices_.empty())
    {
        size_t dataSize = quadVertices_.size() * sizeof(rPackedWallVertex);
        size_t requiredCapacity = quadVertices_.size();

        // Apply capacity factor for static buffers to allow incremental appends
        if (usage_ == rBufferUsage::Static)
        {
            requiredCapacity = static_cast<size_t>(requiredCapacity * capacityFactor_);
        }

        bool needNewBuffer = !quadVBO_ || requiredCapacity > quadVBOCapacity_;

        if (needNewBuffer)
        {
            // Release old buffer if exists
            if (quadVBO_)
            {
                rBufferManager::Instance().DeleteVBO(quadVBO_);
                quadVBO_ = 0;
            }
            if (quadVAO_)
            {
                rBufferManager::Instance().DeleteVAO(quadVAO_);
                quadVAO_ = 0;
            }

            // Create new VBO with capacity
            size_t allocSize = requiredCapacity * sizeof(rPackedWallVertex);
            quadVBO_ = rBufferManager::Instance().CreateVBO(allocSize, glUsage);
            if (!quadVBO_)
            {
                return false;
            }
            quadVBOCapacity_ = requiredCapacity;

            // Create VAO
            glGenVertexArrays(1, &quadVAO_);
            if (!quadVAO_)
            {
                rBufferManager::Instance().DeleteVBO(quadVBO_);
                quadVBO_ = 0;
                return false;
            }

            SetupQuadVAO();
        }

        // Upload data
        rBufferManager::Instance().UpdateVBO(quadVBO_, quadVertices_.data(), dataSize);
        quadVBOUsed_ = quadVertices_.size();
    }

    // Upload line vertices
    if (!lineVertices_.empty())
    {
        size_t dataSize = lineVertices_.size() * sizeof(rPackedLineVertex);
        size_t requiredCapacity = lineVertices_.size();

        if (usage_ == rBufferUsage::Static)
        {
            requiredCapacity = static_cast<size_t>(requiredCapacity * capacityFactor_);
        }

        bool needNewBuffer = !lineVBO_ || requiredCapacity > lineVBOCapacity_;

        if (needNewBuffer)
        {
            if (lineVBO_)
            {
                rBufferManager::Instance().DeleteVBO(lineVBO_);
                lineVBO_ = 0;
            }
            if (lineVAO_)
            {
                rBufferManager::Instance().DeleteVAO(lineVAO_);
                lineVAO_ = 0;
            }

            size_t allocSize = requiredCapacity * sizeof(rPackedLineVertex);
            lineVBO_ = rBufferManager::Instance().CreateVBO(allocSize, glUsage);
            if (!lineVBO_)
            {
                return false;
            }
            lineVBOCapacity_ = requiredCapacity;

            glGenVertexArrays(1, &lineVAO_);
            if (!lineVAO_)
            {
                rBufferManager::Instance().DeleteVBO(lineVBO_);
                lineVBO_ = 0;
                return false;
            }

            SetupLineVAO();
        }

        rBufferManager::Instance().UpdateVBO(lineVBO_, lineVertices_.data(), dataSize);
        lineVBOUsed_ = lineVertices_.size();
    }

    uploaded_ = true;
    return true;
}

bool rWallGeometryBufferGL3::AppendVertices(const std::vector<rPackedWallVertex>& quads,
                                             const std::vector<rPackedLineVertex>& lines)
{
    // Check if we have capacity for append (static buffers only)
    if (usage_ != rBufferUsage::Static)
    {
        return false;
    }

    // Check quad capacity
    size_t newQuadCount = quadVBOUsed_ + quads.size();
    if (newQuadCount > quadVBOCapacity_)
    {
        return false;  // Need full rebuild
    }

    // Check line capacity
    size_t newLineCount = lineVBOUsed_ + lines.size();
    if (newLineCount > lineVBOCapacity_)
    {
        return false;  // Need full rebuild
    }

    // Append to CPU vectors
    quadVertices_.insert(quadVertices_.end(), quads.begin(), quads.end());
    lineVertices_.insert(lineVertices_.end(), lines.begin(), lines.end());

    // Use glBufferSubData for appending (no orphan, no sync stall for static)
    if (!quads.empty() && quadVBO_)
    {
        size_t offset = quadVBOUsed_ * sizeof(rPackedWallVertex);
        size_t size = quads.size() * sizeof(rPackedWallVertex);
        glBindBuffer(GL_ARRAY_BUFFER, quadVBO_);
        glBufferSubData(GL_ARRAY_BUFFER, offset, size, quads.data());
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        quadVBOUsed_ = newQuadCount;
    }

    if (!lines.empty() && lineVBO_)
    {
        size_t offset = lineVBOUsed_ * sizeof(rPackedLineVertex);
        size_t size = lines.size() * sizeof(rPackedLineVertex);
        glBindBuffer(GL_ARRAY_BUFFER, lineVBO_);
        glBufferSubData(GL_ARRAY_BUFFER, offset, size, lines.data());
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        lineVBOUsed_ = newLineCount;
    }

    return true;
}

bool rWallGeometryBufferGL3::IsReady() const
{
    return uploaded_ && (quadVAO_ != 0 || lineVAO_ != 0);
}

void rWallGeometryBufferGL3::RenderQuads()
{
    if (!quadVAO_ || quadVBOUsed_ == 0)
    {
        return;
    }

    // Prepare shader for VBO drawing
    sr_PrepareForVBODraw();

    glBindVertexArray(quadVAO_);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(quadVBOUsed_));
    glBindVertexArray(0);

    // Invalidate render state cache
    rRenderStateCache::Instance().Invalidate();
}

void rWallGeometryBufferGL3::RenderLines()
{
    if (!lineVAO_ || lineVBOUsed_ == 0)
    {
        return;
    }

    // Prepare shader for VBO drawing (colored shader, no texture)
    sr_PrepareForVBODraw();

    glBindVertexArray(lineVAO_);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lineVBOUsed_));
    glBindVertexArray(0);

    rRenderStateCache::Instance().Invalidate();
}

void rWallGeometryBufferGL3::Release()
{
    if (rBufferManager::Instance().IsContextValid())
    {
        if (quadVAO_)
        {
            rBufferManager::Instance().DeleteVAO(quadVAO_);
        }
        if (quadVBO_)
        {
            rBufferManager::Instance().DeleteVBO(quadVBO_);
        }
        if (lineVAO_)
        {
            rBufferManager::Instance().DeleteVAO(lineVAO_);
        }
        if (lineVBO_)
        {
            rBufferManager::Instance().DeleteVBO(lineVBO_);
        }
    }

    quadVAO_ = quadVBO_ = 0;
    lineVAO_ = lineVBO_ = 0;
    quadVBOCapacity_ = quadVBOUsed_ = 0;
    lineVBOCapacity_ = lineVBOUsed_ = 0;
    quadVertices_.clear();
    lineVertices_.clear();
    uploaded_ = false;
}

size_t rWallGeometryBufferGL3::GetQuadCount() const
{
    // Each quad is 6 vertices (2 triangles), so divide by 6
    return quadVertices_.size() / 6;
}

size_t rWallGeometryBufferGL3::GetLineCount() const
{
    return lineVertices_.size() / 2;
}

size_t rWallGeometryBufferGL3::GetGPUMemoryUsage() const
{
    size_t usage = 0;
    usage += quadVBOCapacity_ * sizeof(rPackedWallVertex);
    usage += lineVBOCapacity_ * sizeof(rPackedLineVertex);
    return usage;
}

// Factory function implementation
rWallGeometryBuffer* CreateWallGeometryBuffer(rBufferUsage usage)
{
    return new rWallGeometryBufferGL3(usage);
}

#else // DEDICATED

// Stub for dedicated server (no rendering)
rWallGeometryBuffer* CreateWallGeometryBuffer(rBufferUsage /*usage*/)
{
    return nullptr;
}

#endif // DEDICATED
