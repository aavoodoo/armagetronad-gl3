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

#ifndef RWALLGEOMETRYBUFFERGL3_H
#define RWALLGEOMETRYBUFFERGL3_H

#include "rWallGeometryBuffer.h"

#ifndef DEDICATED

//! OpenGL 3.3 implementation of wall geometry buffer
//! Manages separate VBOs for static and streaming geometry
class rWallGeometryBufferGL3 : public rWallGeometryBuffer
{
public:
    explicit rWallGeometryBufferGL3(rBufferUsage usage);
    ~rWallGeometryBufferGL3() override;

    // rWallGeometryBuffer interface
    void Reserve(size_t quadVertexCount, size_t lineVertexCount) override;
    void Clear() override;
    void AddQuad(const rPackedWallVertex& v0, const rPackedWallVertex& v1,
                 const rPackedWallVertex& v2, const rPackedWallVertex& v3) override;
    void AddLine(const rPackedLineVertex& v0, const rPackedLineVertex& v1) override;
    void AddQuadStrip(const rPackedWallVertex* vertices, size_t count) override;
    void AddLineStrip(const rPackedLineVertex* vertices, size_t count) override;
    bool Upload() override;
    bool IsReady() const override;
    void RenderQuads() override;
    void RenderLines() override;
    void Release() override;
    size_t GetQuadCount() const override;
    size_t GetLineCount() const override;
    size_t GetGPUMemoryUsage() const override;

    //! Append new vertices without full rebuild (for incremental static updates)
    //! @param quads New quad vertices to append
    //! @param lines New line vertices to append
    //! @return true if append succeeded (had capacity), false if full rebuild needed
    bool AppendVertices(const std::vector<rPackedWallVertex>& quads,
                        const std::vector<rPackedLineVertex>& lines);

    //! Get reserved capacity factor (default 1.25 = 25% extra)
    float GetCapacityFactor() const { return capacityFactor_; }

    //! Set reserved capacity factor for incremental updates
    void SetCapacityFactor(float factor) { capacityFactor_ = factor; }

private:
    void SetupQuadVAO();
    void SetupLineVAO();

    rBufferUsage usage_;
    float capacityFactor_;

    // Quad geometry (triangles)
    std::vector<rPackedWallVertex> quadVertices_;
    unsigned int quadVAO_;
    unsigned int quadVBO_;
    size_t quadVBOCapacity_;  // Allocated capacity in vertices
    size_t quadVBOUsed_;      // Used vertices in VBO

    // Line geometry
    std::vector<rPackedLineVertex> lineVertices_;
    unsigned int lineVAO_;
    unsigned int lineVBO_;
    size_t lineVBOCapacity_;
    size_t lineVBOUsed_;

    bool uploaded_;
};

#endif // DEDICATED

#endif // RWALLGEOMETRYBUFFERGL3_H
