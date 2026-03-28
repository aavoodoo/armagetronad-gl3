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

#include "rTextureRenderTarget.h"
#include "rRender.h"

// implementation
#include "rScreen.h"
#include "tException.h"

rTextureRenderTarget * rTextureRenderTarget::anchor = 0;

// ****************************************************************
// *
// *	rTextureRenderTarget
// *
// ****************************************************************
//!
//!		@param
//!		@return
//!
// ****************************************************************

//! texture that can be used as a target for rendering

// clears the texture
void rTextureRenderTarget::Clear()
{
    tASSERT( !IsTarget() );

    texture_.Delete();
    depthBuffer_.Delete();
    frameBuffer_.Delete();
}

rTextureRenderTarget::~rTextureRenderTarget()
{
    if ( IsTarget() )
    {
        Pop();
    }

    Clear();
}

rTextureRenderTarget::rTextureRenderTarget( int width, int height )
{
#ifndef DEDICATED
    sr_CheckGLError();

    width_ = width;
    height_ = height;
    previous = 0;

    {
        Push();
        sr_CheckGLError();

        // generate and bind texture
        RenderBindTexture( GL_TEXTURE_2D, texture_ );
        sr_CheckGLError();

        // make texture
        RenderTexImage2D( GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL );
        sr_CheckGLError();

        RenderTexParameter(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        RenderTexParameter(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        RenderTexParameter(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        RenderTexParameter(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        RenderFramebufferTexture2D( GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_, 0 );
        sr_CheckGLError();

        RenderBindRenderbuffer( depthBuffer_ );
        sr_CheckGLError();

        RenderRenderbufferStorage( GL_DEPTH_COMPONENT32, width, height );
        sr_CheckGLError();

        RenderFramebufferRenderbuffer( GL_DEPTH_ATTACHMENT, depthBuffer_ );
        sr_CheckGLError();

        if ( !RenderCheckFramebufferStatus() )
        {
            throw rExceptionGLEW( "Unsupported frame buffer operation" );
        }

        sr_CheckGLError();

        Pop();

        return;
    }
#endif
}

void rTextureRenderTarget::Push()
{
#ifndef DEDICATED
    previous = anchor;
    anchor = this;

    sr_CheckGLError();

    RenderBindFramebuffer( frameBuffer_ );

    sr_CheckGLError();
#endif
}

void rTextureRenderTarget::Pop()
{
#ifndef DEDICATED
    tASSERT( IsTarget() );

    anchor = previous;

    Restore();
#endif
}

void rTextureRenderTarget::Restore()
{
    sr_CheckGLError();
    RenderBindFramebuffer( anchor ? anchor->frameBuffer_ : 0 );
    sr_CheckGLError();
}

void rTextureRenderTarget::OnSelect(bool)
{
#ifndef DEDICATED
    RenderBindTexture( GL_TEXTURE_2D, texture_ );
#endif
}
