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
#include "rStaticMesh.h"

#ifndef DEDICATED
#include "rGL.h"
#include "rBufferManager.h"
#include "rRender.h"
#include "rRenderStateCache.h"
#endif

rStaticMesh::rStaticMesh()
    : vao_(0)
    , vbo_(0)
    , triangleCount_(0)
    , collecting_(false)
    , built_(false)
{
}

rStaticMesh::~rStaticMesh()
{
    Release();
}

void rStaticMesh::Release()
{
#ifndef DEDICATED
    if (vao_ || vbo_)
    {
        if (rBufferManager::Instance().IsContextValid())
        {
            if (vao_)
            {
                rBufferManager::Instance().DeleteVAO(vao_);
            }
            if (vbo_)
            {
                rBufferManager::Instance().DeleteVBO(vbo_);
            }
        }
        vao_ = vbo_ = 0;
    }
#endif
    triangleCount_ = 0;
    built_ = false;
}

void rStaticMesh::Invalidate()
{
    Release();
}

void rStaticMesh::BeginCollection()
{
    // Clear existing data
    vertices_.clear();
    triangleCount_ = 0;
    collecting_ = true;
    built_ = false;
}

void rStaticMesh::AddQuad(const rStaticVertex& v0, const rStaticVertex& v1,
                          const rStaticVertex& v2, const rStaticVertex& v3)
{
    if (!collecting_)
    {
        return;
    }

    // Convert quad to 2 triangles (CCW winding)
    // Triangle 1: v0, v1, v2
    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);

    // Triangle 2: v0, v2, v3
    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);

    triangleCount_ += 2;
}

void rStaticMesh::AddTriangle(const rStaticVertex& v0, const rStaticVertex& v1,
                              const rStaticVertex& v2)
{
    if (!collecting_)
    {
        return;
    }

    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);

    triangleCount_++;
}

void rStaticMesh::AddTriangleFan(const rStaticVertex& center,
                                  const std::vector<rStaticVertex>& ring)
{
    if (!collecting_ || ring.size() < 2)
    {
        return;
    }

    // Create triangles from center to each edge of the ring
    for (size_t i = 0; i < ring.size() - 1; i++)
    {
        vertices_.push_back(center);
        vertices_.push_back(ring[i]);
        vertices_.push_back(ring[i + 1]);
        triangleCount_++;
    }

    // Close the fan
    vertices_.push_back(center);
    vertices_.push_back(ring.back());
    vertices_.push_back(ring.front());
    triangleCount_++;
}

void rStaticMesh::SetupVAO()
{
#ifndef DEDICATED
    // Vertex format: position (3f), texcoord (2f), color (4f)
    // Total: 9 floats = 36 bytes per vertex
    const int stride = sizeof(rStaticVertex);

    // Bind VAO and VBO
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    // Position attribute (location 0)
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(rStaticVertex, position)));

    // Texcoord attribute (location 2)
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(rStaticVertex, texcoord)));

    // Color attribute (location 1)
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(rStaticVertex, color)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
#endif
}

bool rStaticMesh::EndCollection()
{
#ifndef DEDICATED
    collecting_ = false;

    if (vertices_.empty())
    {
        return false;
    }

    // Release any existing GPU resources
    Release();

    // Create VBO
    vbo_ = rBufferManager::Instance().CreateVBO(
        vertices_.size() * sizeof(rStaticVertex),
        GL_STATIC_DRAW);

    if (!vbo_)
    {
        return false;
    }

    // Upload vertex data
    rBufferManager::Instance().UpdateVBO(vbo_, vertices_.data(),
                                          vertices_.size() * sizeof(rStaticVertex));

    // Create VAO
    glGenVertexArrays(1, &vao_);
    if (!vao_)
    {
        rBufferManager::Instance().DeleteVBO(vbo_);
        vbo_ = 0;
        return false;
    }

    SetupVAO();
    built_ = true;

    return true;
#else
    collecting_ = false;
    return false;
#endif
}

void rStaticMesh::Render()
{
#ifndef DEDICATED
    if (!built_ || !vao_ || vertices_.empty())
    {
        return;
    }

    // Prepare shader and uniforms for VBO drawing
    sr_PrepareForVBODraw();

    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<int>(vertices_.size()));
    glBindVertexArray(0);

    // Invalidate render state cache since VBO rendering may have changed GL state
    rRenderStateCache::Instance().Invalidate();
#endif
}
