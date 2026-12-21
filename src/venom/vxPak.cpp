/*
===============================================================================

	Venom's pak loader. See vxPak.h.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxPak.h"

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
		Unknown5B0( false );
		return Open( "game/Loading" );
	}
	return 0;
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

	Unknown5B0( true );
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
vxPak::ReadInt
===========
*/
int vxPak::ReadInt( byte **data ) {
	return *( *(int **)data )++;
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
			file->unknown3C = true;
		}
	}
	for ( i = 0; i < sets[1].files.Num(); i++ ) {
		vxPakFile *file = sets[1].files[i];
		if ( file != NULL ) {
			file->unknown3C = true;
		}
	}
	for ( i = 0; i < sets[2].files.Num(); i++ ) {
		vxPakFile *file = sets[2].files[i];
		if ( file != NULL ) {
			file->unknown3C = true;
		}
	}
	for ( i = 0; i < sets[3].files.Num(); i++ ) {
		vxPakFile *file = sets[3].files[i];
		if ( file != NULL ) {
			file->unknown3C = true;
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
