#ifndef __VXLIVE_H__
#define __VXLIVE_H__

#include <xonline.h>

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
struct vxNameValue_t {
	const char *		name;
	int					value;
};

extern const vxNameValue_t vxGameTypes[4];			// 0x82067C88: the si_GameType names Live sessions use

struct vxMapEntry_t {
	idStr				name;
	ULONGLONG			contentMask;					// 0x20: the content package's bit
	DWORD				id;								// 0x28
};

struct vxPeer_t {									// a player in the session. Names UNVERIFIED
	XUID				xuid;							// 0x00
	XNADDR				xnaddr;							// 0x08
	IN_ADDR				inAddr;							// 0x2C
	int					clientNum;						// 0x30: -1 until the game server gives one
	WCHAR				wideName[16];					// 0x34
	char				name[16];						// 0x54: the gamertag
	int					heardTime;						// 0x64: Sys_Milliseconds of the last message
	int					unknown68;						// 0x68: UNKNOWN
	int					unknown6C;						// 0x6C: UNKNOWN
	char				team;							// 0x70: 0 red, 1 blue
	DWORD				controllerID;					// 0x74: g_VenomInputControllerID, copied each frame; the local player only
	BOOL				privateSlot;					// 0x78: joined by invitation
	bool				missing;						// 0x7C: not in the host's last list of players
	int					state;							// 0x80: how far its game is: 1 joining, 2 in the lobby, up to 8 playing. UNVERIFIED
	bool				ready;							// 0x84
	bool				unknown85;						// 0x85: UNKNOWN
	int					connectState;					// 0x88: 1 its address is asked for, 2 connected, 3 timed out
	int					score[4];						// 0x8C: see SetScore
	ULONGLONG			contentMask;					// 0xA0: a bit for each downloaded map package
};

struct vxSearchResult_t {							// a system link match. Names UNVERIFIED
	XSESSION_INFO		info;							// 0x00
	char				hostName[16];					// 0x3C
	int					maxPlayers;						// 0x4C
	int					numPlayers;						// 0x50
	int					gameType;						// 0x54
	int					map;							// 0x58
	int					unknown5C;						// 0x5C: UNKNOWN
	ULONGLONG			contentMask;					// 0x60
};

struct vxQosData_t {								// what the host answers bandwidth probes with
	char				mapName[32];
	char				version[32];					// VX_LIVE_VERSION
};

struct vxJoinTask_t {								// a pending XSessionJoinRemote or XSessionLeaveRemote. Names UNVERIFIED
	XOVERLAPPED			overlapped;						// 0x00
	XUID				xuid;							// 0x20
	BOOL				privateSlot;					// 0x28
	int					joining;						// 0x2C: 0 leaving
	int					unknown30;						// 0x30: UNKNOWN
	int					nameHash;						// 0x34
};

struct vxStatsTask_t {								// a pending XSessionWriteStats. Names UNVERIFIED
	XUID				xuid;							// 0x00
	XSESSION_VIEW_PROPERTIES	views[4];				// 0x08: the skill leaderboard, then statsViews
	XUSER_PROPERTY		skill[2];						// 0x38: score and team
	XUSER_PROPERTY		stats[8];						// 0x68: five are used
	bool				unknown128;						// 0x128: UNKNOWN, true
	XOVERLAPPED			overlapped;						// 0x12C
	bool				leaving;						// 0x148: remove the player from the sessions afterwards
};

struct vxAward_t {									// a player's line in SplitAwards. Names UNVERIFIED
	DWORD				score;
	DWORD				deaths;
	DWORD				award;							// out
};

static const int VX_MAX_RESULTS		= 8;			// Live matches one search returns

#define VX_LIVE_VERSION		"20060607.2"
static const int VX_PORT_SEARCH		= 19998;		// system link search
static const int VX_PORT_CLIENT		= 19999;		// messages to the clients
static const int VX_PORT_HOST		= 20000;		// messages to the host

static const int VX_MAX_SEARCH_HOSTS	= 20;

struct vxSearchHosts_t {							// who hosts each match found, for the gamer cards. Names UNVERIFIED
						vxSearchHosts_t( void ) {}		// a constructor puts it behind xenonPlayerList (0x836D7E20)
						~vxSearchHosts_t( void ) {}		// retail registers an empty one
	XUID				FindHost( int result );			// 0x82806940: 0 if unknown
	void				Add( int result, XUID xuid );	// 0x82806990

	int					num;							// 0x00
	XUID				xuids[VX_MAX_SEARCH_HOSTS];		// 0x08
	int					results[VX_MAX_SEARCH_HOSTS];	// 0xA8
};

void					Net_WaitForTitleXnAddr( XNADDR *address );	// win_net.cpp. Name UNVERIFIED

extern vxSearchHosts_t	xenonSearchHosts;				// 0x836D7E20
extern bool			xenonMapKnown[32];				// 0x829D5054: whether this console has the map of each match found. Name UNVERIFIED

class vxLive {
public:
						vxLive( void );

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
	void				OnContentInstalled( void );
	int					GameTypeIndex( const char *gameType );	// 0x827D4000: SinglePlayer 0 .. Team DM 3, -1 if unknown
	const char *		MapName( int map );				// 0x827D4068
	int					MapIndex( const char *map );	// 0x827D4828: the reverse; -1 if unknown. UNVERIFIED name
	ULONGLONG			MapContent( const char *map );	// 0x827D4190: the content package a map comes from, 0 for the built-in ones
	void				AddMapEntry( const char *name, ULONGLONG contentMask, int id );	// 0x827D4228
	void				EndSession( bool notifyPeers, bool keepHandles );	// 0x827CD528: sends QUIT/SQUIT, closes the ports and sessions. UNVERIFIED names
	void				LeaveSession( void );			// 0x827D5BC8: clears three lists, stops the async network, then EndSession( false, false ). UNVERIFIED
	ULONGLONG			NewNonce( void );				// 0x827D3850
	void				OnXMPControllerChanged( BOOL titleHasControl );	// 0x827D3888
	void				StartJoinLocal( void );			// 0x827D3900: joins the controller's user to session130 as task 2. UNVERIFIED name
	byte				InLobby( void );				// 0x827CBB20
	void				ReadQuickWeapons( void );		// 0x827CBB88: from the profile's title setting 2
	vxPeer_t *			GetPeer( int num );				// 0x827CBCD0: by client number, NULL if unknown
	void				WriteQuickWeapons( void );		// 0x827CBD30
	void				SetScore( int num, int score0, int score1, int score2, int score3 );	// 0x827CBE38
	void				SetQosMap( const char *map );	// 0x827CC030: the host answers bandwidth probes with the map's name
	void				SetTeam( char team );			// 0x827CC148
	void				SendPeerInfo( netadr_t from, const idBitMsg &msg );		// 0x827CC230: answers a request for a player's address
	void				ReadPeerState( netadr_t from, const idBitMsg &msg );	// 0x827CC450
	void				ReadLobbyState( const idBitMsg &msg );					// 0x827CC618
	void				AnswerSearch( netadr_t from, const idBitMsg &msg );		// 0x827CC758: tells a system link search about this match
	void				ReadSearchAnswer( netadr_t from, const idBitMsg &msg );	// 0x827CCCC0: adds a line to the list of matches
	void				Disconnect7( netadr_t from, const idBitMsg &msg );		// 0x827CD920: these two end the session with a reason. UNVERIFIED names
	void				Disconnect1( netadr_t from, const idBitMsg &msg );		// 0x827CD980
	void				ToggleReady( void );			// 0x827CDB88: the host's starts the match
						// inline: ReadPlayerList stands a round of the linker later than ToggleReady alone explains. A guess
	void				Unready( void ) { if ( local.ready ) { ToggleReady(); } }
	vxJoinTask_t *		NewJoinTask( int num, int joining );		// helpers, inlined
	vxJoinTask_t *		NewPublicJoinTask( int num );
	void				RemovePeer( int num );			// 0x827CDD38: drops a player from the match
	void				CheckTimeouts( void );			// 0x827CE730
	bool				JoinMatch( int result, bool invited );	// 0x827CEB80
	void				SelectStatsViews( bool teams );
	bool				JoinSystemLink( int result );	// 0x827CEFE0
	void				ReadQuit( netadr_t from, const idBitMsg &msg );			// 0x827CF2C0
	void				ReadFull( netadr_t from, const idBitMsg &msg );			// 0x827CF2B8: UNVERIFIED name
	void				ReadPeerInfo( netadr_t from, const idBitMsg &msg );		// 0x827CF350: what SendPeerInfo answered
	void				EnterLobby( void );				// 0x827D0308: the session exists; opens the ports. UNVERIFIED names
	void				SessionCreated( void );			// 0x827D0490
	bool				HostSystemLink( void );			// 0x827D05A0
	bool				HostMatch( void );				// 0x827D08D8
	void				HostFrame( void );				// 0x827D0D18
	void				ReadJoin( netadr_t from, const idBitMsg &msg );	// 0x827CF708: the LC message
	void				ReadPlayerList( netadr_t from, const idBitMsg &msg );	// 0x827D2178: the host's HB message
	void				ClientFrame( void );			// 0x827D2B70
	void				JoinGame( void );				// 0x827D83A0: a client enters the game session. UNVERIFIED names
	void				JoinSystemLinkGame( void );		// 0x827D87C0
	int					SelectedResult( void );			// 0x827D35E8: the match picked in the menu
	int					NumPeersWithout( ULONGLONG content );	// 0x827D3608: players who lack a content package
	ULONGLONG			ResultContent( int result );	// 0x827D3650: the content packages a match needs
	bool				WaitingForPlayers( void );		// 0x827D37E0. UNVERIFIED name
	void				AsyncStarted( int code );		// 0x827D3998
	void				SplitAwards( vxAward_t *awards, int num );	// 0x827D3AE8: shares out points by score and deaths. UNVERIFIED name
	void				ListResults( void );			// 0x827D49D0
	void				ProbeResults( void );			// 0x827D75A0: measures the connection to each match found
	void				StartSearch( void );			// 0x827D76C0
	void				SearchMatches( idListGUI *gui );	// 0x827D77A8
	void				SearchSystemLink( idListGUI *gui );	// 0x827D7990
	bool				InitLocalPlayer( void );		// 0x827D7BD0: gamertag, XUID and address
	void				SetClientNum( int num );			// 0x827CBB58
	void				ClientHeard( int num );			// 0x827D3748: notes when a player's peer was last heard. UNVERIFIED names
	void				StartSession( void );			// 0x827CD9E8: "XSession Started"
	void				SessionFailed( void );			// 0x827D5C90: UNVERIFIED name
	void				MatchEnd( void );				// 0x827D5E58: scores, awards and leaderboards. UNVERIFIED names
	bool				HostSystemLinkGame( void );		// 0x827D7D48: creates the game session from the si_ settings
	bool				HostGame( void );				// 0x827D8000: the same on Live; fails unless signed in
	void				LeaveMatch( void );				// 0x827D8378: the match ended early
	void				AddPlayersToGame( void );		// 0x827D8B68: starts the game server and registers everyone
	void				GameSessionFrame( void );		// 0x827D8E80: steps the game session's XSession task
	void				CreateAndSearchFrame( void );	// 0x827D1ED0: steps session creation and searches. UNVERIFIED names
	void				LobbyFrame( void );				// 0x827D2FB8
	void				TasksFrame( void );				// 0x827D6BD8: finishes joinTasks and statsTasks

	XNADDR				xnaddr;							// 0x00: the title's address, waited for by Init
	byte				unknown024[0x28 - 0x24];		// UNKNOWN
	ULONGLONG			unknown28;						// 0x28: UNKNOWN, copied to unknown58 with the address
	IN_ADDR				inAddr;							// 0x30: cleared by Init
	XNADDR				hostXnaddr;						// 0x34: the host a client is connected to
	ULONGLONG			unknown58;						// 0x58: UNKNOWN
	IN_ADDR				hostAddr;						// 0x60
	byte				unknown064[0x7C - 0x64];		// UNKNOWN
	bool				isHost;							// 0x7C
	bool				active;							// 0x7D: in a session
	byte				unknown7E[0x80 - 0x7E];			// UNKNOWN
	DWORD				hostHeardTime;					// 0x80: Sys_Milliseconds of the last message as a client. Names UNVERIFIED
	int					startTime;						// 0x84: when a ranked host began registering players
	DWORD				statsViews[3];					// 0x88: the title's leaderboards for this kind of match
	DWORD				skillView;						// 0x94: the game type's skill leaderboard, 0xFFFFxxxx ranked, 0xFFFExxxx standard
	int					teamCounts[2];					// 0x98: players in each team, the host's own count
	int					nextTeam;						// 0xA0: the team a new player joins
	int					hostState;						// 0xA4: 1 creating the session, 2 in the lobby, 5 registering players, 8 playing. UNVERIFIED
	idPort				port0;							// 0xA8: three ports. UNVERIFIED
	idPort				port1;							// 0xD0
	idPort				port2;							// 0xF8
	DWORD				searchEndTime;					// 0x120: GetTickCount time at which a system link search ends
	DWORD				privateSlots;					// 0x124: of the session at 0x130. UNVERIFIED
	DWORD				publicSlots;					// 0x128
	bool				ranked;							// 0x12C: arbitrated session; the other kind prints "standard". Name UNVERIFIED
	bool				joinedByInvite;					// 0x12D
	HANDLE				session130;						// 0x130: an XSession handle, INVALID_HANDLE_VALUE when closed. UNVERIFIED role
	byte				unknown134[0x138 - 0x134];		// UNKNOWN
	ULONGLONG			nonce;							// 0x138: from XNetRandom
	DWORD				gameFlags;						// 0x140: XSESSION_CREATE_ of the game session
	XSESSION_INFO		info144;						// 0x144: the game session, sent to the clients
	HANDLE				session180;						// 0x180: a second XSession handle. UNVERIFIED role
	ULONGLONG			nonce188;						// 0x188
	DWORD				sessionFlags;					// 0x190
	XSESSION_INFO		info194;						// 0x194: the lobby session
	int					map;							// 0x1D0: see MapIndex
	int					gameType;						// 0x1D4: see GameTypeIndex
	int					lobbyPublicSlots;				// 0x1D8
	int					lobbyPrivateSlots;				// 0x1DC
	int					numResults;						// 0x1E0
	vxSearchResult_t	results[64];					// 0x1E8: the system link matches found
	vxPeer_t			local;							// 0x1BE8: this console's player
	idList<vxPeer_t *>	peers;							// 0x1C90: four lists, the other element types UNKNOWN
	idList<vxJoinTask_t *>	joinTasks;					// 0x1CA0
	idList<vxStatsTask_t *>	statsTasks;					// 0x1CB0
	idList<vxMapEntry_t *>	mapEntries;				// 0x1CC0: maps beyond the built-in eight. UNVERIFIED
	DWORD				gameCreateFlags;				// 0x1CD0: the game session being created
	DWORD				gameCreatePublicSlots;			// 0x1CD4
	DWORD				gameCreatePrivateSlots;			// 0x1CD8
	XOVERLAPPED			taskOverlapped;					// 0x1CDC: the pending XSession task
	DWORD				createFlags;					// 0x1CF8: the session being created
	DWORD				createPublicSlots;				// 0x1CFC
	DWORD				createPrivateSlots;				// 0x1D00
	XOVERLAPPED			createOverlapped;				// 0x1D04
	XSESSION_SEARCHRESULT_HEADER *	searchResults;		// 0x1D20: Live matches found
	byte				unknown1D24[0x1D28 - 0x1D24];	// UNKNOWN
	DWORD				searchResultsSize;				// 0x1D28
	byte				unknown1D2C[0x1D30 - 0x1D2C];	// UNKNOWN
	XUSER_PROPERTY		searchProperties[4];			// 0x1D30: none are used
	XUSER_CONTEXT		searchContexts[4];				// 0x1D90
	DWORD				numSearchContexts;				// 0x1DB0
	XOVERLAPPED			searchOverlapped;				// 0x1DB4
	idListGUI *			resultsGUI;						// 0x1DD0: the menu's list of matches
	byte				unknown1DD4[0x1DD8 - 0x1DD4];	// UNKNOWN
	XSESSION_REGISTRATION_RESULTS *	registration;		// 0x1DD8: arbitration results, cleared by Init
	DWORD				registrationSize;				// 0x1DDC
	WSADATA				wsaData;						// 0x1DE0: from WSAStartup
	HANDLE				notifyListener;					// 0x1F70: XNotifyCreateListener( XNOTIFY_ALL )
	int					task;							// 0x1F74: the XSession task in progress (2 joining). Init clears these two
	int					searchTask;						// 0x1F78: 1, 2 creating a session, 5, 6 searching Live, 7 searching system link, 9 probing
	XNQOS *				qos;							// 0x1F7C: the pending bandwidth probe
	DWORD				nextQosTime;					// 0x1F80: GetTickCount time of the next probe
	int					bandwidthLevel;					// 0x1F84: 2 (under 32 kbit/s) to 8 (112 kbit/s and up). Name UNVERIFIED
	XNQOS *				resultsQos;						// 0x1F88: the pending probe of the matches found
	const XNADDR *		resultAddrs[VX_MAX_RESULTS];	// 0x1F8C
	const XNKID *		resultIDs[VX_MAX_RESULTS];		// 0x1FAC
	const XNKEY *		resultKeys[VX_MAX_RESULTS];		// 0x1FCC
	vxQosData_t			qosData;						// 0x1FEC
	bool				unknown202C;					// 0x202C: UNKNOWN, cleared by Init; a search then asks for Deathmatch
	byte				unknown202D[0x2030 - 0x202D];	// UNKNOWN
	int					quickResult;					// 0x2030: the match picked when unknown202C is set, -1 if none
	bool				teamVoice;						// 0x2034: voice goes only to the team. Name UNVERIFIED
	byte				unknown2035[0x2038 - 0x2035];	// UNKNOWN
	ULONGLONG			hostContentMask;				// 0x2038: the host's content packages, cleared by Init
	int					teamScores[2];					// 0x2040
	bool				unknown2048;					// 0x2048: UNKNOWN, EndSession tells nobody when it is set
};

#endif /* !__VXLIVE_H__ */
