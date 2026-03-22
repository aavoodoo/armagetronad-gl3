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

#include "rRenderBucket.h"

#ifndef DEDICATED
#include "rGL.h"
#endif

//=============================================================================
// rRenderBucket implementation
//=============================================================================

rRenderBucket::rRenderBucket()
    : useIndexedRendering_(false)  // ITERATION 12: DISABLED due to rendering bugs
    , triangleVAO_(0)
    , triangleVBO_(0)
    , triangleIBO_(0)
    , lineVAO_(0)
    , lineVBO_(0)
    , uploadedTriangleCount_(0)
    , uploadedLineCount_(0)
    , uploadedIndexCount_(0)
{
}

rRenderBucket::rRenderBucket(const rRenderStateKey& state)
    : state_(state)
    , useIndexedRendering_(false)  // ITERATION 12: DISABLED due to rendering bugs
    , triangleVAO_(0)
    , triangleVBO_(0)
    , triangleIBO_(0)
    , lineVAO_(0)
    , lineVBO_(0)
    , uploadedTriangleCount_(0)
    , uploadedLineCount_(0)
    , uploadedIndexCount_(0)
{
}

rRenderBucket::~rRenderBucket()
{
    ReleaseGPU();
}

rRenderBucket::rRenderBucket(rRenderBucket&& other) noexcept
    : state_(other.state_)
    , triangleVertices_(std::move(other.triangleVertices_))
    , lineVertices_(std::move(other.lineVertices_))
    , triangleIndices_(std::move(other.triangleIndices_))
    , useIndexedRendering_(other.useIndexedRendering_)
    , triangleVAO_(other.triangleVAO_)
    , triangleVBO_(other.triangleVBO_)
    , triangleIBO_(other.triangleIBO_)
    , lineVAO_(other.lineVAO_)
    , lineVBO_(other.lineVBO_)
    , uploadedTriangleCount_(other.uploadedTriangleCount_)
    , uploadedLineCount_(other.uploadedLineCount_)
    , uploadedIndexCount_(other.uploadedIndexCount_)
{
    other.triangleVAO_ = 0;
    other.triangleVBO_ = 0;
    other.triangleIBO_ = 0;
    other.lineVAO_ = 0;
    other.lineVBO_ = 0;
    other.uploadedTriangleCount_ = 0;
    other.uploadedLineCount_ = 0;
    other.uploadedIndexCount_ = 0;
    other.useIndexedRendering_ = false;
}

rRenderBucket& rRenderBucket::operator=(rRenderBucket&& other) noexcept
{
    if (this != &other)
    {
        ReleaseGPU();

        state_ = other.state_;
        triangleVertices_ = std::move(other.triangleVertices_);
        lineVertices_ = std::move(other.lineVertices_);
        triangleIndices_ = std::move(other.triangleIndices_);
        useIndexedRendering_ = other.useIndexedRendering_;
        triangleVAO_ = other.triangleVAO_;
        triangleVBO_ = other.triangleVBO_;
        triangleIBO_ = other.triangleIBO_;
        lineVAO_ = other.lineVAO_;
        lineVBO_ = other.lineVBO_;
        uploadedTriangleCount_ = other.uploadedTriangleCount_;
        uploadedLineCount_ = other.uploadedLineCount_;
        uploadedIndexCount_ = other.uploadedIndexCount_;

        other.triangleVAO_ = 0;
        other.triangleVBO_ = 0;
        other.triangleIBO_ = 0;
        other.lineVAO_ = 0;
        other.lineVBO_ = 0;
        other.uploadedTriangleCount_ = 0;
        other.uploadedLineCount_ = 0;
        other.uploadedIndexCount_ = 0;
        other.useIndexedRendering_ = false;
    }
    return *this;
}

void rRenderBucket::Reserve(size_t triangleVertices, size_t lineVertices)
{
    triangleVertices_.reserve(triangleVertices);
    lineVertices_.reserve(lineVertices);
}

void rRenderBucket::Clear()
{
    triangleVertices_.clear();
    lineVertices_.clear();
    triangleIndices_.clear();       // ITERATION 12: Clear indices
    // ITERATION 12: Keep useIndexedRendering_ = true (always use indexed mode)
}

void rRenderBucket::AddTriangles(const rVertex20* vertices, size_t count)
{
    triangleVertices_.insert(triangleVertices_.end(), vertices, vertices + count);
}

void rRenderBucket::AddTriangle(const rVertex20& v0, const rVertex20& v1, const rVertex20& v2)
{
    triangleVertices_.push_back(v0);
    triangleVertices_.push_back(v1);
    triangleVertices_.push_back(v2);
}

void rRenderBucket::AddQuad(const rVertex20& v0, const rVertex20& v1, const rVertex20& v2,
                            const rVertex20& v3)
{
    // ITERATION 12 DISABLED: Indexed rendering has bugs - use traditional approach
    // Triangle 1: v0, v1, v2
    triangleVertices_.push_back(v0);
    triangleVertices_.push_back(v1);
    triangleVertices_.push_back(v2);

    // Triangle 2: v0, v2, v3
    triangleVertices_.push_back(v0);
    triangleVertices_.push_back(v2);
    triangleVertices_.push_back(v3);
}

void rRenderBucket::AddTriangleFan(const rVertex20* vertices, size_t count)
{
    if (count < 3)
        return;

    // Convert fan to triangles: center vertex is vertices[0]
    for (size_t i = 1; i < count - 1; ++i)
    {
        triangleVertices_.push_back(vertices[0]);
        triangleVertices_.push_back(vertices[i]);
        triangleVertices_.push_back(vertices[i + 1]);
    }
}

void rRenderBucket::AddTriangleStrip(const rVertex20* vertices, size_t count)
{
    if (count < 3)
        return;

    // Convert strip to triangles
    for (size_t i = 0; i < count - 2; ++i)
    {
        if (i % 2 == 0)
        {
            // Even: v[i], v[i+1], v[i+2]
            triangleVertices_.push_back(vertices[i]);
            triangleVertices_.push_back(vertices[i + 1]);
            triangleVertices_.push_back(vertices[i + 2]);
        }
        else
        {
            // Odd: v[i+1], v[i], v[i+2] (to maintain winding)
            triangleVertices_.push_back(vertices[i + 1]);
            triangleVertices_.push_back(vertices[i]);
            triangleVertices_.push_back(vertices[i + 2]);
        }
    }
}

void rRenderBucket::AddLines(const rVertex20* vertices, size_t count)
{
    lineVertices_.insert(lineVertices_.end(), vertices, vertices + count);
}

void rRenderBucket::AddLine(const rVertex20& v0, const rVertex20& v1)
{
    lineVertices_.push_back(v0);
    lineVertices_.push_back(v1);
}

void rRenderBucket::AddLineStrip(const rVertex20* vertices, size_t count)
{
    if (count < 2)
        return;

    // Convert strip to individual lines
    for (size_t i = 0; i < count - 1; ++i)
    {
        lineVertices_.push_back(vertices[i]);
        lineVertices_.push_back(vertices[i + 1]);
    }
}

void rRenderBucket::AddLineLoop(const rVertex20* vertices, size_t count)
{
    if (count < 2)
        return;

    // Convert loop to individual lines
    for (size_t i = 0; i < count - 1; ++i)
    {
        lineVertices_.push_back(vertices[i]);
        lineVertices_.push_back(vertices[i + 1]);
    }

    // Close the loop
    lineVertices_.push_back(vertices[count - 1]);
    lineVertices_.push_back(vertices[0]);
}

void rRenderBucket::SetupVAO(uint32_t vao, uint32_t vbo)
{
#ifndef DEDICATED
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // Position: location 0, vec3 float
    glEnableVertexAttribArray(rVertexAttrib::Position);
    glVertexAttribPointer(rVertexAttrib::Position, 3, GL_FLOAT, GL_FALSE, rVertex20::Stride(),
                          reinterpret_cast<void*>(rVertex20::OffsetPosition()));

    // Color: location 1, vec4 ubyte normalized
    glEnableVertexAttribArray(rVertexAttrib::ColorOrNormal);
    glVertexAttribPointer(rVertexAttrib::ColorOrNormal, 4, GL_UNSIGNED_BYTE, GL_TRUE,
                          rVertex20::Stride(),
                          reinterpret_cast<void*>(rVertex20::OffsetColor()));

    // TexCoord: location 2, vec2 short normalized
    glEnableVertexAttribArray(rVertexAttrib::TexCoordOrColor);
    glVertexAttribPointer(rVertexAttrib::TexCoordOrColor, 2, GL_SHORT, GL_TRUE,
                          rVertex20::Stride(),
                          reinterpret_cast<void*>(rVertex20::OffsetTexCoord()));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
#endif
}

bool rRenderBucket::Upload()
{
#ifndef DEDICATED
    bool uploaded = false;

    // Upload triangles if needed
    if (!triangleVertices_.empty())
    {
        if (triangleVAO_ == 0)
        {
            glGenVertexArrays(1, &triangleVAO_);
            glGenBuffers(1, &triangleVBO_);
            SetupVAO(triangleVAO_, triangleVBO_);
        }

        if (triangleVertices_.size() != uploadedTriangleCount_)
        {
            glBindBuffer(GL_ARRAY_BUFFER, triangleVBO_);
            glBufferData(GL_ARRAY_BUFFER, triangleVertices_.size() * sizeof(rVertex20),
                         triangleVertices_.data(), GL_STREAM_DRAW);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            uploadedTriangleCount_ = triangleVertices_.size();
            uploaded = true;
        }

        // ITERATION 12: Upload index buffer if using indexed rendering
        if (useIndexedRendering_ && !triangleIndices_.empty())
        {
            if (triangleIBO_ == 0)
            {
                glGenBuffers(1, &triangleIBO_);
            }

            if (triangleIndices_.size() != uploadedIndexCount_)
            {
                glBindVertexArray(triangleVAO_);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, triangleIBO_);
                glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                             triangleIndices_.size() * sizeof(uint32_t),
                             triangleIndices_.data(),
                             GL_STREAM_DRAW);
                // Note: Don't unbind IBO while VAO is bound (it's part of VAO state)
                glBindVertexArray(0);
                uploadedIndexCount_ = triangleIndices_.size();
                uploaded = true;
            }
        }
    }

    // Upload lines if needed
    if (!lineVertices_.empty())
    {
        if (lineVAO_ == 0)
        {
            glGenVertexArrays(1, &lineVAO_);
            glGenBuffers(1, &lineVBO_);
            SetupVAO(lineVAO_, lineVBO_);
        }

        if (lineVertices_.size() != uploadedLineCount_)
        {
            glBindBuffer(GL_ARRAY_BUFFER, lineVBO_);
            glBufferData(GL_ARRAY_BUFFER, lineVertices_.size() * sizeof(rVertex20),
                         lineVertices_.data(), GL_STREAM_DRAW);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            uploadedLineCount_ = lineVertices_.size();
            uploaded = true;
        }
    }

    return uploaded;
#else
    return false;
#endif
}

void rRenderBucket::RenderTriangles()
{
#ifndef DEDICATED
    if (triangleVAO_ != 0 && !triangleVertices_.empty())
    {
        glBindVertexArray(triangleVAO_);

        // ITERATION 12: Use indexed rendering for quads, non-indexed for triangles
        if (useIndexedRendering_ && !triangleIndices_.empty())
        {
            // Indexed rendering (IBO already bound to VAO)
            glDrawElements(GL_TRIANGLES,
                           static_cast<GLsizei>(triangleIndices_.size()),
                           GL_UNSIGNED_INT,
                           nullptr);
        }
        else
        {
            // Non-indexed rendering (triangles submitted directly)
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(triangleVertices_.size()));
        }

        glBindVertexArray(0);
    }
#endif
}

void rRenderBucket::RenderLines()
{
#ifndef DEDICATED
    if (lineVAO_ != 0 && !lineVertices_.empty())
    {
        glBindVertexArray(lineVAO_);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lineVertices_.size()));
        glBindVertexArray(0);
    }
#endif
}

void rRenderBucket::ReleaseGPU()
{
#ifndef DEDICATED
    if (triangleVAO_ != 0)
    {
        glDeleteVertexArrays(1, &triangleVAO_);
        triangleVAO_ = 0;
    }
    if (triangleVBO_ != 0)
    {
        glDeleteBuffers(1, &triangleVBO_);
        triangleVBO_ = 0;
    }
    // ITERATION 12: Clean up index buffer
    if (triangleIBO_ != 0)
    {
        glDeleteBuffers(1, &triangleIBO_);
        triangleIBO_ = 0;
    }
    if (lineVAO_ != 0)
    {
        glDeleteVertexArrays(1, &lineVAO_);
        lineVAO_ = 0;
    }
    if (lineVBO_ != 0)
    {
        glDeleteBuffers(1, &lineVBO_);
        lineVBO_ = 0;
    }
#endif

    uploadedTriangleCount_ = 0;
    uploadedLineCount_ = 0;
    uploadedIndexCount_ = 0;
}
