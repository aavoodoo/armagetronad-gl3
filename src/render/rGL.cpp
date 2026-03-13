/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2006, Armagetron Advanced Development Team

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

#include "tConsole.h"
#include "tError.h"
#include <sstream>
#include <iomanip>
#include "rGL.h"

#ifdef AA_GL_ERROR_CHECKING
// Helper to convert GL error codes to strings (replaces gluErrorString)
static const char* sr_GLErrorString(GLenum error)
{
    switch(error)
    {
        case GL_NO_ERROR:          return "no error";
        case GL_INVALID_ENUM:      return "invalid enum";
        case GL_INVALID_VALUE:     return "invalid value";
        case GL_INVALID_OPERATION: return "invalid operation";
        case GL_STACK_OVERFLOW:    return "stack overflow";
        case GL_STACK_UNDERFLOW:   return "stack underflow";
        case GL_OUT_OF_MEMORY:     return "out of memory";
        default:                   return "unknown error";
    }
}
void sr_CheckGLError()
{
    GLenum error;
    int timeout = 2;
    while ( --timeout >= 0 && (error = glGetError()) != GL_NO_ERROR )
    {
        // don't spam, only report every odd error
        static int count = 0;
        int check = ++count;
        while ( ( check & 1 ) == 0 && check !=0 )
        {
            check >>= 1;
        }
        if ( check > 3 )
        {
            continue;
        }

        std::stringstream s;
        s << "GL error " << sr_GLErrorString(error) << "\n";
        con << s.str();

        // catch a breakpoint
        static bool reported = false;
        if ( !reported )
            st_Breakpoint();
        reported = true;
    }
}
#endif
