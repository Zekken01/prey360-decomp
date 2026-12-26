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

#include "../idlib/precompiled.h"
#pragma hdrstop
#include "sys_local.h"

const char * sysLanguageNames[] = {
	"english", "spanish", "italian", "german", "french", "russian", 
	"polish", "korean", "japanese", "chinese", NULL
};

idCVar sys_lang( "sys_lang", "english", CVAR_SYSTEM | CVAR_ARCHIVE,  "", sysLanguageNames, idCmdSystem::ArgCompletion_String<sysLanguageNames> );

idSysLocal			sysLocal;
idSys *				sys = &sysLocal;

void idSysLocal::DebugPrintf( const char *fmt, ... ) {
	va_list argptr;

	va_start( argptr, fmt );
	Sys_DebugVPrintf( fmt, argptr );
	va_end( argptr );
}

void idSysLocal::DebugVPrintf( const char *fmt, va_list arg ) {
	Sys_DebugVPrintf( fmt, arg );
}

double idSysLocal::GetClockTicks( void ) {
	return Sys_GetClockTicks();
}

double idSysLocal::ClockTicksPerSecond( void ) {
	return Sys_ClockTicksPerSecond();
}

cpuid_t idSysLocal::GetProcessorId( void ) {
	return Sys_GetProcessorId();
}

#ifndef _XENON	// XENON: not in retail idSysLocal
const char *idSysLocal::GetProcessorString( void ) {
	return Sys_GetProcessorString();
}
#endif

const char *idSysLocal::FPU_GetState( void ) {
#ifdef _XENON
	return NULL;		// XENON: retail has no Sys_ functions behind these
#else
	return Sys_FPU_GetState();
#endif
}

bool idSysLocal::FPU_StackIsEmpty( void ) {
#ifdef _XENON
	return false;
#else
	return Sys_FPU_StackIsEmpty();
#endif
}

void idSysLocal::FPU_SetFTZ( bool enable ) {
#ifndef _XENON
	Sys_FPU_SetFTZ( enable );
#endif
}

void idSysLocal::FPU_SetDAZ( bool enable ) {
#ifndef _XENON
	Sys_FPU_SetDAZ( enable );
#endif
}

bool idSysLocal::LockMemory( void *ptr, int bytes ) {
#ifdef _XENON
	return false;
#else
	return Sys_LockMemory( ptr, bytes );
#endif
}

bool idSysLocal::UnlockMemory( void *ptr, int bytes ) {
#ifdef _XENON
	return false;
#else
	return Sys_UnlockMemory( ptr, bytes );
#endif
}

void idSysLocal::GetCallStack( address_t *callStack, const int callStackSize ) {
#ifndef _XENON
	Sys_GetCallStack( callStack, callStackSize );
#endif
}

const char * idSysLocal::GetCallStackStr( const address_t *callStack, const int callStackSize ) {
#ifdef _XENON
	return NULL;
#else
	return Sys_GetCallStackStr( callStack, callStackSize );
#endif
}

const char * idSysLocal::GetCallStackCurStr( int depth ) {
#ifdef _XENON
	return NULL;
#else
	return Sys_GetCallStackCurStr( depth );
#endif
}

void idSysLocal::ShutdownSymbols( void ) {
#ifndef _XENON
	Sys_ShutdownSymbols();
#endif
}

int idSysLocal::DLL_Load( const char *dllName ) {
#ifdef _XENON
	return 0;		// XENON: no game DLL, and retail has no Sys_DLL_ functions
#else
	return Sys_DLL_Load( dllName );
#endif
}

void *idSysLocal::DLL_GetProcAddress( int dllHandle, const char *procName ) {
#ifdef _XENON
	return NULL;
#else
	return Sys_DLL_GetProcAddress( dllHandle, procName );
#endif
}

void idSysLocal::DLL_Unload( int dllHandle ) {
#ifndef _XENON
	Sys_DLL_Unload( dllHandle );
#endif
}

void idSysLocal::DLL_GetFileName( const char *baseName, char *dllName, int maxLength ) {
#if defined( _XENON )
	// XENON: no game DLL; empty in retail
#elif defined( _WIN32 )
	idStr::snPrintf( dllName, maxLength, "%s" CPUSTRING ".dll", baseName );
#elif defined( __linux__ )
	idStr::snPrintf( dllName, maxLength, "%s" CPUSTRING ".so", baseName );
#elif defined( MACOS_X )
	// HUMANHEAD: Prey's Mac game library is a bundle (string from the Mac binary)
	idStr::snPrintf( dllName, maxLength, "%s.so.bundle/Contents/MacOS/%s.so", baseName, baseName );
#else
#error OS define is required
#endif
}

sysEvent_t idSysLocal::GenerateMouseButtonEvent( int button, bool down ) {
	sysEvent_t ev;
	ev.evType = SE_KEY;
	ev.evValue = K_MOUSE1 + button - 1;
	ev.evValue2 = down;
	ev.evPtrLength = 0;
	ev.evPtr = NULL;
	return ev;
}

sysEvent_t idSysLocal::GenerateMouseMoveEvent( int deltax, int deltay ) {
	sysEvent_t ev;
	ev.evType = SE_MOUSE;
	ev.evValue = deltax;
	ev.evValue2 = deltay;
	ev.evPtrLength = 0;
	ev.evPtr = NULL;
	return ev;
}

void idSysLocal::FPU_EnableExceptions( int exceptions ) {
#ifndef _XENON
	Sys_FPU_EnableExceptions( exceptions );
#endif
}

/*
=================
Sys_TimeStampToStr
=================
*/
const char *Sys_TimeStampToStr( long timeStamp ) {	// HUMANHEAD: long, as in sys_public.h
	static char timeString[MAX_STRING_CHARS];
	timeString[0] = '\0';

	time_t t = timeStamp;	// HUMANHEAD
	tm*	time = localtime( &t );
#ifndef _XENON	// not in the Xbox 360 version
	if ( !time ) {
		// HUMANHEAD: bad time stamps get a fixed date
		idStr::snPrintf( timeString, sizeof( timeString ), "01/01/06\t01:01am" );
		return timeString;
	}
#endif
	idStr out;
	
	idStr lang = cvarSystem->GetCVarString( "sys_lang" );
	if ( lang.Icmp( "english" ) == 0 ) {
		// english gets "month/day/year  hour:min" + "am" or "pm"
		out = va( "%02d", time->tm_mon + 1 );
		out += "/";
		out += va( "%02d", time->tm_mday );
		out += "/";
		out += va( "%d", time->tm_year + 1900 );
		out += "\t";
		if ( time->tm_hour > 12 ) {
			out += va( "%02d", time->tm_hour - 12 );
		} else if ( time->tm_hour == 0 ) {
				out += "12";
		} else {
			out += va( "%02d", time->tm_hour );
		}
		out += ":";
		out +=va( "%02d", time->tm_min );
		if ( time->tm_hour >= 12 ) {
			out += "pm";
		} else {
			out += "am";
		}
	} else {
		// europeans get "day/month/year  24hour:min"
		out = va( "%02d", time->tm_mday );
		out += "/";
		out += va( "%02d", time->tm_mon + 1 );
		out += "/";
		out += va( "%d", time->tm_year + 1900 );
		out += "\t";
		out += va( "%02d", time->tm_hour );
		out += ":";
		out += va( "%02d", time->tm_min );
	}
	idStr::Copynz( timeString, out, sizeof( timeString ) );

	return timeString;
}

