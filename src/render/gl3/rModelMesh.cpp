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
#include "rModelMesh.h"

#ifndef DEDICATED
#include "rGL.h"
#include "rBufferManager.h"
#include "rShader.h"
#include "rRender.h"
#include "rRenderStateCache.h"
#endif

rModelMesh::rModelMesh()
    : vao_(0)
    , vbo_(0)
    , ibo_(0)
    , vertexCount_(0)
    , indexCount_(0)
    , triangleCount_(0)
    , valid_(false)
    , useIndices_(false)
{
}

rModelMesh::~rModelMesh()
{
    Release();
}

void rModelMesh::Release()
{
#ifndef DEDICATED
    if (vao_ || vbo_ || ibo_)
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
            if (ibo_)
            {
                rBufferManager::Instance().DeleteVBO(ibo_);
            }
        }
        vao_ = vbo_ = ibo_ = 0;
    }
#endif
    vertexCount_ = 0;
    indexCount_ = 0;
    triangleCount_ = 0;
    valid_ = false;
    useIndices_ = false;
}

void rModelMesh::SetupVAO()
{
#ifndef DEDICATED
    // Vertex format: position (3f), normal (3f), texcoord (3f)
    // Total: 9 floats = 36 bytes per vertex
    const int stride = sizeof(rModelVertex);

    // Bind VAO and VBO
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    // Position attribute (location 0)
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(rModelVertex, position)));

    // Normal attribute (location 3 - matching rBufferManager convention)
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(rModelVertex, normal)));

    // Texcoord attribute (location 2)
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(rModelVertex, texcoord)));

    // Bind IBO if using indices
    if (useIndices_ && ibo_)
    {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_);
    }

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    if (useIndices_)
    {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
#endif
}

bool rModelMesh::Build(const std::vector<rModelVertex>& vertices,
                       const std::vector<unsigned int>& indices)
{
#ifndef DEDICATED
    // Release any existing resources
    Release();

    if (vertices.empty() || indices.empty())
    {
        return false;
    }

    // Create VBO for vertices
    vbo_ = rBufferManager::Instance().CreateVBO(
        vertices.size() * sizeof(rModelVertex),
        GL_STATIC_DRAW);

    if (!vbo_)
    {
        return false;
    }

    // Upload vertex data
    rBufferManager::Instance().UpdateVBO(vbo_, vertices.data(),
                                          vertices.size() * sizeof(rModelVertex));

    // Create IBO for indices
    ibo_ = rBufferManager::Instance().CreateVBO(
        indices.size() * sizeof(unsigned int),
        GL_STATIC_DRAW);

    if (!ibo_)
    {
        rBufferManager::Instance().DeleteVBO(vbo_);
        vbo_ = 0;
        return false;
    }

    // Upload index data
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 indices.size() * sizeof(unsigned int),
                 indices.data(),
                 GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    // Create VAO
    glGenVertexArrays(1, &vao_);
    if (!vao_)
    {
        rBufferManager::Instance().DeleteVBO(vbo_);
        rBufferManager::Instance().DeleteVBO(ibo_);
        vbo_ = ibo_ = 0;
        return false;
    }

    vertexCount_ = static_cast<int>(vertices.size());
    indexCount_ = static_cast<int>(indices.size());
    triangleCount_ = indexCount_ / 3;
    useIndices_ = true;

    SetupVAO();
    valid_ = true;

    return true;
#else
    return false;
#endif
}

bool rModelMesh::Build(const std::vector<rModelVertex>& vertices)
{
#ifndef DEDICATED
    // Release any existing resources
    Release();

    if (vertices.empty())
    {
        return false;
    }

    // Create VBO for vertices
    vbo_ = rBufferManager::Instance().CreateVBO(
        vertices.size() * sizeof(rModelVertex),
        GL_STATIC_DRAW);

    if (!vbo_)
    {
        return false;
    }

    // Upload vertex data
    rBufferManager::Instance().UpdateVBO(vbo_, vertices.data(),
                                          vertices.size() * sizeof(rModelVertex));

    // Create VAO
    glGenVertexArrays(1, &vao_);
    if (!vao_)
    {
        rBufferManager::Instance().DeleteVBO(vbo_);
        vbo_ = 0;
        return false;
    }

    vertexCount_ = static_cast<int>(vertices.size());
    indexCount_ = 0;
    triangleCount_ = vertexCount_ / 3;
    useIndices_ = false;

    SetupVAO();
    valid_ = true;

    return true;
#else
    return false;
#endif
}

void rModelMesh::Render()
{
#ifndef DEDICATED
    if (!valid_ || !vao_)
    {
        return;
    }

    // Prepare shader and uniforms for VBO drawing
    sr_PrepareForVBODraw();

    glBindVertexArray(vao_);

    if (useIndices_)
    {
        glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr);
    }
    else
    {
        glDrawArrays(GL_TRIANGLES, 0, vertexCount_);
    }

    glBindVertexArray(0);

    // Invalidate render state cache since VBO rendering may have changed GL state
    rRenderStateCache::Instance().Invalidate();
#endif
}
