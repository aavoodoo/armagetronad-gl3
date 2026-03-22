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
    // Matrices are naturally aligned to 16 bytes in std140
    float uMVP[16];                          //! mat4: offset 0
    float uModelView[16];                    //! mat4: offset 64
    float uTexMatrix[16];                    //! mat4: offset 128
    float uNormalMatrix[3][4];               //! mat3: offset 192 (stored as 3×vec4 in std140)

    // vec2 arrays need vec2 alignment (8 bytes)
    float uResolution[2];                    //! vec2: offset 240
    float uArenaBoundsLow[2];                //! vec2: offset 248
    float uArenaBoundsHigh[2];               //! vec2: offset 256

    // Scalars packed together (4-byte alignment each)
    float uTime;                             //! float: offset 264
    int   uRenderContext;                    //! int: offset 268
    int   uUseLighting;                      //! int: offset 272
    int   uUseTexture;                       //! int: offset 276
    int   uUseVertexColor;                   //! int: offset 280
    int   uAlphaTest;                        //! int: offset 284
    float uAlphaRef;                         //! float: offset 288
    int   uAlphaFunc;                        //! int: offset 292
    int   uColorMaterial;                    //! int: offset 296
};

//! Lighting uniform data (std140 layout)
//! Contains lighting state that changes less frequently
struct alignas(16) LightingUniforms
{
    alignas(16) float uAmbient[4];           //! Ambient light color (RGBA)

    //! Light data (array of 2 lights)
    struct alignas(16) LightData
    {
        alignas(16) float position[4];       //! Light position/direction (xyzw)
        alignas(16) float diffuse[4];        //! Diffuse color (RGBA)
        alignas(16) float specular[4];       //! Specular color (RGBA)
        alignas(4)  int   enabled;           //! Light enabled flag
        alignas(4)  int   _pad[3];           //! Padding to 16-byte alignment
    } uLights[2];

    //! Material properties
    struct alignas(16) MaterialData
    {
        alignas(16) float diffuse[4];        //! Material diffuse color (RGBA)
        alignas(16) float specular[4];       //! Material specular color (RGBA)
        alignas(4)  float shininess;         //! Material shininess exponent
        alignas(4)  int   _pad[3];           //! Padding to 16-byte alignment
    } uMaterial;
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

    virtual void TexVertex(REAL x, REAL y, REAL z, REAL u, REAL v) override;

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

    virtual void Line(REAL x1, REAL y1, REAL z1, REAL x2, REAL y2, REAL z2) override;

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
    virtual void ShadeModel(int mode) override;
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
    virtual void GetFloatv(int pname, float* params) override;
    virtual void GetModelviewMatrix(float* matrix) override;
    virtual void GetProjectionMatrix(float* matrix) override;
    virtual void GetMVPMatrix(float* matrix) override;
    virtual void GetColor(float* color) override;
    virtual void GetIntegerv(int pname, int* params) override;
    virtual bool IsEnabled(int capability) override;

    // Hints
    virtual void Hint(int target, int mode) override;

    // Alpha test
    virtual void AlphaFunc(int func, REAL ref) override;

    // Clip planes
    virtual void ClipPlane(int plane, const double* equation) override;

    // Texture operations
    virtual void TexParameter(int target, int pname, int param) override;
    virtual void BindTexture(int target, unsigned int texture) override;
    virtual void ActiveTexture(int texture) override;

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

    // Render context for shader effects
    rRenderContext renderContext_ = rRenderContext::Unknown;

    // ITERATION 5: Cache for frequently-updated uniforms
    float lastTime_ = -1.0f;
    int lastWidth_ = -1;
    int lastHeight_ = -1;
    rRenderContext lastContext_ = rRenderContext::Unknown;

    // Arena bounds for shader effects (floor centering)
    float arenaBoundsLow_[2] = {0.0f, 0.0f};
    float arenaBoundsHigh_[2] = {0.0f, 0.0f};

    // Shader management
    bool shadersLoaded_;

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

    // ITERATION 14: Uniform Buffer Objects for optimized uniform uploads
    unsigned int perFrameUBO_ = 0;      //! UBO for per-frame uniforms
    unsigned int lightingUBO_ = 0;      //! UBO for lighting uniforms
    bool ubosDirty_ = true;             //! Track if UBOs need upload
    bool useUBOs_ = false;              //! Enable/disable UBO usage (fallback to individual uniforms)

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
