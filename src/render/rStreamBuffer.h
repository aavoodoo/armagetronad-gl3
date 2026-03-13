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

#ifndef RSTREAMBUFFER_H
#define RSTREAMBUFFER_H

#include "rVertex.h"
#include <cstddef>
#include <cstdint>
#include <vector>

//! @file rStreamBuffer.h
//! Triple-buffered streaming vertex buffer for dynamic geometry.
//!
//! Uses triple-buffering to avoid GPU-CPU sync stalls:
//! - Buffer N: Currently being rendered by GPU
//! - Buffer N+1: Being uploaded by CPU
//! - Buffer N+2: Ready for next frame's uploads
//!
//! Automatically grows capacity as needed.

//=============================================================================
// Stream buffer
//=============================================================================

//! Triple-buffered streaming vertex buffer for per-frame dynamic geometry.
//!
//! Usage:
//! 1. Call BeginFrame() at start of frame
//! 2. Reserve() space, get write pointer, fill data
//! 3. Call Upload() to send to GPU
//! 4. Bind() and draw
//!
class rStreamBuffer
{
public:
    //! Create stream buffer with initial capacity (in vertices)
    explicit rStreamBuffer(size_t initialCapacity = 4096);
    ~rStreamBuffer();

    // Non-copyable
    rStreamBuffer(const rStreamBuffer&) = delete;
    rStreamBuffer& operator=(const rStreamBuffer&) = delete;

    // Movable
    rStreamBuffer(rStreamBuffer&& other) noexcept;
    rStreamBuffer& operator=(rStreamBuffer&& other) noexcept;

    //! Begin new frame (cycles to next buffer)
    void BeginFrame();

    //! Reserve space for vertices, returns pointer to write data
    //! Returns nullptr if allocation fails
    //! @param vertexCount Number of vertices to reserve
    //! @param outOffset Output: offset in buffer (for drawing)
    rVertex20* Reserve(size_t vertexCount, size_t* outOffset = nullptr);

    //! Reserve space for lit vertices
    rVertexLit32* ReserveLit(size_t vertexCount, size_t* outOffset = nullptr);

    //! Get current write position (for tracking what's been written)
    size_t GetWritePosition() const { return writePosition_; }

    //! Upload all reserved data to GPU
    //! Returns bytes uploaded
    size_t Upload();

    //! Bind buffer for rendering
    void Bind();

    //! Unbind buffer
    void Unbind();

    //! Get VAO for rVertex20 format
    uint32_t GetVAO() const { return vao_; }

    //! Get VAO for rVertexLit32 format
    uint32_t GetLitVAO() const { return litVao_; }

    //! Get current buffer capacity (in bytes)
    size_t GetCapacity() const { return capacity_; }

    //! Get bytes used this frame
    size_t GetBytesUsed() const { return writePosition_; }

    //! Get total bytes uploaded this frame
    size_t GetBytesUploaded() const { return bytesUploaded_; }

    //! Release GPU resources
    void ReleaseGPU();

    //! Check if GPU resources are allocated
    bool HasGPUResources() const { return vbo_[0] != 0; }

private:
    static const int BUFFER_COUNT = 3;

    //! GPU buffer resources
    uint32_t vbo_[BUFFER_COUNT];
    uint32_t vao_;      //!< VAO for rVertex20
    uint32_t litVao_;   //!< VAO for rVertexLit32

    //! Sync objects to avoid writing to buffer still in use
    void* fences_[BUFFER_COUNT]; // GLsync

    //! Current buffer index
    int currentBuffer_;

    //! Buffer capacity (in bytes)
    size_t capacity_;

    //! Current write position (in bytes)
    size_t writePosition_;

    //! Bytes uploaded this frame
    size_t bytesUploaded_;

    //! CPU staging buffer
    std::vector<uint8_t> stagingBuffer_;

    //! Wait for buffer to be available
    void WaitForBuffer(int index);

    //! Ensure capacity for additional bytes
    void EnsureCapacity(size_t additionalBytes);

    //! Create GPU resources
    void CreateGPUResources();

    //! Setup VAO for rVertex20
    void SetupVAO();

    //! Setup VAO for rVertexLit32
    void SetupLitVAO();
};

//=============================================================================
// Streaming geometry collector
//=============================================================================

//! Convenience class for collecting streaming geometry into a stream buffer.
//! Handles primitive conversion (quads to triangles, etc.)
class rStreamingCollector
{
public:
    //! Create collector using a stream buffer
    explicit rStreamingCollector(rStreamBuffer& buffer);

    //! Reset for new batch
    void Begin();

    //! Add triangles
    void AddTriangles(const rVertex20* vertices, size_t count);

    //! Add a single triangle
    void AddTriangle(const rVertex20& v0, const rVertex20& v1, const rVertex20& v2);

    //! Add a quad (converted to 2 triangles)
    void AddQuad(const rVertex20& v0, const rVertex20& v1, const rVertex20& v2,
                 const rVertex20& v3);

    //! Add triangle fan
    void AddTriangleFan(const rVertex20* vertices, size_t count);

    //! Add lines
    void AddLines(const rVertex20* vertices, size_t count);

    //! Add line strip
    void AddLineStrip(const rVertex20* vertices, size_t count);

    //! Get base offset for drawing
    size_t GetBaseOffset() const { return baseOffset_; }

    //! Get vertex count added
    size_t GetVertexCount() const { return vertexCount_; }

private:
    rStreamBuffer& buffer_;
    size_t baseOffset_;
    size_t vertexCount_;
};

#endif // RSTREAMBUFFER_H
