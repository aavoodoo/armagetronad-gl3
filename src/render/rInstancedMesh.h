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

#ifndef RINSTANCEDMESH_H
#define RINSTANCEDMESH_H

#include "rGL.h"
#include <vector>

#ifndef DEDICATED

//! Per-instance data for instanced rendering
struct rInstanceData
{
    float transform[16];  //!< 4x4 model matrix
    float color[4];       //!< RGBA color
};

//! Manages instanced rendering of a mesh
//! Uses instance buffer to render multiple copies of the same geometry
//! with different transforms and colors in a single draw call
class rInstancedMesh
{
public:
    rInstancedMesh();
    ~rInstancedMesh();

    //! Build the base mesh geometry (call once)
    //! @param vertices Interleaved vertex data (position, normal, texcoord)
    //! @param vertexCount Number of vertices
    //! @param vertexSize Size of each vertex in bytes
    //! @param indices Optional index data
    //! @param indexCount Number of indices (0 if not using indices)
    void BuildMesh(const void* vertices, int vertexCount, int vertexSize,
                   const unsigned int* indices = nullptr, int indexCount = 0);

    //! Clear instance data for new frame
    void ClearInstances();

    //! Add an instance with the given transform and color
    //! @param transform 4x4 column-major model matrix
    //! @param r, g, b, a Color components
    void AddInstance(const float* transform, float r, float g, float b, float a = 1.0f);

    //! Add an instance with the given transform and color array
    void AddInstance(const float* transform, const float* color);

    //! Upload instance data and render all instances
    //! @param primitiveType GL primitive type (e.g., GL_TRIANGLES)
    void Render(GLenum primitiveType = GL_TRIANGLES);

    //! Check if mesh geometry is built
    bool IsBuilt() const { return vao_ != 0; }

    //! Get number of instances queued for rendering
    int GetInstanceCount() const { return static_cast<int>(instances_.size()); }

    //! Invalidate the mesh (forces rebuild)
    void Invalidate();

private:
    GLuint vao_;              //!< Vertex array object
    GLuint vbo_;              //!< Vertex buffer object (geometry)
    GLuint ebo_;              //!< Element buffer object (indices)
    GLuint instanceVbo_;      //!< Instance buffer object (per-instance data)

    int vertexCount_;         //!< Number of vertices
    int indexCount_;          //!< Number of indices (0 if not indexed)

    std::vector<rInstanceData> instances_;  //!< Instance data for current frame

    // ITERATION 13: Instance buffer pre-allocation to avoid per-frame orphaning
    size_t instanceVboCapacity_;            //!< Allocated capacity in instance VBO
    static constexpr float CAPACITY_FACTOR = 1.5f;  //!< Headroom multiplier (50% extra)

    //! Setup vertex attributes for instanced rendering
    void SetupAttributes(int vertexSize);
};

#endif // DEDICATED

#endif // RINSTANCEDMESH_H
