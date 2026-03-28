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
#include "tConsole.h"  // For tERR_WARN macro
#include "rRender.h"   // For sr_PrepareForVBODraw()
#include "rShader.h"   // For rShaderManager
#endif

//=============================================================================
// rRenderBucket implementation
//=============================================================================

rRenderBucket::rRenderBucket()
    : triangleVAO_(0)
    , triangleVBO_(0)
    , lineVAO_(0)
    , lineVBO_(0)
    , uploadedTriangleCount_(0)
    , uploadedLineCount_(0)
{
}

rRenderBucket::rRenderBucket(const rRenderStateKey& state)
    : state_(state)
    , triangleVAO_(0)
    , triangleVBO_(0)
    , lineVAO_(0)
    , lineVBO_(0)
    , uploadedTriangleCount_(0)
    , uploadedLineCount_(0)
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
    , triangleVAO_(other.triangleVAO_)
    , triangleVBO_(other.triangleVBO_)
    , lineVAO_(other.lineVAO_)
    , lineVBO_(other.lineVBO_)
    , uploadedTriangleCount_(other.uploadedTriangleCount_)
    , uploadedLineCount_(other.uploadedLineCount_)
{
    other.triangleVAO_ = 0;
    other.triangleVBO_ = 0;
    other.lineVAO_ = 0;
    other.lineVBO_ = 0;
    other.uploadedTriangleCount_ = 0;
    other.uploadedLineCount_ = 0;
}

rRenderBucket& rRenderBucket::operator=(rRenderBucket&& other) noexcept
{
    if (this != &other)
    {
        ReleaseGPU();

        state_ = other.state_;
        triangleVertices_ = std::move(other.triangleVertices_);
        lineVertices_ = std::move(other.lineVertices_);
        triangleVAO_ = other.triangleVAO_;
        triangleVBO_ = other.triangleVBO_;
        lineVAO_ = other.lineVAO_;
        lineVBO_ = other.lineVBO_;
        uploadedTriangleCount_ = other.uploadedTriangleCount_;
        uploadedLineCount_ = other.uploadedLineCount_;

        other.triangleVAO_ = 0;
        other.triangleVBO_ = 0;
        other.lineVAO_ = 0;
        other.lineVBO_ = 0;
        other.uploadedTriangleCount_ = 0;
        other.uploadedLineCount_ = 0;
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
    // CRITICAL: Reset upload tracking so new data gets uploaded on next frame
    // Without this, the size check in Upload() would skip uploading new vertex data
    // because the size would be the same (but content different, e.g. alpha values for fading)
    uploadedTriangleCount_ = 0;
    uploadedLineCount_ = 0;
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

            if (triangleVAO_ == 0 || triangleVBO_ == 0)
            {
                tERR_WARN("Failed to create triangle VAO/VBO for render bucket");
                ReleaseGPU();
                return false;
            }

            SetupVAO(triangleVAO_, triangleVBO_);
        }

        if (triangleVertices_.size() != uploadedTriangleCount_)
        {
            glBindBuffer(GL_ARRAY_BUFFER, triangleVBO_);
            glBufferData(GL_ARRAY_BUFFER, triangleVertices_.size() * sizeof(rVertex20),
                         triangleVertices_.data(), GL_DYNAMIC_DRAW);

            GLenum err = glGetError();
            if (err != GL_NO_ERROR)
            {
                tERR_WARN("Failed to upload triangle vertex data: 0x" << std::hex << err);
                // Continue - partial upload better than nothing
            }

            glBindBuffer(GL_ARRAY_BUFFER, 0);
            uploadedTriangleCount_ = triangleVertices_.size();
            uploaded = true;
        }
    }

    // Upload lines if needed
    if (!lineVertices_.empty())
    {
        if (lineVAO_ == 0)
        {
            glGenVertexArrays(1, &lineVAO_);
            glGenBuffers(1, &lineVBO_);

            if (lineVAO_ == 0 || lineVBO_ == 0)
            {
                tERR_WARN("Failed to create line VAO/VBO for render bucket");
                ReleaseGPU();
                return false;
            }

            SetupVAO(lineVAO_, lineVBO_);
        }

        if (lineVertices_.size() != uploadedLineCount_)
        {
            glBindBuffer(GL_ARRAY_BUFFER, lineVBO_);
            glBufferData(GL_ARRAY_BUFFER, lineVertices_.size() * sizeof(rVertex20),
                         lineVertices_.data(), GL_DYNAMIC_DRAW);

            GLenum err = glGetError();
            if (err != GL_NO_ERROR)
            {
                tERR_WARN("Failed to upload line vertex data: 0x" << std::hex << err);
                // Continue - partial upload better than nothing
            }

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
        // CRITICAL: Set texture matrix on renderer's stack BEFORE sr_PrepareForVBODraw
        // because sr_PrepareForVBODraw uploads the current matrix stack to the UBO.
        // SetUniformMatrix4 doesn't work for UBO uniforms!
        if (state_.flags & rRenderStateKey::UseTexMatrix)
        {
            // Set custom texture matrix on the renderer's stack
            TexMatrix();
            LoadMatrix(state_.texMatrix);
        }
        else
        {
            // Set identity texture matrix
            TexMatrix();
            IdentityMatrix();
        }

        // CRITICAL: Set the renderer's lighting state to false for HUD/batch rendering
        // This ensures PrepareForVBODraw() uses correct state
        sr_SetLightingEnabled(false);

        // Prepare shader state for VBO drawing - this uploads matrices to UBO
        sr_PrepareForVBODraw();

        // Set shader uniforms for batch rendering
        // IMPORTANT: These must be set AFTER sr_PrepareForVBODraw() to override any cached values
        rShader* shader = rShaderManager::Instance().Get(rShaderManager::SHADER_UBER);
        if (shader && shader->IsValid())
        {
            int useTexture = (state_.flags & rRenderStateKey::UseTexture) ? 1 : 0;
            int useVertexColor = (state_.flags & rRenderStateKey::UseVertexColor) ? 1 : 0;
            int useLighting = (state_.flags & rRenderStateKey::UseLighting) ? 1 : 0;

            // Set shader feature flags based on render state
            shader->SetUniform("uUseTexture", useTexture);
            shader->SetUniform("uUseVertexColor", useVertexColor);
            shader->SetUniform("uUseLighting", useLighting);
        }

        glBindVertexArray(triangleVAO_);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(triangleVertices_.size()));
        glBindVertexArray(0);

        // Restore modelview as current stack (TexMatrix() above switched to texture)
        ModelMatrix();
    }
#endif
}

void rRenderBucket::RenderLines()
{
#ifndef DEDICATED
    if (lineVAO_ != 0 && !lineVertices_.empty())
    {
        // CRITICAL: Set texture matrix on renderer's stack BEFORE sr_PrepareForVBODraw
        if (state_.flags & rRenderStateKey::UseTexMatrix)
        {
            TexMatrix();
            LoadMatrix(state_.texMatrix);
        }
        else
        {
            TexMatrix();
            IdentityMatrix();
        }

        // CRITICAL: Set the renderer's lighting state to false for batch rendering
        sr_SetLightingEnabled(false);

        // Prepare shader state for VBO drawing - this uploads matrices to UBO
        sr_PrepareForVBODraw();

        // Set shader uniforms for batch rendering
        // IMPORTANT: These must be set AFTER sr_PrepareForVBODraw() to override any cached values
        rShader* shader = rShaderManager::Instance().Get(rShaderManager::SHADER_UBER);
        if (shader && shader->IsValid())
        {
            int useTexture = (state_.flags & rRenderStateKey::UseTexture) ? 1 : 0;
            int useVertexColor = (state_.flags & rRenderStateKey::UseVertexColor) ? 1 : 0;
            int useLighting = (state_.flags & rRenderStateKey::UseLighting) ? 1 : 0;

            shader->SetUniform("uUseTexture", useTexture);
            shader->SetUniform("uUseVertexColor", useVertexColor);
            shader->SetUniform("uUseLighting", useLighting);
        }

        glBindVertexArray(lineVAO_);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lineVertices_.size()));
        glBindVertexArray(0);

        // Restore modelview as current stack (TexMatrix() above switched to texture)
        ModelMatrix();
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
}
