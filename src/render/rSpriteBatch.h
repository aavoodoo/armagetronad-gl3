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

#ifndef ArmageTron_SPRITEBATCH_H
#define ArmageTron_SPRITEBATCH_H

#include "defs.h"

#ifndef DEDICATED

#include <vector>

//! Modern 2D sprite/quad batching system
//! Collects quads and renders them efficiently in a single draw call
class rSpriteBatch
{
public:
    rSpriteBatch();
    ~rSpriteBatch();

    //! Begin a new batch. Clears any pending quads.
    void Begin();

    //! Add a colored quad (no texture)
    //! @param x1,y1 Bottom-left corner
    //! @param x2,y2 Top-right corner
    //! @param r,g,b,a Color components
    void DrawQuad(float x1, float y1, float x2, float y2,
                  float r, float g, float b, float a);

    //! Add a textured quad
    //! @param x1,y1 Bottom-left corner
    //! @param x2,y2 Top-right corner
    //! @param u1,v1 Bottom-left texcoord
    //! @param u2,v2 Top-right texcoord
    //! @param r,g,b,a Color/tint components
    void DrawQuadTextured(float x1, float y1, float x2, float y2,
                          float u1, float v1, float u2, float v2,
                          float r, float g, float b, float a);

    //! Add a line
    //! @param x1,y1 Start point
    //! @param x2,y2 End point
    //! @param r,g,b,a Color components
    void DrawLine(float x1, float y1, float x2, float y2,
                  float r, float g, float b, float a);

    //! End batch and render all queued primitives
    //! @param textured If true, use textured shader; if false, use colored shader
    void End(bool textured = false);

    //! Get number of quads currently batched
    size_t GetQuadCount() const { return quadCount_; }

    //! Get number of lines currently batched
    size_t GetLineCount() const { return lineCount_; }

private:
    void InitGL();
    void FlushQuads(bool textured);
    void FlushLines();

    // Vertex format: x, y, z, r, g, b, a, u, v (9 floats per vertex)
    // Matches gl3Renderer shader layout: aPosition(vec3), aColor(vec4), aTexCoord(vec2)
    static const int FLOATS_PER_VERTEX = 9;
    static const int VERTICES_PER_QUAD = 6;  // 2 triangles
    static const int VERTICES_PER_LINE = 2;

    std::vector<float> quadVertices_;
    std::vector<float> lineVertices_;
    size_t quadCount_;
    size_t lineCount_;

    unsigned int vao_;
    unsigned int vbo_;
    unsigned int lineVao_;
    unsigned int lineVbo_;
    bool initialized_;
    bool inBatch_;
};

//! Global sprite batch instance for convenience
extern rSpriteBatch sr_spriteBatch;

#endif // DEDICATED

#endif // ArmageTron_SPRITEBATCH_H
