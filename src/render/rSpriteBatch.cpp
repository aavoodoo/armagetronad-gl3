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

#include "rSpriteBatch.h"

#ifndef DEDICATED

#include "rGL.h"
#include "rRender.h"
#include "rScreen.h"
#include "rShader.h"
#include "rMatrixStack.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// Global instance
rSpriteBatch sr_spriteBatch;

rSpriteBatch::rSpriteBatch()
    : quadCount_(0)
    , lineCount_(0)
    , vao_(0)
    , vbo_(0)
    , lineVao_(0)
    , lineVbo_(0)
    , initialized_(false)
    , inBatch_(false)
{
    // Reserve space for typical batch sizes
    quadVertices_.reserve(1024 * FLOATS_PER_VERTEX * VERTICES_PER_QUAD);
    lineVertices_.reserve(256 * FLOATS_PER_VERTEX * VERTICES_PER_LINE);
}

rSpriteBatch::~rSpriteBatch()
{
    if (initialized_)
    {
        glDeleteVertexArrays(1, &vao_);
        glDeleteBuffers(1, &vbo_);
        glDeleteVertexArrays(1, &lineVao_);
        glDeleteBuffers(1, &lineVbo_);
    }
}

void rSpriteBatch::InitGL()
{
    if (initialized_)
        return;

    // Create VAO and VBO for quads
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    // Vertex format matches gl3Renderer shaders:
    // x, y, z, r, g, b, a, u, v = 9 floats per vertex
    // layout(location = 0) in vec3 aPosition;
    // layout(location = 1) in vec4 aColor;
    // layout(location = 2) in vec2 aTexCoord;

    // Position (location 0) - vec3
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, FLOATS_PER_VERTEX * sizeof(float), (void*)0);

    // Color (location 1) - vec4
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, FLOATS_PER_VERTEX * sizeof(float), (void*)(3 * sizeof(float)));

    // TexCoord (location 2) - vec2
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, FLOATS_PER_VERTEX * sizeof(float), (void*)(7 * sizeof(float)));

    glBindVertexArray(0);

    // Create VAO and VBO for lines
    glGenVertexArrays(1, &lineVao_);
    glGenBuffers(1, &lineVbo_);

    glBindVertexArray(lineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);

    // Same vertex format for lines
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, FLOATS_PER_VERTEX * sizeof(float), (void*)0);

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, FLOATS_PER_VERTEX * sizeof(float), (void*)(3 * sizeof(float)));

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, FLOATS_PER_VERTEX * sizeof(float), (void*)(7 * sizeof(float)));

    glBindVertexArray(0);

    initialized_ = true;
}

void rSpriteBatch::Begin()
{
    quadVertices_.clear();
    lineVertices_.clear();
    quadCount_ = 0;
    lineCount_ = 0;
    inBatch_ = true;
}

void rSpriteBatch::DrawQuad(float x1, float y1, float x2, float y2,
                            float r, float g, float b, float a)
{
    DrawQuadTextured(x1, y1, x2, y2, 0, 0, 0, 0, r, g, b, a);
}

void rSpriteBatch::DrawQuadTextured(float x1, float y1, float x2, float y2,
                                    float u1, float v1, float u2, float v2,
                                    float r, float g, float b, float a)
{
    // Two triangles: (0,1,2) and (0,2,3)
    // Vertices: bottom-left, bottom-right, top-right, top-left
    //
    // 3 ---- 2
    // |    / |
    // |   /  |
    // |  /   |
    // | /    |
    // 0 ---- 1
    //
    // Vertex format: x, y, z, r, g, b, a, u, v (9 floats)

    // Triangle 1: 0, 1, 2
    // Vertex 0 (bottom-left)
    quadVertices_.push_back(x1); quadVertices_.push_back(y1); quadVertices_.push_back(0);
    quadVertices_.push_back(r);  quadVertices_.push_back(g);  quadVertices_.push_back(b); quadVertices_.push_back(a);
    quadVertices_.push_back(u1); quadVertices_.push_back(v1);

    // Vertex 1 (bottom-right)
    quadVertices_.push_back(x2); quadVertices_.push_back(y1); quadVertices_.push_back(0);
    quadVertices_.push_back(r);  quadVertices_.push_back(g);  quadVertices_.push_back(b); quadVertices_.push_back(a);
    quadVertices_.push_back(u2); quadVertices_.push_back(v1);

    // Vertex 2 (top-right)
    quadVertices_.push_back(x2); quadVertices_.push_back(y2); quadVertices_.push_back(0);
    quadVertices_.push_back(r);  quadVertices_.push_back(g);  quadVertices_.push_back(b); quadVertices_.push_back(a);
    quadVertices_.push_back(u2); quadVertices_.push_back(v2);

    // Triangle 2: 0, 2, 3
    // Vertex 0 (bottom-left)
    quadVertices_.push_back(x1); quadVertices_.push_back(y1); quadVertices_.push_back(0);
    quadVertices_.push_back(r);  quadVertices_.push_back(g);  quadVertices_.push_back(b); quadVertices_.push_back(a);
    quadVertices_.push_back(u1); quadVertices_.push_back(v1);

    // Vertex 2 (top-right)
    quadVertices_.push_back(x2); quadVertices_.push_back(y2); quadVertices_.push_back(0);
    quadVertices_.push_back(r);  quadVertices_.push_back(g);  quadVertices_.push_back(b); quadVertices_.push_back(a);
    quadVertices_.push_back(u2); quadVertices_.push_back(v2);

    // Vertex 3 (top-left)
    quadVertices_.push_back(x1); quadVertices_.push_back(y2); quadVertices_.push_back(0);
    quadVertices_.push_back(r);  quadVertices_.push_back(g);  quadVertices_.push_back(b); quadVertices_.push_back(a);
    quadVertices_.push_back(u1); quadVertices_.push_back(v2);

    quadCount_++;
}

void rSpriteBatch::DrawLine(float x1, float y1, float x2, float y2,
                            float r, float g, float b, float a)
{
    // Vertex format: x, y, z, r, g, b, a, u, v (9 floats)

    // Vertex 1
    lineVertices_.push_back(x1); lineVertices_.push_back(y1); lineVertices_.push_back(0);
    lineVertices_.push_back(r);  lineVertices_.push_back(g);  lineVertices_.push_back(b); lineVertices_.push_back(a);
    lineVertices_.push_back(0);  lineVertices_.push_back(0);  // dummy texcoord

    // Vertex 2
    lineVertices_.push_back(x2); lineVertices_.push_back(y2); lineVertices_.push_back(0);
    lineVertices_.push_back(r);  lineVertices_.push_back(g);  lineVertices_.push_back(b); lineVertices_.push_back(a);
    lineVertices_.push_back(0);  lineVertices_.push_back(0);  // dummy texcoord

    lineCount_++;
}

void rSpriteBatch::End(bool textured)
{
    if (!inBatch_)
        return;

    inBatch_ = false;

    if (!sr_glOut)
        return;

    InitGL();

    // Flush lines first (they're typically drawn behind quads)
    if (lineCount_ > 0)
    {
        FlushLines();
    }

    // Flush quads
    if (quadCount_ > 0)
    {
        FlushQuads(textured);
    }
}

void rSpriteBatch::FlushQuads(bool textured)
{
    // Use uber shader with feature flags
    rShader* shader = rShaderManager::Instance().Get(rShaderManager::SHADER_UBER);

    if (!shader || !shader->IsValid())
        return;

    shader->Use();

    // Set feature flags for the uber shader
    shader->SetUniform("uUseLighting", 0);
    shader->SetUniform("uUseTexture", textured ? 1 : 0);
    shader->SetUniform("uUseVertexColor", 1);
    shader->SetUniform("uAlphaTest", 0);

    // Disable all clip planes for 2D rendering
    shader->SetUniform("uClipPlane0Enabled", 0);
    shader->SetUniform("uClipPlane1Enabled", 0);
    shader->SetUniform("uClipPlane2Enabled", 0);
    shader->SetUniform("uClipPlane3Enabled", 0);
    shader->SetUniform("uClipPlane4Enabled", 0);
    shader->SetUniform("uClipPlane5Enabled", 0);
    shader->SetUniform("uClipPlane6Enabled", 0);
    shader->SetUniform("uClipPlane7Enabled", 0);

    // Set up identity MVP for 2D rendering (normalized device coordinates)
    glm::mat4 identity(1.0f);
    shader->SetUniformMatrix4("uMVP", glm::value_ptr(identity));
    shader->SetUniformMatrix4("uModelView", glm::value_ptr(identity));
    shader->SetUniformMatrix4("uTexMatrix", glm::value_ptr(identity));

    // Set texture uniform if textured
    if (textured)
    {
        shader->SetUniform("uTexture", 0);
    }

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    // Upload vertex data
    glBufferData(GL_ARRAY_BUFFER,
                 quadVertices_.size() * sizeof(float),
                 quadVertices_.data(),
                 GL_STREAM_DRAW);

    // Draw all quads
    glDrawArrays(GL_TRIANGLES, 0, static_cast<int>(quadCount_ * VERTICES_PER_QUAD));

    glBindVertexArray(0);
}

void rSpriteBatch::FlushLines()
{
    // Use uber shader with feature flags for lines
    rShader* shader = rShaderManager::Instance().Get(rShaderManager::SHADER_UBER);

    if (!shader || !shader->IsValid())
        return;

    shader->Use();

    // Set feature flags for the uber shader (no texture, no lighting)
    shader->SetUniform("uUseLighting", 0);
    shader->SetUniform("uUseTexture", 0);
    shader->SetUniform("uUseVertexColor", 1);
    shader->SetUniform("uAlphaTest", 0);

    // Disable all clip planes for 2D rendering
    shader->SetUniform("uClipPlane0Enabled", 0);
    shader->SetUniform("uClipPlane1Enabled", 0);
    shader->SetUniform("uClipPlane2Enabled", 0);
    shader->SetUniform("uClipPlane3Enabled", 0);
    shader->SetUniform("uClipPlane4Enabled", 0);
    shader->SetUniform("uClipPlane5Enabled", 0);
    shader->SetUniform("uClipPlane6Enabled", 0);
    shader->SetUniform("uClipPlane7Enabled", 0);

    // Set up identity MVP for 2D rendering (normalized device coordinates)
    glm::mat4 identity(1.0f);
    shader->SetUniformMatrix4("uMVP", glm::value_ptr(identity));
    shader->SetUniformMatrix4("uModelView", glm::value_ptr(identity));

    glBindVertexArray(lineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);

    // Upload vertex data
    glBufferData(GL_ARRAY_BUFFER,
                 lineVertices_.size() * sizeof(float),
                 lineVertices_.data(),
                 GL_STREAM_DRAW);

    // Draw all lines
    glDrawArrays(GL_LINES, 0, static_cast<int>(lineCount_ * VERTICES_PER_LINE));

    glBindVertexArray(0);
}

#endif // DEDICATED
