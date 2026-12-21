/*
===============================================================================

	Venom's pak loader. See vxPak.h.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxPak.h"
#include "../renderer/tr_local.h"

extern idImageManager	imageManager;

/*
===========
vxPak::vxPak
===========
*/
vxPak::vxPak( void ) {
	for ( int i = 0; i < 4; i++ ) {
		sets[i].bytes = 0;
	}
	unknown60 = 0;
	unknown78 = 0;
	unknown80 = 0;
	openCount = 0;
	totalBytes = 0;
	unknown90 = 0;
	progress = 0.0f;
	fileAttributes = FILE_ATTRIBUTE_NORMAL;
	unknownE0 = 0;
	for ( int i = 0; i < 4; i++ ) {
		sets[i].files.Clear();
	}
	maps.Clear();
	unknownF4 = false;
}

/*
===========
vxPak::OpenLoadingPak

The loading screen's pak, when binary paks are in use
===========
*/
int vxPak::OpenLoadingPak( void ) {
	if ( ven_UseBinPaks.GetBool() ) {
		CloseFiles( false );
		return Open( "game/Loading" );
	}
	return 0;
}

/*
===========
vxPakFile::vxPakFile
===========
*/
vxPakFile::vxPakFile( void ) : unknown04( false ) {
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
vxPakFile::~vxPakFile
===========
*/
vxPakFile::~vxPakFile( void ) {
	size = 0;
	offset = 0;
	FreeBuffer();
}

/*
===========
vxPakFile::FreeBuffer
===========
*/
void vxPakFile::FreeBuffer( void ) {
	if ( buffer != NULL ) {
		delete[] buffer;
	}
	buffer = NULL;
}

/*
===========
vxPakFile::CopyData
===========
*/
bool vxPakFile::CopyData( const byte *data, int length ) {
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
vxPakFile::SetPath
===========
*/
void vxPakFile::SetPath( const char *file ) {
	name = fileSystem->VenomBasePath();
	name += "base\\";
	name += file;
	name.ToLower();
	if ( name.Find( "/" ) != -1 ) {
		name.Replace( "/", "\\" );
	}
}

/*
===========
vxPakFile::SetName
===========
*/
void vxPakFile::SetName( const idStr &file, bool unused ) {
	name = file;
	name.ToLower();
	if ( name.Find( "/" ) != -1 ) {
		name.Replace( "/", "\\" );
	}
}

/*
===========
vxPakFile::GetFileName
===========
*/
idStr vxPakFile::GetFileName( void ) {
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
	for ( int i = 0; i < VX_PAK_CATEGORIES + 1; i++ ) {
		numFiles[i] = 0;
	}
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
int vxPakMap::NameStartsWith( const char *text ) const {
	return name.Find( text, false ) == 0;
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
		files[cat][numFiles[cat]] = idStr( file );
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
	if ( cat < VX_PAK_CATEGORIES && numFiles[cat] < VX_PAK_MAX_CATEGORY_FILES ) {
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
	for ( i = table.Num() - 1; i >= 0; i-- ) {
		vxPakEntry *p = table[i];
		if ( p != NULL ) {
			delete p;
			table.RemoveIndex( i );
		}
	}
	for ( i = maps.Num() - 1; i >= 0; i-- ) {
		vxPakMap *p = maps[i];
		if ( p != NULL ) {
			delete p;
			maps.RemoveIndex( i );
		}
	}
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

	for ( i = sets[0].files.Num() - 1; i >= 0; i-- ) {
		vxPakFile *file = sets[0].files[i];
		if ( file != NULL ) {
			if ( all ) {
				sets[0].bytes -= file->size;
				totalBytes -= file->size;
				delete file;
				sets[0].files.RemoveIndex( i );
				openCount--;
			} else if ( !file->keep ) {
				sets[0].bytes -= file->size;
				totalBytes -= file->size;
				delete file;
				sets[0].files.RemoveIndex( i );
				openCount--;
			}
		}
	}
	for ( i = sets[1].files.Num() - 1; i >= 0; i-- ) {
		vxPakFile *file = sets[1].files[i];
		if ( file != NULL ) {
			if ( all ) {
				sets[1].bytes -= file->size;
				totalBytes -= file->size;
				delete file;
				sets[1].files.RemoveIndex( i );
				openCount--;
			} else if ( !file->keep ) {
				sets[1].bytes -= file->size;
				totalBytes -= file->size;
				delete file;
				sets[1].files.RemoveIndex( i );
				openCount--;
			}
		}
	}
	for ( i = sets[2].files.Num() - 1; i >= 0; i-- ) {
		vxPakFile *file = sets[2].files[i];
		if ( file != NULL ) {
			if ( all ) {
				sets[2].bytes -= file->size;
				totalBytes -= file->size;
				delete file;
				sets[2].files.RemoveIndex( i );
				openCount--;
			} else if ( !file->keep ) {
				sets[2].bytes -= file->size;
				totalBytes -= file->size;
				delete file;
				sets[2].files.RemoveIndex( i );
				openCount--;
			}
		}
	}
	for ( i = sets[3].files.Num() - 1; i >= 0; i-- ) {
		vxPakFile *file = sets[3].files[i];
		if ( file != NULL ) {
			if ( all ) {
				sets[3].bytes -= file->size;
				totalBytes -= file->size;
				delete file;
				sets[3].files.RemoveIndex( i );
				openCount--;
			} else if ( !file->keep ) {
				sets[3].bytes -= file->size;
				totalBytes -= file->size;
				delete file;
				sets[3].files.RemoveIndex( i );
				openCount--;
			}
		}
	}
	sets[0].files.Condense();
	sets[1].files.Condense();
	sets[2].files.Condense();
	sets[3].files.Condense();
	unknown90 = 0;
	missingFiles.Empty();
	progress = 0.0f;
}

/*
===========
vxPak::ReadInt
===========
*/
int vxPak::ReadInt( char **text ) {
	return *( *(int **)text )++;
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
		int i = 0;
		while ( *wide != 0 && i < 128 ) {
			buf[i++] = (char)*wide++;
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
		char c = *(*text)++;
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
		bool found = ( maps[i]->name.Find( name.c_str(), false ) == 0 );
		if ( found ) {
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
bool vxPak::IsNewFile( vxPakFile *file ) {
	int i;

	if ( file != NULL ) {
		switch ( file->category ) {
			case 0:
				for ( i = 0; i < sets[0].files.Num(); i++ ) {
					vxPakFile *existing = sets[0].files[i];
					if ( existing->name == file->name ) {
						existing->unknown38 += file->unknown38;
						return false;
					}
				}
				return true;
			case 1:
				for ( i = 0; i < sets[1].files.Num(); i++ ) {
					vxPakFile *existing = sets[1].files[i];
					if ( existing->name == file->name ) {
						existing->unknown38 += file->unknown38;
						return false;
					}
				}
				return true;
			case 2:
				for ( i = 0; i < sets[2].files.Num(); i++ ) {
					vxPakFile *existing = sets[2].files[i];
					if ( existing->name == file->name ) {
						existing->unknown38 += file->unknown38;
						return false;
					}
				}
				return true;
			case 3:
				for ( i = 0; i < sets[3].files.Num(); i++ ) {
					vxPakFile *existing = sets[3].files[i];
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
bool vxPak::CloseFile( vxPakFile *file ) {
	int i;

	switch ( file->category ) {
		case 0:
			for ( i = sets[0].files.Num() - 1; i >= 0; i-- ) {
				vxPakFile *existing = sets[0].files[i];
				if ( existing->name == file->name ) {
					sets[0].bytes -= file->size;
					totalBytes -= file->size;
					openCount--;
					sets[0].files.RemoveIndex( i );
					delete existing;
					return true;
				}
			}
		case 1:
			for ( i = sets[1].files.Num() - 1; i >= 0; i-- ) {
				vxPakFile *existing = sets[1].files[i];
				if ( existing->name == file->name ) {
					sets[1].bytes -= file->size;
					totalBytes -= file->size;
					openCount--;
					sets[1].files.RemoveIndex( i );
					delete existing;
					return true;
				}
			}
		case 2:
			for ( i = sets[2].files.Num() - 1; i >= 0; i-- ) {
				vxPakFile *existing = sets[2].files[i];
				if ( existing->name == file->name ) {
					sets[2].bytes -= file->size;
					totalBytes -= file->size;
					openCount--;
					sets[2].files.RemoveIndex( i );
					delete existing;
					return true;
				}
			}
		case 3:
			for ( i = sets[3].files.Num() - 1; i >= 0; i-- ) {
				vxPakFile *existing = sets[3].files[i];
				if ( existing->name == file->name ) {
					sets[3].bytes -= file->size;
					totalBytes -= file->size;
					openCount--;
					sets[3].files.RemoveIndex( i );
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
bool vxPak::AddFile( vxPakFile *file, bool loaded ) {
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
	if ( IsNewFile( file ) ) {
		switch ( file->category ) {
			case 0:
				sets[0].files.Append( file );
				openCount++;
				if ( !loaded ) {
					file->offset = sets[0].bytes;
				}
				totalBytes += file->size;
				sets[0].bytes += file->size;
				return true;
			case 1:
				sets[1].files.Append( file );
				openCount++;
				if ( !loaded ) {
					file->offset = sets[1].bytes;
				}
				totalBytes += file->size;
				sets[1].bytes += file->size;
				return true;
			case 2:
				sets[2].files.Append( file );
				openCount++;
				if ( !loaded ) {
					file->offset = sets[2].bytes;
				}
				totalBytes += file->size;
				sets[2].bytes += file->size;
				return true;
			case 3:
				sets[3].files.Append( file );
				openCount++;
				if ( !loaded ) {
					file->offset = sets[3].bytes;
				}
				totalBytes += file->size;
				sets[3].bytes += file->size;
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
idStr vxPak::GetRelativePath( vxPakFile *file ) {
	idStr path;
	idStr name;
	idStr base = fileSystem->VenomBasePath();

	base += "Base\\";
	name = file->name;
	if ( file->category == 1 && name.Find( ".tga", false ) == -1 ) {
		// skip the dds\ folder and name the source image
		path = name.c_str() + base.Length() + 4;
		path[path.Length() - 1] = 'a';
		path[path.Length() - 2] = 'g';
		path[path.Length() - 3] = 't';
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
bool vxPak::LoadPak3( const char *path ) {
	HANDLE handle = CreateFile( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, fileAttributes, NULL );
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
		text += 4;
		for ( int i = 0; i < count; i++ ) {
			vxPakFile *file = new vxPakFile;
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
bool vxPak::LoadPak1( const char *path ) {
	HANDLE handle = CreateFile( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, fileAttributes, NULL );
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
		text += 4;
		for ( int i = 0; i < count; i++ ) {
			vxPakFile *file = new vxPakFile;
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
bool vxPak::LoadPak0( const char *path ) {
	HANDLE handle = CreateFile( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, fileAttributes, NULL );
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
		text += 4;
		for ( int i = 0; i < count; i++ ) {
			vxPakFile *file = new vxPakFile;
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
bool vxPak::LoadPak2( const char *path ) {
	HANDLE handle = CreateFile( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, fileAttributes, NULL );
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
		text += 4;
		for ( int i = 0; i < count; i++ ) {
			vxPakFile *file = new vxPakFile;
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
vxPak::PrecacheImage
===========
*/
bool vxPak::PrecacheImage( vxPakFile *file ) {
	if ( file->category == 1 ) {
		idStr ext;
		idStr name = file->name;

		name.ExtractFileExtension( ext );
		if ( ext == "tga" || ext == "dds" || ext == "gbg" ) {
			const vxPakImageParms_t *parms = (const vxPakImageParms_t *)( file + 1 );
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
int vxPak::OpenFileSize( vxPakFile *file ) {
	HANDLE handle = CreateFile( file->name.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, fileAttributes, NULL );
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
void vxPak::MarkAllFiles( void ) {
	int i;

	for ( i = 0; i < sets[0].files.Num(); i++ ) {
		vxPakFile *file = sets[0].files[i];
		if ( file != NULL ) {
			file->keep = true;
		}
	}
	for ( i = 0; i < sets[1].files.Num(); i++ ) {
		vxPakFile *file = sets[1].files[i];
		if ( file != NULL ) {
			file->keep = true;
		}
	}
	for ( i = 0; i < sets[2].files.Num(); i++ ) {
		vxPakFile *file = sets[2].files[i];
		if ( file != NULL ) {
			file->keep = true;
		}
	}
	for ( i = 0; i < sets[3].files.Num(); i++ ) {
		vxPakFile *file = sets[3].files[i];
		if ( file != NULL ) {
			file->keep = true;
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
	vxPakMap *map;

	for ( int i = maps.Num() - 1; i >= 0; i-- ) {
		vxPakMap *p = maps[i];
		if ( p != NULL ) {
			delete p;
			maps.RemoveIndex( i );
		}
	}
	unknownE0 = 100;

	map = new vxPakMap;
	map->name = "FrontEnd";
	map->AddFile( "d:\\base\\paks\\FrontEnd.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\FrontEnd.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\FrontEnd.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\FrontEnd.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "Loading";
	map->AddFile( "d:\\base\\paks\\LoadingKit.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\LoadingKit.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "RoadHouse";
	map->AddFile( "d:\\base\\paks\\RoadHouse.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\RoadHouse.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\RoadHouse.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\RoadHouse.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "Feedingtowera";
	map->AddFile( "d:\\base\\paks\\Feedingtowera.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\Feedingtowera.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\Feedingtowera.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\Feedingtowera.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "Feedingtowerb";
	map->AddFile( "d:\\base\\paks\\Feedingtowerb.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\Feedingtowerb.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\Feedingtowerb.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\Feedingtowerb.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "lotaa";
	map->AddFile( "d:\\base\\paks\\lotaa.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\lotaa.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\lotaa.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\lotaa.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "Feedingtowerc";
	map->AddFile( "d:\\base\\paks\\Feedingtowerc.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\Feedingtowerc.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\Feedingtowerc.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\Feedingtowerc.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "Feedingtowerd";
	map->AddFile( "d:\\base\\paks\\Feedingtowerd.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\Feedingtowerd.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\Feedingtowerd.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\Feedingtowerd.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "Salvage";
	map->AddFile( "d:\\base\\paks\\Salvage.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\Salvage.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\Salvage.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\Salvage.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "SalvageBoss";
	map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "SalvageBoss";
	map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\SalvageBoss.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "lotab";
	map->AddFile( "d:\\base\\paks\\lotab.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\lotab.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\lotab.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\lotab.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "shuttlea";
	map->AddFile( "d:\\base\\paks\\shuttlea.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\shuttlea.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\shuttlea.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\shuttlea.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "shuttleb";
	map->AddFile( "d:\\base\\paks\\shuttleb.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\shuttleb.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\shuttleb.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\shuttleb.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "BiolabsA";
	map->AddFile( "d:\\base\\paks\\BiolabsA.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\BiolabsA.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\BiolabsA.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\BiolabsA.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "BiolabsB";
	map->AddFile( "d:\\base\\paks\\BiolabsB.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\BiolabsB.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\BiolabsB.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\BiolabsB.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "SuperPortal";
	map->AddFile( "d:\\base\\paks\\SuperPortal.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\SuperPortal.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\SuperPortal.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\SuperPortal.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "Harvestera";
	map->AddFile( "d:\\base\\paks\\Harvestera.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\Harvestera.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\Harvestera.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\Harvestera.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "Harvesterb";
	map->AddFile( "d:\\base\\paks\\Harvesterb.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\Harvesterb.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\Harvesterb.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\Harvesterb.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "SpindleA";
	map->AddFile( "d:\\base\\paks\\SpindleA.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\SpindleA.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\SpindleA.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\SpindleA.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "SpindleB";
	map->AddFile( "d:\\base\\paks\\SpindleB.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\SpindleB.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\SpindleB.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\SpindleB.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "GirlfriendX";
	map->AddFile( "d:\\base\\paks\\GirlfriendX.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\GirlfriendX.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\GirlfriendX.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\GirlfriendX.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "Lotad";
	map->AddFile( "d:\\base\\paks\\Lotad.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\Lotad.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\Lotad.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\Lotad.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "KeeperFortress";
	map->AddFile( "d:\\base\\paks\\KeeperFortress.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\KeeperFortress.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\KeeperFortress.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\KeeperFortress.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
	map->name = "SphereBrain";
	map->AddFile( "d:\\base\\paks\\SphereBrain.bPak0", 0 );
	map->AddFile( "d:\\base\\paks\\SphereBrain.bPak1", 1 );
	map->AddFile( "d:\\base\\paks\\SphereBrain.bPak2", 2 );
	map->AddFile( "d:\\base\\paks\\SphereBrain.bPak3", 3 );
	maps.Append( map );
	map = new vxPakMap;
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
	map = new vxPakMap;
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
	map = new vxPakMap;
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
	map = new vxPakMap;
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
	map = new vxPakMap;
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
	map = new vxPakMap;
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
	map = new vxPakMap;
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
	map = new vxPakMap;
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
	map = new vxPakMap;
	map->name = "ContentChars";
	maps.Append( map );

	return true;
}
