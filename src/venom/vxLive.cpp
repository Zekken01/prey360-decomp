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
#include "vxPlayerList.h"
#include "vxRenderDevice.h"
#include "vxStats.h"
#include "vxUserState.h"
#include "vxVoice.h"
#include "../framework/Session_local.h"
#include "../game/Game_local.h"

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

vxSearchHosts_t		xenonSearchHosts;
bool				xenonMapKnown[64];

/*
===========
vxSearchHosts_t::FindHost
===========
*/
XUID vxSearchHosts_t::FindHost( int result ) {
	for ( int i = 0; i < num; i++ ) {
		if ( results[i] == result ) {
			return xuids[i];
		}
	}
	return 0;
}

/*
===========
vxSearchHosts_t::Add
===========
*/
void vxSearchHosts_t::Add( int result, XUID xuid ) {
	if ( num < VX_MAX_SEARCH_HOSTS ) {
		results[num] = result;
		xuids[num] = xuid;
		num++;
	}
}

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
vxLive::InLobby
===========
*/
byte vxLive::InLobby( void ) {
	if ( isHost ) {
		return hostState == 2;
	}
	return ClientInLobby();
}

/*
===========
vxLive::ClientInLobby
===========
*/
byte vxLive::ClientInLobby( void ) {
	return local.state == 2;
}

/*
===========
vxLive::ReadQuickWeapons

Retail passes the controller where the title id goes, so it always reads controller 0's profile
===========
*/
void vxLive::ReadQuickWeapons( void ) {
	DWORD size = 0;
	DWORD setting = XPROFILE_TITLE_SPECIFIC2;

	if ( XUserReadProfileSettings( local.controllerID, 0, 1, &setting, &size, NULL, NULL ) != ERROR_INSUFFICIENT_BUFFER ) {
		return;
	}
	XUSER_READ_PROFILE_SETTING_RESULT *result = (XUSER_READ_PROFILE_SETTING_RESULT *)new byte[size];
	if ( XUserReadProfileSettings( local.controllerID, 0, 1, &setting, &size, result, NULL ) != ERROR_SUCCESS ) {
		return;
	}
	int *weapons = (int *)result->pSettings->data.binary.pbData;
	if ( weapons ) {
		cvarSystem->SetCVarInteger( "QuickWeaponCVar0", weapons[0] );
		cvarSystem->SetCVarInteger( "QuickWeaponCVar1", weapons[1] );
		cvarSystem->SetCVarInteger( "QuickWeaponCVar2", weapons[2] );
		cvarSystem->SetCVarInteger( "QuickWeaponCVar3", weapons[3] );
	}
}

/*
===========
vxLive::GetPeer
===========
*/
vxPeer_t *vxLive::GetPeer( int num ) {
	if ( local.clientNum == num ) {
		return &local;
	}
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->clientNum == num ) {
			return peers[i];
		}
	}
	return NULL;
}

/*
===========
vxLive::WriteQuickWeapons
===========
*/
void vxLive::WriteQuickWeapons( void ) {
	int weapons[4];
	XUSER_PROFILE_SETTING setting;

	if ( XUserGetSigninState( g_VenomInputControllerID.GetInteger() ) == eXUserSigninState_NotSignedIn ) {
		return;
	}
	weapons[0] = cvarSystem->GetCVarInteger( "QuickWeaponCVar0" );
	weapons[1] = cvarSystem->GetCVarInteger( "QuickWeaponCVar1" );
	weapons[2] = cvarSystem->GetCVarInteger( "QuickWeaponCVar2" );
	weapons[3] = cvarSystem->GetCVarInteger( "QuickWeaponCVar3" );
	setting.dwSettingId = XPROFILE_TITLE_SPECIFIC2;
	setting.data.type = XUSER_DATA_TYPE_BINARY;
	setting.data.binary.cbData = sizeof( weapons );
	setting.data.binary.pbData = (PBYTE)weapons;
	XUserWriteProfileSettings( local.controllerID, 1, &setting, NULL );
}

/*
===========
vxLive::SetScore

In Team DM the last two are the player's team score and whether that team is not behind
===========
*/
void vxLive::SetScore( int num, int score0, int score1, int score2, int score3 ) {
	bool teamGame = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) == 3;

	if ( num < 0 || num > peers.Num() ) {
		return;
	}
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->clientNum == num ) {
			peers[i]->score[0] = score0;
			peers[i]->score[1] = score1;
			if ( teamGame ) {
				if ( peers[i]->team == 0 ) {
					peers[i]->score[2] = teamScores[0];
					peers[i]->score[3] = teamScores[0] >= teamScores[1];
				} else {
					peers[i]->score[2] = teamScores[1];
					peers[i]->score[3] = teamScores[1] >= teamScores[0];
				}
			} else {
				peers[i]->score[2] = score2;
				peers[i]->score[3] = score3;
			}
			return;
		}
	}
	if ( local.clientNum == num ) {
		local.score[0] = score0;
		local.score[1] = score1;
		if ( teamGame ) {
			if ( local.team == 0 ) {
				local.score[2] = teamScores[0];
				local.score[3] = teamScores[0] >= teamScores[1];
			} else {
				local.score[2] = teamScores[1];
				local.score[3] = teamScores[1] >= teamScores[0];
			}
		} else {
			local.score[2] = score2;
			local.score[3] = score3;
		}
	}
}

/*
===========
vxLive::SetQosMap
===========
*/
void vxLive::SetQosMap( const char *map ) {
	if ( !isHost ) {
		return;
	}
	int i;
	for ( i = strlen( map ); i > 0; i-- ) {
		if ( map[i] == '\\' || map[i] == '/' ) {
			i++;
			break;
		}
	}
	sprintf( qosData.mapName, map + i );
	sprintf( qosData.version, VX_LIVE_VERSION );
	if ( XUserGetSigninState( g_VenomInputControllerID.GetInteger() ) == eXUserSigninState_SignedInToLive && !cvarSystem->GetCVarBool( "net_LANServer" ) ) {
		XNetQosListen( &info194.sessionID, (const BYTE *)&qosData, sizeof( qosData ), 4096, XNET_QOS_LISTEN_ENABLE | XNET_QOS_LISTEN_SET_DATA );
	}
}

/*
===========
vxLive::SetTeam
===========
*/
void vxLive::SetTeam( char team ) {
	local.team = team;
	if ( !ranked ) {
		local.ready = false;
		xenonPlayerList.SetReady( local.xuid, false );
	}
	xenonPlayerList.RemovePlayer( local.xuid );
	xenonPlayerList.AddPlayer( local.name, local.xuid, local.team == 0 );
	if ( local.team == 0 ) {
		cvarSystem->SetCVarString( "ui_team", "Red" );
	} else {
		cvarSystem->SetCVarString( "ui_team", "Blue" );
	}
}

/*
===========
vxLive::SendPeerInfo
===========
*/
void vxLive::SendPeerInfo( netadr_t from, const idBitMsg &msg ) {
	XUID xuid;

	msg.ReadData( &xuid, sizeof( xuid ) );

	idBitMsg outMsg;
	byte buffer[MAX_MESSAGE_SIZE];
	netadr_t to;
	to.port = VX_PORT_CLIENT;
	to.type = NA_IP;
	memcpy( to.ip, from.ip, sizeof( to.ip ) );
	outMsg.Init( buffer, sizeof( buffer ) );
	outMsg.WriteString( "IR" );
	if ( local.xuid == xuid ) {
		outMsg.WriteData( &local.xuid, sizeof( local.xuid ) );
		outMsg.WriteString( local.name, sizeof( local.name ) );
		outMsg.WriteData( &local.xnaddr, sizeof( local.xnaddr ) );
		outMsg.WriteByte( local.privateSlot );
		port1.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
		return;
	}
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->xuid == xuid ) {
			outMsg.WriteData( &peers[i]->xuid, sizeof( peers[i]->xuid ) );
			outMsg.WriteString( peers[i]->name, sizeof( peers[i]->name ) );
			outMsg.WriteData( &peers[i]->xnaddr, sizeof( peers[i]->xnaddr ) );
			outMsg.WriteByte( peers[i]->privateSlot );
			port1.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
		}
	}
}

/*
===========
vxLive::ReadPeerState
===========
*/
void vxLive::ReadPeerState( netadr_t from, const idBitMsg &msg ) {
	XUID xuid;
	ULONGLONG contentMask;

	msg.ReadData( &xuid, sizeof( xuid ) );
	bool ready = ( msg.ReadByte() > 0 ) ? true : false;
	int team = msg.ReadByte();
	int clientNum = msg.ReadLong();
	msg.ReadData( &contentMask, sizeof( contentMask ) );
	int state = msg.ReadByte();
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->xuid == xuid ) {
			peers[i]->heardTime = Sys_Milliseconds();
			peers[i]->ready = ready;
			peers[i]->state = state;
			peers[i]->clientNum = clientNum;
			peers[i]->contentMask = contentMask;
			if ( peers[i]->team != team ) {
				peers[i]->team = team;
				xenonPlayerList.RemovePlayer( xuid );
				xenonPlayerList.AddPlayer( peers[i]->name, xuid, peers[i]->team == 0 );
			}
			xenonPlayerList.SetReady( xuid, ready );
		}
	}
}

/*
===========
vxLive::ReadLobbyState
===========
*/
void vxLive::ReadLobbyState( const idBitMsg &msg ) {
	SetTeam( msg.ReadLong() );
	int numPrivate = msg.ReadChar();
	int numPublic = msg.ReadChar();
	int type = msg.ReadLong();
	if ( joinedByInvite ) {
		XSessionModify( session180, sessionFlags, (char)numPublic, (char)numPrivate, NULL );
		XUserSetContext( local.controllerID, X_CONTEXT_GAME_MODE, type );
		cvarSystem->SetCVarString( "si_GameType", vxGameTypes[type].name );
		if ( type == 3 ) {
			statsViews[0] = 6;
			statsViews[1] = 5;
			statsViews[2] = 4;
			skillView = 0xFFFE0003;
		} else {
			statsViews[0] = 14;
			statsViews[1] = 1;
			statsViews[2] = 10;
			skillView = 0xFFFE0002;
		}
		joinedByInvite = false;
	}
	local.state = 2;
	hostHeardTime = Sys_Milliseconds();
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
	xenonUserState.SetInvite( 1, controller );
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
	do {	// leaves early, so the linker does not inline the start alone
		if ( xenonUserState.unknown24 != 0 || open ) {
			break;
		}
		xenonUserState.unknown24 = 1;
	} while ( 0 );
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
	resultsQos = NULL;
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
	Net_WaitForTitleXnAddr( &xnaddr );
	inAddr.s_addr = 0;
	local.controllerID = 0;
	cmdSystem->AddCommand( "listLiveServers", ListLiveServers_f, CMD_FL_SYSTEM, "lists all LiveServers" );
	searchResults = NULL;
	registration = 0;
	task = 0;
	searchTask = 0;
	active = false;
	hostState = 0;
	local.state = 0;
	notifyListener = XNotifyCreateListener( XNOTIFY_ALL );
	peers.Clear();
	joinTasks.Clear();
	statsTasks.Clear();
	mapEntries.Clear();
	hostContentMask = 0;
	local.contentMask = 0;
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
		DWORD down = qos->axnqosinfo[0].dwDnBitsPerSec;
		DWORD bitsPerSec = qos->axnqosinfo[0].dwUpBitsPerSec;
		if ( down < bitsPerSec ) {
			bitsPerSec = down;
		}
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
vxLive::AnswerSearch
===========
*/
void vxLive::AnswerSearch( netadr_t from, const idBitMsg &msg ) {
	ULONGLONG searchNonce;
	idBitMsg outMsg;
	byte buffer[MAX_MESSAGE_SIZE];
	netadr_t to;

	msg.ReadData( &searchNonce, sizeof( searchNonce ) );
	if ( peers.Num() + 1 < lobbyPublicSlots + lobbyPrivateSlots ) {
		outMsg.Init( buffer, sizeof( buffer ) );
		outMsg.SetSize( 0 );
		outMsg.WriteString( "SLQR" );
		outMsg.WriteData( &searchNonce, sizeof( searchNonce ) );
		outMsg.WriteLong( sizeof( local.wideName ) );
		outMsg.WriteData( local.name, sizeof( local.wideName ) );
		outMsg.WriteLong( peers.Num() + 1 );
		int gameType = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) );
		outMsg.WriteBits( gameType, 32 );
		outMsg.WriteLong( map );
		outMsg.WriteData( &info194, sizeof( info194 ) );
		int maxPlayers = cvarSystem->GetCVarInteger( "si_maxPlayers" );
		outMsg.WriteBits( maxPlayers, 32 );
		outMsg.WriteData( &qosData, sizeof( qosData ) );
		outMsg.WriteString( VX_LIVE_VERSION );
		outMsg.WriteData( &local.contentMask, sizeof( local.contentMask ) );
		to.port = VX_PORT_SEARCH;
		to.type = NA_IP;
		*(DWORD *)to.ip = INADDR_BROADCAST;
		port2.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
	}
}

/*
===========
vxLive::ReadSearchAnswer
===========
*/
void vxLive::ReadSearchAnswer( netadr_t from, const idBitMsg &msg ) {
	idStr line;
	idStr version;
	ULONGLONG searchNonce;
	char versionText[32];
	char mapName[64];

	msg.ReadData( &searchNonce, sizeof( searchNonce ) );
	if ( searchNonce == nonce ) {
		char *hostName = results[numResults].hostName;
		memset( hostName, 0, sizeof( results[numResults].hostName ) );
		int length = msg.ReadLong();
		msg.ReadData( results[numResults].hostName, length );
		results[numResults].numPlayers = msg.ReadLong();
		results[numResults].gameType = msg.ReadLong();
		results[numResults].map = msg.ReadLong();
		msg.ReadData( &results[numResults].info, sizeof( results[numResults].info ) );
		results[numResults].maxPlayers = msg.ReadLong();
		msg.ReadData( mapName, sizeof( mapName ) );
		msg.ReadString( versionText, sizeof( versionText ) );
		version = versionText;
		msg.ReadData( &results[numResults].contentMask, sizeof( results[numResults].contentMask ) );
		if ( version == VX_LIVE_VERSION ) {
			line += "mtr_goodqos";
			line += "\t";
			if ( ( local.contentMask & results[numResults].contentMask ) == results[numResults].contentMask ) {
				line += "mtr_blank";
			} else {
				line += "mtr_warning";
			}
			line += "\t";
			line += results[numResults].hostName;
			line += "\t";
			line += va( "%i/%i\t", results[numResults].numPlayers, results[numResults].maxPlayers );
			line += va( "%s", sessLocal.GetMapNameFromFilename( mapName ) );
			line += "\t";
			line += va( "%i", results[numResults].map );
			line += "\t";
			xenonMapKnown[numResults] = MapIndex( mapName ) != -1;
			resultsGUI->Add( numResults++, line );
		} else {
			common->Printf( "Mismatched BuildVersion.  Current: %s   Server: %s\n", VX_LIVE_VERSION, version );
		}
	}
}

/*
===========
vxLive::EndSession
===========
*/
void vxLive::EndSession( bool notifyPeers, bool keepHandles ) {
	if ( !active ) {
		return;
	}
	if ( isHost && XUserGetSigninState( g_VenomInputControllerID.GetInteger() ) == eXUserSigninState_SignedInToLive && !cvarSystem->GetCVarBool( "net_LANServer" ) ) {
		XNetQosListen( &info194.sessionID, NULL, 0, 4096, XNET_QOS_LISTEN_RELEASE );
	}
	WriteQuickWeapons();
	xenonVoice.Shutdown();

	idBitMsg outMsg;
	byte buffer[MAX_MESSAGE_SIZE];
	netadr_t to;
	outMsg.Init( buffer, sizeof( buffer ) );
	if ( notifyPeers && !unknown2048 ) {
		if ( isHost ) {
			outMsg.WriteString( "SQUIT" );
			outMsg.WriteByte( 0 );
			to.type = NA_IP;
			to.port = VX_PORT_CLIENT;
			for ( int i = 0; i < peers.Num(); i++ ) {
				*(DWORD *)to.ip = peers[i]->inAddr.s_addr;
				port1.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
			}
		} else {
			outMsg.WriteString( "QUIT" );
			outMsg.WriteData( &local.xuid, sizeof( local.xuid ) );
			to.type = NA_IP;
			to.port = VX_PORT_HOST;
			*(DWORD *)to.ip = hostAddr.s_addr;
			port0.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
		}
	}
	if ( registration ) {
		delete registration;
	}
	registration = NULL;
	if ( port0.GetPort() ) {
		port0.Close();
	}
	if ( port1.GetPort() ) {
		port1.Close();
	}
	if ( port2.GetPort() ) {
		port2.Close();
	}
	if ( session180 != INVALID_HANDLE_VALUE && !keepHandles ) {
		XSessionEnd( session180, NULL );
		XSessionDelete( session180, NULL );
		CloseHandle( session180 );
	}
	session180 = INVALID_HANDLE_VALUE;
	if ( session130 != INVALID_HANDLE_VALUE && !keepHandles ) {
		XSessionEnd( session130, NULL );
		XSessionDelete( session130, NULL );
		CloseHandle( session130 );
	}
	session130 = INVALID_HANDLE_VALUE;
	active = false;
	peers.DeleteContents( true );
	hostState = 0;
	local.state = 0;
	idAsyncNetwork::Stop();
	XUserSetContext( local.controllerID, X_CONTEXT_PRESENCE, 0 );
}

/*
===========
vxLive::Disconnect7
===========
*/
void vxLive::Disconnect7( netadr_t from, const idBitMsg &msg ) {
	EndSession( false, false );
	xenonMenuReason.reason = 7;
	xenonMenuReason.param = 7;
	cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "disconnect" );
}

/*
===========
vxLive::Disconnect1
===========
*/
void vxLive::Disconnect1( netadr_t from, const idBitMsg &msg ) {
	EndSession( false, false );
	xenonMenuReason.reason = 7;
	xenonMenuReason.param = 1;
	cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "disconnect" );
}

/*
===========
vxLive::ToggleReady
===========
*/
void vxLive::ToggleReady( void ) {
	if ( MapIndex( cvarSystem->GetCVarString( "si_map" ) ) == -1 && !local.ready ) {
		return;
	}
	if ( ranked ) {
		if ( isHost ) {
			local.ready = !local.ready;
		}
	} else {
		local.ready = !local.ready;
	}
	xenonPlayerList.SetReady( local.xuid, local.ready );
	if ( isHost && local.ready ) {
		local.score[0] = 0;
		local.score[1] = 0;
		local.score[2] = 0;
		local.score[3] = 0;
		for ( int i = 0; i < peers.Num(); i++ ) {
			peers[i]->score[0] = 0;
			peers[i]->score[1] = 0;
			peers[i]->score[2] = 0;
			peers[i]->score[3] = 0;
		}
		if ( cvarSystem->GetCVarBool( "net_LANServer" ) ) {
			HostSystemLinkGame();
		} else {
			if ( ranked ) {
				XNetQosListen( &info194.sessionID, NULL, 0, 4096, XNET_QOS_LISTEN_RELEASE );
			}
			HostGame();
		}
		hostState = 3;
	}
}

/*
===========
vxLive::NewJoinTask
===========
*/
ID_INLINE vxJoinTask_t *vxLive::NewJoinTask( int num, int joining ) {
	vxJoinTask_t *joinTask = new vxJoinTask_t;
	memset( &joinTask->overlapped, 0, sizeof( joinTask->overlapped ) );
	joinTask->joining = joining;
	joinTask->privateSlot = peers[num]->privateSlot;
	joinTask->xuid = peers[num]->xuid;
	joinTask->unknown30 = 0;
	joinTask->nameHash = idStr::Hash( peers[num]->name );
	joinTask->overlapped.dwCompletionContext = joinTask->nameHash;
	return joinTask;
}

ID_INLINE vxJoinTask_t *vxLive::NewPublicJoinTask( int num ) {
	vxJoinTask_t *joinTask = new vxJoinTask_t;
	memset( &joinTask->overlapped, 0, sizeof( joinTask->overlapped ) );
	joinTask->joining = 1;
	joinTask->privateSlot = FALSE;
	joinTask->xuid = peers[num]->xuid;
	joinTask->unknown30 = 0;
	joinTask->nameHash = idStr::Hash( peers[num]->name );
	joinTask->overlapped.dwCompletionContext = joinTask->nameHash;
	return joinTask;
}

/*
===========
vxLive::RemovePeer

A player who leaves a ranked match in progress loses it: the match writes his result.
===========
*/
void vxLive::RemovePeer( int num ) {
	DWORD result;

	if ( isHost && idAsyncNetwork::server.IsActive() ) {
		if ( peers[num]->state >= 3 && peers[num]->state <= 6 && peers[num]->clientNum > -1 ) {
			idAsyncNetwork::server.DropClient( peers[num]->clientNum, "#str_07138" );
		}
	}
	if ( ranked && session130 != INVALID_HANDLE_VALUE && ( ( isHost && hostState >= 8 ) || ( !isHost && local.state >= 6 ) ) ) {
		vxStatsTask_t *statsTask = new vxStatsTask_t;
		statsTask->unknown128 = true;
		statsTask->leaving = true;
		statsTask->xuid = peers[num]->xuid;
		statsTask->skill[0].dwPropertyId = X_PROPERTY_RELATIVE_SCORE;
		statsTask->skill[0].value.nData = 0;
		statsTask->skill[0].value.type = XUSER_DATA_TYPE_INT32;
		statsTask->skill[1].dwPropertyId = X_PROPERTY_SESSION_TEAM;
		statsTask->skill[1].value.type = XUSER_DATA_TYPE_INT32;
		int team;
		if ( GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) == 3 ) {
			team = idStr::Hash( cvarSystem->GetCVarString( "ui_team" ) );
		} else {
			team = idStr::Hash( local.name );
		}
		statsTask->skill[1].value.nData = team;
		statsTask->stats[0].dwPropertyId = 0x2000000D;
		statsTask->stats[0].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[0].value.i64Data = 0;
		statsTask->stats[1].dwPropertyId = 0x2000000E;
		statsTask->stats[1].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[1].value.i64Data = 0;
		statsTask->stats[2].dwPropertyId = 0x2000000F;
		statsTask->stats[2].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[2].value.i64Data = 0;
		statsTask->stats[3].dwPropertyId = 0x20000010;
		statsTask->stats[3].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[3].value.i64Data = 0;
		statsTask->stats[4].dwPropertyId = 0x20000011;
		statsTask->stats[4].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[4].value.i64Data = 0;
		statsTask->views[0].dwNumProperties = 2;
		statsTask->views[0].dwViewId = skillView;
		statsTask->views[0].pProperties = statsTask->skill;
		statsTask->views[1].dwNumProperties = 5;
		statsTask->views[1].dwViewId = statsViews[0];
		statsTask->views[1].pProperties = statsTask->stats;
		statsTask->views[2].dwNumProperties = 5;
		statsTask->views[2].dwViewId = statsViews[1];
		statsTask->views[2].pProperties = statsTask->stats;
		statsTask->views[3].dwNumProperties = 5;
		statsTask->views[3].dwViewId = statsViews[2];
		statsTask->views[3].pProperties = statsTask->stats;
		XOVERLAPPED *overlapped = &statsTask->overlapped;
		memset( overlapped, 0, sizeof( XOVERLAPPED ) );
		result = XSessionWriteStats( session130, statsTask->xuid, 4, statsTask->views, &statsTask->overlapped );
		if ( result != ERROR_IO_PENDING && result != ERROR_SUCCESS ) {
			SessionFailed();
			return;
		}
		statsTasks.Append( statsTask );
	} else {
		vxJoinTask_t *joinTask = NewJoinTask( num, 0 );
		result = XSessionLeaveRemote( session180, 1, &joinTask->xuid, &joinTask->overlapped );
		if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
			delete joinTask;
			SessionFailed();
			return;
		}
		joinTasks.Append( joinTask );
		if ( session130 != INVALID_HANDLE_VALUE ) {
			joinTask = NewJoinTask( num, 0 );
			result = XSessionLeaveRemote( session130, 1, &joinTask->xuid, &joinTask->overlapped );
			if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
				delete joinTask;
				SessionFailed();
				return;
			}
			joinTasks.Append( joinTask );
		}
	}
	xenonVoice.RemovePlayer( peers[num]->xuid );
	xenonPlayerList.RemovePlayer( peers[num]->xuid );
	delete peers[num];
	peers.RemoveIndex( num );
}

/*
===========
vxLive::CheckTimeouts
===========
*/
void vxLive::CheckTimeouts( void ) {
	if ( active && !unknown2048 ) {
		int time = Sys_Milliseconds();
		if ( isHost ) {
			for ( int i = 0; i < peers.Num(); i++ ) {
				if ( time - peers[i]->heardTime > 15000 ) {
					peers[i]->connectState = 3;
					common->Printf( "LobbyTimeOut : Client %s Timed out\n", peers[i]->name );
					RemovePeer( i );
					i = 0;
				}
			}
			if ( ranked ) {
				int allReady = false;
				if ( hostState == 5 ) {
					allReady = true;
					for ( int i = 0; i < peers.Num(); i++ ) {
						if ( peers[i]->state != 5 ) {
							allReady = false;
						}
					}
					if ( (DWORD)( Sys_Milliseconds() - startTime ) > 120000 ) {
						idBitMsg outMsg;
						byte buffer[MAX_MESSAGE_SIZE];
						netadr_t to;
						outMsg.Init( buffer, sizeof( buffer ) );
						outMsg.WriteString( "SQUIT" );
						outMsg.WriteByte( 1 );
						to.type = NA_IP;
						to.port = VX_PORT_CLIENT;
						for ( int i = 0; i < peers.Num(); i++ ) {
							if ( peers[i]->state != 5 ) {
								*(DWORD *)to.ip = peers[i]->inAddr.s_addr;
								port1.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
								RemovePeer( i );
								i = 0;
							}
						}
						hostState = 6;
					}
				}
				if ( hostState == 6 ) {
					if ( (DWORD)( Sys_Milliseconds() - startTime ) > 128000 ) {
						allReady = true;
					} else {
						return;
					}
				}
				if ( allReady ) {
					memset( &taskOverlapped, 0, sizeof( taskOverlapped ) );
					registrationSize = 0;
					XSessionArbitrationRegister( session130, 0, nonce, &registrationSize, NULL, NULL );
					registration = (XSESSION_REGISTRATION_RESULTS *)new byte[registrationSize];
					memset( &taskOverlapped, 0, sizeof( taskOverlapped ) );
					task = 8;
					hostState = 7;
					DWORD result = XSessionArbitrationRegister( session130, 0, nonce, &registrationSize, registration, &taskOverlapped );
					if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
						SessionFailed();
						return;
					}
					local.state = 4;
				}
			}
		} else {
			if ( (DWORD)( time - hostHeardTime ) > 15000 ) {
				common->Printf( "LobbyTimeOut : No Response from Server\n" );
				xenonMenuReason.reason = 7;
				xenonMenuReason.param = 0;
				EndSession( false, false );
				cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "disconnect" );
			}
		}
	}
}

/*
===========
vxLive::JoinMatch
===========
*/
bool vxLive::JoinMatch( int result, bool invited ) {
	union {
		XSESSION_SEARCHRESULT searchResult;
		XINVITE_INFO invite;
	};
	int gameType;

	xenonPlayerList.Clear();
	local.controllerID = g_VenomInputControllerID.GetInteger();
	joinedByInvite = invited;
	local.privateSlot = invited;
	AsyncStarted( 3 );
	isHost = false;
	ranked = cvarSystem->GetCVarBool( "si_RankedMatch" );
	if ( invited ) {
		ranked = false;
	}
	bool teams = ( GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) == 3 );
	if ( teams ) {
		if ( ranked ) {
			statsViews[0] = 8;
			statsViews[1] = 11;
			statsViews[2] = 7;
			skillView = 0xFFFF0003;
		} else {
			statsViews[0] = 6;
			statsViews[1] = 5;
			statsViews[2] = 4;
			skillView = 0xFFFE0003;
		}
	} else {
		if ( ranked ) {
			statsViews[0] = 9;
			statsViews[1] = 2;
			statsViews[2] = 3;
			skillView = 0xFFFF0002;
		} else {
			statsViews[0] = 14;
			statsViews[1] = 1;
			statsViews[2] = 10;
			skillView = 0xFFFE0002;
		}
	}
	session130 = INVALID_HANDLE_VALUE;
	session180 = INVALID_HANDLE_VALUE;
	if ( !joinedByInvite ) {
		memcpy( &searchResult, &searchResults->pResults[result], sizeof( searchResult ) );
	}
	InitLocalPlayer();
	if ( !joinedByInvite ) {
		memcpy( &info194, &searchResult.info, sizeof( info194 ) );
		publicSlots = searchResult.dwFilledPublicSlots + searchResult.dwOpenPublicSlots;
		privateSlots = searchResult.dwOpenPrivateSlots + searchResult.dwFilledPrivateSlots;
		gameType = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) );
	} else {
		if ( XInviteGetAcceptedInfo( local.controllerID, &invite ) != ERROR_SUCCESS ) {
			EndSession( false, false );
			SessionFailed();
			return false;
		}
		memcpy( &info194, &invite.hostInfo, sizeof( info194 ) );
		publicSlots = 4;
		privateSlots = 4;
		gameType = 2;
		local.privateSlot = invite.fFromGameInvite;
	}
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_MODE, gameType );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_STANDARD );
	sessionFlags = XSESSION_CREATE_USES_PRESENCE | XSESSION_CREATE_USES_MATCHMAKING | XSESSION_CREATE_USES_PEER_NETWORK;
	if ( ranked ) {
		sessionFlags = XSESSION_CREATE_USES_PRESENCE | XSESSION_CREATE_USES_MATCHMAKING | XSESSION_CREATE_USES_PEER_NETWORK | XSESSION_CREATE_MODIFIERS_MASK;
	}
	if ( XSessionCreate( sessionFlags, local.controllerID, publicSlots, privateSlots, &nonce188, &info194, NULL, &session180 ) != ERROR_SUCCESS ) {
		XGetOverlappedExtendedError( NULL );
		EndSession( false, false );
		SessionFailed();
		return false;
	}
	InitLocalPlayer();
	XSessionJoinLocal( session180, 1, &local.controllerID, &local.privateSlot, NULL );
	memcpy( &hostXnaddr, &info194.hostAddress, sizeof( hostXnaddr ) );
	local.ready = ranked;
	xenonPlayerList.AddPlayer( local.name, local.xuid, false );
	xenonPlayerList.SetReady( local.xuid, local.ready );
	if ( XNetXnAddrToInAddr( &hostXnaddr, &info194.sessionID, &hostAddr ) != 0 ) {
		SessionFailed();
		return false;
	}
	port1.InitForPort( VX_PORT_CLIENT );
	port0.InitForPort( PORT_ANY );
	active = true;
	local.state = 1;
	local.clientNum = -1;
	hostHeardTime = Sys_Milliseconds();
	local.team = 0;
	cvarSystem->SetCVarString( "ui_team", "Red" );
	if ( searchResults ) {
		delete searchResults;
	}
	searchResults = NULL;
	AsyncStopped( 3 );
	if ( !xenonVoice.Init() ) {
		SessionFailed();
		return false;
	}
	unknown2048 = false;
	return true;
}

/*
===========
vxLive::JoinSystemLink
===========
*/
bool vxLive::JoinSystemLink( int result ) {
	local.controllerID = g_VenomInputControllerID.GetInteger();
	local.privateSlot = false;
	AsyncStarted( 3 );
	isHost = false;
	ranked = false;
	cvarSystem->SetCVarString( "si_gameType", vxGameTypes[results[result].gameType].name );
	int gameType = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) );
	session130 = INVALID_HANDLE_VALUE;
	session180 = INVALID_HANDLE_VALUE;
	InitLocalPlayer();
	memcpy( &info194, &results[result].info, sizeof( info194 ) );
	sessionFlags = XSESSION_CREATE_SYSTEMLINK;
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_MODE, results[result].gameType );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_STANDARD );
	publicSlots = results[result].maxPlayers;
	privateSlots = 0;
	if ( XSessionCreate( sessionFlags, local.controllerID, publicSlots, 0, &nonce188, &info194, NULL, &session180 ) != ERROR_SUCCESS ) {
		XGetOverlappedExtendedError( NULL );
		EndSession( false, false );
		SessionFailed();
		return false;
	}
	InitLocalPlayer();
	XSessionJoinLocal( session180, 1, &local.controllerID, &local.privateSlot, NULL );
	memcpy( &hostXnaddr, &info194.hostAddress, sizeof( hostXnaddr ) );
	local.ready = false;
	xenonPlayerList.AddPlayer( local.name, local.xuid, false );
	xenonPlayerList.SetReady( local.xuid, false );
	if ( XNetXnAddrToInAddr( &hostXnaddr, &info194.sessionID, &hostAddr ) != 0 ) {
		SessionFailed();
		return false;
	}
	port1.InitForPort( VX_PORT_CLIENT );
	port0.InitForPort( PORT_ANY );
	local.clientNum = -1;
	active = true;
	local.state = 1;
	hostHeardTime = Sys_Milliseconds();
	bool teams = ( gameType == 3 );
	if ( teams ) {
		local.team = 0;
		cvarSystem->SetCVarString( "ui_team", "Red" );
	}
	AsyncStopped( 3 );
	if ( !xenonVoice.Init() ) {
		SessionFailed();
		return false;
	}
	unknown2048 = false;
	return true;
}

/*
===========
vxLive::ReadQuit
===========
*/
void vxLive::ReadQuit( netadr_t from, const idBitMsg &msg ) {
	XUID xuid;

	msg.ReadData( &xuid, sizeof( xuid ) );
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->xuid == xuid ) {
			RemovePeer( i );
			return;
		}
	}
}

/*
===========
vxLive::ReadPeerInfo
===========
*/
void vxLive::ReadPeerInfo( netadr_t from, const idBitMsg &msg ) {
	XUID xuid;

	msg.ReadData( &xuid, sizeof( xuid ) );
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->xuid == xuid && peers[i]->connectState == 1 ) {
			peers[i]->xuid = xuid;
			msg.ReadString( peers[i]->name, sizeof( peers[i]->name ) );
			msg.ReadData( &peers[i]->xnaddr, sizeof( peers[i]->xnaddr ) );
			peers[i]->privateSlot = msg.ReadByte();
			peers[i]->connectState = 2;
			vxJoinTask_t *joinTask = NewJoinTask( i, 1 );
			DWORD result = XSessionJoinRemote( session180, 1, &joinTask->xuid, &joinTask->privateSlot, &joinTask->overlapped );
			joinTasks.Append( joinTask );
			if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
				delete joinTask;
				SessionFailed();
				return;
			}
			xenonPlayerList.AddPlayer( peers[i]->name, peers[i]->xuid, peers[i]->team == 0 );
			xenonVoice.AddPlayer( xuid );
		}
	}
}

/*
===========
vxLive::ReadJoin

A console asks to join: turned away with SQUIT if its build differs, RSQUIT if a ranked match is
under way, SFULL if there is no slot for it. The answer is its team, the slots and the game type
===========
*/
void vxLive::ReadJoin( netadr_t from, const idBitMsg &msg ) {
	char name[16];
	XUID xuid;
	XNADDR addr;
	char versionText[32];
	netadr_t to;

	msg.ReadString( name, sizeof( name ) );
	msg.ReadData( &xuid, sizeof( xuid ) );
	msg.ReadData( &addr, sizeof( addr ) );
	bool privateSlot = (byte)msg.ReadByte() ? true : false;
	msg.ReadString( versionText, sizeof( versionText ) );
	idStr version = versionText;
	if ( version != VX_LIVE_VERSION ) {
		idBitMsg outMsg;
		byte buffer[MAX_MESSAGE_SIZE];
		outMsg.Init( buffer, sizeof( buffer ) );
		outMsg.WriteString( "SQUIT" );
		to.type = NA_IP;
		to.port = VX_PORT_CLIENT;
		*(DWORD *)to.ip = *(DWORD *)from.ip;
		port1.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
		common->Printf( "Rejecting Join from Mismatched Build.  Current: %s   Client: %s\n", VX_LIVE_VERSION, version );
		return;
	}
	if ( ranked && hostState > 2 ) {
		idBitMsg outMsg;
		byte buffer[MAX_MESSAGE_SIZE];
		outMsg.Init( buffer, sizeof( buffer ) );
		outMsg.WriteString( "RSQUIT" );
		to.type = NA_IP;
		to.port = VX_PORT_CLIENT;
		*(DWORD *)to.ip = *(DWORD *)from.ip;
		port1.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
		common->Printf( "Rejecting Join - Ranked match in Progress" );
		return;
	}
	DWORD clientAddr = *(DWORD *)from.ip;
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->xuid == xuid ) {
			common->Printf( "LobbyConnect : Client already Exists %s\n", peers[i]->name );
			goto reply;
		}
	}
	{
		int numPrivate = 0;
		int numPublic = 1;
		for ( int j = 0; j < peers.Num(); j++ ) {
			if ( peers[j]->privateSlot ) {
				numPrivate++;
			} else {
				numPublic++;
			}
		}
		bool full;
		if ( privateSlot ) {
			full = numPublic + numPrivate >= lobbyPrivateSlots + lobbyPublicSlots;
		} else {
			full = numPublic >= lobbyPublicSlots;
		}
		if ( full ) {
			idBitMsg outMsg;
			byte buffer[MAX_MESSAGE_SIZE];
			outMsg.Init( buffer, sizeof( buffer ) );
			outMsg.WriteString( "SFULL" );
			to.type = NA_IP;
			to.port = VX_PORT_CLIENT;
			*(DWORD *)to.ip = *(DWORD *)from.ip;
			port1.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
			return;
		}
		vxPeer_t *peer = new vxPeer_t;
		memset( peer, 0, sizeof( *peer ) );
		strcpy( peer->name, name );
		peer->privateSlot = privateSlot;
		peer->unknown68 = 0;
		peer->unknown85 = false;
		peer->unknown6C = 0;
		peer->controllerID = 0;
		peer->heardTime = Sys_Milliseconds();
		peer->connectState = 2;
		peer->inAddr.s_addr = clientAddr;
		peer->team = nextTeam;
		peer->xuid = xuid;
		peer->clientNum = -1;
		peer->score[0] = -1;
		peer->score[1] = -1;
		peer->score[2] = -1;
		memcpy( &peer->xnaddr, &addr, sizeof( peer->xnaddr ) );
		common->Printf( "LobbyConnect : New Client %s\n", peer->name );
		peers.Append( peer );
		xenonPlayerList.AddPlayer( peer->name, peer->xuid, peer->team == 0 );
		vxJoinTask_t *joinTask = new vxJoinTask_t;
		memset( &joinTask->overlapped, 0, sizeof( joinTask->overlapped ) );
		joinTask->joining = 1;
		joinTask->privateSlot = peer->privateSlot;
		joinTask->xuid = peer->xuid;
		joinTask->unknown30 = 0;
		joinTask->nameHash = idStr::Hash( peer->name );
		joinTask->overlapped.dwCompletionContext = joinTask->nameHash;
		DWORD result = XSessionJoinRemote( session180, 1, &joinTask->xuid, &joinTask->privateSlot, &joinTask->overlapped );
		if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
			delete joinTask;
			SessionFailed();
			return;
		}
		xenonVoice.AddPlayer( xuid );
		joinTasks.Append( joinTask );
	}
reply:
	idBitMsg outMsg;
	byte buffer[MAX_MESSAGE_SIZE];
	outMsg.Init( buffer, sizeof( buffer ) );
	outMsg.WriteString( "LCR" );
	outMsg.WriteLong( nextTeam );
	outMsg.WriteChar( lobbyPrivateSlots );
	outMsg.WriteChar( lobbyPublicSlots );
	outMsg.WriteLong( gameType );
	to.type = NA_IP;
	to.port = VX_PORT_CLIENT;
	*(DWORD *)to.ip = clientAddr;
	port1.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
}

/*
===========
vxLive::EnterLobby
===========
*/
void vxLive::EnterLobby( void ) {
	hostState = 2;
	active = true;
	searchTask = 0;
	if ( !port0.InitForPort( VX_PORT_HOST ) ) {
		SessionFailed();
		return;
	}
	if ( !port1.InitForPort( VX_PORT_CLIENT ) ) {
		SessionFailed();
		return;
	}
	if ( cvarSystem->GetCVarBool( "net_LANServer" ) ) {
		if ( !port2.InitForPort( VX_PORT_SEARCH ) ) {
			SessionFailed();
			return;
		}
	}
	if ( isHost && ranked ) {
		local.ready = false;
	} else {
		local.ready = ranked;
	}
	xenonPlayerList.AddPlayer( local.name, local.xuid, local.team == 0 );
	xenonPlayerList.SetReady( local.xuid, local.ready );
	AsyncStopped( 4 );
	XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_PRESENCE, 3 );
	if ( ranked ) {
		XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_RANKED );
	} else {
		XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_STANDARD );
	}
}

/*
===========
vxLive::SessionCreated
===========
*/
void vxLive::SessionCreated( void ) {
	if ( isHost ) {
		sprintf( qosData.mapName, "" );
		sprintf( qosData.version, VX_LIVE_VERSION );
		if ( XUserGetSigninState( g_VenomInputControllerID.GetInteger() ) == eXUserSigninState_SignedInToLive && !cvarSystem->GetCVarBool( "net_LANServer" ) ) {
			XNetQosListen( &info194.sessionID, (const BYTE *)&qosData, sizeof( qosData ), 4096, XNET_QOS_LISTEN_ENABLE );
		}
	}
	ReadQuickWeapons();
	memset( &createOverlapped, 0, sizeof( createOverlapped ) );
	createOverlapped.dwCompletionContext = 2;
	XSessionJoinLocal( session180, 1, &local.controllerID, &local.privateSlot, NULL );
	EnterLobby();
}

/*
===========
vxLive::HostSystemLink
===========
*/
bool vxLive::HostSystemLink( void ) {
	local.controllerID = g_VenomInputControllerID.GetInteger();
	session130 = INVALID_HANDLE_VALUE;
	session180 = INVALID_HANDLE_VALUE;
	xenonPlayerList.Clear();
	isHost = true;
	hostState = 1;
	hostHeardTime = Sys_Milliseconds();
	int maxPlayers = cvarSystem->GetCVarInteger( "si_maxPlayers" );
	int numPrivate = cvarSystem->GetCVarInteger( "si_privateSlots" );
	int type = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) );
	int mapIndex = MapIndex( cvarSystem->GetCVarString( "si_map" ) );
	int numPublic = maxPlayers - numPrivate;
	bool teams = ( type == 3 );
	ranked = false;
	hostXnaddr = xnaddr;
	unknown58 = unknown28;
	map = mapIndex;
	lobbyPrivateSlots = numPrivate;
	lobbyPublicSlots = numPublic;
	gameType = type;
	if ( !InitLocalPlayer() ) {
		EndSession( false, false );
		SessionFailed();
		return false;
	}
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_MODE, type );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_STANDARD );
	XUserSetContext( local.controllerID, 3, 0 );
	XUserSetProperty( local.controllerID, 0x2000000B, sizeof( local.xuid ), &local.xuid );
	XUserSetProperty( local.controllerID, 0x20000015, sizeof( local.contentMask ), &local.contentMask );
	XUserSetProperty( local.controllerID, X_PROPERTY_GAMER_HOSTNAME, sizeof( local.wideName ), local.wideName );
	createFlags = XSESSION_CREATE_HOST | XSESSION_CREATE_SYSTEMLINK;
	privateSlots = numPrivate;
	publicSlots = numPublic;
	createPrivateSlots = numPrivate;
	createPublicSlots = numPublic;
	memset( &createOverlapped, 0, sizeof( createOverlapped ) );
	createOverlapped.dwCompletionContext = 1;
	DWORD result = XSessionCreate( createFlags, local.controllerID, createPublicSlots, createPrivateSlots, &nonce188, &info194, &createOverlapped, &session180 );
	AsyncStarted( 4 );
	searchTask = 1;
	if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
		EndSession( false, false );
		SessionFailed();
		return false;
	}
	InitLocalPlayer();
	local.clientNum = -1;
	if ( teams ) {
		local.team = 0;
		cvarSystem->SetCVarString( "ui_team", "Red" );
		teamCounts[0] = 1;
		teamCounts[1] = 0;
		nextTeam = 1;
	}
	if ( !xenonVoice.Init() ) {
		SessionFailed();
		return false;
	}
	teamVoice = false;
	unknown2048 = false;
	return true;
}

/*
===========
vxLive::HostMatch
===========
*/
bool vxLive::HostMatch( void ) {
	local.controllerID = g_VenomInputControllerID.GetInteger();
	if ( XUserGetSigninState( g_VenomInputControllerID.GetInteger() ) != eXUserSigninState_SignedInToLive ) {
		EndSession( false, false );
		SessionFailed();
		return false;
	}
	session130 = INVALID_HANDLE_VALUE;
	session180 = INVALID_HANDLE_VALUE;
	xenonPlayerList.Clear();
	isHost = true;
	hostState = 1;
	hostHeardTime = Sys_Milliseconds();
	int maxPlayers = cvarSystem->GetCVarInteger( "si_maxPlayers" );
	int numPrivate = cvarSystem->GetCVarInteger( "si_privateSlots" );
	int type = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) );
	int mapIndex = MapIndex( cvarSystem->GetCVarString( "si_map" ) );
	int numPublic = maxPlayers - numPrivate;
	ranked = cvarSystem->GetCVarBool( "si_rankedMatch" );
	bool teams = ( type == 3 );
	if ( teams ) {
		if ( ranked ) {
			statsViews[0] = 8;
			statsViews[1] = 11;
			statsViews[2] = 7;
			skillView = 0xFFFF0003;
		} else {
			statsViews[0] = 6;
			statsViews[1] = 5;
			statsViews[2] = 4;
			skillView = 0xFFFE0003;
		}
	} else {
		if ( ranked ) {
			statsViews[0] = 9;
			statsViews[1] = 2;
			statsViews[2] = 3;
			skillView = 0xFFFF0002;
		} else {
			statsViews[0] = 14;
			statsViews[1] = 1;
			statsViews[2] = 10;
			skillView = 0xFFFE0002;
		}
	}
	hostXnaddr = xnaddr;
	unknown58 = unknown28;
	map = mapIndex;
	lobbyPrivateSlots = numPrivate;
	lobbyPublicSlots = numPublic;
	gameType = type;
	if ( !InitLocalPlayer() ) {
		EndSession( false, false );
		SessionFailed();
		return false;
	}
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_MODE, type );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_STANDARD );
	if ( ranked ) {
		XUserSetContext( local.controllerID, 3, 1 );
	} else {
		XUserSetContext( local.controllerID, 3, 0 );
	}
	XUserSetProperty( local.controllerID, 0x2000000B, sizeof( local.xuid ), &local.xuid );
	XUserSetProperty( local.controllerID, 0x20000015, sizeof( local.contentMask ), &local.contentMask );
	XUserSetProperty( local.controllerID, X_PROPERTY_GAMER_HOSTNAME, sizeof( local.wideName ), local.wideName );
	createFlags = XSESSION_CREATE_HOST | XSESSION_CREATE_USES_PRESENCE | XSESSION_CREATE_USES_MATCHMAKING | XSESSION_CREATE_USES_PEER_NETWORK;
	if ( ranked ) {
		createFlags = XSESSION_CREATE_HOST | XSESSION_CREATE_USES_PRESENCE | XSESSION_CREATE_USES_MATCHMAKING | XSESSION_CREATE_USES_PEER_NETWORK | XSESSION_CREATE_MODIFIERS_MASK;
	}
	privateSlots = numPrivate;
	publicSlots = numPublic;
	createPrivateSlots = numPrivate;
	createPublicSlots = numPublic;
	memset( &createOverlapped, 0, sizeof( createOverlapped ) );
	createOverlapped.dwCompletionContext = 1;
	DWORD result = XSessionCreate( createFlags, local.controllerID, createPublicSlots, createPrivateSlots, &nonce188, &info194, &createOverlapped, &session180 );
	AsyncStarted( 4 );
	searchTask = 1;
	if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
		EndSession( false, false );
		SessionFailed();
		return false;
	}
	InitLocalPlayer();
	local.clientNum = -1;
	if ( teams ) {
		local.team = 0;
		cvarSystem->SetCVarString( "ui_team", "Red" );
		teamCounts[0] = 1;
		teamCounts[1] = 0;
		nextTeam = 1;
	}
	if ( !xenonVoice.Init() ) {
		SessionFailed();
		return false;
	}
	teamVoice = false;
	unknown2048 = false;
	return true;
}

/*
===========
vxLive::HostFrame

Balances the teams, answers searches and joins, and once a second sends the clients the HB
message: the match settings, every player, and the game session once the host has started one
===========
*/
void vxLive::HostFrame( void ) {
	idBitMsg msg;
	int size;
	char text[1024];
	byte buffer[MAX_MESSAGE_SIZE];

	if ( !port0.GetPort() ) {
		SessionFailed();
		return;
	}
	if ( unknown2048 ) {
		return;
	}
	if ( hostState == 8 && gameLocal.mpGame.GetGameState() >= idMultiplayerGame::GAMEON ) {
		teamScores[0] = gameLocal.mpGame.GetTeamScore( 1 );
		teamScores[1] = gameLocal.mpGame.GetTeamScore( 0 );
	}
	SetQosMap( cvarSystem->GetCVarString( "si_map" ) );
	bool teams = ( GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) == 3 );
	if ( teams ) {
		teamCounts[0] = 0;
		teamCounts[1] = 0;
		if ( local.team == 0 ) {
			teamCounts[0]++;
		} else {
			teamCounts[1]++;
		}
		for ( int i = 0; i < peers.Num(); i++ ) {
			if ( peers[i]->team == 0 ) {
				teamCounts[0]++;
			} else {
				teamCounts[1]++;
			}
		}
		if ( teamCounts[0] > teamCounts[1] ) {
			nextTeam = 1;
		} else {
			nextTeam = 0;
		}
		if ( ranked && hostState == 2 ) {
			bool unbalanced = false;
			if ( nextTeam > 0 ) {
				if ( teamCounts[0] - teamCounts[1] > 1 ) {
					unbalanced = true;
				}
			} else {
				if ( teamCounts[1] - teamCounts[0] > 1 ) {
					unbalanced = true;
				}
			}
			if ( unbalanced ) {
				bool team = false;
				local.team = 0;
				for ( int i = 0; i < peers.Num(); i++ ) {
					peers[i]->team = team ? 0 : 1;
					team = !team;
					xenonPlayerList.RemovePlayer( peers[i]->xuid );
					xenonPlayerList.AddPlayer( peers[i]->name, peers[i]->xuid, peers[i]->team == 0 );
				}
			}
		}
	}
	{
		netadr_t from;
		if ( port2.GetPort() ) {
			while ( port2.GetPacket( from, buffer, size, sizeof( buffer ) ) ) {
				msg.Init( buffer, sizeof( buffer ) );
				msg.SetSize( size );
				msg.BeginReading();
				msg.ReadString( text, sizeof( text ) );
				if ( idStr::Icmp( text, "SLQ" ) == 0 ) {
					AnswerSearch( from, msg );
				} else {
					common->Printf( "LobbyQuery : Unknown UDP Msg\n" );
				}
				msg.SetSize( 0 );
			}
		}
		while ( port0.GetPacket( from, buffer, size, sizeof( buffer ) ) ) {
			msg.Init( buffer, sizeof( buffer ) );
			msg.SetSize( size );
			msg.BeginReading();
			msg.ReadString( text, sizeof( text ) );
			if ( idStr::Icmp( text, "LC" ) == 0 ) {
				ReadJoin( from, msg );
			} else if ( idStr::Icmp( text, "HBR" ) == 0 ) {
				ReadPeerState( from, msg );
			} else if ( idStr::Icmp( text, "GETI" ) == 0 ) {
				SendPeerInfo( from, msg );
			} else if ( idStr::Icmp( text, "QUIT" ) == 0 ) {
				ReadQuit( from, msg );
			} else {
				common->Printf( "LobbyServer : Unknown UDP Msg\n" );
			}
			msg.SetSize( 0 );
		}
	}
	if ( Sys_Milliseconds() - hostHeardTime <= 1000 ) {
		return;
	}
	hostHeardTime = Sys_Milliseconds();

	idBitMsg outMsg;
	byte outBuffer[MAX_MESSAGE_SIZE];
	netadr_t to;
	outMsg.Init( outBuffer, sizeof( outBuffer ) );
	outMsg.WriteString( "HB" );
	int teamDamage = cvarSystem->GetCVarInteger( "si_teamDamage" );
	int fragLimit = cvarSystem->GetCVarInteger( "si_fragLimit" );
	int timeLimit = cvarSystem->GetCVarInteger( "si_timeLimit" );
	int mapIndex = MapIndex( cvarSystem->GetCVarString( "si_map" ) );
	outMsg.WriteLong( teamDamage );
	outMsg.WriteLong( fragLimit );
	outMsg.WriteLong( timeLimit );
	outMsg.WriteLong( mapIndex );
	outMsg.WriteData( &local.contentMask, sizeof( local.contentMask ) );
	outMsg.WriteLong( peers.Num() + 1 );
	outMsg.WriteData( &local.xuid, sizeof( local.xuid ) );
	outMsg.WriteByte( local.ready );
	outMsg.WriteByte( local.team );
	outMsg.WriteLong( local.clientNum );
	for ( int i = 0; i < peers.Num(); i++ ) {
		outMsg.WriteData( &peers[i]->xuid, sizeof( peers[i]->xuid ) );
		outMsg.WriteByte( peers[i]->ready );
		outMsg.WriteByte( peers[i]->team );
		outMsg.WriteLong( peers[i]->clientNum );
	}
	switch ( hostState ) {
	case 1:
	case 2:
	case 3:
		teamVoice = false;
		outMsg.WriteLong( 0 );
		break;
	case 4:
	case 5:
	case 8:
		teamVoice = true;
		outMsg.WriteLong( 1 );
		outMsg.WriteData( &info144, sizeof( info144 ) );
		outMsg.WriteData( &nonce, sizeof( nonce ) );
		if ( ranked ) {
			int count = 0;
			for ( int i = 0; i < peers.Num(); i++ ) {
				if ( peers[i]->unknown85 ) {
					count++;
				}
			}
			outMsg.WriteByte( count );
		} else {
			outMsg.WriteByte( 0 );
		}
		if ( hostState == 8 ) {
			outMsg.WriteByte( 1 );
		} else {
			outMsg.WriteByte( 0 );
		}
		break;
	default:
		teamVoice = false;
		outMsg.WriteLong( 0 );
		break;
	}
	to.type = NA_IP;
	to.port = VX_PORT_CLIENT;
	for ( int i = 0; i < peers.Num(); i++ ) {
		*(DWORD *)to.ip = peers[i]->inAddr.s_addr;
		port1.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
	}
}

/*
===========
vxLive::ReadPlayerList

The host's HB message (see HostFrame), answered with HBR
===========
*/
void vxLive::ReadPlayerList( netadr_t from, const idBitMsg &msg ) {
	int teamDamage = msg.ReadLong();
	int fragLimit = msg.ReadLong();
	int timeLimit = msg.ReadLong();
	int mapIndex = msg.ReadLong();
	msg.ReadData( &hostContentMask, sizeof( hostContentMask ) );
	cvarSystem->SetCVarInteger( "si_teamDamage", teamDamage );
	cvarSystem->SetCVarInteger( "si_fragLimit", fragLimit );
	cvarSystem->SetCVarInteger( "si_timeLimit", timeLimit );
	if ( mapIndex >= 0 && !sessLocal.insideExecuteMapChange ) {
		const char *mapName = MapName( mapIndex );
		if ( idStr::Icmp( mapName, cvarSystem->GetCVarString( "si_map" ) ) != 0 ) {
			cvarSystem->SetCVarString( "si_map", mapName );
			if ( local.ready ) {
				ToggleReady();
			}
			sessLocal.guiMainMenu->HandleNamedEvent( "updatemapname" );
		}
	}
	int num = msg.ReadLong();
	XUID xuid = 0;
	hostHeardTime = Sys_Milliseconds();
	bool teams = ( GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) == 3 );
	for ( int i = 0; i < peers.Num(); i++ ) {
		peers[i]->missing = true;
	}
	for ( int i = 0; i < num; i++ ) {
		msg.ReadData( &xuid, sizeof( xuid ) );
		bool ready = msg.ReadByte() > 0;
		int team = msg.ReadByte();
		int clientNum = msg.ReadLong();
		bool isNew = true;
		for ( int j = 0; j < peers.Num(); j++ ) {
			if ( peers[j]->xuid == xuid ) {
				peers[j]->missing = false;
				peers[j]->clientNum = clientNum;
				if ( peers[j]->team != team && peers[j]->connectState == 2 ) {
					peers[j]->team = team;
					xenonPlayerList.RemovePlayer( peers[j]->xuid );
					xenonPlayerList.AddPlayer( peers[j]->name, peers[j]->xuid, peers[j]->team == 0 );
				}
				peers[j]->ready = ready;
				xenonPlayerList.SetReady( xuid, ready );
				isNew = false;
			}
		}
		if ( local.xuid == xuid ) {
			isNew = false;
			if ( ranked && teams && local.team != team ) {
				SetTeam( team );
			}
		}
		if ( isNew ) {
			vxPeer_t *peer = new vxPeer_t;
			peer->xuid = xuid;
			peer->clientNum = -1;
			peer->team = -1;
			peer->connectState = 0;
			peer->missing = false;
			peers.Append( peer );
			common->Printf( "HB with new Player Info (%u)\n", xuid );
		}
	}
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->missing ) {
			common->Printf( "HB : Removing Client (%s)\n", peers[i]->name );
			peers[i]->connectState = 3;
			RemovePeer( i );
			i = 0;
		}
	}
	switch ( msg.ReadLong() ) {
	case 0:
		teamVoice = false;
		break;
	case 1:
		teamVoice = true;
		msg.ReadData( &info144, sizeof( info144 ) );
		msg.ReadData( &nonce, sizeof( nonce ) );
		if ( local.state == 2 && local.ready ) {
			if ( MapIndex( cvarSystem->GetCVarString( "si_map" ) ) == -1 ) {
				ToggleReady();
			} else {
				local.score[0] = 0;
				local.score[1] = 0;
				local.score[2] = 0;
				local.score[3] = 0;
				for ( int i = 0; i < peers.Num(); i++ ) {
					peers[i]->score[0] = 0;
					peers[i]->score[1] = 0;
					peers[i]->score[2] = 0;
					peers[i]->score[3] = 0;
				}
				if ( cvarSystem->GetCVarBool( "net_LANServer" ) ) {
					JoinSystemLinkGame();
				} else {
					JoinGame();
				}
			}
		}
		msg.ReadByte();
		if ( (byte)msg.ReadByte() == 1 && ranked && local.state == 5 ) {
			local.state = 6;
			XSessionStart( session130, 0, NULL );
			common->Printf( "XSession Started (client ranked)\n" );
		}
		break;
	}

	idBitMsg outMsg;
	byte buffer[MAX_MESSAGE_SIZE];
	netadr_t to;
	outMsg.Init( buffer, sizeof( buffer ) );
	outMsg.WriteString( "HBR" );
	outMsg.WriteData( &local.xuid, sizeof( local.xuid ) );
	outMsg.WriteByte( local.ready );
	outMsg.WriteByte( local.team );
	outMsg.WriteLong( local.clientNum );
	outMsg.WriteData( &local.contentMask, sizeof( local.contentMask ) );
	outMsg.WriteByte( local.state );
	to.type = NA_IP;
	to.port = VX_PORT_HOST;
	*(DWORD *)to.ip = *(DWORD *)from.ip;
	port0.SendPacket( to, outMsg.GetData(), outMsg.GetSize() );
}

/*
===========
vxLive::CreateAndSearchFrame
===========
*/
void vxLive::CreateAndSearchFrame( void ) {
	switch ( searchTask ) {
	case 1:
		if ( XHasOverlappedIoCompleted( &createOverlapped ) ) {
			if ( XGetOverlappedExtendedError( &createOverlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
			} else {
				SessionCreated();
			}
		}
		break;
	case 2:
		if ( XHasOverlappedIoCompleted( &createOverlapped ) ) {
			if ( XGetOverlappedExtendedError( &createOverlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
			}
		}
		break;
	case 7: {
		int size;
		idBitMsg msg;
		netadr_t from;
		char text[1024];
		byte buffer[MAX_MESSAGE_SIZE];

		while ( port2.GetPacket( from, buffer, size, sizeof( buffer ) ) ) {
			msg.Init( buffer, sizeof( buffer ) );
			msg.SetSize( size );
			msg.BeginReading();
			msg.ReadString( text, sizeof( text ) );
			if ( idStr::Icmp( text, "SLQR" ) == 0 ) {
				ReadSearchAnswer( from, msg );
			} else {
				common->Printf( "LobbyQuery : Unknown UDP Msg\n" );
			}
			msg.SetSize( 0 );
		}
		if ( GetTickCount() > searchEndTime ) {
			searchTask = 0;
			port2.Close();
			AsyncStopped( 0 );
		}
		break;
	}
	case 5:
		if ( XHasOverlappedIoCompleted( &searchOverlapped ) ) {
			if ( XGetOverlappedExtendedError( &searchOverlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
			} else {
				StartSearch();
			}
		}
		break;
	case 6:
		if ( XHasOverlappedIoCompleted( &searchOverlapped ) ) {
			if ( XGetOverlappedExtendedError( &searchOverlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
			} else {
				ProbeResults();
			}
		}
		break;
	case 9:
		if ( resultsQos && !resultsQos->cxnqosPending ) {
			ListResults();
		}
		break;
	}
}

/*
===========
vxLive::ClientFrame
===========
*/
void vxLive::ClientFrame( void ) {
	idBitMsg msg;
	int size;
	char text[1024];
	byte buffer[MAX_MESSAGE_SIZE];

	if ( !port1.GetPort() ) {
		SessionFailed();
		return;
	}
	if ( unknown2048 ) {
		return;
	}
	if ( !renderDevice.IsPresentBlocked() && local.state == 6 && gameLocal.mpGame.GetGameState() >= idMultiplayerGame::GAMEON ) {
		teamScores[0] = gameLocal.mpGame.GetTeamScore( 1 );
		teamScores[1] = gameLocal.mpGame.GetTeamScore( 0 );
	}
	if ( ranked && local.state == 2 ) {
		local.ready = true;
		xenonPlayerList.SetReady( local.xuid, true );
	}
	{
	netadr_t from;
	while ( port1.GetPacket( from, buffer, size, sizeof( buffer ) ) ) {
		msg.Init( buffer, sizeof( buffer ) );
		msg.SetSize( size );
		msg.BeginReading();
		msg.ReadString( text, sizeof( text ) );
		if ( idStr::Icmp( text, "LCR" ) == 0 ) {
			if ( local.state <= 1 ) {
				ReadLobbyState( msg );
			}
		} else if ( idStr::Icmp( text, "HB" ) == 0 ) {
			ReadPlayerList( from, msg );
		} else if ( idStr::Icmp( text, "IR" ) == 0 ) {
			ReadPeerInfo( from, msg );
		} else if ( idStr::Icmp( text, "SQUIT" ) == 0 ) {
			Disconnect1( from, msg );
		} else if ( idStr::Icmp( text, "RSQUIT" ) == 0 ) {
			Disconnect7( from, msg );
		} else if ( idStr::Icmp( text, "SFULL" ) == 0 ) {
			SessionFailed();
		} else {
			common->Printf( "LobbyClient : Unknown UDP Msg\n" );
		}
		msg.SetSize( 0 );
	}
	}
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( peers[i]->xuid == local.xuid ) {
			SessionFailed();
			return;
		}
		if ( peers[i]->connectState == 0 ) {
			netadr_t to;
			peers[i]->connectState = 1;
			msg.SetSize( 0 );
			msg.Init( buffer, sizeof( buffer ) );
			msg.WriteString( "GETI" );
			msg.WriteData( &peers[i]->xuid, sizeof( peers[i]->xuid ) );
			to.port = VX_PORT_HOST;
			to.type = NA_IP;
			*(DWORD *)to.ip = hostAddr.s_addr;
			port0.SendPacket( to, msg.GetData(), msg.GetSize() );
		}
	}
}

/*
===========
vxLive::LobbyFrame
===========
*/
void vxLive::LobbyFrame( void ) {
	if ( !active ) {
		return;
	}
	if ( !cvarSystem->GetCVarBool( "net_LANServer" ) && XUserGetSigninState( g_VenomInputControllerID.GetInteger() ) != eXUserSigninState_SignedInToLive ) {
		if ( !renderDevice.IsPresentBlocked() ) {
			SessionFailed();
		}
		return;
	}
	xenonVoice.ReadMessages();
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( xenonVoice.IsTalking( peers[i]->xuid ) ) {
			xenonPlayerList.SetTalking( peers[i]->xuid, 1 );
		}
	}
	if ( xenonVoice.Update() == 1 ) {
		bool teams = ( GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) == 3 );
		xenonVoice.BuildMessage( local.xuid );
		for ( int i = 0; i < peers.Num(); i++ ) {
			if ( xenonVoice.IsAllowed( peers[i]->xuid ) ) {
				XNADDR addr;
				if ( teams && teamVoice ) {
					vxPeer_t *peer = peers[i];
					if ( peer->team == local.team ) {
						addr = peer->xnaddr;
						IN_ADDR to;
						if ( XNetXnAddrToInAddr( &addr, &info194.sessionID, &to ) == 0 ) {
							vxVoice::SendTo( to );
						}
					}
				} else {
					addr = peers[i]->xnaddr;
					IN_ADDR to;
					if ( XNetXnAddrToInAddr( &addr, &info194.sessionID, &to ) == 0 ) {
						vxVoice::SendTo( to );
					}
				}
			}
		}
		xenonPlayerList.SetTalking( local.xuid, 1 );
	}
	if ( isHost ) {
		HostFrame();
	} else {
		ClientFrame();
	}
	if ( !active ) {
		return;
	}
	if ( !sessLocal.insideExecuteMapChange ) {
		CheckTimeouts();
	}
	switch ( hostState ) {
	case 9:
		if ( statsTasks.Num() == 0 ) {
			common->Printf( "Server: WriteStat complete\n" );
			memset( &taskOverlapped, 0, sizeof( taskOverlapped ) );
			DWORD result = XSessionEnd( session130, &taskOverlapped );
			if ( result != ERROR_IO_PENDING && result != ERROR_SUCCESS ) {
				SessionFailed();
				return;
			}
			hostState = 10;
		} else {
			common->Printf( "Server: Waiting for WriteStat\n" );
		}
		break;
	case 10:
		if ( XHasOverlappedIoCompleted( &taskOverlapped ) ) {
			if ( XGetOverlappedExtendedError( &taskOverlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
				return;
			}
			XSessionDelete( session130, NULL );
			CloseHandle( session130 );
			session130 = INVALID_HANDLE_VALUE;
			common->Printf( "Server: Match Ended\n" );
			hostState = 2;
			local.ready = false;
			xenonPlayerList.SetReady( local.xuid, false );
		}
		break;
	}
	switch ( local.state ) {
	case 1: {
		idBitMsg msg;
		byte buffer[MAX_MESSAGE_SIZE];
		netadr_t to;

		msg.Init( buffer, sizeof( buffer ) );
		InitLocalPlayer();
		msg.WriteString( "LC" );
		msg.WriteString( local.name );
		msg.WriteData( &local.xuid, sizeof( local.xuid ) );
		msg.WriteData( &local.xnaddr, sizeof( local.xnaddr ) );
		msg.WriteByte( local.privateSlot );
		msg.WriteString( VX_LIVE_VERSION );
		to.type = NA_IP;
		to.port = VX_PORT_HOST;
		*(DWORD *)to.ip = hostAddr.s_addr;
		port0.SendPacket( to, msg.GetData(), msg.GetSize() );
		break;
	}
	case 7:
		if ( statsTasks.Num() == 0 ) {
			common->Printf( "Server: WriteStat complete\n" );
			memset( &taskOverlapped, 0, sizeof( taskOverlapped ) );
			DWORD result = XSessionEnd( session130, &taskOverlapped );
			if ( result != ERROR_IO_PENDING && result != ERROR_SUCCESS ) {
				SessionFailed();
				return;
			}
			local.state = 8;
		} else {
			common->Printf( "Client: Waiting for WriteStat\n" );
		}
		break;
	case 8:
		if ( XHasOverlappedIoCompleted( &taskOverlapped ) ) {
			if ( XGetOverlappedExtendedError( &taskOverlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
				return;
			}
			XSessionDelete( session130, NULL );
			CloseHandle( session130 );
			session130 = INVALID_HANDLE_VALUE;
			common->Printf( "Client: Match Ended\n" );
			local.state = 2;
			local.ready = false;
			xenonPlayerList.SetReady( local.xuid, false );
		}
		break;
	}
	XUserSetProperty( local.controllerID, 0x20000015, sizeof( local.contentMask ), &local.contentMask );
}

/*
===========
vxLive::SelectedResult
===========
*/
int vxLive::SelectedResult( void ) {
	return resultsGUI->GetSelection( NULL, 1 );
}

/*
===========
vxLive::NumPeersWithout
===========
*/
int vxLive::NumPeersWithout( ULONGLONG content ) {
	int count = 0;
	for ( int i = 0; i < peers.Num(); i++ ) {
		if ( ( peers[i]->contentMask & content ) != content ) {
			count++;
		}
	}
	return count;
}

/*
===========
vxLive::ResultContent
===========
*/
ULONGLONG vxLive::ResultContent( int result ) {
	if ( cvarSystem->GetCVarBool( "net_LANServer" ) ) {
		if ( result <= numResults ) {
			return results[result].contentMask;
		}
	} else if ( searchResults && result < searchResults->dwSearchResults ) {
		XSESSION_SEARCHRESULT *searchResult = &searchResults->pResults[result];
		for ( unsigned int i = 0; i < searchResult->cProperties; i++ ) {
			if ( searchResult->pProperties[i].dwPropertyId == 0x20000015 ) {
				return searchResult->pProperties[i].value.i64Data;
			}
		}
	}
	return 0;
}

/*
===========
vxLive::WaitingForPlayers
===========
*/
bool vxLive::WaitingForPlayers( void ) {
	if ( ranked ) {
		if ( isHost ) {
			if ( hostState == 8 ) {
				return true;
			}
			return false;
		}
	} else {
		for ( int i = 0; i < peers.Num(); i++ ) {
			if ( peers[i]->state == 6 ) {
				return true;
			}
		}
	}
	return false;
}

/*
===========
vxLive::AsyncStarted
===========
*/
void vxLive::AsyncStarted( int code ) {
	common->Printf( "Async started (%d)!!\n", code );
	switch ( code ) {
	case 0:
		xenonUserState.SetAsyncState( 0, 16334 );
		break;
	case 1:
		xenonUserState.SetAsyncState( 0, 16335 );
		break;
	case 2:
	case 7:
		xenonUserState.SetAsyncState( 0, 16338 );
		break;
	case 3:
		xenonUserState.SetAsyncState( 0, 16337 );
		break;
	case 4:
		xenonUserState.SetAsyncState( 0, 16375 );
		break;
	case 5:
		xenonUserState.SetAsyncState( 0, 16374 );
		break;
	case 6:
		xenonUserState.SetAsyncState( 0, 16336 );
		break;
	default:
		xenonUserState.SetAsyncState( 0, 2277 );
		break;
	}
}

/*
===========
vxLive::SplitAwards

The pot grows with the best score, the total and the number of players. Each player's share is
twice the score less the deaths, over the total; the best score counts a little more
===========
*/
void vxLive::SplitAwards( vxAward_t *awards, int num ) {
	float shares[8];
	DWORD total = 0;
	DWORD best = 0;

	for ( int i = 0; i < num; i++ ) {
		total += awards[i].score;
		if ( best < awards[i].score ) {
			best = awards[i].score;
		}
		awards[i].award = 0;
	}
	if ( total == 0 ) {
		return;
	}
	float pot = ( best * 0.2f ) * ( total * 0.01f ) + ( best * 0.04f ) * num;
	if ( num < 4 ) {
		pot += 1.0f;
	} else if ( num < 8 ) {
		pot += 2.0f;
	} else {
		pot += 3.0f;
	}
	float lowest = 0.0f;
	for ( int i = 0; i < num; i++ ) {
		float weight = 2.0f;
		if ( awards[i].score == best ) {
			weight = 2.5f;
		}
		shares[i] = ( awards[i].score * weight - awards[i].deaths ) / total;
		if ( shares[i] < lowest ) {
			lowest = shares[i];
		}
	}
	float sum = 0.0f;
	for ( int i = 0; i < num; i++ ) {
		shares[i] -= lowest;
		sum += shares[i];
	}
	if ( sum == 0.0f ) {
		return;
	}
	for ( int i = 0; i < num; i++ ) {
		float award = shares[i] / sum * pot;
		if ( awards[i].score == best ) {
			award *= 1.1f;
		}
		awards[i].award = floorf( award );
	}
}

/*
===========
vxLive::ListResults

Fills the menu's list with the Live matches found, or, with unknown202C set, picks the closest
match this console has the content for
===========
*/
void vxLive::ListResults( void ) {
	static const char qosIcons[][16] = { "mtr_goodQOS", "mtr_poorQOS", "mtr_badQOS" };		// retail 0x820847C8
	networkServer_t server;
	int mapID;
	char hostName[16];
	XUSER_CONTEXT context;

	cvarSystem->GetCVarString( "si_GameType" );
	idStr version;
	XSESSION_SEARCHRESULT *result = searchResults->pResults;
	if ( unknown202C ) {
		XSESSION_SEARCHRESULT *best = NULL;
		quickResult = -1;
		for ( unsigned int i = 0; i < searchResults->dwSearchResults; i++ ) {
			if ( resultsQos->axnqosinfo[i].pbData ) {
				version = (const char *)resultsQos->axnqosinfo[i].pbData + 32;
				if ( version == VX_LIVE_VERSION ) {
					ULONGLONG contentMask = -1;
					for ( unsigned int j = 0; j < result->cProperties; j++ ) {
						if ( result->pProperties[j].dwPropertyId == 0x20000015 ) {
							contentMask = result->pProperties[j].value.i64Data;
						}
					}
					if ( ( local.contentMask & contentMask ) == contentMask ) {
						if ( !best || resultsQos->axnqosinfo[i].wRttMedInMsecs < resultsQos->axnqosinfo[quickResult].wRttMedInMsecs ) {
							best = result;
							quickResult = i;
						}
					}
				} else {
					common->Printf( "Mismatched BuildVersion.  Current: %s   Server: %s\n", VX_LIVE_VERSION, version );
				}
			}
			result++;
		}
		searchTask = 0;
		AsyncStopped( 0 );
		if ( best ) {
			for ( unsigned int j = 0; j < best->cContexts; j++ ) {
				context = best->pContexts[j];
				if ( context.dwContextId == 1 ) {
					mapID = context.dwValue;
				}
			}
			for ( unsigned int j = 0; j < best->cProperties; j++ ) {
				if ( best->pProperties[j].dwPropertyId == X_PROPERTY_GAMER_HOSTNAME ) {
					WideCharToMultiByte( CP_ACP, 0, best->pProperties[j].value.string.pwszData, -1, hostName, sizeof( hostName ), NULL, NULL );
				}
			}
			int numPlayers = best->dwFilledPrivateSlots + best->dwFilledPublicSlots;
			int maxPlayers = best->dwOpenPrivateSlots + best->dwOpenPublicSlots + numPlayers;
			if ( numPlayers == 0 ) {
				numPlayers = 1;
			}
			const char *mapName = (const char *)resultsQos->axnqosinfo[quickResult].pbData;
			idStr line;
			line = "mtr_goodQOS";
			line += "\t";
			line += "mtr_blank";
			line += "\t";
			line += hostName;
			line += "\t";
			line += va( "%i/%i\t", numPlayers, maxPlayers );
			line += va( "%s", sessLocal.GetMapNameFromFilename( mapName ) );
			line += "\t";
			line += va( "%i", mapID );
			line += "\t";
			resultsGUI->Add( quickResult, line );
			xenonMapKnown[quickResult] = MapIndex( mapName ) != -1;
			xenonUserState.asyncState = 4;
		} else {
			xenonUserState.asyncState = 5;
		}
	} else {
		for ( unsigned int i = 0; i < searchResults->dwSearchResults; i++ ) {
			XUID hostXuid = 0;
			ULONGLONG contentMask = 0;
			for ( unsigned int j = 0; j < result->cContexts; j++ ) {
				context = result->pContexts[j];
				if ( context.dwContextId == 1 ) {
					mapID = context.dwValue;
				}
			}
			for ( unsigned int j = 0; j < result->cProperties; j++ ) {
				switch ( result->pProperties[j].dwPropertyId ) {
				case 0x2000000B:
					hostXuid = result->pProperties[j].value.i64Data;
					break;
				case 0x20000015:
					contentMask = result->pProperties[j].value.i64Data;
					break;
				case X_PROPERTY_GAMER_HOSTNAME:
					WideCharToMultiByte( CP_ACP, 0, result->pProperties[j].value.string.pwszData, -1, hostName, sizeof( hostName ), NULL, NULL );
					break;
				}
			}
			int numPlayers = result->dwFilledPrivateSlots + result->dwFilledPublicSlots;
			int maxPlayers = result->dwOpenPrivateSlots + result->dwOpenPublicSlots + numPlayers;
			if ( numPlayers == 0 ) {
				numPlayers = 1;
			}
			idStr line;
			idStr unused;
			int quality = 2;
			if ( resultsQos->axnqosinfo[i].wRttMedInMsecs < 150 ) {
				quality = 0;
			} else if ( resultsQos->axnqosinfo[i].wRttMedInMsecs < 250 ) {
				quality = 1;
			}
			const char *mapName = (const char *)resultsQos->axnqosinfo[i].pbData;
			if ( mapName ) {
				line += qosIcons[quality];
				line += "\t";
				if ( ( local.contentMask & contentMask ) == contentMask ) {
					line += "mtr_blank";
				} else {
					line += "mtr_warning";
				}
				line += "\t";
				line += hostName;
				line += "\t";
				line += va( "%i/%i\t", numPlayers, maxPlayers );
				line += va( "%s", sessLocal.GetMapNameFromFilename( mapName ) );
				line += "\t";
				line += va( "%i", mapID );
				line += "\t";
				version = mapName + 32;
				if ( version == VX_LIVE_VERSION ) {
					resultsGUI->Add( i, line );
					xenonMapKnown[i] = MapIndex( mapName ) != -1;
				} else {
					common->Printf( "Mismatched BuildVersion.  Current: %s   Server: %s\n", VX_LIVE_VERSION, version );
				}
				xenonSearchHosts.Add( i, hostXuid );
			}
			result++;
		}
		searchTask = 0;
		AsyncStopped( 0 );
	}
}

/*
===========
vxLive::ProbeResults
===========
*/
void vxLive::ProbeResults( void ) {
	if ( searchResults->dwSearchResults ) {
		if ( resultsQos ) {
			XNetQosRelease( resultsQos );
			resultsQos = NULL;
		}
		for ( DWORD i = 0; i < searchResults->dwSearchResults; i++ ) {
			resultAddrs[i] = &searchResults->pResults[i].info.hostAddress;
			resultIDs[i] = &searchResults->pResults[i].info.sessionID;
			resultKeys[i] = &searchResults->pResults[i].info.keyExchangeKey;
		}
		if ( XNetQosLookup( searchResults->dwSearchResults, resultAddrs, resultIDs, resultKeys, 0, NULL, NULL, 2, 4096, 0, NULL, &resultsQos ) != 0 ) {
			SessionFailed();
			return;
		}
		searchTask = 9;
	} else {
		ListResults();
	}
}

/*
===========
vxLive::StartSearch
===========
*/
void vxLive::StartSearch( void ) {
	searchTask = 6;
	searchOverlapped.dwCompletionContext = 6;
	searchResults = (XSESSION_SEARCHRESULT_HEADER *)new byte[searchResultsSize];
	int result = XSessionSearch( 0, local.controllerID, VX_MAX_RESULTS, 0, numSearchContexts, searchProperties, searchContexts, &searchResultsSize, searchResults, &searchOverlapped );
	AsyncStarted( 0 );
	if ( result != ERROR_IO_PENDING && result != ERROR_SUCCESS ) {
		SessionFailed();
	}
}

/*
===========
vxLive::SearchMatches

The first XSessionSearch only asks for the size of the results
===========
*/
void vxLive::SearchMatches( idListGUI *gui ) {
	cvarSystem->SetCVarBool( "net_LANServer", false );
	cvarSystem->GetCVarInteger( "si_filter_maxPlayers" );
	cvarSystem->GetCVarInteger( "si_filter_teamDamage" );
	bool rankedMatch = cvarSystem->GetCVarBool( "si_rankedMatch" );
	int type = GameTypeIndex( cvarSystem->GetCVarString( "si_filter_gameType" ) );
	MapIndex( cvarSystem->GetCVarString( "si_map" ) );
	if ( unknown202C ) {
		type = 2;
	}
	memset( searchProperties, 0, sizeof( searchProperties ) );
	memset( searchContexts, 0, sizeof( searchContexts ) );
	searchContexts[0].dwContextId = X_CONTEXT_GAME_TYPE;
	searchContexts[0].dwValue = X_CONTEXT_GAME_TYPE_STANDARD;
	searchContexts[1].dwContextId = 3;
	searchContexts[1].dwValue = rankedMatch ? 1 : 0;
	searchContexts[2].dwContextId = X_CONTEXT_GAME_MODE;
	searchContexts[2].dwValue = type;
	searchResultsSize = 0;
	resultsGUI = gui;
	xenonSearchHosts.num = 0;
	numSearchContexts = 3;
	searchOverlapped.dwCompletionContext = 5;
	searchTask = 5;
	DWORD result = XSessionSearch( 0, local.controllerID, VX_MAX_RESULTS, 0, 0, NULL, NULL, &searchResultsSize, NULL, NULL );
	if ( result == ERROR_INSUFFICIENT_BUFFER && searchResultsSize ) {
		StartSearch();
	} else {
		SessionFailed();
	}
}

/*
===========
vxLive::SearchSystemLink
===========
*/
void vxLive::SearchSystemLink( idListGUI *gui ) {
	cvarSystem->SetCVarBool( "net_LANServer", true );
	if ( !port2.GetPort() ) {
		if ( !port2.InitForPort( VX_PORT_SEARCH ) ) {
			SessionFailed();
			return;
		}
	}
	int type = GameTypeIndex( cvarSystem->GetCVarString( "si_filter_gameType" ) );
	memset( searchProperties, 0, sizeof( searchProperties ) );
	memset( searchContexts, 0, sizeof( searchContexts ) );
	searchContexts[0].dwContextId = X_CONTEXT_GAME_TYPE;
	searchContexts[0].dwValue = X_CONTEXT_GAME_TYPE_STANDARD;
	searchContexts[1].dwContextId = X_CONTEXT_GAME_MODE;
	searchContexts[1].dwValue = type;
	searchContexts[2].dwContextId = 3;
	searchContexts[2].dwValue = 0;
	searchResultsSize = 0;
	resultsGUI = gui;
	numSearchContexts = 3;
	xenonSearchHosts.num = 0;
	searchOverlapped.dwCompletionContext = 7;
	searchTask = 7;
	idBitMsg msg;
	byte buffer[MAX_MESSAGE_SIZE];
	netadr_t to;
	msg.Init( buffer, sizeof( buffer ) );
	msg.WriteString( "SLQ" );
	ULONGLONG searchNonce = GetInstance()->NewNonce();
	msg.WriteData( &searchNonce, sizeof( searchNonce ) );
	to.type = NA_IP;
	to.port = VX_PORT_SEARCH;
	*(DWORD *)to.ip = INADDR_BROADCAST;
	port2.SendPacket( to, msg.GetData(), msg.GetSize() );
	searchEndTime = GetTickCount() + 1500;
	numResults = 0;
	AsyncStarted( 0 );
}

/*
===========
vxLive::InitLocalPlayer
===========
*/
bool vxLive::InitLocalPlayer( void ) {
	local.controllerID = g_VenomInputControllerID.GetInteger();
	if ( XUserGetXUID( local.controllerID, &local.xuid ) != ERROR_SUCCESS ) {
		SessionFailed();
		return false;
	}
	if ( XUserGetName( local.controllerID, local.name, sizeof( local.name ) ) != ERROR_SUCCESS ) {
		cvarSystem->SetCVarString( "ui_name", "Bennett" );
		sprintf( local.name, "Bennett" );
	} else {
		cvarSystem->SetCVarString( "ui_name", local.name );
		vxStats::GetInstance()->SetPlayerName( local.name );
	}
	MultiByteToWideChar( CP_ACP, 0, local.name, strlen( local.name ), local.wideName, strlen( local.name ) );
	Net_WaitForTitleXnAddr( &xnaddr );
	local.heardTime = 0;
	local.xnaddr = xnaddr;
	local.unknown68 = 0;
	local.unknown6C = 0;
	local.inAddr = inAddr;
	return true;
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
vxLive::vxLive
===========
*/
vxLive::vxLive( void ) {
}

/*
===========
vxLive::MapContent
===========
*/
ULONGLONG vxLive::MapContent( const char *map ) {
	if ( !idStr::Icmpn( map, "game", 4 ) ) {
		map += 5;
	}
	for ( int i = 0; i < mapEntries.Num(); i++ ) {
		if ( !idStr::Icmp( mapEntries[i]->name, map ) ) {
			return mapEntries[i]->contentMask;
		}
	}
	return 0;
}

/*
===========
vxLive::AddMapEntry
===========
*/
void vxLive::AddMapEntry( const char *name, ULONGLONG contentMask, int id ) {
	for ( int i = 0; i < mapEntries.Num(); i++ ) {
		if ( mapEntries[i]->contentMask == contentMask ) {
			return;
		}
	}
	vxMapEntry_t *entry = new vxMapEntry_t;
	entry->id = id;
	entry->name = name;
	entry->contentMask = contentMask;
	mapEntries.Append( entry );
	local.contentMask |= contentMask;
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
	XSessionJoinLocal( session130, 1, &local.controllerID, &local.privateSlot, NULL );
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
	statsTasks.Clear();
	joinTasks.Clear();
	if ( idAsyncNetwork::IsActive() ) {
		idAsyncNetwork::Shutdown();
	}
	EndSession( false, false );
}

/*
===========
vxLive::MatchEnd

Shows the results, and on Live writes every player's leaderboard rows
===========
*/
void vxLive::MatchEnd( void ) {
	vxAward_t awards[VX_MAX_PLAYERS];
	DWORD result;
	int i;

	common->Printf( "***************\n MATCH END \n********************\n" );
	if ( ranked ) {
		for ( i = 0; i < peers.Num(); i++ ) {
			vxStatEntry_t *stats = vxStats::GetInstance()->GetStats( peers[i]->name );
			awards[i].score = 0 > stats->kills ? 0 : stats->kills;
			awards[i].deaths = stats->deaths;
		}
		vxStatEntry_t *stats = vxStats::GetInstance()->GetStats( local.name );
		awards[i].score = 0 > stats->kills ? 0 : stats->kills;
		awards[i].deaths = stats->deaths;
	} else {
		for ( i = 0; i < peers.Num(); i++ ) {
			awards[i].score = 0 > peers[i]->score[0] ? 0 : peers[i]->score[0];
			awards[i].deaths = peers[i]->score[1];
		}
		awards[i].score = 0 > local.score[0] ? 0 : local.score[0];
		awards[i].deaths = local.score[1];
	}
	int localNum = i;
	SplitAwards( awards, peers.Num() + 1 );
	for ( i = 0; i < peers.Num(); i++ ) {
		xenonPlayerList.SetScoreboardValue( peers[i]->name, awards[i].award );
	}
	xenonPlayerList.SetScoreboardValue( local.name, awards[i].award );
	if ( !cvarSystem->GetCVarBool( "net_LANServer" ) ) {
		for ( i = 0; i < peers.Num(); i++ ) {
			xenonPlayerList.AddFeedbackPlayer( peers[i]->name, peers[i]->xuid );
		}
	}
	bool teams = ( GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) == 3 );
	if ( teams ) {
		xenonPlayerList.SetTeamScores( teamScores[0], teamScores[1] );
	}
	if ( cvarSystem->GetCVarBool( "net_LANServer" ) ) {
		for ( i = 0; i < peers.Num(); i++ ) {
			xenonPlayerList.SetScore( peers[i]->name, peers[i]->score[0], peers[i]->score[1] );
		}
		xenonPlayerList.SetScore( local.name, local.score[0], local.score[1] );
		result = XSessionEnd( session130, &taskOverlapped );
		if ( result != ERROR_IO_PENDING && result != ERROR_SUCCESS ) {
			SessionFailed();
			return;
		}
		if ( isHost ) {
			hostState = 10;
		} else {
			local.state = 8;
		}
	} else {
		vxStatEntry_t *stats = vxStats::GetInstance()->GetStats( local.name );
		vxStatsTask_t *statsTask = new vxStatsTask_t;
		statsTask->unknown128 = true;
		statsTask->xuid = local.xuid;
		statsTask->leaving = false;
		statsTask->skill[0].dwPropertyId = X_PROPERTY_RELATIVE_SCORE;
		statsTask->skill[0].value.type = XUSER_DATA_TYPE_INT32;
		statsTask->skill[0].value.nData = stats->kills + stats->kills / ( stats->deaths + 1 );
		statsTask->skill[1].dwPropertyId = X_PROPERTY_SESSION_TEAM;
		statsTask->skill[1].value.type = XUSER_DATA_TYPE_INT32;
		statsTask->skill[1].value.nData = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) == 3 ? local.team : idStr::Hash( local.name );
		statsTask->stats[0].dwPropertyId = 0x2000000D;
		statsTask->stats[0].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[0].value.i64Data = 0 > stats->kills ? 0 : stats->kills;
		statsTask->stats[1].dwPropertyId = 0x2000000E;
		statsTask->stats[1].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[1].value.i64Data = stats->wrenchKills;
		statsTask->stats[2].dwPropertyId = 0x2000000F;
		statsTask->stats[2].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[2].value.i64Data = stats->bowKills;
		statsTask->stats[3].dwPropertyId = 0x20000010;
		statsTask->stats[3].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[3].value.i64Data = (DWORD)stats->suicides;
		statsTask->stats[4].dwPropertyId = 0x20000011;
		statsTask->stats[4].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[4].value.i64Data = stats->deaths;
		statsTask->stats[5].dwPropertyId = 0x20000012;
		statsTask->stats[5].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[5].value.i64Data = awards[localNum].award;
		statsTask->stats[6].dwPropertyId = 0x20000013;
		statsTask->stats[6].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[6].value.i64Data = 1;
		statsTask->stats[7].dwPropertyId = 0x20000014;
		statsTask->stats[7].value.type = XUSER_DATA_TYPE_INT64;
		statsTask->stats[7].value.i64Data = local.score[3];
		statsTask->views[0].dwNumProperties = 2;
		statsTask->views[0].dwViewId = skillView;
		statsTask->views[0].pProperties = statsTask->skill;
		statsTask->views[1].dwNumProperties = 8;
		statsTask->views[1].dwViewId = statsViews[0];
		statsTask->views[1].pProperties = statsTask->stats;
		statsTask->views[2].dwNumProperties = 8;
		statsTask->views[2].dwViewId = statsViews[1];
		statsTask->views[2].pProperties = statsTask->stats;
		statsTask->views[3].dwNumProperties = 8;
		statsTask->views[3].dwViewId = statsViews[2];
		statsTask->views[3].pProperties = statsTask->stats;
		memset( &statsTask->overlapped, 0, sizeof( statsTask->overlapped ) );
		result = XSessionWriteStats( session130, statsTask->xuid, 4, statsTask->views, &statsTask->overlapped );
		if ( result != ERROR_IO_PENDING && result != ERROR_SUCCESS ) {
			SessionFailed();
			return;
		}
		statsTasks.Append( statsTask );
		if ( !ranked ) {
			for ( i = 0; i < peers.Num(); i++ ) {
				xenonPlayerList.SetScore( peers[i]->name, peers[i]->score[0], peers[i]->score[1] );
			}
			xenonPlayerList.SetScore( local.name, local.score[0], local.score[1] );
		} else {
			if ( local.score[3] == 1 ) {
				vxStats::GetInstance()->AwardRankedAchievement();
			}
			for ( i = 0; i < peers.Num(); i++ ) {
				stats = vxStats::GetInstance()->GetStats( peers[i]->name );
				xenonPlayerList.SetScore( peers[i]->name, stats->kills, stats->deaths );
			}
			stats = vxStats::GetInstance()->GetStats( local.name );
			xenonPlayerList.SetScore( local.name, stats->kills, stats->deaths );
			for ( i = 0; i < peers.Num(); i++ ) {
				vxStatEntry_t *stats = vxStats::GetInstance()->GetStats( peers[i]->name );
				vxStatsTask_t *statsTask = new vxStatsTask_t;
				statsTask->unknown128 = true;
				statsTask->xuid = peers[i]->xuid;
				statsTask->leaving = false;
				statsTask->skill[0].dwPropertyId = X_PROPERTY_RELATIVE_SCORE;
				statsTask->skill[0].value.type = XUSER_DATA_TYPE_INT32;
				statsTask->skill[0].value.nData = stats->kills + stats->kills / ( stats->deaths + 1 );
				statsTask->skill[1].dwPropertyId = X_PROPERTY_SESSION_TEAM;
				statsTask->skill[1].value.type = XUSER_DATA_TYPE_INT32;
				statsTask->skill[1].value.nData = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) == 3 ? peers[i]->team : idStr::Hash( peers[i]->name );
				statsTask->stats[0].dwPropertyId = 0x2000000D;
				statsTask->stats[0].value.type = XUSER_DATA_TYPE_INT64;
				statsTask->stats[0].value.i64Data = stats->kills;
				statsTask->stats[1].dwPropertyId = 0x2000000E;
				statsTask->stats[1].value.type = XUSER_DATA_TYPE_INT64;
				statsTask->stats[1].value.i64Data = stats->wrenchKills;
				statsTask->stats[2].dwPropertyId = 0x2000000F;
				statsTask->stats[2].value.type = XUSER_DATA_TYPE_INT64;
				statsTask->stats[2].value.i64Data = stats->bowKills;
				statsTask->stats[3].dwPropertyId = 0x20000010;
				statsTask->stats[3].value.type = XUSER_DATA_TYPE_INT64;
				statsTask->stats[3].value.i64Data = (DWORD)stats->suicides;
				statsTask->stats[4].dwPropertyId = 0x20000011;
				statsTask->stats[4].value.type = XUSER_DATA_TYPE_INT64;
				statsTask->stats[4].value.i64Data = stats->deaths;
				statsTask->stats[5].dwPropertyId = 0x20000012;
				statsTask->stats[5].value.type = XUSER_DATA_TYPE_INT64;
				statsTask->stats[5].value.i64Data = awards[i].award;
				statsTask->stats[6].dwPropertyId = 0x20000013;
				statsTask->stats[6].value.type = XUSER_DATA_TYPE_INT64;
				statsTask->stats[6].value.i64Data = 1;
				statsTask->stats[7].dwPropertyId = 0x20000014;
				statsTask->stats[7].value.type = XUSER_DATA_TYPE_INT64;
				statsTask->stats[7].value.i64Data = peers[i]->score[3];
				statsTask->views[0].dwNumProperties = 2;
				statsTask->views[0].dwViewId = skillView;
				statsTask->views[0].pProperties = statsTask->skill;
				statsTask->views[1].dwNumProperties = 8;
				statsTask->views[1].dwViewId = statsViews[0];
				statsTask->views[1].pProperties = statsTask->stats;
				statsTask->views[2].dwNumProperties = 8;
				statsTask->views[2].dwViewId = statsViews[1];
				statsTask->views[2].pProperties = statsTask->stats;
				statsTask->views[3].dwNumProperties = 8;
				statsTask->views[3].dwViewId = statsViews[2];
				statsTask->views[3].pProperties = statsTask->stats;
				memset( &statsTask->overlapped, 0, sizeof( statsTask->overlapped ) );
				result = XSessionWriteStats( session130, statsTask->xuid, 4, statsTask->views, &statsTask->overlapped );
				if ( result != ERROR_IO_PENDING && result != ERROR_SUCCESS ) {
					SessionFailed();
					return;
				}
				statsTasks.Append( statsTask );
			}
		}
		if ( isHost ) {
			hostState = 9;
		} else {
			local.state = 7;
		}
	}
	local.clientNum = -1;
	vxStats::GetInstance()->MatchFinished( ranked );
	if ( ranked ) {
		unknown2048 = true;
	}
	teamVoice = false;
}

/*
===========
vxLive::TasksFrame

Players whose leaderboard rows are written may then leave the sessions
===========
*/
void vxLive::TasksFrame( void ) {
	DWORD result;
	for ( int i = 0; i < joinTasks.Num(); i++ ) {
		if ( XHasOverlappedIoCompleted( &joinTasks[i]->overlapped ) ) {
			if ( XGetOverlappedExtendedError( &joinTasks[i]->overlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
				return;
			}
			common->Printf( "Successfully %s (%u)\n", joinTasks[i]->joining ? "added" : "removed", joinTasks[i]->nameHash );
			delete joinTasks[i];
			joinTasks.RemoveIndex( i );
			i = 0;
		}
	}
	if ( cvarSystem->GetCVarBool( "net_LANServer" ) ) {
		return;
	}
	for ( int i = 0; i < statsTasks.Num(); i++ ) {
		if ( XHasOverlappedIoCompleted( &statsTasks[i]->overlapped ) ) {
			if ( XGetOverlappedExtendedError( &statsTasks[i]->overlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
				return;
			}
			common->Printf( "Stats added for (%u)\n", statsTasks[i]->xuid );
			if ( statsTasks[i]->leaving ) {
				common->Printf( "Stat remove for (%u)\n", statsTasks[i]->xuid );
				vxJoinTask_t *joinTask = new vxJoinTask_t;
				memset( &joinTask->overlapped, 0, sizeof( joinTask->overlapped ) );
				joinTask->joining = 0;
				joinTask->privateSlot = FALSE;
				joinTask->xuid = statsTasks[i]->xuid;
				joinTask->unknown30 = 0;
				joinTask->nameHash = 0;
				joinTask->overlapped.dwCompletionContext = 0;
				result = XSessionLeaveRemote( session180, 1, &joinTask->xuid, &joinTask->overlapped );
				if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
					delete joinTask;
					SessionFailed();
					return;
				}
				joinTasks.Append( joinTask );
				if ( session130 != INVALID_HANDLE_VALUE ) {
					vxJoinTask_t *joinTask = new vxJoinTask_t;
					memset( &joinTask->overlapped, 0, sizeof( joinTask->overlapped ) );
					joinTask->joining = 0;
					joinTask->privateSlot = FALSE;
					joinTask->xuid = statsTasks[i]->xuid;
					joinTask->unknown30 = 0;
					joinTask->nameHash = 0;
					joinTask->overlapped.dwCompletionContext = 0;
					result = XSessionLeaveRemote( session130, 1, &joinTask->xuid, &joinTask->overlapped );
					if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
						delete joinTask;
						SessionFailed();
						return;
					}
					joinTasks.Append( joinTask );
				}
			}
			delete statsTasks[i];
			statsTasks.RemoveIndex( i );
			i = 0;
		}
	}
}

/*
===========
vxLive::HostSystemLinkGame
===========
*/
bool vxLive::HostSystemLinkGame( void ) {
	cvarSystem->GetCVarInteger( "si_teamDamage" );
	int maxPlayers = cvarSystem->GetCVarInteger( "si_maxPlayers" );
	int numPrivate = cvarSystem->GetCVarInteger( "si_privateSlots" );
	cvarSystem->GetCVarInteger( "si_fragLimit" );
	cvarSystem->GetCVarInteger( "si_timeLimit" );
	int newGameType = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) );
	int newMap = MapIndex( cvarSystem->GetCVarString( "si_map" ) );
	int numPublic = maxPlayers - numPrivate;
	isHost = true;
	hostXnaddr = xnaddr;
	unknown58 = unknown28;
	map = newMap;
	lobbyPrivateSlots = numPrivate;
	lobbyPublicSlots = numPublic;
	gameType = newGameType;
	ranked = false;
	if ( !InitLocalPlayer() ) {
		SessionFailed();
		return false;
	}
	XUserSetContext( local.controllerID, 1, newMap );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_MODE, newGameType );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_STANDARD );
	XUserSetProperty( local.controllerID, 0x2000000B, sizeof( local.xuid ), &local.xuid );
	XUserSetProperty( local.controllerID, 0x20000015, sizeof( local.contentMask ), &local.contentMask );
	XUserSetProperty( local.controllerID, X_PROPERTY_GAMER_HOSTNAME, sizeof( local.wideName ), local.wideName );
	gameCreateFlags = XSESSION_CREATE_HOST | XSESSION_CREATE_USES_PEER_NETWORK;
	gameCreatePublicSlots = numPublic + numPrivate;
	gameCreatePrivateSlots = 0;
	memset( &taskOverlapped, 0, sizeof( taskOverlapped ) );
	taskOverlapped.dwCompletionContext = 1;
	DWORD result = XSessionCreate( gameCreateFlags, local.controllerID, gameCreatePublicSlots, gameCreatePrivateSlots, &nonce, &info144, &taskOverlapped, &session130 );
	AsyncStarted( 1 );
	task = 1;
	if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
		SessionFailed();
		return false;
	}
	return true;
}

/*
===========
vxLive::HostGame
===========
*/
bool vxLive::HostGame( void ) {
	if ( XUserGetSigninState( g_VenomInputControllerID.GetInteger() ) != eXUserSigninState_SignedInToLive ) {
		SessionFailed();
		return false;
	}
	cvarSystem->GetCVarInteger( "si_teamDamage" );
	int maxPlayers = cvarSystem->GetCVarInteger( "si_maxPlayers" );
	int numPrivate = cvarSystem->GetCVarInteger( "si_privateSlots" );
	cvarSystem->GetCVarInteger( "si_fragLimit" );
	cvarSystem->GetCVarInteger( "si_timeLimit" );
	int newGameType = GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) );
	int newMap = MapIndex( cvarSystem->GetCVarString( "si_map" ) );
	const int &numPublic = maxPlayers - numPrivate;
	bool isRanked = cvarSystem->GetCVarBool( "si_RankedMatch" );
	isHost = true;
	hostXnaddr = xnaddr;
	unknown58 = unknown28;
	map = newMap;
	lobbyPrivateSlots = numPrivate;
	lobbyPublicSlots = numPublic;
	gameType = newGameType;
	ranked = isRanked;
	if ( !InitLocalPlayer() ) {
		SessionFailed();
		return false;
	}
	XUserSetContext( local.controllerID, 1, newMap );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_MODE, newGameType );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_TYPE, isRanked ? X_CONTEXT_GAME_TYPE_RANKED : X_CONTEXT_GAME_TYPE_STANDARD );
	XUserSetProperty( local.controllerID, 0x2000000B, sizeof( local.xuid ), &local.xuid );
	XUserSetProperty( local.controllerID, 0x20000015, sizeof( local.contentMask ), &local.contentMask );
	XUserSetProperty( local.controllerID, X_PROPERTY_GAMER_HOSTNAME, sizeof( local.wideName ), local.wideName );
	gameCreateFlags = XSESSION_CREATE_HOST | XSESSION_CREATE_USES_STATS | XSESSION_CREATE_USES_PEER_NETWORK;
	if ( ranked ) {
		gameCreateFlags = XSESSION_CREATE_HOST | XSESSION_CREATE_USES_STATS | XSESSION_CREATE_USES_PEER_NETWORK | XSESSION_CREATE_USES_ARBITRATION;
	}
	gameCreatePublicSlots = numPublic + numPrivate;
	gameCreatePrivateSlots = 0;
	memset( &taskOverlapped, 0, sizeof( taskOverlapped ) );
	taskOverlapped.dwCompletionContext = 1;
	DWORD result = XSessionCreate( gameCreateFlags, local.controllerID, gameCreatePublicSlots, gameCreatePrivateSlots, &nonce, &info144, &taskOverlapped, &session130 );
	AsyncStarted( 1 );
	task = 1;
	if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
		SessionFailed();
		return false;
	}
	vxStats::GetInstance()->StartMatch( ranked );
	xenonPlayerList.ClearFeedback();
	for ( int i = 0; i < peers.Num(); i++ ) {
		xenonPlayerList.AddFeedbackPlayer( peers[i]->name, peers[i]->xuid );
	}
	return true;
}

/*
===========
vxLive::LeaveMatch
===========
*/
void vxLive::LeaveMatch( void ) {
	if ( isHost ) {
		hostState = 11;
	} else {
		local.state = 9;
	}
	MatchEnd();
}

/*
===========
vxLive::JoinGame
===========
*/
void vxLive::JoinGame( void ) {
	InitLocalPlayer();
	gameFlags = XSESSION_CREATE_USES_STATS | XSESSION_CREATE_USES_PEER_NETWORK;
	if ( ranked ) {
		gameFlags = XSESSION_CREATE_USES_STATS | XSESSION_CREATE_USES_PEER_NETWORK | XSESSION_CREATE_USES_ARBITRATION;
	}
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_MODE, GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_TYPE, ranked ? X_CONTEXT_GAME_TYPE_RANKED : X_CONTEXT_GAME_TYPE_STANDARD );
	if ( XSessionCreate( gameFlags, local.controllerID, publicSlots + privateSlots, 0, &nonce, &info144, NULL, &session130 ) != ERROR_SUCCESS ) {
		XGetOverlappedExtendedError( NULL );
		SessionFailed();
		return;
	}
	XSessionJoinLocal( session130, 1, &local.controllerID, &local.privateSlot, NULL );
	for ( int i = 0; i < peers.Num(); i++ ) {
		vxJoinTask_t *joinTask = NewPublicJoinTask( i );
		joinTasks.Append( joinTask );
		DWORD result = XSessionJoinRemote( session130, 1, &joinTask->xuid, &joinTask->privateSlot, &joinTask->overlapped );
		if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
			SessionFailed();
			return;
		}
	}
	netadr_t adr;
	adr.type = NA_IP;
	adr.port = 27719;
	*(DWORD *)adr.ip = hostAddr.s_addr;
	idAsyncNetwork::client.ConnectToServer( adr );
	local.state = 3;
	vxStats::GetInstance()->StartMatch( ranked );
	xenonPlayerList.ClearFeedback();
	for ( int i = 0; i < peers.Num(); i++ ) {
		xenonPlayerList.AddFeedbackPlayer( peers[i]->name, peers[i]->xuid );
	}
}

/*
===========
vxLive::JoinSystemLinkGame
===========
*/
void vxLive::JoinSystemLinkGame( void ) {
	InitLocalPlayer();
	gameFlags = XSESSION_CREATE_USES_PEER_NETWORK;
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_MODE, GameTypeIndex( cvarSystem->GetCVarString( "si_GameType" ) ) );
	XUserSetContext( local.controllerID, X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_STANDARD );
	if ( XSessionCreate( gameFlags, local.controllerID, publicSlots + privateSlots, 0, &nonce, &info144, NULL, &session130 ) != ERROR_SUCCESS ) {
		XGetOverlappedExtendedError( NULL );
		SessionFailed();
		return;
	}
	XSessionJoinLocal( session130, 1, &local.controllerID, &local.privateSlot, NULL );
	for ( int i = 0; i < peers.Num(); i++ ) {
		vxJoinTask_t *joinTask = NewPublicJoinTask( i );
		joinTasks.Append( joinTask );
		DWORD result = XSessionJoinRemote( session130, 1, &joinTask->xuid, &joinTask->privateSlot, &joinTask->overlapped );
		if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
			SessionFailed();
			return;
		}
	}
	netadr_t adr;
	adr.type = NA_IP;
	adr.port = 27719;
	*(DWORD *)adr.ip = hostAddr.s_addr;
	idAsyncNetwork::client.ConnectToServer( adr );
	local.state = 3;
}

/*
===========
vxLive::AddPlayersToGame
===========
*/
void vxLive::AddPlayersToGame( void ) {
	hostState = 4;
	task = 0;
	if ( idAsyncNetwork::server.IsActive() ) {
		DebugBreak();
	} else {
		idAsyncNetwork::server.Spawn();
	}
	for ( int i = 0; i < peers.Num(); i++ ) {
		vxJoinTask_t *joinTask = NewPublicJoinTask( i );
		joinTasks.Append( joinTask );
		DWORD result = XSessionJoinRemote( session130, 1, &joinTask->xuid, &joinTask->privateSlot, &joinTask->overlapped );
		if ( result != ERROR_SUCCESS && result != ERROR_IO_PENDING ) {
			SessionFailed();
		}
	}
	AsyncStopped( 1 );
}

/*
===========
vxLive::GameSessionFrame
===========
*/
void vxLive::GameSessionFrame( void ) {
	switch ( task ) {
	case 1:
		if ( XHasOverlappedIoCompleted( &taskOverlapped ) ) {
			if ( XGetOverlappedExtendedError( &taskOverlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
				return;
			}
			StartJoinLocal();
		}
		break;
	case 2:
		if ( XHasOverlappedIoCompleted( &taskOverlapped ) ) {
			if ( XGetOverlappedExtendedError( &taskOverlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
			} else {
				AddPlayersToGame();
			}
		}
		break;
	case 3:
	case 4:
	case 5:
	case 6:
	case 8:
		if ( XHasOverlappedIoCompleted( &taskOverlapped ) ) {
			if ( XGetOverlappedExtendedError( &taskOverlapped ) != ERROR_SUCCESS ) {
				SessionFailed();
				return;
			}
			if ( isHost ) {
				hostState = 8;
				XSessionStart( session130, 0, NULL );
				if ( ranked ) {
					XSessionStart( session180, 0, NULL );
				}
				common->Printf( "XSession Started (host)\n" );
			}
			local.state = 5;
			task = 0;
		}
		break;
	}
}

/*
===========
vxLive::RunFrame

Nothing but the second update runs while the loading-screen thread is up
===========
*/
void vxLive::RunFrame( void ) {
	local.controllerID = g_VenomInputControllerID.GetInteger();
	if ( !renderDevice.GetUnknown42() ) {
		UpdateBandwidth();
		ProcessNotifications();
		GameSessionFrame();
		CreateAndSearchFrame();
	}
	LobbyFrame();
	if ( !renderDevice.GetUnknown42() ) {
		TasksFrame();
	}
}

/*
===========
vxLive::StartSession
===========
*/
void vxLive::StartSession( void ) {
	if ( !active ) {
		return;
	}
	if ( isHost ) {
		if ( ranked ) {
			startTime = Sys_Milliseconds();
			hostState = 5;
		} else {
			hostState = 8;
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
			local.state = 4;
		} else {
			local.state = 6;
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
	if ( !isHost ) {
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
	bool inGame = false;
	if ( hostState > 2 || local.state > 2 ) {
		inGame = true;
	}

	EndSession( false, true );
	if ( xenonUserState.asyncState == 1 || xenonUserState.asyncState == 0 ) {
		AsyncStopped( 0 );
	}
	task = 0;
	searchTask = 0;
	active = false;
	hostState = 0;
	local.state = 0;
	peers.Clear();
	joinTasks.Clear();
	statsTasks.Clear();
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
