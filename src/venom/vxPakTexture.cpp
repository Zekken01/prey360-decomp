/*
===============================================================================

	A texture inside one of Venom's paks. See vxPak.h. An object of its own in retail; the file name is ours.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxPak.h"


/*
===========
CVenomPakTextureEntry::~CVenomPakTextureEntry
===========
*/
CVenomPakTextureEntry::~CVenomPakTextureEntry( void ) {
	if ( unknown4C ) {
		delete unknown4C;
		unknown4C = NULL;
	}
}
