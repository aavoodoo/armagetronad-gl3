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

stb_truetype based font implementation

*/

#include "aa_config.h"

#ifndef DEDICATED

#include "rFontSTB.h"
#include "rGL.h"
#include "rRender.h"
#include "tDirectories.h"

#include <fstream>
#include <cstring>

// stb_truetype implementation
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

// Initial atlas size
static const int INITIAL_ATLAS_WIDTH = 512;
static const int INITIAL_ATLAS_HEIGHT = 512;
static const int MAX_ATLAS_SIZE = 4096;

rFontSTB::rFontSTB()
    : fontInfo_(nullptr)
    , scale_(0)
    , ascent_(0)
    , descent_(0)
    , lineGap_(0)
    , fontSize_(0)
    , valid_(false)
    , textureId_(0)
    , atlasWidth_(0)
    , atlasHeight_(0)
{
}

rFontSTB::~rFontSTB()
{
    if (textureId_ != 0)
    {
        glDeleteTextures(1, &textureId_);
    }
    delete static_cast<stbtt_fontinfo*>(fontInfo_);
}

bool rFontSTB::Load(const char* path, int size)
{
    // Clean up previous font
    if (fontInfo_)
    {
        delete static_cast<stbtt_fontinfo*>(fontInfo_);
        fontInfo_ = nullptr;
    }
    fontData_.clear();
    glyphCache_.clear();
    kerningCache_.clear();
    valid_ = false;

    // Load font file
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open())
    {
        return false;
    }

    std::streamsize fileSize = file.tellg();
    file.seekg(0, std::ios::beg);

    fontData_.resize(static_cast<size_t>(fileSize));
    if (!file.read(reinterpret_cast<char*>(fontData_.data()), fileSize))
    {
        fontData_.clear();
        return false;
    }
    file.close();

    // Initialize stb_truetype
    fontInfo_ = new stbtt_fontinfo;
    stbtt_fontinfo* info = static_cast<stbtt_fontinfo*>(fontInfo_);

    if (!stbtt_InitFont(info, fontData_.data(), 0))
    {
        delete info;
        fontInfo_ = nullptr;
        fontData_.clear();
        return false;
    }

    // Calculate scaling
    fontSize_ = size;
    scale_ = stbtt_ScaleForPixelHeight(info, static_cast<float>(size));

    // Get font metrics
    stbtt_GetFontVMetrics(info, &ascent_, &descent_, &lineGap_);

    // Create initial texture atlas
    CreateAtlas(INITIAL_ATLAS_WIDTH, INITIAL_ATLAS_HEIGHT);

    // Pre-load ASCII characters for better performance
    for (unsigned int c = 32; c < 127; ++c)
    {
        LoadGlyph(c);
    }

    valid_ = true;
    return true;
}

bool rFontSTB::IsValid() const
{
    return valid_;
}

float rFontSTB::GetLineHeight() const
{
    return (ascent_ - descent_ + lineGap_) * scale_;
}

float rFontSTB::GetAscender() const
{
    return ascent_ * scale_;
}

float rFontSTB::GetDescender() const
{
    return descent_ * scale_;
}

bool rFontSTB::GetGlyphMetrics(unsigned int codepoint, rGlyphMetrics& metrics)
{
    auto it = glyphCache_.find(codepoint);
    if (it != glyphCache_.end() && it->second.loaded)
    {
        metrics = it->second.metrics;
        return true;
    }

    if (LoadGlyph(codepoint))
    {
        metrics = glyphCache_[codepoint].metrics;
        return true;
    }

    return false;
}

bool rFontSTB::LoadGlyph(unsigned int codepoint)
{
    if (!fontInfo_)
        return false;

    stbtt_fontinfo* info = static_cast<stbtt_fontinfo*>(fontInfo_);

    // Check if already cached
    auto it = glyphCache_.find(codepoint);
    if (it != glyphCache_.end())
    {
        return it->second.loaded;
    }

    // Get glyph index
    int glyphIndex = stbtt_FindGlyphIndex(info, static_cast<int>(codepoint));

    // Get glyph metrics
    int advanceWidth, leftSideBearing;
    stbtt_GetGlyphHMetrics(info, glyphIndex, &advanceWidth, &leftSideBearing);

    int x0, y0, x1, y1;
    stbtt_GetGlyphBitmapBox(info, glyphIndex, scale_, scale_, &x0, &y0, &x1, &y1);

    int glyphWidth = x1 - x0;
    int glyphHeight = y1 - y0;

    CachedGlyph cached;
    cached.metrics.width = glyphWidth;
    cached.metrics.height = glyphHeight;
    cached.metrics.bearingX = x0;
    cached.metrics.bearingY = -y0; // Convert to top-down
    cached.metrics.advance = static_cast<int>(advanceWidth * scale_);
    cached.metrics.textureId = textureId_;
    cached.loaded = false;

    // Handle empty glyphs (like space)
    if (glyphWidth <= 0 || glyphHeight <= 0)
    {
        cached.metrics.texU0 = 0;
        cached.metrics.texV0 = 0;
        cached.metrics.texU1 = 0;
        cached.metrics.texV1 = 0;
        cached.loaded = true;
        glyphCache_[codepoint] = cached;
        return true;
    }

    // Find space in atlas
    int atlasX, atlasY;
    if (!packer_->Pack(glyphWidth, glyphHeight, atlasX, atlasY))
    {
        // Need to grow atlas
        if (!EnsureAtlasSpace(glyphWidth, glyphHeight))
        {
            glyphCache_[codepoint] = cached;
            return false;
        }
        if (!packer_->Pack(glyphWidth, glyphHeight, atlasX, atlasY))
        {
            glyphCache_[codepoint] = cached;
            return false;
        }
    }

    // Render glyph to temporary buffer
    std::vector<unsigned char> glyphBitmap(glyphWidth * glyphHeight);
    stbtt_MakeGlyphBitmap(info, glyphBitmap.data(), glyphWidth, glyphHeight,
                          glyphWidth, scale_, scale_, glyphIndex);

    // Update atlas texture
    UpdateAtlasRegion(atlasX, atlasY, glyphWidth, glyphHeight, glyphBitmap.data());

    // Store texture coordinates
    cached.metrics.texU0 = static_cast<float>(atlasX) / atlasWidth_;
    cached.metrics.texV0 = static_cast<float>(atlasY) / atlasHeight_;
    cached.metrics.texU1 = static_cast<float>(atlasX + glyphWidth) / atlasWidth_;
    cached.metrics.texV1 = static_cast<float>(atlasY + glyphHeight) / atlasHeight_;
    cached.loaded = true;

    glyphCache_[codepoint] = cached;
    return true;
}

bool rFontSTB::EnsureAtlasSpace(int width, int height)
{
    // Try doubling atlas size
    int newWidth = atlasWidth_ * 2;
    int newHeight = atlasHeight_ * 2;

    if (newWidth > MAX_ATLAS_SIZE || newHeight > MAX_ATLAS_SIZE)
    {
        return false;
    }

    // Create new larger atlas
    CreateAtlas(newWidth, newHeight);

    // Re-render all cached glyphs
    std::vector<unsigned int> codepoints;
    for (const auto& pair : glyphCache_)
    {
        codepoints.push_back(pair.first);
    }
    glyphCache_.clear();

    for (unsigned int cp : codepoints)
    {
        LoadGlyph(cp);
    }

    return true;
}

void rFontSTB::CreateAtlas(int width, int height)
{
    atlasWidth_ = width;
    atlasHeight_ = height;
    atlasData_.resize(width * height, 0);
    packer_ = std::make_unique<tRectPacker>(width, height);

    // Create or recreate OpenGL texture
    if (textureId_ == 0)
    {
        glGenTextures(1, &textureId_);
    }

    glBindTexture(GL_TEXTURE_2D, textureId_);
    // Set pixel alignment to 1 - glyph bitmaps are tightly packed
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    // Use GL_RED format for GL3 compatibility, with swizzle to map R->A and set RGB to 1
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, width, height, 0,
                 GL_RED, GL_UNSIGNED_BYTE, atlasData_.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // Swizzle: sample R channel as Alpha, RGB as 1 (white)
    // This makes font glyphs work correctly with texColor * vColor in shader
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_ONE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GL_ONE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_ONE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_RED);
}

void rFontSTB::UpdateAtlasRegion(int x, int y, int width, int height, const unsigned char* data)
{
    // Update local copy
    for (int row = 0; row < height; ++row)
    {
        memcpy(&atlasData_[(y + row) * atlasWidth_ + x],
               &data[row * width], width);
    }

    // Update GPU texture
    glBindTexture(GL_TEXTURE_2D, textureId_);
    // Set pixel alignment to 1 - glyph bitmaps are tightly packed
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height,
                    GL_RED, GL_UNSIGNED_BYTE, data);
}

float rFontSTB::GetTextWidth(const char* text)
{
    if (!valid_ || !text)
        return 0;

    float width = 0;
    unsigned int prevCodepoint = 0;

    while (*text)
    {
        unsigned int codepoint = DecodeUTF8(text);
        if (codepoint == 0)
            break;

        // Add kerning
        if (prevCodepoint != 0)
        {
            width += GetKerning(prevCodepoint, codepoint);
        }

        rGlyphMetrics metrics;
        if (GetGlyphMetrics(codepoint, metrics))
        {
            width += metrics.advance;
        }

        prevCodepoint = codepoint;
    }

    return width;
}

void rFontSTB::GetTextBounds(const char* text, rTextBounds& bounds)
{
    bounds = rTextBounds();

    if (!valid_ || !text || !*text)
        return;

    float x = 0;
    float minY = 0;
    float maxY = 0;
    unsigned int prevCodepoint = 0;
    bool first = true;

    while (*text)
    {
        unsigned int codepoint = DecodeUTF8(text);
        if (codepoint == 0)
            break;

        // Add kerning
        if (prevCodepoint != 0)
        {
            x += GetKerning(prevCodepoint, codepoint);
        }

        rGlyphMetrics metrics;
        if (GetGlyphMetrics(codepoint, metrics))
        {
            if (first)
            {
                bounds.minX = static_cast<float>(metrics.bearingX);
                first = false;
            }

            float glyphTop = static_cast<float>(metrics.bearingY);
            float glyphBottom = glyphTop - metrics.height;

            if (glyphTop > maxY) maxY = glyphTop;
            if (glyphBottom < minY) minY = glyphBottom;

            x += metrics.advance;
        }

        prevCodepoint = codepoint;
    }

    bounds.maxX = x;
    bounds.minY = minY;
    bounds.maxY = maxY;
}

void rFontSTB::Render(const char* text)
{
    if (!valid_ || !text || !*text)
        return;

    // Pre-load all glyphs BEFORE starting rendering to prevent atlas growth
    // during the render batch. This ensures texture coordinates stay valid.
    {
        const char* preloadText = text;
        while (*preloadText)
        {
            unsigned int codepoint = DecodeUTF8(preloadText);
            if (codepoint == 0)
                break;
            rGlyphMetrics unused;
            GetGlyphMetrics(codepoint, unused);
        }
    }

    // Ensure we're using texture unit 0 which the shader expects
    RenderActiveTexture(GL_TEXTURE0);
    RenderBindTexture(GL_TEXTURE_2D, textureId_);
    RenderEnableState(GL_TEXTURE_2D);
    RenderEnableState(GL_BLEND);
    RenderBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    BeginQuads();

    float x = 0;
    float baseline = 0;
    unsigned int prevCodepoint = 0;

    while (*text)
    {
        unsigned int codepoint = DecodeUTF8(text);
        if (codepoint == 0)
            break;

        // Add kerning
        if (prevCodepoint != 0)
        {
            x += GetKerning(prevCodepoint, codepoint);
        }

        rGlyphMetrics metrics;
        if (GetGlyphMetrics(codepoint, metrics) && metrics.width > 0)
        {
            float x0 = x + metrics.bearingX;
            float y0 = baseline + metrics.bearingY;
            float x1 = x0 + metrics.width;
            float y1 = y0 - metrics.height;

            TexCoord(metrics.texU0, metrics.texV0);
            Vertex(x0, y0);

            TexCoord(metrics.texU1, metrics.texV0);
            Vertex(x1, y0);

            TexCoord(metrics.texU1, metrics.texV1);
            Vertex(x1, y1);

            TexCoord(metrics.texU0, metrics.texV1);
            Vertex(x0, y1);
        }

        x += metrics.advance;
        prevCodepoint = codepoint;
    }

    RenderEnd();
}

float rFontSTB::GetKerning(unsigned int left, unsigned int right)
{
    if (!fontInfo_)
        return 0;

    // Use 64-bit key for full Unicode support (codepoints can be up to 0x10FFFF)
    uint64_t key = (static_cast<uint64_t>(left) << 32) | static_cast<uint64_t>(right);
    auto it = kerningCache_.find(key);
    if (it != kerningCache_.end())
    {
        return it->second;
    }

    stbtt_fontinfo* info = static_cast<stbtt_fontinfo*>(fontInfo_);
    int kern = stbtt_GetCodepointKernAdvance(info, static_cast<int>(left), static_cast<int>(right));
    float kernScaled = kern * scale_;

    kerningCache_[key] = kernScaled;
    return kernScaled;
}

unsigned int rFontSTB::DecodeUTF8(const char*& text)
{
    if (!text || !*text)
        return 0;

    unsigned char c = static_cast<unsigned char>(*text++);

    // ASCII
    if (c < 0x80)
    {
        return c;
    }

    // Multi-byte sequence
    unsigned int codepoint = 0;
    int extraBytes = 0;

    if ((c & 0xE0) == 0xC0)
    {
        codepoint = c & 0x1F;
        extraBytes = 1;
    }
    else if ((c & 0xF0) == 0xE0)
    {
        codepoint = c & 0x0F;
        extraBytes = 2;
    }
    else if ((c & 0xF8) == 0xF0)
    {
        codepoint = c & 0x07;
        extraBytes = 3;
    }
    else
    {
        // Invalid UTF-8
        return 0xFFFD; // Replacement character
    }

    for (int i = 0; i < extraBytes; ++i)
    {
        if (!*text)
            return 0xFFFD;

        c = static_cast<unsigned char>(*text++);
        if ((c & 0xC0) != 0x80)
            return 0xFFFD;

        codepoint = (codepoint << 6) | (c & 0x3F);
    }

    return codepoint;
}

// Factory implementation
#include "rFontInterface.h"
#include "tString.h"

static bool s_useSTB = true;

std::unique_ptr<rIFont> rFontFactory::Create(tString const& path, int size)
{
    auto font = std::make_unique<rFontSTB>();
    if (font->Load(static_cast<const char*>(path), size))
    {
        return font;
    }
    return nullptr;
}

void rFontFactory::SetBackend(bool useSTB)
{
    s_useSTB = useSTB;
}

bool rFontFactory::IsSTBAvailable()
{
    return true;
}

bool rFontFactory::IsFTGLAvailable()
{
    return false;
}

#endif // DEDICATED
