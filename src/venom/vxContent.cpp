/*
===============================================================================

	A downloaded content package (see vxContent.h). Written from retail.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxContent.h"
#include "../game/Game_local.h"	// XENON: retail's initialiser table has the game header's constants here


/*
===========
vxContent::vxContent
===========
*/
vxContent::vxContent( void ) {
	isOpen = false;
	userIndex = (DWORD)-1;
	name.Empty();
	root.Empty();
}

/*
===========
vxContent::~vxContent
===========
*/
vxContent::~vxContent( void ) {
	if ( isOpen ) {
		Close();
	}
}

/*
===========
vxContent::Open
===========
*/
bool vxContent::Open( XOVERLAPPED *overlapped ) {
	if ( isOpen ) {
		return true;
	}
	DWORD result = XContentCreate( userIndex, root.c_str(), &data, XCONTENTFLAG_OPENEXISTING, NULL, &licenseMask, overlapped );
	if ( result == ERROR_SUCCESS || result == ERROR_IO_PENDING ) {
		isOpen = true;
	}
	return false;
}

/*
===========
vxContent::Close
===========
*/
bool vxContent::Close( void ) {
	if ( !isOpen ) {
		return true;
	}
	if ( XContentClose( root.c_str(), NULL ) == ERROR_SUCCESS ) {
		isOpen = false;
		return true;
	}
	return false;
}
