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

#include "rBloomRenderer.h"

#ifndef DEDICATED

#include "rGL.h"
#include "rScreen.h"
#include "rShader.h"
#include "rBloomShader.h"
#include "tConfiguration.h"
#include "tConsole.h"
#include "tError.h"

//=============================================================================
// Configuration
//=============================================================================

bool sr_bloomEnabled = false;
static tSettingItem<bool> conf_bloomEnabled("BLOOM_ENABLED", sr_bloomEnabled);

float sr_bloomScale = 1.0f;
static tSettingItem<float> conf_bloomScale("BLOOM_SCALE", sr_bloomScale);

float sr_bloomStrength = 1.0f;
static tSettingItem<float> conf_bloomStrength("BLOOM_STRENGTH", sr_bloomStrength);

float sr_bloomIntensity = 0.8f;
static tSettingItem<float> conf_bloomIntensity("BLOOM_INTENSITY", sr_bloomIntensity);

//=============================================================================
// Fullscreen quad vertices
//=============================================================================

namespace
{
// Fullscreen quad: position (x, y) + texcoord (u, v)
// Two triangles covering the entire screen
const float quadVertices[] = {
    // Position     // TexCoord
    -1.0f, -1.0f,   0.0f, 0.0f,
     1.0f, -1.0f,   1.0f, 0.0f,
     1.0f,  1.0f,   1.0f, 1.0f,

    -1.0f, -1.0f,   0.0f, 0.0f,
     1.0f,  1.0f,   1.0f, 1.0f,
    -1.0f,  1.0f,   0.0f, 1.0f,
};
}

//=============================================================================
// rBloomRenderer implementation
//=============================================================================

rBloomRenderer& rBloomRenderer::Instance()
{
    static rBloomRenderer instance;
    return instance;
}

rBloomRenderer::rBloomRenderer()
    : glowSourceFBO_(0)
    , glowSourceTexture_(0)
    , blurPingFBO_(0)
    , blurPingTexture_(0)
    , blurPongFBO_(0)
    , blurPongTexture_(0)
    , quadVAO_(0)
    , quadVBO_(0)
    , glowWidth_(0)
    , glowHeight_(0)
    , initialized_(false)
    , capturing_(false)
    , hasGlowContent_(false)
    , cachedBlurShader_(nullptr)
    , cachedCompositeShader_(nullptr)
    , lastBloomScale_(-1.0f)
{
    savedViewport_[0] = 0;
    savedViewport_[1] = 0;
    savedViewport_[2] = 0;
    savedViewport_[3] = 0;

    // Initialize cached uniform locations to -1
    blurUniforms_.uTexture = -1;
    blurUniforms_.uBlurDirection = -1;
    blurUniforms_.uBlurScale = -1;
    blurUniforms_.uBlurStrength = -1;
    compositeUniforms_.uBloomTexture = -1;
    compositeUniforms_.uBloomIntensity = -1;
}

rBloomRenderer::~rBloomRenderer()
{
    Release();
}

bool rBloomRenderer::CreateFBO(unsigned int& fbo, unsigned int& texture, int width, int height)
{
    // Generate framebuffer
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    // Generate texture
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    // Use R11F_G11F_B10F - 32-bit HDR format, much faster than RGBA16F
    // Sufficient precision for bloom effect
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R11F_G11F_B10F, width, height, 0, GL_RGB, GL_FLOAT, nullptr);

    // Set texture parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // Attach texture to framebuffer
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);

    // Check framebuffer completeness
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        tERR_WARN("Bloom FBO incomplete, status: " << status);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

void rBloomRenderer::CacheShaderUniforms()
{
    // Cache blur shader uniforms
    if (cachedBlurShader_ && cachedBlurShader_->IsValid())
    {
        GLuint prog = cachedBlurShader_->GetProgram();
        blurUniforms_.uTexture = glGetUniformLocation(prog, "uTexture");
        blurUniforms_.uBlurDirection = glGetUniformLocation(prog, "uBlurDirection");
        blurUniforms_.uBlurScale = glGetUniformLocation(prog, "uBlurScale");
        blurUniforms_.uBlurStrength = glGetUniformLocation(prog, "uBlurStrength");
    }

    // Cache composite shader uniforms
    if (cachedCompositeShader_ && cachedCompositeShader_->IsValid())
    {
        GLuint prog = cachedCompositeShader_->GetProgram();
        compositeUniforms_.uBloomTexture = glGetUniformLocation(prog, "uBloomTexture");
        compositeUniforms_.uBloomIntensity = glGetUniformLocation(prog, "uBloomIntensity");
    }
}

void rBloomRenderer::Init()
{
    if (initialized_)
    {
        // Check if scale changed - need to recreate FBOs
        if (lastBloomScale_ == sr_bloomScale)
        {
            return;
        }
        // Scale changed, release and recreate
        Release();
    }

    sr_CheckGLError();

    lastBloomScale_ = sr_bloomScale;

    // Calculate glow source resolution (scaled from base BLUR_SIZE)
    glowWidth_ = static_cast<int>(BLUR_SIZE * sr_bloomScale);
    glowHeight_ = static_cast<int>(BLUR_SIZE * sr_bloomScale);

    // Clamp to reasonable bounds
    if (glowWidth_ < 64) glowWidth_ = 64;
    if (glowHeight_ < 64) glowHeight_ = 64;
    if (glowWidth_ > 1024) glowWidth_ = 1024;
    if (glowHeight_ > 1024) glowHeight_ = 1024;

    // Create FBOs
    if (!CreateFBO(glowSourceFBO_, glowSourceTexture_, glowWidth_, glowHeight_))
    {
        tERR_WARN("Failed to create glow source FBO");
        return;
    }

    if (!CreateFBO(blurPingFBO_, blurPingTexture_, BLUR_SIZE, BLUR_SIZE))
    {
        tERR_WARN("Failed to create blur ping FBO");
        Release();
        return;
    }

    if (!CreateFBO(blurPongFBO_, blurPongTexture_, BLUR_SIZE, BLUR_SIZE))
    {
        tERR_WARN("Failed to create blur pong FBO");
        Release();
        return;
    }

    // Create fullscreen quad VAO/VBO
    glGenVertexArrays(1, &quadVAO_);
    glGenBuffers(1, &quadVBO_);

    glBindVertexArray(quadVAO_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

    // Position attribute (location 0)
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // TexCoord attribute (location 1)
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    // Cache shader pointers and uniform locations
    cachedBlurShader_ = rShaderManager::Instance().Get(rShaderManager::SHADER_BLOOM_BLUR);
    cachedCompositeShader_ = rShaderManager::Instance().Get(rShaderManager::SHADER_BLOOM_COMPOSITE);
    CacheShaderUniforms();

    sr_CheckGLError();

    initialized_ = true;
    con << "Bloom renderer initialized (" << glowWidth_ << "x" << glowHeight_ << ")\n";
}

void rBloomRenderer::Release()
{
    if (glowSourceFBO_)
    {
        glDeleteFramebuffers(1, &glowSourceFBO_);
        glowSourceFBO_ = 0;
    }
    if (glowSourceTexture_)
    {
        glDeleteTextures(1, &glowSourceTexture_);
        glowSourceTexture_ = 0;
    }
    if (blurPingFBO_)
    {
        glDeleteFramebuffers(1, &blurPingFBO_);
        blurPingFBO_ = 0;
    }
    if (blurPingTexture_)
    {
        glDeleteTextures(1, &blurPingTexture_);
        blurPingTexture_ = 0;
    }
    if (blurPongFBO_)
    {
        glDeleteFramebuffers(1, &blurPongFBO_);
        blurPongFBO_ = 0;
    }
    if (blurPongTexture_)
    {
        glDeleteTextures(1, &blurPongTexture_);
        blurPongTexture_ = 0;
    }
    if (quadVAO_)
    {
        glDeleteVertexArrays(1, &quadVAO_);
        quadVAO_ = 0;
    }
    if (quadVBO_)
    {
        glDeleteBuffers(1, &quadVBO_);
        quadVBO_ = 0;
    }

    cachedBlurShader_ = nullptr;
    cachedCompositeShader_ = nullptr;
    initialized_ = false;
    capturing_ = false;
    hasGlowContent_ = false;
    lastBloomScale_ = -1.0f;
}

bool rBloomRenderer::IsEnabled() const
{
    return sr_bloomEnabled && initialized_;
}

bool rBloomRenderer::BeginGlowCapture()
{
    if (!sr_bloomEnabled)
    {
        return false;
    }

    // Initialize on first use (or reinit if scale changed)
    if (!initialized_ || lastBloomScale_ != sr_bloomScale)
    {
        Init();
        if (!initialized_)
        {
            return false;
        }
    }

    // Save current viewport once at capture start
    glGetIntegerv(GL_VIEWPORT, savedViewport_);

    // Bind glow source FBO
    glBindFramebuffer(GL_FRAMEBUFFER, glowSourceFBO_);
    glViewport(0, 0, glowWidth_, glowHeight_);

    // Clear the glow buffer
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    capturing_ = true;
    hasGlowContent_ = true;  // Mark that we have content to blur
    return true;
}

void rBloomRenderer::EndGlowCapture()
{
    if (!capturing_)
    {
        return;
    }

    // Restore default framebuffer
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // Restore viewport
    glViewport(savedViewport_[0], savedViewport_[1], savedViewport_[2], savedViewport_[3]);

    capturing_ = false;
}

void rBloomRenderer::RenderFullscreenQuad()
{
    glBindVertexArray(quadVAO_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void rBloomRenderer::BlurPass(unsigned int srcTexture, unsigned int dstFBO, bool horizontal)
{
    if (!cachedBlurShader_ || !cachedBlurShader_->IsValid())
    {
        return;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, dstFBO);
    glViewport(0, 0, BLUR_SIZE, BLUR_SIZE);

    cachedBlurShader_->Use();

    // Use cached uniform locations for faster updates
    if (blurUniforms_.uTexture >= 0)
        glUniform1i(blurUniforms_.uTexture, 0);
    if (blurUniforms_.uBlurDirection >= 0)
        glUniform1i(blurUniforms_.uBlurDirection, horizontal ? 1 : 0);
    if (blurUniforms_.uBlurScale >= 0)
        glUniform1f(blurUniforms_.uBlurScale, sr_bloomScale);
    if (blurUniforms_.uBlurStrength >= 0)
        glUniform1f(blurUniforms_.uBlurStrength, sr_bloomStrength);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, srcTexture);

    RenderFullscreenQuad();
}

void rBloomRenderer::CompositePass(unsigned int bloomTexture)
{
    if (!cachedCompositeShader_ || !cachedCompositeShader_->IsValid())
    {
        return;
    }

    // Bind default framebuffer
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // Restore original viewport
    glViewport(savedViewport_[0], savedViewport_[1], savedViewport_[2], savedViewport_[3]);

    // Save current GL state
    GLboolean blendEnabled;
    GLint blendSrc, blendDst;
    GLboolean depthEnabled;
    glGetBooleanv(GL_BLEND, &blendEnabled);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &blendSrc);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &blendDst);
    glGetBooleanv(GL_DEPTH_TEST, &depthEnabled);

    // Enable additive blending
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);

    // Disable depth testing for fullscreen quad
    glDisable(GL_DEPTH_TEST);

    cachedCompositeShader_->Use();

    // Use cached uniform locations
    if (compositeUniforms_.uBloomTexture >= 0)
        glUniform1i(compositeUniforms_.uBloomTexture, 0);
    if (compositeUniforms_.uBloomIntensity >= 0)
        glUniform1f(compositeUniforms_.uBloomIntensity, sr_bloomIntensity);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, bloomTexture);

    RenderFullscreenQuad();

    // Restore GL state
    if (!blendEnabled) glDisable(GL_BLEND);
    glBlendFunc(blendSrc, blendDst);
    if (depthEnabled) glEnable(GL_DEPTH_TEST);

    // Unbind shader
    rShader::UseNone();
}

void rBloomRenderer::ApplyBloom()
{
    if (!sr_bloomEnabled || !initialized_)
    {
        return;
    }

    // Early out if nothing was rendered to glow buffer this frame
    if (!hasGlowContent_)
    {
        return;
    }

    // Reset for next frame
    hasGlowContent_ = false;

    // Viewport already saved in BeginGlowCapture, use that

    // Pass 1: Horizontal blur (glowSource -> blurPing)
    BlurPass(glowSourceTexture_, blurPingFBO_, true);

    // Pass 2: Vertical blur (blurPing -> blurPong)
    BlurPass(blurPingTexture_, blurPongFBO_, false);

    // Pass 3: Composite (blurPong -> backbuffer, additive)
    CompositePass(blurPongTexture_);
}

unsigned int rBloomRenderer::GetGlowTextureID() const
{
    return glowSourceTexture_;
}

unsigned int rBloomRenderer::GetBloomTextureID() const
{
    return blurPongTexture_;
}

//=============================================================================
// Frame lifecycle integration
//=============================================================================

void rBloomRendererBeginFrame()
{
    // Reset capturing state at frame start
    rBloomRenderer& bloom = rBloomRenderer::Instance();
    if (bloom.IsCapturing())
    {
        bloom.EndGlowCapture();
    }
}

#else // DEDICATED

// Stub implementations for dedicated server

bool sr_bloomEnabled = false;
float sr_bloomScale = 1.0f;
float sr_bloomStrength = 1.0f;
float sr_bloomIntensity = 0.8f;

rBloomRenderer& rBloomRenderer::Instance()
{
    static rBloomRenderer instance;
    return instance;
}

rBloomRenderer::rBloomRenderer()
    : glowSourceFBO_(0), glowSourceTexture_(0)
    , blurPingFBO_(0), blurPingTexture_(0)
    , blurPongFBO_(0), blurPongTexture_(0)
    , quadVAO_(0), quadVBO_(0)
    , glowWidth_(0), glowHeight_(0)
    , initialized_(false), capturing_(false)
    , hasGlowContent_(false)
    , cachedBlurShader_(nullptr), cachedCompositeShader_(nullptr)
    , lastBloomScale_(-1.0f)
{
}

rBloomRenderer::~rBloomRenderer() {}
void rBloomRenderer::Init() {}
void rBloomRenderer::Release() {}
bool rBloomRenderer::IsEnabled() const { return false; }
bool rBloomRenderer::BeginGlowCapture() { return false; }
void rBloomRenderer::EndGlowCapture() {}
void rBloomRenderer::ApplyBloom() {}
bool rBloomRenderer::CreateFBO(unsigned int&, unsigned int&, int, int) { return false; }
void rBloomRenderer::RenderFullscreenQuad() {}
void rBloomRenderer::BlurPass(unsigned int, unsigned int, bool) {}
void rBloomRenderer::CompositePass(unsigned int) {}
void rBloomRenderer::CacheShaderUniforms() {}
unsigned int rBloomRenderer::GetGlowTextureID() const { return 0; }
unsigned int rBloomRenderer::GetBloomTextureID() const { return 0; }

void rBloomRendererBeginFrame() {}

#endif // DEDICATED
