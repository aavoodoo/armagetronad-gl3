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

Templated texture atlas for font rendering with MSDF support

*/

#ifndef RFONTATLAS_H
#define RFONTATLAS_H

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "tRectPacker.h"
#include <vector>
#include <memory>
#include <algorithm>

#ifndef DEDICATED
#include "rGL.h"
#endif

//! Traits for atlas pixel types - maps glm types to GL formats
template <typename Pixel>
struct AtlasTraits;

//! Single channel (SDF)
template <>
struct AtlasTraits<glm::u8vec1>
{
    static constexpr int channels = 1;
#ifndef DEDICATED
    static constexpr GLenum format = GL_RED;
    static constexpr GLenum internalFormat = GL_R8;
#endif
    using float_type = float;

    static glm::u8vec1 fromFloat(float f)
    {
        return glm::u8vec1(static_cast<unsigned char>(glm::clamp(f * 255.0f, 0.0f, 255.0f)));
    }
};

//! RGB (MSDF)
template <>
struct AtlasTraits<glm::u8vec3>
{
    static constexpr int channels = 3;
#ifndef DEDICATED
    static constexpr GLenum format = GL_RGB;
    static constexpr GLenum internalFormat = GL_RGB8;
#endif
    using float_type = glm::vec3;

    static glm::u8vec3 fromFloat(const glm::vec3& f)
    {
        return glm::u8vec3(
            static_cast<unsigned char>(glm::clamp(f.r * 255.0f, 0.0f, 255.0f)),
            static_cast<unsigned char>(glm::clamp(f.g * 255.0f, 0.0f, 255.0f)),
            static_cast<unsigned char>(glm::clamp(f.b * 255.0f, 0.0f, 255.0f)));
    }
};

//! RGBA (MTSDF)
template <>
struct AtlasTraits<glm::u8vec4>
{
    static constexpr int channels = 4;
#ifndef DEDICATED
    static constexpr GLenum format = GL_RGBA;
    static constexpr GLenum internalFormat = GL_RGBA8;
#endif
    using float_type = glm::vec4;

    static glm::u8vec4 fromFloat(const glm::vec4& f)
    {
        return glm::u8vec4(
            static_cast<unsigned char>(glm::clamp(f.r * 255.0f, 0.0f, 255.0f)),
            static_cast<unsigned char>(glm::clamp(f.g * 255.0f, 0.0f, 255.0f)),
            static_cast<unsigned char>(glm::clamp(f.b * 255.0f, 0.0f, 255.0f)),
            static_cast<unsigned char>(glm::clamp(f.a * 255.0f, 0.0f, 255.0f)));
    }
};

//! Templated texture atlas using skyline packing
//! @tparam Pixel Pixel type (glm::u8vec1, glm::u8vec3, or glm::u8vec4)
template <typename Pixel>
class rFontAtlas
{
public:
    using traits = AtlasTraits<Pixel>;
    using float_pixel = typename traits::float_type;

    rFontAtlas(int initialWidth, int initialHeight, int maxSize);
    ~rFontAtlas();

    //! Pack a rectangle, returns position or fails
    //! @param width Width of rectangle to pack
    //! @param height Height of rectangle to pack
    //! @param outX Output X position in atlas
    //! @param outY Output Y position in atlas
    //! @return true if rectangle was successfully packed
    bool pack(int width, int height, int& outX, int& outY);

    //! Upload from float bitmap (converts to uint8)
    //! @param x X position in atlas
    //! @param y Y position in atlas
    //! @param w Width of region
    //! @param h Height of region
    //! @param floatData Pointer to float pixel data
    void uploadFromFloat(int x, int y, int w, int h, const float_pixel* floatData);

    //! Upload raw byte data
    //! @param x X position in atlas
    //! @param y Y position in atlas
    //! @param w Width of region
    //! @param h Height of region
    //! @param data Pointer to pixel data
    void upload(int x, int y, int w, int h, const Pixel* data);

    //! Grow atlas (doubles size up to max)
    //! @return true if growth was successful
    bool grow();

    //! Reset all allocations
    void reset();

    //! Get OpenGL texture ID
    unsigned int textureId() const { return textureId_; }

    //! Get atlas width
    int width() const { return width_; }

    //! Get atlas height
    int height() const { return height_; }

    //! Check if atlas needs to be re-uploaded after grow
    bool needsReupload() const { return needsReupload_; }

    //! Clear reupload flag
    void clearReuploadFlag() { needsReupload_ = false; }

private:
    void createTexture();
    void setupTextureParams();
    void uploadFullTexture();

    int width_, height_, maxSize_;
    unsigned int textureId_ = 0;
    std::unique_ptr<tRectPacker> packer_;
    std::vector<Pixel> data_;  // CPU-side copy for regrowth
    bool needsReupload_ = false;
};

// Convenient type aliases
using rFontAtlasSDF = rFontAtlas<glm::u8vec1>;
using rFontAtlasMSDF = rFontAtlas<glm::u8vec3>;
using rFontAtlasMTSDF = rFontAtlas<glm::u8vec4>;

//=============================================================================
// Template implementation
//=============================================================================

template <typename Pixel>
rFontAtlas<Pixel>::rFontAtlas(int initialWidth, int initialHeight, int maxSize)
    : width_(initialWidth)
    , height_(initialHeight)
    , maxSize_(maxSize)
    , textureId_(0)
{
    data_.resize(width_ * height_);
    std::fill(data_.begin(), data_.end(), Pixel());
    packer_ = std::unique_ptr<tRectPacker>(new tRectPacker(width_, height_));
    createTexture();
}

template <typename Pixel>
rFontAtlas<Pixel>::~rFontAtlas()
{
#ifndef DEDICATED
    if (textureId_ != 0)
    {
        glDeleteTextures(1, &textureId_);
    }
#endif
}

template <typename Pixel>
void rFontAtlas<Pixel>::createTexture()
{
#ifndef DEDICATED
    if (textureId_ == 0)
    {
        glGenTextures(1, &textureId_);
    }

    glBindTexture(GL_TEXTURE_2D, textureId_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glTexImage2D(GL_TEXTURE_2D, 0, traits::internalFormat,
                 width_, height_, 0, traits::format,
                 GL_UNSIGNED_BYTE, data_.data());

    setupTextureParams();
#endif
}

template <typename Pixel>
void rFontAtlas<Pixel>::setupTextureParams()
{
#ifndef DEDICATED
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
#endif
}

template <typename Pixel>
void rFontAtlas<Pixel>::uploadFullTexture()
{
#ifndef DEDICATED
    glBindTexture(GL_TEXTURE_2D, textureId_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glTexImage2D(GL_TEXTURE_2D, 0, traits::internalFormat,
                 width_, height_, 0, traits::format,
                 GL_UNSIGNED_BYTE, data_.data());
#endif
}

template <typename Pixel>
bool rFontAtlas<Pixel>::pack(int rectWidth, int rectHeight, int& outX, int& outY)
{
    return packer_->Pack(rectWidth, rectHeight, outX, outY);
}

template <typename Pixel>
void rFontAtlas<Pixel>::uploadFromFloat(int x, int y, int w, int h, const float_pixel* floatData)
{
    // Convert float data to uint8
    std::vector<Pixel> converted(w * h);
    for (int i = 0; i < w * h; ++i)
    {
        converted[i] = traits::fromFloat(floatData[i]);
    }
    upload(x, y, w, h, converted.data());
}

template <typename Pixel>
void rFontAtlas<Pixel>::upload(int x, int y, int w, int h, const Pixel* pixelData)
{
    // Update CPU-side copy
    for (int row = 0; row < h; ++row)
    {
        for (int col = 0; col < w; ++col)
        {
            data_[(y + row) * width_ + (x + col)] = pixelData[row * w + col];
        }
    }

#ifndef DEDICATED
    // Update GPU texture
    glBindTexture(GL_TEXTURE_2D, textureId_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h,
                    traits::format, GL_UNSIGNED_BYTE, pixelData);
#endif
}

template <typename Pixel>
bool rFontAtlas<Pixel>::grow()
{
    int newWidth = width_ * 2;
    int newHeight = height_ * 2;

    if (newWidth > maxSize_ || newHeight > maxSize_)
    {
        return false;
    }

    // Create new larger data buffer
    std::vector<Pixel> newData(newWidth * newHeight);
    std::fill(newData.begin(), newData.end(), Pixel());

    // Copy old data (top-left corner of new atlas)
    for (int row = 0; row < height_; ++row)
    {
        for (int col = 0; col < width_; ++col)
        {
            newData[row * newWidth + col] = data_[row * width_ + col];
        }
    }

    // Update state
    width_ = newWidth;
    height_ = newHeight;
    data_ = std::move(newData);
    packer_ = std::unique_ptr<tRectPacker>(new tRectPacker(width_, height_));
    needsReupload_ = true;

    // Recreate GPU texture
    createTexture();

    return true;
}

template <typename Pixel>
void rFontAtlas<Pixel>::reset()
{
    packer_->Reset();
    std::fill(data_.begin(), data_.end(), Pixel());
    uploadFullTexture();
    needsReupload_ = false;
}

#endif  // RFONTATLAS_H
