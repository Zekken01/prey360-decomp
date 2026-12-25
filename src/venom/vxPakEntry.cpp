/*
===============================================================================

	A file inside one of Venom's paks, and the list of a map's files. See vxPak.h. An object of its own in retail;
	the file name is ours.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxPak.h"

/*
===========
vxPakMap::AddFile
===========
*/
bool vxPakMap::AddFile( const idStr &file, unsigned int cat ) {
	if ( numFiles[cat] < VX_PAK_MAX_CATEGORY_FILES ) {
		files[cat][numFiles[cat]] = file;
		numFiles[cat]++;
		return true;
	}
	return false;
}

/*
===========
vxPakMap::AddFile
===========
*/
bool vxPakMap::AddFile( const char *file, unsigned int cat ) {
	if ( cat < VX_PAK_CATEGORIES && numFiles[cat] < VX_PAK_MAX_CATEGORY_FILES ) {
		const idStr &name = idStr( file );
		files[cat][numFiles[cat]] = name;
		numFiles[cat]++;
		return true;
	}
	return false;
}

/*
===========
vxPakMap::GetFile
===========
*/
idStr vxPakMap::GetFile( int index, unsigned int cat ) const {
	if ( cat >= VX_PAK_CATEGORIES ) {
		return "";
	}
	return files[cat][index];
}

/*
===========
vxPakMap::vxPakMap
===========
*/
vxPakMap::vxPakMap( void ) {
	Clear();
}

/*
===========
vxPakMap::~vxPakMap
===========
*/
vxPakMap::~vxPakMap( void ) {
	memset( numFiles, 0, sizeof( numFiles ) );
}

/*
===========
vxPakMap::NameStartsWith
===========
*/
bool vxPakMap::NameStartsWith( const char *text ) const {
	if ( name.Find( text, false ) == 0 ) {
		return true;
	}
	return false;
}

/*
===========
vxPakMap::GetNumFiles
===========
*/
int vxPakMap::GetNumFiles( unsigned int cat ) const {
	if ( cat >= VX_PAK_CATEGORIES ) {
		return 0;
	}
	return numFiles[cat];
}

/*
===========
CVenomPakEntry::GetFileName
===========
*/
idStr CVenomPakEntry::GetFileName( void ) {
	idStr fileName;
	idStr path = name;

	fileName = path.StripPath();
	return fileName;
}

/*
===========
CVenomPakEntry::SetName
===========
*/
void CVenomPakEntry::SetName( const idStr &file, bool addBasePath ) {
	if ( addBasePath ) {
		name = fileSystem->VenomBasePath();
		name += "base\\";
		name += file;
	} else {
		name = file;
	}
	name.ToLower();
	if ( name.Find( "/" ) != -1 ) {
		name.Replace( "/", "\\" );
	}
}

/*
===========
CVenomPakEntry::SetPath
===========
*/
void CVenomPakEntry::SetPath( const char *file, bool addBasePath ) {
	if ( addBasePath ) {
		name = fileSystem->VenomBasePath();
		name += "base\\";
		name += file;
	} else {
		name = file;
	}
	name.ToLower();
	if ( name.Find( "/" ) != -1 ) {
		name.Replace( "/", "\\" );
	}
}

/*
===========
CVenomPakEntry::CVenomPakEntry
===========
*/
CVenomPakEntry::CVenomPakEntry( void ) : unknown04( false ) {
	category = 6;
	offset = 0;
	size = 0;
	buffer = NULL;
	unknown38 = 0;
	keep = false;
	name.Empty();
}

/*
===========
CVenomPakEntry::~CVenomPakEntry
===========
*/
CVenomPakEntry::~CVenomPakEntry( void ) {
	size = 0;
	offset = 0;
	FreeBuffer();
}

/*
===========
CVenomPakEntry::CopyData
===========
*/
bool CVenomPakEntry::CopyData( const byte *data, int length ) {
	FreeBuffer();
	buffer = new byte[length];
	if ( buffer != NULL ) {
		memcpy( buffer, data + offset, length );
		size = length;
		offset = 0;
		return true;
	}
	return false;
}

/*
===========
CVenomPakEntry::FreeBuffer
===========
*/
void CVenomPakEntry::FreeBuffer( void ) {
	if ( buffer != NULL ) {
		delete[] buffer;
	}
	buffer = NULL;
}
