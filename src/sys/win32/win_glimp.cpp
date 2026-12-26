/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company. 

This file is part of the Doom 3 GPL Source Code (?Doom 3 Source Code?).  

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/
/*
** WIN_GLIMP.C
**
** XENON: Venom's version keeps the GLimp interface but has no window, no WGL and no
** pixel formats: GLimp_Init and GLimp_Shutdown start and stop Venom's Direct3D back end,
** and GLimp_SwapBuffers presents through it. The other entry points are empty.
*/

#include "../../idlib/precompiled.h"
#pragma hdrstop

#include "win_local.h"
#include "../../renderer/tr_local.h"
#include "../../venom/vxRenderDevice.h"

/*
==================
GLimp_SetGamma
==================
*/
void GLimp_SetGamma( unsigned short red[256], unsigned short green[256], unsigned short blue[256] ) {
}

/*
===================
GLimp_Init
===================
*/
bool GLimp_Init( glimpParms_t parms ) {
	common->Printf( "Initializing OpenGL subsystem\n" );

	renderDevice.Init();

	// check logging
	GLimp_EnableLogging( ( r_logFile.GetInteger() != 0 ) );

	return true;
}

/*
===================
GLimp_SetScreenParms
===================
*/
bool GLimp_SetScreenParms( glimpParms_t parms ) {
	return false;
}

/*
===================
GLimp_Shutdown
===================
*/
void GLimp_Shutdown( void ) {
	common->Printf( "Shutting down OpenGL subsystem\n" );

	renderDevice.Shutdown();
}

/*
=====================
GLimp_SwapBuffers
=====================
*/
void GLimp_SwapBuffers( void ) {
	if ( !renderDevice.IsPresentBlocked() ) {
		renderDevice.Present();
	}
}

/*
===================
GLimp_ActivateContext
===================
*/
void GLimp_ActivateContext( void ) {
}

/*
===================
GLimp_DeactivateContext
===================
*/
void GLimp_DeactivateContext( void ) {
}

/*
===================
GLimp_RenderThreadWrapper
===================
*/
static void GLimp_RenderThreadWrapper( void ) {
	win32.glimpRenderThread();
}

/*
=======================
GLimp_SpawnRenderThread

INFERRED: id's code without the check for a second processor, which needs GetSystemInfo (not in the XDK). Nothing calls it and retail
does not have it, but retail keeps the function above, whose address only this one takes.
=======================
*/
bool GLimp_SpawnRenderThread( void (*function)( void ) ) {
	// create the IPC elements
	win32.renderCommandsEvent = CreateEvent( NULL, TRUE, FALSE, NULL );
	win32.renderCompletedEvent = CreateEvent( NULL, TRUE, FALSE, NULL );
	win32.renderActiveEvent = CreateEvent( NULL, TRUE, FALSE, NULL );

	win32.glimpRenderThread = function;

	win32.renderThreadHandle = CreateThread(
	   NULL,	// LPSECURITY_ATTRIBUTES lpsa,
	   0,		// DWORD cbStack,
	   (LPTHREAD_START_ROUTINE)GLimp_RenderThreadWrapper,	// LPTHREAD_START_ROUTINE lpStartAddr,
	   0,			// LPVOID lpvThreadParm,
	   0,			//   DWORD fdwCreate,
	   &win32.renderThreadId );

	if ( !win32.renderThreadHandle ) {
		common->Error( "GLimp_SpawnRenderThread: failed" );
	}

	SetThreadPriority( win32.renderThreadHandle, THREAD_PRIORITY_ABOVE_NORMAL );

	return true;
}
