/*
===============================================================================

	Venom's Xbox Live code (see vxLive.h). Written from retail; most of the class is
	not written yet.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include <xonline.h>
#include "vxLive.h"
#include "vxRenderDevice.h"
#include "vxUserState.h"
#include "../framework/Session_local.h"

struct vxNameValue_t {
	const char *		name;
	int					value;
};

// XENON: retail 0x82067C88, the si_GameType names Live sessions use
static const vxNameValue_t vxGameTypes[] = {
	{ "SinglePlayer",	0 },
	{ "Multiplayer",	1 },
	{ "Deathmatch",		2 },
	{ "Team DM",		3 },
};

// XENON: retail 0x82067C48, the built-in deathmatch maps
static const vxNameValue_t vxMaps[] = {
	{ "dmsalvagewalk",	0 },
	{ "dmshuttle1",		1 },
	{ "dmshuttle2",		2 },
	{ "dmsphere",		3 },
	{ "dmwallwalk2",	4 },
	{ "dmescher",		5 },
	{ "dmescher2",		6 },
	{ "dmroadhouse",	7 },
};

extern idCVar		g_VenomInputControllerID;

/*
===========
vxLive::GetInstance
===========
*/
vxLive *vxLive::GetInstance( void ) {
	static vxLive live;
	return &live;
}

/*
===========
vxLive::AsyncStopped
===========
*/
void vxLive::AsyncStopped( int code ) {
	common->Printf( "Async stopped (%d)!!\n", code );
	xenonUserState.asyncState = 2;
}

/*
===========
vxLive::OnInviteAccepted
===========
*/
void vxLive::OnInviteAccepted( DWORD controller ) {
	xenonUserState.inviteAccepted = 1;
	if ( controller != 99 ) {
		xenonUserState.inviteController = controller;
	}
}

/*
===========
vxLive::OnLiveConnectionChanged
===========
*/
void vxLive::OnLiveConnectionChanged( HRESULT hr ) {
	if ( hr == XONLINE_S_LOGON_CONNECTION_ESTABLISHED ) {
		xenonUserState.SetLiveConnected( 1 );
	} else {
		xenonUserState.SetLiveConnected( 0 );
	}
}

/*
===========
vxLive::OnStorageDevicesChanged
===========
*/
void vxLive::OnStorageDevicesChanged( void ) {
	xenonUserState.storageChanged = 1;
	xenonUserState.unknown74 = 0;
}

/*
===========
vxLive::OnSystemUI
===========
*/
void vxLive::OnSystemUI( BOOL open ) {
	xenonUserState.systemUIOpen = open;
	if ( xenonUserState.unknown24 == 0 && !open ) {
		xenonUserState.unknown24 = 1;
	}
}

/*
===========
ListLiveServers_f

Retail's command only fetches the instance; the listing itself is gone
===========
*/
static void ListLiveServers_f( const idCmdArgs &args ) {
	vxLive::GetInstance();
}

/*
===========
vxLive::Init

Start XNet, Winsock 2.2 and XOnline, wait for the title address and clear the session state
===========
*/
bool vxLive::Init( void ) {
	int result = XNetStartup( NULL );
	qos = NULL;
	nextQosTime = 0;
	bandwidthLevel = 8;
	unknown1F88 = 0;
	unknown202C = false;
	if ( result != 0 ) {
		DebugBreak();
	}
	session130 = INVALID_HANDLE_VALUE;
	session180 = INVALID_HANDLE_VALUE;
	if ( WSAStartup( MAKEWORD( 2, 2 ), &wsaData ) != 0 ) {
		DebugBreak();
	}
	if ( XOnlineStartup() != ERROR_SUCCESS ) {
		DebugBreak();
		return false;
	}
	while ( XNetGetTitleXnAddr( &xnaddr ) == XNET_GET_XNADDR_PENDING ) {
	}
	unknown30 = 0;
	controllerID = 0;
	cmdSystem->AddCommand( "listLiveServers", ListLiveServers_f, CMD_FL_SYSTEM, "lists all LiveServers" );
	unknown1D20 = 0;
	registration = 0;
	task = 0;
	unknown1F78 = 0;
	unknown7D = false;
	unknownA4 = 0;
	unknown1C68 = 0;
	notifyListener = XNotifyCreateListener( XNOTIFY_ALL );
	peers.Clear();
	unknownList1CA0.Clear();
	unknownList1CB0.Clear();
	mapEntries.Clear();
	unknown2038 = 0;
	unknown1C88 = 0;
	return true;
}

/*
===========
vxLive::UpdateBandwidth

While signed in to Live, probe the bandwidth every two minutes and keep it as a level
===========
*/
void vxLive::UpdateBandwidth( void ) {
	if ( XUserGetSigninState( g_VenomInputControllerID.GetInteger() ) != eXUserSigninState_SignedInToLive ) {
		if ( qos ) {
			XNetQosRelease( qos );
			qos = NULL;
		}
		return;
	}
	if ( !qos ) {
		if ( GetTickCount() > nextQosTime ) {
			nextQosTime = GetTickCount() + 120000;
			XNetQosServiceLookup( 0, NULL, &qos );
		}
		return;
	}
	if ( qos->axnqosinfo[0].bFlags & XNET_XNQOSINFO_COMPLETE ) {
		DWORD bitsPerSec = Min( qos->axnqosinfo[0].dwUpBitsPerSec, qos->axnqosinfo[0].dwDnBitsPerSec );
		if ( bitsPerSec < 32000 ) {
			bandwidthLevel = 2;
		} else if ( bitsPerSec < 48000 ) {
			bandwidthLevel = 3;
		} else if ( bitsPerSec < 64000 ) {
			bandwidthLevel = 4;
		} else if ( bitsPerSec < 80000 ) {
			bandwidthLevel = 5;
		} else if ( bitsPerSec < 96000 ) {
			bandwidthLevel = 6;
		} else if ( bitsPerSec < 112000 ) {
			bandwidthLevel = 7;
		} else {
			bandwidthLevel = 8;
		}
		XNetQosRelease( qos );
		qos = NULL;
	}
}

/*
===========
vxLive::GameTypeIndex
===========
*/
int vxLive::GameTypeIndex( const char *gameType ) {
	for ( unsigned int i = 0; i < sizeof( vxGameTypes ) / sizeof( vxGameTypes[0] ); i++ ) {
		if ( !idStr::Icmp( gameType, vxGameTypes[i].name ) ) {
			return vxGameTypes[i].value;
		}
	}
	return -1;
}

/*
===========
vxLive::MapName
===========
*/
const char *vxLive::MapName( int map ) {
	for ( unsigned int i = 0; i < sizeof( vxMaps ) / sizeof( vxMaps[0] ); i++ ) {
		if ( vxMaps[i].value == map ) {
			return vxMaps[i].name;
		}
	}
	for ( int i = 0; i < mapEntries.Num(); i++ ) {
		if ( mapEntries[i]->id == map ) {
			return mapEntries[i]->name.c_str();
		}
	}
	return "Unknown";
}

/*
===========
vxLive::MapIndex
===========
*/
int vxLive::MapIndex( const char *map ) {
	idStr name = map;
	name.StripPath();
	for ( unsigned int i = 0; i < sizeof( vxMaps ) / sizeof( vxMaps[0] ); i++ ) {
		if ( !idStr::Icmp( name, vxMaps[i].name ) ) {
			return vxMaps[i].value;
		}
	}
	for ( int i = 0; i < mapEntries.Num(); i++ ) {
		if ( !idStr::Icmp( name, mapEntries[i]->name ) ) {
			return mapEntries[i]->id;
		}
	}
	return -1;
}

/*
===========
vxLive::OnInputDevicesChanged

A removed controller opens the start menu, or flags it for when no menu is up
===========
*/
void vxLive::OnInputDevicesChanged( void ) {
	XINPUT_CAPABILITIES caps;

	int controller = g_VenomInputControllerID.GetInteger();
	if ( controller < 0 ) {
		return;
	}
	if ( XInputGetCapabilities( controller, XINPUT_FLAG_GAMEPAD, &caps ) == ERROR_DEVICE_NOT_CONNECTED ) {
		if ( sessLocal.insideExecuteMapChange ) {
			xenonUserState.controllerRemoved = true;
		} else if ( sessLocal.mapSpawned ) {
			if ( sessLocal.guiActive ) {
				xenonUserState.controllerRemoved = true;
			} else {
				int gameType = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) );
				if ( gameType != 0 && gameType != -1 ) {
					idAsyncNetwork::ExecuteSessionCommand( "game_startmenu" );
				} else {
					sessLocal.StartMenu( false );
				}
			}
		}
	} else {
		xenonUserState.controllerRemoved = false;
	}
}

/*
===========
vxLive::OnProfileSettingChanged
===========
*/
void vxLive::OnProfileSettingChanged( void ) {
}

/*
===========
vxLive::OnMuteListChanged
===========
*/
void vxLive::OnMuteListChanged( void ) {
}

/*
===========
vxLive::OnVoiceChatAway
===========
*/
void vxLive::OnVoiceChatAway( void ) {
}

/*
===========
vxLive::OnXMPStateChanged
===========
*/
void vxLive::OnXMPStateChanged( void ) {
}

/*
===========
vxLive::NewNonce
===========
*/
ULONGLONG vxLive::NewNonce( void ) {
	XNetRandom( (BYTE *)&nonce, sizeof( nonce ) );
	return nonce;
}

/*
===========
vxLive::OnXMPControllerChanged

The game's music plays only while the title has the media player
===========
*/
void vxLive::OnXMPControllerChanged( BOOL titleHasControl ) {
	if ( titleHasControl ) {
		cvarSystem->SetCVarFloat( "s_XMPVolumeMod", 1.0f );
	} else {
		cvarSystem->SetCVarFloat( "s_XMPVolumeMod", 0.0f );
	}
}

/*
===========
vxLive::StartJoinLocal
===========
*/
void vxLive::StartJoinLocal( void ) {
	memset( &taskOverlapped, 0, sizeof( taskOverlapped ) );
	taskOverlapped.dwCompletionContext = 2;
	task = 2;
	XSessionJoinLocal( session130, 1, (const DWORD *)&controllerID, (const BOOL *)&unknown1C60, NULL );
}

/*
===========
vxLive::OnSigninChanged
===========
*/
void vxLive::OnSigninChanged( void ) {
	xenonUserState.SigninChanged( true );
}

/*
===========
vxLive::ProcessNotifications
===========
*/
void vxLive::ProcessNotifications( void ) {
	DWORD id;
	ULONG_PTR param;

	while ( XNotifyGetNext( notifyListener, 0, &id, &param ) ) {
		switch ( id ) {
			case XN_SYS_UI:
				OnSystemUI( param );
				break;
			case XN_SYS_SIGNINCHANGED:
				OnSigninChanged();
				break;
			case XN_SYS_STORAGEDEVICESCHANGED:
				OnStorageDevicesChanged();
				break;
			case XN_SYS_PROFILESETTINGCHANGED:
				OnProfileSettingChanged();
				break;
			case XN_SYS_MUTELISTCHANGED:
				OnMuteListChanged();
				break;
			case XN_SYS_INPUTDEVICESCHANGED:
				OnInputDevicesChanged();
				break;
			case XN_LIVE_CONNECTIONCHANGED:
				OnLiveConnectionChanged( param );
				break;
			case XN_LIVE_INVITE_ACCEPTED:
				OnInviteAccepted( param );
				break;
			case XN_XMP_STATECHANGED:
				OnXMPStateChanged();
				break;
			case XN_LIVE_VOICECHAT_AWAY:
				OnVoiceChatAway();
				break;
			case XN_XMP_PLAYBACKCONTROLLERCHANGED:
				OnXMPControllerChanged( param );
				break;
		}
	}
}

/*
===========
vxLive::LeaveSession
===========
*/
void vxLive::LeaveSession( void ) {
	peers.Clear();
	unknownList1CB0.Clear();
	unknownList1CA0.Clear();
	if ( idAsyncNetwork::IsActive() ) {
		idAsyncNetwork::Shutdown();
	}
	EndSession( false, false );
}

/*
===========
vxLive::RunFrame

Nothing but the second update runs while the loading-screen thread is up
===========
*/
void vxLive::RunFrame( void ) {
	controllerID = g_VenomInputControllerID.GetInteger();
	if ( !renderDevice.unknown42 ) {
		UpdateBandwidth();
		ProcessNotifications();
		VenomLive8E80();
		VenomLive1ED0();
	}
	VenomLive2FB8();
	if ( !renderDevice.unknown42 ) {
		VenomLive6BD8();
	}
}

/*
===========
vxLive::StartSession
===========
*/
void vxLive::StartSession( void ) {
	if ( !unknown7D ) {
		return;
	}
	if ( unknown7C ) {
		if ( ranked ) {
			startTime = Sys_Milliseconds();
			unknownA4 = 5;
		} else {
			unknownA4 = 8;
			XSessionStart( session130, 0, NULL );
			common->Printf( "XSession Started (standard)\n" );
		}
	} else {
		if ( ranked ) {
			memset( &taskOverlapped, 0, sizeof( taskOverlapped ) );
			registrationSize = 0;
			XSessionArbitrationRegister( session130, 0, nonce, &registrationSize, NULL, NULL );
			registration = (XSESSION_REGISTRATION_RESULTS *)new byte[registrationSize];
			memset( &taskOverlapped, 0, sizeof( taskOverlapped ) );
			task = 8;
			DWORD result = XSessionArbitrationRegister( session130, 0, nonce, &registrationSize, registration, &taskOverlapped );
			if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
				SessionFailed();
				return;
			}
			unknown1C68 = 4;
		} else {
			unknown1C68 = 6;
			XSessionStart( session130, 0, NULL );
			common->Printf( "XSession Started (standard)\n" );
		}
	}
}

/*
===========
vxLive::ClientHeard
===========
*/
void vxLive::ClientHeard( int num ) {
	if ( !unknown7C ) {
		hostHeardTime = Sys_Milliseconds();
		return;
	}
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->clientNum == num ) {
			peers[i]->heardTime = Sys_Milliseconds();
			return;
		}
	}
}

/*
===========
vxLive::SessionFailed

Back to the main menu, with the reason for it to show
===========
*/
void vxLive::SessionFailed( void ) {
	bool inGame = ( unknownA4 > 2 || unknown1C68 > 2 );

	EndSession( false, true );
	if ( xenonUserState.asyncState == 1 || xenonUserState.asyncState == 0 ) {
		AsyncStopped( 0 );
	}
	task = 0;
	unknown1F78 = 0;
	unknown7D = false;
	unknownA4 = 0;
	unknown1C68 = 0;
	peers.Clear();
	unknownList1CA0.Clear();
	unknownList1CB0.Clear();
	if ( xenonUserState.signinToggled ) {
		xenonMenuReason.reason = 6;
		xenonMenuReason.param = 6;
	} else {
		xenonMenuReason.reason = 8;
		xenonMenuReason.param = 4;
	}
	if ( inGame ) {
		cmdSystem->BufferCommandText( CMD_EXEC_NOW, "disconnect" );
	} else {
		sessLocal.StartWipe( "wipeMaterial", true );
		sessLocal.CompleteWipe();
		sessLocal.Stop();
		uiManager->Reload( true );
		sessLocal.StartMenu( true );
	}
}
