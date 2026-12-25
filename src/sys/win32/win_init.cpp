/*
===============================================================================

	Starts Venom's Xbox Live code. An object of its own in retail; the file name is ours.

===============================================================================
*/

#include "../../idlib/precompiled.h"
#pragma hdrstop

#include "../sys_local.h"
#include "win_local.h"
#include "../../venom/vxLive.h"

/*
================
Sys_Init
================
*/
void Sys_Init( void ) {
	// XENON: starts Venom's Xbox Live code
	if ( !vxLive::GetInstance()->Init() ) {
		DebugBreak();
	}
}
