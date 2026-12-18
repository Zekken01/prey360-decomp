// XENON: Venom's Xbox 360 system layer (sys/xenon). Written from the retail binary.
//
// Most of these are inlined into idSysLocal by link-time code generation, so their bodies are
// known from idSysLocal's retail slots (vtable 0x8209240C). Where Venom kept a Doom 3 win32
// function, the Doom 3 body is used.

#include "../../idlib/precompiled.h"
#pragma hdrstop

#include "../sys_local.h"

#define MAXPRINTMSG		4096	// as in Doom 3's win_local.h

/*
==============
Sys_DebugVPrintf

Doom 3's win32 version: vsnPrintf into a local buffer, then OutputDebugString.
==============
*/
void Sys_DebugVPrintf( const char *fmt, va_list arg ) {
	char msg[MAXPRINTMSG];

	idStr::vsnPrintf( msg, MAXPRINTMSG-1, fmt, arg );
	msg[ sizeof(msg)-1 ] = '\0';

	OutputDebugString( msg );
}

/*
==============
Sys_DebugPrintf
==============
*/
void Sys_DebugPrintf( const char *fmt, ... ) {
	char msg[MAXPRINTMSG];

	va_list argptr;
	va_start( argptr, fmt );
	idStr::vsnPrintf( msg, MAXPRINTMSG-1, fmt, argptr );
	msg[ sizeof(msg)-1 ] = '\0';
	va_end( argptr );

	OutputDebugString( msg );
}

/*
================
Sys_GetClockTicks

Doom 3's QueryPerformanceCounter version (0x82743EF0).
================
*/
double Sys_GetClockTicks( void ) {
	LARGE_INTEGER li;

	QueryPerformanceCounter( &li );
	return (double ) li.LowPart + (double) 0xFFFFFFFF * li.HighPart;
}

/*
================
Sys_ClockTicksPerSecond

Doom 3's QueryPerformanceFrequency version (0x82743E98).
================
*/
double Sys_ClockTicksPerSecond( void ) {
	static double ticks = 0;

	if ( !ticks ) {
		LARGE_INTEGER li;
		QueryPerformanceFrequency( &li );
		ticks = li.QuadPart;
	}
	return ticks;
}

/*
==============================================================

	Not used on the 360: the retail idSysLocal slots are empty or return 0.

==============================================================
*/

const char *Sys_FPU_GetState( void ) {
	return NULL;
}

bool Sys_FPU_StackIsEmpty( void ) {
	return false;
}

void Sys_FPU_SetFTZ( bool enable ) {
}

void Sys_FPU_SetDAZ( bool enable ) {
}

void Sys_FPU_EnableExceptions( int exceptions ) {
}

bool Sys_LockMemory( void *ptr, int bytes ) {
	return false;
}

bool Sys_UnlockMemory( void *ptr, int bytes ) {
	return false;
}

void Sys_GetCallStack( address_t *callStack, const int callStackSize ) {
}

const char *Sys_GetCallStackStr( const address_t *callStack, const int callStackSize ) {
	return NULL;
}

const char *Sys_GetCallStackCurStr( int depth ) {
	return NULL;
}

void Sys_ShutdownSymbols( void ) {
}

int Sys_DLL_Load( const char *dllName ) {
	return 0;
}

void *Sys_DLL_GetProcAddress( int dllHandle, const char *procName ) {
	return NULL;
}

void Sys_DLL_Unload( int dllHandle ) {
}

/*
==================
idSysLocal::OpenURL

Doom 3's win32 version without the ShellExecute and window calls (0x82742E80).
==================
*/
void idSysLocal::OpenURL( const char *url, bool doexit ) {
	static bool doexit_spamguard = false;

	if (doexit_spamguard) {
		common->DPrintf( "OpenURL: already in an exit sequence, ignoring %s\n", url );
		return;
	}

	common->Printf("Open URL: %s\n", url);

	if ( doexit ) {
		doexit_spamguard = true;
		cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "quit\n" );
	}
}

/*
==================
idSysLocal::StartProcess
==================
*/
void idSysLocal::StartProcess( const char *exePath, bool doexit ) {
}
