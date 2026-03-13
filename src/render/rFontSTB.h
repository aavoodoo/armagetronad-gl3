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

#ifndef RFONTSTB_H
#define RFONTSTB_H

#include "rFontInterface.h"
#include "tRectPacker.h"
#include <vector>
#include <unordered_map>
#include <memory>
#include <cstdint>

//! stb_truetype based font implementation
class rFontSTB : public rIFont
{
public:
    rFontSTB();
    ~rFontSTB() override;

    // rIFont interface
    bool Load(const char* path, int size) override;
    bool IsValid() const override;
    float GetLineHeight() const override;
    float GetAscender() const override;
    float GetDescender() const override;
    bool GetGlyphMetrics(unsigned int codepoint, rGlyphMetrics& metrics) override;
    float GetTextWidth(const char* text) override;
    void GetTextBounds(const char* text, rTextBounds& bounds) override;
    void Render(const char* text) override;
    float GetKerning(unsigned int left, unsigned int right) override;

    //! Get the texture atlas ID for rendering
    unsigned int GetTextureId() const { return textureId_; }

private:
    //! Cached glyph data
    struct CachedGlyph
    {
        rGlyphMetrics metrics;
        bool loaded;
    };

    //! Load a glyph into the cache
    bool LoadGlyph(unsigned int codepoint);

    //! Ensure atlas has enough space, grow if needed
    bool EnsureAtlasSpace(int width, int height);

    //! Create or resize the texture atlas
    void CreateAtlas(int width, int height);

    //! Update a region of the atlas texture
    void UpdateAtlasRegion(int x, int y, int width, int height, const unsigned char* data);

    //! Decode UTF-8 codepoint from string
    //! @param text Input string pointer, advanced past the decoded codepoint
    //! @return Unicode codepoint, or 0 on error
    static unsigned int DecodeUTF8(const char*& text);

    // Font data
    std::vector<unsigned char> fontData_;
    void* fontInfo_;  // stbtt_fontinfo*
    float scale_;
    int ascent_;
    int descent_;
    int lineGap_;
    int fontSize_;
    bool valid_;

    // Texture atlas
    unsigned int textureId_;
    int atlasWidth_;
    int atlasHeight_;
    std::unique_ptr<tRectPacker> packer_;
    std::vector<unsigned char> atlasData_;

    // Glyph cache
    std::unordered_map<unsigned int, CachedGlyph> glyphCache_;

    // Kerning cache (key = (left << 32) | right for full Unicode support)
    std::unordered_map<uint64_t, float> kerningCache_;
};

#endif // RFONTSTB_H
