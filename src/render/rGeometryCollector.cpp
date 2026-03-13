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
#include "rGeometryCollector.h"

#ifndef DEDICATED
#include "rGL.h"
#endif

rGeometryCollector::rGeometryCollector()
    : target_(nullptr)
    , collecting_(false)
    , primitiveMode_(0)
{
    currentColor_[0] = currentColor_[1] = currentColor_[2] = currentColor_[3] = 1.0f;
    currentTexCoord_[0] = currentTexCoord_[1] = 0.0f;
}

rGeometryCollector& rGeometryCollector::Instance()
{
    static rGeometryCollector instance;
    return instance;
}

void rGeometryCollector::BeginCollection(rStaticMesh& target)
{
    Instance().BeginCollectionInternal(target);
}

void rGeometryCollector::EndCollection()
{
    Instance().EndCollectionInternal();
}

bool rGeometryCollector::IsCollecting()
{
    return Instance().collecting_;
}

void rGeometryCollector::BeginPrimitive(int mode)
{
    Instance().BeginPrimitiveInternal(mode);
}

void rGeometryCollector::EndPrimitive()
{
    Instance().EndPrimitiveInternal();
}

void rGeometryCollector::AddVertex(float x, float y, float z)
{
    Instance().AddVertexInternal(x, y, z);
}

void rGeometryCollector::SetColor(float r, float g, float b, float a)
{
    Instance().SetColorInternal(r, g, b, a);
}

void rGeometryCollector::SetTexCoord(float u, float v)
{
    Instance().SetTexCoordInternal(u, v);
}

void rGeometryCollector::BeginCollectionInternal(rStaticMesh& target)
{
    if (collecting_)
    {
        return;
    }

    target_ = &target;
    collecting_ = true;
    primitiveMode_ = 0;
    primitiveVertices_.clear();

    // Reset attributes
    currentColor_[0] = currentColor_[1] = currentColor_[2] = currentColor_[3] = 1.0f;
    currentTexCoord_[0] = currentTexCoord_[1] = 0.0f;

    // Start collection on target mesh
    target_->BeginCollection();
}

void rGeometryCollector::EndCollectionInternal()
{
    if (!collecting_ || !target_)
    {
        return;
    }

    // Flush any pending primitive
    if (primitiveMode_ != 0)
    {
        EndPrimitiveInternal();
    }

    // Finalize the mesh
    target_->EndCollection();

    target_ = nullptr;
    collecting_ = false;
}

void rGeometryCollector::BeginPrimitiveInternal(int mode)
{
    if (!collecting_)
    {
        return;
    }

    // Flush any previous primitive
    if (primitiveMode_ != 0)
    {
        EndPrimitiveInternal();
    }

    primitiveMode_ = mode;
    primitiveVertices_.clear();
}

void rGeometryCollector::EndPrimitiveInternal()
{
    if (!collecting_ || !target_ || primitiveMode_ == 0)
    {
        return;
    }

#ifndef DEDICATED
    // Convert primitive to triangles based on mode
    switch (primitiveMode_)
    {
    case GL_QUADS:
        FlushQuads();
        break;
    case GL_TRIANGLES:
        FlushTriangles();
        break;
    case GL_TRIANGLE_FAN:
        FlushTriangleFan();
        break;
    case GL_TRIANGLE_STRIP:
        FlushTriangleStrip();
        break;
    default:
        // Unsupported primitive - ignore
        break;
    }
#endif

    primitiveMode_ = 0;
    primitiveVertices_.clear();
}

void rGeometryCollector::AddVertexInternal(float x, float y, float z)
{
    if (!collecting_ || primitiveMode_ == 0)
    {
        return;
    }

    rStaticVertex v;
    v.position[0] = x;
    v.position[1] = y;
    v.position[2] = z;
    v.texcoord[0] = currentTexCoord_[0];
    v.texcoord[1] = currentTexCoord_[1];
    v.color[0] = currentColor_[0];
    v.color[1] = currentColor_[1];
    v.color[2] = currentColor_[2];
    v.color[3] = currentColor_[3];

    primitiveVertices_.push_back(v);
}

void rGeometryCollector::SetColorInternal(float r, float g, float b, float a)
{
    currentColor_[0] = r;
    currentColor_[1] = g;
    currentColor_[2] = b;
    currentColor_[3] = a;
}

void rGeometryCollector::SetTexCoordInternal(float u, float v)
{
    currentTexCoord_[0] = u;
    currentTexCoord_[1] = v;
}

void rGeometryCollector::FlushQuads()
{
    // Convert quads to triangles
    // Each quad is 4 vertices: v0, v1, v2, v3
    // Triangles: (v0, v1, v2), (v0, v2, v3)
    size_t numQuads = primitiveVertices_.size() / 4;
    for (size_t i = 0; i < numQuads; i++)
    {
        size_t base = i * 4;
        target_->AddQuad(primitiveVertices_[base],
                         primitiveVertices_[base + 1],
                         primitiveVertices_[base + 2],
                         primitiveVertices_[base + 3]);
    }
}

void rGeometryCollector::FlushTriangles()
{
    // Direct triangle output
    size_t numTris = primitiveVertices_.size() / 3;
    for (size_t i = 0; i < numTris; i++)
    {
        size_t base = i * 3;
        target_->AddTriangle(primitiveVertices_[base],
                             primitiveVertices_[base + 1],
                             primitiveVertices_[base + 2]);
    }
}

void rGeometryCollector::FlushTriangleFan()
{
    // Triangle fan: first vertex is center, subsequent form fan
    // Triangles: (v0, v1, v2), (v0, v2, v3), (v0, v3, v4), ...
    if (primitiveVertices_.size() < 3)
    {
        return;
    }

    const rStaticVertex& center = primitiveVertices_[0];
    for (size_t i = 1; i < primitiveVertices_.size() - 1; i++)
    {
        target_->AddTriangle(center,
                             primitiveVertices_[i],
                             primitiveVertices_[i + 1]);
    }
}

void rGeometryCollector::FlushTriangleStrip()
{
    // Triangle strip: alternating winding
    // Triangles: (v0, v1, v2), (v2, v1, v3), (v2, v3, v4), ...
    if (primitiveVertices_.size() < 3)
    {
        return;
    }

    for (size_t i = 0; i < primitiveVertices_.size() - 2; i++)
    {
        if (i % 2 == 0)
        {
            target_->AddTriangle(primitiveVertices_[i],
                                 primitiveVertices_[i + 1],
                                 primitiveVertices_[i + 2]);
        }
        else
        {
            target_->AddTriangle(primitiveVertices_[i + 1],
                                 primitiveVertices_[i],
                                 primitiveVertices_[i + 2]);
        }
    }
}
