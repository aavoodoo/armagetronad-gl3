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

SVG path parser implementation

*/

#include "aa_config.h"

#ifndef DEDICATED

#include "rSVGPath.h"
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace msdf
{

namespace
{
    const float PI = 3.14159265358979323846f;
}

SVGPathParser::SVGPathParser()
    : current_(0.0f)
    , start_(0.0f)
    , lastControl_(0.0f)
    , lastCommand_(0)
    , shape_(nullptr)
    , contour_(nullptr)
{
}

Shape SVGPathParser::parse(const char* pathData, glm::vec4* bounds)
{
    Shape shape;
    SVGPathParser parser;
    parser.shape_ = &shape;
    parser.parseInternal(pathData);

    // Calculate bounds if requested
    if (bounds)
    {
        shape.getBounds(bounds->x, bounds->y, bounds->z, bounds->w);
    }

    return shape;
}

Shape SVGPathParser::parse(const std::string& pathData, glm::vec4* bounds)
{
    return parse(pathData.c_str(), bounds);
}

bool SVGPathParser::isCommand(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool SVGPathParser::isWhitespace(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

bool SVGPathParser::isDigitStart(char c)
{
    return (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.';
}

void SVGPathParser::skipWhitespace(const char*& p)
{
    while (*p && isWhitespace(*p))
    {
        ++p;
    }
}

void SVGPathParser::skipCommaWhitespace(const char*& p)
{
    skipWhitespace(p);
    if (*p == ',')
    {
        ++p;
        skipWhitespace(p);
    }
}

float SVGPathParser::parseNumber(const char*& p)
{
    skipWhitespace(p);

    const char* start = p;

    // Sign
    if (*p == '+' || *p == '-')
    {
        ++p;
    }

    // Integer part
    while (*p >= '0' && *p <= '9')
    {
        ++p;
    }

    // Decimal part
    if (*p == '.')
    {
        ++p;
        while (*p >= '0' && *p <= '9')
        {
            ++p;
        }
    }

    // Exponent
    if (*p == 'e' || *p == 'E')
    {
        ++p;
        if (*p == '+' || *p == '-')
        {
            ++p;
        }
        while (*p >= '0' && *p <= '9')
        {
            ++p;
        }
    }

    return static_cast<float>(std::atof(start));
}

glm::vec2 SVGPathParser::parsePoint(const char*& p, bool relative)
{
    float x = parseNumber(p);
    skipCommaWhitespace(p);
    float y = parseNumber(p);

    glm::vec2 point(x, y);
    if (relative)
    {
        point += current_;
    }
    return point;
}

bool SVGPathParser::parseFlag(const char*& p)
{
    skipCommaWhitespace(p);
    bool result = (*p == '1');
    if (*p == '0' || *p == '1')
    {
        ++p;
    }
    return result;
}

void SVGPathParser::ensureContour()
{
    if (!contour_)
    {
        shape_->contours.push_back(Contour());
        contour_ = &shape_->contours.back();
    }
}

void SVGPathParser::finishContour()
{
    if (contour_ && !contour_->edges.empty())
    {
        // Close contour if not already closed
        glm::vec2 first = contour_->edges.front()->point(0.0f);
        glm::vec2 last = contour_->edges.back()->point(1.0f);
        if (glm::length(last - first) > 1e-6f)
        {
            contour_->addEdge(std::make_unique<LinearEdge>(last, first));
        }
    }
    contour_ = nullptr;
}

void SVGPathParser::moveTo(glm::vec2 p)
{
    finishContour();
    current_ = p;
    start_ = p;
    lastCommand_ = 'M';
}

void SVGPathParser::lineTo(glm::vec2 p)
{
    ensureContour();
    if (glm::length(p - current_) > 1e-6f)
    {
        contour_->addEdge(std::make_unique<LinearEdge>(current_, p));
    }
    current_ = p;
    lastCommand_ = 'L';
}

void SVGPathParser::horizontalLineTo(float x)
{
    lineTo(glm::vec2(x, current_.y));
    lastCommand_ = 'H';
}

void SVGPathParser::verticalLineTo(float y)
{
    lineTo(glm::vec2(current_.x, y));
    lastCommand_ = 'V';
}

void SVGPathParser::quadraticTo(glm::vec2 c, glm::vec2 p)
{
    ensureContour();
    contour_->addEdge(std::make_unique<QuadraticEdge>(current_, c, p));
    lastControl_ = c;
    current_ = p;
    lastCommand_ = 'Q';
}

void SVGPathParser::smoothQuadraticTo(glm::vec2 p)
{
    glm::vec2 c;
    if (lastCommand_ == 'Q' || lastCommand_ == 'T' ||
        lastCommand_ == 'q' || lastCommand_ == 't')
    {
        // Reflect previous control point
        c = current_ * 2.0f - lastControl_;
    }
    else
    {
        c = current_;
    }
    quadraticTo(c, p);
    lastCommand_ = 'T';
}

void SVGPathParser::cubicTo(glm::vec2 c1, glm::vec2 c2, glm::vec2 p)
{
    ensureContour();
    contour_->addEdge(std::make_unique<CubicEdge>(current_, c1, c2, p));
    lastControl_ = c2;
    current_ = p;
    lastCommand_ = 'C';
}

void SVGPathParser::smoothCubicTo(glm::vec2 c2, glm::vec2 p)
{
    glm::vec2 c1;
    if (lastCommand_ == 'C' || lastCommand_ == 'S' ||
        lastCommand_ == 'c' || lastCommand_ == 's')
    {
        // Reflect previous control point
        c1 = current_ * 2.0f - lastControl_;
    }
    else
    {
        c1 = current_;
    }
    cubicTo(c1, c2, p);
    lastCommand_ = 'S';
}

void SVGPathParser::arcTo(float rx, float ry, float rotation, bool largeArc, bool sweep, glm::vec2 p)
{
    if (glm::length(p - current_) < 1e-6f)
    {
        return;  // Skip if endpoints are the same
    }

    if (rx == 0.0f || ry == 0.0f)
    {
        // Degenerate arc - draw line instead
        lineTo(p);
        return;
    }

    // Ensure positive radii
    rx = fabsf(rx);
    ry = fabsf(ry);

    arcToCubics(current_, rx, ry, rotation, largeArc, sweep, p);
    current_ = p;
    lastCommand_ = 'A';
}

void SVGPathParser::arcToCubics(glm::vec2 start, float rx, float ry, float rotation,
                                 bool largeArc, bool sweep, glm::vec2 end)
{
    // Convert endpoint parameterization to center parameterization
    // Based on SVG 1.1 implementation notes (F.6.5)

    float phi = rotation * PI / 180.0f;
    float cosPhi = cosf(phi);
    float sinPhi = sinf(phi);

    // Step 1: Compute (x1', y1')
    float dx = (start.x - end.x) * 0.5f;
    float dy = (start.y - end.y) * 0.5f;
    float x1p = cosPhi * dx + sinPhi * dy;
    float y1p = -sinPhi * dx + cosPhi * dy;

    // Step 2: Compute (cx', cy')
    float x1p2 = x1p * x1p;
    float y1p2 = y1p * y1p;
    float rx2 = rx * rx;
    float ry2 = ry * ry;

    // Check if radii are large enough
    float lambda = x1p2 / rx2 + y1p2 / ry2;
    if (lambda > 1.0f)
    {
        float sqrtLambda = sqrtf(lambda);
        rx *= sqrtLambda;
        ry *= sqrtLambda;
        rx2 = rx * rx;
        ry2 = ry * ry;
    }

    float sq = (rx2 * ry2 - rx2 * y1p2 - ry2 * x1p2) / (rx2 * y1p2 + ry2 * x1p2);
    if (sq < 0.0f)
        sq = 0.0f;
    float coef = sqrtf(sq);
    if (largeArc == sweep)
        coef = -coef;

    float cxp = coef * rx * y1p / ry;
    float cyp = -coef * ry * x1p / rx;

    // Step 3: Compute (cx, cy) from (cx', cy')
    float cx = cosPhi * cxp - sinPhi * cyp + (start.x + end.x) * 0.5f;
    float cy = sinPhi * cxp + cosPhi * cyp + (start.y + end.y) * 0.5f;

    // Step 4: Compute theta1 and dtheta
    auto vectorAngle = [](float ux, float uy, float vx, float vy) -> float
    {
        float n = sqrtf(ux * ux + uy * uy) * sqrtf(vx * vx + vy * vy);
        if (n < 1e-10f)
            return 0.0f;
        float c = (ux * vx + uy * vy) / n;
        if (c < -1.0f)
            c = -1.0f;
        if (c > 1.0f)
            c = 1.0f;
        float angle = acosf(c);
        if (ux * vy - uy * vx < 0.0f)
            angle = -angle;
        return angle;
    };

    float theta1 = vectorAngle(1.0f, 0.0f, (x1p - cxp) / rx, (y1p - cyp) / ry);
    float dtheta = vectorAngle((x1p - cxp) / rx, (y1p - cyp) / ry,
                               (-x1p - cxp) / rx, (-y1p - cyp) / ry);

    // Adjust dtheta based on sweep flag
    if (!sweep && dtheta > 0.0f)
        dtheta -= 2.0f * PI;
    else if (sweep && dtheta < 0.0f)
        dtheta += 2.0f * PI;

    // Split arc into cubic bezier segments (maximum 90 degrees each)
    int numSegments = static_cast<int>(ceilf(fabsf(dtheta) / (PI * 0.5f)));
    if (numSegments < 1)
        numSegments = 1;

    float segmentAngle = dtheta / static_cast<float>(numSegments);

    for (int i = 0; i < numSegments; ++i)
    {
        float startAngle = theta1 + static_cast<float>(i) * segmentAngle;
        float endAngle = startAngle + segmentAngle;
        arcSegmentToCubic(glm::vec2(cx, cy), rx, ry, phi, startAngle, endAngle);
    }
}

void SVGPathParser::arcSegmentToCubic(glm::vec2 center, float rx, float ry,
                                       float rotation, float startAngle, float endAngle)
{
    // Arc segment approximation using cubic bezier
    // Based on: "Approximation of a cubic bezier curve by circular arcs and vice versa"

    float cosPhi = cosf(rotation);
    float sinPhi = sinf(rotation);

    auto pointOnArc = [&](float angle) -> glm::vec2
    {
        float cosA = cosf(angle);
        float sinA = sinf(angle);
        return glm::vec2(
            center.x + rx * cosA * cosPhi - ry * sinA * sinPhi,
            center.y + rx * cosA * sinPhi + ry * sinA * cosPhi);
    };

    auto tangentOnArc = [&](float angle) -> glm::vec2
    {
        float cosA = cosf(angle);
        float sinA = sinf(angle);
        return glm::vec2(
            -rx * sinA * cosPhi - ry * cosA * sinPhi,
            -rx * sinA * sinPhi + ry * cosA * cosPhi);
    };

    glm::vec2 p0 = pointOnArc(startAngle);
    glm::vec2 p3 = pointOnArc(endAngle);
    glm::vec2 t0 = tangentOnArc(startAngle);
    glm::vec2 t1 = tangentOnArc(endAngle);

    // Control point distance factor
    float dangle = endAngle - startAngle;
    float alpha = sinf(dangle) * (sqrtf(4.0f + 3.0f * tanf(dangle * 0.5f) * tanf(dangle * 0.5f)) - 1.0f) / 3.0f;

    glm::vec2 p1 = p0 + t0 * alpha;
    glm::vec2 p2 = p3 - t1 * alpha;

    ensureContour();
    contour_->addEdge(std::make_unique<CubicEdge>(p0, p1, p2, p3));
}

void SVGPathParser::closePath()
{
    if (contour_ && !contour_->edges.empty())
    {
        glm::vec2 last = contour_->edges.back()->point(1.0f);
        if (glm::length(last - start_) > 1e-6f)
        {
            contour_->addEdge(std::make_unique<LinearEdge>(last, start_));
        }
    }
    current_ = start_;
    contour_ = nullptr;  // Next path command starts a new contour
    lastCommand_ = 'Z';
}

void SVGPathParser::parseInternal(const char* pathData)
{
    const char* p = pathData;

    while (*p)
    {
        skipWhitespace(p);
        if (!*p)
            break;

        char cmd = *p;
        if (isCommand(cmd))
        {
            ++p;
        }
        else if (isDigitStart(*p))
        {
            // Implicit command: repeat last command
            cmd = lastCommand_;
            if (cmd == 'M')
                cmd = 'L';  // After moveTo, implicit = lineTo
            if (cmd == 'm')
                cmd = 'l';
        }
        else
        {
            ++p;  // Skip unknown character
            continue;
        }

        bool relative = (cmd >= 'a' && cmd <= 'z');
        char upperCmd = relative ? (cmd - 32) : cmd;

        // Process command with optional repeated coordinates
        do
        {
            skipWhitespace(p);

            switch (upperCmd)
            {
            case 'M':
            {
                glm::vec2 pt = parsePoint(p, relative);
                moveTo(pt);
                // After first moveTo, subsequent coordinates are lineTo
                upperCmd = 'L';
                break;
            }
            case 'L':
            {
                glm::vec2 pt = parsePoint(p, relative);
                lineTo(pt);
                break;
            }
            case 'H':
            {
                float x = parseNumber(p);
                if (relative)
                    x += current_.x;
                horizontalLineTo(x);
                break;
            }
            case 'V':
            {
                float y = parseNumber(p);
                if (relative)
                    y += current_.y;
                verticalLineTo(y);
                break;
            }
            case 'Q':
            {
                glm::vec2 c = parsePoint(p, relative);
                skipCommaWhitespace(p);
                glm::vec2 pt = parsePoint(p, relative);
                quadraticTo(c, pt);
                break;
            }
            case 'T':
            {
                glm::vec2 pt = parsePoint(p, relative);
                smoothQuadraticTo(pt);
                break;
            }
            case 'C':
            {
                glm::vec2 c1 = parsePoint(p, relative);
                skipCommaWhitespace(p);
                glm::vec2 c2 = parsePoint(p, relative);
                skipCommaWhitespace(p);
                glm::vec2 pt = parsePoint(p, relative);
                cubicTo(c1, c2, pt);
                break;
            }
            case 'S':
            {
                glm::vec2 c2 = parsePoint(p, relative);
                skipCommaWhitespace(p);
                glm::vec2 pt = parsePoint(p, relative);
                smoothCubicTo(c2, pt);
                break;
            }
            case 'A':
            {
                float rx = parseNumber(p);
                skipCommaWhitespace(p);
                float ry = parseNumber(p);
                skipCommaWhitespace(p);
                float rotation = parseNumber(p);
                bool largeArc = parseFlag(p);
                bool sweep = parseFlag(p);
                skipCommaWhitespace(p);
                glm::vec2 pt = parsePoint(p, relative);
                arcTo(rx, ry, rotation, largeArc, sweep, pt);
                break;
            }
            case 'Z':
                closePath();
                break;
            default:
                break;
            }

            skipCommaWhitespace(p);

        } while (*p && !isCommand(*p) && isDigitStart(*p) && upperCmd != 'Z');
    }

    finishContour();
}

Shape createFromSVGPath(const char* pathData)
{
    return SVGPathParser::parse(pathData);
}

Shape createFromSVGPath(const std::string& pathData)
{
    return SVGPathParser::parse(pathData);
}

Shape createFromSVGPathNormalized(const char* pathData, float targetSize)
{
    glm::vec4 bounds;
    Shape shape = SVGPathParser::parse(pathData, &bounds);

    if (shape.isEmpty())
    {
        return shape;
    }

    // Calculate center and scale
    float width = bounds.z - bounds.x;
    float height = bounds.w - bounds.y;
    float maxDim = std::max(width, height);

    if (maxDim < 1e-6f)
    {
        return shape;  // Degenerate shape
    }

    float scale = targetSize / maxDim;
    glm::vec2 center((bounds.x + bounds.z) * 0.5f, (bounds.y + bounds.w) * 0.5f);

    // Transform all edges
    for (auto& contour : shape.contours)
    {
        for (auto& edge : contour.edges)
        {
            if (auto* linear = dynamic_cast<LinearEdge*>(edge.get()))
            {
                linear->p0 = (linear->p0 - center) * scale;
                linear->p1 = (linear->p1 - center) * scale;
            }
            else if (auto* quadratic = dynamic_cast<QuadraticEdge*>(edge.get()))
            {
                quadratic->p0 = (quadratic->p0 - center) * scale;
                quadratic->p1 = (quadratic->p1 - center) * scale;
                quadratic->p2 = (quadratic->p2 - center) * scale;
            }
            else if (auto* cubic = dynamic_cast<CubicEdge*>(edge.get()))
            {
                cubic->p0 = (cubic->p0 - center) * scale;
                cubic->p1 = (cubic->p1 - center) * scale;
                cubic->p2 = (cubic->p2 - center) * scale;
                cubic->p3 = (cubic->p3 - center) * scale;
            }
        }
    }

    return shape;
}

}  // namespace msdf

#endif  // DEDICATED
