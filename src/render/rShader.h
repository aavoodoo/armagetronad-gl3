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

#ifndef RSHADER_H
#define RSHADER_H

#include "defs.h"
#include <map>
#include <string>

#ifndef DEDICATED
#include "rGL.h"
#endif

//! GLSL shader program wrapper
class rShader
{
public:
    rShader();
    ~rShader();

    //! Compile and link shader from vertex and fragment source
    //! @return true on success
    bool Load(const char* vertexSrc, const char* fragmentSrc);

    //! Load shader from files
    //! Searches in user data dir first, then system data dir
    //! @param vertexFile shader filename (e.g., "shaders/colored.vert")
    //! @param fragmentFile shader filename (e.g., "shaders/colored.frag")
    //! @return true on success
    bool LoadFromFile(const char* vertexFile, const char* fragmentFile);

    //! Read shader source from file using tDirectories::Data()
    //! @return shader source, or empty string if file not found
    static std::string ReadShaderFile(const char* filename);

    //! Bind this shader for rendering
    void Use();

    //! Unbind shader (use fixed function or no shader)
    static void UseNone();

    //! Check if shader is valid and ready to use
    bool IsValid() const;

    //! Release all GL resources (call on context loss or before reload)
    void Release();

    //! Get OpenGL program ID
    unsigned int GetProgram() const { return program_; }

    // Uniform setters
    void SetUniform(const char* name, int value);
    void SetUniform(const char* name, float value);
    void SetUniform(const char* name, float x, float y);
    void SetUniform(const char* name, float x, float y, float z);
    void SetUniform(const char* name, float x, float y, float z, float w);
    void SetUniformMatrix4(const char* name, const float* matrix, bool transpose = false);
    void SetUniformMatrix3(const char* name, const float* matrix, bool transpose = false);

    // Attribute locations
    int GetAttribLocation(const char* name);

private:
    //! Compile a shader stage
    unsigned int CompileShader(unsigned int type, const char* source);

    //! Get cached uniform location
    int GetUniformLocation(const char* name);

    unsigned int program_;
    unsigned int vertexShader_;
    unsigned int fragmentShader_;
    std::map<std::string, int> uniformCache_;
};

//! Shader manager - loads and caches shaders
class rShaderManager
{
public:
    //! Get singleton instance
    static rShaderManager& Instance();

    //! Load all built-in shaders
    //! @warning THREADING: Must only be called from the rendering thread
    //! @warning Shader compilation is NOT thread-safe. Concurrent calls will
    //! @warning cause resource conflicts, memory corruption, and crashes.
    //! @note Typically called lazily on first draw or after context loss
    void LoadAll();

    //! Reload all shaders from files (hot-reload support)
    //! @warning THREADING: Must only be called from the rendering thread
    //! @warning Waits for GPU idle (glFinish) before recompiling shaders
    void Reload();

    //! Clear all shaders (call on context loss)
    //! @warning THREADING: Must only be called from the rendering thread
    //! @note This invalidates all shader pointers and resets the renderer cache
    void Clear();

    //! Get shader by name
    //! @return shader pointer or nullptr if not found
    rShader* Get(const char* name);

    //! Available shader types
    //! The uber-shader handles all rendering modes via uniform flags:
    //! - uUseLighting: enables Blinn-Phong lighting
    //! - uUseTexture: enables texture sampling
    //! - uUseVertexColor: uses vertex color
    //! - uColorMaterial: vertex color replaces material (GL_COLOR_MATERIAL)
    enum ShaderType
    {
        SHADER_UBER,              // Main uber shader (replaces colored, textured, lit)
        SHADER_UBER_INSTANCED,    // Instanced uber shader (for batched cycles)
        SHADER_MSDF,              // MSDF font shader (RGB distance field)
        SHADER_MTSDF,             // MTSDF font shader with outline support (RGBA)
        SHADER_SDF,               // Single-channel SDF font shader
        SHADER_BLOOM_BLUR,        // Bloom blur shader (Gaussian blur pass)
        SHADER_BLOOM_COMPOSITE,   // Bloom composite shader (additive blend)
        SHADER_COUNT
    };

    //! Get shader by type
    rShader* Get(ShaderType type);

private:
    rShaderManager();
    ~rShaderManager();

    rShader shaders_[SHADER_COUNT];
    bool loaded_;
};

#endif // RSHADER_H
