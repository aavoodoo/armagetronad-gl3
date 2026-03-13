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

#ifndef ArmageTron_rGLContext_H
#define ArmageTron_rGLContext_H

#include <memory>
#include "rRenderConfig.h"

// Forward declaration
class rWindow;

//! OpenGL profile types
enum class rGLProfile
{
    Core,           //!< Core profile (modern OpenGL)
    Compatibility,  //!< Compatibility profile (legacy OpenGL)
    ES              //!< OpenGL ES profile
};

//! OpenGL context attributes
struct rGLContextAttribs
{
    int majorVersion = 3;       //!< Major OpenGL version (3.3)
    int minorVersion = 3;       //!< Minor OpenGL version
    rGLProfile profile = rGLProfile::Core;
    int redSize = 8;            //!< Red channel bits
    int greenSize = 8;          //!< Green channel bits
    int blueSize = 8;           //!< Blue channel bits
    int alphaSize = 0;          //!< Alpha channel bits
    int depthSize = 16;         //!< Depth buffer bits
    int stencilSize = 0;        //!< Stencil buffer bits
    bool doubleBuffer = true;   //!< Enable double buffering
    int multisampleBuffers = 0; //!< Multisample buffer count
    int multisampleSamples = 0; //!< Multisample sample count
};

//! VSync modes
enum class rVSyncMode
{
    Off = 0,        //!< No vsync
    On = 1,         //!< Wait for vsync
    Adaptive = -1   //!< Adaptive vsync (if supported)
};

//! Abstract OpenGL context interface
//! Platform-specific implementations manage OpenGL context creation and state.
class rGLContext
{
public:
    virtual ~rGLContext() = default;

    //! Create OpenGL context for the given window
    //! @param window The window to create context for
    //! @param attribs Context creation attributes
    //! @return true on success
    virtual bool Create(rWindow& window, const rGLContextAttribs& attribs) = 0;

    //! Destroy the OpenGL context
    virtual void Destroy() = 0;

    //! Check if context is valid
    virtual bool IsValid() const = 0;

    //! Make this context current for the calling thread
    //! @param window The window to bind (usually same as creation window)
    //! @return true on success
    virtual bool MakeCurrent(rWindow& window) = 0;

    //! Release the context from the current thread
    virtual void ReleaseCurrent() = 0;

    //! Set vertical sync mode
    //! @param mode VSync mode
    //! @return true if the mode was successfully set
    virtual bool SetVSync(rVSyncMode mode) = 0;

    //! Get current VSync mode
    virtual rVSyncMode GetVSync() const = 0;

    //! Get the actual OpenGL version (after context creation)
    virtual void GetVersion(int& major, int& minor) const = 0;

    //! Check if an OpenGL extension is supported
    //! @param extension Extension name (e.g., "GL_ARB_vertex_buffer_object")
    virtual bool IsExtensionSupported(const char* extension) const = 0;
};

//! Get the current GL context instance
//! @return Reference to the active GL context
rGLContext& rGetGLContext();

//! Initialize the GL context system
//! @param forDedicatedServer If true, creates null context for dedicated server
void rInitGLContext(bool forDedicatedServer = false);

//! Shutdown the GL context system
void rShutdownGLContext();

#endif // ArmageTron_rGLContext_H
