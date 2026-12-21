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
	socket130 = INVALID_SOCKET;
	socket180 = INVALID_SOCKET;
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
	unknown1DD8 = 0;
	unknown1F74 = 0;
	unknown1F78 = 0;
	unknown7D = false;
	unknownA4 = 0;
	unknown1C68 = 0;
	notifyListener = XNotifyCreateListener( XNOTIFY_ALL );
	unknownList1C90.Clear();
	unknownList1CA0.Clear();
	unknownList1CB0.Clear();
	unknownList1CC0.Clear();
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
			case XN_SYS_INPUTDEVICESCHANGED:
				OnInputDevicesChanged();
				break;
			case XN_LIVE_CONNECTIONCHANGED:
				OnLiveConnectionChanged( param );
				break;
			case XN_LIVE_INVITE_ACCEPTED:
				OnInviteAccepted( param );
				break;
			case XN_LIVE_VOICECHAT_AWAY:
				break;
			case XN_XMP_PLAYBACKCONTROLLERCHANGED:
				cvarSystem->SetCVarFloat( "s_XMPVolumeMod", param ? 1.0f : 0.0f );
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
	unknownList1C90.Clear();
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
