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

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "../game/Game_local.h"	// HUMANHEAD: the Mac binary initialises Game_local.h and Player.h constants here

#include "Session_local.h"
#ifdef _XENON
#include "../venom/vxUserState.h"
#include "../venom/vxPlayerList.h"
#include "../venom/vxStats.h"
#include "../venom/vxLive.h"
#include "../sys/win32/win_local.h"
#include "../venom/vxGamepad.h"
#include "../venom/vxSaveGame.h"
#endif
#include "../renderer/tr_local.h"	// HUMANHEAD: LoadLoadingGui purges the save-game screenshot image
#ifdef _XENON
#include "../venom/vxRenderDevice.h"

idCVar	ven_maxLogicUpdates( "ven_maxLogicUpdates", "0", CVAR_SYSTEM | CVAR_INTEGER, "Maximum number of logic updates" );
#endif
idCVar	idSessionLocal::com_showAngles( "com_showAngles", "0", CVAR_SYSTEM | CVAR_BOOL, "" );
idCVar	idSessionLocal::com_minTics( "com_minTics", "1", CVAR_SYSTEM, "" );
idCVar	idSessionLocal::com_showTics( "com_showTics", "0", CVAR_SYSTEM | CVAR_BOOL, "" );
idCVar	idSessionLocal::com_fixedTic( "com_fixedTic", "0", CVAR_SYSTEM | CVAR_INTEGER, "", 0, 10 );
#ifndef _XENON	// XENON: not in retail
idCVar	idSessionLocal::com_showDemo( "com_showDemo", "0", CVAR_SYSTEM | CVAR_BOOL, "" );
#endif
idCVar	idSessionLocal::com_skipGameDraw( "com_skipGameDraw", "0", CVAR_SYSTEM | CVAR_BOOL, "" );
#ifndef _XENON	// XENON: not in retail
idCVar	idSessionLocal::com_aviDemoSamples( "com_aviDemoSamples", "16", CVAR_SYSTEM, "" );

idCVar	idSessionLocal::com_aviDemoWidth( "com_aviDemoWidth", "256", CVAR_SYSTEM, "" );

idCVar	idSessionLocal::com_aviDemoHeight( "com_aviDemoHeight", "256", CVAR_SYSTEM, "" );

idCVar	idSessionLocal::com_aviDemoTics( "com_aviDemoTics", "2", CVAR_SYSTEM | CVAR_INTEGER, "", 1, 60 );
#endif
idCVar	idSessionLocal::com_wipeSeconds( "com_wipeSeconds", "1", CVAR_SYSTEM, "" );
idCVar	idSessionLocal::com_guid( "com_guid", "", CVAR_SYSTEM | CVAR_ARCHIVE | CVAR_ROM, "" );
// HUMANHEAD: from the Mac binary's static initialiser
idCVar	idSessionLocal::g_subtitles( "g_subtitles", "0", CVAR_GAME | CVAR_ARCHIVE | CVAR_BOOL, "Display subtitles" );
idCVar	idSessionLocal::com_demoPaused( "com_demoPaused", "0", CVAR_SYSTEM | CVAR_BOOL, "" );
idCVar	idSessionLocal::g_levelLoadMusic( "g_levelLoadMusic", "1", CVAR_GAME | CVAR_ARCHIVE, "play music during level loads" );
idCVar	idSessionLocal::g_deathwalk( "g_deathwalk", "1", CVAR_SYSTEM | CVAR_BOOL, "Allow deathwalk map appending" );
idCVar	e3_demoIndex( "e3_demoIndex", "0", CVAR_INTEGER, "" );
// HUMANHEAD END

idSessionLocal		sessLocal;
#ifdef _XENON
static idStr		mapCmdPreviousArg;	// 0x829B8EC0. HUMANHEAD: last map given to map/devmap

xenonMenuReason_t	xenonMenuReason;	// 0x829B8EE0: see Session_local.h

extern idCVar		g_VenomInputControllerID;

// XENON: the order is retail's; it sets the addresses, which the menu code shares base registers by
vxSaveGame			xenonSaveGame;		// 0x836D0258

vxLoadScreens		xenonLoadScreens;	// 0x836D3E80

vxPlayerList		xenonPlayerList;	// 0x836D7528: see vxPlayerList.h

vxSearchHosts_t		xenonSearchHosts;	// 0x836D7E20: see vxLive.h

vxUserState			xenonUserState;		// 0x836D7F18: see vxUserState.h
#endif

#ifndef _XENON	// XENON: no render demos
int					g_rdRenderCrop[3];	// HUMANHEAD: crop width, height, power of two
static float		e3_rdFadeScreen;			// HUMANHEAD: E3 render-demo fade (Mac binary)
static float		e3_rdFadeSoundLast = -999.0f;	// HUMANHEAD (defined in the binary's data order)
idSession			*session = &sessLocal;
#endif
// HUMANHEAD: render demo capture to image (nothing in the shipped game sets these)
const char			*g_rdRenderScratch = NULL;
bool				g_rdRenderUncrop = false;
// HUMANHEAD END
#ifdef _XENON
float				e3_rdFadeSoundLast = -999.0f;	// HUMANHEAD
idSession			*session = &sessLocal;
idDemoFile *		idSession::readDemo;	// XENON: TODO, see Session.h
float				e3_rdFadeScreen = 0.0f;		// HUMANHEAD: E3 render-demo fade (Mac binary)
extern void *			xenonAutosaveBuffer;
extern idCVar			ven_UseBinPaks;
extern idCVar			ven_CreateBinPaks;
extern void			Cmd_God_f( const idCmdArgs &args );

#endif

// these must be kept up to date with window Levelshot in guis/mainmenu.gui
const int PREVIEW_X = 211;
const int PREVIEW_Y = 31;
const int PREVIEW_WIDTH = 398;
const int PREVIEW_HEIGHT = 298;

void RandomizeStack( void ) {
	// attempt to force uninitialized stack memory bugs
	int		bytes = 4000000;
	byte	*buf = (byte *)_alloca( bytes );

	int	fill = rand()&255;
	for ( int i = 0 ; i < bytes ; i++ ) {
		buf[i] = fill;
	}
}

/*
================
ToggleHelp_f
HUMANHEAD: written from the Mac binary
================
*/
void ToggleHelp_f( const idCmdArgs &args ) {
	sessLocal.ToggleHelp();
}

/*
===============
idSessionLocal::SetDeathwalkMapForMap

HUMANHEAD: reads the deathwalk map name from the map's mapDef
===============
*/
void idSessionLocal::SetDeathwalkMapForMap( void ) {
	const char *mapName = mapSpawnData.serverInfo.GetString( "si_map" );
	const idDeclEntityDef *mapDef = static_cast<const idDeclEntityDef *>( declManager->FindType( DECL_MAPDEF, mapName, false ) );
	if ( !mapDef ) {
		mapDef = static_cast<const idDeclEntityDef *>( declManager->FindType( DECL_MAPDEF, "defaultMap", false ) );
	}
	if ( mapDef ) {
		deathwalkMap = mapDef->dict.GetString( "deathwalkmap" );
	}
	common->Printf( "Map: %s uses deathwalk map: %s\n", mapName, deathwalkMap );
	if ( !idStr::Icmp( deathwalkMap, "none" ) ) {
		deathwalkMap = NULL;
	}
	deathwalkMapExists = ( deathwalkMap != NULL );
}


/*
===============
idSessionLocal::EnsureDeathwalkMapExists

HUMANHEAD: the deathwalk map is appended only if its .map and .proc exist
===============
*/
void idSessionLocal::EnsureDeathwalkMapExists( void ) {
	if ( !ShouldAppendLevel() ) {
		return;
	}
	idStr fileName = GetDeathwalkMapName();
	fileName.SetFileExtension( "map" );
	idFile *file = fileSystem->OpenFileRead( fileName );
	deathwalkMapExists = ( file != NULL );
	fileSystem->CloseFile( file );
	if ( !deathwalkMapExists ) {
		common->Warning( "Not appending deathwalk map.  %s does not exist", fileName.c_str() );
	}
	if ( deathwalkMapExists ) {
		fileName.SetFileExtension( "proc" );
		file = fileSystem->OpenFileRead( fileName );
		deathwalkMapExists = ( file != NULL );
		fileSystem->CloseFile( file );
		if ( !deathwalkMapExists ) {
			common->Warning( "Not appending deathwalk map.  %s does not exist", fileName.c_str() );
		}
	}
}


/*
===============
idSessionLocal::AddDeathwalkServerInfo

HUMANHEAD
===============
*/
void idSessionLocal::AddDeathwalkServerInfo( void ) {
	sessLocal.mapSpawnData.serverInfo.Set( "deathwalkmap", deathwalkMap ? deathwalkMap : "" );
	sessLocal.mapSpawnData.serverInfo.SetBool( "shouldappendlevel", deathwalkMapExists );
}


/*
===============
idSessionLocal::GetDeathwalkMapName

HUMANHEAD
===============
*/
const char *idSessionLocal::GetDeathwalkMapName( void ) {
	return deathwalkMap;
}


/*
===============
idSessionLocal::StopLoadingMusic
HUMANHEAD: written from the Mac binary
===============
*/
void idSessionLocal::StopLoadingMusic( void ) {
	loadingMusicPlaying = false;
	if ( soundSystem && menuSoundWorld ) {
		menuSoundWorld->StopShaderDirectly();
	}
}

/*
===============
idSessionLocal::PlayLoadingMusic
HUMANHEAD: written from the Mac binary
===============
*/
void idSessionLocal::PlayLoadingMusic( void ) {
	if ( !g_levelLoadMusic.GetBool() ) {
		return;
	}
	const char *mapName = mapSpawnData.serverInfo.GetString( "si_map" );
	const idDeclEntityDef *mapDef = static_cast<const idDeclEntityDef *>( declManager->FindType( DECL_MAPDEF, mapName, false ) );
	if ( !mapDef ) {
		mapDef = static_cast<const idDeclEntityDef *>( declManager->FindType( DECL_MAPDEF, "defaultMap", false ) );
	}
	idStr music = mapDef->dict.GetString( "snd_loadmusic" );
#ifdef _XENON
	music = "Venom_LoadLoop";	// XENON: one loading loop for every map
#endif
	if ( soundSystem && music.Length() ) {
		loadingMusicPlaying = true;
		SetPlayingSoundWorld( false );
		soundSystem->SetMute( false );
		if ( menuSoundWorld ) {
			if ( menuSoundWorld->IsPaused() ) {
				menuSoundWorld->UnPause();
			}
			int readCount = fileSystem->GetReadCount();
			menuSoundWorld->PlayShaderDirectly( music, -1 );
			fileSystem->SetReadCount( readCount );
		}
	}
	common->Printf( "Map: %s plays music: %s\n", mapName, music.c_str() );
}

/*
=================
Session_RescanSI_f
=================
*/
void Session_RescanSI_f( const idCmdArgs &args ) {
	sessLocal.mapSpawnData.serverInfo = *cvarSystem->MoveCVarsToDict( CVAR_SERVERINFO );
	if ( game && idAsyncNetwork::server.IsActive() ) {
		game->SetServerInfo( sessLocal.mapSpawnData.serverInfo );
	}
}

#ifndef _XENON
static idStr mapCmdPreviousArg;	// HUMANHEAD: last map given to map/devmap
#endif

/*
==================
Session_Map_f

Restart the server on a different map
==================
*/
static void Session_Map_f( const idCmdArgs &args ) {
	idStr		map, string;
	findFile_t	ff;
	idCmdArgs	rl_args;

	map = args.Argv(1);
	if ( !map.Length() ) {
		return;
	}
	map.StripFileExtension();

	// HUMANHEAD: "!" repeats the last map
	if ( !idStr::Cmp( map, "!" ) ) {
		map = mapCmdPreviousArg;
		if ( !map.Length() ) {
			return;
		}
	} else {
		mapCmdPreviousArg = map;
	}
	// HUMANHEAD END

	// make sure the level exists before trying to change, so that
	// a typo at the server console won't end the game
	// handle addon packs through reloadEngine
	sprintf( string, "maps/%s.map", map.c_str() );
	ff = fileSystem->FindFile( string, true );
	switch ( ff ) {
	case FIND_NO:
		if ( !( ven_UseBinPaks.GetBool() && fileSystem->VenomFileSystem24( map ) ) ) {
			common->Printf( "Can't find map %s\n", string.c_str() );
			mapCmdPreviousArg.Clear();	// HUMANHEAD
			return;
		}
		break;
	case FIND_ADDON:
		common->Printf( "map %s is in an addon pak - reloading\n", string.c_str() );
		rl_args.AppendArg( "map" );
		rl_args.AppendArg( map );
		cmdSystem->SetupReloadEngine( rl_args );
		return;
	default:
		break;
	}
	cvarSystem->SetCVarBool( "developer", false );
	sessLocal.StartNewGame( map, false );

	// HUMANHEAD: particles are reloaded when not precaching
	if ( !com_precache.GetBool() ) {
		declManager->ReloadType( DECL_PARTICLE );
	}
	// HUMANHEAD END
}

/*
==================
Session_DevMap_f

Restart the server on a different map in developer mode
==================
*/
static void Session_DevMap_f( const idCmdArgs &args ) {
	idStr map, string;
	findFile_t	ff;
	idCmdArgs	rl_args;	

	map = args.Argv(1);
	if ( !map.Length() ) {
		return;
	}
	map.StripFileExtension();

	// HUMANHEAD: "!" repeats the last map
	if ( !idStr::Cmp( map, "!" ) ) {
		map = mapCmdPreviousArg;
		if ( !map.Length() ) {
			return;
		}
	} else {
		mapCmdPreviousArg = map;
	}
	// HUMANHEAD END

	// make sure the level exists before trying to change, so that
	// a typo at the server console won't end the game
	// handle addon packs through reloadEngine
	sprintf( string, "maps/%s.map", map.c_str() );
	ff = fileSystem->FindFile( string, true );
	switch ( ff ) {
	case FIND_NO:
		if ( !( ven_UseBinPaks.GetBool() && fileSystem->VenomFileSystem24( map ) ) ) {
			common->Printf( "Can't find map %s\n", string.c_str() );
			mapCmdPreviousArg.Clear();	// HUMANHEAD
			return;
		}
		break;
	case FIND_ADDON:
		common->Printf( "map %s is in an addon pak - reloading\n", string.c_str() );
		rl_args.AppendArg( "devmap" );
		rl_args.AppendArg( map );
		cmdSystem->SetupReloadEngine( rl_args );
		return;
	default:
		break;
	}
	cvarSystem->SetCVarFloat( "timescale", 1.0f );	// HUMANHEAD
	cvarSystem->SetCVarBool( "developer", true );
#ifdef _XENON
	// XENON: developer is switched straight back off, and devmap always starts single player
	cvarSystem->SetCVarBool( "developer", false );
	cvarSystem->SetCVarString( "si_gameType", "singleplayer" );
#endif
	sessLocal.StartNewGame( map, true );

	// HUMANHEAD: particles are reloaded when not precaching
	if ( !com_precache.GetBool() ) {
		declManager->ReloadType( DECL_PARTICLE );
	}
	// HUMANHEAD END
}

/*
==================
Session_TestMap_f
==================
*/
static void Session_TestMap_f( const idCmdArgs &args ) {
	idStr map, string;

	map = args.Argv(1);
	if ( !map.Length() ) {
		return;
	}
	map.StripFileExtension();

	cmdSystem->BufferCommandText( CMD_EXEC_NOW, "disconnect" );

	sprintf( string, "dmap maps/%s.map", map.c_str() );
	cmdSystem->BufferCommandText( CMD_EXEC_NOW, string );

	sprintf( string, "devmap %s", map.c_str() );
	cmdSystem->BufferCommandText( CMD_EXEC_NOW, string );
}

/*
==================
Sess_WritePrecache_f
==================
*/
static void Sess_WritePrecache_f( const idCmdArgs &args ) {
	if ( args.Argc() != 2 ) {
		common->Printf( "USAGE: writePrecache <execFile>\n" );
		return;
	}
	idStr	str = args.Argv(1);
	str.DefaultFileExtension( ".cfg" );
	idFile *f = fileSystem->OpenFileWrite( str );
	declManager->WritePrecacheCommands( f );
	renderModelManager->WritePrecacheCommands( f );
	uiManager->WritePrecacheCommands( f );

	fileSystem->CloseFile( f );
}

/*
===============
idSessionLocal::MaybeWaitOnCDKey
===============
*/
bool idSessionLocal::MaybeWaitOnCDKey( void ) {
	if ( authEmitTimeout > 0 ) {
		authWaitBox = true;
		sessLocal.MessageBox( MSG_WAIT, common->GetLanguageDict()->GetString( "#str_07191" ), NULL, true, NULL, NULL, true );
		return true;
	}
	return false;
}


/*
===================
Session_PromptKey_f
===================
*/
static void Session_PromptKey_f( const idCmdArgs &args ) {
	const char	*retkey;
	bool		valid[ 2 ];
	static bool recursed = false;

	if ( recursed ) {
		common->Warning( "promptKey recursed - aborted" );
		return;
	}
	recursed = true;

	do {
		// in case we're already waiting for an auth to come back to us ( may happen exceptionally )
		if ( sessLocal.MaybeWaitOnCDKey() ) {
			if ( sessLocal.CDKeysAreValid( true ) ) {
				recursed = false;
				return;
			}
		}
		// the auth server may have replied and set an error message, otherwise use a default
		const char *prompt_msg = sessLocal.GetAuthMsg();
		if ( prompt_msg[ 0 ] == '\0' ) {
			prompt_msg = common->GetLanguageDict()->GetString( "#str_04308" );
		}
		retkey = sessLocal.MessageBox( MSG_CDKEY, prompt_msg, common->GetLanguageDict()->GetString( "#str_04305" ), true, NULL, NULL, true );
		if ( retkey ) {
			if ( sessLocal.CheckKey( retkey, false, valid ) ) {
				// if all went right, then we may have sent an auth request to the master ( unless the prompt is used during a net connect )
				bool canExit = true;
				if ( sessLocal.MaybeWaitOnCDKey() ) {
					// wait on auth reply, and got denied, prompt again
					if ( !sessLocal.CDKeysAreValid( true ) ) {
						// server says key is invalid - MaybeWaitOnCDKey was interrupted by a CDKeysAuthReply call, which has set the right error message
						// the invalid keys have also been cleared in the process
						sessLocal.MessageBox( MSG_OK, sessLocal.GetAuthMsg(), common->GetLanguageDict()->GetString( "#str_04310" ), true, NULL, NULL, true );
						canExit = false;
					}
				}
				if ( canExit ) {
#ifndef _XENON
					// make sure that's saved on file
					sessLocal.WriteCDKey();
#endif
					sessLocal.MessageBox( MSG_OK, common->GetLanguageDict()->GetString( "#str_04307" ), common->GetLanguageDict()->GetString( "#str_04305" ), true, NULL, NULL, true );
					break;
				}
			} else {
				// offline check sees key invalid
				// build a message about keys being wrong. do not attempt to change the current key state though
				// ( the keys may be valid, but user would have clicked on the dialog anyway, that kind of thing )
				idStr msg;
				idAsyncNetwork::BuildInvalidKeyMsg( msg, valid );
				sessLocal.MessageBox( MSG_OK, msg, common->GetLanguageDict()->GetString( "#str_04310" ), true, NULL, NULL, true );
			}
		} else if ( args.Argc() == 2 && idStr::Icmp( args.Argv(1), "force" ) == 0 ) {
			// cancelled in force mode
			cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "quit\n" );
			cmdSystem->ExecuteCommandBuffer();
		}
	} while ( retkey );
	recursed = false;
}


/*
================
idSessionLocal::CompleteWipe
================
*/
void idSessionLocal::CompleteWipe() {
	if ( com_ticNumber == 0 ) {
		// if the async thread hasn't started, we would hang here
		wipeStopTic = 0;
		UpdateScreen( true );
		return;
	}
	while ( com_ticNumber < wipeStopTic ) {
#if ID_CONSOLE_LOCK
		emptyDrawCount = 0;
#endif
		UpdateScreen( true );
	}
}


/*
================
idSessionLocal::ClearWipe
================
*/
void idSessionLocal::ClearWipe( void ) {
	wipeHold = false;
	wipeStopTic = 0;
	wipeStartTic = wipeStopTic + 1;
}


/*
================
idSessionLocal::TestGUI
================
*/
void idSessionLocal::TestGUI( const char *guiName ) {
	if ( guiName && *guiName ) {
		guiTest = uiManager->FindGui( guiName, true, false, true );
	} else {
		guiTest = NULL;
	}
}
static void Session_PromptKey_f( const idCmdArgs &args );

/*
===============================================================================

SESSION LOCAL
  
===============================================================================
*/

/*
===============
idSessionLocal::Clear
===============
*/
void idSessionLocal::Clear() {
	
	insideUpdateScreen = false;
	insideExecuteMapChange = false;

	loadingSaveGame = false;
	savegameFile = NULL;
	savegameVersion = 0;

	currentMapName.Clear();
#ifndef _XENON	// XENON: no command demos or AVI capture
	aviDemoShortName.Clear();
#endif
	msgFireBack[ 0 ].Clear();
	msgFireBack[ 1 ].Clear();

	timeHitch = 0;

	rw = NULL;
	sw = NULL;
	menuSoundWorld = NULL;
#ifndef _XENON
	readDemo = NULL;
	writeDemo = NULL;
#endif
#ifndef _XENON
	renderdemoVersion = 0;
#endif
#ifndef _XENON	// XENON: no command demos or AVI capture
	cmdDemoFile = NULL;
#endif
	loadingMusicPlaying = false;	// HUMANHEAD

	syncNextGameFrame = false;
	mapSpawned = false;
	guiActive = NULL;
#ifndef _XENON	// XENON: no command demos or AVI capture
	aviCaptureMode = false;
#endif
	timeDemo = TD_NO;
	waitingOnBind = false;
	lastPacifierTime = 0;
	
	msgRunning = false;
	guiMsgRestore = NULL;
	msgIgnoreButtons = false;

	bytesNeededForMapLoad = 0;

#if ID_CONSOLE_LOCK
	emptyDrawCount = 0;
#endif
	ClearWipe();

	loadGameList.Clear();
	modsList.Clear();

	authEmitTimeout = 0;
	authWaitBox = false;

	authMsg.Clear();
}

/*
===============
idSessionLocal::idSessionLocal
===============
*/
idSessionLocal::idSessionLocal() {
	guiInGame = guiMainMenu = guiIntro \
		= guiRestartMenu = guiLoading = guiActive \
		= guiTest = guiMsg = guiMsgRestore = guiTakeNotes = guiHelp = NULL;	
	
	menuSoundWorld = NULL;

	// HUMANHEAD: written from the Mac binary
	for ( int i = 0; i < 4; i++ ) {
		subtitles[i].unknown00 = 0;
		subtitles[i].endTime = 0;
		subtitles[i].alpha = 0.0f;
	}
	guiSubtitles = NULL;
	guiSave = NULL;
	saveGuiEndTime = 0;
	quickLoadKeyTime = 0;
	unknownStartMenuFlag = false;
	// HUMANHEAD END
	
	Clear();

#ifdef _XENON	// XENON: the console's language
	switch ( XGetLanguage() ) {
		case XC_LANGUAGE_ENGLISH:
			localiseLanguage = 0;
			break;
		case XC_LANGUAGE_FRENCH:
			localiseLanguage = 1;
			break;
		case XC_LANGUAGE_GERMAN:
			localiseLanguage = 2;
			break;
		case XC_LANGUAGE_ITALIAN:
			localiseLanguage = 3;
			break;
		case XC_LANGUAGE_SPANISH:
			localiseLanguage = 4;
			break;
		default:
			localiseLanguage = 0;
			break;
	}
	g_subtitles.SetBool( localiseLanguage != 0 );
	const char *languages[] = { "english", "french", "german", "italian", "spanish", NULL };
	cvarSystem->SetCVarString( "sys_lang", languages[localiseLanguage] );
	xenonMenuReason.reason = -1;
	xenonMenuReason.param = 0;
	xenonUnknownC0 = -1;
	precacheListsLoaded = false;
#endif
}

/*
===============
idSessionLocal::~idSessionLocal
===============
*/
idSessionLocal::~idSessionLocal() {
}

/*
===============
idSessionLocal::Stop

called on errors and game exits
===============
*/
void idSessionLocal::Stop() {
	ClearWipe();

	// clear mapSpawned and demo playing flags
	UnloadMap();

	// HUMANHEAD
	if ( game ) {
		game->ClearTimePlayed();
	}
	// HUMANHEAD END

	// disconnect async client
	idAsyncNetwork::client.DisconnectFromServer();

	// kill async server
	idAsyncNetwork::server.Kill();

	if ( sw ) {
		sw->StopAllSounds();
	}

	insideUpdateScreen = false;
	insideExecuteMapChange = false;

	// drop all guis
	SetGUI( NULL, NULL );
}

/*
===============
idSessionLocal::Shutdown
===============
*/
void idSessionLocal::Shutdown() {
	int i;

#ifndef _XENON	// XENON: no command demos or AVI capture
	if ( aviCaptureMode ) {
		EndAVICapture();
	}
#else
	renderDevice.ClearPrecacheLists( renderSettings.mapName );
	win32.gamepad->SetRumble( 0, 99999 );
#endif

	Stop();

	if ( rw ) {
		delete rw;
		rw = NULL;
	}

	if ( sw ) {
		delete sw;
		sw = NULL;
	}

	if ( menuSoundWorld ) {
		delete menuSoundWorld;
		menuSoundWorld = NULL;
	}
		
	mapSpawnData.serverInfo.Clear();
	mapSpawnData.syncedCVars.Clear();
	for ( i = 0; i < MAX_ASYNC_CLIENTS; i++ ) {
		mapSpawnData.userInfo[i].Clear();
		mapSpawnData.persistentPlayerInfo[i].Clear();
	}

	if ( guiMainMenu_MapList != NULL ) {
		guiMainMenu_MapList->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_MapList );
		guiMainMenu_MapList = NULL;
	}
#ifdef _XENON	// XENON: Venom's lists
	if ( guiMainMenu_StatsList1a != NULL ) {
		guiMainMenu_StatsList1a->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_StatsList1a );
		guiMainMenu_StatsList1a = NULL;
	}
	if ( guiMainMenu_StatsList1b != NULL ) {
		guiMainMenu_StatsList1b->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_StatsList1b );
		guiMainMenu_StatsList1b = NULL;
	}
	if ( guiMainMenu_StatsList1c != NULL ) {
		guiMainMenu_StatsList1c->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_StatsList1c );
		guiMainMenu_StatsList1c = NULL;
	}
	if ( guiMainMenu_StatsList1d != NULL ) {
		guiMainMenu_StatsList1d->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_StatsList1d );
		guiMainMenu_StatsList1d = NULL;
	}
	if ( guiMainMenu_StatsList2a != NULL ) {
		guiMainMenu_StatsList2a->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_StatsList2a );
		guiMainMenu_StatsList2a = NULL;
	}
	if ( guiMainMenu_StatsList2b != NULL ) {
		guiMainMenu_StatsList2b->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_StatsList2b );
		guiMainMenu_StatsList2b = NULL;
	}
	if ( guiMainMenu_StatsList2c != NULL ) {
		guiMainMenu_StatsList2c->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_StatsList2c );
		guiMainMenu_StatsList2c = NULL;
	}
	if ( guiMainMenu_StatsList2d != NULL ) {
		guiMainMenu_StatsList2d->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_StatsList2d );
		guiMainMenu_StatsList2d = NULL;
	}
	if ( guiMainMenu_LobbyList != NULL ) {
		guiMainMenu_LobbyList->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_LobbyList );
		guiMainMenu_LobbyList = NULL;
	}
	if ( guiMainMenu_ScoreList != NULL ) {
		guiMainMenu_ScoreList->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_ScoreList );
		guiMainMenu_ScoreList = NULL;
	}
	if ( guiMainMenu_FeedbackList != NULL ) {
		guiMainMenu_FeedbackList->Shutdown();
		uiManager->FreeListGUI( guiMainMenu_FeedbackList );
		guiMainMenu_FeedbackList = NULL;
	}
#endif

	// HUMANHEAD
	if ( profileListGUI != NULL ) {
		profileListGUI->Shutdown();
		uiManager->FreeListGUI( profileListGUI );
		profileListGUI = NULL;
	}
	// HUMANHEAD END

	Clear();
}


/*
===============
idSessionLocal::ShouldAppendLevel

HUMANHEAD
===============
*/
bool idSessionLocal::ShouldAppendLevel( void ) {
	if ( !g_deathwalk.GetInteger() ) {
		return false;
	}
	if ( !deathwalkMap ) {
		return false;
	}
	return deathwalkMapExists;
}

/*
===============
idSessionLocal::IsMultiplayer
===============
*/
bool	idSessionLocal::IsMultiplayer() {
	return idAsyncNetwork::IsActive();
}

/*
================
idSessionLocal::StartWipe

Draws and captures the current state, then starts a wipe with that image
================
*/
void idSessionLocal::StartWipe( const char *_wipeMaterial, bool hold ) {
	console->Close();

	// render the current screen into a texture for the wipe model
	renderSystem->CropRenderSize( 640, 480, true );

	Draw();

	renderSystem->CaptureRenderToImage( "_scratch");
	renderSystem->UnCrop();

	wipeMaterial = declManager->FindMaterial( _wipeMaterial, false );

	wipeStartTic = com_ticNumber;
	// HUMANHEAD: a zero wipe time still gets a short wipe
	wipeStopTic = wipeStartTic + 1000.0f / USERCMD_MSEC * ( com_wipeSeconds.GetFloat() == 0.0f ? 0.1f : com_wipeSeconds.GetFloat() );
#ifdef _XENON
	wipeStopTic++;
#endif
	// HUMANHEAD END
	wipeHold = hold;
}


/*
================
idSessionLocal::ShowLoadingGui
================
*/
void idSessionLocal::ShowLoadingGui() {
	if ( com_ticNumber == 0 ) {
		return;
	}
	console->Close();

	guiLoading->SetStateFloat( "map_loading", 0.0f );	// HUMANHEAD

	// introduced in D3XP code. don't think it actually fixes anything, but doesn't hurt either
#if 1
	// Try and prevent the while loop from being skipped over (long hitch on the main thread?)
	int stop = Sys_Milliseconds() + 1000;
	int force = 10;
	while ( Sys_Milliseconds() < stop || force-- > 0 ) {
		com_frameTime = com_ticNumber * USERCMD_MSEC;
		session->Frame();
		session->UpdateScreen( false );
	}
#else
	int stop = com_ticNumber + 1000.0f / USERCMD_MSEC * 1.0f;
	while ( com_ticNumber < stop ) {
		com_frameTime = com_ticNumber * USERCMD_MSEC;
		session->Frame();
		session->UpdateScreen( false );
	}
#endif
}

/*
================
Session_TestGUI_f
================
*/
static void Session_TestGUI_f( const idCmdArgs &args ) {
	sessLocal.TestGUI( args.Argv(1) );
}


#ifndef _XENON	// XENON: no demo commands
/*
================
Session_ExitCmdDemo_f
================
*/
static void Session_ExitCmdDemo_f( const idCmdArgs &args ) {
	if ( !sessLocal.cmdDemoFile ) {
		common->Printf( "not reading from a cmdDemo\n" );
		return;
	}
	fileSystem->CloseFile( sessLocal.cmdDemoFile );
	common->Printf( "Command demo exited at logIndex %i\n", sessLocal.logIndex );
	sessLocal.cmdDemoFile = NULL;
}
#endif


/*
================
idSessionLocal::StopRecordingRenderDemo
================
*/
void idSessionLocal::StopRecordingRenderDemo() {
#ifndef _XENON	// XENON: no render demos
	if ( !writeDemo ) {
		common->Printf( "idSessionLocal::StopRecordingRenderDemo: not recording\n" );
		return;
	}
#ifndef _XENON	// XENON: no render or sound demos (retail has none of the session demo strings)
	sw->StopWritingDemo();
	rw->StopWritingDemo();
#endif

	common->Printf( "stopped recording %s.\n", writeDemo->GetName() );
	writeDemo->Close();	// HUMANHEAD: after the print
	delete writeDemo;
	writeDemo = NULL;
#endif
}


/*
==============
SaveCmdDemoFromFile
==============
*/
#ifndef _XENON	// XENON: no command demos or AVI capture
void idSessionLocal::SaveCmdDemoToFile( idFile *file ) {

	mapSpawnData.serverInfo.WriteToFileHandle( file );

	for ( int i = 0 ; i < MAX_ASYNC_CLIENTS ; i++ ) {
		mapSpawnData.userInfo[i].WriteToFileHandle( file );
		mapSpawnData.persistentPlayerInfo[i].WriteToFileHandle( file );
	}

	file->Write( &mapSpawnData.mapSpawnUsercmd, sizeof( mapSpawnData.mapSpawnUsercmd ) );

	if ( numClients < 1 ) {
		numClients = 1;
	}
	file->Write( loggedUsercmds, numClients * logIndex * sizeof( loggedUsercmds[0] ) );
}
#endif


#ifndef _XENON	// XENON: no command demos or AVI capture
/*
==============
idSessionLocal::LoadCmdDemoFromFile
==============
*/
void idSessionLocal::LoadCmdDemoFromFile( idFile *file ) {

	mapSpawnData.serverInfo.ReadFromFileHandle( file );

	for ( int i = 0 ; i < MAX_ASYNC_CLIENTS ; i++ ) {
		mapSpawnData.userInfo[i].ReadFromFileHandle( file );
		mapSpawnData.persistentPlayerInfo[i].ReadFromFileHandle( file );
	}
	file->Read( &mapSpawnData.mapSpawnUsercmd, sizeof( mapSpawnData.mapSpawnUsercmd ) );
}
#endif


/*
===============
idSessionLocal::FinishCmdLoad
===============
*/
void idSessionLocal::FinishCmdLoad() {
}

/*
================
FindUnusedFileName
================
*/
static idStr FindUnusedFileName( const char *format ) {
	int i;
	char	filename[1024];

	for ( i = 0 ; i < 999 ; i++ ) {
		sprintf( filename, format, i );
		int len = fileSystem->ReadFile( filename, NULL, NULL );
		if ( len <= 0 ) {
			return filename;	// file doesn't exist
		}
	}

	return filename;
}

#ifndef _XENON	// XENON: no demo commands
/*
================
Session_DemoShot_f
================
*/
static void Session_DemoShot_f( const idCmdArgs &args ) {
	if ( args.Argc() != 2 ) {
		idStr filename = FindUnusedFileName( "demos/shot%03i.demo" );
		sessLocal.DemoShot( filename );
	} else {
		sessLocal.DemoShot( va( "demos/shot_%s.demo", args.Argv(1) ) );
	}
}

/*
================
Session_RecordDemo_f
================
*/
static void Session_RecordDemo_f( const idCmdArgs &args ) {
	if ( args.Argc() != 2 ) {
		idStr filename = FindUnusedFileName( "demos/demo%03i.demo" );
		sessLocal.StartRecordingRenderDemo( filename );
	} else {
		sessLocal.StartRecordingRenderDemo( va( "demos/%s.demo", args.Argv(1) ) );
	}
}

/*
================
Session_CompressDemo_f
================
*/
static void Session_CompressDemo_f( const idCmdArgs &args ) {
	if ( args.Argc() == 2 ) {
		sessLocal.CompressDemoFile( "2", args.Argv(1) );
	} else if ( args.Argc() == 3 ) {
		sessLocal.CompressDemoFile( args.Argv(2), args.Argv(1) );
	} else {
		common->Printf("use: CompressDemo <file> [scheme]\nscheme is the same as com_compressDemo, defaults to 2" );
	}
}

/*
================
Session_StopRecordingDemo_f
================
*/
static void Session_StopRecordingDemo_f( const idCmdArgs &args ) {
	sessLocal.StopRecordingRenderDemo();
}

/*
================
Session_PlayDemo_f
================
*/
static void Session_PlayDemo_f( const idCmdArgs &args ) {
	if ( args.Argc() >= 2 ) {
		sessLocal.StartPlayingRenderDemoWithSound( va( "demos/%s", args.Argv(1) ) );	// HUMANHEAD
	}
}

/*
================
Session_TimeDemo_f
================
*/
static void Session_TimeDemo_f( const idCmdArgs &args ) {
	if ( args.Argc() >= 2 ) {
		sessLocal.TimeRenderDemo( va( "demos/%s", args.Argv(1) ), ( args.Argc() > 2 ) );
	}
}

/*
================
Session_TimeDemoQuit_f
================
*/
static void Session_TimeDemoQuit_f( const idCmdArgs &args ) {
	sessLocal.TimeRenderDemo( va( "demos/%s", args.Argv(1) ) );
	if ( sessLocal.timeDemo == TD_YES ) {
		// this allows hardware vendors to automate some testing
		sessLocal.timeDemo = TD_YES_THEN_QUIT;
	}
}
#endif

/*
================
idSessionLocal::StartPlayingRenderDemoWithSound
HUMANHEAD: written from the Mac binary
================
*/
void idSessionLocal::StartPlayingRenderDemoWithSound( idStr demoName ) {
	soundSystem->SetMute( true );
	StartPlayingRenderDemo( demoName );
	soundSystem->SetPlayingSoundWorld( sw );
	if ( sw->IsPaused() ) {
		sw->UnPause();
	}
	soundSystem->SetMute( false );
}


#ifndef _XENON	// XENON: no demo commands
/*
================
Session_AVIDemo_f
================
*/
static void Session_AVIDemo_f( const idCmdArgs &args ) {
	sessLocal.AVIRenderDemo( va( "demos/%s", args.Argv(1) ) );
}
#endif

#ifdef _XENON
/*
================
Session_ReloadTexture_f
Venom's; UNVERIFIED name
================
*/
static void Session_ReloadTexture_f( const idCmdArgs &args ) {
	if ( args.Argc() > 1 ) {
		idImage *image = globalImages->GetImage( args.Argv( 1 ) );
		if ( image ) {
			image->Reload( true, true );
		}
	}
}
#endif

#ifndef _XENON	// XENON: no demo commands
/*
================
Session_AVIGame_f
================
*/
static void Session_AVIGame_f( const idCmdArgs &args ) {
	sessLocal.AVIGame( args.Argv(1) );
}

/*
================
Session_AVICmdDemo_f
================
*/
static void Session_AVICmdDemo_f( const idCmdArgs &args ) {
	sessLocal.AVICmdDemo( args.Argv(1) );
}

/*
================
Session_WriteCmdDemo_f
================
*/
static void Session_WriteCmdDemo_f( const idCmdArgs &args ) {
	if ( args.Argc() == 1 ) {
		idStr	filename = FindUnusedFileName( "demos/cmdDemo%03i.cdemo" );
		sessLocal.WriteCmdDemo( filename );
	} else if ( args.Argc() == 2 ) {
		sessLocal.WriteCmdDemo( va( "demos/%s.cdemo", args.Argv( 1 ) ) );
	} else {
		common->Printf( "usage: writeCmdDemo [demoName]\n" );
	}
}

/*
================
Session_PlayCmdDemo_f
================
*/
static void Session_PlayCmdDemo_f( const idCmdArgs &args ) {
	sessLocal.StartPlayingCmdDemo( args.Argv(1) );
}

/*
================
Session_TimeCmdDemo_f
================
*/
static void Session_TimeCmdDemo_f( const idCmdArgs &args ) {
	sessLocal.TimeCmdDemo( args.Argv(1) );
}
#endif

/*
================
Session_Disconnect_f
================
*/
#ifdef _XENON
static void Session_Disconnect_f( const idCmdArgs &args ) {
	if ( loadingThreadActive ) {
		return;
	}
	renderDevice.StartMapLoadingScreen();
	bool inMenu = false;
	if ( sessLocal.guiActive == sessLocal.guiMainMenu && !sessLocal.mapSpawned ) {
		inMenu = true;
	}
	if ( !inMenu ) {
		sessLocal.Stop();
	} else {
		sessLocal.SetGUI( NULL, NULL );
		sessLocal.ClearWipe();
		if ( sessLocal.sw ) {
			sessLocal.sw->StopAllSounds();
		}
	}

	xenonSaveGame.Write( xenonProfileData, sessLocal.WriteProfileSettings( xenonProfileData ) );
	while ( !xenonSaveGame.Poll() ) {
	}
	xenonSaveGame.SetUnknown3C11( false );

	if ( xenonMenuReason.reason == -1 ) {
		const char *gameType = cvarSystem->GetCVarString( "si_gameType" );
		if ( gameType && gameType[0] && idStr::Icmp( gameType, "singleplayer" ) ) {
			if ( !cvarSystem->GetCVarBool( "net_LANServer" ) ) {
				xenonMenuReason.reason = 3;
				xenonMenuReason.param = 0;
			} else {
				xenonMenuReason.reason = 4;
				xenonMenuReason.param = 0;
			}
		}
	}

	if ( !inMenu ) {
		globalImages->VenomPurgeImages();
		fileSystem->VenomFileSystem60( "frontend" );
		cmdSystem->BufferCommandText( CMD_EXEC_NOW, "exec VenomReloadGUITextures.cfg\n" );
	}
	uiManager->Reload( true );
	if ( !inMenu ) {
		idAsyncNetwork::client.serverList.GUIReconfig( sessLocal.guiMainMenu, "serverlist" );
	}
	sessLocal.StartMenu( true );
	renderDevice.StopLoadingScreen();
	if ( soundSystem ) {
		soundSystem->SetMute( false );
	}
}
#else
static void Session_Disconnect_f( const idCmdArgs &args ) {
	sessLocal.Stop();
	sessLocal.StartMenu();
	if ( soundSystem ) {
		soundSystem->SetMute( false );
	}
}
#endif

#ifdef ID_DEMO_BUILD
#ifndef _XENON	// XENON: no demo commands
/*
================
Session_EndOfDemo_f
================
*/
static void Session_EndOfDemo_f( const idCmdArgs &args ) {
	sessLocal.Stop();
	sessLocal.StartMenu();
	if ( soundSystem ) {
		soundSystem->SetMute( false );
	}
	if ( sessLocal.guiActive ) {
		sessLocal.guiActive->HandleNamedEvent( "endOfDemo" );
	}
}
#endif
#endif

#ifndef _XENON	// XENON: no render demos
/*
================
idSessionLocal::StartRecordingRenderDemo
================
*/
void idSessionLocal::StartRecordingRenderDemo( const char *demoName ) {
#ifndef _XENON	// XENON: no render demos
	if ( writeDemo ) {
		// allow it to act like a toggle
		StopRecordingRenderDemo();
		return;
	}

	if ( !demoName[0] ) {
		common->Printf( "idSessionLocal::StartRecordingRenderDemo: no name specified\n" );
		return;
	}

	console->Close();

	writeDemo = new idDemoFile;
	if ( !writeDemo->OpenForWriting( demoName ) ) {
		common->Printf( "error opening %s\n", demoName );
		delete writeDemo;
		writeDemo = NULL;
		return;
	}

	common->Printf( "recording to %s\n", writeDemo->GetName() );

	writeDemo->WriteInt( DS_VERSION );
	writeDemo->WriteInt( RENDERDEMO_VERSION );

	// if we are in a map already, dump the current state
#ifndef _XENON
	sw->StartWritingDemo( writeDemo );
	rw->StartWritingDemo( writeDemo );
	uiManager->StartWritingDemo( writeDemo );	// HUMANHEAD
#endif
#endif
}
#endif

#ifndef _XENON	// XENON: no render demos
/*
================
idSessionLocal::StopPlayingRenderDemo

Reports timeDemo numbers and finishes any avi recording
================
*/
void idSessionLocal::StopPlayingRenderDemo() {
	if ( !readDemo ) {
		timeDemo = TD_NO;
		return;
	}

	// Record the stop time before doing anything that could be time consuming 
	int timeDemoStopTime = Sys_Milliseconds();

#ifndef _XENON	// XENON: no command demos or AVI capture
	EndAVICapture();
#endif

	readDemo->Close();

	sw->StopAllSounds();
	soundSystem->SetPlayingSoundWorld( menuSoundWorld );
	// HUMANHEAD
	if ( sw ) {
		sw->ClearAllSoundEmitters();
	}
	if ( rw ) {
		rw->LevelShutdownSoundAreas();
	}
	// HUMANHEAD END

	common->Printf( "stopped playing %s.\n", readDemo->GetName() );
	delete readDemo;
	readDemo = NULL;

	if ( timeDemo ) {
		// report the stats
		float	demoSeconds = ( timeDemoStopTime - timeDemoStartTime ) * 0.001f;
		float	demoFPS = numDemoFrames / demoSeconds;
		idStr	message = va( "%i frames rendered in %3.1f seconds = %3.1f fps\n", numDemoFrames, demoSeconds, demoFPS );

		common->Printf( message );
		if ( timeDemo == TD_YES_THEN_QUIT ) {
			cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "quit\n" );
		} else {
			soundSystem->SetMute( true );
			MessageBox( MSG_OK, message, "Time Demo Results", true );
			soundSystem->SetMute( false );
		}
		timeDemo = TD_NO;
	}
}
#endif

/*
================
idSessionLocal::DemoShot

A demoShot is a single frame demo
================
*/
void idSessionLocal::DemoShot( const char *demoName ) {
	StartRecordingRenderDemo( demoName );

	// force draw one frame
	UpdateScreen();

	StopRecordingRenderDemo();
}

#ifndef _XENON	// XENON: no render demos
/*
================
idSessionLocal::StartPlayingRenderDemo
================
*/
void idSessionLocal::StartPlayingRenderDemo( idStr demoName ) {
	if ( !demoName[0] ) {
		common->Printf( "idSessionLocal::StartPlayingRenderDemo: no name specified\n" );
		return;
	}

	// make sure localSound / GUI intro music shuts up
	sw->StopAllSounds();
	sw->PlayShaderDirectly( "", 0 );	
	menuSoundWorld->StopAllSounds();
	menuSoundWorld->PlayShaderDirectly( "", 0 );

	// exit any current game
	Stop();

	// automatically put the console away
	console->Close();

	// bring up the loading screen manually, since demos won't
	// call ExecuteMapChange()
	if ( !cvarSystem->GetCVarBool( "com_hideleveltransitions" ) ) {	// HUMANHEAD
		guiLoading = uiManager->FindGui( "guis/map/loading.gui", true, false, true );
		guiLoading->SetStateString( "demo", common->GetLanguageDict()->GetString( "#str_02087" ) );
	}
	readDemo = new idDemoFile;
	demoName.DefaultFileExtension( ".demo" );
	if ( !readDemo->OpenForReading( demoName ) ) {
		common->Printf( "couldn't open %s\n", demoName.c_str() );
		delete readDemo;
		readDemo = NULL;
		Stop();
		StartMenu();
		soundSystem->SetMute( false );
		return;
	}

	// HUMANHEAD
	if ( guiLoading ) {
		guiLoading->SetStateFloat( "map_loading", 0.0f );
		guiLoading->SetStateString( "friendlyname", common->GetLanguageDict()->GetString( "#str_02087" ) );
	}
	if ( !cvarSystem->GetCVarBool( "com_hideleveltransitions" ) ) {
		insideExecuteMapChange = true;
		UpdateScreen();
		insideExecuteMapChange = false;
		guiLoading->SetStateString( "demo", "" );
	}
	// HUMANHEAD END

	// setup default render demo settings
	// that's default for <= Doom3 v1.1
#ifndef _XENON
	renderdemoVersion = 1;
#endif
	savegameVersion = 16;

	AdvanceRenderDemo( true );

	numDemoFrames = 1;

	lastDemoTic = -1;
	timeDemoStartTime = Sys_Milliseconds();
}
#endif

#ifndef _XENON	// XENON: no render demos
/*
================
idSessionLocal::TimeRenderDemo
================
*/
void idSessionLocal::TimeRenderDemo( const char *demoName, bool twice ) {
	idStr demo = demoName;
	
	// no sound in time demos
	soundSystem->SetMute( true );

	StartPlayingRenderDemo( demo );
	
	if ( twice && readDemo ) {
		// cycle through once to precache everything
		guiLoading->SetStateString( "demo", common->GetLanguageDict()->GetString( "#str_04852" ) );
		guiLoading->StateChanged( com_frameTime );
		while ( readDemo ) {
			insideExecuteMapChange = true;
			UpdateScreen();
			insideExecuteMapChange = false;
			AdvanceRenderDemo( true );
		}
		guiLoading->SetStateString( "demo", "" );
		StartPlayingRenderDemo( demo );
	}
	

	if ( !readDemo ) {
		return;
	}

	timeDemo = TD_YES;
}
#endif

#ifndef _XENON	// XENON: no command demos or AVI capture
/*
================
idSessionLocal::BeginAVICapture
================
*/
void idSessionLocal::BeginAVICapture( const char *demoName ) {
	idStr name = demoName;
	name.ExtractFileBase( aviDemoShortName );
	aviCaptureMode = true;
	aviDemoFrameCount = 0;
	aviTicStart = 0;
	sw->AVIOpen( va( "demos/%s/", aviDemoShortName.c_str() ), aviDemoShortName.c_str() );
}

/*
================
idSessionLocal::EndAVICapture
================
*/
void idSessionLocal::EndAVICapture() {
	if ( !aviCaptureMode ) {
		return;
	}

	sw->AVIClose();

	// write a .roqParam file so the demo can be converted to a roq file
	idFile *f = fileSystem->OpenFileWrite( va( "demos/%s/%s.roqParam", 
		aviDemoShortName.c_str(), aviDemoShortName.c_str() ) );
	f->Printf( "INPUT_DIR demos/%s\n", aviDemoShortName.c_str() );
	f->Printf( "FILENAME demos/%s/%s.RoQ\n", aviDemoShortName.c_str(), aviDemoShortName.c_str() );
	f->Printf( "\nINPUT\n" );
	f->Printf( "%s_*.tga [00000-%05i]\n", aviDemoShortName.c_str(), (int)( aviDemoFrameCount-1 ) );
	f->Printf( "END_INPUT\n" );
	delete f;

	common->Printf( "captured %i frames for %s.\n", ( int )aviDemoFrameCount, aviDemoShortName.c_str() );

	aviCaptureMode = false;
}

/*
================
idSessionLocal::AVIRenderDemo
================
*/
void idSessionLocal::AVIRenderDemo( const char *_demoName ) {
	idStr	demoName = _demoName;	// copy off from va() buffer

	StartPlayingRenderDemo( demoName );
	if ( !readDemo ) {
		return;
	}

	BeginAVICapture( demoName.c_str() ) ;

	// I don't understand why I need to do this twice, something
	// strange with the nvidia swapbuffers?
	UpdateScreen();
}

/*
================
idSessionLocal::AVICmdDemo
================
*/
void idSessionLocal::AVICmdDemo( const char *demoName ) {
	StartPlayingCmdDemo( demoName );

	BeginAVICapture( demoName ) ;
}

/*
================
idSessionLocal::AVIGame

Start AVI recording the current game session
================
*/
void idSessionLocal::AVIGame( const char *demoName ) {
	if ( aviCaptureMode ) {
		EndAVICapture();
		return;
	}

	if ( !mapSpawned ) {
		common->Printf( "No map spawned.\n" );
	}

	if ( !demoName || !demoName[0] ) {
		idStr filename = FindUnusedFileName( "demos/game%03i.game" );
		demoName = filename.c_str();

		// write a one byte stub .game file just so the FindUnusedFileName works,
		fileSystem->WriteFile( demoName, demoName, 1 );
	}

	BeginAVICapture( demoName ) ;
}
#endif

#ifndef _XENON	// XENON: no render demos
/*
================
idSessionLocal::CompressDemoFile
================
*/
void idSessionLocal::CompressDemoFile( const char *scheme, const char *demoName ) {
	idStr	fullDemoName = "demos/";
	fullDemoName += demoName;
	fullDemoName.DefaultFileExtension( ".demo" );
	idStr compressedName = fullDemoName;
	compressedName.StripFileExtension();
	compressedName.Append( "_compressed.demo" );

	int savedCompression = cvarSystem->GetCVarInteger("com_compressDemos");
	bool savedPreload = cvarSystem->GetCVarBool("com_preloadDemos");
	cvarSystem->SetCVarBool( "com_preloadDemos", false );
	cvarSystem->SetCVarInteger("com_compressDemos", atoi(scheme) );

	idDemoFile demoread, demowrite;
	if ( !demoread.OpenForReading( fullDemoName ) ) {
		common->Printf( "Could not open %s for reading\n", fullDemoName.c_str() );
		return;
	}
	if ( !demowrite.OpenForWriting( compressedName ) ) {
		common->Printf( "Could not open %s for writing\n", compressedName.c_str() );
		demoread.Close();
		cvarSystem->SetCVarBool( "com_preloadDemos", savedPreload );
		cvarSystem->SetCVarInteger("com_compressDemos", savedCompression);
		return;
	}
	common->SetRefreshOnPrint( true );
	common->Printf( "Compressing %s to %s...\n", fullDemoName.c_str(), compressedName.c_str() );

	static const int bufferSize = 65535;
	char buffer[bufferSize];
	int bytesRead;
	while ( 0 != (bytesRead = demoread.Read( buffer, bufferSize ) ) ) {
		demowrite.Write( buffer, bytesRead );
		common->Printf( "." );
	}

	demoread.Close();
	demowrite.Close();

	cvarSystem->SetCVarBool( "com_preloadDemos", savedPreload );
	cvarSystem->SetCVarInteger("com_compressDemos", savedCompression);

	common->Printf( "Done\n" );
	common->SetRefreshOnPrint( false );

}
#endif


/*
===============
idSessionLocal::StartNewGame
===============
*/
void idSessionLocal::StartNewGame( const char *mapName, bool devmap ) {
#ifdef	ID_DEDICATED
	common->Printf( "Dedicated servers cannot start singleplayer games.\n" );
	return;
#else
#if ID_ENFORCE_KEY
	// strict check. don't let a game start without a definitive answer
	if ( !CDKeysAreValid( true ) ) {
		bool prompt = true;
		if ( MaybeWaitOnCDKey() ) {
			// check again, maybe we just needed more time
			if ( CDKeysAreValid( true ) ) {
				// can continue directly
				prompt = false;
			}
		}
		if ( prompt ) {
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "promptKey force" );
			cmdSystem->ExecuteCommandBuffer();
		}
	}
#endif
	if ( idAsyncNetwork::server.IsActive() ) {
		common->Printf("Server running, use si_map / serverMapRestart\n");
		return;
	}
	if ( idAsyncNetwork::client.IsActive() ) {
		common->Printf("Client running, disconnect from server first\n");
		return;
	}

	// clear the userInfo so the player starts out with the defaults
	mapSpawnData.userInfo[0].Clear();
	mapSpawnData.persistentPlayerInfo[0].Clear();
	mapSpawnData.userInfo[0] = *cvarSystem->MoveCVarsToDict( CVAR_USERINFO );

	mapSpawnData.serverInfo.Clear();
	mapSpawnData.serverInfo = *cvarSystem->MoveCVarsToDict( CVAR_SERVERINFO );
	mapSpawnData.serverInfo.Set( "si_gameType", "singleplayer" );

	// set the devmap key so any play testing items will be given at
	// spawn time to set approximately the right weapons and ammo
	if(devmap) {
		mapSpawnData.serverInfo.Set( "devmap", "1" );
	}

	mapSpawnData.syncedCVars.Clear();
	mapSpawnData.syncedCVars = *cvarSystem->MoveCVarsToDict( CVAR_NETWORKSYNC );

	MoveToNewMap( mapName );
#endif
}

#ifdef _XENON
/*
===============
idSessionLocal::UpdateProfile

XENON: one step of what follows a sign-in: read the profile's settings, or take the console's
defaults, pick the autosave, and mount the downloaded content. Returns true once it is done.
Name UNVERIFIED
===============
*/
#endif

/*
===============
idSessionLocal::MoveToNewMap

Leaves the existing userinfo and serverinfo
===============
*/
void idSessionLocal::MoveToNewMap( const char *mapName ) {
	mapSpawnData.serverInfo.Set( "si_map", mapName );

	loadingSaveGame = false;	// HUMANHEAD

	ExecuteMapChange();

#ifdef _XENON
	if ( !mapSpawnData.serverInfo.GetBool( "devmap" ) ) {
		SaveGame( GetAutoSaveName( mapName ), true );
	}
	mapSpawnData.serverInfo.Delete( "devmap" );
#else
	// HUMANHEAD: always autosave at the beginning of the level
	SaveGame( GetAutoSaveName( mapName ), true );
#endif

	SetGUI( NULL, NULL );
}


/*
===============
idSessionLocal::GetAutoSaveName
===============
*/
idStr idSessionLocal::GetAutoSaveName( const char *mapName ) const {
	const idDecl *mapDecl = declManager->FindType( DECL_MAPDEF, mapName, false );
	const idDeclEntityDef *mapDef = static_cast<const idDeclEntityDef *>( mapDecl );
	if ( mapDef ) {
		mapName = common->GetLanguageDict()->GetString( mapDef->dict.GetString( "name", mapName ) );
	}
	// HUMANHEAD: localized format
	return va( common->GetLanguageDict()->GetString( "#str_00838" ), mapName );
}

#ifndef _XENON	// XENON: no command demos or AVI capture
/*
==============
idSessionLocal::WriteCmdDemo

Dumps the accumulated commands for the current level.
This should still work after disconnecting from a level
==============
*/
void idSessionLocal::WriteCmdDemo( const char *demoName, bool save ) {
	
	if ( !demoName[0] ) {
		common->Printf( "idSessionLocal::WriteCmdDemo: no name specified\n" );
		return;
	}

	idStr statsName;
	if (save) {
		statsName = demoName;
		statsName.StripFileExtension();
		statsName.DefaultFileExtension(".stats");
	}

	common->Printf( "writing save data to %s\n", demoName );

	idFile *cmdDemoFile = fileSystem->OpenFileWrite( demoName );
	if ( !cmdDemoFile ) {
		common->Printf( "Couldn't open for writing %s\n", demoName );
		return;
	}

	if ( save ) {
		cmdDemoFile->Write( &logIndex, sizeof( logIndex ) );
	}
	
	SaveCmdDemoToFile( cmdDemoFile );

	if ( save ) {
		idFile *statsFile = fileSystem->OpenFileWrite( statsName );
		if ( statsFile ) {
			statsFile->Write( &statIndex, sizeof( statIndex ) );
			statsFile->Write( loggedStats, numClients * statIndex * sizeof( loggedStats[0] ) );
			fileSystem->CloseFile( statsFile );
		}
	}

	fileSystem->CloseFile( cmdDemoFile );
}

/*
===============
idSessionLocal::StartPlayingCmdDemo
===============
*/
void idSessionLocal::StartPlayingCmdDemo(const char *demoName) {
	// exit any current game
	Stop();

	idStr fullDemoName = "demos/";
	fullDemoName += demoName;
	fullDemoName.DefaultFileExtension( ".cdemo" );
	cmdDemoFile = fileSystem->OpenFileRead(fullDemoName);

	if ( cmdDemoFile == NULL ) {
		common->Printf( "Couldn't open %s\n", fullDemoName.c_str() );
		return;
	}

	guiLoading = uiManager->FindGui( "guis/map/loading.gui", true, false, true );
	//cmdDemoFile->Read(&loadGameTime, sizeof(loadGameTime));

	LoadCmdDemoFromFile(cmdDemoFile);

	// start the map
	ExecuteMapChange();

	cmdDemoFile = fileSystem->OpenFileRead(fullDemoName);

	// have to do this twice as the execmapchange clears the cmddemofile
	LoadCmdDemoFromFile(cmdDemoFile);

	// run one frame to get the view angles correct
	RunGameTic();
}

/*
===============
idSessionLocal::TimeCmdDemo
===============
*/
void idSessionLocal::TimeCmdDemo( const char *demoName ) {
	StartPlayingCmdDemo( demoName );
	ClearWipe();
	UpdateScreen();

	int		startTime = Sys_Milliseconds();
	int		count = 0;
	int		minuteStart, minuteEnd;
	float	sec;

	// run all the frames in sequence
	minuteStart = startTime;

	while( cmdDemoFile ) {
		RunGameTic();
		count++;

		if ( count / 3600 != ( count - 1 ) / 3600 ) {
			minuteEnd = Sys_Milliseconds();
			sec = ( minuteEnd - minuteStart ) / 1000.0;
			minuteStart = minuteEnd;
			common->Printf( "minute %i took %3.1f seconds\n", count / 3600, sec );
			UpdateScreen();
		}
	}

	int		endTime = Sys_Milliseconds();
	sec = ( endTime - startTime ) / 1000.0;
	common->Printf( "%i seconds of game, replayed in %5.1f seconds\n", count / 60, sec );
}
#endif

/*
===============
idSessionLocal::UnloadMap

Performs cleanup that needs to happen between maps, or when a
game is exited.
Exits with mapSpawned = false
===============
*/
void idSessionLocal::UnloadMap() {
#ifndef _XENON	// XENON: no iTunes
	common->StopiTunesTrack();	// HUMANHEAD
#endif

#ifndef _XENON	// XENON: no demo playback
	StopPlayingRenderDemo();
#endif

	// end the current map in the game
	if ( game ) {
		game->MapShutdown();
	}

#ifndef _XENON
	if ( cmdDemoFile ) {
		fileSystem->CloseFile( cmdDemoFile );
		cmdDemoFile = NULL;
	}
#endif

#ifndef _XENON
	if ( writeDemo ) {
		StopRecordingRenderDemo();
	}
#endif

	mapSpawned = false;
}

/*
===============
idSessionLocal::LoadLoadingGui
===============
*/
#ifdef _XENON
void idSessionLocal::LoadLoadingGui( const char *mapName ) {
	idStr stripped = mapName;
	stripped.StripFileExtension();
	stripped.StripPath();

	if ( r_aspectRatio.GetInteger() ) {
		guiLoading = uiManager->FindGui( "guis/venom_map/wloading.gui", true, false, true );
	} else {
		guiLoading = uiManager->FindGui( "guis/venom_map/loading.gui", true, false, true );
	}
	guiLoading->SetStateFloat( "map_loading", 0.0f );
	guiLoading->SetStateString( "demo", common->GetLanguageDict()->GetString( "#str_02087" ) );
	guiLoading->SetStateString( "venomLoadingBG", va( "guis/assets/hawk4/loading/%s.tga", stripped.c_str() ) );

	// a random picture with its title and one of its texts
	rand();
	SYSTEMTIME time;
	GetSystemTime( &time );
	unsigned int random = time.wMilliseconds;
	vxLoadScreen_t *screen = xenonLoadScreens.Find( stripped, -1 );
	guiLoading->SetStateString( "venomLoadingImage", screen->image );
	guiLoading->SetStateString( "venomLoadingTitle", common->GetLanguageDict()->GetString( screen->title ) );
	char text[1024];
	common->FixupKeyTranslations( common->GetLanguageDict()->GetString( screen->texts[ random % screen->numTexts % screen->numTexts ] ), text, sizeof( text ) );
	guiLoading->SetStateString( "venomLoadingText", text );

	stripped = mapName;
	stripped.StripFileExtension();
	const idDecl *mapDecl = declManager->FindType( DECL_MAPDEF, stripped.c_str(), false );
	if ( mapDecl ) {
		const idDeclEntityDef *mapDef = static_cast<const idDeclEntityDef *>( mapDecl );
		const char *friendlyName = common->GetLanguageDict()->GetString( mapDef->dict.GetString( "name" ) );
		guiLoading->SetStateString( "friendlyname", friendlyName );
	}
}

/*
===============
idSessionLocal::LoadTestGui

XENON: shows a map's loading screen with a picture and a text of the caller's choice. Name UNVERIFIED
===============
*/
void idSessionLocal::LoadTestGui( int map, int string, int category ) {
	idStr stripped = xenonLoadScreens.GetMap( map );
	stripped.StripFileExtension();
	stripped.StripPath();

	guiTest->SetStateFloat( "map_loading", 0.0f );
	guiTest->SetStateString( "demo", common->GetLanguageDict()->GetString( "#str_02087" ) );
	guiTest->SetStateString( "venomLoadingBG", va( "guis/assets/hawk4/loading/%s.tga", stripped.c_str() ) );

	vxLoadScreen_t *screen = xenonLoadScreens.Find( stripped, category );
	guiTest->SetStateString( "venomLoadingImage", screen->image );
	guiTest->SetStateString( "venomLoadingTitle", common->GetLanguageDict()->GetString( screen->title ) );
	char text[1024];
	common->FixupKeyTranslations( common->GetLanguageDict()->GetString( screen->texts[ string % screen->numTexts ] ), text, sizeof( text ) );
	guiTest->SetStateString( "venomLoadingText", text );

	stripped = "game\\";
	stripped += xenonLoadScreens.GetMap( map );
	stripped.StripFileExtension();
	const idDecl *mapDecl = declManager->FindType( DECL_MAPDEF, stripped.c_str(), false );
	if ( mapDecl ) {
		const idDeclEntityDef *mapDef = static_cast<const idDeclEntityDef *>( mapDecl );
		const char *friendlyName = common->GetLanguageDict()->GetString( mapDef->dict.GetString( "name" ) );
		guiTest->SetStateString( "friendlyname", friendlyName );
	}
}
#else
void idSessionLocal::LoadLoadingGui( const char *mapName ) {
	// HUMANHEAD: written from the Mac binary
	idStr stripped = mapName;
	stripped.StripFileExtension();
	stripped.StripPath();

	guiLoading = uiManager->FindGui( "guis/map/loading.gui", true, false, true );
	guiLoading->SetStateFloat( "map_loading", 0.0f );
	guiLoading->SetStateString( "demo", common->GetLanguageDict()->GetString( "#str_02087" ) );

	idStr loadImage;
	if ( loadingSaveGame ) {
		if ( savegameFile ) {
			idStr saveName = savegameFile->GetName();
			saveName.StripFileExtension();
			loadImage = va( "%s.tga", saveName.c_str() );
			if ( fileSystem->ReadFile( loadImage, NULL, NULL ) >= 0 ) {
				idImage *image = globalImages->GetImage( loadImage );
				if ( image ) {
					image->PurgeImage();
				}
			} else {
				loadImage.Clear();
			}
		}
	}

	if ( loadImage == "" ) {
		char buf[1024];
#ifdef _XENON
		fileSystem->FindMapScreenshot( stripped, buf, sizeof( buf ) );
#else
		fileSystem->FindMapScreenshot( stripped, buf, sizeof( buf ), false );
#endif
		loadImage = buf;
	}
	declManager->FindMaterial( loadImage, true );
	guiLoading->SetStateString( "image", loadImage );

	const idDecl *mapDecl = declManager->FindType( DECL_MAPDEF, mapName, false );
	if ( mapDecl ) {
		const idDeclEntityDef *mapDef = static_cast<const idDeclEntityDef *>( mapDecl );
		const char *friendlyName = common->GetLanguageDict()->GetString( mapDef->dict.GetString( "name" ) );
		guiLoading->SetStateString( "friendlyname", friendlyName );
		const char *recPlayers = common->GetLanguageDict()->GetString( mapDef->dict.GetString( "recplayers" ) );
		guiLoading->SetStateString( "recplayers", recPlayers );
	} else {
		guiLoading->SetStateString( "friendlyname", "" );
		guiLoading->SetStateString( "recplayers", "" );
	}
}
#endif

/*
===============
idSessionLocal::GetBytesNeededForMapLoad
===============
*/
int idSessionLocal::GetBytesNeededForMapLoad( const char *mapName ) {
	const idDecl *mapDecl = declManager->FindType( DECL_MAPDEF, mapName, false );
	const idDeclEntityDef *mapDef = static_cast<const idDeclEntityDef *>( mapDecl );
	if ( mapDef ) {
#ifdef _XENON	// XENON: always the highest quality
		return mapDef->dict.GetInt( va("size%d", 3 ) );
	} else {
		return 400 * 1024 * 1024;
	}
}
#else
		return mapDef->dict.GetInt( va("size%d", Max( 0, com_imageQuality.GetInteger() ) ) );
	} else {
		if ( com_imageQuality.GetInteger() < 2 ) {
			return 200 * 1024 * 1024;
		} else {
			return 400 * 1024 * 1024;
		}
	}
}
#endif

/*
===============
idSessionLocal::SetBytesNeededForMapLoad
===============
*/
void idSessionLocal::SetBytesNeededForMapLoad( const char *mapName, int bytesNeeded ) {
	idDecl *mapDecl = const_cast<idDecl *>(declManager->FindType( DECL_MAPDEF, mapName, false ));
	idDeclEntityDef *mapDef = static_cast<idDeclEntityDef *>( mapDecl );

	if ( com_updateLoadSize.GetBool() && mapDef ) {
		// we assume that if com_updateLoadSize is true then the file is writable

		mapDef->dict.SetInt( va("size%d",
#ifdef _XENON	// XENON: always the highest quality
			3
#else
			com_imageQuality.GetInteger()
#endif
			), bytesNeeded );

		idStr declText = "\nmapDef ";
		declText += mapDef->GetName();
		declText += " {\n";
		for (int i=0; i<mapDef->dict.GetNumKeyVals(); i++) {
			const idKeyValue *kv = mapDef->dict.GetKeyVal( i );
			if ( kv && (kv->GetKey().Cmp("classname") != 0 ) ) {
				declText += "\t\"" + kv->GetKey() + "\"\t\t\"" + kv->GetValue() + "\"\n";
			}
		}
		declText += "}";
		mapDef->SetText( declText );
		mapDef->ReplaceSourceFileText();
	}
}

#ifdef _XENON
/*
================
Session_PurgeTexture_f
Venom's; UNVERIFIED name
================
*/
static void Session_PurgeTexture_f( const idCmdArgs &args ) {
	if ( args.Argc() > 1 ) {
		idImage *image = globalImages->GetImage( args.Argv( 1 ) );
		if ( image ) {
			image->PurgeImage();
		}
	}
}
#endif

/*
===============
idSessionLocal::SetClientInfo / SpawnClients

XENON: inlined in LoadMapChange, which matches retail only with these two loops in functions (see ClearSubtitles). Names
UNVERIFIED
===============
*/
ID_INLINE void idSessionLocal::SetClientInfo( void ) {
	for ( int i = 0; i < numClients; i++ ) {
		game->SetUserInfo( i, mapSpawnData.userInfo[i], idAsyncNetwork::client.IsActive(), false );
		game->SetPersistentPlayerInfo( i, mapSpawnData.persistentPlayerInfo[i] );
	}
}

ID_INLINE void idSessionLocal::SpawnClients( void ) {
	for ( int i = 0; i < numClients; i++ ) {
		game->SpawnPlayer( i );
	}
}

/*
===============
idSessionLocal::ExecuteMapChange

Performs the initialization of a game based on mapSpawnData, used for both single
player and multiplayer, but not for renderDemos, which don't
create a game at all.
Exits with mapSpawned = true
===============
*/
#ifdef _XENON
void idSessionLocal::LoadMapChange( bool noFadeWipe ) {		// 0x82812A38
	int		i;

	xenonMapChangeFailed = false;
	if ( renderSettings.mapName == "game/roadhouse" ) {
		renderDevice.StopVideoTexture();
	}

	if ( ven_CreateBinPaks.GetBool() ) {
		fileSystem->VenomFileSystem59();
	}

	// close console and remove any prints from the notify lines
	console->Close();

	fileSystem->VenomFileSystem26();

	if ( IsMultiplayer() ) {
		// make sure the mp GUI isn't up, or when players get back in the
		// map, mpGame's menu and the gui will be out of sync.
		SetGUI( NULL, NULL );
	}

	// mute sound
	soundSystem->SetMute( true );

	// clear all menu sounds
	menuSoundWorld->ClearAllSoundEmitters();

	// unpause the game sound world
	// NOTE: we UnPause again later down. not sure this is needed
	if ( sw->IsPaused() ) {
		sw->UnPause();
	}

	// shut down the existing game if it is running
	UnloadMap();

	// extract the map name from serverinfo
	idStr mapString = mapSpawnData.serverInfo.GetString( "si_map" );

	idStr fullMapName = "maps/";
	fullMapName += mapString;
	fullMapName.StripFileExtension();

	fileSystem->VenomFileSystem62();

	if ( !noFadeWipe ) {
		// capture the current screen and start a wipe
		StartWipe( "wipeMaterial", true );

		// immediately complete the wipe to fade out the level transition
		// run the wipe to completion
		CompleteWipe();
	}

	// cause prints to force screen updates as a pacifier,
	// and draw the loading gui instead of game draws
	insideExecuteMapChange = true;

	// set the loading gui that we will wipe to
	LoadLoadingGui( mapString );
	guiLoading->SetStateFloat( "map_loading", 0.0f );

	fileSystem->ResetReadCount();

	ClearWipe();

	// draw the loading gui once, then hand the device to the loading screen thread
	bool showFPS = com_showFPS.GetBool();
	com_showFPS.SetBool( false );
	renderDevice.SetUnknown5D0( true );
	session->UpdateScreen( false );
	com_showFPS.SetBool( showFPS );

	fileSystem->VenomFileSystem26();
	renderDevice.SetPresentDisabled( true );
	renderDevice.StartLoadingThread( this );

	if ( renderDevice.GetUnknown43() ) {
		globalImages->VenomMarkImages();
		renderModelManager->VenomModelManager27();
		uiManager->VenomMarkGuis();
		renderDevice.SetUnknown43( false );
	}
	if ( precacheListsLoaded ) {
		renderDevice.ClearPrecacheLists( renderSettings.mapName );
	}

	// save the profile while the map loads
	xenonSaveGame.Write( xenonProfileData, WriteProfileSettings( xenonProfileData ) );
	while ( !xenonSaveGame.Poll() ) {
	}
	xenonSaveGame.SetUnknown3C11( false );

	if ( IsMultiplayer() && !xenonUserState.unknown74 ) {
		int controller = g_VenomInputControllerID.GetInteger();
		if ( controller == -1 ) {
			controller = 0;
		}
		ULONGLONG mask;
		fileSystem->VenomStartContent( controller );
		while ( !fileSystem->VenomPollContent( controller, &mask ) ) {
		}
		xenonUserState.SetUnknown74( 1 );
	}

	// free everything the last map used before loading this one
	static_cast<idRenderWorldLocal *>( rw )->FreeInteractions();
	globalImages->insideLevelLoad = true;
	declManager->BeginLevelLoad();
	renderSystem->BeginLevelLoad();
	uiManager->BeginLevelLoad();
	soundSystem->BeginLevelLoad( false );
	globalImages->VenomPurgeImages();
	renderModelManager->VenomModelManager26();
	animationLib.VenomFlushAnims();
	collisionModelManager->VenomFreeMap();
	uiManager->VenomPurgeGuis();

	PlayLoadingMusic();	// HUMANHEAD

	uiManager->Reload( true );
	cmdSystem->BufferCommandText( CMD_EXEC_NOW, "exec VenomPurgeGUITextures.cfg\n" );

	renderSettings.unknownStr1A4 = renderSettings.mapName;
	renderSettings.mapName = mapString;
	renderSettings.mapName.ToLower();
	renderSettings.mapName = renderSettings.mapName.BackSlashesToSlashes();

	// open the map's pak
	idStr pakName;
	pakName = strrchr( renderSettings.mapName.c_str(), '/' ) + 1;
	pakName.StripFileExtension();
	if ( ven_UseBinPaks.GetBool() ) {
		fileSystem->VenomFileSystem61( false );
	}
	if ( ven_CreateBinPaks.GetBool() ) {
		fileSystem->VenomFileSystem58();
	}
	fileSystem->VenomFileSystem57( pakName );
	if ( ven_UseBinPaks.GetBool() ) {
		bool opened = fileSystem->VenomFileSystem60( pakName );
		if ( IsMultiplayer() ) {
			opened &= fileSystem->VenomFileSystem60( "ContentChars" );
		}
		if ( !opened ) {
			xenonMenuReason.reason = 6;
			xenonMenuReason.param = 5;
			renderDevice.SetPresentDisabled( false );
			renderDevice.AcquireThreadOwnership( 0 );
			vxLive::GetInstance()->EndSession( true, false );
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "disconnect" );
			xenonMapChangeFailed = true;
			return;
		}
	}

	if ( renderSettings.mapName == "game/roadhouse" ) {
		renderDevice.StartVideoTexture( "Video\\picnic.wmv", "Video\\patient.wmv" );
	}

	// HUMANHEAD
	SetDeathwalkMapForMap();
	EnsureDeathwalkMapExists();
	AddDeathwalkServerInfo();

	ClearSubtitles();
	// HUMANHEAD END

	currentMapName = fullMapName;

	// if this works out we will probably want all the sizes in a def file although this solution will 
	// work for new maps etc. after the first load. we can also drop the sizes into the default.cfg
	fileSystem->ResetReadCount();
	bytesNeededForMapLoad = GetBytesNeededForMapLoad( mapString.c_str() );

	// note any warning prints that happen during the load process
	common->ClearWarnings( mapString );

	// if net play, we get the number of clients during mapSpawnInfo processing
	if ( !idAsyncNetwork::IsActive() ) {
		numClients = 1;
	} 
	
	int start = Sys_Milliseconds();

	common->Printf( "--------- Map Initialization ---------\n" );
	common->Printf( "Map: %s\n", mapString.c_str() );

	// let the renderSystem load all the geometry
	if ( !rw->InitFromMap( fullMapName ) ) {
		common->Error( "couldn't load %s", fullMapName.c_str() );
	}

	// for the synchronous networking we needed to roll the angles over from
	// level to level, but now we can just clear everything
	usercmdGen->InitForNewMap();
	memset( &mapSpawnData.mapSpawnUsercmd, 0, sizeof( mapSpawnData.mapSpawnUsercmd ) );

	// set the user info
	SetClientInfo();

	// load and spawn all other entities ( from a savegame possibly )
	if ( loadingSaveGame && savegameFile ) {
		if ( game->InitFromSaveGame( fullMapName + ".map", rw, sw, savegameFile ) == false ) {
			// If the loadgame failed, restart the map with the player persistent data
			loadingSaveGame = false;
			fileSystem->CloseFile( savegameFile );
			savegameFile = NULL;

			game->SetServerInfo( mapSpawnData.serverInfo );
			game->InitFromNewMap( fullMapName + ".map", rw, sw, idAsyncNetwork::server.IsActive(), idAsyncNetwork::client.IsActive(), Sys_Milliseconds() );
		}
	} else {
		game->SetServerInfo( mapSpawnData.serverInfo );
		game->InitFromNewMap( fullMapName + ".map", rw, sw, idAsyncNetwork::server.IsActive(), idAsyncNetwork::client.IsActive(), Sys_Milliseconds() );
	}

	if ( !idAsyncNetwork::IsActive() && !loadingSaveGame ) {
		// spawn players
		SpawnClients();
	}

	// actually load the media
	if ( !precacheListsLoaded ) {
		globalImages->ClearPrecacheList();
		renderModelManager->ClearPrecacheList();
		collisionModelManager->VenomClearNames();
		precacheListsLoaded = true;
	}
	renderDevice.PrecacheMap( mapString );
	renderSystem->EndLevelLoad();
	soundSystem->EndLevelLoad( mapString.c_str() );
	declManager->EndLevelLoad();
	SetBytesNeededForMapLoad( mapString.c_str(), fileSystem->GetReadCount() );
	uiManager->EndLevelLoad();

	if ( !idAsyncNetwork::IsActive() && !loadingSaveGame ) {
		// run a few frames to allow everything to settle
		for ( i = 0; i < 10; i++ ) {
			game->RunFrame( mapSpawnData.mapSpawnUsercmd );
		}
	}

	common->Printf ("-----------------------------------\n");

	int	msec = Sys_Milliseconds() - start;
	common->Printf( "%6d msec to load %s\n", msec, mapString.c_str() );

	// let the renderSystem generate interactions now that everything is spawned
	rw->GenerateAllInteractions();

	common->PrintWarnings();

	if ( guiLoading && bytesNeededForMapLoad ) {
		float pct = guiLoading->State().GetFloat( "map_loading" );
		if ( pct < 0.0f ) {
			pct = 0.0f;
		}
		while ( pct < 1.0f ) {
			guiLoading->SetStateFloat( "map_loading", pct );
			guiLoading->StateChanged( com_frameTime );
			Sys_GenerateEvents();
			UpdateScreen();
			pct += 0.05f;
		}
	}

	usercmdGen->Clear();

	// start saving commands for possible writeCmdDemo usage
	logIndex = 0;
	statIndex = 0;
	lastSaveIndex = 0;

	// don't bother spinning over all the tics we spent loading
	lastGameTic = latchedTicNumber = com_ticNumber;

	// remove any prints from the notify lines
	console->ClearNotifyLines();

	// stop drawing the laoding screen
	insideExecuteMapChange = false;

	StopLoadingMusic();	// HUMANHEAD

	// set the game sound world for playback
	soundSystem->SetPlayingSoundWorld( sw );

	// when loading a save game the sound is paused
	if ( sw->IsPaused() ) {
		// unpause the game sound world
		sw->UnPause();
	}

	// restart entity sound playback
	soundSystem->SetMute( false );

	// we are valid for game draws now
	mapSpawned = true;
	Sys_ClearEvents();

	if ( ven_UseBinPaks.GetBool() ) {
		fileSystem->VenomFileSystem61( false );
	}

	// take the device back from the loading screen thread
	renderDevice.SetPresentDisabled( false );
	renderDevice.AcquireThreadOwnership( 0 );
	renderDevice.LoadMapBuffers();

	if ( !IsMultiplayer() && xenonUserState.unknown78 ) {
		Cmd_God_f( idCmdArgs() );
	}

	// capture the current screen and start a wipe
	StartWipe( "wipe2Material" );

	uiManager->DeAlloc( guiLoading );

	common->Printf( "*--- Map Loaded Successfully ---*\n" );	// HUMANHEAD
	UseGamePad();
}

/*
===============
idSessionLocal::ExecuteMapChange

XENON: retail has the body in a function of its own, which every caller reaches directly. Which of the two has this name is
UNVERIFIED.
===============
*/
void idSessionLocal::ExecuteMapChange( bool noFadeWipe ) {		// 0x828141F0
	LoadMapChange( noFadeWipe );
}
#else
void idSessionLocal::ExecuteMapChange( bool noFadeWipe ) {
	int		i;
	bool	reloadingSameMap;

	// close console and remove any prints from the notify lines
	console->Close();

	if ( IsMultiplayer() ) {
		// make sure the mp GUI isn't up, or when players get back in the
		// map, mpGame's menu and the gui will be out of sync.
		SetGUI( NULL, NULL );
	}

	// mute sound
	soundSystem->SetMute( true );

	// clear all menu sounds
	menuSoundWorld->ClearAllSoundEmitters();

	// unpause the game sound world
	// NOTE: we UnPause again later down. not sure this is needed
	if ( sw->IsPaused() ) {
		sw->UnPause();
	}

	if ( !noFadeWipe ) {
		// capture the current screen and start a wipe
		StartWipe( "wipeMaterial", true );

		// immediately complete the wipe to fade out the level transition
		// run the wipe to completion
		CompleteWipe();
	}

	// extract the map name from serverinfo
	idStr mapString = mapSpawnData.serverInfo.GetString( "si_map" );

	idStr fullMapName = "maps/";
	fullMapName += mapString;
	fullMapName.StripFileExtension();

	// HUMANHEAD
	SetDeathwalkMapForMap();
	EnsureDeathwalkMapExists();
	AddDeathwalkServerInfo();
	// HUMANHEAD END

	// shut down the existing game if it is running
	UnloadMap();

	// HUMANHEAD: clear subtitles and put up the save/load message
	for ( i = 0; i < 4; i++ ) {
		subtitles[i].unknown00 = 0;
		subtitles[i].endTime = 0;
		subtitles[i].alpha = 0.0f;
	}
	SaveGUI( 0 );
	// HUMANHEAD END

	// don't do the deferred caching if we are reloading the same map
	if ( fullMapName == currentMapName ) {
		reloadingSameMap = true;
	} else {
		reloadingSameMap = false;
		currentMapName = fullMapName;
	}

	// note which media we are going to need to load
	if ( !reloadingSameMap ) {
		declManager->BeginLevelLoad();
		renderSystem->BeginLevelLoad();
	}
	soundSystem->BeginLevelLoad( reloadingSameMap );	// HUMANHEAD: always called

	uiManager->BeginLevelLoad();
	uiManager->Reload( true );

	// set the loading gui that we will wipe to
	LoadLoadingGui( mapString );

	// cause prints to force screen updates as a pacifier,
	// and draw the loading gui instead of game draws
	insideExecuteMapChange = true;

	PlayLoadingMusic();	// HUMANHEAD

	// if this works out we will probably want all the sizes in a def file although this solution will 
	// work for new maps etc. after the first load. we can also drop the sizes into the default.cfg
	fileSystem->ResetReadCount();
	if ( !reloadingSameMap  ) {
		bytesNeededForMapLoad = GetBytesNeededForMapLoad( mapString.c_str() );
	} else {
		bytesNeededForMapLoad = 30 * 1024 * 1024;
	}

	ClearWipe();

	// let the loading gui spin for 1 second to animate out
	ShowLoadingGui();

	// note any warning prints that happen during the load process
	common->ClearWarnings( mapString );

	// release the mouse cursor
	// before we do this potentially long operation
	Sys_GrabMouseCursor( false );

	// if net play, we get the number of clients during mapSpawnInfo processing
	if ( !idAsyncNetwork::IsActive() ) {
		numClients = 1;
	} 
	
	int start = Sys_Milliseconds();

	common->Printf( "--------- Map Initialization ---------\n" );
	common->Printf( "Map: %s\n", mapString.c_str() );

	// let the renderSystem load all the geometry
	if ( !rw->InitFromMap( fullMapName ) ) {
		common->Error( "couldn't load %s", fullMapName.c_str() );
	}

	// for the synchronous networking we needed to roll the angles over from
	// level to level, but now we can just clear everything
	usercmdGen->InitForNewMap();
	memset( &mapSpawnData.mapSpawnUsercmd, 0, sizeof( mapSpawnData.mapSpawnUsercmd ) );

	// set the user info
	for ( i = 0; i < numClients; i++ ) {
		game->SetUserInfo( i, mapSpawnData.userInfo[i], idAsyncNetwork::client.IsActive(), false );
		game->SetPersistentPlayerInfo( i, mapSpawnData.persistentPlayerInfo[i] );
	}

	// load and spawn all other entities ( from a savegame possibly )
	if ( loadingSaveGame && savegameFile ) {
		if ( game->InitFromSaveGame( fullMapName + ".map", rw, sw, savegameFile ) == false ) {
			// If the loadgame failed, restart the map with the player persistent data
			loadingSaveGame = false;
			fileSystem->CloseFile( savegameFile );
			savegameFile = NULL;

			game->SetServerInfo( mapSpawnData.serverInfo );
			game->InitFromNewMap( fullMapName + ".map", rw, sw, idAsyncNetwork::server.IsActive(), idAsyncNetwork::client.IsActive(), Sys_Milliseconds() );
		}
	} else {
		game->SetServerInfo( mapSpawnData.serverInfo );
		game->InitFromNewMap( fullMapName + ".map", rw, sw, idAsyncNetwork::server.IsActive(), idAsyncNetwork::client.IsActive(), Sys_Milliseconds() );
	}

	if ( !idAsyncNetwork::IsActive() && !loadingSaveGame ) {
		// spawn players
		for ( i = 0; i < numClients; i++ ) {
			game->SpawnPlayer( i );
		}
	}

	// actually purge/load the media
	if ( !reloadingSameMap ) {
		renderSystem->EndLevelLoad();
		// HUMANHEAD
		StopLoadingMusic();
		menuSoundWorld->ClearAllSoundEmitters();
		// HUMANHEAD END
		soundSystem->EndLevelLoad( mapString.c_str() );
		declManager->EndLevelLoad();
		SetBytesNeededForMapLoad( mapString.c_str(), fileSystem->GetReadCount() );
	} else {
		StopLoadingMusic();	// HUMANHEAD
	}
	uiManager->EndLevelLoad();

	if ( !idAsyncNetwork::IsActive() && !loadingSaveGame ) {
		// run a few frames to allow everything to settle
		for ( i = 0; i < 10; i++ ) {
			game->RunFrame( mapSpawnData.mapSpawnUsercmd );
		}
	}

	common->Printf ("-----------------------------------\n");

	int	msec = Sys_Milliseconds() - start;
	common->Printf( "%6d msec to load %s\n", msec, mapString.c_str() );

	// let the renderSystem generate interactions now that everything is spawned
	rw->GenerateAllInteractions();

	common->PrintWarnings();

	if ( guiLoading && bytesNeededForMapLoad ) {
		float pct = guiLoading->State().GetFloat( "map_loading" );
		if ( pct < 0.0f ) {
			pct = 0.0f;
		}
		while ( pct < 1.0f ) {
			guiLoading->SetStateFloat( "map_loading", pct );
			guiLoading->StateChanged( com_frameTime );
			Sys_GenerateEvents();
			UpdateScreen();
			pct += 0.05f;
		}
	}

	// capture the current screen and start a wipe
	StartWipe( "wipe2Material" );

	usercmdGen->Clear();

	// start saving commands for possible writeCmdDemo usage
	logIndex = 0;
	statIndex = 0;
	lastSaveIndex = 0;

	// don't bother spinning over all the tics we spent loading
	lastGameTic = latchedTicNumber = com_ticNumber;

	// remove any prints from the notify lines
	console->ClearNotifyLines();

	// stop drawing the laoding screen
	insideExecuteMapChange = false;

	Sys_SetPhysicalWorkMemory( -1, -1 );

	// set the game sound world for playback
	soundSystem->SetPlayingSoundWorld( sw );

	// when loading a save game the sound is paused
	if ( sw->IsPaused() ) {
		// unpause the game sound world
		sw->UnPause();
	}

	// restart entity sound playback
	soundSystem->SetMute( false );

	// we are valid for game draws now
	mapSpawned = true;
	Sys_ClearEvents();

	common->Printf( "*--- Map Loaded Successfully ---*\n" );	// HUMANHEAD
#ifdef _XENON
	UseGamePad();
#endif
}
#endif

/*
===============
LoadGame_f
===============
*/
void LoadGame_f( const idCmdArgs &args ) {
	// HUMANHEAD: written from the Mac binary
	if ( console->Active() ) {
		console->Close();
	} else if ( sessLocal.mapSpawned ) {
		if ( com_frameTime > sessLocal.quickLoadKeyTime ) {
			// first press: show the key prompt; a second press within the window loads
			char keyMaterial[256];
			char key[256];
			bool isBound;
			common->MaterialKeyForBinding( "loadgame quick", keyMaterial, key, isBound );
			float duration = 5.0f;
			if ( keyMaterial[0] ) {
				sessLocal.LoadGUI( key, keyMaterial, isBound, SEC2MS( duration ) );
			}
			sessLocal.quickLoadKeyTime = com_frameTime + SEC2MS( duration );
			return;
		}
		sessLocal.ClearSaveGui();
	}
	if ( args.Argc() < 2 || idStr::Icmp(args.Argv(1), "quick" ) == 0 ) {
		idStr saveName = sessLocal.GetLastQuickSave();
		if ( !( saveName == "" ) ) {
			sessLocal.LoadGame( saveName );
		} else {
			common->Warning( "Quick save file was not found." );
		}
	} else {
		sessLocal.LoadGame( args.Argv(1) );
	}
	// HUMANHEAD END
}

/*
===============
SaveGame_f
===============
*/
void SaveGame_f( const idCmdArgs &args ) {
	if ( args.Argc() < 2 || idStr::Icmp( args.Argv(1), "quick" ) == 0 ) {
		// HUMANHEAD: rotating quick save slots
		idStr saveName = sessLocal.GetCurrentQuickSave();
		bool empty = !idStr::Cmp( saveName, "" );
		if ( empty ) {
			common->Warning( "SaveGame_f was given an empty quicksave filename.  Not saving.\n" );
		} else if ( sessLocal.SaveGame( saveName ) ) {
			common->Printf( "%s\n", saveName.c_str() );
		}
		// HUMANHEAD END
	} else {
		if ( sessLocal.SaveGame( args.Argv(1) ) ) {
			common->Printf( "Saved %s\n", args.Argv(1) );
		}
	}
}

/*
===============
TakeViewNotes_f
===============
*/
void TakeViewNotes_f( const idCmdArgs &args ) {
	const char *p = ( args.Argc() > 1 ) ? args.Argv( 1 ) : "";
	sessLocal.TakeNotes( p );
}

/*
===============
TakeViewNotes2_f
===============
*/
void TakeViewNotes2_f( const idCmdArgs &args ) {
	const char *p = ( args.Argc() > 1 ) ? args.Argv( 1 ) : "";
	sessLocal.TakeNotes( p, true );
}

/*
===============
idSessionLocal::TakeNotes
===============
*/
void idSessionLocal::TakeNotes( const char *p, bool extended ) {
	if ( !mapSpawned ) {
		common->Printf( "No map loaded!\n" );
		return;
	}

	if ( extended ) {
		guiTakeNotes = uiManager->FindGui( "guis/takeNotes2.gui", true, false, true );

#if 0
		const char *people[] = {
			"Nobody", "Adam", "Brandon", "David", "PHook", "Jay", "Jake",
				"PatJ", "Brett", "Ted", "Darin", "Brian", "Sean"
		};
#else
		// HUMANHEAD: Human Head's list, read from the Mac binary
		const char *people[] = {
			"Paul", "CJR", "Aaron", "Craddick", "Toby", "Jimmy", "Ted", "Flynn", "Ryan",
			"Ben", "Greg", "Dave", "Jason", "MRyan", "Jeff", "Shane", "Eli", "Jim",
			"Nichole", "TimB", "Randy", "Rowan", "ChrisM", "TimG", "Brian", "Nobody"
		};
#endif
		const int numPeople = sizeof( people ) / sizeof( people[0] );

		idListGUI * guiList_people = uiManager->AllocListGUI();
		guiList_people->Config( guiTakeNotes, "person" );
		for ( int i = 0; i < numPeople; i++ ) {
			guiList_people->Push( people[i] );
		}
		uiManager->FreeListGUI( guiList_people );

	} else {
		guiTakeNotes = uiManager->FindGui( "guis/takeNotes.gui", true, false, true );
	}

	SetGUI( guiTakeNotes, NULL );
	guiActive->SetStateString( "note", "" );
	guiActive->SetStateString( "notefile", p );
	guiActive->SetStateBool( "extended", extended );
	guiActive->Activate( true, com_frameTime );
}

/*
===============
Session_Hitch_f
===============
*/
void Session_Hitch_f( const idCmdArgs &args ) {
	idSoundWorld *sw = soundSystem->GetPlayingSoundWorld();
	if ( sw ) {
		soundSystem->SetMute(true);
		sw->Pause();
		Sys_EnterCriticalSection();
	}
	if ( args.Argc() == 2 ) {
		Sys_Sleep( atoi(args.Argv(1)) );
	} else {
		Sys_Sleep( 100 );
	}
	if ( sw ) {
		Sys_LeaveCriticalSection();
		sw->UnPause();
		soundSystem->SetMute(false);
	}
}

/*
===============
idSessionLocal::ScrubSaveGameFileName

Turns a bad file name into a good one or your money back
===============
*/
void idSessionLocal::ScrubSaveGameFileName( idStr &saveFileName ) const {
	int i;
	idStr inFileName;

	inFileName = saveFileName;
	inFileName.RemoveColors();
	inFileName.StripFileExtension();

	saveFileName.Clear();

	int len = inFileName.Length();
	for ( i = 0; i < len; i++ ) {
		if ( strchr( "',.~!@#$%^&*()[]{}<>\\|/=?+;:-\'\"", inFileName[i] ) ) {
			// random junk
			saveFileName += '_';
		} else if ( (const unsigned char)inFileName[i] >= 128 ) {
			// high ascii chars
			saveFileName += '_';
		} else if ( inFileName[i] == ' ' ) {
			saveFileName += '_';
		} else {
			saveFileName += inFileName[i];
		}
	}
}

int idSessionLocal::UpdateProfile( void ) {		// 0x8280D538
	static const DWORD settingIds[5] = {		// 0x8207EA74
		XPROFILE_GAMER_CONTROL_SENSITIVITY,
		XPROFILE_GAMER_ACTION_AUTO_AIM,
		XPROFILE_GAMER_ACTION_AUTO_CENTER,
		XPROFILE_GAMER_ACTION_MOVEMENT_CONTROL,
		XPROFILE_GAMER_YAXIS_INVERSION,
	};
	ACTIVE_CONTROLLER();

	if ( xenonUnknownC0 == -1 ) {
		vxStats::GetInstance()->Reset( true );
		g_subtitles.SetBool( xenonUserState.language != XC_LANGUAGE_ENGLISH );
		vxStats::GetInstance()->chaptersUnlocked = 0;
		vxStats::GetInstance()->difficultyUnlocked = 0;
		guiMainMenu->SetStateBool( "venomExistingSave", false );
		if ( XUserGetSigninState( controller ) != eXUserSigninState_NotSignedIn ) {
			cvarSystem->SetCVarInteger( "ven_autosave", 1 );
			xenonUnknownC0 = 0;
			vxStats::GetInstance()->unknownBA4 = false;
			vxStats::GetInstance()->StartReadAchievements();
			return false;
		}
		vxStats::GetInstance()->unknownBA4 = true;
		if ( fileSystem->VenomStartContent( controller ) ) {
			xenonUnknownC0 = 9;
			goto notReady;
		}
	} else if ( xenonUnknownC0 == 0 ) {
		xenonUnknownC0 = xenonSaveGame.StartReadProfile() ? 1 : 3;
		goto notReady;
	} else if ( xenonUnknownC0 == 1 ) {
		unsigned int done;
		if ( xenonSaveGame.PollReadProfile( xenonProfileData, 256, (int *)&done ) ) {
			if ( !done ) {
				return false;
			}
			ReadProfileSettings( xenonProfileData );
			xenonSaveGame.StartEnumerate();
			xenonUnknownC0 = 2;
			return false;
		}
		xenonUnknownC0 = 3;
		return false;
	} else if ( xenonUnknownC0 == 3 ) {
		xenonProfileSize = 0;
		DWORD result = XUserReadProfileSettings( 0, controller, 5, settingIds, &xenonProfileSize, NULL, NULL );
		if ( result == ERROR_INSUFFICIENT_BUFFER ) {
			xenonProfileResult = (XUSER_READ_PROFILE_SETTING_RESULT *)::operator new( xenonProfileSize );
			memset( &xenonProfileOverlapped, 0, sizeof( xenonProfileOverlapped ) );
			result = XUserReadProfileSettings( 0, controller, 5, settingIds, &xenonProfileSize, xenonProfileResult, &xenonProfileOverlapped );
		}
		if ( result == ERROR_IO_PENDING ) {
			xenonUnknownC0 = 4;
			return false;
		}
		xenonSaveGame.StartEnumerate();
		xenonUnknownC0 = 2;
		return false;
	} else if ( xenonUnknownC0 == 4 ) {
		if ( !XHasOverlappedIoCompleted( &xenonProfileOverlapped ) ) {
			return false;
		}
		float speed;
		switch ( xenonProfileResult->pSettings[0].data.nData ) {
			case XPROFILE_CONTROL_SENSITIVITY_LOW:
				speed = 0.45f;
				break;
			case XPROFILE_CONTROL_SENSITIVITY_HIGH:
				speed = 1.35f;
				break;
			default:
				speed = 0.75f;
				break;
		}
		cvarSystem->SetCVarFloat( "in_yawspeed", speed );
		cvarSystem->SetCVarFloat( "in_pitchspeed", speed );
		cvarSystem->SetCVarBool( "ui_aimAssist", xenonProfileResult->pSettings[1].data.nData == XPROFILE_ACTION_AUTO_AIM_ON );
		cvarSystem->SetCVarBool( "ui_autoCentre", xenonProfileResult->pSettings[2].data.nData == XPROFILE_ACTION_AUTO_CENTER_ON );
		cvarSystem->SetCVarInteger( "ven_padSticks", xenonProfileResult->pSettings[3].data.nData != XPROFILE_ACTION_MOVEMENT_CONTROL_L_THUMBSTICK );
		cvarSystem->SetCVarBool( "ven_AxisLookPitchInvert", xenonProfileResult->pSettings[4].data.nData == XPROFILE_YAXIS_INVERSION_OFF );
		::operator delete( xenonProfileResult );
		xenonSaveGame.StartEnumerate();
		xenonUnknownC0 = 2;
		return false;
	} else if ( xenonUnknownC0 == 2 ) {
		unsigned int found;
		if ( !xenonSaveGame.PollEnumerate( (int *)&found ) ) {
			return false;
		}
		guiMainMenu->SetStateBool( "venomExistingSave", found > 0 );
		if ( found && xenonSaveGame.FindAutosave() ) {
			if ( fileSystem->VenomStartContent( controller ) ) {
				xenonUnknownC0 = 9;
				return false;
			}
		} else {
			guiMainMenu->SetStateInt( "autosaveChoice", 0 );
			guiMainMenu->HandleNamedEvent( "showAutosavePrompt" );
			xenonUnknownC0 = 5;
			return false;
		}
	} else if ( xenonUnknownC0 == 5 ) {
		int choice = guiMainMenu->GetStateInt( "autosaveChoice" );
		if ( choice == 1 ) {
			xenonSaveGame.SelectAutosaveDevice( 0 );
			xenonUnknownC0 = 6;
			return false;
		}
		if ( choice != 2 ) {
			return false;
		}
		cvarSystem->SetCVarInteger( "ven_autosave", 2 );
		if ( fileSystem->VenomStartContent( controller ) ) {
			xenonUnknownC0 = 9;
			goto notReady;
		}
	} else if ( xenonUnknownC0 == 6 ) {
		int result = xenonSaveGame.PollAutosaveDevice();
		if ( result == -1 ) {
			guiMainMenu->SetStateInt( "autosaveChoice", 0 );
			guiMainMenu->HandleNamedEvent( "showAutosavePrompt" );
			xenonUnknownC0 = 5;
		} else if ( result == 1 ) {
			if ( xenonSaveGame.HasRoom() ) {
				xenonSaveGame.CreateAutosave( VX_SAVE_SIZE );
				xenonUnknownC0 = 8;
			} else {
				guiMainMenu->SetStateInt( "autosaveChoice", 0 );
				guiMainMenu->HandleNamedEvent( "autosaveNoRoom" );
				xenonUnknownC0 = 7;
			}
		}
		return false;
	} else if ( xenonUnknownC0 == 7 ) {
		int choice = guiMainMenu->GetStateInt( "autosaveChoice" );
		if ( choice == 1 ) {
			XLaunchNewImage( NULL, 0 );		// back to the dashboard, to make room
		}
		if ( choice == 2 ) {
			guiMainMenu->SetStateInt( "autosaveChoice", 0 );
			guiMainMenu->HandleNamedEvent( "showAutosavePrompt" );
			xenonUnknownC0 = 5;
		}
		return false;
	} else if ( xenonUnknownC0 == 8 ) {
		if ( !xenonSaveGame.PollCreateAutosave() ) {
			return false;
		}
		if ( fileSystem->VenomStartContent( controller ) ) {
			xenonUnknownC0 = 9;
			return false;
		}
	} else if ( xenonUnknownC0 == 9 ) {
		ULONGLONG mask;
		if ( !fileSystem->VenomPollContent( controller, &mask ) ) {
			return false;
		}
		xenonUserState.SetUnknown74( 1 );
	} else {
notReady:
		return false;
	}

	float scale = ( cvarSystem->GetCVarFloat( "in_yawspeed" ) - 0.3f ) / 0.9f;
	cvarSystem->SetCVarFloat( "ven_MoveAccelMax", scale * 3.0f + 1.0f );
	vxStats::GetInstance()->ReadAchievements();
	xenonUnknownC0 = -1;
	return true;
}

/*
===============
idSessionLocal::WriteSaveGame

XENON: SaveGame into a buffer. Name UNVERIFIED
===============
*/
bool idSessionLocal::WriteSaveGame( void *buffer, int *size ) {		// 0x82811BE0
	idFile *memory = new idFile_Memory( "save", (char *)buffer, *size );
	idCompressor *file = idCompressor::AllocLZW();
	file->Init( memory, true, 4 );

	file->WriteString( GAME_NAME );
	file->WriteInt( SAVEGAME_VERSION );
	file->WriteInt( vxStats::GetInstance()->suspended != false );
	file->WriteInt( vxStats::GetInstance()->unknownC14 );
	file->WriteInt( vxStats::GetInstance()->unknownC0D != false );
	file->WriteInt( vxStats::GetInstance()->unknownC0E != false );

	idStr mapName;
	mapName = mapSpawnData.serverInfo.GetString( "si_map" );
	file->WriteString( mapName );

	for ( int i = 0; i < MAX_ASYNC_CLIENTS; i++ ) {
		mapSpawnData.persistentPlayerInfo[i] = game->GetPersistentPlayerInfo( i );
		mapSpawnData.persistentPlayerInfo[i].WriteToFileHandle( file );
	}

	game->SaveGame( file );

	file->FinishCompress();
	*size = file->Length();
	fileSystem->CloseFile( file );
	fileSystem->CloseFile( memory );
	return true;
}

#ifndef _XENON	// XENON: inline in Session_local.h
/*
===============
idSessionLocal::SaveGame
===============
*/
bool idSessionLocal::SaveGame( const char *saveName, bool autosave ) {
#ifdef	ID_DEDICATED
	common->Printf( "Dedicated servers cannot save games.\n" );
	return false;
#else
	int i;
	idStr gameFile, previewFile, descriptionFile, mapName;

	if ( !mapSpawned ) {
		common->Printf( "Not playing a game.\n" );
		return false;
	}

	if ( IsMultiplayer() ) {
		common->Printf( "Can't save during net play.\n" );
		return false;
	}

	if ( game->GetPersistentPlayerInfo( 0 ).GetInt( "health" ) <= 0 || game->PlayerIsDeathwalking() ) {	// HUMANHEAD: no saving in deathwalk
		MessageBox( MSG_OK, common->GetLanguageDict()->GetString ( "#str_04311" ), common->GetLanguageDict()->GetString ( "#str_04312" ), true );
		common->Printf( "You must be alive to save the game\n" );
		return false;
	}

	if ( Sys_GetDriveFreeSpace( cvarSystem->GetCVarString( "fs_savepath" ) ) < 25 ) {
		MessageBox( MSG_OK, common->GetLanguageDict()->GetString ( "#str_04313" ), common->GetLanguageDict()->GetString ( "#str_04314" ), true );
		common->Printf( "Not enough drive space to save the game\n" );
		return false;
	}

	idSoundWorld *pauseWorld = soundSystem->GetPlayingSoundWorld();
	if ( pauseWorld ) {
		pauseWorld->Pause();
		soundSystem->SetPlayingSoundWorld( NULL );
	}

	// setup up filenames and paths
	gameFile = saveName;
	ScrubSaveGameFileName( gameFile );

	gameFile = "savegames/" + gameFile;
	gameFile.SetFileExtension( ".save" );

	previewFile = gameFile;
	previewFile.SetFileExtension( ".tga" );

	descriptionFile = gameFile;
	descriptionFile.SetFileExtension( ".txt" );

	// Open savegame file
	idFile *fileOut = fileSystem->OpenFileWrite( gameFile, "fs_savepath" );
	if ( fileOut == NULL ) {
		common->Warning( "Failed to open save file '%s'\n", gameFile.c_str() );
		if ( pauseWorld ) {
			soundSystem->SetPlayingSoundWorld( pauseWorld );
			pauseWorld->UnPause();
		}
		return false;
	}

	// Write SaveGame Header: 
	// Game Name / Version / Map Name / Persistant Player Info

	// game
	const char *gamename = GAME_NAME;
	fileOut->WriteString( gamename );

	// version
	fileOut->WriteInt( SAVEGAME_VERSION );

	// map
	mapName = mapSpawnData.serverInfo.GetString( "si_map" );
	fileOut->WriteString( mapName );

	// persistent player info
	for ( i = 0; i < MAX_ASYNC_CLIENTS; i++ ) {
		mapSpawnData.persistentPlayerInfo[i] = game->GetPersistentPlayerInfo( i );
		mapSpawnData.persistentPlayerInfo[i].WriteToFileHandle( fileOut );
	}

	// let the game save its state
	game->SaveGame( fileOut );

	// close the sava game file
	fileSystem->CloseFile( fileOut );

#ifndef _XENON	// XENON: no save game screenshot
	// Write screenshot
	if ( !autosave ) {
		// HUMANHEAD: full size shot; from a menu, use the menu background shot
		renderSystem->CropRenderSize( 640, 480, false );
		if ( GetActiveMenu() ) {
			if ( !globalImages->menuShotImage || globalImages->menuShotImage->uploadWidth == 16 ) {
				renderSystem->DrawStretchPic( 0, 0, 640, 480, 0, 0, 1, 1, declManager->FindMaterial( "guis/assets/loading/loading.tga" ) );
			} else {
				renderSystem->DrawStretchPic( 0, 0, 640, 480, 0, 1, 1, 0, declManager->FindMaterial( "_menushot" ) );
			}
		} else {
			game->Draw( 0 );
		}
		// HUMANHEAD END
		renderSystem->CaptureRenderToFile( previewFile, true );
		renderSystem->UnCrop();
	}
#endif

	// Write description, which is just a text file with
	// the unclean save name on line 1, map name on line 2, screenshot on line 3
	idFile *fileDesc = fileSystem->OpenFileWrite( descriptionFile, "fs_savepath" );
	if ( fileDesc == NULL ) {
		common->Warning( "Failed to open description file '%s'\n", descriptionFile.c_str() );
		if ( pauseWorld ) {
			soundSystem->SetPlayingSoundWorld( pauseWorld );
			pauseWorld->UnPause();
		}
		return false;
	}

	idStr description = saveName;
	description.Replace( "\\", "\\\\" );
	description.Replace( "\"", "\\\"" );

	const idDeclEntityDef *mapDef = static_cast<const idDeclEntityDef *>(declManager->FindType( DECL_MAPDEF, mapName, false ));
	if ( mapDef ) {
		mapName = common->GetLanguageDict()->GetString( mapDef->dict.GetString( "name", mapName ) );
	}

	fileDesc->Printf( "\"%s\"\n", description.c_str() );
	fileDesc->Printf( "\"%s\"\n", mapName.c_str());

	if ( autosave ) {
		idStr sshot = mapSpawnData.serverInfo.GetString( "si_map" );
		sshot.StripPath();
		sshot.StripFileExtension();
		fileDesc->Printf( "\"guis/assets/loading/%s\"\n", sshot.c_str() );
	} else {
		fileDesc->Printf( "\"\"\n" );
	}

	// HUMANHEAD
	unsigned int timePlayed = game->GetTimePlayed();
	fileDesc->Printf( "\"%i\"\n", timePlayed );
	// HUMANHEAD END

	fileSystem->CloseFile( fileDesc );

	if ( pauseWorld ) {
		soundSystem->SetPlayingSoundWorld( pauseWorld );
		pauseWorld->UnPause();
	}

	syncNextGameFrame = true;

	// HUMANHEAD
	if ( !autosave ) {
		sessLocal.SaveGUI( SEC2MS( 3.0f ) );
	}
	loadGameName = saveName;
	// HUMANHEAD END

	return true;
#endif
}
#endif

#ifdef _XENON
/*
===============
idSessionLocal::ReadSaveGame

XENON: LoadGame from a buffer. Name UNVERIFIED
===============
*/
bool idSessionLocal::ReadSaveGame( void *buffer, int *size ) {		// 0x82815F38
	// the save is always the one the autosave thread read; both callers pass that buffer
	buffer = xenonAutosaveBuffer;
	idStr in, saveMap, gamename;
	int value;

	idFile *memory = new idFile_Memory( "save", (const char *)buffer, *size );
	idCompressor *file = idCompressor::AllocLZW();
	savegameFile = file;
	file->Init( memory, false, 4 );

	loadingSaveGame = true;

	savegameFile->ReadString( gamename );
	if ( gamename != GAME_NAME ) {
		common->Warning( "Attempted to load an invalid savegame: %s", gamename.c_str() );
		loadingSaveGame = false;
		fileSystem->CloseFile( savegameFile );
		fileSystem->CloseFile( memory );
		savegameFile = NULL;
		return false;
	}

	savegameFile->ReadInt( savegameVersion );

	// once achievements are off, or anything was unlocked by cheating, they stay off
	savegameFile->ReadInt( value );
	if ( value ) {
		vxStats::GetInstance()->Suspend();
	} else if ( ( xenonUserState.codeChapters & 0xFFFF ) || xenonUserState.codeDifficulty ) {
		vxStats::GetInstance()->Suspend();
	} else {
		vxStats::GetInstance()->Resume();
	}
	savegameFile->ReadInt( value );
	vxStats::GetInstance()->unknownC14 = value;
	savegameFile->ReadInt( value );
	vxStats::GetInstance()->unknownC0D = value > 0;
	savegameFile->ReadInt( value );
	vxStats::GetInstance()->unknownC0E = value > 0;

	savegameFile->ReadString( saveMap );

	for ( int i = 0; i < MAX_ASYNC_CLIENTS; i++ ) {
		mapSpawnData.persistentPlayerInfo[i].ReadFromFileHandle( savegameFile );
	}

	if ( savegameVersion != SAVEGAME_VERSION ) {
		common->Warning( "Savegame Version mismatch: aborting loadgame and starting level with persistent data" );
		loadingSaveGame = false;
		fileSystem->CloseFile( savegameFile );
		savegameFile = NULL;
	}

	common->DPrintf( "loading a v%d savegame\n", savegameVersion );

	if ( saveMap.Length() > 0 ) {
		mapSpawnData.serverInfo.Clear();
		mapSpawnData.serverInfo = *cvarSystem->MoveCVarsToDict( CVAR_SERVERINFO );
		mapSpawnData.serverInfo.Set( "si_gameType", "singleplayer" );
		mapSpawnData.serverInfo.Set( "si_map", saveMap );

		mapSpawnData.syncedCVars.Clear();
		mapSpawnData.syncedCVars = *cvarSystem->MoveCVarsToDict( CVAR_NETWORKSYNC );

		mapSpawnData.mapSpawnUsercmd[0] = usercmdGen->TicCmd( latchedTicNumber );
		mapSpawnData.mapSpawnUsercmd[0].buttons = 0;

		ExecuteMapChange();
		SetGUI( NULL, NULL );
	}

	if ( loadingSaveGame ) {
		fileSystem->CloseFile( savegameFile );
		fileSystem->CloseFile( memory );
		loadingSaveGame = false;
		savegameFile = NULL;
	}

	gameLocal.GetLocalPlayer()->hud->HandleNamedEvent( "ClearAllMessages" );
	return true;
}

/*
===============
idSessionLocal::Autosave

XENON: name UNVERIFIED
===============
*/
int idSessionLocal::Autosave( void ) {		// 0x828126D0
	if ( ven_autosave.GetInteger() == 1 ) {
		if ( !xenonSaveGame.UseAutosaveDevice() ) {
			xenonUserState.unknown6C = 1;
		} else {
			int size = VX_SAVE_SIZE;
			xenonAutosaveBuffer = Mem_Alloc( size );
			WriteSaveGame( xenonAutosaveBuffer, &size );
			const char *mapName = GetMapNameFromFilename( GetCurrentMapName() );
			if ( xenonSaveGame.GetState() == -1 ) {
				xenonSaveGame.StartSave( VX_AUTOSAVE_SLOT, size, mapName );
			}
			gameLocal.GetLocalPlayer()->hud->HandleNamedEvent( "AutosaveStarted" );
		}
	}
	return true;
}
#endif

/*
===============
idSessionLocal::LoadGame
===============
*/
bool idSessionLocal::LoadGame( const char *saveName ) { 
#ifdef	ID_DEDICATED
	common->Printf( "Dedicated servers cannot load games.\n" );
	return false;
#else
	int i;
	idStr in, loadFile, saveMap, gamename;

	if ( IsMultiplayer() ) {
		common->Printf( "Can't load during net play.\n" );
		return false;
	}

	//Hide the dialog box if it is up.
	StopBox();

	loadFile = saveName;
	ScrubSaveGameFileName( loadFile );
	loadFile.SetFileExtension( ".save" );

	in = "savegames/";
	in += loadFile;

	// Open savegame file
	// only allow loads from the game directory because we don't want a base game to load
	idStr game = cvarSystem->GetCVarString( "fs_game" );
	savegameFile = fileSystem->OpenFileRead( in, true, game.Length() ? game : NULL );

	if ( savegameFile == NULL ) {
		common->Warning( "Couldn't open savegame file %s", in.c_str() );
		return false;
	}

	loadingSaveGame = true;

	// Read in save game header
	// Game Name / Version / Map Name / Persistant Player Info

	// game
	savegameFile->ReadString( gamename );

	// if this isn't a savegame for the correct game, abort loadgame
	if ( gamename != GAME_NAME ) {
		common->Warning( "Attempted to load an invalid savegame: %s", in.c_str() );

		loadingSaveGame = false;
		fileSystem->CloseFile( savegameFile );
		savegameFile = NULL;
		return false;
	}

	// version
	savegameFile->ReadInt( savegameVersion );

	// map
	savegameFile->ReadString( saveMap );

	// persistent player info
	for ( i = 0; i < MAX_ASYNC_CLIENTS; i++ ) {
		mapSpawnData.persistentPlayerInfo[i].ReadFromFileHandle( savegameFile );
	}

	// check the version, if it doesn't match, cancel the loadgame,
	// but still load the map with the persistant playerInfo from the header
	// so that the player doesn't lose too much progress.
	if ( savegameVersion != SAVEGAME_VERSION &&
		 !( savegameVersion == 16 && SAVEGAME_VERSION == 17 ) ) {	// handle savegame v16 in v17
		common->Warning( "Savegame Version mismatch: aborting loadgame and starting level with persistent data" );
		loadingSaveGame = false;
		fileSystem->CloseFile( savegameFile );
		savegameFile = NULL;
	}

	common->DPrintf( "loading a v%d savegame\n", savegameVersion );

	if ( saveMap.Length() > 0 ) {

		// Start loading map
		mapSpawnData.serverInfo.Clear();

		mapSpawnData.serverInfo = *cvarSystem->MoveCVarsToDict( CVAR_SERVERINFO );
		mapSpawnData.serverInfo.Set( "si_gameType", "singleplayer" );

		mapSpawnData.serverInfo.Set( "si_map", saveMap );

		mapSpawnData.syncedCVars.Clear();
		mapSpawnData.syncedCVars = *cvarSystem->MoveCVarsToDict( CVAR_NETWORKSYNC );

		mapSpawnData.mapSpawnUsercmd[0] = usercmdGen->TicCmd( latchedTicNumber );
		// make sure no buttons are pressed
		mapSpawnData.mapSpawnUsercmd[0].buttons = 0;

		ExecuteMapChange();

		SetGUI( NULL, NULL );
	}

	if ( loadingSaveGame ) {
		fileSystem->CloseFile( savegameFile );
		loadingSaveGame = false;
		savegameFile = NULL;
	}

	loadGameName = saveName;	// HUMANHEAD

	return true;
#endif
}


/*
===============
idSessionLocal::ProcessEvent
===============
*/
bool idSessionLocal::ProcessEvent( const sysEvent_t *event ) {
	// hitting escape anywhere brings up the menu
#ifdef _XENON
	if ( !guiActive && event->evType == SE_KEY && event->evValue2 == 1 && ( event->evValue == K_ESCAPE || event->evValue == 209 ) ) {	// 209: gamepad key. UNKNOWN name
#else
	if ( !guiActive && event->evType == SE_KEY && event->evValue2 == 1 && event->evValue == K_ESCAPE ) {
#endif
		console->Close();
		if ( game ) {
			idUserInterface	*gui = NULL;
			escReply_t		op;
			op = game->HandleESC( &gui );
			if ( op == ESC_IGNORE ) {
				return true;
			} else if ( op == ESC_GUI ) {
				SetGUI( gui, NULL );
				return true;
			}
		}
		StartMenu();
		return true;
	}

	// let the pull-down console take it if desired
	if ( console->ProcessEvent( event, false ) ) {
		return true;
	}

	// if we are testing a GUI, send all events to it
	if ( guiTest ) {
		// hitting escape exits the testgui
		if ( event->evType == SE_KEY && event->evValue2 == 1 && event->evValue == K_ESCAPE ) {
			guiTest = NULL;
			return true;
		}
		
		static const char *cmd;
		cmd = guiTest->HandleEvent( event, com_frameTime );
		if ( cmd && cmd[0] ) {
			common->Printf( "testGui event returned: '%s'\n", cmd );
		}
#ifdef _XENON	// XENON: runs the command as the main menu would
		if ( cmd[0] ) {
			HandleMainMenuCommands( cmd );
		}
#endif
		return true;
	}

	// menus / etc
	if ( guiActive ) {
		MenuEvent( event );
		return true;
	}

	// if we aren't in a game, force the console to take it
	if ( !mapSpawned ) {
		console->ProcessEvent( event, true );
		return true;
	}

	// in game, exec bindings for all key downs
	if ( event->evType == SE_KEY && event->evValue2 == 1 ) {
		idKeyInput::ExecKeyBinding( event->evValue );
		return true;
	}

	return false;
}

#ifndef _XENON	// XENON: no render demos
/*
================
idSessionLocal::CheckDemoFade
HUMANHEAD: written from the Mac binary. Fades the E3 render demo out near its end.
================
*/
bool idSessionLocal::CheckDemoFade( void ) {
	static bool timeToFade = false;
	static int preTime = 0;

	bool wasFading = timeToFade;
	if ( !readDemo ) {
		return false;
	}
	float rate = cvarSystem->GetCVarFloat( "e3_demofadeoutrate" );
	if ( readDemo && numDemoFrames == 1 ) {
		timeToFade = cvarSystem->GetCVarBool( "e3_demoshotrelease" ) != 0;
	} else {
		int fadeFrames = (int)( 0.45f / rate );
		if ( fadeFrames <= 0 ) {
			fadeFrames = 1;
		}
		timeToFade = fadeFrames > readDemo->FramesRemaining();
	}
	if ( timeToFade ) {
		if ( !wasFading ) {
			e3_rdFadeSoundLast = cvarSystem->GetCVarFloat( "s_volume_dB" );
			e3_rdFadeScreen = 0.0f;
		}
		rate = ( 0.0001f > rate ) ? 0.0001f : rate;
		float volume = cvarSystem->GetCVarFloat( "s_volume_dB" );
		if ( e3_rdFadeScreen < 1.0f ) {
			if ( !preTime ) {
				preTime = eventLoop->Milliseconds();
			}
			float frac = ( eventLoop->Milliseconds() - preTime ) * 0.0625f;
			frac = ( 10.0f < frac ) ? 10.0f : frac;
			preTime = eventLoop->Milliseconds();
			e3_rdFadeScreen += rate * frac;
			if ( e3_rdFadeScreen > 1.0f ) {
				e3_rdFadeScreen = 1.0f;
			}
			float fadeVolume = rate * 24.0f * frac;
			cvarSystem->SetCVarFloat( "s_volume_dB", volume - fadeVolume );
		}
	} else {
		preTime = 0;
	}
	return timeToFade;
}
#endif

#ifndef _XENON	// XENON: no render demos
/*
================
idSessionLocal::FadeDemoIn
HUMANHEAD: written from the Mac binary
================
*/
void idSessionLocal::FadeDemoIn( void ) {
	static int preTime = 0;

	if ( e3_rdFadeScreen > 0.0f ) {
		if ( e3_rdFadeSoundLast != -999.0f ) {
			cvarSystem->SetCVarFloat( "s_volume_dB", e3_rdFadeSoundLast );
			e3_rdFadeSoundLast = -999.0f;
		}
		float rate = cvarSystem->GetCVarFloat( "e3_demofadeinrate" );
		rate = Max( 0.0001f, rate );
		if ( !preTime ) {
			preTime = eventLoop->Milliseconds();
		}
		float frac = Min( 10.0f, ( eventLoop->Milliseconds() - preTime ) * 0.0625f );
		preTime = eventLoop->Milliseconds();
		e3_rdFadeScreen -= frac * rate;
		if ( e3_rdFadeScreen < 0.0f ) {
			e3_rdFadeScreen = 0.0f;
		}
	} else if ( preTime ) {
		preTime = 0;
	}
}
#endif

/*
===============
idSessionLocal::AdvanceRenderDemo
===============
*/
// HUMANHEAD: render-demo smoke particles (renderer)
void RenderDemoSmokeFreeSmokes( void );
void RenderDemoSmokeCallback( void );
void RenderDemoSmokeShutdown( void );
// HUMANHEAD END

#ifndef _XENON	// XENON: no render demos
void idSessionLocal::AdvanceRenderDemo( bool singleFrameOnly ) {
	// HUMANHEAD
	if ( com_demoPaused.GetBool() ) {
		return;
	}
	// HUMANHEAD END

	if ( lastDemoTic == -1 ) {
		lastDemoTic = latchedTicNumber - 1;
	}

	int skipFrames = 0;

#ifdef _XENON
	if ( !timeDemo && !singleFrameOnly ) {
#else
	if ( !aviCaptureMode && !timeDemo && !singleFrameOnly ) {
#endif
		skipFrames = ( (latchedTicNumber - lastDemoTic) / USERCMD_PER_DEMO_FRAME ) - 1;
		// never skip too many frames, just let it go into slightly slow motion
		if ( skipFrames > 4 ) {
			skipFrames = 4;
		}
		lastDemoTic = latchedTicNumber - latchedTicNumber % USERCMD_PER_DEMO_FRAME;
	} else {
		// always advance a single frame with avidemo and timedemo
		lastDemoTic = latchedTicNumber; 
	}

	while( skipFrames > -1 ) {
		int		ds = DS_FINISHED;

		readDemo->ReadInt( ds );
		if ( ds == DS_FINISHED ) {
			// HUMANHEAD: E3 demo loop
			if ( numDemoFrames != 1 || cvarSystem->GetCVarBool( "e3_demoshotrelease" ) ) {
				RenderDemoSmokeShutdown();
				if ( cvarSystem->GetCVarBool( "e3_demomode" ) ) {
					if ( e3_rdFadeScreen >= 1.0f ) {
						cvarSystem->SetCVarBool( "e3_demoshotrelease", false );
						soundSystem->ClearBuffer();
						Stop();
						int numDemos = cvarSystem->GetCVarInteger( "e3_numdemos" );
						int index = ( e3_demoIndex.GetInteger() + 1 ) % numDemos;
						e3_demoIndex.SetInteger( index );
						idStr cmd;
						sprintf( cmd, "playdemo $e3_demo%d", index );
						cmdSystem->BufferCommandText( CMD_EXEC_NOW, cmd );
					} else if ( !CheckDemoFade() ) {
						e3_rdFadeScreen = 1.0f;
					}
				} else {
					// if the demo has a single frame (a demoShot), continuously replay
					// the renderView that has already been read
					Stop();
					StartMenu();
				}
			} else if ( !CheckDemoFade() ) {
				FadeDemoIn();
			}
			// HUMANHEAD END
			break;
		}
		if ( ds == DS_RENDER ) {
#ifdef _XENON
			if ( false ) {
#else
			if ( rw->ProcessDemoCommand( readDemo, &currentDemoRenderView, &demoTimeOffset ) ) {
#endif
				// HUMANHEAD
				RenderDemoSmokeFreeSmokes();
				RenderDemoSmokeCallback();
				// HUMANHEAD END
				// a view is ready to render
				skipFrames--;
				numDemoFrames++;
				// HUMANHEAD
				if ( cvarSystem->GetCVarBool( "e3_demomode" ) && !CheckDemoFade() ) {
					FadeDemoIn();
				}
				// HUMANHEAD END
			}
			continue;
		}
		if ( ds == DS_SOUND ) {
#ifndef _XENON
			sw->ProcessDemoCommand( readDemo );
#endif
			continue;
		}
		// appears in v1.2, with savegame format 17
		if ( ds == DS_VERSION ) {
#ifndef _XENON
			readDemo->ReadInt( renderdemoVersion );
#endif
#ifndef _XENON
			common->Printf( "reading a v%d render demo\n", renderdemoVersion );
#endif
			// set the savegameVersion to current for render demo paths that share the savegame paths
			savegameVersion = SAVEGAME_VERSION;
			continue;
		}
		common->Error( "Bad render demo token" );
	}

#ifndef _XENON
	if ( com_showDemo.GetBool() ) {
		common->Printf( "frame:%i DemoTic:%i latched:%i skip:%i\n", numDemoFrames, lastDemoTic, latchedTicNumber, skipFrames );
	}
#endif

}
#endif

/*
===============
idSessionLocal::DrawCmdGraph

Graphs yaw angle for testing smoothness
===============
*/
static const int	ANGLE_GRAPH_HEIGHT = 128;
static const int	ANGLE_GRAPH_STRETCH = 3;
void idSessionLocal::DrawCmdGraph() {
	if ( !com_showAngles.GetBool() ) {
		return;
	}
	renderSystem->SetColor4( 0.1f, 0.1f, 0.1f, 1.0f );
	renderSystem->DrawStretchPic( 0, 480-ANGLE_GRAPH_HEIGHT, MAX_BUFFERED_USERCMD*ANGLE_GRAPH_STRETCH, ANGLE_GRAPH_HEIGHT, 0, 0, 1, 1, whiteMaterial );
	renderSystem->SetColor4( 0.9f, 0.9f, 0.9f, 1.0f );
	for ( int i = 0 ; i < MAX_BUFFERED_USERCMD-4 ; i++ ) {
		usercmd_t	cmd = usercmdGen->TicCmd( latchedTicNumber - (MAX_BUFFERED_USERCMD-4) + i );
		int h = cmd.angles[1];
		h >>= 8;
		h &= (ANGLE_GRAPH_HEIGHT-1);
		renderSystem->DrawStretchPic( i* ANGLE_GRAPH_STRETCH, 480-h, 1, h, 0, 0, 1, 1, whiteMaterial );
	}
}

/*
===============
idSessionLocal::DrawSubtitles
HUMANHEAD: written from the Mac binary
===============
*/
void idSessionLocal::DrawSubtitles( void ) {
	int i;

	if ( !g_subtitles.GetBool() || !guiSubtitles ) {
		return;
	}
#ifdef _XENON
	bool active = false;
#endif
	for ( i = 0; i < 4; i++ ) {
		if ( subtitles[i].endTime > com_frameTime ) {
#ifdef _XENON
			active = true;
#endif
			break;
		}
	}
#ifdef _XENON
	if ( !active ) {
#else
	if ( i == 4 ) {
#endif
		return;
	}
	for ( i = 0; i < 4; i++ ) {
		if ( subtitles[i].endTime > com_frameTime ) {
			char text[1024];
			const char *str = common->GetLanguageDict()->GetString( subtitles[i].text );
			common->FixupKeyTranslations( str, text, sizeof( text ) );
			guiSubtitles->SetStateString( va( "subtitleText%i", i + 1 ), text );
			guiSubtitles->SetStateFloat( va( "subtitleAlpha%i", i + 1 ), subtitles[i].alpha );
		} else {
			guiSubtitles->SetStateString( va( "subtitleText%i", i + 1 ), "" );
		}
	}
	guiSubtitles->Redraw( com_frameTime );
}

#ifdef _XENON
/*
===============
idSessionLocal::XenonSpinFrames

XENON: runs whole frames for a second, then ten more. Name UNVERIFIED (0x828095F0).
===============
*/
void idSessionLocal::XenonSpinFrames( void ) {
	if ( !com_ticNumber ) {
		return;
	}

	console->Close();
	guiLoading->SetStateFloat( "map_loading", 0.0f );

	int endTime = Sys_Milliseconds() + 1000;
	int frames = 10;
	while ( 1 ) {
		if ( Sys_Milliseconds() >= endTime ) {
			if ( frames-- <= 0 ) {
				break;
			}
		}
		com_frameTime = com_ticNumber * USERCMD_MSEC;
		renderDevice.SetUnknown5D0( true );
		session->Frame();
		session->UpdateScreen( false );
	}
}
#endif

/*
===============
idSessionLocal::PacifierUpdate
===============
*/
void idSessionLocal::PacifierUpdate() {
	if ( !insideExecuteMapChange ) {
		return;
	}

	// never do pacifier screen updates while inside the
	// drawing code, or we can have various recursive problems
	if ( insideUpdateScreen ) {
		return;
	}

	int	time = eventLoop->Milliseconds();

	if ( time - lastPacifierTime < 100 ) {
		return;
	}
	lastPacifierTime = time;

#ifndef _XENON	// XENON: the loading screen thread draws
	if ( guiLoading && bytesNeededForMapLoad ) {
		float n = fileSystem->GetReadCount();
		float pct = ( n / bytesNeededForMapLoad );
		// pct = idMath::ClampFloat( 0.0f, 100.0f, pct );
		guiLoading->SetStateFloat( "map_loading", pct );
		guiLoading->StateChanged( com_frameTime );
	}
#endif

	Sys_GenerateEvents();

#ifndef _XENON
	UpdateScreen();
#endif

	idAsyncNetwork::client.PacifierUpdate();
	idAsyncNetwork::server.PacifierUpdate();
}

#ifdef _XENON
void idSessionLocal::UseMenuPad( void ) {		// 0x82807CC8
	win32.gamepad->SetMenuActive( true );
}

/*
===============
idSessionLocal::UseGamePad, UseMenuPad

What the gamepad's sticks and buttons drive. Names UNVERIFIED
===============
*/
void idSessionLocal::UseGamePad( void ) {		// 0x82807CB0
	win32.gamepad->SetMenuActive( false );
}
#endif


/*
===============
idSessionLocal::DrawWipeModel

Draw the fade material over everything that has been drawn
===============
*/
void	idSessionLocal::DrawWipeModel() {
	int		latchedTic = com_ticNumber;

	if (  wipeStartTic >= wipeStopTic ) {
		return;
	}

	if ( !wipeHold && latchedTic >= wipeStopTic ) {
		return;
	}

	float fade = ( float )( latchedTic - wipeStartTic ) / ( wipeStopTic - wipeStartTic );
	renderSystem->SetColor4( 1, 1, 1, fade );
	renderSystem->DrawStretchPic( 0, 0, 640, 480, 0, 0, 1, 1, wipeMaterial );
}

/*
===============
idSessionLocal::DrawSaveGUI
HUMANHEAD: written from the Mac binary
===============
*/
void idSessionLocal::DrawSaveGUI( void ) {
	if ( guiSave && saveGuiEndTime > com_frameTime ) {
		guiSave->Redraw( com_frameTime );
	}
}

/*
===============
idSessionLocal::DrawDisclaimer
HUMANHEAD: written from the Mac binary
===============
*/
void idSessionLocal::DrawDisclaimer( void ) {
	fontInfoEx_t font;

	renderSystem->SetColor4( 1.0f, 1.0f, 1.0f, 0.6f );
	renderSystem->RegisterFont( "fonts/english", font );
	float x;
	const float scale = 0.5f;
	x = 10.0f;
	for ( const char *s = "Confidential Image"; *s; s++ ) {
		glyphInfo_t &glyph = font.fontInfoMedium.glyphs[ *s ];
		renderSystem->DrawStretchPic( x, 15.0f - glyph.top * scale, glyph.imageWidth * scale, glyph.imageHeight * scale, glyph.s, glyph.t, glyph.s2, glyph.t2, glyph.glyph );
		x += glyph.xSkip * scale;
	}
	x = 10.0f;
	for ( const char *s = "Copyright 2006 Human Head Studios, Inc."; *s; s++ ) {
		glyphInfo_t &glyph = font.fontInfoMedium.glyphs[ *s ];
		renderSystem->DrawStretchPic( x, 30.0f - glyph.top * scale, glyph.imageWidth * scale, glyph.imageHeight * scale, glyph.s, glyph.t, glyph.s2, glyph.t2, glyph.glyph );
		x += glyph.xSkip * scale;
	}
	x = 10.0f;
	for ( const char *s = "Not for public display"; *s; s++ ) {
		glyphInfo_t &glyph = font.fontInfoMedium.glyphs[ *s ];
		renderSystem->DrawStretchPic( x, 45.0f - glyph.top * scale, glyph.imageWidth * scale, glyph.imageHeight * scale, glyph.s, glyph.t, glyph.s2, glyph.t2, glyph.glyph );
		x += glyph.xSkip * scale;
	}
}

/*
===============
idSessionLocal::Draw
===============
*/
void idSessionLocal::Draw() {
	bool fullConsole = false;

	if ( insideExecuteMapChange ) {
		if ( guiLoading ) {
			guiLoading->Redraw( com_frameTime );
		}
		if ( guiActive == guiMsg ) {
			guiMsg->Redraw( com_frameTime );
		} 
	} else if ( guiTest ) {
		// if testing a gui, clear the screen and draw it
		// clear the background, in case the tested gui is transparent
		// NOTE that you can't use this for aviGame recording, it will tick at real com_frameTime between screenshots..
		renderSystem->SetColor( colorBlack );
		renderSystem->DrawStretchPic( 0, 0, 640, 480, 0, 0, 1, 1, declManager->FindMaterial( "_white" ) );
		guiTest->Redraw( com_frameTime );
	} else if ( guiActive && !guiActive->State().GetBool( "gameDraw" ) ) {
		
		// draw the frozen gui in the background
		if ( guiActive == guiMsg && guiMsgRestore ) {
			guiMsgRestore->Redraw( com_frameTime );
		}
		
		// draw the menus full screen
		if ( guiActive == guiTakeNotes ) if ( !com_skipGameDraw.GetBool() ) {
			game->Draw( GetLocalClientNum() );
		}

#ifdef _XENON
		if ( guiActive == guiMainMenu ) {
			xenonTextMode = TEXTMODE_MENU;
		}
		guiActive->Redraw( com_frameTime );
		xenonTextMode = TEXTMODE_GUI;
#else
		guiActive->Redraw( com_frameTime );
#endif
#ifndef _XENON	// XENON: no demos
	} else if ( readDemo ) {
		// HUMANHEAD: optionally capture the demo view to an image first
		if ( g_rdRenderScratch ) {
			renderSystem->CropRenderSize( g_rdRenderCrop[0], g_rdRenderCrop[1], g_rdRenderCrop[2] != 0 );
			rw->RenderScene( &currentDemoRenderView );
			renderSystem->CaptureRenderToImage( g_rdRenderScratch );
			if ( g_rdRenderUncrop ) {
				renderSystem->UnCrop();
				g_rdRenderUncrop = false;
			}
			g_rdRenderScratch = NULL;
		}
		// HUMANHEAD END
		rw->RenderScene( &currentDemoRenderView );
		renderSystem->DrawDemoPics();
#endif
	} else if ( mapSpawned ) {
		bool gameDraw = false;
		// normal drawing for both single and multi player
		if ( !com_skipGameDraw.GetBool() && GetLocalClientNum() >= 0 ) {
			// draw the game view
			int	start = Sys_Milliseconds();
			gameDraw = game->Draw( GetLocalClientNum() );
			int end = Sys_Milliseconds();
#ifdef _XENON
			xenonFrameStats.gameFrame = time_gameFrame;
#endif
			time_gameDraw += ( end - start );	// note time used for com_speeds
		}
		// HUMANHEAD
		DrawSubtitles();
		DrawSaveGUI();
		// HUMANHEAD END
		if ( !gameDraw ) {
			renderSystem->SetColor( colorBlack );
			renderSystem->DrawStretchPic( 0, 0, 640, 480, 0, 0, 1, 1, declManager->FindMaterial( "_white" ) );
		}

		// save off the 2D drawing from the game
#ifndef _XENON
		if ( writeDemo ) {
			renderSystem->WriteDemoPics();
		}
#endif
	} else if ( unknownStartMenuFlag ) {
		// HUMANHEAD: black screen instead of the full console
		renderSystem->SetColor4( 0, 0, 0, 1 );
		renderSystem->DrawStretchPic( 0, 0, 640, 480, 0, 0, 1, 1, declManager->FindMaterial( "_white" ) );
	} else {
		// draw the console full screen - this should only ever happen in developer builds
		console->Draw( true );
		fullConsole = true;
	}

#if ID_CONSOLE_LOCK
	if ( !fullConsole && emptyDrawCount ) {
		common->DPrintf( "idSession: %d empty frame draws\n", emptyDrawCount );
		emptyDrawCount = 0;
	}
	fullConsole = false;
#endif

	// draw the wipe material on top of this if it hasn't completed yet
	DrawWipeModel();
	
#ifdef _XENON
	// XENON: "Connecting" while a network game waits for its first snapshot
	if ( idAsyncNetwork::IsActive() && !sessLocal.insideExecuteMapChange && !renderDevice.IsPresentBlocked()
		&& gameLocal.mpGame.GetGameState() == idMultiplayerGame::INACTIVE && !vxLive::GetInstance()->InLobby() && gameLocal.mpGame.spectateGui ) {
		const char *text = common->GetLanguageDict()->GetString( "#str_04245" );
		idUserInterface *gui = gameLocal.mpGame.spectateGui;
		gui->SetStateString( "spectatetext0", text );
		gameLocal.mpGame.spectateGui->Redraw( com_frameTime );
	}
#endif

	// draw debug graphs
	DrawCmdGraph();

	// draw the half console / notify console on top of everything
	if ( !fullConsole ) {
		console->Draw( false );
	}
}

/*
===============
idSessionLocal::UpdateScreen
===============
*/
void idSessionLocal::UpdateScreen( bool outOfSequence ) {

#if defined( _WIN32 ) && !defined( _XENON )

	if ( com_editors ) {
		if ( !Sys_IsWindowVisible() ) {
			return;
		}
	}
#endif

	if ( insideUpdateScreen ) {
		return;
//		common->FatalError( "idSessionLocal::UpdateScreen: recursively called" );
	}

#ifdef _XENON
	// XENON: not while the loading-screen thread owns the device
	if ( renderDevice.IsPresentBlocked() ) {
		return;
	}
#endif

	insideUpdateScreen = true;

	// if this is a long-operation update and we are in windowed mode,
	// release the mouse capture back to the desktop
	if ( outOfSequence ) {
		Sys_GrabMouseCursor( false );
	}

	renderSystem->BeginFrame( renderSystem->GetScreenWidth(), renderSystem->GetScreenHeight() );

	// draw everything
	Draw();

	// HUMANHEAD: E3 render-demo fade (Mac binary)
	if ( e3_rdFadeScreen != 0.0f ) {
		renderSystem->SetColor4( 0.0f, 0.0f, 0.0f, e3_rdFadeScreen );
		renderSystem->DrawStretchPic( 0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 0.0f, 1.0f, 1.0f, whiteMaterial );
	}
#ifdef _XENON
	if ( e3_rdFadeSoundLast != -999.0f ) {
#else
	if ( e3_rdFadeSoundLast != -999.0f && !session->readDemo ) {
#endif
		cvarSystem->SetCVarFloat( "s_volume_dB", e3_rdFadeSoundLast );
		e3_rdFadeSoundLast = -999.0f;
	}
	// HUMANHEAD END

	if ( com_speeds.GetBool() ) {
		renderSystem->EndFrame( &time_frontend, &time_backend );
	} else {
		renderSystem->EndFrame( NULL, NULL );
	}

	insideUpdateScreen = false;
}

/*
===============
idSessionLocal::Frame
===============
*/
void idSessionLocal::Frame() {

	if ( com_asyncSound.GetInteger() == 0 ) {
		soundSystem->AsyncUpdate( Sys_Milliseconds() );
	}

	// Editors that completely take over the game
	if ( com_editorActive && ( com_editors & ( EDITOR_RADIANT | EDITOR_GUI ) ) ) {
		return;
	}

	// if the console is down, we don't need to hold
	// the mouse cursor
#ifdef _XENON	// XENON: there is no mouse cursor, only the call is left
	console->Active();
#else
	if ( console->Active() || com_editorActive ) {
		Sys_GrabMouseCursor( false );
	} else {
		Sys_GrabMouseCursor( true );
	}
#endif

#ifndef _XENON	// XENON: no command demos or AVI capture
	// save the screenshot and audio from the last draw if needed
	if ( aviCaptureMode ) {
		idStr	name;

		name = va("demos/%s/%s_%05i.tga", aviDemoShortName.c_str(), aviDemoShortName.c_str(), aviTicStart );

		float ratio = 30.0f / ( 1000.0f / USERCMD_MSEC / com_aviDemoTics.GetInteger() );
		aviDemoFrameCount += ratio;
		if ( aviTicStart + 1 != ( int )aviDemoFrameCount ) {
			// skipped frames so write them out
			int c = aviDemoFrameCount - aviTicStart;
			while ( c-- ) {
				renderSystem->TakeScreenshot( com_aviDemoWidth.GetInteger(), com_aviDemoHeight.GetInteger(), name, com_aviDemoSamples.GetInteger(), NULL );
				name = va("demos/%s/%s_%05i.tga", aviDemoShortName.c_str(), aviDemoShortName.c_str(), ++aviTicStart );
			}
		}
		aviTicStart = aviDemoFrameCount;

		// remove any printed lines at the top before taking the screenshot
		console->ClearNotifyLines();

		// this will call Draw, possibly multiple times if com_aviDemoSamples is > 1
		renderSystem->TakeScreenshot( com_aviDemoWidth.GetInteger(), com_aviDemoHeight.GetInteger(), name, com_aviDemoSamples.GetInteger(), NULL );
	}
#endif

	// at startup, we may be backwards
	if ( latchedTicNumber > com_ticNumber ) {
		latchedTicNumber = com_ticNumber;
	}

#ifdef _XENON	// XENON: never waits for a tic here
	latchedTicNumber = com_ticNumber;
#else
	// se how many tics we should have before continuing
	int	minTic = latchedTicNumber + 1;
	if ( com_minTics.GetInteger() > 1 ) {
		minTic = lastGameTic + com_minTics.GetInteger();
	}
	
	if ( readDemo ) {
		if ( !timeDemo ) {	// HUMANHEAD: demoshots are not special
			minTic = lastDemoTic + USERCMD_PER_DEMO_FRAME;
		} else {
			// timedemos and demoshots will run as fast as they can, other demos
			// will not run more than 30 hz
			minTic = latchedTicNumber;
		}
	}
	else if ( writeDemo ) {
		minTic = lastGameTic + USERCMD_PER_DEMO_FRAME;		// demos are recorded at 30 hz
	}
	
	// fixedTic lets us run a forced number of usercmd each frame without timing
	if ( com_fixedTic.GetInteger() ) {
		minTic = latchedTicNumber;
	}

	// FIXME: deserves a cleanup and abstraction
#if defined( _WIN32 )
	// Spin in place if needed.  The game should yield the cpu if
	// it is running over 60 hz, because there is fundamentally
	// nothing useful for it to do.
	while( 1 ) {
		latchedTicNumber = com_ticNumber;
		if ( latchedTicNumber >= minTic ) {
			break;
		}
		Sys_Sleep( 1 );
	}
#else
	while( 1 ) {
		latchedTicNumber = com_ticNumber;
		if ( latchedTicNumber >= minTic ) {
			break;
		}
		Sys_WaitForEvent( TRIGGER_EVENT_ONE );
	}
#endif
#endif

	if ( authEmitTimeout ) {
		// waiting for a game auth
		if ( Sys_Milliseconds() > authEmitTimeout ) {
			// expired with no reply
			// means that if a firewall is blocking the master, we will let through
			common->DPrintf( "no reply from auth\n" );
			if ( authWaitBox ) {
				// close the wait box
				StopBox();
				authWaitBox = false;
			}
			if ( cdkey_state == CDKEY_CHECKING ) {
				cdkey_state = CDKEY_OK;
			}
#ifdef HUMANHEAD_XP	// HUMANHEAD: no expansion key in Prey
			if ( xpkey_state == CDKEY_CHECKING ) {
				xpkey_state = CDKEY_OK;
			}
#endif
			// maintain this empty as it's set by auth denials
			authMsg.Empty();
			authEmitTimeout = 0;
			SetCDKeyGuiVars();
		}
	}

	// send frame and mouse events to active guis
	GuiFrameEvents();

#ifndef _XENON	// XENON: no render demos
	// advance demos
	if ( readDemo ) {
		AdvanceRenderDemo( false );
		return;
	}
#endif

	//------------ single player game tics --------------

	if ( !mapSpawned || guiActive ) {
		if ( !com_asyncInput.GetBool() ) {
			// early exit, won't do RunGameTic .. but still need to update mouse position for GUIs
			usercmdGen->GetDirectUsercmd();
		}
	}

	if ( !mapSpawned ) {
		return;
	}

	if ( guiActive ) {
		lastGameTic = latchedTicNumber;
		return;
	}

	// in message box / GUIFrame, idSessionLocal::Frame is used for GUI interactivity
	// but we early exit to avoid running game frames
	if ( idAsyncNetwork::IsActive() ) {
		return;
	}

	// check for user info changes
	if ( cvarSystem->GetModifiedFlags() & CVAR_USERINFO ) {
		mapSpawnData.userInfo[0] = *cvarSystem->MoveCVarsToDict( CVAR_USERINFO );
		game->SetUserInfo( 0, mapSpawnData.userInfo[0], false, false );
		cvarSystem->ClearModifiedFlags( CVAR_USERINFO );
	}

	// see how many usercmds we are going to run
	int	numCmdsToRun = latchedTicNumber - lastGameTic;

	// don't let a long onDemand sound load unsync everything
	// HUMANHEAD: hitches are ignored while recording a demo
#ifndef _XENON
	if ( writeDemo ) {
		timeHitch = 0;
	} else
#endif
	if ( timeHitch ) {
		int	skip = timeHitch / USERCMD_MSEC;
		lastGameTic += skip;
		numCmdsToRun -= skip;
		timeHitch = 0;
	}

	// don't get too far behind after a hitch
	if ( numCmdsToRun > 10 ) {
		lastGameTic = latchedTicNumber - 10;
	}

	// never use more than USERCMD_PER_DEMO_FRAME,
	// which makes it go into slow motion when recording
#ifndef _XENON
	if ( writeDemo ) {
		int fixedTic = USERCMD_PER_DEMO_FRAME;
		// we should have waited long enough
		if ( numCmdsToRun < fixedTic ) {
			common->Error( "idSessionLocal::Frame: numCmdsToRun < fixedTic" );
		}
		// we may need to dump older commands
		lastGameTic = latchedTicNumber - fixedTic;
	} else
#endif
	if ( com_fixedTic.GetInteger() > 0 ) {
		// this may cause commands run in a previous frame to
		// be run again if we are going at above the real time rate
		lastGameTic = latchedTicNumber - com_fixedTic.GetInteger();
#ifndef _XENON
	} else if (	aviCaptureMode ) {
		lastGameTic = latchedTicNumber - com_aviDemoTics.GetInteger();
#endif
	}

	// force only one game frame update this frame.  the game code requests this after skipping cinematics
	// so we come back immediately after the cinematic is done instead of a few frames later which can
	// cause sounds played right after the cinematic to not play.
	if ( syncNextGameFrame ) {
		lastGameTic = latchedTicNumber - 1;
		syncNextGameFrame = false;
	}

	// create client commands, which will be sent directly
	// to the game
	if ( com_showTics.GetBool() ) {
		common->Printf( "%i ", latchedTicNumber - lastGameTic );
	}

	int	gameTicsToRun = latchedTicNumber - lastGameTic;
#ifdef _XENON
	if ( ven_maxLogicUpdates.GetInteger() && gameTicsToRun > ven_maxLogicUpdates.GetInteger() ) {
		gameTicsToRun = ven_maxLogicUpdates.GetInteger();
	}
#endif
	int i;
	for ( i = 0 ; i < gameTicsToRun ; i++ ) {
		RunGameTic();
		if ( !mapSpawned ) {
			// exited game play
			break;
		}
		if ( syncNextGameFrame ) {
			// long game frame, so break out and continue executing as if there was no hitch
			break;
		}
	}
}

/*
================
idSessionLocal::RunGameTic
================
*/
static logCmd_t	g_logCmd;	// HUMANHEAD: file-scope static in the Mac binary

void idSessionLocal::RunGameTic() {
	usercmd_t	cmd;

#ifdef _XENON	// XENON: no command demos
	// get a locally created command
	if ( com_asyncInput.GetBool() ) {
		cmd = usercmdGen->TicCmd( lastGameTic );
	} else {
		cmd = usercmdGen->GetDirectUsercmd();
	}
	lastGameTic++;
#else
	// if we are doing a command demo, read or write from the file
	if ( cmdDemoFile ) {
		if ( cmdDemoFile->Read( &g_logCmd, sizeof( g_logCmd ) ) ) {
			cmd = g_logCmd.cmd;
			cmd.ByteSwap();
			g_logCmd.consistencyHash = LittleLong( g_logCmd.consistencyHash );
		} else {
			common->Printf( "Command demo completed at logIndex %i\n", logIndex );
			fileSystem->CloseFile( cmdDemoFile );
			cmdDemoFile = NULL;
			if ( aviCaptureMode ) {
				EndAVICapture();
				Shutdown();
				return;	// HUMANHEAD: Mac binary returns here
			}
			// we fall out of the demo to normal commands
			// the impulse and chat character toggles may not be correct, and the view
			// angle will definitely be wrong
			usercmdGen->SetFromUsercmd( &g_logCmd.cmd );	// HUMANHEAD
		}
	}
	
	// if we didn't get one from the file, get it locally
	if ( !cmdDemoFile ) {
		// get a locally created command
		if ( com_asyncInput.GetBool() ) {
			cmd = usercmdGen->TicCmd( lastGameTic );
		} else {
			cmd = usercmdGen->GetDirectUsercmd();
		}
		lastGameTic++;
	}

#endif

	// run the game logic every player move
	int	start = Sys_Milliseconds();
	gameReturn_t	ret = game->RunFrame( &cmd );

	int end = Sys_Milliseconds();
#ifdef _XENON
	time_gameFrame += end - start;	// note time used for com_speeds
	xenonFrameStats.gameTic = end - start;
#endif

#ifndef _XENON
	// check for constency failure from a recorded command
	if ( cmdDemoFile ) {
		if ( ret.consistencyHash != g_logCmd.consistencyHash ) {
			common->Printf( "Consistency failure on logIndex %i\n", logIndex );
			Stop();
			return;
		}
	}
#endif

	// save the cmd for cmdDemo archiving
	if ( logIndex < MAX_LOGGED_USERCMDS ) {
		loggedUsercmds[logIndex].cmd = cmd;
		// save the consistencyHash for demo playback verification
		loggedUsercmds[logIndex].consistencyHash = ret.consistencyHash;
		if (logIndex % 30 == 0 && statIndex < MAX_LOGGED_STATS) {
			loggedStats[statIndex].health = ret.health;
			loggedStats[statIndex].heartRate = ret.heartRate;
			loggedStats[statIndex].stamina = ret.stamina;
			loggedStats[statIndex].combat = ret.combat;
			statIndex++;
		}
		logIndex++;
	}

	syncNextGameFrame = ret.syncNextGameFrame;

	if ( ret.sessionCommand[0] ) {
		idCmdArgs args;

		args.TokenizeString( ret.sessionCommand, false );

		if ( !idStr::Icmp( args.Argv(0), "map" ) ) {
			// get current player states
			for ( int i = 0 ; i < numClients ; i++ ) {
				mapSpawnData.persistentPlayerInfo[i] = game->GetPersistentPlayerInfo( i );
			}
			// clear the devmap key on serverinfo, so player spawns
			// won't get the map testing items
			mapSpawnData.serverInfo.Delete( "devmap" );

			// go to the next map
			MoveToNewMap( args.Argv(1) );
		} else if ( !idStr::Icmp( args.Argv(0), "devmap" ) ) {
			mapSpawnData.serverInfo.Set( "devmap", "1" );
			MoveToNewMap( args.Argv(1) );
		} else if ( !idStr::Icmp( args.Argv(0), "died" ) ) {
			// restart on the same map
			UnloadMap();
			SetGUI(guiRestartMenu, NULL);
		} else if ( !idStr::Icmp( args.Argv(0), "disconnect" ) ) {
			cmdSystem->BufferCommandText( CMD_EXEC_INSERT, "stoprecording ; disconnect" );
		} else if ( !idStr::Icmp( args.Argv(0), "endOfDemo" ) ) {
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "endOfDemo" );
		}
	}
}

static void ResetE3Demos_f( const idCmdArgs &args );

static void DisplayE3Loading_f( const idCmdArgs &args );
static void ResetE3Demos_f( const idCmdArgs &args );

/*
===============
idSessionLocal::Init

Called in an orderly fashion at system startup,
so commands, cvars, files, etc are all available
===============
*/
void idSessionLocal::Init() {

	common->Printf( "-------- Initializing Session --------\n" );

	cmdSystem->AddCommand( "writePrecache", Sess_WritePrecache_f, CMD_FL_SYSTEM|CMD_FL_CHEAT, "writes precache commands" );

#ifndef	ID_DEDICATED
	cmdSystem->AddCommand( "map", Session_Map_f, CMD_FL_SYSTEM, "loads a map", idCmdSystem::ArgCompletion_MapName );
	cmdSystem->AddCommand( "devmap", Session_DevMap_f, CMD_FL_SYSTEM, "loads a map in developer mode", idCmdSystem::ArgCompletion_MapName );
	cmdSystem->AddCommand( "testmap", Session_TestMap_f, CMD_FL_SYSTEM, "tests a map", idCmdSystem::ArgCompletion_MapName );

#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "writeCmdDemo", Session_WriteCmdDemo_f, CMD_FL_SYSTEM, "writes a command demo" );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "playCmdDemo", Session_PlayCmdDemo_f, CMD_FL_SYSTEM, "plays back a command demo", idCmdSystem::ArgCompletion_CmdDemoName );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "timeCmdDemo", Session_TimeCmdDemo_f, CMD_FL_SYSTEM, "times a command demo", idCmdSystem::ArgCompletion_CmdDemoName );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "exitCmdDemo", Session_ExitCmdDemo_f, CMD_FL_SYSTEM, "exits a command demo" );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "aviCmdDemo", Session_AVICmdDemo_f, CMD_FL_SYSTEM, "writes AVIs for a command demo", idCmdSystem::ArgCompletion_CmdDemoName );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "aviGame", Session_AVIGame_f, CMD_FL_SYSTEM, "writes AVIs for the current game" );
#endif

#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "recordDemo", Session_RecordDemo_f, CMD_FL_SYSTEM, "records a demo" );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "stopRecording", Session_StopRecordingDemo_f, CMD_FL_SYSTEM, "stops demo recording" );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "playDemo", Session_PlayDemo_f, CMD_FL_SYSTEM, "plays back a demo", idCmdSystem::ArgCompletion_DemoName );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "timeDemo", Session_TimeDemo_f, CMD_FL_SYSTEM, "times a demo", idCmdSystem::ArgCompletion_DemoName );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "timeDemoQuit", Session_TimeDemoQuit_f, CMD_FL_SYSTEM, "times a demo and quits", idCmdSystem::ArgCompletion_DemoName );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "aviDemo", Session_AVIDemo_f, CMD_FL_SYSTEM, "writes AVIs for a demo", idCmdSystem::ArgCompletion_DemoName );
#endif
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "compressDemo", Session_CompressDemo_f, CMD_FL_SYSTEM, "compresses a demo file", idCmdSystem::ArgCompletion_DemoName );
#endif
#endif

	cmdSystem->AddCommand( "disconnect", Session_Disconnect_f, CMD_FL_SYSTEM, "disconnects from a game" );

#ifdef ID_DEMO_BUILD
#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "endOfDemo", Session_EndOfDemo_f, CMD_FL_SYSTEM, "ends the demo version of the game" );
#endif
#endif

	// HUMANHEAD
	cmdSystem->AddCommand( "resetE3Demos", ResetE3Demos_f, CMD_FL_SYSTEM, "reset e3 demo sequence" );
	cmdSystem->AddCommand( "displayE3Loading", DisplayE3Loading_f, CMD_FL_SYSTEM, "display demo loading banner" );
	cmdSystem->AddCommand( "togglehelp", ToggleHelp_f, CMD_FL_SYSTEM, "display in-game help" );
	// HUMANHEAD END

#ifndef _XENON	// XENON: no demo commands
	cmdSystem->AddCommand( "demoShot", Session_DemoShot_f, CMD_FL_SYSTEM, "writes a screenshot for a demo" );
#endif
	cmdSystem->AddCommand( "testGUI", Session_TestGUI_f, CMD_FL_SYSTEM, "tests a gui" );

#ifndef	ID_DEDICATED
	cmdSystem->AddCommand( "saveGame", SaveGame_f, CMD_FL_SYSTEM|CMD_FL_CHEAT, "saves a game" );
	cmdSystem->AddCommand( "loadGame", LoadGame_f, CMD_FL_SYSTEM|CMD_FL_CHEAT, "loads a game", idCmdSystem::ArgCompletion_SaveGame );
#endif

	cmdSystem->AddCommand( "takeViewNotes", TakeViewNotes_f, CMD_FL_SYSTEM, "take notes about the current map from the current view" );
	cmdSystem->AddCommand( "takeViewNotes2", TakeViewNotes2_f, CMD_FL_SYSTEM, "extended take view notes" );

#ifdef _XENON
	cmdSystem->AddCommand( "purgeTexture", Session_PurgeTexture_f, CMD_FL_SYSTEM, "purge a texture from the system" );
	cmdSystem->AddCommand( "reloadTexture", Session_ReloadTexture_f, CMD_FL_SYSTEM, "purge a texture from the system" );
#endif

	cmdSystem->AddCommand( "rescanSI", Session_RescanSI_f, CMD_FL_SYSTEM, "internal - rescan serverinfo cvars and tell game" );

	cmdSystem->AddCommand( "promptKey", Session_PromptKey_f, CMD_FL_SYSTEM, "prompt and sets the CD Key" );

	cmdSystem->AddCommand( "hitch", Session_Hitch_f, CMD_FL_SYSTEM|CMD_FL_CHEAT, "hitches the game" );

	// the same idRenderWorld will be used for all games
	// and demos, insuring that level specific models
	// will be freed
	rw = renderSystem->AllocRenderWorld();
	sw = soundSystem->AllocSoundWorld( rw );

	menuSoundWorld = soundSystem->AllocSoundWorld( rw );

	guiHelp = uiManager->FindGui( "guis/help.gui", true, false, true );	// HUMANHEAD

	// we have a single instance of the main menu
#ifdef _XENON
	xenonUserState.SetLanguage( XGetLanguage() );
	xenonLoadScreens.Load( "guis/venom_map/loading.txt" );
	if ( r_aspectRatio.GetInteger() ) {
		guiMainMenu = uiManager->FindGui( "guis/widemenu.gui", true, false, true );
	} else {
		guiMainMenu = uiManager->FindGui( "guis/mainmenu.gui", true, false, true );
	}
#elif !defined( ID_DEMO_BUILD )
	guiMainMenu = uiManager->FindGui( "guis/mainmenu.gui", true, false, true );
#else
	guiMainMenu = uiManager->FindGui( "guis/demo_mainmenu.gui", true, false, true );
#endif
	guiMainMenu_MapList = uiManager->AllocListGUI();
	guiMainMenu_MapList->Config( guiMainMenu, "mapList" );
#ifdef _XENON
	// load both now
	uiManager->FindGui( "guis/venom_map/wloading.gui", true, false, true );
	uiManager->FindGui( "guis/venom_map/loading.gui", true, false, true );

	guiMainMenu_StatsList1a = uiManager->AllocListGUI();
	guiMainMenu_StatsList1a->Config( guiMainMenu, "statsList1a" );
	guiMainMenu_StatsList1b = uiManager->AllocListGUI();
	guiMainMenu_StatsList1b->Config( guiMainMenu, "statsList1b" );
	guiMainMenu_StatsList1c = uiManager->AllocListGUI();
	guiMainMenu_StatsList1c->Config( guiMainMenu, "statsList1c" );
	guiMainMenu_StatsList1d = uiManager->AllocListGUI();
	guiMainMenu_StatsList1d->Config( guiMainMenu, "statsList1d" );
	guiMainMenu_StatsList2a = uiManager->AllocListGUI();
	guiMainMenu_StatsList2a->Config( guiMainMenu, "statsList2a" );
	guiMainMenu_StatsList2b = uiManager->AllocListGUI();
	guiMainMenu_StatsList2b->Config( guiMainMenu, "statsList2b" );
	guiMainMenu_StatsList2c = uiManager->AllocListGUI();
	guiMainMenu_StatsList2c->Config( guiMainMenu, "statsList2c" );
	guiMainMenu_StatsList2d = uiManager->AllocListGUI();
	guiMainMenu_StatsList2d->Config( guiMainMenu, "statsList2d" );
	guiMainMenu_LobbyList = uiManager->AllocListGUI();
	guiMainMenu_LobbyList->Config( guiMainMenu, "lobbyList" );
	guiMainMenu_ScoreList = uiManager->AllocListGUI();
	guiMainMenu_ScoreList->Config( guiMainMenu, "scoreList" );
	guiMainMenu_FeedbackList = uiManager->AllocListGUI();
	guiMainMenu_FeedbackList->Config( guiMainMenu, "feedbackList" );
	idAsyncNetwork::client.serverList.GUIConfig( guiMainMenu, "serverList" );
	if ( r_aspectRatio.GetInteger() ) {
		guiRestartMenu = uiManager->FindGui( "guis/venom_map/wrestart.gui", true, false, true );
	} else {
		guiRestartMenu = uiManager->FindGui( "guis/venom_map/restart.gui", true, false, true );
	}
#else
	idAsyncNetwork::client.serverList.GUIConfig( guiMainMenu, "serverList" );
	guiRestartMenu = uiManager->FindGui( "guis/restart.gui", true, false, true );
#endif
	// HUMANHEAD: no guiGameOver in Prey
	guiMsg = uiManager->FindGui( "guis/msg.gui", true, false, true );
	guiTakeNotes = uiManager->FindGui( "guis/takeNotes.gui", true, false, true );
	guiIntro = uiManager->FindGui( "guis/intro.gui", true, false, true );

	whiteMaterial = declManager->FindMaterial( "_white" );

	// HUMANHEAD
	profileListGUI = uiManager->AllocListGUI();
	profileListGUI->Config( guiMainMenu, "profileList" );
	// HUMANHEAD END

	guiInGame = NULL;
	guiTest = NULL;

	guiActive = NULL;
	guiHandle = NULL;

	// HUMANHEAD
	for ( int i = 0; i < 4; i++ ) {
		subtitles[i].unknown00 = 0;
		subtitles[i].endTime = 0;
		subtitles[i].alpha = 0.0f;
	}
	guiSubtitles = uiManager->FindGui( "guis/subtitles.gui", true, false, false );
	guiSave = uiManager->FindGui( "guis/save.gui", true, false, false );
	// HUMANHEAD END

	ReadCDKey();

	common->Printf( "session initialized\n" );
	common->Printf( "--------------------------------------\n" );
}

/*
===============
idSessionLocal::GetLocalClientNum
===============
*/
int idSessionLocal::GetLocalClientNum() {
	if ( idAsyncNetwork::client.IsActive() ) {
		return idAsyncNetwork::client.GetLocalClientNum();
	} else if ( idAsyncNetwork::server.IsActive() ) {
		if ( idAsyncNetwork::serverDedicated.GetInteger() == 0 ) {
			return 0;
		} else if ( idAsyncNetwork::server.IsClientInGame( idAsyncNetwork::serverDrawClient.GetInteger() ) ) {
			return idAsyncNetwork::serverDrawClient.GetInteger();
		} else {
			return -1;
		}
	} else {
		return 0;
	}
}

/*
===============
idSessionLocal::SetPlayingSoundWorld
===============
*/
void idSessionLocal::SetPlayingSoundWorld( bool pause ) {
#ifdef _XENON
	// XENON: sound can be switched off
	if ( cvarSystem->GetCVarBool( "s_DisableSound" ) ) {
		return;
	}
#endif
	if ( guiActive && ( guiActive == guiMainMenu || guiActive == guiIntro || guiActive == guiLoading || ( guiActive == guiMsg && !mapSpawned ) ) ) {
		soundSystem->SetPlayingSoundWorld( menuSoundWorld );
	} else if ( insideExecuteMapChange ) {
		soundSystem->SetPlayingSoundWorld( menuSoundWorld );
	} else {
		soundSystem->SetPlayingSoundWorld( sw );
	}
	// HUMANHEAD: pause or resume the playing world
	if ( soundSystem->GetPlayingSoundWorld() ) {
		if ( pause && !( com_editors & EDITOR_SOUND ) ) {
			if ( !soundSystem->GetPlayingSoundWorld()->IsPaused() ) {
				soundSystem->GetPlayingSoundWorld()->Pause();
			}
		} else {
			if ( soundSystem->GetPlayingSoundWorld()->IsPaused() ) {
				soundSystem->GetPlayingSoundWorld()->UnPause();
			}
		}
	}
	// HUMANHEAD END
}

/*
===============
idSessionLocal::TimeHitch

this is used by the sound system when an OnDemand sound is loaded, so the game action
doesn't advance and get things out of sync
===============
*/
void idSessionLocal::TimeHitch( int msec ) {
	timeHitch += msec;
}

/*
=================
idSessionLocal::ReadCDKey
=================
*/
void idSessionLocal::ReadCDKey( void ) {
#ifdef _XENON
	cdkey_state = CDKEY_OK;
#else
	idStr filename;
	idFile *f;
	char buffer[32];

	cdkey_state = CDKEY_UNKNOWN;

	filename = "../" BASE_GAMEDIR "/" CDKEY_FILE;
	f = fileSystem->OpenExplicitFileRead( fileSystem->RelativePathToOSPath( filename, "fs_savepath" ) );
	if ( !f ) {
		common->Printf( "Couldn't read %s.\n", filename.c_str() );
		cdkey[ 0 ] = '\0';
	} else {
		memset( buffer, 0, sizeof(buffer) );
		f->Read( buffer, CDKEY_BUF_LEN - 1 );
		fileSystem->CloseFile( f );
		idStr::Copynz( cdkey, buffer, CDKEY_BUF_LEN );
	}

#ifdef HUMANHEAD_XP	// HUMANHEAD: no xpkey file in the Mac binary
	xpkey_state = CDKEY_UNKNOWN;

	filename = "../" BASE_GAMEDIR "/" XPKEY_FILE;
	f = fileSystem->OpenExplicitFileRead( fileSystem->RelativePathToOSPath( filename, "fs_savepath" ) );
	if ( !f ) {
		common->Printf( "Couldn't read %s.\n", filename.c_str() );
		xpkey[ 0 ] = '\0';
	} else {
		memset( buffer, 0, sizeof(buffer) );
		f->Read( buffer, CDKEY_BUF_LEN - 1 );
		fileSystem->CloseFile( f );
		idStr::Copynz( xpkey, buffer, CDKEY_BUF_LEN );
	}
#endif
#endif
}

/*
================
idSessionLocal::WriteCDKey
================
*/
void idSessionLocal::WriteCDKey( void ) {
#ifndef _XENON		// XENON: 0x82807918, an empty function
	idStr filename;
	idFile *f;
	const char *OSPath;

	filename = "../" BASE_GAMEDIR "/" CDKEY_FILE;
	// OpenFileWrite advertises creating directories to the path if needed, but that won't work with a '..' in the path
	// occasionally on windows, but mostly on Linux and OSX, the fs_savepath/base may not exist in full
	OSPath = fileSystem->BuildOSPath( cvarSystem->GetCVarString( "fs_savepath" ), BASE_GAMEDIR, CDKEY_FILE );
	fileSystem->CreateOSPath( OSPath );
	f = fileSystem->OpenFileWrite( filename );
	if ( !f ) {
		common->Printf( "Couldn't write %s.\n", filename.c_str() );
		return;
	}
	f->Printf( "%s%s", cdkey, CDKEY_TEXT );
	fileSystem->CloseFile( f );

#ifdef HUMANHEAD_XP	// HUMANHEAD: no xpkey file in the Mac binary
	filename = "../" BASE_GAMEDIR "/" XPKEY_FILE;
	f = fileSystem->OpenFileWrite( filename );
	if ( !f ) {
		common->Printf( "Couldn't write %s.\n", filename.c_str() );
		return;
	}
	f->Printf( "%s%s", xpkey, CDKEY_TEXT );
	fileSystem->CloseFile( f );
#endif
#endif
}


/*
===============
idSessionLocal::ClearKey
===============
*/
void idSessionLocal::ClearCDKey( bool valid[ 2 ] ) {
	if ( !valid[ 0 ] ) {
		memset( cdkey, 0, CDKEY_BUF_LEN );
		cdkey_state = CDKEY_UNKNOWN;
	} else if ( cdkey_state == CDKEY_CHECKING ) {
		// if a key was in checking and not explicitely asked for clearing, put it back to ok
		cdkey_state = CDKEY_OK;
	}
#ifdef HUMANHEAD_XP	// HUMANHEAD: no expansion key in Prey
	if ( !valid[ 1 ] ) {
		memset( xpkey, 0, CDKEY_BUF_LEN );
		xpkey_state = CDKEY_UNKNOWN;
	} else if ( xpkey_state == CDKEY_CHECKING ) {
		xpkey_state = CDKEY_OK;
	}
#endif
	WriteCDKey( );
}

/*
================
idSessionLocal::GetCDKey
================
*/
const char *idSessionLocal::GetCDKey( bool xp ) {
	// HUMANHEAD: Prey has no expansion key
	return cdkey;
}

/*
===============
idSessionLocal::EmitClientAuth
HUMANHEAD: written from the Mac binary
===============
*/
#ifndef _XENON
void idSessionLocal::EmitClientAuth( void ) {
	idAsyncNetwork::client.SendClientAuth();
	authEmitTimeout = Sys_Milliseconds() + CDKEY_AUTH_TIMEOUT;
}
#endif

// digits to letters table
#define CDKEY_DIGITS "TWSBJCGD7PA23RLH"

#ifdef _XENON
#endif


/*
===============
idSessionLocal::EmitGameAuth
we toggled some key state to CDKEY_CHECKING. send a standalone auth packet to validate
===============
*/
void idSessionLocal::EmitGameAuth( void ) {
	// make sure the auth reply is empty, we use it to indicate an auth reply
	authMsg.Empty();
#ifdef _XENON
	authEmitTimeout = Sys_Milliseconds() + CDKEY_AUTH_TIMEOUT;	// XENON: no keys to check
	common->DPrintf( "authing with the master..\n" );
#else
	if ( idAsyncNetwork::client.SendAuthCheck( cdkey_state == CDKEY_CHECKING ? cdkey : NULL,
#ifdef HUMANHEAD_XP
		xpkey_state == CDKEY_CHECKING ? xpkey : NULL
#else
		NULL	// HUMANHEAD: no expansion key in Prey
#endif
		) ) {		
		authEmitTimeout = Sys_Milliseconds() + CDKEY_AUTH_TIMEOUT;
		common->DPrintf( "authing with the master..\n" );
	} else {
		// net is not available
		common->DPrintf( "sendAuthCheck failed\n" );
		if ( cdkey_state == CDKEY_CHECKING ) {
			cdkey_state = CDKEY_OK;
		}
#ifdef HUMANHEAD_XP	// HUMANHEAD: no expansion key in Prey
		if ( xpkey_state == CDKEY_CHECKING ) {
			xpkey_state = CDKEY_OK;
		}
#endif
	}	
#endif
}

/*
================
idSessionLocal::CheckKey
the function will only modify keys to _OK or _CHECKING if the offline checks are passed
if the function returns false, the offline checks failed, and offline_valid holds which keys are bad
================
*/
bool idSessionLocal::CheckKey( const char *key, bool netConnect, bool offline_valid[ 2 ] ) {
	char lkey[ 2 ][ CDKEY_BUF_LEN ];
	char l_chk[ 2 ][ 3 ];
	char s_chk[ 3 ];
	int imax,i_key;
	unsigned int checksum, chk8;
	bool edited_key[ 2 ];

	// make sure have a right input string
	assert( strlen( key ) == ( CDKEY_BUF_LEN - 1 ) * 2 + 4 + 3 + 4 );

	edited_key[ 0 ] = ( key[0] == '1' );
	idStr::Copynz( lkey[0], key + 2, CDKEY_BUF_LEN );
	idStr::ToUpper( lkey[0] );
	idStr::Copynz( l_chk[0], key + CDKEY_BUF_LEN + 2, 3 );
	idStr::ToUpper( l_chk[0] );
	edited_key[ 1 ] = ( key[ CDKEY_BUF_LEN + 2 + 3 ] == '1' );
	idStr::Copynz( lkey[1], key + CDKEY_BUF_LEN + 7, CDKEY_BUF_LEN );
	idStr::ToUpper( lkey[1] );
	idStr::Copynz( l_chk[1], key + CDKEY_BUF_LEN * 2 + 7, 3 );
	idStr::ToUpper( l_chk[1] );

#ifdef HUMANHEAD_XP	// HUMANHEAD: no expansion key in Prey
	if ( fileSystem->HasD3XP() ) {
		imax = 2;
	} else {
		imax = 1;
	}
#else
	imax = 1;
#endif
	offline_valid[ 0 ] = offline_valid[ 1 ] = true;
	for( i_key = 0; i_key < imax; i_key++ ) {
		// check that the characters are from the valid set
		int i;
		for ( i = 0; i < CDKEY_BUF_LEN - 1; i++ ) {
			if ( !strchr( CDKEY_DIGITS, lkey[i_key][i] ) ) {
				offline_valid[ i_key ] = false;
				continue;
			}
		}

		if ( edited_key[ i_key ] ) {
			// verify the checksum for edited keys only
			checksum = CRC32_BlockChecksum( lkey[i_key], CDKEY_BUF_LEN - 1 );
			chk8 = ( checksum & 0xff ) ^ ( ( ( checksum & 0xff00 ) >> 8 ) ^ ( ( ( checksum & 0xff0000 ) >> 16 ) ^ ( ( checksum & 0xff000000 ) >> 24 ) ) );
			idStr::snPrintf( s_chk, 3, "%02X", chk8 );
			if ( idStr::Icmp( l_chk[i_key], s_chk ) != 0 ) {
				offline_valid[ i_key ] = false;
				continue;
			}
		}
	}
	
	if ( !offline_valid[ 0 ] || !offline_valid[1] ) {
		return false;
	}

	// offline checks passed, we'll return true and optionally emit key check requests
	// the function should only modify the key states if the offline checks passed successfully

	// set the keys, don't send a game auth if we are net connecting
	idStr::Copynz( cdkey, lkey[0], CDKEY_BUF_LEN );
	netConnect ? cdkey_state = CDKEY_OK : cdkey_state = CDKEY_CHECKING;
#ifdef HUMANHEAD_XP	// HUMANHEAD: no expansion key in Prey
	if ( fileSystem->HasD3XP() ) {
		idStr::Copynz( xpkey, lkey[1], CDKEY_BUF_LEN );
		netConnect ? xpkey_state = CDKEY_OK : xpkey_state = CDKEY_CHECKING;
	} else {
		xpkey_state = CDKEY_NA;
	}
#endif
	if ( !netConnect ) {
		EmitGameAuth();
	}
	SetCDKeyGuiVars();

	return true;
}

/*
===============
idSessionLocal::CDKeysAreValid
checking that the key is present and uses only valid characters
if d3xp is installed, check for a valid xpkey as well
emit an auth packet to the master if possible and needed
===============
*/
bool idSessionLocal::CDKeysAreValid( bool strict ) {
	int i;
	bool emitAuth = false;

	if ( cdkey_state == CDKEY_UNKNOWN ) {
		if ( strlen( cdkey ) != CDKEY_BUF_LEN - 1 ) {
			cdkey_state = CDKEY_INVALID;
		} else {
			for ( i = 0; i < CDKEY_BUF_LEN-1; i++ ) {
				if ( !strchr( CDKEY_DIGITS, cdkey[i] ) ) {
					cdkey_state = CDKEY_INVALID;
					break;
				}
			}
		}		
		if ( cdkey_state == CDKEY_UNKNOWN ) {
			cdkey_state = CDKEY_CHECKING;
			emitAuth = true;
		}
	}
#ifdef HUMANHEAD_XP	// HUMANHEAD: no expansion key in Prey
	if ( xpkey_state == CDKEY_UNKNOWN ) {
		if ( fileSystem->HasD3XP() ) {
			if ( strlen( xpkey ) != CDKEY_BUF_LEN -1 ) {
				xpkey_state = CDKEY_INVALID;
			} else {
				for ( i = 0; i < CDKEY_BUF_LEN-1; i++ ) {
					if ( !strchr( CDKEY_DIGITS, xpkey[i] ) ) {
						xpkey_state = CDKEY_INVALID;
					}
				}
			}
			if ( xpkey_state == CDKEY_UNKNOWN ) {
				xpkey_state = CDKEY_CHECKING;
				emitAuth = true;
			}
		} else {
			xpkey_state = CDKEY_NA;
		}
	}
#endif
	if ( emitAuth ) {
		EmitGameAuth();
	}
	// make sure to keep the mainmenu gui up to date in case we made state changes
	SetCDKeyGuiVars();
#ifdef HUMANHEAD_XP
	if ( strict ) {
		return cdkey_state == CDKEY_OK && ( xpkey_state == CDKEY_OK || xpkey_state == CDKEY_NA );
	} else {
		return ( cdkey_state == CDKEY_OK || cdkey_state == CDKEY_CHECKING ) && ( xpkey_state == CDKEY_OK || xpkey_state == CDKEY_CHECKING || xpkey_state == CDKEY_NA );
	}
#else	// HUMANHEAD: no expansion key in Prey
	if ( strict ) {
		return cdkey_state == CDKEY_OK;
	} else {
		return cdkey_state == CDKEY_OK || cdkey_state == CDKEY_CHECKING;
	}
#endif
}

/*
===============
idSessionLocal::WaitingForGameAuth
===============
*/
bool idSessionLocal::WaitingForGameAuth( void ) {
	return authEmitTimeout != 0;
}

/*
===============
idSessionLocal::CDKeysAuthReply
===============
*/
void idSessionLocal::CDKeysAuthReply( bool valid, const char *auth_msg ) {
	assert( authEmitTimeout > 0 );
	if ( authWaitBox ) {
		// close the wait box
		StopBox();
		authWaitBox = false;
	}
	if ( !valid ) {
		common->DPrintf( "auth key is invalid\n" );
		authMsg = auth_msg;
		if ( cdkey_state == CDKEY_CHECKING ) {
			cdkey_state = CDKEY_INVALID;
		}
#ifdef HUMANHEAD_XP	// HUMANHEAD: no expansion key in Prey
		if ( xpkey_state == CDKEY_CHECKING ) {
			xpkey_state = CDKEY_INVALID;
		}
#endif
	} else {
		common->DPrintf( "client is authed in\n" );
		if ( cdkey_state == CDKEY_CHECKING ) {
			cdkey_state = CDKEY_OK;
		}
#ifdef HUMANHEAD_XP	// HUMANHEAD: no expansion key in Prey
		if ( xpkey_state == CDKEY_CHECKING ) {
			xpkey_state = CDKEY_OK;
		}
#endif
	}
	authEmitTimeout = 0;
	SetCDKeyGuiVars();
}

/*
===============
idSessionLocal::HandleHelpMenuCommands
HUMANHEAD: written from the Mac binary; same command forms as HandleMainMenuCommands
===============
*/
void idSessionLocal::HandleHelpMenuCommands( const char *menuCommand ) {
	idCmdArgs args;

	args.TokenizeString( menuCommand, false );

	for( int icmd = 0; icmd < args.Argc(); ) {
		const char *cmd = args.Argv( icmd++ );

		if ( !idStr::Icmp( cmd, "bind" ) ) {
			if ( args.Argc() - icmd >= 2 ) {
				int key = atoi( args.Argv( icmd++ ) );
				idStr bind = args.Argv( icmd++ );
				if ( idKeyInput::NumBinds( bind ) >= 2 && !idKeyInput::KeyIsBoundTo( key, bind ) ) {
					idKeyInput::UnbindBinding( bind );
				}
				idKeyInput::SetBinding( key, bind );
				guiHelp->SetKeyBindingNames();
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "clearBind" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idKeyInput::UnbindBinding( args.Argv( icmd++ ) );
				guiHelp->SetKeyBindingNames();
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "play" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv( icmd++ );
				int channel = 1;
				if ( snd.Length() == 1 ) {
					channel = atoi( snd );
					snd = args.Argv( icmd++ );
				}
				menuSoundWorld->PlayShaderDirectly( snd, channel );
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "close" ) ) {
			if ( guiActive ) {
				sysEvent_t  ev;
				ev.evType = SE_NONE;
				guiActive->HandleEvent( &ev, com_frameTime );
				guiActive->Activate( false, com_frameTime );
				SetHelp( false );
			}
			continue;
		}
	}
}

/*
===============
idSessionLocal::SetHelp
HUMANHEAD: written from the Mac binary
===============
*/
void idSessionLocal::SetHelp( bool help ) {
	if ( help ) {
		SetGUI( guiHelp, NULL );
		guiHelp->SetKeyBindingNames();

		idStr lang = cvarSystem->GetCVarString( "sys_lang" );
		const char *languages[] = { "english", "spanish", "italian", "german", "french", "russian", "polish", "korean", "japanese", "chinese", NULL };
		int language = -1;
		for ( int i = 0; languages[i]; i++ ) {
			if ( !idStr::Icmp( lang, languages[i] ) ) {
				language = i;
			}
		}
		guiHelp->SetStateInt( "language", language );

		if ( sw && !sw->IsPaused() ) {
			sw->Pause();
		}
	} else {
		SetGUI( NULL, NULL );
		if ( sw && sw->IsPaused() ) {
			sw->UnPause();
		}
	}
}

/*
===============
idSessionLocal::ToggleHelp
HUMANHEAD: written from the Mac binary
===============
*/
void idSessionLocal::ToggleHelp( void ) {
	if ( guiHelp ) {
		if ( !guiActive ) {
			SetHelp( true );
		} else if ( guiActive == guiHelp ) {
			SetHelp( false );
		}
	}
}


/*
===============
idSessionLocal::SaveGUI
HUMANHEAD: written from the Mac binary. Shows guis/save.gui for 'time' msec.
===============
*/
void idSessionLocal::SaveGUI( int time ) {
	if ( guiSave ) {
		guiSave->SetStateInt( "messagetype", 1 );
		guiSave->Redraw( com_frameTime );
		saveGuiEndTime = time + com_frameTime;
	}
}


/*
===============
idSessionLocal::ClearSaveGui
HUMANHEAD: written from the Mac binary
===============
*/
void idSessionLocal::ClearSaveGui( void ) {
	saveGuiEndTime = 0;
	guiSave->SetStateInt( "messagetype", 0 );
}


/*
===============
idSessionLocal::LoadGUI
HUMANHEAD: written from the Mac binary
===============
*/
void idSessionLocal::LoadGUI( const char *saveKey, const char *keyMaterial, bool keyWide, int time ) {
	if ( guiSave ) {
		guiSave->SetStateInt( "messagetype", 2 );
		guiSave->SetStateString( "saveKey", saveKey ? saveKey : "" );
		guiSave->SetStateString( "keyMaterial", keyMaterial ? keyMaterial : "" );
		guiSave->SetStateBool( "keywide", keyWide );
		guiSave->Redraw( com_frameTime );
		saveGuiEndTime = time + com_frameTime;
	}
}

/*
===============
idSessionLocal::GetCurrentQuickSave
HUMANHEAD: written from the Mac binary. Returns the quick save slot to write next:
the first missing one, else the oldest.
===============
*/
idStr idSessionLocal::GetCurrentQuickSave( void ) {
	idStr name;
	idStr path;
	idStr oldest;
	ID_TIME_T oldestTime = 0xffffffff;

	for ( int i = 0; i < 5; i++ ) {
		name = common->GetLanguageDict()->GetString( va( "#str_%d", 41045 + i ) );
		path = name;
		ScrubSaveGameFileName( path );
		path.SetFileExtension( "save" );
		path = "savegames/" + path;

		ID_TIME_T timeStamp;
		int length = fileSystem->ReadFile( path, NULL, &timeStamp );
		if ( length == -1 ) {
			return name;
		}
		if ( timeStamp < oldestTime ) {
			oldestTime = timeStamp;
			oldest = name;
		}
	}
	return oldest;
}

/*
===============
idSessionLocal::GetLastQuickSave
HUMANHEAD: written from the Mac binary. Returns the newest quick save.
===============
*/
idStr idSessionLocal::GetLastQuickSave( void ) {
	idStr name;
	idStr path;
	idStr newest;
	ID_TIME_T newestTime = 0;

	for ( int i = 0; i < 5; i++ ) {
		name = common->GetLanguageDict()->GetString( va( "#str_%d", 41045 + i ) );
		path = name;
		ScrubSaveGameFileName( path );
		path.SetFileExtension( "save" );
		path = "savegames/" + path;

		ID_TIME_T timeStamp;
		if ( fileSystem->ReadFile( path, NULL, &timeStamp ) != -1 ) {
			if ( timeStamp > newestTime ) {
				newestTime = timeStamp;
				newest = name;
			}
		}
	}
	return newest;
}

/*
===============
idSessionLocal::GetLastSave
HUMANHEAD: written from the Mac binary. Returns the newest save game.
===============
*/
idStr idSessionLocal::GetLastSave( void ) {
	idStr name;
	idStr path;
	idStr newest;

	ID_TIME_T newestTime = 0;
	idFileList *files = fileSystem->ListFiles( "savegames", ".save", false, false, NULL );
	if ( !files || !files->GetNumFiles() ) {
		return "";
	}
	for ( int i = 0; i < files->GetNumFiles(); i++ ) {
		name = files->GetFile( i );
		path = "savegames/" + name;

		ID_TIME_T timeStamp;
		int length = fileSystem->ReadFile( path, NULL, &timeStamp );
		if ( length == -1 ) {
			common->Warning( "GetLastSave was a given a savefile that doesn't exist:  %s\n", path.c_str() );
			continue;
		}
		if ( timeStamp > newestTime ) {
			newestTime = timeStamp;
			newest = name;
		}
	}
	return newest;
}

/*
================
DisplayE3Loading_f
HUMANHEAD: written from the Mac binary
================
*/
void DisplayE3Loading_f( const idCmdArgs &args ) {
	console->Close();
	sessLocal.guiLoading = uiManager->FindGui( "guis/map/loading.gui", true, false, true );
	sessLocal.guiLoading->SetStateString( "demo", "Loading Demo" );
	sessLocal.SetGUI( sessLocal.guiLoading, NULL );
	sessLocal.insideExecuteMapChange = true;
	sessLocal.UpdateScreen();
	sessLocal.insideExecuteMapChange = false;
}

/*
================
ResetE3Demos_f
HUMANHEAD: written from the Mac binary
================
*/
void ResetE3Demos_f( const idCmdArgs &args ) {
	e3_demoIndex.SetInteger( 0 );
	e3_rdFadeScreen = 0.0f;
}

/*
===============
idSessionLocal::GetCurrentMapName
===============
*/
const char *idSessionLocal::GetCurrentMapName() {
	return currentMapName.c_str();
}

/*
===============
idSessionLocal::GetSaveGameVersion
===============
*/
int idSessionLocal::GetSaveGameVersion( void ) {
	return savegameVersion;
}

/*
===============
idSessionLocal::GetAuthMsg
===============
*/
const char *idSessionLocal::GetAuthMsg( void ) {
	return authMsg.c_str();
}


/*
===============================================================================

	Venom's saved games and leaderboards; see vxSaveGame.h. Retail has them, the player list and the classes below
	in this file: their functions stand between idSessionLocal's by call depth. Names are UNVERIFIED.

===============================================================================
*/


static const DWORD		profileSettingIds[] = { XPROFILE_TITLE_SPECIFIC1 };
DWORD					selectorCookie = 1;		// 0x82994AC8

DWORD					xenonProfileSize;			// 0x829D4DC0
static XUID				statsXuids[VX_LEADERBOARD_ROWS + 1];
XUSER_READ_PROFILE_SETTING_RESULT *	xenonProfileResult;	// 0x829D4D64
XOVERLAPPED				xenonProfileOverlapped;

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
vxSaveGame::SelectAutosaveDevice
=================
*/
void vxSaveGame::SelectAutosaveDevice( int unused ) {
	ULARGE_INTEGER	size;

	memset( &overlapped, 0, sizeof( overlapped ) );
	size.HighPart = 0;
	size.LowPart = VX_SAVE_SIZE;
	ACTIVE_CONTROLLER();
	XShowDeviceSelectorUI( controller, XCONTENTTYPE_SAVEDGAME, XCONTENTFLAG_FORCE_SHOW_UI, size, &autosaveDevice, &overlapped );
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
		ACTIVE_CONTROLLER();
		memset( &overlapped, 0, sizeof( overlapped ) );
		XContentCreateEx( controller, "save", &data, XCONTENTFLAG_CREATEALWAYS | XCONTENTFLAG_NOPROFILE_TRANSFER, NULL, NULL, 0, contentSize, &overlapped );
		state = 1;
	}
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
vxSaveGame::SelectDevice
=================
*/
void vxSaveGame::SelectDevice( void ) {
	DWORD			result;

	XGetOverlappedResult( &overlapped, &result, FALSE );
	memset( &overlapped, 0, sizeof( overlapped ) );
	ULARGE_INTEGER	size = { 0 };
	overlapped.dwCompletionContext = selectorCookie++;
	ACTIVE_CONTROLLER();
	XShowDeviceSelectorUI( controller, XCONTENTTYPE_SAVEDGAME, XCONTENTFLAG_FORCE_SHOW_UI, size, &device, &overlapped );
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
vxSaveGame::StartEnumerateDevice

Lists the saves on the chosen device
=================
*/
void vxSaveGame::StartEnumerateDevice( void ) {
	DWORD	size;

	numContent = 0;
	ACTIVE_CONTROLLER();
	memset( &overlapped, 0, sizeof( overlapped ) );
	XContentCreateEnumerator( controller, device, XCONTENTTYPE_SAVEDGAME, 0, VX_MAX_SAVE_CONTENT, &size, &enumerator );
	XEnumerate( enumerator, content, sizeof( content ), NULL, &overlapped );
	enumerating = 1;
	state = 0;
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
	ACTIVE_CONTROLLER();
	memset( &overlapped, 0, sizeof( overlapped ) );
	XContentCreateEnumerator( controller, XCONTENTDEVICE_ANY, XCONTENTTYPE_SAVEDGAME, 0, VX_MAX_SAVE_CONTENT, &bufferSize, &enumerator );
	XEnumerate( enumerator, content, sizeof( content ), NULL, &overlapped );
	numContent = 0;
	enumerating = 1;
	state = 0;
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
	ACTIVE_CONTROLLER();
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
				} else {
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
				}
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
vxSaveGame::StartNewest
=================
*/
void vxSaveGame::StartNewest( int unused ) {
	if ( numContent == 0 ) {
		return;
	}
	ACTIVE_CONTROLLER();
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
vxSaveGame::PollNewest

Opens each save in turn and compares the file times
=================
*/
int vxSaveGame::PollNewest( int unused ) {
	DWORD		result;
	FILETIME	time;

	ACTIVE_CONTROLLER();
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
================
vxSaveGame::SetUnknown3C11
================
*/
void vxSaveGame::SetUnknown3C11( bool value ) {
	unknown3C11 = value;
}

/*
=================
vxSaveGame::StartReadProfile
=================
*/
int vxSaveGame::StartReadProfile( void ) {
	ACTIVE_CONTROLLER();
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
vxSaveGame::PollReadProfile

False if there is nothing stored
=================
*/
int vxSaveGame::PollReadProfile( void *dest, int size, int *done ) {
	DWORD	result;
	ACTIVE_CONTROLLER();		// not used here, see above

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
	ACTIVE_CONTROLLER();
	memset( &xenonSaveGame.overlapped, 0, sizeof( xenonSaveGame.overlapped ) );
	XContentCreateEx( controller, "save", &data, XCONTENTFLAG_CREATEALWAYS | XCONTENTFLAG_NOPROFILE_TRANSFER, NULL, NULL, 0, contentSize, &xenonSaveGame.overlapped );
	xenonSaveGame.state = 1;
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
vxSaveGame::UseLoadDevice
================
*/
int vxSaveGame::UseLoadDevice( void ) {
	device = loadDevice;
	return !DeviceRemoved();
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
vxSaveGame::StartLoad
=================
*/
void vxSaveGame::StartLoad( int slot ) {
	memset( &xenonSaveGame.overlapped, 0, sizeof( xenonSaveGame.overlapped ) );
	ACTIVE_CONTROLLER();
	XCONTENT_DATA *data = &xenonSaveGame.content[slot];
	if ( wcscmp( data->szDisplayName, L"damaged" ) ) {
		XContentCreate( controller, "load", data, XCONTENTFLAG_OPENEXISTING, NULL, NULL, &xenonSaveGame.overlapped );
		xenonSaveGame.loadDevice = data->DeviceID;
	}
	xenonSaveGame.state = 1;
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
			ACTIVE_CONTROLLER();
			XContentGetCreator( controller, &content[slot], isCreator, NULL, &overlapped );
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
	ACTIVE_CONTROLLER();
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
vxSaveGame::PollLeaderboard
=================
*/
int vxSaveGame::PollLeaderboard( void ) {
	if ( state == 0 ) {
		DWORD count;
		if ( XHasOverlappedIoCompleted( &overlapped ) && GetTickCount() > statsTime + 500 ) {
			DWORD result = XGetOverlappedResult( &overlapped, &count, FALSE );
			if ( result != ERROR_SUCCESS ) {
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
			ACTIVE_CONTROLLER();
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
		}
		return -1;
	}

	if ( state == 1 ) {
		if ( XHasOverlappedIoCompleted( &overlapped ) ) {
			DWORD count;
			DWORD result = XGetOverlappedResult( &overlapped, &count, FALSE );
			if ( result != ERROR_SUCCESS ) {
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
			DWORD result = XGetOverlappedResult( &overlapped, &count, FALSE );
			if ( result != ERROR_SUCCESS ) {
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
			ACTIVE_CONTROLLER();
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
			DWORD result = XGetOverlappedResult( &overlapped, &count, FALSE );
			if ( result != ERROR_SUCCESS ) {
				delete[] (byte *)stats;
				state = 99;
				return -1;
			}
			totalRows = stats->pViews[0].dwTotalViewRows;
			result = XGetOverlappedResult( &overlapped, &count, FALSE );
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
			ACTIVE_CONTROLLER();
			XUserGetXUID( controller, &statsXuids[0] );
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
			ACTIVE_CONTROLLER();
			XUserGetXUID( controller, &xuid );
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
vxSaveGame::ShowGamerCard
=================
*/
void vxSaveGame::ShowGamerCard( int row ) {
	ACTIVE_CONTROLLER();
	XShowGamerCardUI( controller, rows[row].xuid );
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

#ifdef _XENON
/*
================
vxLoadScreens::Load

Reads the list of loading screens. A line is one of
	MAP <index> <name>
	SECTION <title>
	IMAGE <image>
	RANGE <first map> <last map>
	ENTRY <text>
where the last three belong to the section above them.
================
*/
void vxLoadScreens::Load( const char *fileName ) {
	idFile *file = fileSystem->OpenFileRead( fileName );
	char line[256];
	int read;

	numMaps = 0;
	numScreens = -1;
	do {
		int i;
		for ( i = 0; i < 256; i++ ) {
			read = file->ReadChar( line[i] );
			// end of the file or of the line
			if ( !read ) {
				line[i] = '\0';
			} else if ( line[i] == '\n' || line[i] == '\r' ) {
				line[i] = '\0';
			}
			if ( !line[i] ) {
				break;
			}
		}
		if ( i > 0 ) {
			idCmdArgs args;
			args.TokenizeString( line, false );
			const char *key = args.Argv( 0 );
			if ( !idStr::Icmp( key, "MAP" ) ) {
				int num = atoi( args.Argv( 1 ) );
				maps[num] = args.Argv( 2 );
				if ( numMaps < num + 1 ) {
					numMaps = num + 1;
				}
			} else if ( !idStr::Icmp( key, "SECTION" ) ) {
				numScreens++;
				screens[numScreens].numTexts = 0;
				screens[numScreens].title = args.Argv( 1 );
			} else if ( !idStr::Icmp( key, "IMAGE" ) ) {
				screens[numScreens].image = args.Argv( 1 );
			} else if ( !idStr::Icmp( key, "RANGE" ) ) {
				screens[numScreens].firstMap = atoi( args.Argv( 1 ) );
				screens[numScreens].lastMap = atoi( args.Argv( 2 ) );
			} else if ( !idStr::Icmp( key, "ENTRY" ) ) {
				screens[numScreens].texts[screens[numScreens].numTexts] = args.Argv( 1 );
				screens[numScreens].numTexts++;
			}
		}
	} while ( read );
	fileSystem->CloseFile( file );
	numScreens++;
}
#endif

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
	GetSystemTime( &time );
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

/*
===============================================================================

	Venom's match player list; see vxPlayerList.h.

===============================================================================
*/


extern idCVar		g_VenomInputControllerID;

/*
===========
vxPlayerList::AddPlayer
===========
*/
void vxPlayerList::AddPlayer( const char *name, XUID xuid, int team ) {
	names[numPlayers] = name;
	xuids[numPlayers] = xuid;
	talking[numPlayers] = 0;
	ready[numPlayers] = 0;
	unknown888[numPlayers] = 0;
	teams[numPlayers] = team;
	AddRecentPlayer( name, xuid );
	numPlayers++;
}

/*
===========
vxPlayerList::RemovePlayer

The last player takes the free place
===========
*/
void vxPlayerList::RemovePlayer( XUID xuid ) {
	char i = FindPlayer( xuid );
	if ( i != -1 ) {
		if ( i < xenonPlayerList.numPlayers - 1 ) {
			names[i] = names[xenonPlayerList.numPlayers - 1];
			xuids[i] = xuids[xenonPlayerList.numPlayers - 1];
			talking[i] = talking[xenonPlayerList.numPlayers - 1];
			ready[i] = ready[xenonPlayerList.numPlayers - 1];
			unknown888[i] = unknown888[xenonPlayerList.numPlayers - 1];
			teams[i] = teams[xenonPlayerList.numPlayers - 1];
		}
		xenonPlayerList.numPlayers--;
	}
}

/*
===========
vxPlayerList::SetScoreboardOrder
===========
*/
void vxPlayerList::SetScoreboardOrder( int teamGame ) {
	int order[VX_MAX_PLAYERS];
	int i, j, n;
	int count = 0;

	for ( i = 0; i < numPlayers; i++ ) {
		displayNames[i] = names[i];
	}

	if ( teamGame ) {
		int winner = teamScores[0] > teamScores[1];

		rows[0] = VX_ROW_TEAM1 + ( winner == 0 );
		n = 1;
		for ( i = 0; i < numPlayers; i++ ) {
			if ( teams[i] == winner && scores[i] != VX_SCORE_NONE ) {
				order[count++] = i;
			}
		}
		for ( i = 0; i < count - 1; i++ ) {
			for ( j = i + 1; j < count; j++ ) {
				if ( scores[order[i]] < scores[order[j]] || ( scores[order[i]] == scores[order[j]] && deaths[order[i]] > deaths[order[j]] ) ) {
					int swap = order[i];
					order[i] = order[j];
					order[j] = swap;
				}
			}
		}
		for ( i = 0; i < count; i++ ) {
			n++;
			rows[i + 1] = order[i];
			displayXuids[i + 1] = xuids[order[i]];
		}
		rows[n] = VX_ROW_SPACE;
		rows[n + 1] = VX_ROW_TEAM1 + ( winner != 0 );
		n += 2;
		count = 0;
		for ( i = 0; i < numPlayers; i++ ) {
			if ( teams[i] != winner && scores[i] != VX_SCORE_NONE ) {
				order[count++] = i;
			}
		}
		for ( i = 0; i < count - 1; i++ ) {
			for ( j = i + 1; j < count; j++ ) {
				if ( scores[order[i]] < scores[order[j]] || ( scores[order[i]] == scores[order[j]] && deaths[order[i]] > deaths[order[j]] ) ) {
					int swap = order[i];
					order[i] = order[j];
					order[j] = swap;
				}
			}
		}
		for ( i = 0; i < count; i++ ) {
			rows[n] = order[i];
			displayXuids[n] = xuids[order[i]];
			n++;
		}
		numRows = n;
	} else {
		for ( i = 0; i < numPlayers; i++ ) {
			if ( scores[i] != VX_SCORE_NONE ) {
				order[count++] = i;
			}
		}
		for ( i = 0; i < count - 1; i++ ) {
			for ( j = i + 1; j < count; j++ ) {
				if ( scores[order[i]] < scores[order[j]] || ( scores[order[i]] == scores[order[j]] && deaths[order[i]] > deaths[order[j]] ) ) {
					int swap = order[i];
					order[i] = order[j];
					order[j] = swap;
				}
			}
		}
		for ( i = 0; i < count; i++ ) {
			rows[i] = order[i];
			displayXuids[i] = xuids[order[i]];
		}
		numRows = count;
	}
}

/*
===========
vxPlayerList::AddFeedbackPlayer
===========
*/
void vxPlayerList::AddFeedbackPlayer( const char *name, XUID xuid ) {
	for ( int i = 0; i < numFeedback; i++ ) {
		if ( !idStr::Icmp( name, feedbackNames[i] ) ) {
			return;
		}
	}
	if ( numFeedback < VX_MAX_FEEDBACK ) {
		feedbackNames[numFeedback] = name;
		feedbackXuids[numFeedback] = xuid;
		numFeedback++;
	} else {
		common->Error( "Feedback entry table limit exceeded - was ResetFeedbackList not called?\n" );
	}
}


/*
===========
vxPlayerList::ListFeedback

The players of the last match, then recent ones. Retail hands va the idStr itself instead of
its text.
===========
*/
void vxPlayerList::ListFeedback( idListGUI *list ) {
	for ( int i = 0; numFeedback < VX_MAX_FEEDBACK - 1 && i < numRecent; i++ ) {
		AddFeedbackPlayer( recentNames[i], recentXuids[i] );
	}
	for ( int i = 0; i < numFeedback; i++ ) {
		list->Add( i, va( "%s\t", feedbackNames[i] ) );
	}
}

/*
===========
vxPlayerList::AddRecentPlayer
===========
*/
void vxPlayerList::AddRecentPlayer( const char *name, XUID xuid ) {
	int i;

	for ( i = 0; i < numFeedback; i++ ) {
		if ( !idStr::Icmp( name, feedbackNames[i] ) ) {
			return;
		}
	}
	for ( i = 0; i < numRecent; i++ ) {
		if ( !idStr::Icmp( name, recentNames[i] ) ) {
			return;
		}
	}
	if ( numRecent == VX_MAX_FEEDBACK ) {
		// reads one entry past the end of both lists, as retail does
		for ( i = 0; i < VX_MAX_FEEDBACK; i++ ) {
			recentNames[i] = recentNames[i + 1];
			recentXuids[i] = recentXuids[i + 1];
		}
		numRecent--;
	}
	recentNames[numRecent] = name;
	recentXuids[numRecent] = xuid;
	numRecent++;
}

/*
===========
vxPlayerList::FindPlayer
===========
*/
__declspec( noinline ) char vxPlayerList::FindPlayer( XUID xuid ) {	// retail keeps the calls; the source form is a guess
	for ( char i = 0; i < xenonPlayerList.numPlayers; i++ ) {
		if ( xuid == xenonPlayerList.xuids[i] ) {
			return i;
		}
	}
	return -1;
}

/*
===========
vxPlayerList::SetTalking
===========
*/
void vxPlayerList::SetTalking( XUID xuid, int isTalking ) {
	char i = xenonPlayerList.FindPlayer( xuid );
	if ( i != -1 && isTalking ) {
		xenonPlayerList.talking[i] = 1;
	}
}

/*
===========
vxPlayerList::CheckTalking
===========
*/
BOOL vxPlayerList::CheckTalking( XUID xuid ) {
	char i = FindPlayer( xuid );
	if ( i != -1 ) {
		if ( talking[i] > 0 ) {
			talking[i]--;
			return TRUE;
		}
	}
	return FALSE;
}

/*
===========
vxPlayerList::SetReady
===========
*/
void vxPlayerList::SetReady( XUID xuid, int isReady ) {
	char i = FindPlayer( xuid );
	if ( i != -1 ) {
		ready[i] = isReady;
	}
}

/*
===========
vxPlayerList::CheckTalking
===========
*/
BOOL vxPlayerList::CheckTalking( char player ) {
	if ( talking[player] > 0 ) {
		talking[player]--;
		return TRUE;
	}
	return FALSE;
}

/*
===========
vxPlayerList::ShowFeedbackReview
===========
*/
void vxPlayerList::ShowFeedbackReview( int row ) {
	int controller = g_VenomInputControllerID.GetInteger();
	if ( controller == -1 ) {
		controller = 0;
	}
	XShowPlayerReviewUI( controller, feedbackXuids[row] );
}

/*
===========
vxPlayerList::ShowFeedbackGamerCard
===========
*/
void vxPlayerList::ShowFeedbackGamerCard( int row ) {
	int controller = g_VenomInputControllerID.GetInteger();
	if ( controller == -1 ) {
		controller = 0;
	}
	XShowGamerCardUI( controller, feedbackXuids[row] );
}

/*
===========
vxPlayerList::ShowDisplayGamerCard
===========
*/
void vxPlayerList::ShowDisplayGamerCard( int row ) {
	int controller = g_VenomInputControllerID.GetInteger();
	if ( controller == -1 ) {
		controller = 0;
	}
	XShowGamerCardUI( controller, displayXuids[row] );
}

/*
===========
vxPlayerList::SetScore
===========
*/
void vxPlayerList::SetScore( const char *name, int score, int numDeaths ) {
	for ( int i = 0; i < numPlayers; i++ ) {
		if ( names[i] == name ) {
			scores[i] = score;
			deaths[i] = numDeaths;
			return;
		}
	}
}

/*
===========
vxPlayerList::ShowGamerCard
===========
*/
void vxPlayerList::ShowGamerCard( int player ) {
	int controller = g_VenomInputControllerID.GetInteger();
	if ( controller == -1 ) {
		controller = 0;
	}
	XShowGamerCardUI( controller, xuids[player] );
}

/*
===========
vxPlayerList::SetScoreboardValue
===========
*/
void vxPlayerList::SetScoreboardValue( const char *name, int value ) {
	for ( int i = 0; i < numPlayers; i++ ) {
		if ( names[i] == name ) {
			scoreboardValues[i] = value;
			return;
		}
	}
}

/*
================
vxPlayerList::GetName
================
*/
const char *vxPlayerList::GetName( char player ) const {
	return names[player].c_str();
}

/*
===========
vxPlayerList::GetDisplayName
===========
*/
const char *vxPlayerList::GetDisplayName( char row ) {
	return displayNames[row].c_str();
}

/*
===========
vxPlayerList::ClearScores
===========
*/
void vxPlayerList::ClearScores( void ) {
	teamScores[1] = 0;
	teamScores[0] = 0;
	firstRow = 0;
	for ( int i = 0; i < numPlayers; i++ ) {
		scores[i] = VX_SCORE_NONE;
	}
}

/*
===========
vxPlayerList::GetScore
===========
*/
int vxPlayerList::GetScore( char player ) {
	return scores[player];
}

/*
===========
vxPlayerList::GetDeaths
===========
*/
int vxPlayerList::GetDeaths( char player ) {
	return deaths[player];
}

/*
===========
vxPlayerList::SetLobbyOrder
===========
*/
void vxPlayerList::SetLobbyOrder( int teamGame ) {
	int i, n;

	if ( teamGame ) {
		rows[0] = VX_ROW_TEAM1;
		n = 1;
		for ( i = 0; i < numPlayers; i++ ) {
			if ( teams[i] && xuids[i] == localXuid ) {
				rows[n++] = i;
				break;
			}
		}
		for ( i = 0; i < numPlayers; i++ ) {
			if ( teams[i] && xuids[i] != localXuid ) {
				rows[n++] = i;
			}
		}
		rows[n] = VX_ROW_SPACE;
		rows[n + 1] = VX_ROW_TEAM0;
		n += 2;
		for ( i = 0; i < numPlayers; i++ ) {
			if ( !teams[i] && xuids[i] == localXuid ) {
				rows[n++] = i;
				break;
			}
		}
		for ( i = 0; i < numPlayers; i++ ) {
			if ( !teams[i] && xuids[i] != localXuid ) {
				rows[n++] = i;
			}
		}
		numRows = n;
	} else {
		n = 0;
		for ( i = 0; i < numPlayers; i++ ) {
			if ( xuids[i] == localXuid ) {
				rows[n++] = i;
				break;
			}
		}
		for ( i = 0; i < numPlayers; i++ ) {
			if ( xuids[i] != localXuid ) {
				rows[n++] = i;
			}
		}
		numRows = n;
	}
}

#ifdef _XENON
/*
===============================================================================

	The signed-in users and the hosts a search found; see vxUserState.h and vxLive.h.

===============================================================================
*/


/*
===============
vxUserState::vxUserState
===============
*/
vxUserState::vxUserState( void ) {
	unknown24 = -1;
	signinChanged = 0;
	inviteAccepted = 0;
	unknown5C = 1;
	signinToggled = 0;
	signinState = 0;
	liveConnected = 1;
	liveConnectionChanged = 0;
	storageChanged = 0;
	gamertag = "";
	signinChanged = 0;
	unknown78 = false;
	for ( int i = 0; i < 6; i++ ) {
		codeButtons[i] = -2;
	}
	asyncState = 3;
	codeChapters = 0;
	codeDifficulty = 0;
	unknown70 = 1;
}

/*
===============
vxUserState::SigninChanged

Reads the active controller's sign-in state and gamertag; with notify set, a change raises the flags
===============
*/
void vxUserState::SigninChanged( BOOL notify ) {
	char name[32];

	int controller = g_VenomInputControllerID.GetInteger();
	if ( controller == -1 ) {
		controller = 0;
	}
	XUSER_SIGNIN_STATE state = XUserGetSigninState( controller );
	if ( !notify ) {
		xenonUserState.signinState = state;
		xenonUserState.signinChanged = 0;
		xenonUserState.signinToggled = 0;
	} else if ( state != xenonUserState.signinState ) {
		if ( state == eXUserSigninState_NotSignedIn || xenonUserState.signinState == eXUserSigninState_NotSignedIn ) {
			xenonUserState.signinToggled = 1;
		}
		xenonUserState.signinChanged = 1;
		xenonUserState.signinState = state;
	}
	if ( state == eXUserSigninState_NotSignedIn ) {
		xenonUserState.SetGamertag( "" );
	} else {
		XUserGetName( controller, name, sizeof( name ) );
		xenonUserState.SetGamertag( name );
	}
}

/*
===============
vxUserState::SetAsyncState
===============
*/
void vxUserState::SetAsyncState( int state, int code ) {
	xenonUserState.asyncState = state;
	if ( state == 0 ) {
		xenonUserState.asyncCode = code;
		xenonUserState.unknown8C = false;
	}
}

// 0x82994AD0: hold the left shoulder in the main menu, press five directions, then the right shoulder
int xenonButtonCodes[3][6] = {
	{ 0, 0, 2, 1, 2, -1 },		// everything
	{ 3, 2, 2, 0, 3, -1 },		// everything
	{ 2, 1, 3, 0, 1, -1 }		// all chapters
};

/*
===========
vxUserState::CodeButton

-2 starts a new code, -1 checks it.
===========
*/
void vxUserState::CodeButton( int button, idSessionLocal *session ) {
	if ( button == -2 ) {
		for ( int i = 0; i < 6; i++ ) {
			codeButtons[i] = -2;
		}
		return;
	}
	for ( int i = 0; i < 5; i++ ) {
		codeButtons[i] = codeButtons[i + 1];
	}
	codeButtons[5] = button;
	if ( button != -1 ) {
		return;
	}
	for ( int i = 0; i < 3; i++ ) {
		int j;
		for ( j = 0; j < 6; j++ ) {
			if ( codeButtons[j] != xenonButtonCodes[i][j] ) {
				break;
			}
		}
		if ( j == 6 ) {
			int accepted = 0;
			switch ( i ) {
				case 0:
					vxStats::GetInstance()->Suspend();
				case 1:
					codeDifficulty = 2;
					codeChapters = 0xFF;
					vxStats::GetInstance()->Suspend();
					accepted = 1;
					break;
				case 2:
					codeChapters = 0xFF;
					vxStats::GetInstance()->Suspend();
					accepted = 1;
					break;
			}
			if ( session ) {
				if ( accepted ) {
					session->menuSoundWorld->PlayShaderDirectly( "Venom_TalonAtk", -1 );
				} else {
					session->menuSoundWorld->PlayShaderDirectly( "Venom_Back", -1 );
				}
			}
			return;
		}
	}
}

/*
===============
vxUserState::SetLiveConnected
===============
*/
void vxUserState::SetLiveConnected( int connected ) {
	if ( liveConnected != connected ) {
		liveConnectionChanged = 1;
		liveConnected = connected;
	}
}
#endif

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
==============
xenonMenuReason_t::GetString

XENON: name UNVERIFIED
==============
*/
const char *xenonMenuReason_t::GetString( void ) {		// 0x8280C1B0
	switch ( xenonMenuReason.param ) {
		case 0:
			return common->GetLanguageDict()->GetString( "#str_16341" );
		case 1:
			return common->GetLanguageDict()->GetString( "#str_16340" );
		case 2:
			return common->GetLanguageDict()->GetString( "#str_16342" );
		case 3:
			return common->GetLanguageDict()->GetString( "#str_16346" );
		case 4:
			return common->GetLanguageDict()->GetString( "#str_16438" );
		case 5:
			return common->GetLanguageDict()->GetString( "#str_16448" );
		case 6:
			return common->GetLanguageDict()->GetString( "#str_16461" );
		case 7:
			return common->GetLanguageDict()->GetString( "#str_16462" );
	}
	return NULL;
}
