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

#include "rRenderStateCache.h"

#ifndef DEDICATED
#include "rGL.h"
#endif

#include <cmath>
#include <cstring>

//=============================================================================
// rRenderStateCache implementation
//=============================================================================

rRenderStateCache& rRenderStateCache::Instance()
{
    static rRenderStateCache instance;
    return instance;
}

rRenderStateCache::rRenderStateCache()
    : depthTestEnabled_(false)
    , depthWriteEnabled_(true)
    , depthFunc_(0)
    , blendEnabled_(false)
    , blendSrc_(0)
    , blendDst_(0)
    , activeTextureUnit_(0)
    , currentProgram_(0)
    , currentVAO_(0)
    , colorMaskR_(true)
    , colorMaskG_(true)
    , colorMaskB_(true)
    , colorMaskA_(true)
    , cullFaceEnabled_(false)
    , cullMode_(0)
    , frontFace_(0)
    , scissorTestEnabled_(false)
    , scissorX_(0)
    , scissorY_(0)
    , scissorW_(0)
    , scissorH_(0)
    , viewportX_(0)
    , viewportY_(0)
    , viewportW_(0)
    , viewportH_(0)
    , lineWidth_(-1.0f)
    , clearColorValid_(false)
    , clearR_(0)
    , clearG_(0)
    , clearB_(0)
    , clearA_(0)
    , initialized_(false)
    , stateChanges_(0)
    , redundantCalls_(0)
{
    std::memset(boundTextures_, 0, sizeof(boundTextures_));
}

void rRenderStateCache::Invalidate()
{
    initialized_ = false;
    std::memset(boundTextures_, 0, sizeof(boundTextures_));
    currentProgram_ = 0;
    currentVAO_ = 0;
    enabledCaps_.clear();
    lineWidth_ = -1.0f;
    clearColorValid_ = false;
}

void rRenderStateCache::ResetStats()
{
    stateChanges_ = 0;
    redundantCalls_ = 0;
}

//-----------------------------------------------------------------------------
// Depth state
//-----------------------------------------------------------------------------

void rRenderStateCache::SetDepthTest(bool enabled)
{
#ifndef DEDICATED
    if (initialized_ && depthTestEnabled_ == enabled)
    {
        redundantCalls_++;
        return;
    }

    if (enabled)
    {
        glEnable(GL_DEPTH_TEST);
    }
    else
    {
        glDisable(GL_DEPTH_TEST);
    }

    depthTestEnabled_ = enabled;
    stateChanges_++;
#endif
}

void rRenderStateCache::SetDepthWrite(bool enabled)
{
#ifndef DEDICATED
    if (initialized_ && depthWriteEnabled_ == enabled)
    {
        redundantCalls_++;
        return;
    }

    glDepthMask(enabled ? GL_TRUE : GL_FALSE);
    depthWriteEnabled_ = enabled;
    stateChanges_++;
#endif
}

void rRenderStateCache::SetDepthFunc(uint32_t func)
{
#ifndef DEDICATED
    if (initialized_ && depthFunc_ == func)
    {
        redundantCalls_++;
        return;
    }

    glDepthFunc(func);
    depthFunc_ = func;
    stateChanges_++;
#endif
}

//-----------------------------------------------------------------------------
// Blend state
//-----------------------------------------------------------------------------

void rRenderStateCache::SetBlend(bool enabled)
{
#ifndef DEDICATED
    if (initialized_ && blendEnabled_ == enabled)
    {
        redundantCalls_++;
        return;
    }

    if (enabled)
    {
        glEnable(GL_BLEND);
    }
    else
    {
        glDisable(GL_BLEND);
    }

    blendEnabled_ = enabled;
    stateChanges_++;
#endif
}

void rRenderStateCache::SetBlendFunc(uint32_t src, uint32_t dst)
{
#ifndef DEDICATED
    if (initialized_ && blendSrc_ == src && blendDst_ == dst)
    {
        redundantCalls_++;
        return;
    }

    glBlendFunc(src, dst);
    blendSrc_ = src;
    blendDst_ = dst;
    stateChanges_++;
#endif
}

void rRenderStateCache::SetBlendMode(rBlendMode mode)
{
#ifndef DEDICATED
    switch (mode)
    {
    case rBlendMode::Opaque:
        SetBlendFunc(GL_ONE, GL_ZERO);
        break;
    case rBlendMode::Alpha:
        SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case rBlendMode::Additive:
        SetBlendFunc(GL_SRC_ALPHA, GL_ONE);
        break;
    case rBlendMode::Multiply:
        SetBlendFunc(GL_DST_COLOR, GL_ZERO);
        break;
    case rBlendMode::PremultipliedAlpha:
        SetBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        break;
    }
#endif
}

//-----------------------------------------------------------------------------
// Texture state
//-----------------------------------------------------------------------------

void rRenderStateCache::BindTexture(uint32_t textureId)
{
    BindTexture(0, textureId);
}

void rRenderStateCache::BindTexture(uint32_t unit, uint32_t textureId)
{
#ifndef DEDICATED
    if (unit >= 8)
        return;

    if (initialized_ && boundTextures_[unit] == textureId)
    {
        redundantCalls_++;
        return;
    }

    SetActiveTexture(unit);
    glBindTexture(GL_TEXTURE_2D, textureId);
    boundTextures_[unit] = textureId;
    stateChanges_++;
#endif
}

void rRenderStateCache::SetActiveTexture(uint32_t unit)
{
#ifndef DEDICATED
    if (unit >= 8)
        return;

    if (initialized_ && activeTextureUnit_ == unit)
    {
        return; // Don't count as redundant, it's an internal optimization
    }

    glActiveTexture(GL_TEXTURE0 + unit);
    activeTextureUnit_ = unit;
#endif
}

//-----------------------------------------------------------------------------
// Shader state
//-----------------------------------------------------------------------------

void rRenderStateCache::UseProgram(uint32_t program)
{
#ifndef DEDICATED
    if (initialized_ && currentProgram_ == program)
    {
        redundantCalls_++;
        return;
    }

    glUseProgram(program);
    currentProgram_ = program;
    stateChanges_++;
#endif
}

//-----------------------------------------------------------------------------
// VAO state
//-----------------------------------------------------------------------------

void rRenderStateCache::BindVAO(uint32_t vao)
{
#ifndef DEDICATED
    if (initialized_ && currentVAO_ == vao)
    {
        redundantCalls_++;
        return;
    }

    glBindVertexArray(vao);
    currentVAO_ = vao;
    stateChanges_++;
#endif
}

//-----------------------------------------------------------------------------
// Color state
//-----------------------------------------------------------------------------

void rRenderStateCache::SetColorMask(bool r, bool g, bool b, bool a)
{
#ifndef DEDICATED
    if (initialized_ && colorMaskR_ == r && colorMaskG_ == g && colorMaskB_ == b &&
        colorMaskA_ == a)
    {
        redundantCalls_++;
        return;
    }

    glColorMask(r ? GL_TRUE : GL_FALSE, g ? GL_TRUE : GL_FALSE, b ? GL_TRUE : GL_FALSE,
                a ? GL_TRUE : GL_FALSE);
    colorMaskR_ = r;
    colorMaskG_ = g;
    colorMaskB_ = b;
    colorMaskA_ = a;
    stateChanges_++;
#endif
}

//-----------------------------------------------------------------------------
// Culling state
//-----------------------------------------------------------------------------

void rRenderStateCache::SetCullFace(bool enabled)
{
#ifndef DEDICATED
    if (initialized_ && cullFaceEnabled_ == enabled)
    {
        redundantCalls_++;
        return;
    }

    if (enabled)
    {
        glEnable(GL_CULL_FACE);
    }
    else
    {
        glDisable(GL_CULL_FACE);
    }

    cullFaceEnabled_ = enabled;
    stateChanges_++;
#endif
}

void rRenderStateCache::SetCullMode(uint32_t mode)
{
#ifndef DEDICATED
    if (initialized_ && cullMode_ == mode)
    {
        redundantCalls_++;
        return;
    }

    glCullFace(mode);
    cullMode_ = mode;
    stateChanges_++;
#endif
}

void rRenderStateCache::SetFrontFace(uint32_t mode)
{
#ifndef DEDICATED
    if (initialized_ && frontFace_ == mode)
    {
        redundantCalls_++;
        return;
    }

    glFrontFace(mode);
    frontFace_ = mode;
    stateChanges_++;
#endif
}

//-----------------------------------------------------------------------------
// Scissor state
//-----------------------------------------------------------------------------

void rRenderStateCache::SetScissorTest(bool enabled)
{
#ifndef DEDICATED
    if (initialized_ && scissorTestEnabled_ == enabled)
    {
        redundantCalls_++;
        return;
    }

    if (enabled)
    {
        glEnable(GL_SCISSOR_TEST);
    }
    else
    {
        glDisable(GL_SCISSOR_TEST);
    }

    scissorTestEnabled_ = enabled;
    stateChanges_++;
#endif
}

void rRenderStateCache::SetScissor(int x, int y, int width, int height)
{
#ifndef DEDICATED
    if (initialized_ && scissorX_ == x && scissorY_ == y && scissorW_ == width &&
        scissorH_ == height)
    {
        redundantCalls_++;
        return;
    }

    glScissor(x, y, width, height);
    scissorX_ = x;
    scissorY_ = y;
    scissorW_ = width;
    scissorH_ = height;
    stateChanges_++;
#endif
}

//-----------------------------------------------------------------------------
// Viewport state
//-----------------------------------------------------------------------------

void rRenderStateCache::SetViewport(int x, int y, int width, int height)
{
#ifndef DEDICATED
    if (initialized_ && viewportX_ == x && viewportY_ == y && viewportW_ == width &&
        viewportH_ == height)
    {
        redundantCalls_++;
        return;
    }

    glViewport(x, y, width, height);
    viewportX_ = x;
    viewportY_ = y;
    viewportW_ = width;
    viewportH_ = height;
    stateChanges_++;
#endif
}

//-----------------------------------------------------------------------------
// Generic capability state
//-----------------------------------------------------------------------------

bool rRenderStateCache::SetEnabled(int capability, bool enabled)
{
#ifndef DEDICATED
    // Route known capabilities to their dedicated methods (no redundant GL calls)
    if (capability == GL_BLEND)
    {
        bool changed = (blendEnabled_ != enabled) || !initialized_;
        SetBlend(enabled);
        return changed;
    }
    if (capability == GL_DEPTH_TEST)
    {
        bool changed = (depthTestEnabled_ != enabled) || !initialized_;
        SetDepthTest(enabled);
        return changed;
    }
    if (capability == GL_CULL_FACE)
    {
        bool changed = (cullFaceEnabled_ != enabled) || !initialized_;
        SetCullFace(enabled);
        return changed;
    }
    if (capability == GL_SCISSOR_TEST)
    {
        bool changed = (scissorTestEnabled_ != enabled) || !initialized_;
        SetScissorTest(enabled);
        return changed;
    }

    // Don't cache GL_TEXTURE_2D — too many direct glEnable/glDisable calls
    // throughout the codebase cause the cache to desync.
    if (capability == GL_TEXTURE_2D)
    {
        if (enabled)
            glEnable(GL_TEXTURE_2D);
        else
            glDisable(GL_TEXTURE_2D);
        return true;
    }

    // Generic capabilities: use map
    int newVal = enabled ? 1 : 0;
    auto it = enabledCaps_.find(capability);
    if (it != enabledCaps_.end() && it->second == newVal)
    {
        redundantCalls_++;
        return false;
    }
    enabledCaps_[capability] = newVal;

    if (enabled)
        glEnable(capability);
    else
        glDisable(capability);

    stateChanges_++;
    return true;
#else
    return false;
#endif
}

int rRenderStateCache::IsEnabled(int capability) const
{
#ifndef DEDICATED
    // Check dedicated fields first
    if (capability == GL_BLEND)
        return initialized_ ? (blendEnabled_ ? 1 : 0) : -1;
    if (capability == GL_DEPTH_TEST)
        return initialized_ ? (depthTestEnabled_ ? 1 : 0) : -1;
    if (capability == GL_CULL_FACE)
        return initialized_ ? (cullFaceEnabled_ ? 1 : 0) : -1;
    if (capability == GL_SCISSOR_TEST)
        return initialized_ ? (scissorTestEnabled_ ? 1 : 0) : -1;

    // Generic map
    auto it = enabledCaps_.find(capability);
    if (it != enabledCaps_.end())
        return it->second;
#endif
    return -1;
}

//-----------------------------------------------------------------------------
// Line width
//-----------------------------------------------------------------------------

void rRenderStateCache::SetLineWidth(float width)
{
#ifndef DEDICATED
    if (lineWidth_ >= 0 && std::abs(lineWidth_ - width) < 0.001f)
    {
        redundantCalls_++;
        return;
    }
    glLineWidth(width);
    lineWidth_ = width;
    stateChanges_++;
#endif
}

//-----------------------------------------------------------------------------
// Clear color
//-----------------------------------------------------------------------------

bool rRenderStateCache::SetClearColor(float r, float g, float b, float a)
{
#ifndef DEDICATED
    if (clearColorValid_ &&
        std::abs(clearR_ - r) < 0.001f &&
        std::abs(clearG_ - g) < 0.001f &&
        std::abs(clearB_ - b) < 0.001f &&
        std::abs(clearA_ - a) < 0.001f)
    {
        redundantCalls_++;
        return false;
    }
    glClearColor(r, g, b, a);
    clearR_ = r;
    clearG_ = g;
    clearB_ = b;
    clearA_ = a;
    clearColorValid_ = true;
    stateChanges_++;
    return true;
#else
    return false;
#endif
}

//-----------------------------------------------------------------------------
// High-level state
//-----------------------------------------------------------------------------

void rRenderStateCache::Apply(const rRenderStateKey& state)
{
#ifndef DEDICATED
    // Set initialized flag BEFORE calling state functions so they can check it
    if (!initialized_)
    {
        initialized_ = true;
    }

    // Texture
    if (state.flags & rRenderStateKey::UseTexture)
    {
        BindTexture(0, static_cast<uint32_t>(state.textureId));
    }
    else
    {
        BindTexture(0, 0);
    }

    // Blend mode
    SetBlendMode(state.blendMode);

    // Depth state from flags
    SetDepthTest((state.flags & rRenderStateKey::DepthTest) != 0);
    SetDepthWrite((state.flags & rRenderStateKey::DepthWrite) != 0);
#endif
}
