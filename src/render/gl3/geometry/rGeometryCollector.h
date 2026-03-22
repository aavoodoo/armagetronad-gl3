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

#ifndef RGEOMETRYCOLLECTOR_H
#define RGEOMETRYCOLLECTOR_H

#include "defs.h"
#include "rStaticMesh.h"

//! Global geometry collector that intercepts immediate mode calls
//! and builds a static mesh. Used to convert display list patterns
//! to VBO-based rendering.
//!
//! Usage:
//! 1. Create a rStaticMesh to receive geometry
//! 2. Call rGeometryCollector::BeginCollection(mesh)
//! 3. Execute rendering code using BeginQuads/TexVertex/RenderEnd
//! 4. Call rGeometryCollector::EndCollection()
//! 5. The mesh is now built and ready for rendering
class rGeometryCollector
{
public:
    //! Begin collecting geometry into a static mesh
    //! While collecting, immediate mode calls are captured
    static void BeginCollection(rStaticMesh& target);

    //! End collection and finalize the mesh
    static void EndCollection();

    //! Check if currently collecting
    static bool IsCollecting();

    //! Called by Begin* functions to record primitive start
    //! @param mode GL_QUADS, GL_TRIANGLES, GL_TRIANGLE_FAN, etc.
    static void BeginPrimitive(int mode);

    //! Called by RenderEnd to record primitive end
    static void EndPrimitive();

    //! Add a vertex with current attributes
    static void AddVertex(float x, float y, float z);

    //! Set current color (for subsequent vertices)
    static void SetColor(float r, float g, float b, float a);

    //! Set current texture coordinate (for subsequent vertices)
    static void SetTexCoord(float u, float v);

    //! Get singleton instance
    static rGeometryCollector& Instance();

private:
    rGeometryCollector();

    void BeginCollectionInternal(rStaticMesh& target);
    void EndCollectionInternal();
    void BeginPrimitiveInternal(int mode);
    void EndPrimitiveInternal();
    void AddVertexInternal(float x, float y, float z);
    void SetColorInternal(float r, float g, float b, float a);
    void SetTexCoordInternal(float u, float v);

    void FlushQuads();
    void FlushTriangles();
    void FlushTriangleFan();
    void FlushTriangleStrip();

    rStaticMesh* target_;
    bool collecting_;
    int primitiveMode_;

    // Current vertex attributes
    float currentColor_[4];
    float currentTexCoord_[2];

    // Accumulated vertices for current primitive
    std::vector<rStaticVertex> primitiveVertices_;
};

//! RAII helper for geometry collection
class rGeometryCollectionScope
{
public:
    explicit rGeometryCollectionScope(rStaticMesh& target)
    {
        rGeometryCollector::BeginCollection(target);
    }

    ~rGeometryCollectionScope()
    {
        rGeometryCollector::EndCollection();
    }

private:
    rGeometryCollectionScope(const rGeometryCollectionScope&) = delete;
    rGeometryCollectionScope& operator=(const rGeometryCollectionScope&) = delete;
};

#endif // RGEOMETRYCOLLECTOR_H
