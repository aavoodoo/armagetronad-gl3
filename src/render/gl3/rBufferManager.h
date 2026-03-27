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

#ifndef RBUFFERMANAGER_H
#define RBUFFERMANAGER_H

#include "defs.h"
#include <vector>
#include <set>

#ifndef DEDICATED
#include "rGL.h"
#endif

//! Vertex format specification for VAO setup
struct rVertexFormat
{
    bool hasPosition;     //!< vec3 position (location 0)
    bool hasColor;        //!< vec4 color (location 1)
    bool hasTexCoord;     //!< vec2/vec3 texcoord (location 2)
    bool hasNormal;       //!< vec3 normal (location 3)
    int texCoordSize;     //!< 2 or 3 components for texcoord

    rVertexFormat()
        : hasPosition(true)
        , hasColor(false)
        , hasTexCoord(false)
        , hasNormal(false)
        , texCoordSize(2)
    {
    }

    //! Calculate stride (total bytes per vertex)
    int GetStride() const;

    //! Calculate offset of each attribute
    int GetPositionOffset() const { return 0; }
    int GetColorOffset() const;
    int GetTexCoordOffset() const;
    int GetNormalOffset() const;
};

//! Manages VBO and VAO creation/destruction
class rBufferManager
{
public:
    //! Get singleton instance
    static rBufferManager& Instance();

    //! Create a VAO with specified vertex format
    //! @return VAO id, or 0 on failure
    unsigned int CreateVAO(const rVertexFormat& format);

    //! Create a VBO
    //! @param size Initial size in bytes
    //! @param usage GL_STATIC_DRAW, GL_DYNAMIC_DRAW, or GL_STREAM_DRAW
    //! @return VBO id, or 0 on failure
    unsigned int CreateVBO(size_t size, unsigned int usage);

    //! Delete a VAO
    void DeleteVAO(unsigned int vao);

    //! Delete a VBO
    void DeleteVBO(unsigned int vbo);

    //! Update VBO data
    //! @param vbo VBO id
    //! @param data Pointer to data
    //! @param size Size in bytes
    //! @param offset Offset in bytes (0 for full update)
    void UpdateVBO(unsigned int vbo, const void* data, size_t size, size_t offset = 0);

    //! Orphan VBO (allocate new storage, discard old)
    //! Useful for streaming updates to avoid sync
    void OrphanVBO(unsigned int vbo, size_t size, unsigned int usage);

    //! Bind a VAO
    void BindVAO(unsigned int vao);

    //! Unbind VAO
    void UnbindVAO();

    //! Clear all buffers (call on context loss)
    //! This releases all tracked GL resources
    void Clear();

    //! Check if GL context is currently valid
    bool IsContextValid() const { return contextValid_; }

    //! Mark context as invalid (call before context destruction)
    void InvalidateContext() { contextValid_ = false; }

    //! Mark context as valid (call after context creation)
    void ValidateContext() { contextValid_ = true; }

private:
    rBufferManager();
    ~rBufferManager();

    unsigned int boundVAO_;
    bool contextValid_;
    std::set<unsigned int> trackedVAOs_;
    std::set<unsigned int> trackedVBOs_;
};

//! Deferred resource deletion for frame-in-flight safety
//! Resources are deleted N frames after queuing to ensure GPU is finished
//! This is critical for future Vulkan migration and prevents GPU crashes
class rResourceDeferredDelete
{
public:
    //! Get singleton instance
    static rResourceDeferredDelete& Instance();

    //! Queue VBO for deletion after N frames
    //! @param vbo VBO handle to delete
    //! @param framesDelay Number of frames to wait (default 2)
    void DeleteVBO(unsigned int vbo, int framesDelay = 2);

    //! Queue VAO for deletion after N frames
    //! @param vao VAO handle to delete
    //! @param framesDelay Number of frames to wait (default 2)
    void DeleteVAO(unsigned int vao, int framesDelay = 2);

    //! Process frame-based deletions (call once per frame)
    void ProcessFrame();

    //! Immediate cleanup (for shutdown)
    void Clear();

private:
    rResourceDeferredDelete() = default;

    enum ResourceType { VBO, VAO };

    struct PendingDelete {
        unsigned int handle;
        int framesRemaining;
        ResourceType type;
    };

    std::vector<PendingDelete> pending_;
    uint64_t frameCounter_ = 0;
};

//! Immediate mode batch - collects vertices and flushes to VBO
//! Replaces glBegin/glEnd patterns
class rImmediateBatch
{
public:
    rImmediateBatch();
    ~rImmediateBatch();

    //! Begin collecting vertices
    //! @param mode GL_TRIANGLES, GL_LINES, GL_TRIANGLE_STRIP, etc.
    void Begin(unsigned int mode);

    //! Add vertex position (2D)
    void Vertex2(float x, float y);

    //! Add vertex position (3D)
    void Vertex(float x, float y, float z);

    //! Set current color (applies to subsequent vertices)
    void Color(float r, float g, float b, float a);

    //! Set current texcoord (2D)
    void TexCoord(float u, float v);

    //! Set current texcoord (3D)
    void TexCoord3(float u, float v, float w);

    //! Set current normal
    void Normal(float x, float y, float z);

    //! End collecting and flush to GPU
    void End();

    //! Check if currently collecting vertices
    bool IsActive() const { return active_; }

    //! Get current primitive mode
    unsigned int GetMode() const { return mode_; }

    //! Get vertex count
    size_t GetVertexCount() const;

    //! Release GL resources (call on context loss)
    //! After calling this, the batch will recreate buffers on next use
    void Release();

private:
    //! Flush vertices to VBO and draw
    void Flush();

    //! Convert quads to triangles
    void ConvertQuadsToTriangles();

    //! Convert quad strip to triangles
    void ConvertQuadStripToTriangles();

    //! Ensure VBO/VAO are created
    void EnsureBuffers();

    // Vertex data storage
    std::vector<float> vertices_;

    // Issue 7: Pre-allocated conversion buffer to avoid per-frame allocation
    std::vector<float> conversionBuffer_;

    // Current attribute state
    float currentColor_[4];
    float currentTexCoord_[3];
    float currentNormal_[3];

    // GL objects
    unsigned int vao_;
    unsigned int vbo_;
    size_t vboSize_;

    // State
    unsigned int mode_;
    bool active_;
    bool hasColor_;
    bool hasTexCoord_;
    bool hasNormal_;
    int texCoordSize_;
};

#endif // RBUFFERMANAGER_H
