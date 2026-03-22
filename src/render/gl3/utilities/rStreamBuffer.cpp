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

#include "rStreamBuffer.h"

#ifndef DEDICATED
#include "rGL.h"
#endif

#include "tConsole.h"  // For tERR_WARN macro
#include <cstring>

//=============================================================================
// rStreamBuffer implementation
//=============================================================================

rStreamBuffer::rStreamBuffer(size_t initialCapacity)
    : vao_(0)
    , litVao_(0)
    , currentBuffer_(0)
    , capacity_(initialCapacity * sizeof(rVertex20))
    , writePosition_(0)
    , bytesUploaded_(0)
{
    std::memset(vbo_, 0, sizeof(vbo_));
    std::memset(fences_, 0, sizeof(fences_));

    stagingBuffer_.reserve(capacity_);
}

rStreamBuffer::~rStreamBuffer()
{
    ReleaseGPU();
}

rStreamBuffer::rStreamBuffer(rStreamBuffer&& other) noexcept
    : vao_(other.vao_)
    , litVao_(other.litVao_)
    , currentBuffer_(other.currentBuffer_)
    , capacity_(other.capacity_)
    , writePosition_(other.writePosition_)
    , bytesUploaded_(other.bytesUploaded_)
    , stagingBuffer_(std::move(other.stagingBuffer_))
{
    std::memcpy(vbo_, other.vbo_, sizeof(vbo_));
    std::memcpy(fences_, other.fences_, sizeof(fences_));

    std::memset(other.vbo_, 0, sizeof(other.vbo_));
    std::memset(other.fences_, 0, sizeof(other.fences_));
    other.vao_ = 0;
    other.litVao_ = 0;
}

rStreamBuffer& rStreamBuffer::operator=(rStreamBuffer&& other) noexcept
{
    if (this != &other)
    {
        ReleaseGPU();

        std::memcpy(vbo_, other.vbo_, sizeof(vbo_));
        std::memcpy(fences_, other.fences_, sizeof(fences_));
        vao_ = other.vao_;
        litVao_ = other.litVao_;
        currentBuffer_ = other.currentBuffer_;
        capacity_ = other.capacity_;
        writePosition_ = other.writePosition_;
        bytesUploaded_ = other.bytesUploaded_;
        stagingBuffer_ = std::move(other.stagingBuffer_);

        std::memset(other.vbo_, 0, sizeof(other.vbo_));
        std::memset(other.fences_, 0, sizeof(other.fences_));
        other.vao_ = 0;
        other.litVao_ = 0;
    }
    return *this;
}

void rStreamBuffer::CreateGPUResources()
{
#ifndef DEDICATED
    if (vbo_[0] != 0)
        return;

    // Create VBOs
    glGenBuffers(BUFFER_COUNT, vbo_);

    // Initialize each buffer with capacity
    for (int i = 0; i < BUFFER_COUNT; ++i)
    {
        glBindBuffer(GL_ARRAY_BUFFER, vbo_[i]);
        glBufferData(GL_ARRAY_BUFFER, capacity_, nullptr, GL_STREAM_DRAW);
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);

    // Create VAOs
    SetupVAO();
    SetupLitVAO();
#endif
}

void rStreamBuffer::SetupVAO()
{
#ifndef DEDICATED
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_[0]); // Will rebind correct buffer when drawing

    // Position: location 0, vec3 float
    glEnableVertexAttribArray(rVertexAttrib::Position);
    glVertexAttribPointer(rVertexAttrib::Position, 3, GL_FLOAT, GL_FALSE, rVertex20::Stride(),
                          reinterpret_cast<void*>(rVertex20::OffsetPosition()));

    // Color: location 1, vec4 ubyte normalized
    glEnableVertexAttribArray(rVertexAttrib::ColorOrNormal);
    glVertexAttribPointer(rVertexAttrib::ColorOrNormal, 4, GL_UNSIGNED_BYTE, GL_TRUE,
                          rVertex20::Stride(), reinterpret_cast<void*>(rVertex20::OffsetColor()));

    // TexCoord: location 2, vec2 short normalized
    glEnableVertexAttribArray(rVertexAttrib::TexCoordOrColor);
    glVertexAttribPointer(rVertexAttrib::TexCoordOrColor, 2, GL_SHORT, GL_TRUE,
                          rVertex20::Stride(),
                          reinterpret_cast<void*>(rVertex20::OffsetTexCoord()));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
#endif
}

void rStreamBuffer::SetupLitVAO()
{
#ifndef DEDICATED
    glGenVertexArrays(1, &litVao_);
    glBindVertexArray(litVao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_[0]);

    // Position: location 0, vec3 float
    glEnableVertexAttribArray(rVertexAttrib::Position);
    glVertexAttribPointer(rVertexAttrib::Position, 3, GL_FLOAT, GL_FALSE, rVertexLit32::Stride(),
                          reinterpret_cast<void*>(rVertexLit32::OffsetPosition()));

    // Normal: location 1, vec3 byte normalized (+ 1 padding byte)
    glEnableVertexAttribArray(rVertexAttrib::ColorOrNormal);
    glVertexAttribPointer(rVertexAttrib::ColorOrNormal, 3, GL_BYTE, GL_TRUE,
                          rVertexLit32::Stride(),
                          reinterpret_cast<void*>(rVertexLit32::OffsetNormal()));

    // Color: location 2, vec4 ubyte normalized
    glEnableVertexAttribArray(rVertexAttrib::TexCoordOrColor);
    glVertexAttribPointer(rVertexAttrib::TexCoordOrColor, 4, GL_UNSIGNED_BYTE, GL_TRUE,
                          rVertexLit32::Stride(),
                          reinterpret_cast<void*>(rVertexLit32::OffsetColor()));

    // TexCoord: location 3, vec2 short normalized
    glEnableVertexAttribArray(rVertexAttrib::TexCoord);
    glVertexAttribPointer(rVertexAttrib::TexCoord, 2, GL_SHORT, GL_TRUE, rVertexLit32::Stride(),
                          reinterpret_cast<void*>(rVertexLit32::OffsetTexCoord()));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
#endif
}

void rStreamBuffer::WaitForBuffer(int index)
{
#ifndef DEDICATED
    if (fences_[index] != nullptr)
    {
        GLsync fence = static_cast<GLsync>(fences_[index]);
        GLenum result = glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000); // 1 second timeout

        // CRITICAL FIX: Check for timeout or failure
        if (result == GL_TIMEOUT_EXPIRED)
        {
            tERR_WARN("GPU fence timeout - GPU may be stalled. Orphaning buffer " << index);
            // Orphan the buffer by reallocating with nullptr to avoid data corruption
            glBindBuffer(GL_ARRAY_BUFFER, vbo_[index]);
            glBufferData(GL_ARRAY_BUFFER, capacity_, nullptr, GL_STREAM_DRAW);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        }
        else if (result == GL_WAIT_FAILED)
        {
            tERR_WARN("GPU fence wait failed for buffer " << index);
            // Still orphan to be safe
            glBindBuffer(GL_ARRAY_BUFFER, vbo_[index]);
            glBufferData(GL_ARRAY_BUFFER, capacity_, nullptr, GL_STREAM_DRAW);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        }
        // GL_ALREADY_SIGNALED and GL_CONDITION_SATISFIED are success cases

        glDeleteSync(fence);
        fences_[index] = nullptr;
    }
#endif
}

void rStreamBuffer::EnsureCapacity(size_t additionalBytes)
{
#ifndef DEDICATED
    size_t needed = writePosition_ + additionalBytes;
    if (needed <= capacity_)
        return;

    // Grow by 50% or to fit, whichever is larger
    size_t newCapacity = capacity_ + capacity_ / 2;
    if (newCapacity < needed)
    {
        newCapacity = needed;
    }

    // Round up to 64KB alignment
    newCapacity = (newCapacity + 65535) & ~size_t(65535);

    // Resize all VBOs
    for (int i = 0; i < BUFFER_COUNT; ++i)
    {
        WaitForBuffer(i);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_[i]);
        glBufferData(GL_ARRAY_BUFFER, newCapacity, nullptr, GL_STREAM_DRAW);
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    capacity_ = newCapacity;
#endif
}

void rStreamBuffer::BeginFrame()
{
#ifndef DEDICATED
    // Create resources if needed
    if (vbo_[0] == 0)
    {
        CreateGPUResources();
    }

    // Cycle to next buffer
    currentBuffer_ = (currentBuffer_ + 1) % BUFFER_COUNT;

    // Wait for this buffer to be available
    WaitForBuffer(currentBuffer_);

    // Reset write position
    writePosition_ = 0;
    bytesUploaded_ = 0;
    stagingBuffer_.clear();
#endif
}

rVertex20* rStreamBuffer::Reserve(size_t vertexCount, size_t* outOffset)
{
    if (vertexCount == 0)
        return nullptr;

    size_t bytes = vertexCount * sizeof(rVertex20);
    EnsureCapacity(bytes);

    // Reserve space in staging buffer
    size_t offset = stagingBuffer_.size();
    stagingBuffer_.resize(offset + bytes);

    if (outOffset)
    {
        *outOffset = writePosition_ / sizeof(rVertex20);
    }

    writePosition_ += bytes;

    return reinterpret_cast<rVertex20*>(stagingBuffer_.data() + offset);
}

rVertexLit32* rStreamBuffer::ReserveLit(size_t vertexCount, size_t* outOffset)
{
    if (vertexCount == 0)
        return nullptr;

    size_t bytes = vertexCount * sizeof(rVertexLit32);
    EnsureCapacity(bytes);

    size_t offset = stagingBuffer_.size();
    stagingBuffer_.resize(offset + bytes);

    if (outOffset)
    {
        *outOffset = writePosition_ / sizeof(rVertexLit32);
    }

    writePosition_ += bytes;

    return reinterpret_cast<rVertexLit32*>(stagingBuffer_.data() + offset);
}

size_t rStreamBuffer::Upload()
{
#ifndef DEDICATED
    if (stagingBuffer_.empty())
        return 0;

    glBindBuffer(GL_ARRAY_BUFFER, vbo_[currentBuffer_]);
    glBufferSubData(GL_ARRAY_BUFFER, 0, stagingBuffer_.size(), stagingBuffer_.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    bytesUploaded_ = stagingBuffer_.size();
    return bytesUploaded_;
#else
    return 0;
#endif
}

void rStreamBuffer::Bind()
{
#ifndef DEDICATED
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_[currentBuffer_]);

    // Re-setup vertex attributes to point to current buffer
    glVertexAttribPointer(rVertexAttrib::Position, 3, GL_FLOAT, GL_FALSE, rVertex20::Stride(),
                          reinterpret_cast<void*>(rVertex20::OffsetPosition()));
    glVertexAttribPointer(rVertexAttrib::ColorOrNormal, 4, GL_UNSIGNED_BYTE, GL_TRUE,
                          rVertex20::Stride(), reinterpret_cast<void*>(rVertex20::OffsetColor()));
    glVertexAttribPointer(rVertexAttrib::TexCoordOrColor, 2, GL_SHORT, GL_TRUE,
                          rVertex20::Stride(),
                          reinterpret_cast<void*>(rVertex20::OffsetTexCoord()));
#endif
}

void rStreamBuffer::Unbind()
{
#ifndef DEDICATED
    // Insert fence for this buffer
    if (fences_[currentBuffer_] != nullptr)
    {
        glDeleteSync(static_cast<GLsync>(fences_[currentBuffer_]));
    }
    fences_[currentBuffer_] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
#endif
}

void rStreamBuffer::ReleaseGPU()
{
#ifndef DEDICATED
    // Delete fences
    for (int i = 0; i < BUFFER_COUNT; ++i)
    {
        if (fences_[i] != nullptr)
        {
            glDeleteSync(static_cast<GLsync>(fences_[i]));
            fences_[i] = nullptr;
        }
    }

    // Delete VAOs
    if (vao_ != 0)
    {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
    if (litVao_ != 0)
    {
        glDeleteVertexArrays(1, &litVao_);
        litVao_ = 0;
    }

    // Delete VBOs
    if (vbo_[0] != 0)
    {
        glDeleteBuffers(BUFFER_COUNT, vbo_);
        std::memset(vbo_, 0, sizeof(vbo_));
    }
#endif

    writePosition_ = 0;
    bytesUploaded_ = 0;
}

//=============================================================================
// rStreamingCollector implementation
//=============================================================================

rStreamingCollector::rStreamingCollector(rStreamBuffer& buffer)
    : buffer_(buffer)
    , baseOffset_(0)
    , vertexCount_(0)
{
}

void rStreamingCollector::Begin()
{
    baseOffset_ = buffer_.GetWritePosition() / sizeof(rVertex20);
    vertexCount_ = 0;
}

void rStreamingCollector::AddTriangles(const rVertex20* vertices, size_t count)
{
    if (count == 0)
        return;

    rVertex20* dest = buffer_.Reserve(count);
    if (dest)
    {
        std::memcpy(dest, vertices, count * sizeof(rVertex20));
        vertexCount_ += count;
    }
}

void rStreamingCollector::AddTriangle(const rVertex20& v0, const rVertex20& v1,
                                      const rVertex20& v2)
{
    rVertex20* dest = buffer_.Reserve(3);
    if (dest)
    {
        dest[0] = v0;
        dest[1] = v1;
        dest[2] = v2;
        vertexCount_ += 3;
    }
}

void rStreamingCollector::AddQuad(const rVertex20& v0, const rVertex20& v1, const rVertex20& v2,
                                  const rVertex20& v3)
{
    rVertex20* dest = buffer_.Reserve(6);
    if (dest)
    {
        // First triangle: v0, v1, v2
        dest[0] = v0;
        dest[1] = v1;
        dest[2] = v2;
        // Second triangle: v0, v2, v3
        dest[3] = v0;
        dest[4] = v2;
        dest[5] = v3;
        vertexCount_ += 6;
    }
}

void rStreamingCollector::AddTriangleFan(const rVertex20* vertices, size_t count)
{
    if (count < 3)
        return;

    size_t triangleCount = count - 2;
    rVertex20* dest = buffer_.Reserve(triangleCount * 3);
    if (dest)
    {
        for (size_t i = 0; i < triangleCount; ++i)
        {
            dest[i * 3 + 0] = vertices[0];
            dest[i * 3 + 1] = vertices[i + 1];
            dest[i * 3 + 2] = vertices[i + 2];
        }
        vertexCount_ += triangleCount * 3;
    }
}

void rStreamingCollector::AddLines(const rVertex20* vertices, size_t count)
{
    if (count == 0)
        return;

    rVertex20* dest = buffer_.Reserve(count);
    if (dest)
    {
        std::memcpy(dest, vertices, count * sizeof(rVertex20));
        vertexCount_ += count;
    }
}

void rStreamingCollector::AddLineStrip(const rVertex20* vertices, size_t count)
{
    if (count < 2)
        return;

    size_t lineCount = count - 1;
    rVertex20* dest = buffer_.Reserve(lineCount * 2);
    if (dest)
    {
        for (size_t i = 0; i < lineCount; ++i)
        {
            dest[i * 2 + 0] = vertices[i];
            dest[i * 2 + 1] = vertices[i + 1];
        }
        vertexCount_ += lineCount * 2;
    }
}
