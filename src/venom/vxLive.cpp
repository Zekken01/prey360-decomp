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

// XENON: retail 0x82067C88, the si_GameType names Live sessions use
extern const vxNameValue_t vxGameTypes[4] = {
	{ "SinglePlayer",	0 },
	{ "Multiplayer",	1 },
	{ "Deathmatch",		2 },
	{ "Team DM",		3 },
};

extern idCVar		g_VenomInputControllerID;

bool				xenonMapKnown[32];


static void ListLiveServers_f( const idCmdArgs &args );

/*
===========
vxLive::vxLive
===========
*/
vxLive::vxLive( void ) {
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
vxLive::RunFrame

Nothing but the second update runs while the loading-screen thread is up
===========
*/
void vxLive::RunFrame( void ) {
	local.controllerID = XenonControllerID();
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
vxLive::HostGame
===========
*/
bool vxLive::HostGame( void ) {
	if ( XUserGetSigninState( XenonControllerID() ) != eXUserSigninState_SignedInToLive ) {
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
vxLive::InitLocalPlayer
===========
*/
bool vxLive::InitLocalPlayer( void ) {
	local.controllerID = XenonControllerID();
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
ListLiveServers_f

Retail's command only fetches the instance; the listing itself is gone
===========
*/
static void ListLiveServers_f( const idCmdArgs &args ) {
	vxLive::GetInstance();
}

/*
===========
vxLive::UpdateBandwidth

While signed in to Live, probe the bandwidth every two minutes and keep it as a level
===========
*/
void vxLive::UpdateBandwidth( void ) {
	if ( XUserGetSigninState( XenonControllerID() ) != eXUserSigninState_SignedInToLive ) {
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
vxLive::GetInstance
===========
*/
vxLive *vxLive::GetInstance( void ) {
	static vxLive live;
	return &live;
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
vxLive::ListResults

Fills the menu's list with the Live matches found, or, with unknown202C set, picks the closest
match this console has the content for
===========
*/
void vxLive::ListResults( void ) {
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
						if ( best ) {
							if ( resultsQos->axnqosinfo[i].wRttMedInMsecs < resultsQos->axnqosinfo[quickResult].wRttMedInMsecs ) {
							best = result;
							quickResult = i;
							}
						} else {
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
			static const char qosIcons[][16] = { "mtr_goodQOS", "mtr_poorQOS", "mtr_badQOS" };		// retail 0x820847C8
			unsigned int quality = 2;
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
			case XN_LIVE_CONTENT_INSTALLED:	// or another message between XN_LIVE_INVITE_ACCEPTED and XN_LIVE_VOICECHAT_AWAY: a guess
				OnContentInstalled();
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
vxLive::OnInputDevicesChanged

A removed controller opens the start menu, or flags it for when no menu is up
===========
*/
void vxLive::OnInputDevicesChanged( void ) {
	XINPUT_CAPABILITIES caps;

	int controller = XenonControllerID();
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
			common->Printf( "Successfully %s (%u)", joinTasks[i]->joining ? "added" : "removed", joinTasks[i]->nameHash );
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
vxLive::MatchEnd

Shows the results, and on Live writes every player's leaderboard rows
===========
*/
void vxLive::MatchEnd( void ) {
	vxStatEntry_t *stats;
	vxAward_t awards[VX_MAX_PLAYERS];
	DWORD result;
	int i;

	common->Printf( "***************\n MATCH END \n********************\n" );
	if ( ranked ) {
		for ( i = 0; i < peers.Num(); i++ ) {
			stats = vxStats::GetInstance()->GetStats( peers[i]->name );
			awards[i].score = 0 > stats->kills ? 0 : stats->kills;
			awards[i].deaths = stats->deaths;
		}
		stats = vxStats::GetInstance()->GetStats( local.name );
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
		stats = vxStats::GetInstance()->GetStats( local.name );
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
				stats = vxStats::GetInstance()->GetStats( peers[i]->name );
				vxStatsTask_t *statsTask = new vxStatsTask_t;
				statsTask->unknown128 = true;
				statsTask->leaving = false;
				statsTask->xuid = peers[i]->xuid;
				statsTask->skill[0].dwPropertyId = X_PROPERTY_RELATIVE_SCORE;
				statsTask->skill[0].value.nData = stats->kills + stats->kills / ( stats->deaths + 1 );
				statsTask->skill[0].value.type = XUSER_DATA_TYPE_INT32;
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
vxLive::OnSigninChanged
===========
*/
void vxLive::OnSigninChanged( void ) {
	xenonUserState.SigninChanged( true );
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
vxLive::OnSystemUI
===========
*/
void vxLive::OnSystemUI( BOOL open ) {
	xenonUserState.systemUIOpen = open;
	do {	// leaves early, so the linker does not inline the start alone
		if ( xenonUserState.unknown24 != 0 || open ) {
			break;
		}
		xenonUserState.SetUnknown24( 1 );
	} while ( 0 );
}

/*
===========
vxLive::OnStorageDevicesChanged
===========
*/
void vxLive::OnStorageDevicesChanged( void ) {
	xenonUserState.SetStorageChanged( 1 );
	xenonUserState.SetUnknown74( 0 );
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
vxLive::OnInviteAccepted
===========
*/
void vxLive::OnInviteAccepted( DWORD controller ) {
	xenonUserState.SetInvite( 1, controller );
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
vxLive::AsyncStopped
===========
*/
void vxLive::AsyncStopped( int code ) {
	common->Printf( "Async stopped (%d)!!\n", code );
	xenonUserState.asyncState = 2;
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
vxLive::OnContentInstalled
===========
*/
void vxLive::OnContentInstalled( void ) {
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
vxLive::OnMuteListChanged
===========
*/
void vxLive::OnMuteListChanged( void ) {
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
vxLive::NewNonce
===========
*/
ULONGLONG vxLive::NewNonce( void ) {
	XNetRandom( (BYTE *)&nonce, sizeof( nonce ) );
	return nonce;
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
vxLive::SelectedResult
===========
*/
int vxLive::SelectedResult( void ) {
	return resultsGUI->GetSelection( NULL, 1 );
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
