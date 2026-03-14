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

SVG path parser for creating MSDF shapes from SVG path data

Supported SVG path commands:
- M/m: Move to (absolute/relative)
- L/l: Line to
- H/h: Horizontal line to
- V/v: Vertical line to
- Q/q: Quadratic Bezier curve
- T/t: Smooth quadratic Bezier curve
- C/c: Cubic Bezier curve
- S/s: Smooth cubic Bezier curve
- A/a: Elliptical arc (approximated with cubic beziers)
- Z/z: Close path

*/

#ifndef RSVGPATH_H
#define RSVGPATH_H

#include "rMSDF.h"
#include <glm/glm.hpp>
#include <string>

namespace msdf
{

//! SVG path parser - converts SVG path data strings to MSDF shapes
class SVGPathParser
{
public:
    //! Parse SVG path data string into Shape
    //! @param pathData SVG path string (e.g., "M10,10 L90,10 L90,90 L10,90 Z")
    //! @param bounds Optional output for path bounding box (left, bottom, right, top)
    //! @return Shape with contours and edges
    static Shape parse(const char* pathData, glm::vec4* bounds = nullptr);

    //! Parse SVG path data string into Shape
    //! @param pathData SVG path string
    //! @param bounds Optional output for path bounding box
    //! @return Shape with contours and edges
    static Shape parse(const std::string& pathData, glm::vec4* bounds = nullptr);

private:
    SVGPathParser();

    // Parser state
    glm::vec2 current_;       //!< Current point
    glm::vec2 start_;         //!< Start of current subpath (for Z command)
    glm::vec2 lastControl_;   //!< Last control point (for smooth curves S, T)
    char lastCommand_;        //!< Previous command (for smooth curve calculation)
    Shape* shape_;            //!< Shape being built
    Contour* contour_;        //!< Current contour being built

    // Main parsing function
    void parseInternal(const char* pathData);

    // Tokenizer helpers
    static bool isCommand(char c);
    static bool isWhitespace(char c);
    static bool isDigitStart(char c);
    void skipWhitespace(const char*& p);
    void skipCommaWhitespace(const char*& p);
    float parseNumber(const char*& p);
    glm::vec2 parsePoint(const char*& p, bool relative);
    bool parseFlag(const char*& p);

    // Command handlers
    void moveTo(glm::vec2 p);
    void lineTo(glm::vec2 p);
    void horizontalLineTo(float x);
    void verticalLineTo(float y);
    void quadraticTo(glm::vec2 c, glm::vec2 p);
    void smoothQuadraticTo(glm::vec2 p);
    void cubicTo(glm::vec2 c1, glm::vec2 c2, glm::vec2 p);
    void smoothCubicTo(glm::vec2 c2, glm::vec2 p);
    void arcTo(float rx, float ry, float rotation, bool largeArc, bool sweep, glm::vec2 p);
    void closePath();

    // Arc conversion helpers
    void arcToCubics(glm::vec2 start, float rx, float ry, float rotation,
                     bool largeArc, bool sweep, glm::vec2 end);
    void arcSegmentToCubic(glm::vec2 center, float rx, float ry,
                           float rotation, float startAngle, float endAngle);

    // Ensure we have a current contour
    void ensureContour();

    // Finish current contour
    void finishContour();
};

//! Create shape from SVG path data string (convenience function)
//! @param pathData SVG path string (e.g., "M10,10 L90,10 L90,90 L10,90 Z")
//! @return Shape with contours and edges
Shape createFromSVGPath(const char* pathData);

//! Create shape from SVG path data string (convenience function)
//! @param pathData SVG path string
//! @return Shape with contours and edges
Shape createFromSVGPath(const std::string& pathData);

//! Create shape from SVG path data with normalization
//! Centers shape at origin and scales to fit within specified size
//! @param pathData SVG path string
//! @param targetSize Target size to fit the shape into
//! @return Normalized shape
Shape createFromSVGPathNormalized(const char* pathData, float targetSize);

}  // namespace msdf

#endif  // RSVGPATH_H
