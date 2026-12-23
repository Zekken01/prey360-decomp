#ifndef __VXSAVEGAME_H__
#define __VXSAVEGAME_H__

#include <xonline.h>

/*
===============================================================================

	Venom's saved games and leaderboards. Saves are XContent packages save1 to save8 (save8
	is the autosave) that hold savegame.dat and mapdata.dat; the settings go to the profile's
	title-specific setting 1. The leaderboard screens share the class because both use the
	same overlapped structure and state. One global (xenonSaveGame, 0x836D0258, 0x7CC0 bytes)
	sits after sessLocal. Retail has no names for the class, its methods or its fields; all
	are UNVERIFIED.

===============================================================================
*/

static const int VX_MAX_SAVE_CONTENT	= 36;
static const int VX_MAX_SAVES			= 8;
static const int VX_AUTOSAVE_SLOT		= 7;
static const int VX_SAVE_SIZE			= 0x500000;
static const int VX_LEADERBOARD_ROWS	= 10;

// XENON: leaderboardFlags
static const int VX_LB_VIEW_MASK		= 0x007;		// 1, 2 or 4: the game type
static const int VX_LB_PERIOD_MASK		= 0x018;
static const int VX_LB_UNRANKED			= 0x008;
static const int VX_LB_RANKED			= 0x010;
static const int VX_LB_BOARD_MASK		= 0x060;
static const int VX_LB_BOARD_A			= 0x020;
static const int VX_LB_BOARD_B			= 0x040;
static const int VX_LB_WHO_MASK			= 0x180;
static const int VX_LB_FRIENDS			= 0x100;
static const int VX_LB_ALL_PLAYERS		= 0x080;

struct vxLeaderboardRow_t {					// 0x50 bytes; the columns' meanings are UNKNOWN
	XUID				xuid;					// 0x00
	idStr				name;					// 0x08
	int					rank;					// 0x28
	int					rating;					// 0x2C
	int					column7;				// 0x30
	int					column2;				// 0x34
	int					column4;				// 0x38
	int					column3;				// 0x3C
	int					column1;				// 0x40
	int					column5;				// 0x44
	int					skill;					// 0x48: column 61 of the skill view
	int					column6;				// 0x4C
};

// what the loading screen shows; one is picked by the clock. UNVERIFIED names
struct vxLoadScreen_t {
	idStr				title;									// 0x00: string table names
	idStr				image;									// 0x20
	char				firstMap;								// 0x40: indexes of vxLoadScreens::maps
	char				lastMap;								// 0x41
	char				numTexts;								// 0x42
	idStr				texts[8];								// 0x44
};

class vxLoadScreens {
public:
						vxLoadScreens( void ) { numMaps = 0; numScreens = 0; }

	void				Load( const char *fileName );			// 0x82811E78, in Session.cpp
	const char *		GetMap( int num ) const { return maps[num].c_str(); }
	vxLoadScreen_t *	Find( const char *map, int which );		// 0x82808258: which is -1 for a random one

	int					numMaps;								// 0x000
	int					numScreens;								// 0x004
	idStr				maps[32];								// 0x008: in the order they are played
	vxLoadScreen_t		screens[40];							// 0x408
};

class vxSaveGame {
public:
						vxSaveGame( void );						// 0x8280B540

	int					ToggleFilter( int flags );				// 0x82806F70: returns leaderboardFlags
	int					Begin( int slot, void *buffer, const char *mapName );	// 0x82807050: 1 when done, -1/-2 on failure
	int					DeviceRemoved( void );					// 0x82807288
	int					UseLoadDevice( void ) {					// 0x82807368: false if it was removed
							device = loadDevice;
							return !DeviceRemoved();
						}
	int					UseAutosaveDevice( void ) {				// 0x828073A0
							device = autosaveDevice;
							return !DeviceRemoved();
						}
	void				ScrollRows( int step ) {
							firstRow += step;
							if ( firstRow >= totalRows ) {
								firstRow = totalRows - 1;
							} else if ( firstRow < 0 ) {
								firstRow = 0;
							}
						}
	int					FindAutosave( void );					// 0x828072F0
	int					Poll( void );							// 0x828073E8: nonzero once no write is pending
	int					PollEnumerate( int *count );			// 0x82807438
	int					PollDeviceSelector( void );				// 0x828074E0: 1 when a device was chosen, -1 if not
	int					HasRoom( void );						// 0x82807560
	int					PollCreateAutosave( void );				// 0x828075C8
	int					PollAutosaveDevice( void );				// 0x82807640
	void				ShowGamerCard( int row );					// 0x828083D0: of a leaderboard row. Name UNVERIFIED
	int					ReadLeaderboard( int row, int numRows );	// 0x82808410: row -1 is the local player's
	int					PollLoad( int slot, void *buffer, int *size, BOOL *isCreator );	// 0x82808740
	static void			StartLoad( int slot );					// 0x828089B0
	int					PollReadProfile( void *dest, int size, int *done );	// 0x82808A58
	int					StartReadProfile( void );				// 0x82808B40
	void				Write( void *buffer, int size );		// 0x82808C48: starts writing the buffer to the profile
	int					PollNewest( int unused );				// 0x82808D08: the slot of the newest save, -1 while busy
	void				StartNewest( int unused );				// 0x82808ED8
	void				StartEnumerate( void );					// 0x82808FD0
	void				StartEnumerateDevice( void );			// 0x82809090
	void				SelectDevice( void );					// 0x82809140
	void				SelectAutosaveDevice( int unused );		// 0x828091F0
	int					PollLeaderboard( void );				// 0x8280A0E8: -1 while busy, 0 done, 2 failed
	int					PollSlotNames( void );					// 0x8280B190
	const char *		SkillText( int skill );					// 0x8280C618: the name of a leaderboard skill
	static void			StartSave( int slot, int size, const char *mapName );	// 0x8280C710
	void				GetSlotDate( int slot, WCHAR *text );	// 0x8280C868
	void				CreateAutosave( int size );				// 0x8280C980

	// XENON: callers go through these; a direct member access would keep the compiler from treating `this` as constant
	int					GetState( void ) const { return state; }
	int					GetSlot( void ) const { return slot; }
	void				SetSlot( int newSlot ) { slot = newSlot; }
	XCONTENT_DATA *		GetContent( int num ) { return &content[num]; }
	const char *		GetMapName( int num ) const { return mapNames[num].c_str(); }
	void				ClearLoadDevice( void ) { loadDevice = -1; }
	void				SetUnknown3C11( bool value ) { unknown3C11 = value; }
	void				SetLeaderboardFlags( int flags ) { leaderboardFlags = flags; }
	void				SetLeaderboardView( int view ) { leaderboardFlags = ( leaderboardFlags & ~VX_LB_VIEW_MASK ) | view; }
	int					GetFirstRow( void ) const { return firstRow; }
	void				SetFirstRow( int row ) { firstRow = row; }
	int					GetTotalRows( void ) const { return totalRows; }
	int					GetNumRows( void ) const { return numRows; }
	void				ClearRows( void ) { numRows = 0; }
	vxLeaderboardRow_t *	GetRow( int row ) { return &rows[row]; }
	vxLeaderboardRow_t *	GetLocalRow( void ) { return &rows[VX_LEADERBOARD_ROWS]; }

	XCONTENT_DATA		content[VX_MAX_SAVE_CONTENT];			// 0x0000: what the enumerator found, later by slot
	XCONTENT_DATA		slots[VX_MAX_SAVES + 1];				// 0x2B50: save1 to save8; the last takes anything else
	XUSER_PROFILE_SETTING	autosaveSetting;					// 0x3628: XPROFILE_TITLE_SPECIFIC1
	idStr				mapNames[VX_MAX_SAVES];					// 0x3650
	FILETIME			saveTimes[VX_MAX_SAVES];				// 0x3750: local time
	FILETIME			newestTime;								// 0x3790
	XCONTENTDEVICEID	device;									// 0x3798
	XCONTENTDEVICEID	loadDevice;								// 0x379C
	XCONTENTDEVICEID	autosaveDevice;							// 0x37A0
	XOVERLAPPED			overlapped;								// 0x37A4
	OVERLAPPED			fileOverlapped;							// 0x37C0
	int					slot;									// 0x37D4
	int					state;									// 0x37D8: -1 idle; otherwise the step of whatever runs
	int					newestSlot;								// 0x37DC
	int					currentSlot;							// 0x37E0
	DWORD				numContent;								// 0x37E4
	DWORD				bufferSize;								// 0x37E8
	HANDLE				enumerator;								// 0x37EC
	HANDLE				file;									// 0x37F0
	int					enumerating;							// 0x37F4
	int					autosavePending;						// 0x37F8
	bool				autosaveWriting;						// 0x37FC
	XUSER_STATS_READ_RESULTS *	stats;							// 0x3800
	XUSER_STATS_SPEC	statsSpec;								// 0x3804
	vxLeaderboardRow_t	rows[VX_LEADERBOARD_ROWS + 1];			// 0x3890: the last is the local player's
	int					numRows;								// 0x3C00
	int					leaderboardFlags;						// 0x3C04
	int					firstRow;								// 0x3C08
	int					totalRows;								// 0x3C0C
	bool				readLocalRow;							// 0x3C10
	bool				unknown3C11;							// 0x3C11: cleared by Frame once no write is pending
	DWORD				statsSize;								// 0x3C14
	int					unknown3C18;							// 0x3C18: UNKNOWN
	DWORD				statsTime;								// 0x3C1C
	XUID *				friends;								// 0x3C20: with the local player
	int					numFriends;								// 0x3C24
};

extern vxLoadScreens	xenonLoadScreens;						// 0x836D3E80

extern DWORD			xenonProfileSize;						// 0x829D4DC0
extern XUSER_READ_PROFILE_SETTING_RESULT *	xenonProfileResult;	// 0x829D4D64
extern XOVERLAPPED		xenonProfileOverlapped;					// 0x829D2734
extern byte				xenonProfileData[];						// 0x829D4DC8: the settings in Venom's layout

#endif /* !__VXSAVEGAME_H__ */
