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

#include "rInstancedMesh.h"
#include "rScreen.h"
#include "rRender.h"
#include "rGL.h"

#include <cstring>

#ifndef DEDICATED

rInstancedMesh::rInstancedMesh()
    : vao_(0)
    , vbo_(0)
    , ebo_(0)
    , instanceVbo_(0)
    , vertexCount_(0)
    , indexCount_(0)
    , instanceVboCapacity_(0)
{
}

rInstancedMesh::~rInstancedMesh()
{
    Invalidate();
}

void rInstancedMesh::Invalidate()
{
    if (vao_ != 0)
    {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
    if (vbo_ != 0)
    {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (ebo_ != 0)
    {
        glDeleteBuffers(1, &ebo_);
        ebo_ = 0;
    }
    if (instanceVbo_ != 0)
    {
        glDeleteBuffers(1, &instanceVbo_);
        instanceVbo_ = 0;
    }
    vertexCount_ = 0;
    indexCount_ = 0;
    instanceVboCapacity_ = 0;  // ITERATION 13: Reset capacity
    instances_.clear();
}

void rInstancedMesh::BuildMesh(const void* vertices, int vertexCount, int vertexSize,
                                const unsigned int* indices, int indexCount)
{
    if (!sr_glOut || vertexCount <= 0 || !vertices)
    {
        return;
    }

    // Clean up any existing buffers
    Invalidate();

    vertexCount_ = vertexCount;
    indexCount_ = indexCount;

    // Create VAO
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);

    // Create and fill vertex buffer
    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, vertexCount * vertexSize, vertices, GL_STATIC_DRAW);

    // Setup vertex attributes
    SetupAttributes(vertexSize);

    // Create index buffer if needed
    if (indices && indexCount > 0)
    {
        glGenBuffers(1, &ebo_);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexCount * sizeof(unsigned int), indices, GL_STATIC_DRAW);
    }

    // Create instance buffer
    glGenBuffers(1, &instanceVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo_);
    // Allocate with dynamic usage, will be updated each frame
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);

    // Setup instance attributes (locations 4-7 for mat4, location 8 for color)
    // Transform matrix takes 4 vec4 attribute slots
    for (int i = 0; i < 4; i++)
    {
        glEnableVertexAttribArray(4 + i);
        glVertexAttribPointer(4 + i, 4, GL_FLOAT, GL_FALSE, sizeof(rInstanceData),
                              (void*)(offsetof(rInstanceData, transform) + sizeof(float) * 4 * i));
        glVertexAttribDivisor(4 + i, 1);  // One per instance
    }
    // Instance color
    glEnableVertexAttribArray(8);
    glVertexAttribPointer(8, 4, GL_FLOAT, GL_FALSE, sizeof(rInstanceData),
                          (void*)offsetof(rInstanceData, color));
    glVertexAttribDivisor(8, 1);  // One per instance

    glBindVertexArray(0);
}

void rInstancedMesh::SetupAttributes(int vertexSize)
{
    // Assume standard vertex format: position(3f), normal(3f), texcoord(2f or 3f)
    // Attribute 0: position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, vertexSize, (void*)0);

    // Attribute 1: normal (if present)
    if (vertexSize >= 24)  // At least pos + normal
    {
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, vertexSize, (void*)(3 * sizeof(float)));
    }

    // Attribute 2: texcoord (if present)
    if (vertexSize >= 32)  // pos + normal + texcoord
    {
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, vertexSize, (void*)(6 * sizeof(float)));
    }
}

void rInstancedMesh::ClearInstances()
{
    instances_.clear();
}

void rInstancedMesh::AddInstance(const float* transform, float r, float g, float b, float a)
{
    rInstanceData instance;
    std::memcpy(instance.transform, transform, 16 * sizeof(float));
    instance.color[0] = r;
    instance.color[1] = g;
    instance.color[2] = b;
    instance.color[3] = a;
    instances_.push_back(instance);
}

void rInstancedMesh::AddInstance(const float* transform, const float* color)
{
    rInstanceData instance;
    std::memcpy(instance.transform, transform, 16 * sizeof(float));
    std::memcpy(instance.color, color, 4 * sizeof(float));
    instances_.push_back(instance);
}

void rInstancedMesh::Render(GLenum primitiveType)
{
    if (!sr_glOut || vao_ == 0 || instances_.empty())
    {
        return;
    }

    // Prepare for VBO rendering
    sr_PrepareForVBODraw();

    // ITERATION 13: Pre-allocate instance buffer to avoid per-frame orphaning
    size_t requiredInstances = instances_.size();
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo_);

    if (requiredInstances > instanceVboCapacity_)
    {
        // Need to reallocate - allocate with 50% headroom to reduce future reallocations
        instanceVboCapacity_ = static_cast<size_t>(requiredInstances * CAPACITY_FACTOR);

        glBufferData(GL_ARRAY_BUFFER,
                     instanceVboCapacity_ * sizeof(rInstanceData),
                     nullptr,  // Allocate but don't upload yet
                     GL_DYNAMIC_DRAW);
    }

    // Update data without reallocation (uses existing buffer)
    glBufferSubData(GL_ARRAY_BUFFER,
                    0,
                    requiredInstances * sizeof(rInstanceData),
                    instances_.data());

    // Bind VAO and draw
    glBindVertexArray(vao_);

    if (indexCount_ > 0)
    {
        glDrawElementsInstanced(primitiveType, indexCount_, GL_UNSIGNED_INT, nullptr,
                                static_cast<GLsizei>(instances_.size()));
    }
    else
    {
        glDrawArraysInstanced(primitiveType, 0, vertexCount_,
                              static_cast<GLsizei>(instances_.size()));
    }

    glBindVertexArray(0);
}

#endif // DEDICATED
