/*
===============================================================================

	Venom's pak loader. See vxPak.h.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxPak.h"
#include "../renderer/tr_local.h"
#include "vxRenderDevice.h"
#include "vxLive.h"

extern idImageManager	imageManager;

idList<idStr>			xenonContentNames;
bool					xenonContentEnabled[32];
vxContent *				xenonCurrentContent;

static bool				firstOpen = true;				// 0x8298C596. Name UNVERIFIED

idCVar ven_ReadCacheSize( "ven_ReadCacheSize", "64", CVAR_SYSTEM | CVAR_INTEGER, "Increase Pak Read Cache Size" );
idCVar ven_UseReadBuffering( "ven_UseReadBuffering", "1", CVAR_SYSTEM | CVAR_BOOL, "Use Buffered Pak Reads" );
idCVar ven_UseSequentialScan( "ven_UseSequentialScan", "1", CVAR_SYSTEM | CVAR_BOOL, "Use Sequential Buffered Pak Reads" );
idCVar ven_AllowPakSingleFileReads( "ven_AllowPakSingleFileReads", "0", CVAR_SYSTEM | CVAR_BOOL | CVAR_ARCHIVE, "Allow Single File Reads From Pak Files" );
idCVar ven_LogUnusedPakFiles( "ven_LogUnusedPakFiles", "0", CVAR_SYSTEM | CVAR_INTEGER | CVAR_ARCHIVE, "Logs Unused Files in Paks to Debugger 0 - None / 1 - Misc Files / 2 - Texture Files / 3 - Model Files / 4 - Sound Files / >= 5 - All Files" );
idCVar ven_PakLogAccess( "ven_PakLogAccess", "0", CVAR_SYSTEM | CVAR_BOOL | CVAR_ARCHIVE, "Logs Pak File Hits to Debugger" );
idCVar ven_PakLogDiscard( "ven_PakLogDiscard", "0", CVAR_SYSTEM | CVAR_BOOL | CVAR_ARCHIVE, "Logs Pak File Discards to Debugger" );
idCVar ven_LogDuplicatePakFiles( "ven_LogDuplicatePakFiles", "0", CVAR_SYSTEM | CVAR_BOOL | CVAR_ARCHIVE, "Logs Duplicate Files in Paks" );

/*
===========
vxPak::vxPak
===========
*/
vxPak::vxPak( void ) :
	bytes0( 0 ),
	bytes1( 0 ),
	bytes2( 0 ),
	bytes3( 0 ),
	unknown60( 0 ),
	lastContentMask( 0 ),
	contentMask( 0 ),
	openCount( 0 ),
	totalBytes( 0 ),
	unknown90( 0 ),
	progress( 0.0f ),
	fileAttributes( FILE_ATTRIBUTE_NORMAL ),
	unknownE0( 0 ) {
	files0.Clear();
	files1.Clear();
	files2.Clear();
	files3.Clear();
	maps.Clear();
	contentState = CONTENT_IDLE;
}

/*
===========
vxPak::Init
===========
*/
void vxPak::Init( void ) {
	BuildMapList();
	LoadPak0( "D:\\base\\paks\\guis.bpak0", false );
	LoadPak1( "D:\\base\\paks\\loadingkit.bpak1", false );
	LoadPak2( "D:\\base\\paks\\misc.bpak2", false );
	MarkAllFiles( true );
	Open( "FrontEnd" );
}

/*
===========
vxPak::EnumerateContent
===========
*/
bool vxPak::EnumerateContent( DWORD userIndex ) {
	int i;
	DWORD bufferSize;

	if ( ven_UseBinPaks.GetBool() ) {
		lastContentMask = contentMask;
		contentMask = 0;
		for ( i = contentPacks.Num() - 1; i >= 0; i-- ) {
			vxContent *p = contentPacks[i];
			if ( p != NULL ) {
				delete p;
				contentPacks.RemoveIndex( i );
			}
		}
	}
	BuildMapList();
	xenonContentNames.Clear();
	bufferSize = 0;
	enumerator = INVALID_HANDLE_VALUE;
	if ( XContentCreateEnumerator( userIndex, XCONTENTDEVICE_ANY, XCONTENTTYPE_MARKETPLACE, 0, 64, &bufferSize, &enumerator ) == ERROR_SUCCESS ) {
		contentText = NULL;
		contentRoot = NULL;
		for ( i = 0; i < 32; i++ ) {
			xenonContentEnabled[i] = true;
		}
		if ( bufferSize == sizeof( contents ) ) {
			contentCount = 0;
			memset( &enumOverlapped, 0, sizeof( enumOverlapped ) );
			XEnumerate( enumerator, contents, sizeof( contents ), NULL, &enumOverlapped );
			contentState = CONTENT_LISTING;
			return true;
		}
		common->Error( "Unable to enumerate content packs - not enough memory to create buffer\n" );
	}
	return false;
}

/*
===========
vxPak::Open

Loads every pak file of a map. The first open also clears and presents the screen.
===========
*/
bool vxPak::Open( const char *name ) {
	if ( ven_UseBinPaks.GetBool() ) {
		int i;
		idStr mapName = name;
		idStr unused1;
		idStr unused2[4];
		bool loaded = true;

		unknownB4 = 0;
		progress = 0.0f;
		mapName.StripPath();
		mapName.StripFileExtension();
		if ( ven_UseReadBuffering.GetBool() ) {
			fileAttributes = FILE_ATTRIBUTE_NORMAL;
		} else {
			fileAttributes = FILE_FLAG_NO_BUFFERING;
		}
		if ( ven_UseSequentialScan.GetBool() ) {
			fileAttributes |= FILE_FLAG_SEQUENTIAL_SCAN;
		}
		XSetFileCacheSize( ven_ReadCacheSize.GetInteger() );

		vxPakMap *map = FindMap( mapName );
		if ( map == NULL ) {
			return false;
		}
		for ( int cat = 0; cat < VX_PAK_CATEGORIES; cat++ ) {
			for ( i = 0; i < map->GetNumFiles( cat ); i++ ) {
				idStr file = map->GetFile( i, cat );
				HANDLE handle = OpenPakFile( file, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, fileAttributes );
				if ( handle != INVALID_HANDLE_VALUE ) {
					unknownB4 += GetFileSize( handle, NULL );
					CloseHandle( handle );
				}
			}
		}
		for ( i = 0; i < map->GetNumFiles( 0 ); i++ ) {
			idStr file = map->GetFile( i, 0 );
			if ( !LoadPak0( file, false ) ) {
				loaded = false;
			}
		}
		if ( firstOpen ) {
			D3DDevice *device = renderDevice.GetDevice();
			firstOpen = false;
			device->Clear( 0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0 );
			device->Present( NULL, NULL, NULL, NULL );
		}
		for ( i = 0; i < map->GetNumFiles( 1 ); i++ ) {
			idStr file = map->files[1][i];
			if ( !LoadPak1( file, false ) ) {
				loaded = false;
			}
		}
		for ( i = 0; i < map->GetNumFiles( 3 ); i++ ) {
			idStr file = map->files[3][i];
			if ( !LoadPak3( file, false ) ) {
				loaded = false;
			}
		}
		for ( i = 0; i < map->GetNumFiles( 2 ); i++ ) {
			idStr file = map->files[2][i];
			if ( !LoadPak2( file, false ) ) {
				loaded = false;
			}
		}
		XSetFileCacheSize( 64 );
		return loaded;
	}
	return false;
}

/*
===========
vxPak::OpenLoadingPak

The loading screen's pak, when binary paks are in use
===========
*/
bool vxPak::OpenLoadingPak( void ) {
	if ( ven_UseBinPaks.GetBool() ) {
		CloseFiles( false );
		return Open( "game/Loading" );
	}
	return 0;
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
CVenomPakTextureEntry::~CVenomPakTextureEntry
===========
*/
CVenomPakTextureEntry::~CVenomPakTextureEntry( void ) {
	if ( unknown4C ) {
		delete unknown4C;
		unknown4C = NULL;
	}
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
vxPak::~vxPak
===========
*/
vxPak::~vxPak( void ) {
	int i;

	CloseFiles( true );
	for ( i = contentPacks.Num() - 1; i >= 0; i-- ) {
		vxContent *p = contentPacks[i];
		if ( p != NULL ) {
			delete p;
			contentPacks.RemoveIndex( i );
		}
	}
	for ( i = maps.Num() - 1; 0 <= i; i-- ) {
		vxPakMap *p = maps[i];
		if ( p != NULL ) {
			delete p;
			maps.RemoveIndex( i );
		}
	}
}

/*
===========
vxPak::MountContent

Called every frame while the game looks for downloaded content. content.txt in a package has
"*3" on its first line, then the package's bit (hexadecimal), the .def file, the string table and
the rest, which depends on the kind of package.
===========
*/
bool vxPak::MountContent( DWORD userIndex, ULONGLONG *mask ) {
	char rootName[16];
	char file[256];

	if ( contentState == CONTENT_IDLE ) {
		*mask = contentMask;
		return true;
	} else if ( contentState == CONTENT_LISTING ) {
		if ( XHasOverlappedIoCompleted( &enumOverlapped ) ) {
			XGetOverlappedResult( &enumOverlapped, &contentCount, FALSE );
			if ( contentCount == 0 ) {
				CloseHandle( enumerator );
				*mask = 0;
				contentState = CONTENT_IDLE;
				return true;
			}
			currentContent = 0;
			contentState = CONTENT_OPEN;
		}
	} else if ( contentState == CONTENT_OPEN ) {
		memset( &enumOverlapped, 0, sizeof( enumOverlapped ) );
		contentRoot = new idStr;
		if ( ven_UseBinPaks.GetBool() ) {
			vxContent *content = new vxContent;
			content->name = WideToStr( contents[currentContent].szDisplayName );
			memcpy( &content->data, &contents[currentContent], sizeof( content->data ) );
			content->root = va( "content%02d", currentContent );
			content->userIndex = userIndex;
			content->Open( &enumOverlapped );
			contentPacks.Append( content );
			*contentRoot = content->root;
			xenonCurrentContent = content;
		} else {
			sprintf( rootName, "content%02d", currentContent );
			XContentCreate( userIndex, rootName, &contents[currentContent], XCONTENTFLAG_OPENEXISTING, NULL, NULL, &enumOverlapped );
			*contentRoot = rootName;
		}
		contentState = CONTENT_OPENING;
	} else if ( contentState == CONTENT_OPENING ) {
		if ( XHasOverlappedIoCompleted( &enumOverlapped ) ) {
			DWORD result;
			XGetOverlappedResult( &enumOverlapped, &result, FALSE );
			contentFile = CreateFile( va( "%s:\\content.txt", contentRoot->c_str() ), GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
			if ( contentFile != INVALID_HANDLE_VALUE ) {
				contentText = new char[1024];
				memset( &contentOverlapped, 0, sizeof( contentOverlapped ) );
				ReadFile( contentFile, contentText, 1024, &contentSize, &contentOverlapped );
				contentState = CONTENT_READING;
			} else {
				contentState = CONTENT_CLOSE;
			}
		}
		return false;
	} else if ( contentState == CONTENT_READING ) {
		if ( GetOverlappedResult( contentFile, &contentOverlapped, &contentSize, FALSE ) ) {
			idStr path;
			CloseHandle( contentFile );
			contentPos = contentText;
			GetLine( &contentLine, &contentPos );
			if ( contentLine[0] == '*' && contentLine[1] == '3' ) {
				GetLine( &contentLine, &contentPos );
				sscanf( contentLine, "%I64x", &packMask );
				if ( packMask & contentMask ) {
					contentState = CONTENT_CLOSE;
				} else {
					contentMask |= packMask;
					GetLine( &contentLine, &contentPos );
					path = contentRoot->c_str();
					path += ":\\";
					path += contentLine;
					path.Replace( "/", "\\" );
					declManager->StartFileLoad( path.c_str() );
					contentState = CONTENT_DEFS;
				}
			} else {
				contentState = CONTENT_CLOSE;
			}
			return false;
		}
	} else if ( contentState == CONTENT_DEFS ) {
		if ( declManager->FinishFileLoad( DECL_ENTITYDEF ) ) {
			idStr path;
			path = contentRoot->c_str();
			path += ":\\";
			path += contentLine;
			path.Replace( "/", "\\" );
			path.Replace( ".def", ".mtr" );
			declManager->StartFileLoad( path.c_str() );
			contentState = CONTENT_MATERIALS;
			return false;
		}
	} else if ( contentState == CONTENT_MATERIALS ) {
		if ( declManager->FinishFileLoad( DECL_MATERIAL ) ) {
			idStr path;
			GetLine( &contentLine, &contentPos );
			path = contentRoot->c_str();
			path += ":\\";
			path += contentLine;
			path.Replace( "/", "\\" );
			path.ToUpper();
			path.Replace( "ENGLISH", cvarSystem->GetCVarString( "sys_lang" ) );
			Com_StartLanguageLoad( path.c_str() );
			contentState = CONTENT_STRINGS;
			return false;
		}
	} else if ( contentState == CONTENT_STRINGS ) {
		if ( Com_FinishLanguageLoad() ) {
			if ( packMask & 0xFFFFFFFF ) {
				contentState = CONTENT_CHARACTERS;
			} else {
				contentState = CONTENT_MAP;
			}
		}
		return false;
	} else if ( contentState == CONTENT_CHARACTERS ) {
		GetLine( &contentLine, &contentPos );
		unsigned int count = atoi( contentLine );
		for ( unsigned int i = 0; i < count; i++ ) {
			GetLine( &contentLine, &contentPos );
			xenonContentNames.Insert( contentLine );
		}
		GetLine( &contentLine, &contentPos );
		idStr path;
		if ( ven_UseBinPaks.GetBool() ) {
			vxPakMap *map = FindMap( "ContentChars" );
			sprintf( file, "%s:\\%s.bPak1", contentRoot->c_str(), contentLine );
			map->AddFile( file, 1 );
			sprintf( file, "%s:\\%s.bPak2", contentRoot->c_str(), contentLine );
			map->AddFile( file, 2 );
			map = FindMap( "FrontEnd" );
			sprintf( file, "%s:\\%sFE.bPak1", contentRoot->c_str(), contentLine );
			path = file;
			path.Replace( "/", "\\" );
			map->AddFile( path, 1 );
			LoadPak1( path.c_str(), false );
		}
		GetLine( &contentLine, &contentPos );
		path = contentLine;
		path.Replace( "/", "\\" );
		globalImages->ImageFromFile( path.c_str(), TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
		GetLine( &contentLine, &contentPos );
		idStr name;
		idStr number;
		ParseQuoted( &contentLine, name );
		ParseQuoted( &contentLine, number );
		vxLive::GetInstance()->AddMapEntry( name.c_str(), packMask, atoi( number.c_str() ) );
		if ( ven_UseBinPaks.GetBool() && atoi( number.c_str() ) > -1 ) {
			DWORD license = xenonCurrentContent->licenseMask;
			if ( !license ) {
				license = 0xFF;
			}
			xenonContentEnabled[atoi( number.c_str() )] = ( license & 2 ) != 0;
		}
		contentState = CONTENT_CLOSE;
		return false;
	} else if ( contentState == CONTENT_MAP ) {
		GetLine( &contentLine, &contentPos );
		idStr path;
		if ( ven_UseBinPaks.GetBool() ) {
			vxPakMap *map = new vxPakMap;
			map->name = contentLine;
			sprintf( file, "%s:\\%s.bPak0", contentRoot->c_str(), contentLine );
			map->AddFile( file, 0 );
			sprintf( file, "%s:\\%s.bPak1", contentRoot->c_str(), contentLine );
			map->AddFile( file, 1 );
			sprintf( file, "%s:\\%s.bPak2", contentRoot->c_str(), contentLine );
			map->AddFile( file, 2 );
			sprintf( file, "%s:\\%s.bPak3", contentRoot->c_str(), contentLine );
			map->AddFile( file, 3 );
			map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak0", 0 );
			map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak1", 1 );
			map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak2", 2 );
			map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak3", 3 );
			maps.Append( map );
			map = FindMap( "Loading" );
			sprintf( file, "%s:\\%sLD.bPak1", contentRoot->c_str(), contentLine );
			path = file;
			path.Replace( "/", "\\" );
			map->AddFile( path, 1 );
			map = FindMap( "FrontEnd" );
			sprintf( file, "%s:\\%sFE.bPak1", contentRoot->c_str(), contentLine );
			path = file;
			path.Replace( "/", "\\" );
			map->AddFile( path, 1 );
			LoadPak1( path.c_str(), false );
		}
		GetLine( &contentLine, &contentPos );
		path = contentLine;
		path.Replace( "/", "\\" );
		globalImages->ImageFromFile( path.c_str(), TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
		GetLine( &contentLine, &contentPos );
		idStr name;
		idStr number;
		ParseQuoted( &contentLine, name );
		ParseQuoted( &contentLine, number );
		vxLive::GetInstance()->AddMapEntry( name.c_str(), packMask, atoi( number.c_str() ) );
		contentState = CONTENT_CLOSE;
	} else if ( contentState == CONTENT_CLOSE ) {
		if ( contentText ) {
			delete[] contentText;
			contentText = NULL;
		}
		if ( contentRoot ) {
			delete contentRoot;
			contentRoot = NULL;
		}
		if ( !ven_UseBinPaks.GetBool() ) {
			sprintf( rootName, "content%02d", currentContent );
			XContentClose( rootName, NULL );
		}
		currentContent++;
		if ( currentContent < contentCount ) {
			contentState = CONTENT_OPEN;
			return false;
		} else {
			*mask = contentMask;
			contentState = CONTENT_IDLE;
			return true;
		}
	} else {
		common->Error( "*** Content enumeration has entered non-enumerated state. Memory bork?\n" );
		*mask = 0;
		contentState = CONTENT_IDLE;
		return true;
	}
	return false;
}

/*
===========
vxPak::ContentDevicesConnected
===========
*/
bool vxPak::ContentDevicesConnected( void ) {
	bool connected = true;
	for ( DWORD i = 0; i < contentCount; i++ ) {
		if ( XContentGetDeviceState( contents[i].DeviceID, NULL ) == ERROR_DEVICE_NOT_CONNECTED ) {
			connected = false;
			break;
		}
	}
	return connected;
}

/*
===========
vxPak::CloseFiles
===========
*/
void vxPak::CloseFiles( bool all ) {
	int i;

	for ( i = files0.Num() - 1; i >= 0; i-- ) {
		CVenomPakEntry *file = files0[i];
		if ( file != NULL ) {
			if ( all ) {
				bytes0 -= file->size;
				totalBytes -= file->size;
				delete file;
				files0.RemoveIndex( i );
				openCount--;
			} else if ( !file->keep ) {
				bytes0 -= file->size;
				totalBytes -= file->size;
				delete file;
				files0.RemoveIndex( i );
				openCount--;
			}
		}
	}
	for ( i = files1.Num() - 1; i >= 0; i-- ) {
		CVenomPakEntry *file = files1[i];
		if ( file != NULL ) {
			if ( all ) {
				bytes1 -= file->size;
				totalBytes -= file->size;
				delete file;
				files1.RemoveIndex( i );
				openCount--;
			} else if ( !file->keep ) {
				bytes1 -= file->size;
				totalBytes -= file->size;
				delete file;
				files1.RemoveIndex( i );
				openCount--;
			}
		}
	}
	for ( i = files2.Num() - 1; i >= 0; i-- ) {
		CVenomPakEntry *file = files2[i];
		if ( file != NULL ) {
			if ( all ) {
				bytes2 -= file->size;
				totalBytes -= file->size;
				delete file;
				files2.RemoveIndex( i );
				openCount--;
			} else if ( !file->keep ) {
				bytes2 -= file->size;
				totalBytes -= file->size;
				delete file;
				files2.RemoveIndex( i );
				openCount--;
			}
		}
	}
	for ( i = files3.Num() - 1; i >= 0; i-- ) {
		CVenomPakEntry *file = files3[i];
		if ( file != NULL ) {
			if ( all ) {
				bytes3 -= file->size;
				totalBytes -= file->size;
				delete file;
				files3.RemoveIndex( i );
				openCount--;
			} else if ( !file->keep ) {
				bytes3 -= file->size;
				totalBytes -= file->size;
				delete file;
				files3.RemoveIndex( i );
				openCount--;
			}
		}
	}
	files0.Condense();
	files1.Condense();
	files2.Condense();
	files3.Condense();
	unknown90 = 0;
	missingFiles.Empty();
	progress = 0.0f;
}

/*
===========
vxPak::OpenPakFile

Inlined in every caller. Only the attributes are used; the meaning of the three parameters before them and the names
are UNVERIFIED.
===========
*/
HANDLE vxPak::OpenPakFile( const char *path, DWORD access, DWORD share, DWORD disposition, DWORD attributes ) {	// 0x827BDF88
	return CreateFile( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, attributes, NULL );
}

/*
===========
vxPak::ReadInt
===========
*/
int vxPak::ReadInt( char **text ) {
	int value;
	memcpy( &value, *text, sizeof( value ) );
	*text += sizeof( value );
	return value;
}

/*
===========
vxPak::GetLine

Skips blank lines, then cuts the next line out of the text in place
===========
*/
void vxPak::GetLine( char **line, char **text ) {
	if ( **text == '\n' || **text == '\r' ) {
		(*text)++;
		GetLine( line, text );
		return;
	}
	*line = *text;
	while ( **text != '\n' && **text != '\r' ) {
		(*text)++;
	}
	**text = '\0';
	(*text)++;
}

/*
===========
vxPak::WideToStr

Retail never terminates the copy.
===========
*/
idStr vxPak::WideToStr( const WCHAR *wide ) {
	if ( wide != NULL ) {
		char buf[128];
		const WCHAR *p = wide;
		int i = 0;
		while ( *p != 0 && i < 128 ) {
			buf[i] = (char)*p++;
			i++;
		}
		idStr str = buf;
		return str;
	}
	return idStr();
}

/*
===========
vxPak::ParseQuoted

Cuts the next "quoted" string out of the text in place
===========
*/
void vxPak::ParseQuoted( char **text, idStr &out ) {
	char *end;

	while ( **text != '"' ) {
		(*text)++;
	}
	end = *text + 1;
	while ( *end != '"' ) {
		end++;
	}
	*end = '\0';
	out = *text + 1;
	*text = end + 1;
}

/*
===========
vxPak::ReadLine
===========
*/
idStr vxPak::ReadLine( char **text ) {
	idStr line;
	bool more = true;

	while ( more ) {
		char c;
		memcpy( &c, *text, sizeof( c ) );
		*text += sizeof( c );
		if ( c != '\n' ) {
			line += c;
		} else {
			more = false;
		}
	}
	return line;
}

/*
===========
vxPak::ReadLineInt
===========
*/
int vxPak::ReadLineInt( char **text ) {
	int value;
	idStr str;

	str = ReadLine( text );
	sscanf( str.c_str(), "%i", &value );
	return value;
}

/*
===========
vxPak::FindMap
===========
*/
vxPakMap *vxPak::FindMap( const idStr &name ) {
	for ( int i = 0; i < maps.Num(); i++ ) {
		vxPakMap *map = maps[i];
		if ( map->NameStartsWith( name.c_str() ) ) {
			return maps[i];
		}
	}
	return NULL;
}

/*
===========
vxPak::IsNewFile
===========
*/
bool vxPak::IsNewFile( CVenomPakEntry *file ) {
	int i;

	if ( file != NULL ) {
		switch ( file->category ) {
			case 0:
				for ( i = 0; i < files0.Num(); i++ ) {
					CVenomPakEntry *existing = files0[i];
					if ( existing->name == file->name ) {
						existing->unknown38 += file->unknown38;
						return false;
					}
				}
				return true;
			case 1:
				for ( i = 0; i < files1.Num(); i++ ) {
					CVenomPakEntry *existing = files1[i];
					if ( existing->name == file->name ) {
						existing->unknown38 += file->unknown38;
						return false;
					}
				}
				return true;
			case 2:
				for ( i = 0; i < files2.Num(); i++ ) {
					CVenomPakEntry *existing = files2[i];
					if ( existing->name == file->name ) {
						existing->unknown38 += file->unknown38;
						return false;
					}
				}
				return true;
			case 3:
				for ( i = 0; i < files3.Num(); i++ ) {
					CVenomPakEntry *existing = files3[i];
					if ( existing->name == file->name ) {
						existing->unknown38 += file->unknown38;
						return false;
					}
				}
				return true;
		}
	}
	return false;
}

/*
===========
vxPak::CloseFile

The cases fall through in retail, so the search goes on into the later sets.
===========
*/
bool vxPak::CloseFile( CVenomPakEntry *file ) {
	CVenomPakEntry * existing;

	switch ( file->category ) {
		case 0:
			for ( int i = files0.Num() - 1; i >= 0; i-- ) {
				existing = files0[i];
				if ( existing->name == file->name ) {
					const int &size = file->size;
					bytes0 -= size;
					totalBytes -= size;
					openCount--;
					files0.RemoveIndex( i );
					delete existing;
					return true;
				}
			}
		case 1:
			for ( int i = files1.Num() - 1; i >= 0; i-- ) {
				existing = files1[i];
				if ( existing->name == file->name ) {
					const int &size = file->size;
					bytes1 -= size;
					totalBytes -= size;
					openCount--;
					files1.RemoveIndex( i );
					delete existing;
					return true;
				}
			}
		case 2:
			for ( int i = files2.Num() - 1; i >= 0; i-- ) {
				existing = files2[i];
				if ( existing->name == file->name ) {
					const int &size = file->size;
					bytes2 -= size;
					totalBytes -= size;
					openCount--;
					files2.RemoveIndex( i );
					delete existing;
					return true;
				}
			}
		case 3:
			for ( int i = files3.Num() - 1; i >= 0; i-- ) {
				existing = files3[i];
				if ( existing->name == file->name ) {
					const int &size = file->size;
					bytes3 -= size;
					totalBytes -= size;
					openCount--;
					files3.RemoveIndex( i );
					delete existing;
					return true;
				}
			}
	}
	return false;
}

/*
===========
vxPak::GetFileCategory

Which BPak a file goes in: 1 textures, 2 models and collision, 3 sound, 0 the rest
===========
*/
int vxPak::GetFileCategory( const char *file ) {
	idStr name = file;

	name.ToLower();
	if ( name.Find( ".tga" ) != -1 ) {
		return 1;
	}
	if ( name.Find( ".dds" ) != -1 ) {
		return 1;
	}
	if ( name.Find( ".gbg" ) != -1 ) {
		return 1;
	}
	if ( name.Find( ".lwo" ) != -1 ) {
		return 2;
	}
	if ( name.Find( ".ase" ) != -1 ) {
		return 2;
	}
	if ( name.Find( ".md5mesh" ) != -1 ) {
		return 2;
	}
	if ( name.Find( ".md5anim" ) != -1 ) {
		return 2;
	}
	if ( name.Find( ".ppm" ) != -1 ) {
		return 2;
	}
	if ( name.Find( ".skin" ) != -1 ) {
		return 2;
	}
	if ( name.Find( ".prt" ) != -1 ) {
		return 2;
	}
	if ( name.Find( ".beam" ) != -1 ) {
		return 2;
	}
	if ( name.Find( ".cm" ) != -1 ) {
		return 2;
	}
	if ( name.Find( ".wav" ) != -1 ) {
		return 3;
	}
	if ( name.Find( ".xma" ) != -1 ) {
		return 3;
	}
	if ( name.Find( ".ogg" ) != -1 ) {
		return 3;
	}
	if ( name.Find( ".sndshd" ) != -1 ) {
		return 3;
	}
	if ( name.Find( ".sdat" ) != -1 ) {
		return 3;
	}
	return 0;
}

/*
===========
vxPak::AddFile
===========
*/
bool vxPak::AddFile( CVenomPakEntry *file, bool loaded ) {
	if ( !loaded ) {
		file->category = GetFileCategory( file->name.c_str() );
		file->unknown38 = 1;
		if ( OpenFileSize( file ) == -1 ) {
			if ( missingFiles.Find( file->name.c_str(), false ) == -1 ) {
				missingFiles += file->name;
				missingFiles += "\n";
			}
			return false;
		}
	}
	bool isNew = IsNewFile( file );
	if ( isNew ) {
		switch ( file->category ) {
			case 0:
				files0.Append( file );
				openCount++;
				if ( !loaded ) {
					file->offset = bytes0;
				}
				totalBytes += file->size;
				bytes0 += file->size;
				return true;
			case 1:
				files1.Append( file );
				openCount++;
				if ( !loaded ) {
					file->offset = bytes1;
				}
				bytes1 += file->size;
				totalBytes += file->size;
				return true;
			case 2:
				files2.Append( file );
				openCount++;
				if ( !loaded ) {
					file->offset = bytes2;
				}
				bytes2 += file->size;
				totalBytes += file->size;
				return true;
			case 3:
				files3.Append( file );
				openCount++;
				if ( !loaded ) {
					file->offset = bytes3;
				}
				bytes3 += file->size;
				totalBytes += file->size;
				return true;
		}
	}
	return false;
}

/*
===========
vxPak::GetRelativePath
===========
*/
idStr vxPak::GetRelativePath( CVenomPakEntry *file ) {
	idStr path;
	idStr name;
	idStr base = fileSystem->VenomBasePath();

	base += "Base\\";
	name = file->name;
	if ( file->category == 1 ) {
		if ( name.Find( ".tga", false ) == -1 ) {
			// skip the dds\ folder and name the source image
			path = name.c_str() + base.Length() + 4;
			path[path.Length() - 1] = 'a';
			path[path.Length() - 2] = 'g';
			path[path.Length() - 3] = 't';
		} else {
			path = name.c_str() + base.Length();
		}
	} else {
		path = name.c_str() + base.Length();
	}
	return path;
}

/*
===========
vxPak::GetFullPath
===========
*/
idStr vxPak::GetFullPath( const char *file ) {
	idStr path = file;

	if ( path.Find( "\\base", false ) == -1 ) {
		path = fileSystem->VenomBasePath();
		path += "base\\";
		path += file;
	}
	if ( path.Find( "/" ) != -1 ) {
		path.Replace( "/", "\\" );
	}
	path.ToLower();
	return path;
}

/*
===========
vxPak::LoadPak3
===========
*/
bool vxPak::LoadPak3( const char *path, bool unused ) {
	HANDLE handle = OpenPakFile( path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, fileAttributes );
	if ( handle == INVALID_HANDLE_VALUE ) {
		return false;
	}
	DWORD size = GetFileSize( handle, NULL );
	idStr unused1;
	idStr header;
	idStr unused2;
	byte *data = new byte[size];
	char *text = (char *)data;
	DWORD bytesRead;
	if ( !ReadFile( handle, data, size, &bytesRead, NULL ) ) {
		return false;
	}
	CloseHandle( handle );
	header = ReadLine( &text );
	if ( header == "VENOMBINPAK1.0" && size == bytesRead ) {
		byte *fileData = data + ReadInt( &text );
		int count = ReadInt( &text );
		ReadInt( &text );
		for ( int i = 0; i < count; i++ ) {
			CVenomPakEntry *file = new CVenomPakEntry;
			file->category = 3;
			file->SetName( ReadLine( &text ), false );
			file->size = ReadLineInt( &text );
			file->offset = ReadLineInt( &text );
			file->unknown38 = ReadLineInt( &text );
			file->CopyData( fileData, file->size );
			if ( !AddFile( file, true ) ) {
				delete file;
			}
		}
		delete[] data;
		return true;
	}
	return false;
}

/*
===========
vxPak::LoadPak1
===========
*/
bool vxPak::LoadPak1( const char *path, bool unused ) {
	HANDLE handle = OpenPakFile( path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, fileAttributes );
	if ( handle == INVALID_HANDLE_VALUE ) {
		return false;
	}
	DWORD size = GetFileSize( handle, NULL );
	idStr unused1;
	idStr header;
	idStr unused2;
	byte *data = new byte[size];
	char *text = (char *)data;
	DWORD bytesRead;
	if ( !ReadFile( handle, data, size, &bytesRead, NULL ) ) {
		return false;
	}
	CloseHandle( handle );
	header = ReadLine( &text );
	if ( header == "VENOMBINPAK1.0" && size == bytesRead ) {
		byte *fileData = data + ReadInt( &text );
		int count = ReadInt( &text );
		ReadInt( &text );
		for ( int i = 0; i < count; i++ ) {
			CVenomPakEntry *file = new CVenomPakEntry;
			file->category = 1;
			file->SetName( ReadLine( &text ), false );
			file->size = ReadLineInt( &text );
			file->offset = ReadLineInt( &text );
			file->unknown38 = ReadLineInt( &text );
			file->CopyData( fileData, file->size );
			if ( !AddFile( file, true ) ) {
				delete file;
			}
		}
		delete[] data;
		return true;
	}
	return false;
}

/*
===========
vxPak::LoadPak0
===========
*/
bool vxPak::LoadPak0( const char *path, bool unused ) {
	HANDLE handle = OpenPakFile( path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, fileAttributes );
	if ( handle == INVALID_HANDLE_VALUE ) {
		return false;
	}
	DWORD size = GetFileSize( handle, NULL );
	idStr unused1;
	idStr header;
	idStr unused2;
	byte *data = new byte[size];
	char *text = (char *)data;
	DWORD bytesRead;
	if ( !ReadFile( handle, data, size, &bytesRead, NULL ) ) {
		return false;
	}
	CloseHandle( handle );
	header = ReadLine( &text );
	if ( header == "VENOMBINPAK1.0" && size == bytesRead ) {
		idStr unused3;
		byte *fileData = data + ReadInt( &text );
		int count = ReadInt( &text );
		ReadInt( &text );
		for ( int i = 0; i < count; i++ ) {
			CVenomPakEntry *file = new CVenomPakEntry;
			file->category = 0;
			file->SetName( ReadLine( &text ), false );
			file->size = ReadLineInt( &text );
			file->offset = ReadLineInt( &text );
			file->unknown38 = ReadLineInt( &text );
			file->CopyData( fileData, file->size );
			if ( !AddFile( file, true ) ) {
				delete file;
			}
		}
		delete[] data;
		return true;
	}
	return false;
}

/*
===========
vxPak::LoadPak2
===========
*/
bool vxPak::LoadPak2( const char *path, bool unused ) {
	HANDLE handle = OpenPakFile( path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, fileAttributes );
	if ( handle == INVALID_HANDLE_VALUE ) {
		return false;
	}
	DWORD size = GetFileSize( handle, NULL );
	idStr unused1;
	idStr header;
	idStr unused2;
	byte *data = new byte[size];
	char *text = (char *)data;
	DWORD bytesRead;
	if ( !ReadFile( handle, data, size, &bytesRead, NULL ) ) {
		return false;
	}
	CloseHandle( handle );
	header = ReadLine( &text );
	if ( header == "VENOMBINPAK1.0" && size == bytesRead ) {
		byte *fileData = data + ReadInt( &text );
		int count = ReadInt( &text );
		ReadInt( &text );
		for ( int i = 0; i < count; i++ ) {
			CVenomPakEntry *file = new CVenomPakEntry;
			file->category = 2;
			file->SetName( ReadLine( &text ), false );
			file->size = ReadLineInt( &text );
			file->offset = ReadLineInt( &text );
			file->unknown38 = ReadLineInt( &text );
			file->CopyData( fileData, file->size );
			if ( !AddFile( file, true ) ) {
				delete file;
			}
			PrecacheImage( file );
		}
		delete[] data;
		return true;
	}
	return false;
}

/*
===========
vxPak::ReadSingleFile

Reads one entry out of a .BPak file without opening the whole pak: the index
is searched for the name, then only that entry's data is read. The 27 byte
header is the "VENOMBINPAK1.0" line and three ints (index size, file count,
unused).
===========
*/
findFile_t vxPak::ReadSingleFile( CVenomPakEntry **out, const char *pakPath, const char *file, int category, bool unused ) {
	if ( !ven_AllowPakSingleFileReads.GetBool() ) {
		*out = NULL;
		return FIND_NO;
	}
	HANDLE handle = OpenPakFile( pakPath, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, fileAttributes );
	if ( handle != INVALID_HANDLE_VALUE ) {
		idStr unused1;
		idStr header;
		idStr unused2;
		const idStr &name = idStr( file );
		DWORD bytesRead;
		byte *data = new byte[27];
		char *text = (char *)data;
		if ( !ReadFile( handle, data, 27, &bytesRead, NULL ) ) {
			CloseHandle( handle );
			*out = NULL;
			return FIND_NO;
		}
		header = ReadLine( &text );
		if ( header == "VENOMBINPAK1.0" && bytesRead == 27 ) {
			idStr unused3;
			int indexSize = ReadInt( &text );
			int count = ReadInt( &text );
			delete[] data;
			data = new byte[indexSize];
			if ( ReadFile( handle, data, indexSize, &bytesRead, NULL ) && bytesRead == indexSize ) {
				text = (char *)data;
				for ( int i = 0; i < count; i++ ) {
					idStr entry = ReadLine( &text );
					if ( entry.Find( name, false ) != -1 ) {
						CVenomPakEntry *pakFile = new CVenomPakEntry;
						pakFile->category = category;
						pakFile->SetName( entry, false );
						pakFile->size = ReadLineInt( &text );
						pakFile->offset = ReadLineInt( &text );
						pakFile->unknown38 = ReadLineInt( &text );
						int start = pakFile->offset;
						DWORD offset = start + indexSize;
						pakFile->offset = 0;
						if ( SetFilePointer( handle, offset, NULL, FILE_BEGIN ) != offset ) {
							CloseHandle( handle );
							delete[] data;
							*out = NULL;
							return FIND_NO;
						}
						delete[] data;
						int size = pakFile->size;
						data = new byte[size];
						if ( ReadFile( handle, data, size, &bytesRead, NULL ) && bytesRead == size ) {
							pakFile->CopyData( data, size );
							AddFile( pakFile, true );
							delete[] data;
							CloseHandle( handle );
							*out = pakFile;
							return FIND_YES;
						}
						delete pakFile;
						*out = NULL;
						return FIND_NO;
					}
					ReadLineInt( &text );
					ReadLineInt( &text );
					ReadLineInt( &text );
				}
				CloseHandle( handle );
				delete[] data;
				*out = NULL;
				return FIND_NO;
			}
			CloseHandle( handle );
			delete[] data;
			*out = NULL;
			return FIND_NO;
		}
		CloseHandle( handle );
		delete[] data;
	}
	*out = NULL;
	return FIND_NO;
}

/*
===========
vxPak::FindFile
===========
*/
findFile_t vxPak::FindFile( CVenomPakEntry **out, const char *file, bool unused ) {
	CVenomPakEntry * existing;
	int i;
	int category = GetFileCategory( file );
	idStr path = GetFullPath( file );

	switch ( category ) {
		case 0:
			for ( i = 0; i < files0.Num(); i++ ) {
				existing = files0[i];
				if ( existing != NULL && existing->name == path ) {
					*out = existing;
					return FIND_YES;
				}
			}
			if ( ven_AllowPakSingleFileReads.GetBool() ) {
				if ( path.Find( ".gui", false ) != -1 || path.Find( ".guifragment" ) == -1 ) {
					return ReadSingleFile( out, "d:\\base\\paks\\guis.bpak0", path.c_str(), 0, false );
				}
			}
			break;
		case 1:
			for ( i = 0; i < files1.Num(); i++ ) {
				existing = files1[i];
				if ( existing != NULL && existing->name == path ) {
					*out = existing;
					return FIND_YES;
				}
			}
			if ( ven_AllowPakSingleFileReads.GetBool() ) {
				if ( path.Find( "guis\\assets\\menu\\", false ) != -1 ||
					path.Find( "guis\\assets\\loading\\", false ) != -1 ||
					path.Find( "assets\\hawk4\\", false ) != -1 ||
					path.Find( "assets\\hawk4\\credits\\", false ) != -1 ||
					path.Find( "guis\\assets\\hawk4\\levelshots\\", false ) != -1 ||
					path.Find( "guis\\assets\\hawk4\\loading\\", false ) != -1 ||
					path.Find( "guis\\assets\\hawk4\\info_graphics\\", false ) != -1 ||
					path.Find( "guis\\assets\\hawk4\\concept\\", false ) != -1 ||
					path.Find( "textures\\interface\\", false ) != -1 ) {
					return ReadSingleFile( out, "d:\\base\\paks\\FrontEndIndividual.bpak1", path.c_str(), 1, false );
				}
			}
			break;
		case 2:
			for ( i = 0; i < files2.Num(); i++ ) {
				existing = files2[i];
				if ( existing != NULL && existing->name == path ) {
					*out = existing;
					return FIND_YES;
				}
			}
			break;
		case 3:
			for ( i = 0; i < files3.Num(); i++ ) {
				existing = files3[i];
				if ( existing != NULL && existing->name == path ) {
					*out = existing;
					return FIND_YES;
				}
			}
			if ( ven_AllowPakSingleFileReads.GetBool() ) {
				if ( path.Find( "sound\\music\\maploads", false ) != -1 || path.Find( "sound\\guis\\hawk4", false ) != -1 ) {
					return ReadSingleFile( out, "d:\\base\\paks\\FrontEndIndividual.bpak3", path.c_str(), 3, false );
				}
			}
			break;
	}
	*out = NULL;
	return FIND_NO;
}

/*
===========
vxPak::ListFiles

Names of the open pak entries under a directory with an extension, for
idFileSystemLocal::ListOSFiles.
===========
*/
int vxPak::ListFiles( const char *directory, const char *extension, idStrList &list ) {
	int i;

	for ( i = 0; i < files0.Num(); i++ ) {
		CVenomPakEntry *file = files0[i];
		if ( file->name.Find( extension, false ) != -1 && file->name.Find( directory, false ) != -1 ) {
			list.Append( file->GetFileName() );
		}
	}
	for ( i = 0; i < files1.Num(); i++ ) {
		CVenomPakEntry *file = files1[i];
		if ( file->name.Find( extension, false ) != -1 && file->name.Find( directory, false ) != -1 ) {
			list.Append( file->GetFileName() );
		}
	}
	for ( i = 0; i < files2.Num(); i++ ) {
		CVenomPakEntry *file = files2[i];
		if ( file->name.Find( extension, false ) != -1 && file->name.Find( directory, false ) != -1 ) {
			list.Append( file->GetFileName() );
		}
	}
	for ( i = 0; i < files3.Num(); i++ ) {
		CVenomPakEntry *file = files3[i];
		if ( file->name.Find( extension, false ) != -1 && file->name.Find( directory, false ) != -1 ) {
			list.Append( file->GetFileName() );
		}
	}
	return list.Num();
}

/*
===========
vxPak::PrecacheImage
===========
*/
bool vxPak::PrecacheImage( CVenomPakEntry *file ) {
	if ( file->category == 1 ) {
		idStr ext;
		idStr name = file->name;

		name.ExtractFileExtension( ext );
		if ( ext == "tga" || ext == "dds" || ext == "gbg" ) {
			const CVenomPakTextureEntry *parms = static_cast<const CVenomPakTextureEntry *>( file );
			idStr path = GetRelativePath( file );
			imageManager.ImageFromFile( path.c_str(), (textureFilter_t)parms->filter, parms->allowDownSize, (textureRepeat_t)parms->repeat,
										(textureDepth_t)parms->depth, parms->highRes, (cubeFiles_t)parms->cubeMap );
			return true;
		}
	}
	return false;
}

/*
===========
vxPak::OpenFileSize

Retail never closes the handle.
===========
*/
int vxPak::OpenFileSize( CVenomPakEntry *file ) {
	const char *path = file->name.c_str();
	HANDLE handle = OpenPakFile( path, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, fileAttributes );
	if ( handle != INVALID_HANDLE_VALUE ) {
		file->size = GetFileSize( handle, NULL );
		return file->size;
	}
	return -1;
}

/*
===========
vxPak::MarkAllFiles
===========
*/
void vxPak::MarkAllFiles( bool keep ) {
	CVenomPakEntry * file;
	for ( int i = 0; i < files0.Num(); i++ ) {
		file = files0[i];
		if ( file ) {
			file->keep = keep;
		}
	}
	for ( int i = 0; i < files1.Num(); i++ ) {
		file = files1[i];
		if ( file ) {
			file->keep = keep;
		}
	}
	for ( int i = 0; i < files2.Num(); i++ ) {
		file = files2[i];
		if ( file ) {
			file->keep = keep;
		}
	}
	for ( int i = 0; i < files3.Num(); i++ ) {
		file = files3[i];
		if ( file ) {
			file->keep = keep;
		}
	}
}

/*
===========
vxPak::BuildMapList

The maps on the disc and the pak files each one loads
===========
*/
bool vxPak::BuildMapList( void ) {
	for ( int i = maps.Num() - 1; i >= 0; i-- ) {
		vxPakMap *p = maps[i];
		if ( p != NULL ) {
			delete p;
			maps.RemoveIndex( i );
		}
	}
	unknownE0 = 100;

	{
		vxPakMap *map = new vxPakMap;
		map->name = "FrontEnd";
		map->AddFile( "d:\\base\\paks\\FrontEnd.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\FrontEnd.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\FrontEnd.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\FrontEnd.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "Loading";
		map->AddFile( "d:\\base\\paks\\LoadingKit.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\LoadingKit.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "RoadHouse";
		map->AddFile( "d:\\base\\paks\\RoadHouse.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\RoadHouse.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\RoadHouse.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\RoadHouse.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "Feedingtowera";
		map->AddFile( "d:\\base\\paks\\Feedingtowera.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Feedingtowera.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Feedingtowera.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Feedingtowera.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "Feedingtowerb";
		map->AddFile( "d:\\base\\paks\\Feedingtowerb.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Feedingtowerb.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Feedingtowerb.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Feedingtowerb.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "lotaa";
		map->AddFile( "d:\\base\\paks\\lotaa.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\lotaa.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\lotaa.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\lotaa.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "Feedingtowerc";
		map->AddFile( "d:\\base\\paks\\Feedingtowerc.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Feedingtowerc.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Feedingtowerc.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Feedingtowerc.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "Feedingtowerd";
		map->AddFile( "d:\\base\\paks\\Feedingtowerd.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Feedingtowerd.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Feedingtowerd.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Feedingtowerd.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "Salvage";
		map->AddFile( "d:\\base\\paks\\Salvage.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Salvage.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Salvage.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Salvage.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "SalvageBoss";
		map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "SalvageBoss";
		map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "lotab";
		map->AddFile( "d:\\base\\paks\\lotab.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\lotab.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\lotab.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\lotab.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "shuttlea";
		map->AddFile( "d:\\base\\paks\\shuttlea.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\shuttlea.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\shuttlea.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\shuttlea.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "shuttleb";
		map->AddFile( "d:\\base\\paks\\shuttleb.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\shuttleb.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\shuttleb.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\shuttleb.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "BiolabsA";
		map->AddFile( "d:\\base\\paks\\BiolabsA.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\BiolabsA.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\BiolabsA.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\BiolabsA.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "BiolabsB";
		map->AddFile( "d:\\base\\paks\\BiolabsB.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\BiolabsB.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\BiolabsB.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\BiolabsB.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "SuperPortal";
		map->AddFile( "d:\\base\\paks\\SuperPortal.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\SuperPortal.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\SuperPortal.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\SuperPortal.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "Harvestera";
		map->AddFile( "d:\\base\\paks\\Harvestera.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Harvestera.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Harvestera.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Harvestera.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "Harvesterb";
		map->AddFile( "d:\\base\\paks\\Harvesterb.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Harvesterb.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Harvesterb.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Harvesterb.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "SpindleA";
		map->AddFile( "d:\\base\\paks\\SpindleA.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\SpindleA.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\SpindleA.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\SpindleA.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "SpindleB";
		map->AddFile( "d:\\base\\paks\\SpindleB.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\SpindleB.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\SpindleB.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\SpindleB.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "GirlfriendX";
		map->AddFile( "d:\\base\\paks\\GirlfriendX.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\GirlfriendX.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\GirlfriendX.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\GirlfriendX.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "Lotad";
		map->AddFile( "d:\\base\\paks\\Lotad.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Lotad.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Lotad.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Lotad.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "KeeperFortress";
		map->AddFile( "d:\\base\\paks\\KeeperFortress.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\KeeperFortress.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\KeeperFortress.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\KeeperFortress.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "SphereBrain";
		map->AddFile( "d:\\base\\paks\\SphereBrain.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\SphereBrain.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\SphereBrain.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\SphereBrain.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "DMEscher";
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmescher.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmescher.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmescher.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmescher.bPak3", 3 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "DMEscher2";
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmescher2.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmescher2.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmescher2.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmescher2.bPak3", 3 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "dmroadhouse";
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmroadhouse.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmroadhouse.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmroadhouse.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmroadhouse.bPak3", 3 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "dmsalvagewalk";
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmsalvagewalk.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmsalvagewalk.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmsalvagewalk.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmsalvagewalk.bPak3", 3 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "dmshuttle1";
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmshuttle1.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmshuttle1.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmshuttle1.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmshuttle1.bPak3", 3 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "dmshuttle2";
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmshuttle2.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmshuttle2.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmshuttle2.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmshuttle2.bPak3", 3 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "dmsphere";
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmsphere.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmsphere.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmsphere.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmsphere.bPak3", 3 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "dmwallwalk2";
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmwallwalk2.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmwallwalk2.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmwallwalk2.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\dmwallwalk2.bPak3", 3 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak0", 0 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak1", 1 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak2", 2 );
		map->AddFile( "d:\\base\\paks\\Multiplayer\\MPCommon.bPak3", 3 );
		maps.Append( map );
	}
	{
		vxPakMap *map = new vxPakMap;
		map->name = "ContentChars";
		maps.Append( map );
	}

	return true;
}
