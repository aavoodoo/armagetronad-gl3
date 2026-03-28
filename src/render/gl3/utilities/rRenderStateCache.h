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

#ifndef RRENDERSTATECHE_H
#define RRENDERSTATECHE_H

#include "rRenderBucket.h"
#include <cstdint>
#include <unordered_map>

//! @file rRenderStateCache.h
//! GL state caching to minimize redundant state changes.
//!
//! Tracks current GL state and only issues GL calls when state actually changes.
//! This reduces driver overhead significantly.

//=============================================================================
// Render state cache
//=============================================================================

//! Caches GL state to minimize redundant state changes.
//! All state changes should go through this class to benefit from caching.
class rRenderStateCache
{
public:
    //! Get the singleton instance
    static rRenderStateCache& Instance();

    //! Invalidate all cached state (call on context creation/loss)
    void Invalidate();

    //! Reset statistics
    void ResetStats();

    //-------------------------------------------------------------------------
    // Depth state
    //-------------------------------------------------------------------------

    //! Enable/disable depth testing
    void SetDepthTest(bool enabled);

    //! Enable/disable depth buffer writes
    void SetDepthWrite(bool enabled);

    //! Set depth comparison function
    void SetDepthFunc(uint32_t func);

    //-------------------------------------------------------------------------
    // Blend state
    //-------------------------------------------------------------------------

    //! Enable/disable blending
    void SetBlend(bool enabled);

    //! Set blend function
    void SetBlendFunc(uint32_t src, uint32_t dst);

    //! Set blend mode using rBlendMode enum
    void SetBlendMode(rBlendMode mode);

    //-------------------------------------------------------------------------
    // Texture state
    //-------------------------------------------------------------------------

    //! Bind a texture (0 to unbind)
    void BindTexture(uint32_t textureId);

    //! Bind texture to a specific unit
    void BindTexture(uint32_t unit, uint32_t textureId);

    //! Set active texture unit
    void SetActiveTexture(uint32_t unit);

    //! Get bound texture for a unit
    uint32_t GetBoundTexture(uint32_t unit = 0) const { return (unit < 8) ? boundTextures_[unit] : 0; }

    //-------------------------------------------------------------------------
    // Shader state
    //-------------------------------------------------------------------------

    //! Use a shader program (0 to unbind)
    void UseProgram(uint32_t program);

    //! Get current program
    uint32_t GetCurrentProgram() const { return currentProgram_; }

    //-------------------------------------------------------------------------
    // VAO state
    //-------------------------------------------------------------------------

    //! Bind a VAO (0 to unbind)
    void BindVAO(uint32_t vao);

    //! Get current VAO
    uint32_t GetCurrentVAO() const { return currentVAO_; }

    //-------------------------------------------------------------------------
    // Color state
    //-------------------------------------------------------------------------

    //! Set color mask
    void SetColorMask(bool r, bool g, bool b, bool a);

    //-------------------------------------------------------------------------
    // Culling state
    //-------------------------------------------------------------------------

    //! Enable/disable face culling
    void SetCullFace(bool enabled);

    //! Set cull face mode (GL_FRONT, GL_BACK, GL_FRONT_AND_BACK)
    void SetCullMode(uint32_t mode);

    //! Set front face winding (GL_CW, GL_CCW)
    void SetFrontFace(uint32_t mode);

    //-------------------------------------------------------------------------
    // Scissor state
    //-------------------------------------------------------------------------

    //! Enable/disable scissor test
    void SetScissorTest(bool enabled);

    //! Set scissor rectangle
    void SetScissor(int x, int y, int width, int height);

    //-------------------------------------------------------------------------
    // Viewport state
    //-------------------------------------------------------------------------

    //! Set viewport
    void SetViewport(int x, int y, int width, int height);

    //! Get cached viewport
    void GetViewport(int vp[4]) const { vp[0] = viewportX_; vp[1] = viewportY_; vp[2] = viewportW_; vp[3] = viewportH_; }

    //! Check if blend is enabled
    bool IsBlendEnabled() const { return blendEnabled_; }

    //! Check if depth test is enabled
    bool IsDepthTestEnabled() const { return depthTestEnabled_; }

    //! Check if depth write is enabled
    bool IsDepthWriteEnabled() const { return depthWriteEnabled_; }

    //! Get blend function parameters
    void GetBlendFunc(uint32_t& src, uint32_t& dst) const { src = blendSrc_; dst = blendDst_; }

    //! Get depth function
    uint32_t GetDepthFunc() const { return depthFunc_; }

    //! Check if cull face is enabled
    bool IsCullFaceEnabled() const { return cullFaceEnabled_; }

    //! Get cull mode
    uint32_t GetCullMode() const { return cullMode_; }

    //! Get front face
    uint32_t GetFrontFace() const { return frontFace_; }

    //! Get line width
    float GetLineWidth() const { return lineWidth_; }

    //! Check if scissor test is enabled
    bool IsScissorTestEnabled() const { return scissorTestEnabled_; }

    //! Get scissor box
    void GetScissor(int box[4]) const { box[0] = scissorX_; box[1] = scissorY_; box[2] = scissorW_; box[3] = scissorH_; }

    //-------------------------------------------------------------------------
    // Generic capability state (glEnable/glDisable)
    //-------------------------------------------------------------------------

    //! Set enabled state for a GL capability. Returns true if state changed.
    //! Known capabilities (GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST)
    //! are routed to their dedicated methods. Others use a generic map.
    bool SetEnabled(int capability, bool enabled);

    //! Check if capability is enabled. Returns -1 if unknown, 0 if disabled, 1 if enabled.
    int IsEnabled(int capability) const;

    //-------------------------------------------------------------------------
    // Line width
    //-------------------------------------------------------------------------

    //! Set line width (cached)
    void SetLineWidth(float width);

    //-------------------------------------------------------------------------
    // Clear color
    //-------------------------------------------------------------------------

    //! Set clear color (cached). Returns true if state changed.
    bool SetClearColor(float r, float g, float b, float a);

    //-------------------------------------------------------------------------
    // High-level state
    //-------------------------------------------------------------------------

    //! Apply a render state key (texture, blend, flags)
    void Apply(const rRenderStateKey& state);

    //-------------------------------------------------------------------------
    // Statistics
    //-------------------------------------------------------------------------

    //! Get number of actual GL state changes
    size_t GetStateChanges() const { return stateChanges_; }

    //! Get number of redundant (skipped) calls
    size_t GetRedundantCalls() const { return redundantCalls_; }

    //! Get cache hit ratio (0.0 - 1.0)
    float GetHitRatio() const
    {
        size_t total = stateChanges_ + redundantCalls_;
        return total > 0 ? static_cast<float>(redundantCalls_) / static_cast<float>(total) : 0.0f;
    }

private:
    rRenderStateCache();
    ~rRenderStateCache() = default;

    // Non-copyable
    rRenderStateCache(const rRenderStateCache&) = delete;
    rRenderStateCache& operator=(const rRenderStateCache&) = delete;

    // Cached state
    bool depthTestEnabled_;
    bool depthWriteEnabled_;
    uint32_t depthFunc_;

    bool blendEnabled_;
    uint32_t blendSrc_;
    uint32_t blendDst_;

    uint32_t boundTextures_[8]; // Support up to 8 texture units
    uint32_t activeTextureUnit_;

    uint32_t currentProgram_;
    uint32_t currentVAO_;

    bool colorMaskR_, colorMaskG_, colorMaskB_, colorMaskA_;

    bool cullFaceEnabled_;
    uint32_t cullMode_;
    uint32_t frontFace_;

    bool scissorTestEnabled_;
    int scissorX_, scissorY_, scissorW_, scissorH_;

    int viewportX_, viewportY_, viewportW_, viewportH_;

    // Generic capability state (for caps not tracked by dedicated fields)
    std::unordered_map<int, int> enabledCaps_;

    // Line width
    float lineWidth_;

    // Clear color
    bool clearColorValid_;
    float clearR_, clearG_, clearB_, clearA_;

    // Validity flags (state is unknown until first set)
    bool initialized_;

    // Statistics
    size_t stateChanges_;
    size_t redundantCalls_;
};

#endif // RRENDERSTATECHE_H
