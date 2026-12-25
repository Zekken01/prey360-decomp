/*
===============================================================================

	Venom's voice chat (see vxVoice.h). Written from retail.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxVoice.h"
#include "../game/Game_local.h"	// XENON: retail's initialiser table has the game header's constants here

extern idCVar		g_VenomInputControllerID;

vxVoice				xenonVoice;

// XENON: counters, never read. Retail 0x82E81DB8 to 0x82E81DD0; names are UNVERIFIED
int					vxVoiceUnknown0 = 0;
int					vxVoiceBytesSent = 0;
int					vxVoiceBytesReceived = 0;
int					vxVoiceUnknown1 = 0;
int					vxVoiceUnknown2 = 0;
int					vxVoiceUnknown3 = 0;
int					vxVoiceUnknown4 = 0;


/*
===========
vxVoice::BuildMessage
===========
*/
int vxVoice::BuildMessage( XUID xuid ) {
	vxVoiceChunk_t chunk;

	if ( !port.GetPort() ) {
		return 0;
	}

	sendSize = 0;
	int controller = g_VenomInputControllerID.GetInteger();
	WORD size = localSize[controller];
	do {
		if ( size ) {
			if ( size + 3 > sizeof( chunk ) ) {
				break;
			}
			chunk.controller = controller;
			chunk.size = size;
			sendSize = 3;
			memcpy_s( chunk.data, sizeof( chunk.data ), localData[controller], localSize[controller] );
			sendSize += localSize[controller];
			localSize[controller] = 0;
		}
		sendTime = GetTickCount();
	} while ( 0 );

	msg.SetSize( 0 );
	msg.Init( msgBuf, sizeof( msgBuf ) );
	msg.WriteByte( 0 );				// the VDP header: 4 bytes of the message are encrypted
	msg.WriteByte( 4 );
	msg.WriteString( "VDP" );
	msg.WriteData( &xuid, sizeof( xuid ) );
	msg.WriteBits( sendSize, 32 );
	msg.WriteData( &chunk, sendSize );
	return sendSize;
}

/*
===========
vxVoice::Init
===========
*/
int vxVoice::Init( void ) {
	if ( initialized ) {
		Shutdown();
	}
	if ( !cvarSystem->GetCVarBool( "s_DisableSound" ) ) {
		XHV_INIT_PARAMS params = { 0 };
		XHV_PROCESSING_MODE localModes[] = { XHV_LOOPBACK_MODE, XHV_VOICECHAT_MODE };
		XHV_PROCESSING_MODE remoteModes[] = { XHV_VOICECHAT_MODE };

		params.dwMaxLocalTalkers = XUSER_MAX_COUNT;
		params.dwMaxRemoteTalkers = VX_MAX_TALKERS;
		params.localTalkerEnabledModes = (PXHV_PROCESSING_MODE)localModes;
		params.remoteTalkerEnabledModes = (PXHV_PROCESSING_MODE)remoteModes;
		params.dwNumLocalTalkerEnabledModes = 2;
		params.dwNumRemoteTalkerEnabledModes = 1;

		if ( !port.InitForPort( VX_PORT_VOICE, true ) ) {
			common->Printf( "Voice Failed to initialize - Port Creation error\n" );
			return 0;
		}
		if ( cvarSystem->GetCVarBool( "net_LANServer" ) ) {
			params.bRelaxPrivileges = TRUE;
		}
		if ( FAILED( XHVCreateEngine( &params, NULL, &engine ) ) ) {
			Shutdown();
			common->Printf( "Voice Failed to initialize - Failure creating XHV Engine\n" );
			return 0;
		}
		notifyListener = XNotifyCreateListener( XNOTIFY_SYSTEM );
		if ( notifyListener == NULL || notifyListener == INVALID_HANDLE_VALUE ) {
			Shutdown();
			common->Printf( "Voice Failed to initialize - Failure creating notification listener\n" );
			return 0;
		}
		sendSize = 0;
		sendTime = GetTickCount();
		for ( DWORD i = 0; i < XUSER_MAX_COUNT; i++ ) {
			registered[i] = 0;
			allowed[i] = 0;
		}
		vxVoiceUnknown0 = 0;
		vxVoiceUnknown1 = 0;
		vxVoiceUnknown2 = 0;
		vxVoiceUnknown3 = 0;
		vxVoiceUnknown4 = 0;
		common->Printf( "Voice Initialized\n" );
		initialized = 1;
	}
	return 1;
}

/*
===========
vxVoice::ReadMessages
===========
*/
int vxVoice::ReadMessages( void ) {
	int size;
	BOOL privilege;
	int received = 0;
	talkingMask = 0;

	idBitMsg readMsg;
	XUID xuid;
	netadr_t from;
	char id[1024];
	byte data[0x3FF0];
	byte buffer[0x4000];
	int i;

	if ( cvarSystem->GetCVarBool( "s_DisableSound" ) ) {
		return 1;
	}
	if ( !port.GetPort() ) {
		return 0;
	}

	engine->GetRemoteTalkers( &numTalkers, talkers );
	int controller = g_VenomInputControllerID.GetInteger();
	XUserCheckPrivilege( controller, XPRIVILEGE_COMMUNICATIONS, &privilege );
	if ( privilege ) {
		for ( i = 0; i < VX_MAX_TALKERS; i++ ) {
			allowed[i] = 1;
		}
	} else {
		XUserCheckPrivilege( controller, XPRIVILEGE_COMMUNICATIONS_FRIENDS_ONLY, &privilege );
		if ( privilege ) {
			for ( i = 0; i < VX_MAX_TALKERS; i++ ) {
				BOOL friends;
				XUserAreUsersFriends( controller, &talkers[i], 1, &friends, NULL );
				allowed[i] = ( friends != 0 );
			}
		} else {
			for ( i = 0; i < VX_MAX_TALKERS; i++ ) {
				allowed[i] = 0;
			}
		}
	}

	while ( port.GetPacket( from, buffer, size, sizeof( buffer ) ) ) {
		readMsg.Init( buffer, sizeof( buffer ) );
		readMsg.SetSize( size );
		readMsg.BeginReading();
		readMsg.ReadShort();		// the VDP header: how much of the message is encrypted
		readMsg.ReadString( id, sizeof( id ) );
		if ( !idStr::Icmp( id, "VDP" ) ) {
			readMsg.ReadData( &xuid, sizeof( xuid ) );
			int length = readMsg.ReadLong();
			readMsg.ReadData( data, length );
			SubmitVoice( data, length, xuid );
			received = 1;
			for ( i = 0; i < numTalkers; i++ ) {
				if ( talkers[i] == xuid && allowed[i] == 1 ) {
					talkingMask |= 1 << i;
				}
			}
		} else {
			common->Printf( "Voice: Unknown UDP Msg\n" );
		}
		readMsg.SetSize( 0 );
	}
	return received;
}

/*
===========
vxVoice::SendTo
===========
*/
void vxVoice::SendTo( const IN_ADDR &addr ) {
	netadr_t to;

	to.type = NA_IP;
	to.port = VX_PORT_VOICE;
	*(IN_ADDR *)to.ip = addr;
	xenonVoice.port.SendPacket( to, xenonVoice.msg.GetData(), xenonVoice.msg.GetSize() );
	vxVoiceBytesSent += xenonVoice.sendSize;
}

/*
===========
vxVoice::vxVoice
===========
*/
vxVoice::vxVoice( void ) {
	engine = NULL;
	initialized = 0;
}

/*
===========
vxVoice::~vxVoice
===========
*/
vxVoice::~vxVoice( void ) {
	Shutdown();
}

/*
===========
vxVoice::Shutdown
===========
*/
void vxVoice::Shutdown( void ) {
	if ( port.GetPort() ) {
		port.Close();
	}
	if ( notifyListener ) {
		CloseHandle( notifyListener );
	}
	if ( engine ) {
		RemoveAll();
		engine->Release();
		engine = NULL;
	}
	initialized = 0;
	common->Printf( "Voice Closed\n" );
}

/*
===========
vxVoice::RemoveAll
===========
*/
void vxVoice::RemoveAll( void ) {
	XUID xuids[VX_MAX_TALKERS];
	DWORD num = VX_MAX_TALKERS;

	engine->GetRemoteTalkers( &num, xuids );
	for ( DWORD i = 0; i < num; i++ ) {
		engine->UnregisterRemoteTalker( xuids[i] );
	}
	int controller = g_VenomInputControllerID.GetInteger();
	if ( registered[controller] ) {
		engine->UnregisterLocalTalker( controller );
		registered[controller] = 0;
	}
}

/*
===========
vxVoice::Update
===========
*/
int vxVoice::Update( void ) {
	if ( cvarSystem->GetCVarBool( "s_DisableSound" ) ) {
		return 1;
	}
	if ( !port.GetPort() ) {
		return 1;
	}

	UpdateLocalTalker();

	DWORD id;
	ULONG_PTR param;
	if ( XNotifyGetNext( notifyListener, 0, &id, &param ) && id == XN_SYS_MUTELISTCHANGED ) {
		UpdateMutes();
	}

	WORD size = 0;
	int send = 0;
	DWORD ready = engine->GetDataReadyFlags();
	int controller = g_VenomInputControllerID.GetInteger();
	if ( registered[controller] ) {
		if ( ready & ( 1 << controller ) ) {
			DWORD space = VX_VOICE_BUFFER - localSize[controller];
			if ( space < XHV_VOICECHAT_MODE_PACKET_SIZE ) {
				send = 1;
			} else {
				DWORD packets;
				engine->GetLocalChatData( controller, &localData[controller][localSize[controller]], &space, &packets );
				localSize[controller] += space;
				if ( localSize[controller] > VX_VOICE_SEND_SIZE ) {
					send = 1;
				}
			}
		}
		size = localSize[controller];
	}
	if ( size ) {
		if ( GetTickCount() - sendTime > VX_VOICE_SEND_TIME ) {
			send = 1;
		}
	}
	return send;
}

/*
===========
vxVoice::IsTalking
===========
*/
BOOL vxVoice::IsTalking( XUID xuid ) {
	if ( !port.GetPort() ) {
		return FALSE;
	}
	XUID localXuid = 0;
	int controller = g_VenomInputControllerID.GetInteger();
	XUserGetXUID( controller, &localXuid );
	if ( localXuid == xuid ) {
		return engine->IsLocalTalking( controller );
	}
	return engine->IsRemoteTalking( xuid );
}

/*
===========
vxVoice::UpdateLocalTalker
===========
*/
void vxVoice::UpdateLocalTalker( void ) {
	XUID xuid = 0;

	if ( port.GetPort() ) {
		int controller = g_VenomInputControllerID.GetInteger();
		if ( XUserGetXUID( controller, &xuid ) == ERROR_SUCCESS ) {
			if ( !registered[controller] ) {
				if ( SUCCEEDED( engine->RegisterLocalTalker( controller ) ) ) {
					if ( SUCCEEDED( engine->StartLocalProcessingModes( controller, (const PXHV_PROCESSING_MODE)&XHV_VOICECHAT_MODE, 1 ) ) ) {
						registered[controller] = 1;
						localSize[controller] = 0;
						common->Printf( "Local Player (controller %d) registered with Voice chat\n", controller );
					}
				}
			}
		} else if ( registered[controller] ) {
			engine->UnregisterLocalTalker( controller );
			registered[controller] = 0;
			common->Printf( "Local Player (controller %d) Unregistered from Voice chat\n", controller );
		}
	}
}

/*
===========
vxVoice::AddPlayer
===========
*/
void vxVoice::AddPlayer( XUID xuid ) {
	if ( !cvarSystem->GetCVarBool( "s_DisableSound" ) && port.GetPort() ) {
		if ( engine->RegisterRemoteTalker( xuid, NULL, NULL, NULL ) == S_OK ) {
			common->Printf( "Registered remote player (XUID: %08x) with voice chat\n", xuid );
			engine->StartRemoteProcessingModes( xuid, (const PXHV_PROCESSING_MODE)&XHV_VOICECHAT_MODE, 1 );
			int controller = g_VenomInputControllerID.GetInteger();
			if ( registered[controller] ) {
				BOOL muted = FALSE;
				if ( XUserMuteListQuery( controller, xuid, &muted ) ) {
					muted = FALSE;
				}
				engine->SetPlaybackPriority( xuid, controller, muted ? XHV_PLAYBACK_PRIORITY_NEVER : XHV_PLAYBACK_PRIORITY_MAX );
			}
		} else {
			common->Printf( "Failed to register remote player (XUID: %08x) with voice chat\n", xuid );
		}
	}
}

/*
===========
vxVoice::RemovePlayer
===========
*/
void vxVoice::RemovePlayer( XUID xuid ) {
	if ( !cvarSystem->GetCVarBool( "s_DisableSound" ) && port.GetPort() ) {
		if ( engine->UnregisterRemoteTalker( xuid ) == S_OK ) {
			common->Printf( "Unregistered remote player (XUID: %08x) from voice chat\n", xuid );
		} else {
			common->Printf( "Failed to unregister remote player (XUID: %08x) from voice chat\n", xuid );
		}
	}
}

/*
===========
vxVoice::SubmitVoice
===========
*/
void vxVoice::SubmitVoice( const byte *data, WORD size, XUID xuid ) {
	vxVoiceBytesReceived += size;
	while ( size ) {
		const vxVoiceChunk_t *chunk = (const vxVoiceChunk_t *)data;
		DWORD chunkSize = chunk->size;
		if ( IsAllowed( xuid ) == 1 ) {
			engine->SubmitIncomingChatData( xuid, chunk->data, &chunkSize );
		}
		int left = (WORD)size - chunk->size - 3;
		size = (WORD)left;
		data += chunk->size + 3;
	}
}

/*
===========
vxVoice::UpdateMutes
===========
*/
void vxVoice::UpdateMutes( void ) {
	XUID xuids[VX_MAX_TALKERS];
	DWORD num = VX_MAX_TALKERS;

	engine->GetRemoteTalkers( &num, xuids );
	int controller = g_VenomInputControllerID.GetInteger();
	if ( registered[controller] ) {
		for ( DWORD i = 0; i < num; i++ ) {
			BOOL muted = FALSE;
			if ( XUserMuteListQuery( controller, xuids[i], &muted ) ) {
				muted = FALSE;
			}
			engine->SetPlaybackPriority( xuids[i], controller, muted ? XHV_PLAYBACK_PRIORITY_NEVER : XHV_PLAYBACK_PRIORITY_MAX );
		}
	}
}

/*
===========
vxVoice::IsAllowed
===========
*/
int vxVoice::IsAllowed( XUID xuid ) {
	if ( !port.GetPort() ) {
		return 0;
	}
	BOOL muted = FALSE;
	if ( XUserMuteListQuery( g_VenomInputControllerID.GetInteger(), xuid, &muted ) ) {
		return 0;
	}
	if ( muted == TRUE ) {
		return 0;
	}
	for ( DWORD i = 0; i < numTalkers; i++ ) {
		if ( talkers[i] == xuid ) {
			return allowed[i];
		}
	}
	return 0;
}
