#ifndef __VXLIVE_H__
#define __VXLIVE_H__

/*
===============================================================================

	Venom's Xbox Live code. Retail has no class name for it; vxLive follows Venom's vx sound
	classes and is UNVERIFIED.

	One static instance (retail 0x840E4248, about 0x2040 bytes) behind a function-local static
	(GetInstance, retail 0x827D4490; constructor 0x827D40F8).

	Init (retail 0x827D4688) starts XNet and Winsock 2.2, starts XOnline (DebugBreak on each
	failure), clears the session state and adds the "listLiveServers" command.

===============================================================================
*/

// XENON: a map vxLive knows beyond the built-in ones. Layout UNVERIFIED past the name and id
struct vxMapEntry_t {
	idStr				name;
	byte				unknown20[0x28 - 0x20];
	DWORD				id;
};

struct vxPeer_t {									// a player in the session. Name and members UNVERIFIED
	byte				unknown00[0x30];
	int					clientNum;						// 0x30
	byte				unknown34[0x64 - 0x34];
	int					heardTime;						// 0x64: Sys_Milliseconds of the last message
};

class vxLive {
public:
	static vxLive *		GetInstance( void );			// 0x827D4490
	bool				Init( void );					// 0x827D4688
	void				RunFrame( void );				// 0x827D9020: run by idAsyncNetwork::RunFrame. UNVERIFIED names
														// for this and the six functions it calls
	void				UpdateBandwidth( void );		// 0x827D4508
	void				ProcessNotifications( void );	// 0x827D7380
	void				AsyncStopped( int code );		// 0x827D3948: the notification handlers, inlined into
	void				OnInviteAccepted( DWORD controller );	// 0x827D3F40	ProcessNotifications
	void				OnLiveConnectionChanged( HRESULT hr );	// 0x827D3F60
	void				OnStorageDevicesChanged( void );		// 0x827D3FB0
	void				OnSystemUI( BOOL open );				// 0x827D3FD0
	void				OnSigninChanged( void );				// 0x827D4818
	void				OnInputDevicesChanged( void );			// 0x827D7278
	void				OnProfileSettingChanged( void );		// retail has five empty handlers at 0x827D38D8..0x827D38F8;
	void				OnMuteListChanged( void );				// the switch matches retail with these four; the fifth is UNKNOWN
	void				OnVoiceChatAway( void );
	void				OnXMPStateChanged( void );
	int					GameTypeIndex( const char *gameType );	// 0x827D4000: SinglePlayer 0 .. Team DM 3, -1 if unknown
	const char *		MapName( int map );				// 0x827D4068
	int					MapIndex( const char *map );	// 0x827D4828: the reverse; -1 if unknown. UNVERIFIED name
	void				EndSession( bool notifyPeers, bool keepHandles );	// 0x827CD528: sends QUIT/SQUIT, closes the ports and sessions. UNVERIFIED names
	void				LeaveSession( void );			// 0x827D5BC8: clears three lists, stops the async network, then EndSession( false, false ). UNVERIFIED
	ULONGLONG			NewNonce( void );				// 0x827D3850
	void				OnXMPControllerChanged( BOOL titleHasControl );	// 0x827D3888
	void				StartJoinLocal( void );			// 0x827D3900: joins the controller's user to session130 as task 2. UNVERIFIED name
	void				SetClientNum( int num ) { clientNum = num; common->Printf( "ClientNum: %d\n", num ); }	// 0x827CBB58
	void				ClientHeard( int num );			// 0x827D3748: notes when a player's peer was last heard. UNVERIFIED names
	void				StartSession( void );			// 0x827CD9E8: "XSession Started"
	void				SessionFailed( void );			// 0x827D5C90: UNVERIFIED name
	bool				VenomLive8000( void );			// 0x827D8000: hosts a match from the si_ settings; fails unless signed in to Live
	void				VenomLive8E80( void );			// 0x827D8E80: steps the XSession task
	void				VenomLive1ED0( void );			// 0x827D1ED0
	void				VenomLive2FB8( void );			// 0x827D2FB8
	void				VenomLive6BD8( void );			// 0x827D6BD8

	XNADDR				xnaddr;							// 0x00: the title's address, waited for by Init
	byte				unknown024[0x30 - 0x24];		// UNKNOWN
	int					unknown30;						// 0x30: UNKNOWN, cleared by Init
	byte				unknown034[0x7C - 0x34];		// UNKNOWN
	bool				unknown7C;						// 0x7C: UNKNOWN; picks 0xA4 or 0x1C68 as the state idSessionLocal::Draw tests
	bool				unknown7D;						// 0x7D: UNKNOWN, cleared by Init
	byte				unknown7E[0x80 - 0x7E];			// UNKNOWN
	int					hostHeardTime;					// 0x80: Sys_Milliseconds of the last message as a client. Names UNVERIFIED
	int					startTime;						// 0x84: when a ranked host began registering players
	byte				unknown88[0xA4 - 0x88];			// UNKNOWN
	int					unknownA4;						// 0xA4: UNKNOWN state
	idPort				port0;							// 0xA8: three ports. UNVERIFIED
	idPort				port1;							// 0xD0
	idPort				port2;							// 0xF8
	byte				unknown120[0x12C - 0x120];		// UNKNOWN
	bool				ranked;							// 0x12C: arbitrated session; the other kind prints "standard". Name UNVERIFIED
	HANDLE				session130;						// 0x130: an XSession handle, INVALID_HANDLE_VALUE when closed. UNVERIFIED role
	byte				unknown134[0x138 - 0x134];		// UNKNOWN
	ULONGLONG			nonce;							// 0x138: from XNetRandom
	byte				unknown140[0x180 - 0x140];		// UNKNOWN
	HANDLE				session180;						// 0x180: a second XSession handle. UNVERIFIED role
	byte				unknown184[0x1C18 - 0x184];		// UNKNOWN
	int					clientNum;						// 0x1C18: set by the async client and server
	byte				unknown1C1C[0x1C5C - 0x1C1C];	// UNKNOWN
	int					controllerID;					// 0x1C5C: g_VenomInputControllerID, copied each frame
	byte				unknown1C60[0x1C68 - 0x1C60];	// UNKNOWN
	int					unknown1C68;					// 0x1C68: UNKNOWN state
	byte				unknown1C6C[0x1C88 - 0x1C6C];	// UNKNOWN
	unsigned __int64	unknown1C88;					// 0x1C88: UNKNOWN, cleared by Init
	idList<vxPeer_t *>	peers;							// 0x1C90: four lists, the other element types UNKNOWN
	idList<int>			unknownList1CA0;
	idList<int>			unknownList1CB0;
	idList<vxMapEntry_t *>	mapEntries;				// 0x1CC0: maps beyond the built-in eight. UNVERIFIED
	byte				unknown1CD0[0x1CDC - 0x1CD0];	// UNKNOWN
	XOVERLAPPED			taskOverlapped;					// 0x1CDC: the pending XSession task
	byte				unknown1CF8[0x1D20 - 0x1CF8];	// UNKNOWN
	int					unknown1D20;					// 0x1D20: UNKNOWN, cleared by Init
	byte				unknown1D24[0x1DD8 - 0x1D24];	// UNKNOWN
	XSESSION_REGISTRATION_RESULTS *	registration;		// 0x1DD8: arbitration results, cleared by Init
	DWORD				registrationSize;				// 0x1DDC
	WSADATA				wsaData;						// 0x1DE0: from WSAStartup
	HANDLE				notifyListener;					// 0x1F70: XNotifyCreateListener( XNOTIFY_ALL )
	int					task;							// 0x1F74: the XSession task in progress (2 joining). Init clears these two
	int					unknown1F78;
	XNQOS *				qos;							// 0x1F7C: the pending bandwidth probe
	DWORD				nextQosTime;					// 0x1F80: GetTickCount time of the next probe
	int					bandwidthLevel;					// 0x1F84: 2 (under 32 kbit/s) to 8 (112 kbit/s and up). Name UNVERIFIED
	int					unknown1F88;					// 0x1F88: UNKNOWN, cleared by Init
	byte				unknown1F8C[0x202C - 0x1F8C];	// UNKNOWN
	bool				unknown202C;					// 0x202C: UNKNOWN, cleared by Init
	byte				unknown202D[0x2038 - 0x202D];	// UNKNOWN
	unsigned __int64	unknown2038;					// 0x2038: UNKNOWN, cleared by Init
};

#endif /* !__VXLIVE_H__ */
