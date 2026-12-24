#include "../idlib/precompiled.h"
#pragma hdrstop

/*
===============================================================================

	Venom's saved games and leaderboards; see vxSaveGame.h. Retail has these functions
	between idSessionLocal's. Names are UNVERIFIED.

===============================================================================
*/

#include "../framework/Session_local.h"
#include "../sys/win32/win_local.h"
#include "vxGamepad.h"
#include "vxSaveGame.h"

static const DWORD		profileSettingIds[] = { XPROFILE_TITLE_SPECIFIC1 };
static DWORD			selectorCookie;			// 0x82994AC8

byte					xenonProfileData[1024];		// 0x829D4DC8
DWORD					xenonProfileSize;			// 0x829D4DC0
static XUID				statsXuids[VX_LEADERBOARD_ROWS + 1];
XUSER_READ_PROFILE_SETTING_RESULT *	xenonProfileResult;	// 0x829D4D64
XOVERLAPPED				xenonProfileOverlapped;

/*
=================
ActiveController
=================
*/
static __forceinline int ActiveController( void ) {
	int controller = g_VenomInputControllerID.GetInteger();
	if ( controller == -1 ) {
		controller = 0;
	}
	return controller;
}

/*
=================
vxSaveGame::vxSaveGame
=================
*/
vxSaveGame::vxSaveGame( void ) {
	numContent = 0;
	enumerating = 0;
	state = -1;
	autosaveDevice = 0;
	autosavePending = 0;
	loadDevice = -1;
}

/*
=================
vxSaveGame::ToggleFilter

Steps the leaderboard filters named by the flags to their next value
=================
*/
int vxSaveGame::ToggleFilter( int flags ) {
	if ( flags & VX_LB_VIEW_MASK ) {
		int view = leaderboardFlags & VX_LB_VIEW_MASK;
		switch ( view ) {
			case 4: view = 1; break;
			case 2: view = 4; break;
			case 1: view = 2; break;
		}
		leaderboardFlags = ( leaderboardFlags & ~VX_LB_VIEW_MASK ) | view;
	}
	if ( flags & VX_LB_PERIOD_MASK ) {
		leaderboardFlags ^= VX_LB_PERIOD_MASK;
	}
	if ( flags & VX_LB_BOARD_MASK ) {
		leaderboardFlags ^= VX_LB_BOARD_MASK;
	}
	if ( flags & VX_LB_WHO_MASK ) {
		leaderboardFlags ^= VX_LB_WHO_MASK;
	}
	firstRow = 0;
	return leaderboardFlags;
}

/*
=================
vxSaveGame::SkillText
=================
*/
const char *vxSaveGame::SkillText( int skill ) {
	int num;

	if ( skill == 0 ) {
		num = 16425;
	} else if ( skill == 1 || skill == 2 ) {
		num = 16424;
	} else if ( skill < 6 ) {
		num = 16423;
	} else if ( skill < 11 ) {
		num = 16422;
	} else if ( skill < 16 ) {
		num = 16421;
	} else if ( skill < 21 ) {
		num = 16420;
	} else if ( skill < 26 ) {
		num = 16419;
	} else if ( skill < 31 ) {
		num = 16418;
	} else if ( skill < 36 ) {
		num = 16417;
	} else {
		num = 16452 - skill;
	}
	const char *text = va( "#str_%05d", num );
	return common->GetLanguageDict()->GetString( text );
}

/*
=================
vxSaveGame::Begin

One step of writing a save whose package StartSave is creating
=================
*/
int vxSaveGame::Begin( int slot, void *buffer, const char *mapName ) {
	DWORD	written;

	buffer = xenonAutosaveBuffer;

	if ( state == 1 ) {
		if ( !XHasOverlappedIoCompleted( &overlapped ) ) {
			return 0;
		}
		if ( XGetOverlappedResult( &overlapped, &written, FALSE ) == ERROR_FUNCTION_FAILED ) {
			state = -1;
			autosavePending = 0;
			return -1;
		}
		file = CreateFile( "save:\\savegame.dat", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, NULL );
		if ( file != INVALID_HANDLE_VALUE ) {
			memset( &fileOverlapped, 0, sizeof( fileOverlapped ) );
			WriteFile( file, buffer, bufferSize, NULL, &fileOverlapped );
			state = 2;
			return 0;
		}
		XContentClose( "save", NULL );
		state = -1;
		autosavePending = 0;
		return -2;
	} else if ( state == 2 ) {
		if ( GetOverlappedResult( file, &fileOverlapped, &written, FALSE ) ) {
			CloseHandle( file );
			file = CreateFile( "save:\\mapdata.dat", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, NULL );
			if ( file != INVALID_HANDLE_VALUE ) {
				memset( &fileOverlapped, 0, sizeof( fileOverlapped ) );
				WriteFile( file, mapName, strlen( mapName ) + 1, NULL, &fileOverlapped );
				state = 3;
				return 0;
			}
		} else if ( XContentGetDeviceState( device, NULL ) != ERROR_DEVICE_NOT_CONNECTED ) {
			return 0;
		}
		XContentClose( "save", NULL );
		state = -1;
		autosavePending = 0;
		return -2;
	} else if ( state == 3 ) {
		if ( GetOverlappedResult( file, &fileOverlapped, &written, FALSE ) ) {
			CloseHandle( file );
			XContentClose( "save", NULL );
			state = -1;
			autosavePending = 0;
			return 1;
		}
		if ( XContentGetDeviceState( device, NULL ) != ERROR_DEVICE_NOT_CONNECTED ) {
			return 0;
		}
		XContentClose( "save", NULL );
		state = -1;
		autosavePending = 0;
		return -2;
	}
	return 0;
}

/*
=================
vxSaveGame::DeviceRemoved
=================
*/
int vxSaveGame::DeviceRemoved( void ) {
	if ( device == -1 ) {
		return false;
	}
	if ( state != -1 ) {
		return false;
	}
	return XContentGetDeviceState( device, NULL ) == ERROR_DEVICE_NOT_CONNECTED;
}

/*
================
vxSaveGame::ScrollRows
================
*/
void vxSaveGame::ScrollRows( int step ) {
	firstRow += step;
	if ( firstRow >= totalRows ) {
		firstRow = totalRows - 1;
	} else if ( firstRow < 0 ) {
		firstRow = 0;
	}
}

/*
================
vxSaveGame::UseLoadDevice
================
*/
int vxSaveGame::UseLoadDevice( void ) {
	device = loadDevice;
	return !DeviceRemoved();
}

/*
================
vxSaveGame::UseAutosaveDevice
================
*/
int vxSaveGame::UseAutosaveDevice( void ) {
	device = autosaveDevice;
	return !DeviceRemoved();
}

/*
================
vxSaveGame::SetUnknown3C11
================
*/
void vxSaveGame::SetUnknown3C11( bool value ) {
	unknown3C11 = value;
}

/*
=================
vxSaveGame::FindAutosave
=================
*/
int vxSaveGame::FindAutosave( void ) {
	for ( int i = 0; i < numContent; i++ ) {
		if ( atoi( &content[i].szFileName[4] ) == VX_AUTOSAVE_SLOT + 1 ) {
			autosaveDevice = content[i].DeviceID;
			return 1;
		}
	}
	autosaveDevice = 0;
	return 0;
}

/*
=================
vxSaveGame::Poll
=================
*/
int vxSaveGame::Poll( void ) {
	if ( state == 4 ) {
		if ( XHasOverlappedIoCompleted( &overlapped ) ) {
			autosaveWriting = false;
			state = -1;
			return 1;
		}
	} else if ( state == -1 ) {
		return 1;
	}
	return 0;
}

/*
=================
vxSaveGame::PollEnumerate
=================
*/
int vxSaveGame::PollEnumerate( int *count ) {
	if ( !enumerating ) {
		return 0;
	}
	DWORD result = XGetOverlappedResult( &overlapped, &numContent, FALSE );
	if ( result == ERROR_IO_PENDING || result == ERROR_IO_INCOMPLETE ) {
		return 0;
	}
	if ( result == ERROR_SUCCESS ) {
		CloseHandle( enumerator );
	} else {
		XGetOverlappedExtendedError( &overlapped );
	}
	enumerating = 0;
	*count = numContent;
	state = -1;
	return 1;
}

/*
=================
vxSaveGame::PollDeviceSelector
=================
*/
int vxSaveGame::PollDeviceSelector( void ) {
	DWORD	result;

	if ( XHasOverlappedIoCompleted( &overlapped ) ) {
		DWORD error = XGetOverlappedResult( &overlapped, &result, FALSE );
		if ( error == ERROR_FUNCTION_FAILED || error == ERROR_CANCELLED ) {
			return -1;
		}
		return 1;
	}
	return 0;
}

/*
=================
vxSaveGame::HasRoom
=================
*/
int vxSaveGame::HasRoom( void ) {
	XDEVICE_DATA	data;

	ULONGLONG size = XContentCalculateSize( VX_SAVE_SIZE, 0 );
	if ( XContentGetDeviceData( device, &data ) != ERROR_SUCCESS ) {
		return 0;
	}
	if ( data.ulDeviceFreeBytes < size ) {
		return 0;
	}
	return 1;
}

/*
=================
vxSaveGame::PollCreateAutosave
=================
*/
int vxSaveGame::PollCreateAutosave( void ) {
	if ( state == 1 && XHasOverlappedIoCompleted( &overlapped ) ) {
		XContentClose( "save", NULL );
		state = -1;
		return 1;
	}
	return 0;
}

/*
=================
vxSaveGame::PollAutosaveDevice
=================
*/
int vxSaveGame::PollAutosaveDevice( void ) {
	DWORD	result;

	if ( XHasOverlappedIoCompleted( &overlapped ) ) {
		DWORD error = XGetOverlappedResult( &overlapped, &result, FALSE );
		if ( error == ERROR_FUNCTION_FAILED || error == ERROR_CANCELLED ) {
			return -1;
		}
		device = autosaveDevice;
		return 1;
	}
	return 0;
}

/*
=================
vxSaveGame::ShowGamerCard
=================
*/
void vxSaveGame::ShowGamerCard( int row ) {
	XShowGamerCardUI( ActiveController(), rows[row].xuid );
}

/*
=================
vxSaveGame::ReadLeaderboard

Starts reading ten rows of the leaderboard the flags select
=================
*/
int vxSaveGame::ReadLeaderboard( int row, int numRows ) {
	int		view = 0;
	int		board = 0;
	DWORD	result;

	if ( leaderboardFlags & VX_LB_RANKED ) {
		board = 2;
	}
	if ( leaderboardFlags & VX_LB_BOARD_B ) {
		board++;
	}
	firstRow = row;

	switch ( leaderboardFlags & VX_LB_VIEW_MASK ) {
		case 1:
			switch ( board ) {
				case 0: view = 14; break;
				case 1: view = 6; break;
				case 2: view = 9; break;
				case 3: view = 8; break;
			}
			break;
		case 2:
			switch ( board ) {
				case 0: view = 1; break;
				case 1: view = 5; break;
				case 2: view = 2; break;
				case 3: view = 11; break;
			}
			break;
		case 4:
			switch ( board ) {
				case 0: view = 10; break;
				case 1: view = 4; break;
				case 2: view = 3; break;
				case 3: view = 7; break;
			}
			break;
	}

	memset( &statsSpec, 0, sizeof( statsSpec ) );
	memset( &overlapped, 0, sizeof( overlapped ) );
	int controller = ActiveController();
	statsSpec.dwViewId = view;
	statsSpec.rgwColumnIds[0] = 1;
	statsSpec.rgwColumnIds[1] = 2;
	statsSpec.rgwColumnIds[2] = 3;
	statsSpec.rgwColumnIds[3] = 4;
	statsSpec.rgwColumnIds[4] = 5;
	statsSpec.rgwColumnIds[5] = 6;
	statsSpec.rgwColumnIds[6] = 7;
	statsSpec.dwNumColumnIds = 7;
	readLocalRow = true;
	statsTime = GetTickCount();

	if ( leaderboardFlags & VX_LB_ALL_PLAYERS ) {
		if ( row == -1 ) {
			XUID xuid;
			XUserGetXUID( controller, &xuid );
			XUserCreateStatsEnumeratorByXuid( 0, xuid, VX_LEADERBOARD_ROWS, 1, &statsSpec, &statsSize, &enumerator );
			result = *(DWORD *)&xuid;	// XENON: retail tests the first half of the XUID, not what the call returned
		} else {
			result = XUserCreateStatsEnumeratorByRank( 0, row + 1, VX_LEADERBOARD_ROWS, 1, &statsSpec, &statsSize, &enumerator );
		}
		if ( result == ERROR_NO_MORE_FILES || result == ERROR_FUNCTION_FAILED ) {
			enumerator = NULL;
			state = 99;
			return result;
		}
		stats = (XUSER_STATS_READ_RESULTS *)new byte[statsSize];
		result = XEnumerate( enumerator, stats, statsSize, NULL, &overlapped );
		state = 0;
	} else {
		statsSize = 0;
		result = XFriendsCreateEnumerator( controller, 0, 100, &statsSize, &enumerator );
		if ( result == ERROR_NO_MORE_FILES || result == ERROR_FUNCTION_FAILED ) {
			enumerator = NULL;
			state = 3;
			return result;
		}
		stats = (XUSER_STATS_READ_RESULTS *)new byte[statsSize];
		result = XEnumerate( enumerator, stats, statsSize, NULL, &overlapped );
		state = 3;
	}
	return result;
}

/*
=================
vxSaveGame::PollLoad

The size is 0 when the save can't be read, -1 when it is damaged
=================
*/
int vxSaveGame::PollLoad( int slot, void *buffer, int *size, BOOL *isCreator ) {
	DWORD	read;

	if ( state == 1 ) {
		*size = VX_SAVE_SIZE;
		if ( !wcscmp( content[slot].szDisplayName, L"damaged" ) ) {
			*size = -1;
			state = -1;
			return 1;
		}
		if ( XHasOverlappedIoCompleted( &overlapped ) ) {
			DWORD result = XGetOverlappedResult( &overlapped, &read, FALSE );
			if ( result == ERROR_DISK_CORRUPT || result == ERROR_FUNCTION_FAILED ) {
				*size = -1;
				state = -1;
				return 1;
			}
			file = CreateFile( "load:\\savegame.dat", GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, NULL );
			if ( file != INVALID_HANDLE_VALUE ) {
				memset( &fileOverlapped, 0, sizeof( fileOverlapped ) );
				ReadFile( file, buffer, *size, NULL, &fileOverlapped );
				state = 2;
			} else {
				XContentClose( "load", NULL );
				*size = 0;
				state = -1;
				return 1;
			}
		}
		return 0;
	} else if ( state == 2 ) {
		if ( GetOverlappedResult( file, &fileOverlapped, &read, FALSE ) ) {
			CloseHandle( file );
			XContentClose( "load", NULL );
			*size = read;
			memset( &overlapped, 0, sizeof( overlapped ) );
			XContentGetCreator( ActiveController(), &content[slot], isCreator, NULL, &overlapped );
			state = 3;
			return 0;
		}
		if ( XContentGetDeviceState( loadDevice, NULL ) != ERROR_DEVICE_NOT_CONNECTED ) {
			return 0;
		}
		CloseHandle( file );
		XContentClose( "load", NULL );
	} else if ( state == 3 ) {
		if ( !XHasOverlappedIoCompleted( &overlapped ) ) {
			return 0;
		}
		XGetOverlappedResult( &overlapped, &read, FALSE );
		state = -1;
		return 1;
	}
	*size = 0;
	state = -1;
	return 1;
}

/*
=================
vxSaveGame::StartLoad
=================
*/
void vxSaveGame::StartLoad( int slot ) {
	memset( &xenonSaveGame.overlapped, 0, sizeof( xenonSaveGame.overlapped ) );
	int controller = ActiveController();
	XCONTENT_DATA *data = &xenonSaveGame.content[slot];
	if ( wcscmp( data->szDisplayName, L"damaged" ) ) {
		XContentCreate( controller, "load", data, XCONTENTFLAG_OPENEXISTING, NULL, NULL, &xenonSaveGame.overlapped );
		xenonSaveGame.loadDevice = data->DeviceID;
	}
	xenonSaveGame.state = 1;
}

/*
=================
vxSaveGame::PollReadProfile

False if there is nothing stored
=================
*/
int vxSaveGame::PollReadProfile( void *dest, int size, int *done ) {
	DWORD	result;

	*done = 0;
	if ( state == 1 ) {
		if ( XHasOverlappedIoCompleted( &xenonProfileOverlapped ) ) {
			XGetOverlappedResult( &overlapped, &result, FALSE );
			XUSER_READ_PROFILE_SETTING_RESULT *profile = xenonProfileResult;
			if ( profile->pSettings[0].data.binary.pbData ) {
				memcpy( xenonProfileData, profile->pSettings[0].data.binary.pbData, profile->pSettings[0].data.binary.cbData );
				delete[] (byte *)profile;
				*done = 1;
			} else {
				delete[] (byte *)profile;
				return 0;
			}
		}
	} else {
		common->Printf( "***** Invalid access to the profile detected! (code %d)\n", state );
	}
	return 1;
}

/*
=================
vxSaveGame::StartReadProfile
=================
*/
int vxSaveGame::StartReadProfile( void ) {
	int controller = ActiveController();
	memset( &overlapped, 0, sizeof( overlapped ) );
	xenonProfileSize = 0;
	DWORD result = XUserReadProfileSettings( 0, controller, 1, profileSettingIds, &xenonProfileSize, NULL, NULL );
	if ( result == ERROR_INSUFFICIENT_BUFFER ) {
		xenonProfileResult = (XUSER_READ_PROFILE_SETTING_RESULT *)new byte[xenonProfileSize];
		memset( &xenonProfileOverlapped, 0, sizeof( xenonProfileOverlapped ) );
		result = XUserReadProfileSettings( 0, controller, 1, profileSettingIds, &xenonProfileSize, xenonProfileResult, &xenonProfileOverlapped );
	}
	if ( result == ERROR_IO_PENDING ) {
		state = 1;
		return 1;
	}
	return 0;
}

/*
=================
vxSaveGame::Write
=================
*/
void vxSaveGame::Write( void *buffer, int size ) {
	if ( state != -1 ) {
		return;
	}
	int controller = g_VenomInputControllerID.GetInteger();
	if ( controller == -1 ) {
		controller = 0;
	}
	if ( XUserGetSigninState( controller ) == eXUserSigninState_NotSignedIn ) {
		return;
	}
	memset( &overlapped, 0, sizeof( overlapped ) );
	autosaveSetting.source = XSOURCE_TITLE;
	autosaveSetting.dwSettingId = XPROFILE_TITLE_SPECIFIC1;
	autosaveSetting.user.dwUserIndex = controller;
	autosaveSetting.data.type = XUSER_DATA_TYPE_BINARY;
	autosaveSetting.data.binary.cbData = size;
	autosaveSetting.data.binary.pbData = (BYTE *)buffer;
	XUserWriteProfileSettings( controller, 1, &autosaveSetting, &overlapped );
	state = 4;
}

/*
=================
vxSaveGame::PollNewest

Opens each save in turn and compares the file times
=================
*/
int vxSaveGame::PollNewest( int unused ) {
	DWORD		result;
	FILETIME	time;

	int controller = ActiveController();
	if ( numContent == 0 ) {
		return -1;
	}
	if ( !XHasOverlappedIoCompleted( &overlapped ) ) {
		return -2;
	}
	if ( XGetOverlappedResult( &overlapped, &result, FALSE ) == ERROR_SUCCESS ) {
		HANDLE handle = CreateFile( "savedrive:\\savegame.dat", GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( handle != INVALID_HANDLE_VALUE ) {
			if ( newestSlot > -1 ) {
				GetFileTime( handle, NULL, NULL, &time );
				if ( CompareFileTime( &time, &newestTime ) > 0 ) {
					newestSlot = currentSlot;
					newestTime = time;
				}
			} else {
				newestSlot = currentSlot;
				GetFileTime( handle, NULL, NULL, &newestTime );
			}
			CloseHandle( handle );
		}
		XContentClose( "savedrive", NULL );
	} else if ( newestSlot == -1 ) {
		newestSlot = -3;
	}
	currentSlot++;
	while ( currentSlot < numContent ) {
		if ( atoi( &content[currentSlot].szFileName[4] ) ) {
			memset( &overlapped, 0, sizeof( overlapped ) );
			device = content[currentSlot].DeviceID;
			XContentCreate( controller, "savedrive", &content[currentSlot], XCONTENTFLAG_OPENEXISTING, NULL, NULL, &overlapped );
			return -2;
		}
		currentSlot++;
	}
	return newestSlot;
}

/*
=================
vxSaveGame::StartNewest
=================
*/
void vxSaveGame::StartNewest( int unused ) {
	if ( numContent == 0 ) {
		return;
	}
	int controller = ActiveController();
	newestSlot = -1;
	for ( currentSlot = 0; currentSlot < numContent; currentSlot++ ) {
		if ( atoi( &content[currentSlot].szFileName[4] ) ) {
			memset( &overlapped, 0, sizeof( overlapped ) );
			device = content[currentSlot].DeviceID;
			XContentCreate( controller, "savedrive", &content[currentSlot], XCONTENTFLAG_OPENEXISTING, NULL, NULL, &overlapped );
			return;
		}
	}
}

/*
=================
vxSaveGame::StartEnumerate

Lists the saves on all devices
=================
*/
void vxSaveGame::StartEnumerate( void ) {
	if ( enumerating ) {
		return;
	}
	numContent = 0;
	int controller = ActiveController();
	memset( &overlapped, 0, sizeof( overlapped ) );
	XContentCreateEnumerator( controller, XCONTENTDEVICE_ANY, XCONTENTTYPE_SAVEDGAME, 0, VX_MAX_SAVE_CONTENT, &bufferSize, &enumerator );
	XEnumerate( enumerator, content, sizeof( content ), NULL, &overlapped );
	numContent = 0;
	enumerating = 1;
	state = 0;
}

/*
=================
vxSaveGame::StartEnumerateDevice

Lists the saves on the chosen device
=================
*/
void vxSaveGame::StartEnumerateDevice( void ) {
	DWORD	size;

	numContent = 0;
	int controller = ActiveController();
	memset( &overlapped, 0, sizeof( overlapped ) );
	XContentCreateEnumerator( controller, device, XCONTENTTYPE_SAVEDGAME, 0, VX_MAX_SAVE_CONTENT, &size, &enumerator );
	XEnumerate( enumerator, content, sizeof( content ), NULL, &overlapped );
	enumerating = 1;
	state = 0;
}

/*
=================
vxSaveGame::SelectDevice
=================
*/
void vxSaveGame::SelectDevice( void ) {
	DWORD			result;

	XGetOverlappedResult( &overlapped, &result, FALSE );
	memset( &overlapped, 0, sizeof( overlapped ) );
	ULARGE_INTEGER	size = { 0 };
	overlapped.dwCompletionContext = selectorCookie++;
	XShowDeviceSelectorUI( ActiveController(), XCONTENTTYPE_SAVEDGAME, XCONTENTFLAG_FORCE_SHOW_UI, size, &device, &overlapped );
}

/*
=================
vxSaveGame::SelectAutosaveDevice
=================
*/
void vxSaveGame::SelectAutosaveDevice( int unused ) {
	ULARGE_INTEGER	size;

	memset( &overlapped, 0, sizeof( overlapped ) );
	size.HighPart = 0;
	size.LowPart = VX_SAVE_SIZE;
	XShowDeviceSelectorUI( ActiveController(), XCONTENTTYPE_SAVEDGAME, XCONTENTFLAG_FORCE_SHOW_UI, size, &autosaveDevice, &overlapped );
}

/*
=================
vxSaveGame::PollLeaderboard
=================
*/
int vxSaveGame::PollLeaderboard( void ) {
	if ( state == 0 ) {
		DWORD count;
		if ( !XHasOverlappedIoCompleted( &overlapped ) || GetTickCount() <= statsTime + 500 ) {
			return -1;
		}
		if ( XGetOverlappedResult( &overlapped, &count, FALSE ) != ERROR_SUCCESS ) {
			CloseHandle( enumerator );
			delete[] (byte *)stats;
			state = 99;
			return -1;
		}
		int total = stats->pViews[0].dwTotalViewRows;
		totalRows = total;
		count = stats->pViews[0].dwNumRows;
		if ( count == 0 && stats->pViews[0].dwTotalViewRows > 0 ) {
			// the local player is not on this leaderboard: show its end
			readLocalRow = false;
			CloseHandle( enumerator );
			delete[] (byte *)stats;
			if ( total < VX_LEADERBOARD_ROWS ) {
				total = VX_LEADERBOARD_ROWS;
			}
			XUserCreateStatsEnumeratorByRank( 0, total - 9, VX_LEADERBOARD_ROWS, 1, &statsSpec, &statsSize, &enumerator );
			stats = (XUSER_STATS_READ_RESULTS *)new byte[statsSize];
			XEnumerate( enumerator, stats, statsSize, NULL, &overlapped );
			return -1;
		}
		if ( count < VX_LEADERBOARD_ROWS && stats->pViews[0].dwTotalViewRows > 9 ) {
			CloseHandle( enumerator );
			delete[] (byte *)stats;
			XUserCreateStatsEnumeratorByRank( 0, total - 9, VX_LEADERBOARD_ROWS, 1, &statsSpec, &statsSize, &enumerator );
			stats = (XUSER_STATS_READ_RESULTS *)new byte[statsSize];
			XEnumerate( enumerator, stats, statsSize, NULL, &overlapped );
			return -1;
		}
		for ( int i = 0; i < count; i++ ) {
			rows[i].xuid = stats->pViews[0].pRows[i].xuid;
			rows[i].name = stats->pViews[0].pRows[i].szGamertag;
			rows[i].rating = stats->pViews[0].pRows[i].i64Rating;
			rows[i].rank = stats->pViews[0].pRows[i].dwRank;
			rows[i].column1 = stats->pViews[0].pRows[i].pColumns[0].Value.i64Data;
			rows[i].column2 = stats->pViews[0].pRows[i].pColumns[1].Value.i64Data;
			rows[i].column3 = stats->pViews[0].pRows[i].pColumns[2].Value.i64Data;
			rows[i].column4 = stats->pViews[0].pRows[i].pColumns[3].Value.i64Data;
			rows[i].column5 = stats->pViews[0].pRows[i].pColumns[4].Value.i64Data;
			rows[i].column6 = stats->pViews[0].pRows[i].pColumns[5].Value.i64Data;
			rows[i].column7 = stats->pViews[0].pRows[i].pColumns[6].Value.i64Data;
			rows[i].skill = 0;
		}
		numRows = count;

		char name[32];
		int controller = ActiveController();
		XUserGetXUID( controller, &rows[VX_LEADERBOARD_ROWS].xuid );
		XUserGetName( controller, name, sizeof( name ) );
		rows[VX_LEADERBOARD_ROWS].name = name;
		rows[VX_LEADERBOARD_ROWS].rating = 0;
		rows[VX_LEADERBOARD_ROWS].rank = 0;
		rows[VX_LEADERBOARD_ROWS].column1 = 0;
		rows[VX_LEADERBOARD_ROWS].column2 = 0;
		rows[VX_LEADERBOARD_ROWS].column3 = 0;
		rows[VX_LEADERBOARD_ROWS].column4 = 0;
		rows[VX_LEADERBOARD_ROWS].column5 = 0;
		rows[VX_LEADERBOARD_ROWS].column6 = 0;
		rows[VX_LEADERBOARD_ROWS].column7 = 0;
		rows[VX_LEADERBOARD_ROWS].skill = 50;
		if ( count > 0 ) {
			firstRow = rows[0].rank - 1;
		}
		CloseHandle( enumerator );
		delete[] (byte *)stats;
		if ( readLocalRow ) {
			statsTime = GetTickCount();
			state = 6;
			return -1;
		}
		state = 5;
		return -1;
	}

	if ( state == 1 ) {
		if ( XHasOverlappedIoCompleted( &overlapped ) ) {
			DWORD count;
			if ( XGetOverlappedResult( &overlapped, &count, FALSE ) != ERROR_SUCCESS ) {
				CloseHandle( enumerator );
				delete[] (byte *)stats;
				state = 99;
				return -1;
			}
			count = stats->pViews[0].dwNumRows;
			if ( count > 0 ) {
				rows[VX_LEADERBOARD_ROWS].xuid = stats->pViews[0].pRows[0].xuid;
				rows[VX_LEADERBOARD_ROWS].name = stats->pViews[0].pRows[0].szGamertag;
				rows[VX_LEADERBOARD_ROWS].rating = stats->pViews[0].pRows[0].i64Rating;
				rows[VX_LEADERBOARD_ROWS].rank = stats->pViews[0].pRows[0].dwRank;
				rows[VX_LEADERBOARD_ROWS].column1 = stats->pViews[0].pRows[0].pColumns[0].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column2 = stats->pViews[0].pRows[0].pColumns[1].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column3 = stats->pViews[0].pRows[0].pColumns[2].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column4 = stats->pViews[0].pRows[0].pColumns[3].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column5 = stats->pViews[0].pRows[0].pColumns[4].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column6 = stats->pViews[0].pRows[0].pColumns[5].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column7 = stats->pViews[0].pRows[0].pColumns[6].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].skill = 0;
			}
			CloseHandle( enumerator );
			delete[] (byte *)stats;
			state = 5;
		}
		return -1;
	}

	if ( state == 2 ) {
		if ( XHasOverlappedIoCompleted( &overlapped ) ) {
			DWORD count;
			if ( XGetOverlappedResult( &overlapped, &count, FALSE ) != ERROR_SUCCESS ) {
				CloseHandle( enumerator );
				delete[] (byte *)stats;
				state = 99;
				return -1;
			}
			rows[VX_LEADERBOARD_ROWS].skill = stats->pViews[0].pRows[0].pColumns[0].Value.i64Data;
			count = stats->pViews[0].dwNumRows;
			for ( int i = 1; i < count; i++ ) {
				rows[i - 1].skill = stats->pViews[0].pRows[i].pColumns[0].Value.i64Data;
			}
			delete[] (byte *)stats;
			state = 97;
		}
		return -1;
	}

	if ( state == 3 ) {
		if ( !enumerator || XHasOverlappedIoCompleted( &overlapped ) ) {
			DWORD count;
			if ( enumerator ) {
				DWORD result = XGetOverlappedResult( &overlapped, &count, FALSE );
				if ( result == ERROR_FUNCTION_FAILED && count == 0 ) {
					// no friends
					CloseHandle( enumerator );
					enumerator = NULL;
				} else if ( result != ERROR_SUCCESS ) {
					CloseHandle( enumerator );
					delete[] (byte *)stats;
					state = 99;
					return -1;
				}
			}
			char name[32];
			int controller = ActiveController();
			XUserGetXUID( controller, &rows[VX_LEADERBOARD_ROWS].xuid );
			XUserGetName( controller, name, sizeof( name ) );
			rows[VX_LEADERBOARD_ROWS].name = name;
			rows[VX_LEADERBOARD_ROWS].rating = 0;
			rows[VX_LEADERBOARD_ROWS].rank = 0;
			rows[VX_LEADERBOARD_ROWS].column1 = 0;
			rows[VX_LEADERBOARD_ROWS].column2 = 0;
			rows[VX_LEADERBOARD_ROWS].column3 = 0;
			rows[VX_LEADERBOARD_ROWS].column4 = 0;
			rows[VX_LEADERBOARD_ROWS].column5 = 0;
			rows[VX_LEADERBOARD_ROWS].column6 = 0;
			rows[VX_LEADERBOARD_ROWS].column7 = 0;
			rows[VX_LEADERBOARD_ROWS].skill = 50;
			if ( enumerator ) {
				XGetOverlappedResult( &overlapped, &count, FALSE );
				numFriends = count;
				friends = new XUID[count + 1];
				for ( int i = 0; i < numFriends; i++ ) {
					friends[i] = ( (XONLINE_FRIEND *)stats )[i].xuid;
				}
				CloseHandle( enumerator );
				delete[] (byte *)stats;
			} else {
				numFriends = 0;
				friends = new XUID[1];
			}
			XUserGetXUID( controller, &friends[numFriends] );
			numFriends++;
			statsTime = GetTickCount();
			state = 7;
		}
		return -1;
	}

	if ( state == 4 ) {
		if ( XHasOverlappedIoCompleted( &overlapped ) ) {
			DWORD count;
			delete[] friends;
			if ( XGetOverlappedResult( &overlapped, &count, FALSE ) != ERROR_SUCCESS ) {
				delete[] (byte *)stats;
				state = 99;
				return -1;
			}
			totalRows = stats->pViews[0].dwTotalViewRows;
			DWORD result = XGetOverlappedResult( &overlapped, &count, FALSE );
			if ( result != ERROR_SUCCESS ) {
				common->Printf( "Error in stats retrieval : %d, %d\n", result, XGetOverlappedExtendedError( &overlapped ) );
			}
			count = stats->pViews[0].dwNumRows;
			if ( count ) {
				rows[VX_LEADERBOARD_ROWS].xuid = stats->pViews[0].pRows[count - 1].xuid;
				rows[VX_LEADERBOARD_ROWS].name = stats->pViews[0].pRows[count - 1].szGamertag;
				rows[VX_LEADERBOARD_ROWS].rating = stats->pViews[0].pRows[count - 1].i64Rating;
				rows[VX_LEADERBOARD_ROWS].rank = stats->pViews[0].pRows[count - 1].dwRank;
				rows[VX_LEADERBOARD_ROWS].column1 = stats->pViews[0].pRows[count - 1].pColumns[0].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column2 = stats->pViews[0].pRows[count - 1].pColumns[1].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column3 = stats->pViews[0].pRows[count - 1].pColumns[2].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column4 = stats->pViews[0].pRows[count - 1].pColumns[3].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column5 = stats->pViews[0].pRows[count - 1].pColumns[4].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column6 = stats->pViews[0].pRows[count - 1].pColumns[5].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].column7 = stats->pViews[0].pRows[count - 1].pColumns[6].Value.i64Data;
				rows[VX_LEADERBOARD_ROWS].skill = 0;

				if ( count > 1 ) {
					// players without a rank go last
					for ( int i = 0; i < count; i++ ) {
						if ( stats->pViews[0].pRows[i].dwRank == 0 ) {
							stats->pViews[0].pRows[i].dwRank = -1;
						}
					}
					for ( int i = 0; i < count - 1; i++ ) {
						for ( int j = i + 1; j < count; j++ ) {
							if ( stats->pViews[0].pRows[j].dwRank < stats->pViews[0].pRows[i].dwRank ) {
								XUSER_STATS_ROW temp = stats->pViews[0].pRows[j];
								stats->pViews[0].pRows[j] = stats->pViews[0].pRows[i];
								stats->pViews[0].pRows[i] = temp;
							}
						}
					}
				}

				if ( firstRow > (int)( count - 11 ) ) {
					firstRow = count - 11;
				}
				if ( firstRow < 0 ) {
					firstRow = 0;
				}
				numRows = 0;
				for ( int i = firstRow; numRows < VX_LEADERBOARD_ROWS && i != count; i++ ) {
					if ( stats->pViews[0].pRows[i].dwRank == -1 ) {
						continue;
					}
					rows[numRows].xuid = stats->pViews[0].pRows[i].xuid;
					rows[numRows].name = stats->pViews[0].pRows[i].szGamertag;
					rows[numRows].rating = stats->pViews[0].pRows[i].i64Rating;
					rows[numRows].rank = stats->pViews[0].pRows[i].dwRank;
					rows[numRows].column1 = stats->pViews[0].pRows[i].pColumns[0].Value.i64Data;
					rows[numRows].column2 = stats->pViews[0].pRows[i].pColumns[1].Value.i64Data;
					rows[numRows].column3 = stats->pViews[0].pRows[i].pColumns[2].Value.i64Data;
					rows[numRows].column4 = stats->pViews[0].pRows[i].pColumns[3].Value.i64Data;
					rows[numRows].column5 = stats->pViews[0].pRows[i].pColumns[4].Value.i64Data;
					rows[numRows].column6 = stats->pViews[0].pRows[i].pColumns[5].Value.i64Data;
					rows[numRows].column7 = stats->pViews[0].pRows[i].pColumns[6].Value.i64Data;
					rows[numRows].skill = 0;
					numRows++;
				}
				delete[] (byte *)stats;
				state = 5;
			} else {
				delete[] (byte *)stats;
				rows[VX_LEADERBOARD_ROWS].rank = 0;
				state = 97;
			}
		}
		return -1;
	}

	if ( state == 5 ) {
		if ( leaderboardFlags & VX_LB_UNRANKED ) {
			state = 97;
		} else {
			memset( &statsSpec, 0, sizeof( statsSpec ) );
			memset( &overlapped, 0, sizeof( overlapped ) );
			if ( leaderboardFlags & VX_LB_BOARD_A ) {
				statsSpec.dwViewId = 0xFFFF0002;
			} else {
				statsSpec.dwViewId = 0xFFFF0003;
			}
			statsSpec.rgwColumnIds[0] = 61;
			statsSpec.dwNumColumnIds = 1;
			XUserGetXUID( ActiveController(), &statsXuids[0] );
			for ( int i = 0; i < numRows; i++ ) {
				statsXuids[i + 1] = rows[i].xuid;
			}
			statsSize = 0;
			XUserReadStats( 0, numRows + 1, statsXuids, 1, &statsSpec, &statsSize, stats, NULL );
			stats = (XUSER_STATS_READ_RESULTS *)new byte[statsSize];
			XUserReadStats( 0, numRows + 1, statsXuids, 1, &statsSpec, &statsSize, stats, &overlapped );
			state = 2;
		}
		return -1;
	}

	if ( state == 6 ) {
		if ( GetTickCount() > statsTime + 500 ) {
			XUID xuid;
			XUserGetXUID( ActiveController(), &xuid );
			XUserCreateStatsEnumeratorByXuid( 0, xuid, 1, 1, &statsSpec, &statsSize, &enumerator );
			stats = (XUSER_STATS_READ_RESULTS *)new byte[statsSize];
			memset( &overlapped, 0, sizeof( overlapped ) );
			XEnumerate( enumerator, stats, statsSize, NULL, &overlapped );
			state = 1;
		}
		return -1;
	}

	if ( state == 7 ) {
		if ( GetTickCount() > statsTime + 500 ) {
			XUserReadStats( 0, numFriends, friends, 1, &statsSpec, &statsSize, stats, NULL );
			stats = (XUSER_STATS_READ_RESULTS *)new byte[statsSize];
			statsTime = GetTickCount();
			state = 8;
		}
		return -1;
	}

	if ( state == 8 ) {
		if ( GetTickCount() > statsTime + 500 ) {
			XUserReadStats( 0, numFriends, friends, 1, &statsSpec, &statsSize, stats, &overlapped );
			state = 4;
		}
		return -1;
	}

	if ( state == 97 ) {
		statsTime = GetTickCount();
		state = 98;
		return -1;
	}

	if ( state == 98 ) {
		if ( GetTickCount() <= statsTime + 500 ) {
			return -1;
		}
		state = -1;
		return 0;
	}

	if ( state == 99 ) {
		state = -1;
		return 2;
	}

	return 1;
}

/*
=================
vxSaveGame::PollSlotNames

Sorts the enumerated saves into their slots, then opens each to read its map name and date
=================
*/
int vxSaveGame::PollSlotNames( void ) {
	DWORD	result;

	if ( !enumerating ) {
		return 0;
	}
	int controller = ActiveController();
	bool done = false;
	while ( !done ) {
		if ( state == 0 ) {
			if ( !XHasOverlappedIoCompleted( &overlapped ) ) {
				break;
			}
			XGetOverlappedResult( &overlapped, &numContent, FALSE );
			for ( int i = 0; i < VX_MAX_SAVES + 1; i++ ) {
				slots[i].szDisplayName[0] = 0;
			}
			for ( int i = 0; i < numContent; i++ ) {
				const char *name = content[i].szFileName;
				int number = atoi( &name[4] );
				if ( number == 0 && !strcmp( "save0", name ) ) {
					slots[VX_MAX_SAVES] = content[i];
				} else {
					slots[number - 1] = content[i];
				}
			}
			for ( int i = 0; i < VX_MAX_SAVES + 1; i++ ) {
				content[i] = slots[i];
			}
			state = 1;
			break;
		} else if ( state != VX_MAX_SAVES + 1 ) {
			if ( state > VX_MAX_SAVES + 1 ) {
				if ( !XHasOverlappedIoCompleted( &overlapped ) ) {
					break;
				}
				int i = state - 51;
				if ( XGetOverlappedResult( &overlapped, &result, FALSE ) == ERROR_FUNCTION_FAILED ) {
					wcscpy( content[i].szDisplayName, L"damaged" );
					state -= 49;
					continue;
				}
				HANDLE handle = CreateFile( "savedrive:\\mapdata.dat", GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
				if ( handle != INVALID_HANDLE_VALUE ) {
					FILETIME	time;
					char		mapName[60];
					DWORD		read;
	
					GetFileTime( handle, NULL, NULL, &time );
					FileTimeToLocalFileTime( &time, &saveTimes[i] );
					ReadFile( handle, mapName, sizeof( mapName ), &read, NULL );
					CloseHandle( handle );
					mapNames[i] = mapName;
				} else {
					wcscpy( content[i].szDisplayName, L"" );
				}
				XContentClose( "savedrive", NULL );
				state -= 49;
			} else {
				int i = state - 1;
				if ( content[i].szDisplayName[0] ) {
					memset( &overlapped, 0, sizeof( overlapped ) );
					XContentCreate( controller, "savedrive", &content[i], XCONTENTFLAG_OPENEXISTING, NULL, NULL, &overlapped );
					state += 50;
					return 0;
				}
				state++;
			}
		} else {
			CloseHandle( enumerator );
			enumerating = 0;
			state = -1;
			return 1;
		}
	}
	return 0;
}

/*
=================
vxSaveGame::StartSave
=================
*/
void vxSaveGame::StartSave( int slot, int size, const char *mapName ) {
	XCONTENT_DATA	data;
	ULARGE_INTEGER	contentSize;

	xenonSaveGame.bufferSize = size;
	int number = slot + 1;
	contentSize.HighPart = 0;
	contentSize.LowPart = VX_SAVE_SIZE;
	data.dwContentType = XCONTENTTYPE_SAVEDGAME;
	xenonSaveGame.loadDevice = data.DeviceID = xenonSaveGame.device;
	if ( number == VX_AUTOSAVE_SLOT + 1 ) {
		swprintf( data.szDisplayName, L"%S - %S", common->GetLanguageDict()->GetString( "#str_16386" ), mapName );
		xenonSaveGame.autosavePending = 1;
	} else {
		swprintf( data.szDisplayName, L"%S %d - %S", common->GetLanguageDict()->GetString( "#str_16388" ), number, mapName );
	}
	sprintf( data.szFileName, "save%d", number );
	int controller = ActiveController();
	memset( &xenonSaveGame.overlapped, 0, sizeof( xenonSaveGame.overlapped ) );
	XContentCreateEx( controller, "save", &data, XCONTENTFLAG_CREATEALWAYS | XCONTENTFLAG_NOPROFILE_TRANSFER, NULL, NULL, 0, contentSize, &xenonSaveGame.overlapped );
	xenonSaveGame.state = 1;
}

/*
=================
vxSaveGame::GetSlotDate
=================
*/
void vxSaveGame::GetSlotDate( int slot, WCHAR *text ) {
	SYSTEMTIME	time;

	if ( !content[slot].szDisplayName[0] ) {
		text[0] = 0;
		return;
	}
	if ( !wcscmp( content[slot].szDisplayName, L"damaged" ) ) {
		swprintf( text, L"%S", common->GetLanguageDict()->GetString( "#str_16379" ) );
		return;
	}
	FileTimeToSystemTime( &saveTimes[slot], &time );
	if ( XGetGameRegion() == XC_GAME_REGION_NA_ALL ) {
		swprintf( text, L"%d/%d/%02d - %d:%02d", time.wMonth, time.wDay, time.wYear % 100, time.wHour, time.wMinute );
	} else {
		swprintf( text, L"%d/%d/%02d - %d:%02d", time.wDay, time.wMonth, time.wYear % 100, time.wHour, time.wMinute );
	}
}

/*
=================
vxSaveGame::CreateAutosave

Reserves the space of the autosave
=================
*/
__declspec( noinline )	// retail keeps the call; the source form is a guess
void vxSaveGame::CreateAutosave( int size ) {
	XCONTENT_DATA	data;
	ULARGE_INTEGER	contentSize;

	if ( state == -1 ) {
		bufferSize = VX_SAVE_SIZE;
		contentSize.HighPart = 0;
		contentSize.LowPart = VX_SAVE_SIZE;
		data.dwContentType = XCONTENTTYPE_SAVEDGAME;
		data.DeviceID = autosaveDevice;
		swprintf( data.szDisplayName, L"%S", common->GetLanguageDict()->GetString( "#str_16386" ) );
		sprintf( data.szFileName, "save8" );
		int controller = ActiveController();
		memset( &overlapped, 0, sizeof( overlapped ) );
		XContentCreateEx( controller, "save", &data, XCONTENTFLAG_CREATEALWAYS | XCONTENTFLAG_NOPROFILE_TRANSFER, NULL, NULL, 0, contentSize, &overlapped );
		state = 1;
	}
}

/*
=================
vxLoadScreens::Find

The screen to show while loading a map: the first one that covers the map, from which on.
=================
*/
vxLoadScreen_t *vxLoadScreens::Find( const char *map, int which ) {
	if ( !numMaps || !numScreens ) {
		return NULL;
	}

	int index;
	for ( index = 0; index < numMaps; index++ ) {
		if ( maps[index] == map ) {
			break;
		}
	}
	if ( index == numMaps ) {
		index = 50;
	}

	SYSTEMTIME time;
	GetLocalTime( &time );
	int screen = time.wMilliseconds % numScreens;
	if ( which != -1 ) {
		screen = which % numScreens;
	}
	for ( int i = 0; i < 40; i++ ) {
		if ( screens[screen].firstMap <= index && screens[screen].lastMap >= index ) {
			return &screens[screen];
		}
		screen = ( screen + 1u ) % numScreens;
	}
	return NULL;
}
