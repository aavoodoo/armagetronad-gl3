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

#include "gMoviepack.h"
#include "gStuff.h"
#include "gGame.h"
#include "tDirectories.h"
#include "tConfiguration.h"
#include "tConsole.h"
#include "tLocale.h"
#ifndef DEDICATED
#include "rVertex.h"
#include "gl3/utilities/rRenderBucket.h"
#include "gl3/utilities/rRenderQueue.h"
#endif

#include <fstream>
#include <cstring>
#include <sys/stat.h>
#include <vector>

#ifdef WIN32
#include <direct.h>
#define MKDIR_COMPAT(path) _mkdir(path)
#else
#include <unistd.h>
#define MKDIR_COMPAT(path) mkdir(path, 0755)
#endif

// Include miniz for ZIP handling - use relative path from src/tron
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "../thirdparty/miniz/miniz.c"

#ifndef DEDICATED
#include "rScreen.h"
#include "rRender.h"
#include "rTexture.h"
#include "rRawPixelTexture.h"
#include "rModel.h"
#include "rFont.h"
#include "rSysdep.h"
#include "rFrameLifecycle.h"
#include "rViewport.h"
#include "rShader.h"
#include "eSound.h"
#include "gLogo.h"
#include "uInput.h"
#include "uInputQueue.h"
#include "tSysTime.h"

// stb_image is already included elsewhere, just declare the function we need
extern "C" {
    unsigned char* stbi_load_from_memory(unsigned char const* buffer, int len,
                                          int* x, int* y, int* comp, int req_comp);
    void stbi_image_free(void* retval_from_stbi_load);
}

// Use rRawPixelTexture from render library for preview textures
using rPreviewTexture = rRawPixelTexture;
#endif

// Configuration for persisting moviepack selection
static tString sg_moviepackName;
static tConfItem<tString> sg_moviepackNameConf("MOVIEPACK_NAME", sg_moviepackName);

// Forward declaration for cleanup
static void RemoveDirectoryRecursive(const tString& path);

// Singleton instance
static gMoviepackManager* sg_instance = nullptr;

gMoviepackManager& gMoviepackManager::Get()
{
    if (!sg_instance)
    {
        sg_instance = new gMoviepackManager();
    }
    return *sg_instance;
}

gMoviepackManager::gMoviepackManager()
    : activeIndex_(0), zipExtracted_(false)
{
    // Add "None" as first option
    gMoviepack* none = new gMoviepack();
    none->name = "$moviepack_none";
    none->path = "";
    none->isZip = false;
    moviepacks_.push_back(none);
}

gMoviepackManager::~gMoviepackManager()
{
    CleanupTempDirectory();

    // Clean up moviepack entries
    for (int i = 0; i < moviepacks_.Len(); ++i)
    {
        delete moviepacks_(i);
    }
    moviepacks_.SetLen(0);

#ifndef DEDICATED
    // Clean up cached textures
    for (int i = 0; i < previewTextures_.Len(); ++i)
    {
        delete previewTextures_(i);
    }
    previewTextures_.SetLen(0);
#endif
}

void gMoviepackManager::ScanMoviepacks()
{
    // Clean up any previously extracted ZIP moviepack first
    // This prevents the extracted files from being detected as a "Classic Moviepack"
    tString extractPath = GetTempExtractPath();
    if (extractPath.Len() > 0)
    {
        RemoveDirectoryRecursive(extractPath);
    }
    zipExtracted_ = false;
    extractPath_ = "";

    // Clear existing moviepacks (except "None")
    for (int i = 1; i < moviepacks_.Len(); ++i)
    {
        delete moviepacks_(i);
    }
    if (moviepacks_.Len() > 1)
    {
        moviepacks_.SetLen(1);
    }

#ifndef DEDICATED
    // Clear preview textures
    for (int i = 0; i < previewTextures_.Len(); ++i)
    {
        delete previewTextures_(i);
    }
    previewTextures_.SetLen(0);
#endif

    // Get all data paths
    tArray<tString> paths;
    tDirectories::Data().GetPaths(paths);

    // Check for legacy moviepack folder using tDirectories
    {
        std::ifstream t;
        if (tDirectories::Data().Open(t, "moviepack/settings.cfg"))
        {
            t.close();
            // Find the actual path to the moviepack folder
            tString folderPath = tDirectories::Data().GetReadPath("moviepack/settings.cfg");
            // Remove /settings.cfg from the path
            int lastSlash = folderPath.StrPos("/settings.cfg");
            if (lastSlash > 0)
            {
                folderPath = folderPath.SubStr(0, lastSlash);
            }

            gMoviepack* classic = new gMoviepack();
            classic->name = "$moviepack_classic";
            classic->path = folderPath;
            classic->isZip = false;
            moviepacks_.push_back(classic);
        }
        else
        {
        }
    }

    // Scan for .aamvp.zip files in moviepacks/ subdirectory
    for (int p = 0; p < paths.Len(); ++p)
    {
        tString moviepacksDir = paths(p);
        moviepacksDir += "/moviepacks";

        tArray<tString> files;
        tDirectories::GetFiles(moviepacksDir, tString("*.aamvp.zip"), files,
                               tDirectories::eGetFilesFilesOnly);

        for (int f = 0; f < files.Len(); ++f)
        {
            tString filename = files(f);
            tString fullPath = moviepacksDir;
            fullPath += "/";
            fullPath += filename;

            // Extract display name from filename (remove .aamvp.zip)
            tString displayName = filename;
            int extPos = displayName.StrPos(".aamvp.zip");
            if (extPos > 0)
            {
                displayName = displayName.SubStr(0, extPos);
            }

            // Replace underscores with spaces for display
            for (size_t i = 0; i < displayName.Size(); ++i)
            {
                if (displayName[i] == '_')
                {
                    displayName[i] = ' ';
                }
            }

            // Check if we already have this moviepack (from a higher priority path)
            bool exists = false;
            for (int m = 0; m < moviepacks_.Len(); ++m)
            {
                if (moviepacks_(m)->name == displayName)
                {
                    exists = true;
                    break;
                }
            }

            if (!exists)
            {
                gMoviepack* pack = new gMoviepack();
                pack->name = displayName;
                pack->path = fullPath;
                pack->isZip = true;
                moviepacks_.push_back(pack);
            }
        }
    }

    // Restore selection from saved name
    if (sg_moviepackName.Len() > 0)
    {
        RestoreFromName(sg_moviepackName);
    }
    else if (sg_moviepackInstalled && sg_moviepackUse)
    {
        // Legacy compatibility: if old MOVIEPACK was enabled, select classic pack
        for (int i = 0; i < moviepacks_.Len(); ++i)
        {
            if (!moviepacks_(i)->isZip && moviepacks_(i)->path.Len() > 0)
            {
                activeIndex_ = i;
                break;
            }
        }
    }

#ifndef DEDICATED
    // Initialize preview texture array
    previewTextures_.SetLen(moviepacks_.Len());
    for (int i = 0; i < previewTextures_.Len(); ++i)
    {
        previewTextures_(i) = nullptr;
    }
#endif

    // Activate the restored moviepack (extracts ZIP if needed)
    if (activeIndex_ > 0)
    {
        ActivateMoviepack();
    }
}

const gMoviepack* gMoviepackManager::GetMoviepack(int index) const
{
    if (index >= 0 && index < moviepacks_.Len())
    {
        return moviepacks_(index);
    }
    return nullptr;
}

void gMoviepackManager::SetActiveIndex(int index)
{
    if (index >= 0 && index < moviepacks_.Len() && index != activeIndex_)
    {
        // Prevent moviepack changes during gameplay to avoid crashes
        if (sg_GameRunning())
        {
            con << tOutput("$moviepack_game_running") << "\n";
            return;
        }

        // Deactivate old moviepack
        DeactivateMoviepack();

        activeIndex_ = index;

        // Save name for persistence
        if (index > 0)
        {
            sg_moviepackName = moviepacks_(index)->name;
        }
        else
        {
            sg_moviepackName = "";
        }

        // Activate new moviepack
        ActivateMoviepack();
    }
}

const tString& gMoviepackManager::GetActiveMoviepackName() const
{
    static tString empty;
    if (activeIndex_ > 0 && activeIndex_ < moviepacks_.Len())
    {
        return moviepacks_(activeIndex_)->name;
    }
    return empty;
}

void gMoviepackManager::RestoreFromName(const tString& name)
{
    for (int i = 0; i < moviepacks_.Len(); ++i)
    {
        if (moviepacks_(i)->name == name)
        {
            activeIndex_ = i;
            return;
        }
    }
    // Name not found, default to None
    activeIndex_ = 0;
}

// Helper to recursively remove a directory (forward declaration for use in ActivateMoviepack)
static void RemoveDirectoryRecursive(const tString& path)
{

#ifdef WIN32
    // Windows: use system command
    tString cmd;
    cmd = "rmdir /s /q \"";
    cmd += path;
    cmd += "\"";
    (void)system(static_cast<const char*>(cmd));
#else
    // Unix: use system command
    tString cmd;
    cmd = "rm -rf \"";
    cmd += path;
    cmd += "\"";
    (void)system(static_cast<const char*>(cmd));
#endif
}

bool gMoviepackManager::ActivateMoviepack()
{
    if (activeIndex_ <= 0 || activeIndex_ >= moviepacks_.Len())
    {
        return true; // "None" selected, nothing to do
    }

    const gMoviepack* pack = moviepacks_(activeIndex_);
    if (!pack)
    {
        return false;
    }

    if (pack->isZip)
    {
        // Get extraction path and clean up any existing files first
        extractPath_ = GetTempExtractPath();
        RemoveDirectoryRecursive(extractPath_);

        // Extract ZIP to the moviepack directory
        if (!ExtractZipToDirectory(pack->path, extractPath_))
        {
            con << tOutput("$moviepack_extract_failed", pack->name) << "\n";
            return false;
        }

        // Verify extracted moviepack is valid (must have settings.cfg)
        tString settingsPath = extractPath_;
        settingsPath += "/settings.cfg";

        std::ifstream settingsFile(static_cast<const char*>(settingsPath));
        if (!settingsFile.good())
        {
            con << tOutput("$moviepack_invalid", pack->name) << "\n";
            RemoveDirectoryRecursive(extractPath_);
            return false;
        }
        settingsFile.close();

        zipExtracted_ = true;
    }

#ifndef DEDICATED
    // Reload all resources so moviepack assets take effect
    // This applies to both ZIP and classic folder moviepacks
    // Only reload if OpenGL context is available (sr_glOut)
    if (sr_glOut)
    {
        gLogo::ResetTexture();
        rSurfaceCache::ClearCache();
        rITexture::UnloadAll();
        rModel::ClearCache();
        eLegacyWavData::UnloadAll();
        sr_ReloadFont();
        rShaderManager::Instance().Reload();
    }
#endif

    // Update legacy flags for compatibility
    sg_moviepackInstalled = true;
    sg_moviepackUse = true;

    return true;
}

void gMoviepackManager::DeactivateMoviepack()
{
    // Note: activeIndex_ still holds the OLD value at this point
    bool hadMoviepackActive = (activeIndex_ > 0);

    CleanupTempDirectory();
    zipExtracted_ = false;

    // Always set moviepack to inactive when deactivating
    // ActivateMoviepack() will set it back to true if activating a new one
    sg_moviepackUse = false;

#ifndef DEDICATED
    // If any moviepack was active and GL is available, reload resources to restore defaults
    if (hadMoviepackActive && sr_glOut)
    {
        // Reset logo texture so it reloads from default path
        gLogo::ResetTexture();

        // Unload all textures so they reload from correct paths
        rSurfaceCache::ClearCache();
        rITexture::UnloadAll();

        // Clear model cache so they reload
        rModel::ClearCache();

        // Unload sounds
        eLegacyWavData::UnloadAll();

        // Reload font
        sr_ReloadFont();

        // Reload shaders to restore default shaders
        rShaderManager::Instance().Reload();
    }
#endif
}

tString gMoviepackManager::GetTempExtractPath() const
{
    // Extract to user data directory's moviepack folder
    // This path is already searched by tDirectories::Data()
    tString userDataDir = tDirectories::GetUserData();
    if (userDataDir.Len() > 0)
    {
        return userDataDir + "/moviepack";
    }
    // Fallback to var directory if user data dir is not set
    return tDirectories::Var().GetWritePath("moviepack");
}

void gMoviepackManager::CleanupTempDirectory()
{
    if (!zipExtracted_ || extractPath_.Len() == 0)
    {
        return;
    }

    // Remove the extracted directory
    RemoveDirectoryRecursive(extractPath_);

    zipExtracted_ = false;
    extractPath_ = "";
}

bool gMoviepackManager::ExtractFileFromZip(const tString& zipPath,
                                            const char* fileName,
                                            void** outData, size_t* outSize)
{
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));

    // Use implicit conversion from tString to const char*
    if (!mz_zip_reader_init_file(&zip, static_cast<char const*>(zipPath), 0))
    {
        return false;
    }

    int fileIndex = mz_zip_reader_locate_file(&zip, fileName, nullptr, 0);
    if (fileIndex < 0)
    {
        mz_zip_reader_end(&zip);
        return false;
    }

    mz_zip_archive_file_stat fileStat;
    if (!mz_zip_reader_file_stat(&zip, fileIndex, &fileStat))
    {
        mz_zip_reader_end(&zip);
        return false;
    }

    *outSize = static_cast<size_t>(fileStat.m_uncomp_size);
    *outData = malloc(*outSize);
    if (!*outData)
    {
        mz_zip_reader_end(&zip);
        return false;
    }

    if (!mz_zip_reader_extract_to_mem(&zip, fileIndex, *outData, *outSize, 0))
    {
        free(*outData);
        *outData = nullptr;
        *outSize = 0;
        mz_zip_reader_end(&zip);
        return false;
    }

    mz_zip_reader_end(&zip);
    return true;
}

bool gMoviepackManager::ExtractZipToDirectory(const tString& zipPath,
                                               const tString& destDir)
{
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));

    if (!mz_zip_reader_init_file(&zip, static_cast<char const*>(zipPath), 0))
    {
        return false;
    }

    // Create destination directory
    MKDIR_COMPAT(static_cast<char const*>(destDir));

    int numFiles = static_cast<int>(mz_zip_reader_get_num_files(&zip));

    for (int i = 0; i < numFiles; ++i)
    {
        mz_zip_archive_file_stat fileStat;
        if (!mz_zip_reader_file_stat(&zip, i, &fileStat))
        {
            continue;
        }

        tString destPath = destDir;
        destPath += "/";
        destPath += fileStat.m_filename;


        if (mz_zip_reader_is_file_a_directory(&zip, i))
        {
            // Create directory
            MKDIR_COMPAT(static_cast<char const*>(destPath));
        }
        else
        {
            // Extract file
            if (!mz_zip_reader_extract_to_file(&zip, i, static_cast<char const*>(destPath), 0))
            {
                // Log error but continue
                con << "Failed to extract: " << fileStat.m_filename << "\n";
            }
        }
    }

    mz_zip_reader_end(&zip);
    return true;
}

#ifndef DEDICATED
rITexture* gMoviepackManager::GetPreviewTexture(int index)
{

    if (index < 0 || index >= moviepacks_.Len())
    {
        return nullptr;
    }

    // Check cache
    if (index < previewTextures_.Len() && previewTextures_(index))
    {
        return previewTextures_(index);
    }

    const gMoviepack* pack = moviepacks_(index);
    if (!pack || index == 0)
    {
        return nullptr; // No preview for "None"
    }


    if (pack->isZip)
    {
        // Extract preview.png from zip
        void* data = nullptr;
        size_t dataSize = 0;


        if (ExtractFileFromZip(pack->path, "preview.png", &data, &dataSize))
        {

            // Load image from memory using stb_image
            int width, height, channels;
            unsigned char* pixels = stbi_load_from_memory(
                static_cast<const unsigned char*>(data),
                static_cast<int>(dataSize),
                &width, &height, &channels, 4);

            free(data);

            if (pixels)
            {
                // Create texture from pixels
                rPreviewTexture* tex = new rPreviewTexture();
                if (tex->LoadFromPixels(pixels, width, height))
                {
                    // Cache the texture
                    while (previewTextures_.Len() <= index)
                    {
                        previewTextures_.push_back(nullptr);
                    }
                    previewTextures_(index) = tex;
                    stbi_image_free(pixels);
                    return tex;
                }
                else
                {
                    delete tex;
                }
                stbi_image_free(pixels);
            }
            else
            {
            }
        }
        else
        {
        }
    }
    else
    {
        // Load preview.png from legacy folder
        tString previewPath = pack->path;
        previewPath += "/preview.png";

        // For legacy folder, we could load directly but for now skip
        // TODO: implement legacy folder preview loading
    }

    return nullptr;
}

// Menu item implementation
gMoviepackMenuItem::gMoviepackMenuItem(uMenu* menu)
    : uMenuItemSelection<int>(menu,
                              tOutput("$misc_moviepack_text"),
                              tOutput("$misc_moviepack_help"),
                              selectionIndex_),
      selectionIndex_(0)
{
    // Populate choices from manager
    gMoviepackManager& mgr = gMoviepackManager::Get();
    for (int i = 0; i < mgr.GetCount(); ++i)
    {
        const gMoviepack* pack = mgr.GetMoviepack(i);
        if (pack)
        {
            NewChoice(tOutput(static_cast<const char*>(pack->name)), tOutput(""), i);
        }
    }

    // Set initial selection
    selectionIndex_ = mgr.GetActiveIndex();
    menu->RequestSpaceBelow(0.2);
}

gMoviepackMenuItem::~gMoviepackMenuItem()
{
}

void gMoviepackMenuItem::RenderBackground()
{
    uMenuItem::RenderBackground();

    if (!sr_glOut)
    {
        return;
    }

    // Get preview texture for current selection
    rITexture* preview = gMoviepackManager::Get().GetPreviewTexture(selectionIndex_);

    if (preview)
    {
        // Render preview image in corner - batch rendering
        preview->Select();

        // Get texture ID
        GLint textureId = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureId);

        // Create vertices for textured quad (white, full alpha)
        std::vector<rVertex20> vertices;
        vertices.reserve(6);

        // Quad corners: (0.7, -0.7) to (0.95, -0.95)
        // Triangle 1: top-left, bottom-left, bottom-right
        vertices.push_back(rVertex20(0.7f, -0.7f, 0.0f, 255, 255, 255, 255, 0.0f, 0.0f));
        vertices.push_back(rVertex20(0.7f, -0.95f, 0.0f, 255, 255, 255, 255, 0.0f, 1.0f));
        vertices.push_back(rVertex20(0.95f, -0.95f, 0.0f, 255, 255, 255, 255, 1.0f, 1.0f));

        // Triangle 2: top-left, bottom-right, top-right
        vertices.push_back(rVertex20(0.7f, -0.7f, 0.0f, 255, 255, 255, 255, 0.0f, 0.0f));
        vertices.push_back(rVertex20(0.95f, -0.95f, 0.0f, 255, 255, 255, 255, 1.0f, 1.0f));
        vertices.push_back(rVertex20(0.95f, -0.7f, 0.0f, 255, 255, 255, 255, 1.0f, 0.0f));

        // Submit to render queue (HUD phase for 2D UI overlay)
        rRenderStateKey state = rRenderStateKey::Textured(textureId, rBlendMode::Alpha);
        rRenderQueue::Instance().Submit(rRenderPhase::HUD, state, vertices.data(), vertices.size());
    }
    else if (selectionIndex_ > 0)
    {
        // Draw placeholder for packs without preview - batch rendering
        // Create vertices for untextured quad (grey, 50% alpha)
        std::vector<rVertex20> vertices;
        vertices.reserve(6);

        // Grey color: 0.3 * 255 = 76, Alpha: 0.5 * 255 = 127
        uint8_t grey = 76;
        uint8_t alpha = 127;

        // Quad corners: (0.7, -0.7) to (0.95, -0.95)
        // Triangle 1: top-left, bottom-left, bottom-right
        vertices.push_back(rVertex20(0.7f, -0.7f, 0.0f, grey, grey, grey, alpha, 0.0f, 0.0f));
        vertices.push_back(rVertex20(0.7f, -0.95f, 0.0f, grey, grey, grey, alpha, 0.0f, 1.0f));
        vertices.push_back(rVertex20(0.95f, -0.95f, 0.0f, grey, grey, grey, alpha, 1.0f, 1.0f));

        // Triangle 2: top-left, bottom-right, top-right
        vertices.push_back(rVertex20(0.7f, -0.7f, 0.0f, grey, grey, grey, alpha, 0.0f, 0.0f));
        vertices.push_back(rVertex20(0.95f, -0.95f, 0.0f, grey, grey, grey, alpha, 1.0f, 1.0f));
        vertices.push_back(rVertex20(0.95f, -0.7f, 0.0f, grey, grey, grey, alpha, 1.0f, 0.0f));

        // Submit to render queue (HUD phase, no texture)
        rRenderStateKey state = rRenderStateKey::HUD(0, rBlendMode::Alpha);
        rRenderQueue::Instance().Submit(rRenderPhase::HUD, state, vertices.data(), vertices.size());
    }
}

void gMoviepackMenuItem::LeftRight(int lr)
{
    uMenuItemSelection<int>::LeftRight(lr);

    // Update manager when selection changes
    gMoviepackManager::Get().SetActiveIndex(selectionIndex_);
}

void gMoviepackMenuItem::Enter()
{
    // Apply the moviepack selection (in case it wasn't already applied via LeftRight)
    gMoviepackManager::Get().SetActiveIndex(selectionIndex_);

    // Show title screen and wait for a key press (only if not during gameplay)
    if (sr_glOut && !sg_GameRunning())
    {
        // Set up title display
        gLogo::SetDisplayed(true, true);
        gLogo::SetBig(true, true);

        // Render one frame to trigger texture creation before entering wait loop
        rRenderFrame([&]() {
            sr_ResetRenderState(true);
            rViewport::s_viewportFullscreen.Select();
            gLogo::Display();
        });

        // Flush pending input
        SDL_Event tEvent;
        while (su_GetSDLInput(tEvent)) ;

        // Wait for key press
        bool waiting = true;
        while (waiting && !uMenu::quickexit)
        {
            // Process input
            if (su_GetSDLInput(tEvent) && tEvent.type == SDL_EVENT_KEY_DOWN)
            {
                waiting = false;
            }

            // Render title screen
            rRenderFrame([&]() {
                sr_ResetRenderState(true);
                rViewport::s_viewportFullscreen.Select();
                gLogo::Display();
            });
            tAdvanceFrame();
        }

        // Restore logo state for menu
        gLogo::SetBig(false, true);
    }
}

void gMoviepackMenuItem::UpdateFromManager()
{
    selectionIndex_ = gMoviepackManager::Get().GetActiveIndex();
}
#endif // DEDICATED
