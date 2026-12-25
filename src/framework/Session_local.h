/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company. 

This file is part of the Doom 3 GPL Source Code (?Doom 3 Source Code?).  

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

#ifndef __SESSIONLOCAL_H__
#define __SESSIONLOCAL_H__

#ifdef _XENON
#include "../venom/vxSaveGame.h"
#include "../venom/vxStats.h"
#endif

/*

IsConnectedToServer();
IsGameLoaded();
IsGuiActive();
IsPlayingRenderDemo();

if connected to a server
	if handshaking
	if map loading
	if in game
else if a game loaded
	if in load game menu
	if main menu up
else if playing render demo
else
	if error dialog
	full console

*/

typedef struct {
	usercmd_t	cmd;
	int			consistencyHash;
} logCmd_t;

struct fileTime_t {
	int				index;
	ID_TIME_T			timeStamp;

					operator int() const { return timeStamp; }
};

typedef struct {
	idDict			serverInfo;
	idDict			syncedCVars;
	idDict			userInfo[MAX_ASYNC_CLIENTS];
	idDict			persistentPlayerInfo[MAX_ASYNC_CLIENTS];
	usercmd_t		mapSpawnUsercmd[MAX_ASYNC_CLIENTS];		// needed for tracking delta angles
} mapSpawnData_t;

typedef enum {
	TD_NO,
	TD_YES,
	TD_YES_THEN_QUIT
} timeDemo_t;

const int USERCMD_PER_DEMO_FRAME	= 2;
const int CONNECT_TRANSMIT_TIME		= 1000;
const int MAX_LOGGED_USERCMDS		= 60*60*60;	// one hour of single player, 15 minutes of four player

class idSessionLocal : public idSession {
public:

						idSessionLocal();
	virtual				~idSessionLocal();

	virtual void		Init();

	virtual void		Shutdown();

	virtual void		Stop();

	virtual void		UpdateScreen( bool outOfSequence = true );

	virtual void		PacifierUpdate();
#ifdef _XENON
	void				XenonSpinFrames( void );	// XENON: 0x828095F0, name UNVERIFIED
#endif

	virtual void		Frame();

	virtual bool		IsMultiplayer();

	virtual bool		ProcessEvent( const sysEvent_t *event );

	virtual void		StartMenu( bool playIntro = false );
#ifndef _XENON
	virtual void		EmitClientAuth( void );	// HUMANHEAD: vtable slot 0x88
#endif
	virtual void		ExitMenu();
	virtual void		GuiFrameEvents();
	virtual void		SetGUI( idUserInterface *gui, HandleGuiCommand_t handle );

	virtual const char *MessageBox( msgBoxType_t type, const char *message, const char *title = NULL, bool wait = false, const char *fire_yes = NULL, const char *fire_no = NULL, bool network = false  );
	virtual void		StopBox( void );
	virtual void		DownloadProgressBox( backgroundDownload_t *bgl, const char *title, int progress_start = 0, int progress_end = 100 );
	virtual void		SetPlayingSoundWorld( bool pause );
	virtual const char *GetDeathwalkMapName( void );
	virtual bool		ShouldAppendLevel( void );
	virtual void		SetDeathwalkMapForMap( void );
	virtual void		EnsureDeathwalkMapExists( void );
	virtual void		AddDeathwalkServerInfo( void );

	virtual void		TimeHitch( int msec );

	// HUMANHEAD: written from the Mac binary
	void				StopLoadingMusic( void );
	void				SaveGUI( int time );
	void				LoadGUI( const char *saveKey, const char *keyMaterial, bool keyWide, int time );
	void				PlayLoadingMusic( void );
	void				ClearSaveGui( void );
	void				DrawSaveGUI( void );
	void				SetHelp( bool help );
	void				ToggleHelp( void );
	void				HandleHelpMenuCommands( const char *menuCommand );
	bool				CheckDemoFade( void );
	void				FadeDemoIn( void );
	void				DrawDisclaimer( void );
	void				DrawSubtitles( void );
	idStr				GetCurrentQuickSave( void );
	idStr				GetLastQuickSave( void );
	idStr				GetLastSave( void );
	void				StartPlayingRenderDemoWithSound( idStr demoName );

	virtual void		ReadCDKey( void );
	virtual void		WriteCDKey( void );
	virtual const char *GetCDKey( bool xp );
	virtual bool		CheckKey( const char *key, bool netConnect, bool offline_valid[ 2 ] );
	virtual bool		CDKeysAreValid( bool strict );
	virtual void		ClearCDKey( bool valid[ 2 ] );
	virtual void		SetCDKeyGuiVars( void );
	virtual bool		WaitingForGameAuth( void );
	virtual void		CDKeysAuthReply( bool valid, const char *auth_msg );

	virtual int			GetSaveGameVersion( void );

	virtual const char *GetCurrentMapName();

	//=====================================

	int					GetLocalClientNum();

	void				MoveToNewMap( const char *mapName );
#ifdef _XENON
	const char *		GetMapNameFromFilename( const char *mapName );	// 0x827F4B68
#endif

	// loads a map and starts a new game on it
	void				StartNewGame( const char *mapName, bool devmap = false );
	void				PlayIntroGui();

	void				LoadSession( const char *name );
	void				SaveSession( const char *name );

	// called by Draw when the scene to scene wipe is still running
	void				DrawWipeModel();
	void				StartWipe( const char *materialName, bool hold = false);
	void				CompleteWipe();
	void				ClearWipe();

	void				ShowLoadingGui();

	void				ScrubSaveGameFileName( idStr &saveFileName ) const;
	idStr				GetAutoSaveName( const char *mapName ) const;

	bool				LoadGame(const char *saveName);
#ifdef _XENON	// XENON: only the autosave writes here, the menu saves through vxSaveGame. The form is inferred: retail has no copy
						// of it, MoveToNewMap still builds the unused name, and SaveGame_f stands a pass behind Autosave
	bool				SaveGame(const char *saveName, bool autosave = false) {
							if ( autosave ) {
								Autosave();
							}
							return true;
						}
#else
	bool				SaveGame(const char *saveName, bool autosave = false);
#endif

	const char			*GetAuthMsg( void );

	//=====================================

	static idCVar		com_showAngles;
	static idCVar		com_showTics;
	static idCVar		com_minTics;
	static idCVar		com_fixedTic;
#ifndef _XENON
	static idCVar		com_showDemo;
#endif
	static idCVar		com_skipGameDraw;
#ifndef _XENON
	static idCVar		com_aviDemoWidth;
#endif
#ifndef _XENON
	static idCVar		com_aviDemoHeight;
#endif
#ifndef _XENON
	static idCVar		com_aviDemoSamples;
#endif
#ifndef _XENON
	static idCVar		com_aviDemoTics;
#endif
	static idCVar		com_wipeSeconds;
	static idCVar		com_guid;
	static idCVar		g_subtitles;		// HUMANHEAD
	static idCVar		com_demoPaused;		// HUMANHEAD
	static idCVar		g_levelLoadMusic;	// HUMANHEAD
	static idCVar		g_deathwalk;		// HUMANHEAD

	static idCVar		gui_configServerRate;

	// HUMANHEAD: fields recovered from the Mac binary (offsets 0xc8-0xf7). Names marked
	// UNVERIFIED are guesses; the binary keeps no field names.
#ifdef _XENON
	int					localiseLanguage;		// XENON: 0xBC, compared with the value of the parser's #localise. Name UNVERIFIED
	int					xenonUnknownC0;			// XENON: UNKNOWN
#endif
	bool				deathwalkMapExists;		// UNVERIFIED name; set by EnsureDeathwalkMapExists
	const char *		deathwalkMap;			// UNVERIFIED name; set by SetDeathwalkMapForMap
	bool				loadingMusicPlaying;	// UNVERIFIED name; set by PlayLoadingMusic
	idListGUI *			profileListGUI;			// HUMANHEAD: the main menu's "profileList" of saved binding profiles
	idStr				loadGameName;			// UNVERIFIED name; assigned in LoadGame
	// HUMANHEAD END

	int					timeHitch;

	bool				menuActive;
	idSoundWorld *		menuSoundWorld;			// so the game soundWorld can be muted

	bool				insideExecuteMapChange;	// draw loading screen and update
												// screen on prints
	int					bytesNeededForMapLoad;	// 

	// we don't want to redraw the loading screen for every single
	// console print that happens
	int					lastPacifierTime;

	// this is the information required to be set before ExecuteMapChange() is called,
	// which can be saved off at any time with the following commands so it can all be played back
	mapSpawnData_t		mapSpawnData;
	idStr				currentMapName;			// for checking reload on same level
	bool				mapSpawned;				// cleared on Stop()

	int					numClients;				// from serverInfo

	int					logIndex;
	logCmd_t			loggedUsercmds[MAX_LOGGED_USERCMDS];
	int					statIndex;
	logStats_t			loggedStats[MAX_LOGGED_STATS];
	int					lastSaveIndex;
	// each game tic, numClients usercmds will be added, until full

	bool				insideUpdateScreen;	// true while inside ::UpdateScreen()

	bool				loadingSaveGame;	// currently loading map from a SaveGame
	idFile *			savegameFile;		// this is the savegame file to load from
	int					savegameVersion;

#ifndef _XENON	// XENON: no command demos or AVI capture (retail latchedTicNumber is 0x2C earlier)
	idFile *			cmdDemoFile;		// if non-zero, we are reading commands from a file
#endif
	idUserInterface *	guiHelp;			// HUMANHEAD: UNVERIFIED name; used by SetHelp / ToggleHelp

	int					latchedTicNumber;	// set to com_ticNumber each frame
	int					lastGameTic;		// while latchedTicNumber > lastGameTic, run game frames
	int					lastDemoTic;
	bool				syncNextGameFrame;


#ifndef _XENON	// XENON: no command demos or AVI capture (retail latchedTicNumber is 0x2C earlier)
	bool				aviCaptureMode;		// if true, screenshots will be taken and sound captured
	idStr				aviDemoShortName;	// 
	float				aviDemoFrameCount;
	int					aviTicStart;
#endif

	timeDemo_t			timeDemo;
	int					timeDemoStartTime;
	int					numDemoFrames;		// for timeDemo and demoShot
	int					demoTimeOffset;
	renderView_t		currentDemoRenderView;
	// the next one will be read when 
	// com_frameTime + demoTimeOffset > currentDemoRenderView.

	// TODO: make this private (after sync networking removal and idnet tweaks)
	idUserInterface *	guiActive;
	HandleGuiCommand_t	guiHandle;

	idUserInterface *	guiInGame;
	idUserInterface *	guiMainMenu;
	idListGUI *			guiMainMenu_MapList;		// easy map list handling
#ifdef _XENON	// XENON: Venom's list GUIs, configured in Init on the main menu's lists of these names
	idListGUI *			guiMainMenu_StatsList1a;
	idListGUI *			guiMainMenu_StatsList1b;
	idListGUI *			guiMainMenu_StatsList1c;
	idListGUI *			guiMainMenu_StatsList1d;
	idListGUI *			guiMainMenu_StatsList2a;
	idListGUI *			guiMainMenu_StatsList2b;
	idListGUI *			guiMainMenu_StatsList2c;
	idListGUI *			guiMainMenu_StatsList2d;
	idListGUI *			guiMainMenu_LobbyList;
	idListGUI *			guiMainMenu_ScoreList;
	idListGUI *			guiMainMenu_FeedbackList;
#endif
	idUserInterface *	guiRestartMenu;
	idUserInterface *	guiLoading;
	idUserInterface *	guiIntro;
	// HUMANHEAD: no guiGameOver in Prey
	idUserInterface *	guiTest;
	idUserInterface *	guiTakeNotes;
	
	idUserInterface *	guiMsg;
	idUserInterface *	guiMsgRestore;				// store the calling GUI for restore
	idStr				msgFireBack[ 2 ];
	// HUMANHEAD: order from the Mac binary (msgRetIndex before msgRunning)
	int					msgRetIndex;
	bool				msgRunning;
	bool				msgIgnoreButtons;
	bool				unknownStartMenuFlag;	// HUMANHEAD: UNVERIFIED; set in StartMenu, read in Draw
	idUserInterface *	guiSubtitles;			// HUMANHEAD: guis/subtitles.gui
	idUserInterface *	guiSave;				// HUMANHEAD: guis/save.gui
	int					quickLoadKeyTime;		// HUMANHEAD: name UNVERIFIED; LoadGame_f quick-load confirm window
	// HUMANHEAD END

	bool				waitingOnBind;

	const idMaterial *	whiteMaterial;

	const idMaterial *	wipeMaterial;
	int					wipeStartTic;
	int					wipeStopTic;
	bool				wipeHold;
#ifdef _XENON
	bool				precacheListsLoaded;	// XENON: 0x779A19: set once a map's precache lists were read. Name UNVERIFIED
#endif

#if ID_CONSOLE_LOCK
	int					emptyDrawCount;				// watchdog to force the main menu to restart
#endif

	//=====================================
	void				Clear();

	void				DrawCmdGraph();
	void				Draw();

#ifndef _XENON
	void				WriteCmdDemo( const char *name, bool save = false);
#endif
#ifndef _XENON
	void				StartPlayingCmdDemo( const char *demoName);
#endif
#ifndef _XENON
	void				TimeCmdDemo( const char *demoName);
#endif
#ifndef _XENON
	void				SaveCmdDemoToFile(idFile *file);
#endif
#ifndef _XENON
	void				LoadCmdDemoFromFile(idFile *file);
#endif
	void				StartRecordingRenderDemo( const char *name );
	void				StopRecordingRenderDemo();
	void				StartPlayingRenderDemo( idStr name );
	void				StopPlayingRenderDemo();
	void				CompressDemoFile( const char *scheme, const char *name );
	void				TimeRenderDemo( const char *name, bool twice = false );
#ifndef _XENON
	void				AVIRenderDemo( const char *name );
#endif
#ifndef _XENON
	void				AVICmdDemo( const char *name );
#endif
#ifndef _XENON
	void				AVIGame( const char *name );
#endif
#ifndef _XENON
	void				BeginAVICapture( const char *name );
#endif
#ifndef _XENON
	void				EndAVICapture();
#endif

	void				AdvanceRenderDemo( bool singleFrameOnly );
	void				RunGameTic();
	
	void				FinishCmdLoad();
	void				LoadLoadingGui(const char *mapName);

	void				DemoShot( const char *name );

	void				TestGUI( const char *name );

	int					GetBytesNeededForMapLoad( const char *mapName );
	void				SetBytesNeededForMapLoad( const char *mapName, int bytesNeeded );

	void				ExecuteMapChange( bool noFadeWipe = false );
#ifdef _XENON
	void				LoadMapChange( bool noFadeWipe );
	void				ClearSubtitles( void );
	void				SetClientInfo( void );
	void				SpawnClients( void );
#endif
	void				UnloadMap();
#ifdef _XENON
	void				UseGamePad( void );
	void				UseMenuPad( void );
#endif

	// return true if we actually waiting on an auth reply
	bool				MaybeWaitOnCDKey( void );

	//------------------
	// Session_menu.cpp

	idStrList			loadGameList;
	idStrList			modsList;

	idUserInterface *	GetActiveMenu();

	void				DispatchCommand( idUserInterface *gui, const char *menuCommand, bool doIngame = true );
	void				MenuEvent( const sysEvent_t *event );
	bool				HandleSaveGameMenuCommand( idCmdArgs &args, int &icmd );
	void				HandleInGameCommands( const char *menuCommand );
	void				HandleMainMenuCommands( const char *menuCommand );
	void				HandleChatMenuCommands( const char *menuCommand );
	void				HandleIntroMenuCommands( const char *menuCommand );
	void				HandleRestartMenuCommands( const char *menuCommand );
	void				HandleMsgCommands( const char *menuCommand );
	void				HandleNoteCommands( const char *menuCommand );
	void				GetSaveGameList( idStrList &fileList, idList<fileTime_t> &fileTimes );
	void				TakeNotes( const char * p, bool extended = false );
	void				UpdateMPLevelShot( void );

	void				SetSaveGameGuiVars( void );
	void				SetMainMenuGuiVars( void );
	void				UpdateSoundOptions( void );	// HUMANHEAD
	void				SetModsMenuGuiVars( void );
	void				SetPbMenuGuiVars( void );
	
private:
	bool				BoxDialogSanityCheck( void );
	void				EmitGameAuth( void );
	
	typedef enum {
		CDKEY_UNKNOWN,	// need to perform checks on the key
		CDKEY_INVALID,	// that key is wrong
		CDKEY_OK,		// valid
		CDKEY_CHECKING, // sent a check request ( gameAuth only )
		CDKEY_NA		// does not apply, xp key when xp is not present
	} cdKeyState_t;

	static const int	CDKEY_BUF_LEN = 17;
	static const int	CDKEY_AUTH_TIMEOUT = 5000;

	char				cdkey[ CDKEY_BUF_LEN ];
	cdKeyState_t		cdkey_state;
#ifdef HUMANHEAD_XP	// HUMANHEAD: no expansion key in Prey
	char				xpkey[ CDKEY_BUF_LEN ];
	cdKeyState_t		xpkey_state;
#endif
	int					authEmitTimeout;
	bool				authWaitBox;

	idStr				authMsg;
	int					saveGuiEndTime;		// HUMANHEAD: 0x779a80; set by SaveGUI (name UNVERIFIED)
#ifdef _XENON
public:
	void				ReadProfileSettings( const void *buffer );	// XENON: 0x827F43A0. Names of these six UNVERIFIED
	void				LoadTestGui( int map, int string, int category );	// XENON: 0x82810A60: shows a loading screen in guiTest
	int					Autosave( void );				// XENON: 0x828126D0
	int					UpdateProfile( void );				// XENON: 0x8280D538: one step of loading the signed-in player's settings; true when done
	bool				WriteSaveGame( void *buffer, int *size );	// XENON: 0x82811BE0
	bool				ReadSaveGame( void *buffer, int *size );	// XENON: 0x82815F38
	__forceinline void	ClearStatsLists( void ) {
							guiMainMenu_StatsList1a->Clear();
							guiMainMenu_StatsList1b->Clear();
							guiMainMenu_StatsList1c->Clear();
							guiMainMenu_StatsList1d->Clear();
							guiMainMenu_StatsList2a->Clear();
							guiMainMenu_StatsList2b->Clear();
							guiMainMenu_StatsList2c->Clear();
							guiMainMenu_StatsList2d->Clear();
						}
	int					WriteProfileSettings( void *buffer );	// XENON: 0x827F4718: the options and stats Frame autosaves to the profile; returns the size
#endif
};

/*
===============
idSessionLocal::ClearSubtitles

XENON: inlined. The loop has to come from a function: a loop written in LoadMapChange makes the linker inline the calls
behind it, which retail does not. Name UNVERIFIED
===============
*/
ID_INLINE void idSessionLocal::ClearSubtitles( void ) {
	for ( int i = 0; i < 4; i++ ) {
		subtitles[i].unknown00 = 0;
		subtitles[i].endTime = 0;
		subtitles[i].alpha = 0.0f;
	}
}


extern idSessionLocal	sessLocal;

#ifdef _XENON
// XENON: Venom globals the session and frame code share. Names UNVERIFIED
struct xenonMenuReason_t {
						xenonMenuReason_t( void ) { reason = -1; param = 0; }
						~xenonMenuReason_t( void ) {}	// retail registers an empty one

	int					reason;				// why the start menu was opened: 6 sign-in change, 9 storage, 11 invite, -1 none
	int					param;

	const char *		GetString( void );	// 0x8280C1B0: the message the menu shows for param
};
extern idCVar			g_VenomInputControllerID;	// Common.cpp

// the controller that plays, -1 while none is chosen. UNVERIFIED: vxLive, vxLiveLobby and vxStats stand a pass later in the
// code than the plain read of the variable gives, so they read it through a function of a shared header
ID_INLINE int XenonControllerID( void ) {
	return g_VenomInputControllerID.GetInteger();
}

/*
=================
ACTIVE_CONTROLLER

The controller that plays, 0 while none is chosen. Retail has no function for it: the functions that use it stand a pass too
early for one, and PollReadProfile, which does not need it, stands among them. A macro is a guess that explains both.
=================
*/
#define ACTIVE_CONTROLLER()	int controller = g_VenomInputControllerID.GetInteger();	\
							if ( controller == -1 ) {								\
								controller = 0;										\
							}

extern xenonMenuReason_t	xenonMenuReason;		// 0x829B8EE0
extern vxSaveGame		xenonSaveGame;			// 0x836D0258, right after sessLocal
extern void *			xenonAutosaveBuffer;	// 0x82E81D8C

// XENON: xenonStats, the achievement and multiplayer stats tracker, is in vxStats.h
extern bool				loadingThreadActive;	// 0x82E81DE6: skips the wipe when the sign-in changes
extern char				xenonNoSaving;	// 0x82E81DE7: 1 the player chose to play without saving, 2 that is suspended. UNVERIFIED

#endif

#endif /* !__SESSIONLOCAL_H__ */
