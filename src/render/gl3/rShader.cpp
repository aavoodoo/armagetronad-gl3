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

#include "rShader.h"
#include "rUberShader.h"
#include "rMSDFShader.h"
#include "rBloomShader.h"
#include "rGL3Render.h"  // For InvalidateShaderCache() call
#include "tConfiguration.h"
#include "tConsole.h"
#include "tDirectories.h"
#include "tError.h"

// Forward declaration for moviepack check (defined in tron/gStuff.cpp)
bool sg_MoviePack();

#ifndef DEDICATED

#include <fstream>
#include <iostream>
#include <sstream>
#include <set>
#include <regex>
#include <atomic>

//=============================================================================
// Shader include preprocessor
//=============================================================================

// Issue 15: Maximum include depth to prevent stack overflow from deep/infinite chains
static const int MAX_INCLUDE_DEPTH = 16;

// Read raw file content without preprocessing
// Returns: file content on success, empty string if file not found
// Issue 14: Check file existence explicitly to distinguish empty vs not-found
// Moviepack support: When moviepack is active, checks moviepack/ prefix first
static bool ReadRawShaderFile(const char* filename, std::string& outContent)
{
    std::ifstream file;

    // When moviepack is active, try moviepack/ prefix first for shader overrides
    // Moviepack shaders are stored directly in moviepack/, not in moviepack/shaders/
    // e.g., "shaders/uber.vert" -> "moviepack/uber.vert"
    if (sg_MoviePack())
    {
        std::string filenameStr(filename);
        std::string moviepackPath = "moviepack/";

        // Strip the "shaders/" prefix if present - moviepack shaders go in moviepack root
        const std::string shadersPrefix = "shaders/";
        if (filenameStr.compare(0, shadersPrefix.length(), shadersPrefix) == 0)
        {
            moviepackPath += filenameStr.substr(shadersPrefix.length());
        }
        else
        {
            moviepackPath += filename;
        }

        if (tDirectories::Data().Open(file, moviepackPath.c_str()))
        {
            std::stringstream buffer;
            buffer << file.rdbuf();
            outContent = buffer.str();
            return true;
        }
    }

    // Standard path lookup
    if (tDirectories::Data().Open(file, filename))
    {
        std::stringstream buffer;
        buffer << file.rdbuf();
        outContent = buffer.str();
        return true; // File found (may be empty)
    }
    outContent.clear();
    return false; // File not found
}

// Preprocess shader source, handling #include directives
// Supports: #include "filename" (relative to shaders/ directory)
// Issue 3: Returns empty string on error to propagate failure
// Issue 15: Tracks include depth to prevent stack overflow
static std::string PreprocessShaderSource(const std::string& source, const std::string& basePath,
                                           std::set<std::string>& includedFiles, int depth,
                                           bool& outSuccess)
{
    outSuccess = true;

    // Issue 15: Check include depth limit
    if (depth > MAX_INCLUDE_DEPTH)
    {
        tERR_WARN("Shader include depth exceeded maximum of " << MAX_INCLUDE_DEPTH
                  << ". Check for deep include chains.");
        outSuccess = false;
        return std::string();
    }

    std::string result;
    result.reserve(source.size() * 2); // Reserve space for expansion

    std::istringstream stream(source);
    std::string line;
    static const std::regex includeRegex("^\\s*#include\\s+\"([^\"]+)\"\\s*$");

    while (std::getline(stream, line))
    {
        std::smatch match;
        if (std::regex_match(line, match, includeRegex))
        {
            // Found an #include directive
            std::string includeFilename = match[1].str();
            std::string fullPath = basePath + includeFilename;

            // Check for circular includes
            if (includedFiles.find(fullPath) != includedFiles.end())
            {
                result += "// Skipped circular include: " + includeFilename + "\n";
                continue;
            }

            includedFiles.insert(fullPath);

            // Read the included file
            // Issue 14: Distinguish between empty file and not-found
            std::string includedContent;
            bool fileFound = ReadRawShaderFile(fullPath.c_str(), includedContent);

            if (!fileFound)
            {
                // Issue 3: Missing include is a fatal error - propagate failure
                // Issue 16: Use tERR_WARN for consistent error reporting
                tERR_WARN("Shader include not found: " << fullPath);
                outSuccess = false;
                return std::string();
            }

            // Recursively preprocess the included file
            result += "// BEGIN include: " + includeFilename + "\n";
            bool includeSuccess = true;
            result += PreprocessShaderSource(includedContent, basePath, includedFiles,
                                             depth + 1, includeSuccess);
            if (!includeSuccess)
            {
                outSuccess = false;
                return std::string();
            }
            result += "// END include: " + includeFilename + "\n";
        }
        else
        {
            result += line + "\n";
        }
    }

    return result;
}

//=============================================================================
// rShader implementation
//=============================================================================

rShader::rShader()
    : program_(0)
    , vertexShader_(0)
    , fragmentShader_(0)
{
}

rShader::~rShader()
{
    Release();
}

void rShader::Release()
{
    if (program_)
    {
        glDeleteProgram(program_);
        program_ = 0;
    }
    if (vertexShader_)
    {
        glDeleteShader(vertexShader_);
        vertexShader_ = 0;
    }
    if (fragmentShader_)
    {
        glDeleteShader(fragmentShader_);
        fragmentShader_ = 0;
    }
    uniformCache_.clear();
}

bool rShader::Load(const char* vertexSrc, const char* fragmentSrc)
{
    // Release any existing resources before loading new shader
    Release();

    // Compile shaders
    vertexShader_ = CompileShader(GL_VERTEX_SHADER, vertexSrc);
    if (!vertexShader_)
    {
        return false;
    }

    fragmentShader_ = CompileShader(GL_FRAGMENT_SHADER, fragmentSrc);
    if (!fragmentShader_)
    {
        glDeleteShader(vertexShader_);
        vertexShader_ = 0;
        return false;
    }

    // Link program
    program_ = glCreateProgram();
    glAttachShader(program_, vertexShader_);
    glAttachShader(program_, fragmentShader_);
    glLinkProgram(program_);

    // Check link status
    GLint linkStatus;
    glGetProgramiv(program_, GL_LINK_STATUS, &linkStatus);

    // Check link info log for errors
    GLint logLength;
    glGetProgramiv(program_, GL_INFO_LOG_LENGTH, &logLength);
    if (logLength > 1)
    {
        std::string log(logLength, '\0');
        glGetProgramInfoLog(program_, logLength, nullptr, &log[0]);
        if (!linkStatus)
        {
            tERR_WARN("Shader link ERROR: " << log);
        }
    }

    if (!linkStatus)
    {
        glDeleteProgram(program_);
        glDeleteShader(vertexShader_);
        glDeleteShader(fragmentShader_);
        program_ = 0;
        vertexShader_ = 0;
        fragmentShader_ = 0;
        return false;
    }

    // ITERATION 14: Bind UBO uniform blocks to binding points
    // After linking, we need to associate uniform block indices with binding points
    GLuint perFrameIndex = glGetUniformBlockIndex(program_, "PerFrameData");
    if (perFrameIndex != GL_INVALID_INDEX)
    {
        glUniformBlockBinding(program_, perFrameIndex, 0);  // Bind to point 0
    }

    GLuint lightingIndex = glGetUniformBlockIndex(program_, "LightingData");
    if (lightingIndex != GL_INVALID_INDEX)
    {
        glUniformBlockBinding(program_, lightingIndex, 1);  // Bind to point 1
    }

    return true;
}

std::string rShader::ReadShaderFile(const char* filename)
{
    std::string source;
    bool fileFound = ReadRawShaderFile(filename, source);
    if (!fileFound)
    {
        return std::string();
    }

    // Preprocess the shader to handle #include directives
    // Base path for includes is "shaders/" (relative to data directory)
    std::set<std::string> includedFiles;
    std::string filenameStr(filename);
    includedFiles.insert(filenameStr); // Mark main file as included

    bool success = true;
    std::string result = PreprocessShaderSource(source, "shaders/", includedFiles, 0, success);

    // Issue 3: Return empty string on include failure to propagate error
    if (!success)
    {
        return std::string();
    }

    return result;
}

bool rShader::LoadFromFile(const char* vertexFile, const char* fragmentFile)
{
    // Load vertex shader from file
    std::string vertexSrc = ReadShaderFile(vertexFile);
    if (vertexSrc.empty())
    {
        // Issue 16: Use tERR_WARN for consistent error reporting
        tERR_WARN("Failed to load vertex shader: " << vertexFile);
        return false;
    }

    // Load fragment shader from file
    std::string fragmentSrc = ReadShaderFile(fragmentFile);
    if (fragmentSrc.empty())
    {
        tERR_WARN("Failed to load fragment shader: " << fragmentFile);
        return false;
    }

    return Load(vertexSrc.c_str(), fragmentSrc.c_str());
}

unsigned int rShader::CompileShader(unsigned int type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    // Check compile status
    GLint compileStatus;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compileStatus);

    // Check compile info log for errors
    GLint logLength;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
    if (logLength > 1)  // > 1 because empty log might have null terminator
    {
        std::string log(logLength, '\0');
        glGetShaderInfoLog(shader, logLength, nullptr, &log[0]);
        const char* typeName = (type == GL_VERTEX_SHADER) ? "vertex" : "fragment";
        if (!compileStatus)
        {
            tERR_WARN("Shader compile ERROR (" << typeName << "): " << log);
        }
    }

    if (!compileStatus)
    {
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

// Issue 2: Thread-safe shader program tracking
// Using atomic to prevent race conditions if geometry collection uses render threads
static std::atomic<GLuint> s_currentProgram{0};

void rShader::Use()
{
    // ITERATION 7: Clear uniform cache when switching to this shader
    // This ensures uniform locations are re-queried if the shader was recompiled
    GLuint current = s_currentProgram.load(std::memory_order_relaxed);
    if (program_ && program_ != current)
    {
        // Different program being bound - clear this shader's cache to be safe
        // Handles edge case where shader was reloaded and locations changed
        uniformCache_.clear();

        glUseProgram(program_);
        s_currentProgram.store(program_, std::memory_order_relaxed);
    }
}

void rShader::UseNone()
{
    if (s_currentProgram.load(std::memory_order_relaxed) != 0)
    {
        glUseProgram(0);
        s_currentProgram.store(0, std::memory_order_relaxed);
    }
}

bool rShader::IsValid() const
{
    return program_ != 0;
}

int rShader::GetUniformLocation(const char* name)
{
    auto it = uniformCache_.find(name);
    if (it != uniformCache_.end())
    {
        return it->second;
    }

    int location = glGetUniformLocation(program_, name);
    uniformCache_[name] = location;
    return location;
}

void rShader::SetUniform(const char* name, int value)
{
    int loc = GetUniformLocation(name);
    if (loc >= 0)
    {
        glUniform1i(loc, value);
    }
}

void rShader::SetUniform(const char* name, float value)
{
    int loc = GetUniformLocation(name);
    if (loc >= 0)
    {
        glUniform1f(loc, value);
    }
}

void rShader::SetUniform(const char* name, float x, float y)
{
    int loc = GetUniformLocation(name);
    if (loc >= 0)
    {
        glUniform2f(loc, x, y);
    }
}

void rShader::SetUniform(const char* name, float x, float y, float z)
{
    int loc = GetUniformLocation(name);
    if (loc >= 0)
    {
        glUniform3f(loc, x, y, z);
    }
}

void rShader::SetUniform(const char* name, float x, float y, float z, float w)
{
    int loc = GetUniformLocation(name);
    if (loc >= 0)
    {
        glUniform4f(loc, x, y, z, w);
    }
}

void rShader::SetUniformMatrix4(const char* name, const float* matrix, bool transpose)
{
    int loc = GetUniformLocation(name);
    if (loc >= 0)
    {
        glUniformMatrix4fv(loc, 1, transpose ? GL_TRUE : GL_FALSE, matrix);
    }
}

void rShader::SetUniformMatrix3(const char* name, const float* matrix, bool transpose)
{
    int loc = GetUniformLocation(name);
    if (loc >= 0)
    {
        glUniformMatrix3fv(loc, 1, transpose ? GL_TRUE : GL_FALSE, matrix);
    }
}

int rShader::GetAttribLocation(const char* name)
{
    return glGetAttribLocation(program_, name);
}

//=============================================================================
// rShaderManager implementation
//=============================================================================

rShaderManager& rShaderManager::Instance()
{
    static rShaderManager instance;
    return instance;
}

rShaderManager::rShaderManager()
    : loaded_(false)
{
}

rShaderManager::~rShaderManager()
{
    Clear();
}

// Helper: Load shader with fallback to embedded source
// First tries to load from files, falls back to embedded if not found
static bool LoadUberShaderWithFallback(rShader& shader,
                                        const char* vertexFile, const char* fragmentFile,
                                        const char* embeddedVertex, const char* embeddedFragment)
{
    // Try to load from files first
    std::string vertexSrc = rShader::ReadShaderFile(vertexFile);
    std::string fragmentSrc = rShader::ReadShaderFile(fragmentFile);

    // Use embedded source as fallback for missing files
    if (vertexSrc.empty())
    {
        con << "Shader file not found: " << vertexFile
            << ", using embedded fallback\n";
        vertexSrc = embeddedVertex;
    }

    if (fragmentSrc.empty())
    {
        con << "Shader file not found: " << fragmentFile
            << ", using embedded fallback\n";
        fragmentSrc = embeddedFragment;
    }

    return shader.Load(vertexSrc.c_str(), fragmentSrc.c_str());
}

void rShaderManager::LoadAll()
{
    if (loaded_)
    {
        return;
    }

    // Load uber shader with embedded fallback
    if (!LoadUberShaderWithFallback(shaders_[SHADER_UBER],
            "shaders/uber.vert", "shaders/uber.frag",
            rUberShader::vertexSource, rUberShader::fragmentSource))
    {
        tERR_WARN("Failed to load uber shader");
    }

    // Load instanced uber shader with embedded fallback
    if (!LoadUberShaderWithFallback(shaders_[SHADER_UBER_INSTANCED],
            "shaders/uber_instanced.vert", "shaders/uber.frag",
            rUberShader::instancedVertexSource, rUberShader::fragmentSource))
    {
        tERR_WARN("Failed to load instanced uber shader");
    }

    // Load MSDF font shader with embedded fallback
    if (!LoadUberShaderWithFallback(shaders_[SHADER_MSDF],
            "shaders/msdf.vert", "shaders/msdf.frag",
            rMSDFShader::vertexSource, rMSDFShader::msdfFragmentSource))
    {
        tERR_WARN("Failed to load MSDF font shader");
    }

    // Load MTSDF font shader with embedded fallback
    if (!LoadUberShaderWithFallback(shaders_[SHADER_MTSDF],
            "shaders/msdf.vert", "shaders/mtsdf.frag",
            rMSDFShader::vertexSource, rMSDFShader::mtsdfFragmentSource))
    {
        tERR_WARN("Failed to load MTSDF font shader");
    }

    // Load SDF font shader with embedded fallback
    if (!LoadUberShaderWithFallback(shaders_[SHADER_SDF],
            "shaders/msdf.vert", "shaders/sdf.frag",
            rMSDFShader::vertexSource, rMSDFShader::sdfFragmentSource))
    {
        tERR_WARN("Failed to load SDF font shader");
    }

    // Load bloom blur shader with embedded fallback
    if (!LoadUberShaderWithFallback(shaders_[SHADER_BLOOM_BLUR],
            "shaders/bloom_blur.vert", "shaders/bloom_blur.frag",
            rBloomShader::blurVertexSource, rBloomShader::blurFragmentSource))
    {
        tERR_WARN("Failed to load bloom blur shader");
    }

    // Load bloom composite shader with embedded fallback
    if (!LoadUberShaderWithFallback(shaders_[SHADER_BLOOM_COMPOSITE],
            "shaders/bloom_composite.vert", "shaders/bloom_composite.frag",
            rBloomShader::compositeVertexSource, rBloomShader::compositeFragmentSource))
    {
        tERR_WARN("Failed to load bloom composite shader");
    }

    loaded_ = true;
}

void rShaderManager::Clear()
{
    // Release GL resources from all shaders (call on context loss)
    for (int i = 0; i < SHADER_COUNT; ++i)
    {
        shaders_[i].Release();
    }
    loaded_ = false;

    // CRITICAL FIX: Invalidate shader cache in renderer to prevent dangling pointers
    extern rRenderer* renderer;
    if (renderer)
    {
        // Only gl3Renderer has shader caching, so dynamic_cast is needed
        gl3Renderer* gl3r = dynamic_cast<gl3Renderer*>(renderer);
        if (gl3r)
        {
            gl3r->InvalidateShaderCache();
        }
    }
}

void rShaderManager::Reload()
{
    // Only reload if shaders were previously loaded (GL context exists)
    // If not loaded yet, LoadAll() will be called later when GL is ready
    if (!loaded_)
    {
        return;
    }

    con << "Reloading shaders...\n";

    // ITERATION 6: Wait for GPU to finish using old shaders before deletion
    // CRITICAL: Prevents use-after-free if geometry is being rendered during reload
    #ifndef DEDICATED
    glFinish();  // Block until all GPU work completes
    #endif

    Clear();
    LoadAll();
    con << "Shader reload complete.\n";
}

// Console command for hot-reloading shaders
static void st_ReloadShaders(std::istream& s)
{
    rShaderManager::Instance().Reload();
}

static tConfItemFunc st_reloadShadersConf("RELOAD_SHADERS", &st_ReloadShaders);

rShader* rShaderManager::Get(const char* name)
{
    if (!loaded_)
    {
        LoadAll();
    }

    // All non-instanced rendering uses the uber shader
    if (strcmp(name, "uber") == 0 ||
        strcmp(name, "colored") == 0 ||
        strcmp(name, "textured") == 0 ||
        strcmp(name, "lit") == 0)
    {
        return &shaders_[SHADER_UBER];
    }
    // Instanced rendering uses the instanced uber shader
    else if (strcmp(name, "uber_instanced") == 0 ||
             strcmp(name, "instanced_colored") == 0 ||
             strcmp(name, "instanced_lit") == 0)
    {
        return &shaders_[SHADER_UBER_INSTANCED];
    }
    // MSDF font shaders
    else if (strcmp(name, "msdf") == 0)
    {
        return &shaders_[SHADER_MSDF];
    }
    else if (strcmp(name, "mtsdf") == 0)
    {
        return &shaders_[SHADER_MTSDF];
    }
    else if (strcmp(name, "sdf") == 0)
    {
        return &shaders_[SHADER_SDF];
    }
    // Bloom shaders
    else if (strcmp(name, "bloom_blur") == 0)
    {
        return &shaders_[SHADER_BLOOM_BLUR];
    }
    else if (strcmp(name, "bloom_composite") == 0)
    {
        return &shaders_[SHADER_BLOOM_COMPOSITE];
    }

    return nullptr;
}

rShader* rShaderManager::Get(ShaderType type)
{
    if (!loaded_)
    {
        LoadAll();
    }

    if (type >= 0 && type < SHADER_COUNT)
    {
        return &shaders_[type];
    }

    return nullptr;
}

#else // DEDICATED

// Stub implementations for dedicated server

rShader::rShader() : program_(0), vertexShader_(0), fragmentShader_(0) {}
rShader::~rShader() {}
bool rShader::Load(const char*, const char*) { return false; }
bool rShader::LoadFromFile(const char*, const char*) { return false; }
std::string rShader::ReadShaderFile(const char*) { return std::string(); }
void rShader::Use() {}
void rShader::UseNone() {}
void rShader::Release() {}
bool rShader::IsValid() const { return false; }
unsigned int rShader::CompileShader(unsigned int, const char*) { return 0; }
int rShader::GetUniformLocation(const char*) { return -1; }
void rShader::SetUniform(const char*, int) {}
void rShader::SetUniform(const char*, float) {}
void rShader::SetUniform(const char*, float, float) {}
void rShader::SetUniform(const char*, float, float, float) {}
void rShader::SetUniform(const char*, float, float, float, float) {}
void rShader::SetUniformMatrix4(const char*, const float*, bool) {}
void rShader::SetUniformMatrix3(const char*, const float*, bool) {}
int rShader::GetAttribLocation(const char*) { return -1; }

rShaderManager& rShaderManager::Instance() { static rShaderManager instance; return instance; }
rShaderManager::rShaderManager() : loaded_(false) {}
rShaderManager::~rShaderManager() {}
void rShaderManager::LoadAll() {}
void rShaderManager::Reload() {}
void rShaderManager::Clear() {}
rShader* rShaderManager::Get(const char*) { return nullptr; }
rShader* rShaderManager::Get(ShaderType) { return nullptr; }

#endif // DEDICATED
