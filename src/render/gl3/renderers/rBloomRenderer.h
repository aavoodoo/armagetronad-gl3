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

#ifndef RBLOOMRENDERER_H
#define RBLOOMRENDERER_H

#include "defs.h"

class rShader;

//! @file rBloomRenderer.h
//! Bloom/glow post-processing effect using Sascha Willems' approach.
//!
//! The bloom renderer captures glowing objects (zones) to a low-resolution
//! FBO, applies a separable Gaussian blur, and composites the result
//! additively onto the scene.
//!
//! Pipeline:
//! 1. BeginGlowCapture() - Redirect rendering to glow FBO
//! 2. [Render glowing objects - zones]
//! 3. EndGlowCapture() - Restore default framebuffer
//! 4. ApplyBloom() - Blur and composite (called from rEndFrame)
//!
//! Configuration variables:
//! - BLOOM_ENABLED: Enable/disable bloom effect
//! - BLOOM_SCALE: Glow FBO resolution scale (default 1.0)
//! - BLOOM_STRENGTH: Blur weight multiplier (default 1.0)
//! - BLOOM_INTENSITY: Final composite intensity (default 0.8)

//! Configuration: enable bloom effect
extern bool sr_bloomEnabled;

//! Configuration: glow FBO resolution scale (multiplied by base 256x256)
extern float sr_bloomScale;

//! Configuration: blur weight multiplier
extern float sr_bloomStrength;

//! Configuration: final composite intensity
extern float sr_bloomIntensity;

//! Cached uniform locations for blur shader
struct rBloomBlurUniforms
{
    int uTexture;
    int uBlurDirection;
    int uBlurScale;
    int uBlurStrength;
};

//! Cached uniform locations for composite shader
struct rBloomCompositeUniforms
{
    int uBloomTexture;
    int uBloomIntensity;
};

//! Bloom renderer singleton class
class rBloomRenderer
{
public:
    //! Get singleton instance
    static rBloomRenderer& Instance();

    //! Initialize bloom FBOs and shaders.
    //! Call once after OpenGL context is created.
    void Init();

    //! Release all resources.
    //! Call before OpenGL context is destroyed.
    void Release();

    //! Check if bloom is enabled and ready
    bool IsEnabled() const;

    //! Begin capturing glow source.
    //! Redirects rendering to the glow FBO.
    //! @return true if capture started, false if bloom disabled
    bool BeginGlowCapture();

    //! End glow capture.
    //! Restores the default framebuffer.
    void EndGlowCapture();

    //! Apply bloom effect.
    //! Performs blur passes and composites result onto backbuffer.
    //! Call this from rEndFrame() after main rendering.
    void ApplyBloom();

    //! Check if currently capturing to glow FBO
    bool IsCapturing() const { return capturing_; }

    //! Get glow source FBO texture ID (for debugging)
    unsigned int GetGlowTextureID() const;

    //! Get final bloom texture ID (for debugging)
    unsigned int GetBloomTextureID() const;

private:
    rBloomRenderer();
    ~rBloomRenderer();

    // Prevent copying
    rBloomRenderer(const rBloomRenderer&) = delete;
    rBloomRenderer& operator=(const rBloomRenderer&) = delete;

    //! Create FBO with color attachment
    bool CreateFBO(unsigned int& fbo, unsigned int& texture, int width, int height);

    //! Cache shader uniform locations
    void CacheShaderUniforms();

    //! Render fullscreen quad
    void RenderFullscreenQuad();

    //! Perform blur pass (horizontal or vertical)
    void BlurPass(unsigned int srcTexture, unsigned int dstFBO, bool horizontal);

    //! Composite bloom onto backbuffer
    void CompositePass(unsigned int bloomTexture);

    // FBO handles
    unsigned int glowSourceFBO_;      //!< Glow source FBO (scaled resolution)
    unsigned int glowSourceTexture_;  //!< Glow source color attachment
    unsigned int blurPingFBO_;        //!< Ping FBO for blur (256x256)
    unsigned int blurPingTexture_;    //!< Ping color attachment
    unsigned int blurPongFBO_;        //!< Pong FBO for blur (256x256)
    unsigned int blurPongTexture_;    //!< Pong color attachment

    // Fullscreen quad VAO/VBO
    unsigned int quadVAO_;
    unsigned int quadVBO_;

    // FBO dimensions
    int glowWidth_;
    int glowHeight_;
    static const int BLUR_SIZE = 256;

    // State
    bool initialized_;
    bool capturing_;
    bool hasGlowContent_;             //!< True if glow FBO has content this frame

    // Saved viewport for restoration
    int savedViewport_[4];

    // Cached shader pointers (avoid lookup every frame)
    rShader* cachedBlurShader_;
    rShader* cachedCompositeShader_;

    // Cached uniform locations
    rBloomBlurUniforms blurUniforms_;
    rBloomCompositeUniforms compositeUniforms_;

    // Track bloom scale to detect changes
    float lastBloomScale_;
};

//! Convenience functions for frame lifecycle integration

//! Begin frame for bloom renderer (resets state)
void rBloomRendererBeginFrame();

#endif // RBLOOMRENDERER_H
