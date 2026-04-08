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

#ifndef RGL3RENDER_H
#define RGL3RENDER_H

#include "defs.h"

#ifndef DEDICATED

#include "rRender.h"
#include "rMatrixStack.h"
#include "rShader.h"
#include "rBufferManager.h"
#include <stack>
#include <vector>
#include <atomic>
#include <mutex>

//! Maximum number of lights supported
static const int GL3_MAX_LIGHTS = 2;

//=============================================================================
// ITERATION 14: Uniform Buffer Object (UBO) structures
//=============================================================================

//! Per-frame uniform data (std140 layout)
//! Contains frequently-changing uniforms that are updated once per frame
//! CRITICAL: std140 layout requires specific alignment - do not reorder!
struct alignas(16) PerFrameUniforms
{
    // ITERATION 14: Must match shader PerFrameData uniform block exactly (std140 layout)
    float uMVP[16];                          //! mat4: offset 0 (64 bytes)
    float uModelView[16];                    //! mat4: offset 64 (64 bytes)
    float uTexMatrix[16];                    //! mat4: offset 128 (64 bytes)
    float uNormalMatrix[3][4];               //! mat3: offset 192 (48 bytes, stored as 3×vec4)
    float uTime;                             //! float: offset 240
    float _pad0;                             //! padding: offset 244 (vec2 needs 8-byte alignment)
    float uResolution[2];                    //! vec2: offset 248 (8 bytes)
    int   uRenderContext;                    //! int: offset 256
    int   _pad1;                             //! padding: offset 260 (align next vec2 to 264)
    float uArenaBoundsLow[2];               //! vec2: offset 264 - Arena lower bound (world XY)
    float uArenaBoundsHigh[2];              //! vec2: offset 272 - Arena upper bound (world XY)
    float _pad2[2];                          //! padding: offset 280 (align struct to 288 bytes)
    // Total: 288 bytes aligned
    // NOTE: Per-batch flags (uUseLighting, uUseTexture, etc.) are NOT in UBO
};

//! Lighting uniform data (std140 layout)
//! CRITICAL: This MUST match the shader layout EXACTLY (uber.frag LightingData)
//! Shader layout: uLightPosition[2], uLightDiffuse[2], uLightSpecular[2], uAmbient, uMaterialDiffuse, uMaterialSpecular, uMaterialShininess, uLight0Enabled, uLight1Enabled
struct alignas(16) LightingUniforms
{
    // LIGHTS FIRST (shader order)
    alignas(16) float uLightPosition[2][4];  //! offset 0: Light positions (2 vec4s = 32 bytes)
    alignas(16) float uLightDiffuse[2][4];   //! offset 32: Light diffuse colors (2 vec4s = 32 bytes)
    alignas(16) float uLightSpecular[2][4];  //! offset 64: Light specular colors (2 vec4s = 32 bytes)
    alignas(16) float uAmbient[4];           //! offset 96: Ambient light color (vec4 = 16 bytes)
    alignas(16) float uMaterialDiffuse[4];   //! offset 112: Material diffuse color (vec4 = 16 bytes)
    alignas(16) float uMaterialSpecular[4];  //! offset 128: Material specular color (vec4 = 16 bytes)
    alignas(4)  float uMaterialShininess;    //! offset 144: Material shininess (float = 4 bytes)
    alignas(4)  int   uLight0Enabled;        //! offset 148: Light 0 enabled (bool/int = 4 bytes)
    alignas(4)  int   uLight1Enabled;        //! offset 152: Light 1 enabled (bool/int = 4 bytes)
    alignas(4)  int   _pad;                  //! offset 156: Padding to 160 bytes total
};

//! Render context for shader effects
//! Shaders can use this to apply effects only in appropriate contexts
//! More specific contexts allow fine-grained control over effects
enum class rRenderContext
{
    Unknown = 0,       //!< Default/unknown context
    TitleScreen = 1,   //!< Title screen/logo
    Menu = 2,          //!< Menu screens, UI
    Game3D = 3,        //!< In-game 3D world (generic fallback)
    Game3D_Sky = 4,    //!< Sky/background
    Game3D_Floor = 5,  //!< Arena floor
    Game3D_RimWalls = 6,  //!< Arena rim walls
    Game3D_PlayerWalls = 7,  //!< Player cycle walls/trails
    Game3D_Cycles = 8,    //!< Player cycles
    Game3D_Zones = 9,     //!< Win zones, death zones, etc.
    Game3D_Effects = 10,  //!< Sparks, explosions, effects
    HUD = 11           //!< In-game HUD overlay
};

//! GL3 renderer using shaders and VBOs
class gl3Renderer : public rRenderer
{
public:
    gl3Renderer();
    virtual ~gl3Renderer();

    //! Initialize the renderer (load shaders, etc.)
    bool Init();

    //! Prepare for external VBO drawing (sets up shader, uniforms)
    //! Call this before rendering from custom VBOs
    virtual void PrepareForVBODraw() override;

    //! Invalidate shader state cache - call after external shader usage
    //! Forces uniform re-upload on next draw
    virtual void InvalidateShaderState() override;

    //! Set texture enabled state for VBO rendering
    virtual void SetTextureEnabled(bool enabled) override;

    //! Set lighting enabled state for VBO rendering
    virtual void SetLightingEnabled(bool enabled) override;

    //! Set render context for shader effects
    //! Shaders use this to conditionally apply effects (e.g., only in-game)
    void SetRenderContext(rRenderContext context);

    //! Get current render context
    rRenderContext GetRenderContext() const { return renderContext_; }

    //! Set arena bounds for shader effects (floor centering, etc.)
    //! @param lowX, lowY Lower-left corner of arena
    //! @param highX, highY Upper-right corner of arena
    void SetArenaBounds(float lowX, float lowY, float highX, float highY);

    //! Invalidate cached shader pointer and GPU state
    //! CRITICAL: Call this when shaders are cleared/reloaded or context is lost
    //! to prevent use of dangling pointers
    void InvalidateShaderCache();

    //! Get current texture matrix for batch rendering
    //! Returns pointer to 16-element column-major matrix array
    const float* GetTextureMatrix() const { return textureStack_.Get(); }

    // ITERATION 9: Context loss detection
    //! Mark context as lost (called from external event handlers)
    void OnContextLost();

    //! Recreate resources after context restore
    void OnContextRestored();

    // Vertex operations
    virtual void Vertex(REAL x, REAL y) override;
    virtual void Vertex(REAL x, REAL y, REAL z) override;
    virtual void Vertex3(REAL* x) override;
    virtual void Vertex(REAL x, REAL y, REAL z, REAL w) override;

    virtual void TexCoord(REAL u, REAL v) override;
    virtual void TexCoord(REAL u, REAL v, REAL w) override;
    virtual void TexCoord(REAL u, REAL v, REAL w, REAL t) override;

    virtual void Color(REAL r, REAL g, REAL b) override;
    virtual void Color(REAL r, REAL g, REAL b, REAL a) override;

    virtual void End(bool force = true) override;

    // Primitive begin operations
    virtual void BeginLines() override;
    virtual void BeginTriangles() override;
    virtual void BeginQuads() override;
    virtual void BeginLineStrip() override;
    virtual void BeginLineLoop() override;
    virtual void BeginTriangleStrip() override;
    virtual void BeginQuadStrip() override;
    virtual void BeginTriangleFan() override;
    virtual void BeginPolygon() override;

    // Matrix operations
    virtual void ProjMatrix() override;
    virtual void ModelMatrix() override;
    virtual void TexMatrix() override;

    virtual void PushMatrix() override;
    virtual void PopMatrix() override;
    virtual void MultMatrix(REAL mdata[4][4]) override;
    virtual void MultMatrixFlat(const REAL* mdata) override;
    virtual void LoadMatrixFlat(const REAL* mdata) override;

    virtual void IdentityMatrix() override;
    virtual void ScaleMatrix(REAL f) override;
    virtual void ScaleMatrix(REAL f1, REAL f2, REAL f3) override;
    virtual void TranslateMatrix(REAL x1, REAL x2, REAL x3) override;
    virtual void RotateMatrix(REAL angle, REAL x, REAL y, REAL z) override;

    // Projection setup
    virtual void Ortho(REAL left, REAL right, REAL bottom, REAL top, REAL zNear, REAL zFar) override;
    virtual void Frustum(REAL left, REAL right, REAL bottom, REAL top, REAL zNear, REAL zFar) override;
    virtual void Perspective(REAL fovy, REAL aspect, REAL zNear, REAL zFar) override;
    virtual void LookAt(REAL eyeX, REAL eyeY, REAL eyeZ,
                        REAL centerX, REAL centerY, REAL centerZ,
                        REAL upX, REAL upY, REAL upZ) override;

    // State management
    virtual void EnableState(int capability) override;
    virtual void DisableState(int capability) override;
    virtual void BlendFunc(int sfactor, int dfactor) override;
    virtual void DepthFunc(int func) override;
    virtual void DepthMask(bool write) override;
    virtual void CullFace(int face) override;
    virtual void FrontFace(int mode) override;
    virtual void LineWidth(REAL width) override;
    virtual void PointSize(REAL size) override;
    virtual void PolygonMode(int face, int mode) override;
    virtual void PolygonOffset(REAL factor, REAL units) override;
    virtual void ColorMask(bool r, bool g, bool b, bool a) override;

    // Viewport/Scissor
    virtual void Viewport(int x, int y, int width, int height) override;
    virtual void GetViewport(int viewport[4]) override;
    virtual void Scissor(int x, int y, int width, int height) override;

    // Clear operations
    virtual void Clear(bool color, bool depth, bool stencil = false) override;
    virtual void ClearColor(REAL r, REAL g, REAL b, REAL a) override;
    virtual void ClearDepth(REAL depth) override;

    // Lighting
    virtual void Light(int light, int pname, const REAL* params) override;
    virtual void Material(int face, int pname, const REAL* params) override;
    virtual void Normal(REAL x, REAL y, REAL z) override;

    // Attribute stack
    virtual void PushAttrib(int mask) override;
    virtual void PopAttrib() override;

    //! Check if attribute stack has room for another push
    bool CanPushAttrib() const;

    // Vertex arrays
    virtual void EnableClientState(int array) override;
    virtual void DisableClientState(int array) override;
    virtual void VertexPointer(int size, int type, int stride, const void* ptr) override;
    virtual void ColorPointer(int size, int type, int stride, const void* ptr) override;
    virtual void TexCoordPointer(int size, int type, int stride, const void* ptr) override;
    virtual void NormalPointer(int type, int stride, const void* ptr) override;
    virtual void DrawArrays(int mode, int first, int count) override;
    virtual void DrawElements(int mode, int count, int type, const void* indices) override;
    virtual void InterleavedArrays(int format, int stride, const void* pointer) override;

    // State queries
    virtual void GetModelviewMatrix(float* matrix) override;
    virtual void GetProjectionMatrix(float* matrix) override;
    virtual void GetMVPMatrix(float* matrix) override;
    virtual void GetColor(float* color) override;
    virtual bool IsEnabled(int capability) override;

    // Hints
    virtual void Hint(int target, int mode) override;

    // Alpha test
    virtual void AlphaFunc(int func, REAL ref) override;

    // Clip planes
    virtual void ClipPlane(int plane, const double* equation) override;
    virtual void SetClipPlane(int index, const double* equation) override;
    virtual void EnableClipPlane(int index) override;
    virtual void DisableClipPlane(int index) override;

    // Texture operations
    virtual void TexParameter(int target, int pname, int param) override;
    virtual void BindTexture(int target, unsigned int texture) override;
    virtual void ActiveTexture(int texture) override;

    // Texture lifecycle
    virtual unsigned int GetBoundTexture2D() override;
    virtual int GetMaxTextureSize() override;
    virtual unsigned int GenTexture() override;
    virtual void DeleteTexture(unsigned int texture) override;
    virtual void TexImage2D(int target, int level, int internalFormat,
                            int width, int height, int border,
                            int format, int type, const void* data) override;
    virtual void TexSubImage2D(int target, int level,
                               int xoffset, int yoffset,
                               int width, int height,
                               int format, int type, const void* data) override;
    virtual void GenerateMipmap(int target) override;
    virtual void PixelStorei(int pname, int param) override;
    virtual int GetTexLevelParameteriv(int target, int level, int pname) override;

    // System operations
    virtual void Finish() override;
    virtual void Flush() override;
    virtual void ReadPixels(int x, int y, int width, int height,
                            int format, int type, void* data) override;
    virtual const char* GetRendererString(int name) override;
    virtual void DrawBuffer(int mode) override;

    // Framebuffer objects
    virtual unsigned int GenFramebuffer() override;
    virtual void DeleteFramebuffer(unsigned int fb) override;
    virtual void BindFramebuffer(unsigned int fb) override;
    virtual void FramebufferTexture2D(unsigned int attachment, unsigned int texTarget,
                                      unsigned int texture, int level) override;
    virtual unsigned int GenRenderbuffer() override;
    virtual void DeleteRenderbuffer(unsigned int rb) override;
    virtual void BindRenderbuffer(unsigned int rb) override;
    virtual void RenderbufferStorage(int internalFormat, int width, int height) override;
    virtual void FramebufferRenderbuffer(unsigned int attachment, unsigned int rb) override;
    virtual bool CheckFramebufferStatus() override;

    // Fence sync
    virtual void* CreateFence() override;
    virtual void WaitFence(void* fence) override;
    virtual void DeleteFence(void* fence) override;

    // Flag management
    virtual void ReallySetFlag(flag f, bool c) override;

private:
    //! Flush batch and bind appropriate shader before drawing
    void PrepareForDraw();

    //! Update MVP matrix uniform
    void UpdateMVP();

    //! Set clip plane uniforms on shader (loops over 8 planes)
    void SetClipPlaneUniforms(rShader* shader);

    //! Set capability state (consolidates EnableState/DisableState logic)
    void SetCapabilityState(int capability, bool enabled);

    //! Begin a primitive with common setup
    void BeginPrimitive(unsigned int mode);

    //! Begin a primitive with common setup and geometry collector routing
    void BeginPrimitiveWithCollector(unsigned int mode);

    //! Set vertex array attribute state (consolidates Enable/DisableClientState)
    void SetClientStateArray(int array, bool enable);

    //! Get attribute location for legacy client state array
    int GetClientStateAttribLocation(int array);

    //! Issue 4: Mark matrix dirty flags based on current stack
    void MarkMatrixDirty();

    // Matrix stacks
    rMatrixStack projectionStack_;
    rMatrixStack modelviewStack_;
    rMatrixStack textureStack_;
    rMatrixStack* currentStack_;

    // Immediate mode batch
    rImmediateBatch batch_;

    // Current rendering state
    bool textureEnabled_;
    bool lightingEnabled_;
    bool colorMaterialEnabled_;
    bool alphaTestEnabled_;
    bool lineSmoothEnabled_;
    float alphaRef_;
    int alphaFunc_;

    // Light state (C++11 default member initializers)
    struct LightState
    {
        float position[4] = {0.0f, 0.0f, 1.0f, 0.0f};
        float diffuse[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        float specular[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        bool enabled = false;
    };
    LightState lights_[GL3_MAX_LIGHTS];

    // Material state (C++11 default member initializers)
    struct MaterialState
    {
        float diffuse[4] = {0.8f, 0.8f, 0.8f, 1.0f};
        float specular[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        float shininess = 32.0f;
    };
    MaterialState material_;

    // Clip plane state (up to 6 planes for hexagonal map widget)
    static const int GL3_MAX_CLIP_PLANES = 6;
    struct ClipPlaneState
    {
        float equation[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        bool enabled = false;
    };
    ClipPlaneState clipPlanes_[GL3_MAX_CLIP_PLANES];

    // Current color
    float currentColor_[4];

    // Shadow-cached bound texture (avoids glGetIntegerv per query)
    unsigned int boundTexture2D_ = 0;

    // Shadow-cached viewport (avoids glGetIntegerv per query)
    int cachedViewport_[4] = {0, 0, 0, 0};

    // Cached max texture size (reset on context loss)
    int cachedMaxTextureSize_ = 0;

    // Render context for shader effects
    rRenderContext renderContext_ = rRenderContext::Unknown;

    // Pre-computed uniform name strings (eliminates snprintf overhead in hotpath)
    static constexpr const char* LIGHT_UNIFORM_NAMES[] = {
        "uLights[0].position", "uLights[0].diffuse", "uLights[0].specular", "uLights[0].enabled",
        "uLights[1].position", "uLights[1].diffuse", "uLights[1].specular", "uLights[1].enabled"
    };

    static constexpr const char* CLIP_PLANE_NAMES[] = {
        "uClipPlane0", "uClipPlane0Enabled",
        "uClipPlane1", "uClipPlane1Enabled",
        "uClipPlane2", "uClipPlane2Enabled",
        "uClipPlane3", "uClipPlane3Enabled",
        "uClipPlane4", "uClipPlane4Enabled",
        "uClipPlane5", "uClipPlane5Enabled"
    };

    // ITERATION 5: Cache for frequently-updated uniforms
    float lastTime_ = -1.0f;
    int lastWidth_ = -1;
    int lastHeight_ = -1;
    rRenderContext lastContext_ = rRenderContext::Unknown;

    // Cache for per-batch uniform state (avoids redundant SetUniform calls in hotpath)
    int lastUseLighting_ = -1;
    int lastUseTexture_ = -1;
    int lastUseVertexColor_ = -1;

    // Arena bounds for shader effects (floor centering)
    float arenaBoundsLow_[2] = {0.0f, 0.0f};
    float arenaBoundsHigh_[2] = {0.0f, 0.0f};

    // Shader management (thread-safe)
    std::atomic<bool> shadersLoaded_;
    std::once_flag shadersLoadFlag_;  // Thread-safe one-time init

    // ITERATION 9: Context loss detection
    bool contextLost_ = false;

    //! Check if GL context was lost
    //! @return true if context is lost and needs recreation
    bool CheckContextLost();

    // Issue 4: Uniform dirty flags for caching - only upload when changed
    // Bitmask for dirty state tracking
    enum UniformDirtyFlags : unsigned int
    {
        DIRTY_MVP = 1 << 0,
        DIRTY_MODELVIEW = 1 << 1,
        DIRTY_PROJECTION = 1 << 2,
        DIRTY_ALPHA_TEST = 1 << 3,
        DIRTY_CLIP_PLANES = 1 << 4,
        DIRTY_LIGHTS = 1 << 5,
        DIRTY_MATERIAL = 1 << 6,
        DIRTY_TEX_MATRIX = 1 << 7,
        DIRTY_COLOR_MATERIAL = 1 << 8,
        DIRTY_ALL = 0xFFFFFFFF
    };
    unsigned int uniformDirtyFlags_ = DIRTY_ALL;

    //! Mark specific uniforms as dirty
    void MarkUniformsDirty(unsigned int flags) {
        uniformDirtyFlags_ |= flags;
        #ifndef DEDICATED
        ubosDirty_ = true;  // ITERATION 14: Mark UBOs dirty when any uniform changes
        #endif
    }

    //! Clear dirty flag after uploading
    void ClearUniformDirty(unsigned int flags) { uniformDirtyFlags_ &= ~flags; }

    //! Check if uniform group is dirty
    bool IsUniformDirty(unsigned int flag) const { return (uniformDirtyFlags_ & flag) != 0; }

    // Track last shader used to detect shader changes (which require full uniform upload)
    rShader* lastShader_ = nullptr;

    // ITERATION 14: Uniform Buffer Objects for optimized uniform uploads (thread-safe)
    std::atomic<unsigned int> perFrameUBO_{0};  //! UBO for per-frame uniforms
    std::atomic<unsigned int> lightingUBO_{0};  //! UBO for lighting uniforms
    std::once_flag uboInitFlag_;                //! Thread-safe one-time UBO init
    bool ubosDirty_ = true;                     //! Track if UBOs need upload
    bool useUBOs_ = false;                      //! Enable/disable UBO usage (fallback to individual uniforms)

    GLuint dummyTextureID_ = 0;                 //! 1x1 white texture bound to unit 0 when texturing is off (silences macOS sampler warnings)

    //! Update UBOs with current state
    void UpdateUBOs();

    // Software attribute stack (replaces deprecated glPushAttrib/glPopAttrib)
    struct AttribState
    {
        bool blendEnabled;
        bool depthTestEnabled;
        bool cullFaceEnabled;
        int blendSrc;
        int blendDst;
        int depthFunc;
        bool depthMask;
        int cullFace;
        int frontFace;
        float lineWidth;
        bool textureEnabled;
        bool lightingEnabled;
        bool colorMaterialEnabled;
        bool alphaTestEnabled;
        float alphaRef;
        int alphaFunc;

        // ITERATION 8: Additional GL state for complete save/restore
        int activeTexture = 0;          // GL_ACTIVE_TEXTURE
        unsigned int vao = 0;            // GL_VERTEX_ARRAY_BINDING
        unsigned int program = 0;        // GL_CURRENT_PROGRAM
        bool scissorTest = false;        // GL_SCISSOR_TEST
        int scissorBox[4] = {0, 0, 0, 0}; // GL_SCISSOR_BOX
        bool vertexAttribEnabled[8] = {false}; // Per-attribute enable state
    };
    std::stack<AttribState, std::vector<AttribState>> attribStack_;

    //! Save current state to AttribState
    AttribState SaveAttribState() const;

    //! Restore state from AttribState
    void RestoreAttribState(const AttribState& state);
};

//! Initialize GL3 renderer
void sr_gl3RendererInit();

//! Set the current render context for shader effects
//! Call this before rendering to indicate what type of content is being rendered
//! @warning THREADING: Must only be called from the main rendering thread.
//! @warning The global renderer pointer is not thread-safe.
//! @param context The render context (Menu, Game3D, HUD, etc.)
void sr_SetRenderContext(rRenderContext context);

//! Get the current render context
rRenderContext sr_GetRenderContext();

//! Set arena bounds for shader effects
//! @param lowX, lowY Lower-left corner of arena
//! @param highX, highY Upper-right corner of arena
void sr_SetArenaBounds(float lowX, float lowY, float highX, float highY);

//! RAII guard for GL attribute stack (exception-safe PushAttrib/PopAttrib)
//! Usage:
//!   void SomeRenderFunction() {
//!       GLAttribGuard guard(sr_glRenderer);  // Pushes state
//!       // ... rendering code ...
//!   }  // PopAttrib called automatically, even if exception thrown
class GLAttribGuard
{
public:
    //! Constructor - pushes attribute state
    //! @param renderer The gl3Renderer to guard
    //! @param mask Attribute mask (currently ignored, all state is saved)
    explicit GLAttribGuard(gl3Renderer* renderer, int mask = 0xFFFFFFFF)
        : renderer_(renderer), pushed_(false)
    {
        if (renderer_ && renderer_->CanPushAttrib())
        {
            renderer_->PushAttrib(mask);
            pushed_ = true;
        }
    }

    //! Destructor - pops attribute state
    ~GLAttribGuard()
    {
        if (pushed_ && renderer_)
        {
            renderer_->PopAttrib();
        }
    }

    //! Check if push was successful (stack not full)
    bool IsPushed() const { return pushed_; }

    //! Early release - pop now instead of at destruction
    void Release()
    {
        if (pushed_ && renderer_)
        {
            renderer_->PopAttrib();
            pushed_ = false;
        }
    }

    // Non-copyable, non-movable
    GLAttribGuard(const GLAttribGuard&) = delete;
    GLAttribGuard& operator=(const GLAttribGuard&) = delete;
    GLAttribGuard(GLAttribGuard&&) = delete;
    GLAttribGuard& operator=(GLAttribGuard&&) = delete;

private:
    gl3Renderer* renderer_;
    bool pushed_;
};

#endif // DEDICATED

#endif // RGL3RENDER_H
