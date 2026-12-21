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
** QGL_WIN.C
**
** XENON: Venom's renderer calls its Direct3D back end directly, so none of the qgl function
** pointers or their logging wrappers are left. GLimp_EnableLogging still opens and closes
** the render log; nothing writes to it but RB_LogComment.
*/

#include "../../idlib/precompiled.h"
#pragma hdrstop

#include <time.h>

#include "win_local.h"
#include "../../renderer/tr_local.h"

/*
==================
GLimp_EnableLogging
==================
*/
void GLimp_EnableLogging( bool enable ) {
	static bool		isEnabled;
	static char		ospath[ MAX_OSPATH ];
	static int		initialFrames;

	// return if we're already active
	if ( isEnabled && enable ) {
		// decrement log counter and stop if it has reached 0
		r_logFile.SetInteger( r_logFile.GetInteger() - 1 );
		if ( r_logFile.GetInteger() ) {
			return;
		}
		common->Printf( "closing logfile '%s' after %i frames.\n", ospath, initialFrames );
		enable = false;

		fclose( tr.logFile );
		tr.logFile = NULL;

	}

	// return if we're already disabled
	if ( !enable && !isEnabled ) {
		return;
	}

	isEnabled = enable;

	if ( enable ) {
		if ( !tr.logFile ) {
			struct tm		*newtime;
			time_t			aclock;
			idStr			qpath;
			int				i;
			const char		*path;

			initialFrames = r_logFile.GetInteger();

			// scan for an unused filename
			for ( i = 0 ; i < 9999 ; i++ ) {
				sprintf( qpath, "renderlog_%i.txt", i ); 
				if ( fileSystem->ReadFile( qpath, NULL, NULL ) == -1 ) {
					break;		// use this name
				}
			}

			path = fileSystem->RelativePathToOSPath( qpath, "fs_savepath" );
			idStr::Copynz( ospath, path, sizeof( ospath ) );
			tr.logFile = fopen( ospath, "wt" );

			// write the time out to the top of the file
			time( &aclock );
			newtime = localtime( &aclock );
			fprintf( tr.logFile, "// %s", asctime( newtime ) );
			fprintf( tr.logFile, "// %s\n\n", cvarSystem->GetCVarString( "si_version" ) );
		}
	}
}
