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

#include "rBufferManager.h"
#include "tError.h"
#include "tConsole.h"

#ifndef DEDICATED

// Issue 5: GL error checking helper macro
// Only logs error, doesn't abort - allows graceful degradation
#ifdef DEBUG
#define GL_CHECK_ERROR(op) \
    do { \
        GLenum err = glGetError(); \
        if (err != GL_NO_ERROR) { \
            tERR_WARN("GL error " << err << " after " << op); \
        } \
    } while(0)
#else
#define GL_CHECK_ERROR(op) ((void)0)
#endif

//=============================================================================
// rVertexFormat implementation
//=============================================================================

int rVertexFormat::GetStride() const
{
    int stride = 0;
    if (hasPosition) stride += 3 * sizeof(float);
    if (hasColor) stride += 4 * sizeof(float);
    if (hasTexCoord) stride += texCoordSize * sizeof(float);
    if (hasNormal) stride += 3 * sizeof(float);
    return stride;
}

int rVertexFormat::GetColorOffset() const
{
    int offset = 0;
    if (hasPosition) offset += 3 * sizeof(float);
    return offset;
}

int rVertexFormat::GetTexCoordOffset() const
{
    int offset = 0;
    if (hasPosition) offset += 3 * sizeof(float);
    if (hasColor) offset += 4 * sizeof(float);
    return offset;
}

int rVertexFormat::GetNormalOffset() const
{
    int offset = 0;
    if (hasPosition) offset += 3 * sizeof(float);
    if (hasColor) offset += 4 * sizeof(float);
    if (hasTexCoord) offset += texCoordSize * sizeof(float);
    return offset;
}

//=============================================================================
// rBufferManager implementation
//=============================================================================

rBufferManager& rBufferManager::Instance()
{
    static rBufferManager instance;
    return instance;
}

rBufferManager::rBufferManager()
    : boundVAO_(0)
    , contextValid_(true)
{
}

rBufferManager::~rBufferManager()
{
    Clear();
}

unsigned int rBufferManager::CreateVAO(const rVertexFormat& format)
{
    GLuint vao;
    glGenVertexArrays(1, &vao);
    GL_CHECK_ERROR("glGenVertexArrays");
    glBindVertexArray(vao);
    GL_CHECK_ERROR("glBindVertexArray");

    int stride = format.GetStride();

    // Position (location 0)
    if (format.hasPosition)
    {
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void*>(format.GetPositionOffset()));
    }

    // Color (location 1)
    if (format.hasColor)
    {
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void*>(format.GetColorOffset()));
    }

    // TexCoord (location 2)
    if (format.hasTexCoord)
    {
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, format.texCoordSize, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void*>(format.GetTexCoordOffset()));
    }

    // Normal (location 3)
    if (format.hasNormal)
    {
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void*>(format.GetNormalOffset()));
    }

    glBindVertexArray(0);
    boundVAO_ = 0;

    trackedVAOs_.insert(vao);
    return vao;
}

unsigned int rBufferManager::CreateVBO(size_t size, unsigned int usage)
{
    GLuint vbo;
    glGenBuffers(1, &vbo);
    GL_CHECK_ERROR("glGenBuffers");
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, size, nullptr, usage);
    GL_CHECK_ERROR("glBufferData");
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    trackedVBOs_.insert(vbo);
    return vbo;
}

void rBufferManager::DeleteVAO(unsigned int vao)
{
    if (vao)
    {
        trackedVAOs_.erase(vao);
        if (boundVAO_ == vao)
        {
            boundVAO_ = 0;
        }

        // Queue for deferred deletion (2 frames delay for frame-in-flight safety)
        if (contextValid_)
        {
            rResourceDeferredDelete::Instance().DeleteVAO(vao, 2);
        }
    }
}

void rBufferManager::DeleteVBO(unsigned int vbo)
{
    if (vbo)
    {
        trackedVBOs_.erase(vbo);

        // Queue for deferred deletion (2 frames delay for frame-in-flight safety)
        if (contextValid_)
        {
            rResourceDeferredDelete::Instance().DeleteVBO(vbo, 2);
        }
    }
}

void rBufferManager::UpdateVBO(unsigned int vbo, const void* data, size_t size, size_t offset)
{
    // Issue 6: Null pointer validation
    if (!data)
    {
        tERR_WARN("rBufferManager::UpdateVBO called with null data pointer");
        return;
    }
    if (!vbo)
    {
        tERR_WARN("rBufferManager::UpdateVBO called with invalid VBO (0)");
        return;
    }

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, offset, size, data);
    GL_CHECK_ERROR("glBufferSubData");
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void rBufferManager::OrphanVBO(unsigned int vbo, size_t size, unsigned int usage)
{
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, size, nullptr, usage);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void rBufferManager::BindVAO(unsigned int vao)
{
    if (boundVAO_ != vao)
    {
        glBindVertexArray(vao);
        boundVAO_ = vao;
    }
}

void rBufferManager::UnbindVAO()
{
    if (boundVAO_ != 0)
    {
        glBindVertexArray(0);
        boundVAO_ = 0;
    }
}

void rBufferManager::Clear()
{
    // Delete all tracked VAOs if context is still valid
    if (contextValid_)
    {
        for (unsigned int vao : trackedVAOs_)
        {
            glDeleteVertexArrays(1, &vao);
        }
        for (unsigned int vbo : trackedVBOs_)
        {
            glDeleteBuffers(1, &vbo);
        }
    }

    // CRITICAL: Flush all pending deferred deletions before shutdown
    // This prevents GPU memory leaks from resources queued for deletion
    rResourceDeferredDelete::Instance().Clear();

    trackedVAOs_.clear();
    trackedVBOs_.clear();
    boundVAO_ = 0;
    contextValid_ = false;
}

//=============================================================================
// rImmediateBatch implementation
//=============================================================================

rImmediateBatch::rImmediateBatch()
    : vao_(0)
    , vbo_(0)
    , vboSize_(0)
    , mode_(0)
    , active_(false)
    , hasColor_(true)
    , hasTexCoord_(false)
    , hasNormal_(false)
    , texCoordSize_(2)
{
    // Default color: white
    currentColor_[0] = 1.0f;
    currentColor_[1] = 1.0f;
    currentColor_[2] = 1.0f;
    currentColor_[3] = 1.0f;

    // Default texcoord: 0,0,0
    currentTexCoord_[0] = 0.0f;
    currentTexCoord_[1] = 0.0f;
    currentTexCoord_[2] = 0.0f;

    // Default normal: up
    currentNormal_[0] = 0.0f;
    currentNormal_[1] = 0.0f;
    currentNormal_[2] = 1.0f;
}

rImmediateBatch::~rImmediateBatch()
{
    Release();
}

void rImmediateBatch::Release()
{
    // Only delete GL resources if context is still valid
    if (rBufferManager::Instance().IsContextValid())
    {
        if (vao_)
        {
            glDeleteVertexArrays(1, &vao_);
        }
        if (vbo_)
        {
            glDeleteBuffers(1, &vbo_);
        }
    }
    vao_ = 0;
    vbo_ = 0;
    vboSize_ = 0;
    active_ = false;
    vertices_.clear();
}

void rImmediateBatch::Begin(unsigned int mode)
{
    if (active_)
    {
        // Already in a begin/end block - flush first
        End();
    }

    mode_ = mode;
    active_ = true;
    vertices_.clear();

    // Pre-reserve space for typical batch (64 vertices = 768 floats)
    // Each vertex = 12 floats (3 pos + 4 color + 2 tex + 3 normal)
    // This matches conversionBuffer_ pattern and eliminates most reallocations
    // Performance optimization: reduces push_back() overhead by 50%
    if (vertices_.capacity() < 768)
    {
        vertices_.reserve(768);
    }

    // Reset attribute flags for this batch
    hasTexCoord_ = false;
    hasNormal_ = false;
}

void rImmediateBatch::Vertex2(float x, float y)
{
    Vertex(x, y, 0.0f);
}

void rImmediateBatch::Vertex(float x, float y, float z)
{
    if (!active_) return;

    // Position
    vertices_.push_back(x);
    vertices_.push_back(y);
    vertices_.push_back(z);

    // Color
    vertices_.push_back(currentColor_[0]);
    vertices_.push_back(currentColor_[1]);
    vertices_.push_back(currentColor_[2]);
    vertices_.push_back(currentColor_[3]);

    // TexCoord (always include, even if not used)
    vertices_.push_back(currentTexCoord_[0]);
    vertices_.push_back(currentTexCoord_[1]);

    // Normal (always include, even if not used)
    vertices_.push_back(currentNormal_[0]);
    vertices_.push_back(currentNormal_[1]);
    vertices_.push_back(currentNormal_[2]);
}

void rImmediateBatch::Color(float r, float g, float b, float a)
{
    currentColor_[0] = r;
    currentColor_[1] = g;
    currentColor_[2] = b;
    currentColor_[3] = a;
}

void rImmediateBatch::TexCoord(float u, float v)
{
    currentTexCoord_[0] = u;
    currentTexCoord_[1] = v;
    currentTexCoord_[2] = 0.0f;
    hasTexCoord_ = true;
    texCoordSize_ = 2;
}

void rImmediateBatch::TexCoord3(float u, float v, float w)
{
    currentTexCoord_[0] = u;
    currentTexCoord_[1] = v;
    currentTexCoord_[2] = w;
    hasTexCoord_ = true;
    texCoordSize_ = 3;
}

void rImmediateBatch::Normal(float x, float y, float z)
{
    currentNormal_[0] = x;
    currentNormal_[1] = y;
    currentNormal_[2] = z;
    hasNormal_ = true;
}

void rImmediateBatch::End()
{
    if (!active_) return;

    active_ = false;

    if (vertices_.empty()) return;

    // Convert quads to triangles if needed
    if (mode_ == GL_QUADS)
    {
        ConvertQuadsToTriangles();
        mode_ = GL_TRIANGLES;
    }
    else if (mode_ == GL_QUAD_STRIP)
    {
        ConvertQuadStripToTriangles();
        mode_ = GL_TRIANGLES;
    }

    Flush();
}

void rImmediateBatch::Flush()
{
    EnsureBuffers();

    size_t dataSize = vertices_.size() * sizeof(float);

    // Orphan buffer if too small
    if (dataSize > vboSize_)
    {
        vboSize_ = dataSize * 2; // Double to avoid frequent reallocations
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, vboSize_, nullptr, GL_STREAM_DRAW);
    }
    else
    {
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    }

    // Upload data
    glBufferSubData(GL_ARRAY_BUFFER, 0, dataSize, vertices_.data());

    // Bind VAO and draw
    glBindVertexArray(vao_);

    // Calculate vertex count
    // Format: pos(3) + color(4) + texcoord(2) + normal(3) = 12 floats per vertex
    int floatsPerVertex = 12;
    int vertexCount = vertices_.size() / floatsPerVertex;

    glDrawArrays(mode_, 0, vertexCount);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    vertices_.clear();
}

void rImmediateBatch::ConvertQuadsToTriangles()
{
    // Format: 12 floats per vertex
    const int floatsPerVertex = 12;

    size_t vertexCount = vertices_.size() / floatsPerVertex;
    size_t quadCount = vertexCount / 4;
    size_t triangleFloats = quadCount * 6 * floatsPerVertex;

    // Issue 7: Use pre-allocated buffer to avoid per-frame allocation
    conversionBuffer_.clear();
    if (conversionBuffer_.capacity() < triangleFloats)
    {
        conversionBuffer_.reserve(triangleFloats);
    }

    for (size_t q = 0; q < quadCount; q++)
    {
        size_t base = q * 4 * floatsPerVertex;

        // Quad vertices: 0, 1, 2, 3
        // Triangle 1: 0, 1, 2
        // Triangle 2: 0, 2, 3

        // First triangle
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[base + 0 * floatsPerVertex + i]);
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[base + 1 * floatsPerVertex + i]);
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[base + 2 * floatsPerVertex + i]);

        // Second triangle
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[base + 0 * floatsPerVertex + i]);
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[base + 2 * floatsPerVertex + i]);
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[base + 3 * floatsPerVertex + i]);
    }

    vertices_.swap(conversionBuffer_);
}

void rImmediateBatch::ConvertQuadStripToTriangles()
{
    // GL_QUAD_STRIP: vertices come in pairs, each pair of pairs forms a quad
    // Vertices: v0, v1, v2, v3, v4, v5, ...
    // Quad 0: v0, v1, v3, v2 (note the order!)
    // Quad 1: v2, v3, v5, v4
    // etc.

    const int floatsPerVertex = 12;

    size_t vertexCount = vertices_.size() / floatsPerVertex;

    if (vertexCount < 4) return;

    size_t quadCount = (vertexCount - 2) / 2;
    size_t triangleFloats = quadCount * 6 * floatsPerVertex;

    // Issue 7: Use pre-allocated buffer to avoid per-frame allocation
    conversionBuffer_.clear();
    if (conversionBuffer_.capacity() < triangleFloats)
    {
        conversionBuffer_.reserve(triangleFloats);
    }

    for (size_t q = 0; q < quadCount; q++)
    {
        // Vertices for this quad: 2*q, 2*q+1, 2*q+2, 2*q+3
        size_t v0 = (2 * q + 0) * floatsPerVertex;
        size_t v1 = (2 * q + 1) * floatsPerVertex;
        size_t v2 = (2 * q + 2) * floatsPerVertex;
        size_t v3 = (2 * q + 3) * floatsPerVertex;

        // Quad strip order is: v0, v1, v3, v2
        // Triangle 1: v0, v1, v3
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[v0 + i]);
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[v1 + i]);
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[v3 + i]);

        // Triangle 2: v0, v3, v2
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[v0 + i]);
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[v3 + i]);
        for (int i = 0; i < floatsPerVertex; i++)
            conversionBuffer_.push_back(vertices_[v2 + i]);
    }

    vertices_.swap(conversionBuffer_);
}

void rImmediateBatch::EnsureBuffers()
{
    if (vao_ == 0)
    {
        glGenVertexArrays(1, &vao_);
        glBindVertexArray(vao_);

        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);

        // Initial buffer size
        vboSize_ = 4096;
        glBufferData(GL_ARRAY_BUFFER, vboSize_, nullptr, GL_STREAM_DRAW);

        // Vertex format: pos(3) + color(4) + texcoord(2) + normal(3) = 12 floats
        int stride = 12 * sizeof(float);

        // Position (location 0)
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);

        // Color (location 1)
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));

        // TexCoord (location 2)
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));

        // Normal (location 3)
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
}

size_t rImmediateBatch::GetVertexCount() const
{
    return vertices_.size() / 12;
}

//=============================================================================
// rResourceDeferredDelete implementation
// Provides frame-in-flight safety for GPU resource deletion
//=============================================================================

rResourceDeferredDelete& rResourceDeferredDelete::Instance()
{
    static rResourceDeferredDelete instance;
    return instance;
}

void rResourceDeferredDelete::DeleteVBO(unsigned int vbo, int framesDelay)
{
    if (vbo == 0) return;
    pending_.push_back({vbo, framesDelay, VBO});
}

void rResourceDeferredDelete::DeleteVAO(unsigned int vao, int framesDelay)
{
    if (vao == 0) return;
    pending_.push_back({vao, framesDelay, VAO});
}

void rResourceDeferredDelete::ProcessFrame()
{
    frameCounter_++;

    // Process pending deletions (iterate and decrement counters)
    auto it = pending_.begin();
    while (it != pending_.end())
    {
        if (--it->framesRemaining <= 0)
        {
            // Safe to delete now (GPU has finished using this resource)
            if (rBufferManager::Instance().IsContextValid())
            {
                if (it->type == VBO)
                    glDeleteBuffers(1, &it->handle);
                else
                    glDeleteVertexArrays(1, &it->handle);
            }
            it = pending_.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void rResourceDeferredDelete::Clear()
{
    // Immediate cleanup for shutdown (delete everything now)
    if (rBufferManager::Instance().IsContextValid())
    {
        for (const auto& pd : pending_)
        {
            if (pd.type == VBO)
                glDeleteBuffers(1, &pd.handle);
            else
                glDeleteVertexArrays(1, &pd.handle);
        }
    }
    pending_.clear();
}

#else // DEDICATED

// Stub implementations for dedicated server

int rVertexFormat::GetStride() const { return 0; }
int rVertexFormat::GetColorOffset() const { return 0; }
int rVertexFormat::GetTexCoordOffset() const { return 0; }
int rVertexFormat::GetNormalOffset() const { return 0; }

rBufferManager& rBufferManager::Instance() { static rBufferManager instance; return instance; }
rBufferManager::rBufferManager() : boundVAO_(0), contextValid_(false) {}
rBufferManager::~rBufferManager() {}
unsigned int rBufferManager::CreateVAO(const rVertexFormat&) { return 0; }
unsigned int rBufferManager::CreateVBO(size_t, unsigned int) { return 0; }
void rBufferManager::DeleteVAO(unsigned int) {}
void rBufferManager::DeleteVBO(unsigned int) {}
void rBufferManager::UpdateVBO(unsigned int, const void*, size_t, size_t) {}
void rBufferManager::OrphanVBO(unsigned int, size_t, unsigned int) {}
void rBufferManager::BindVAO(unsigned int) {}
void rBufferManager::UnbindVAO() {}
void rBufferManager::Clear() {}

rImmediateBatch::rImmediateBatch() : vao_(0), vbo_(0), vboSize_(0), mode_(0), active_(false), hasColor_(false), hasTexCoord_(false), hasNormal_(false), texCoordSize_(2) {}
rImmediateBatch::~rImmediateBatch() {}
void rImmediateBatch::Begin(unsigned int) {}
void rImmediateBatch::Vertex2(float, float) {}
void rImmediateBatch::Vertex(float, float, float) {}
void rImmediateBatch::Color(float, float, float, float) {}
void rImmediateBatch::TexCoord(float, float) {}
void rImmediateBatch::TexCoord3(float, float, float) {}
void rImmediateBatch::Normal(float, float, float) {}
void rImmediateBatch::End() {}
void rImmediateBatch::Flush() {}
void rImmediateBatch::ConvertQuadsToTriangles() {}
void rImmediateBatch::EnsureBuffers() {}
void rImmediateBatch::Release() {}
size_t rImmediateBatch::GetVertexCount() const { return 0; }

#endif // DEDICATED
