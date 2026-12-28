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

#include "Session_local.h"
#ifdef _XENON
#include "../sys/win32/win_local.h"
#include "../game/gamesys/SysCvar.h"
#include "../venom/vxGamepad.h"
#include "../venom/vxLive.h"
#include "../venom/vxPak.h"
#include "../venom/vxPlayerList.h"
#include "../venom/vxRenderDevice.h"
#include "../venom/vxStats.h"
#include "../venom/vxUserState.h"
#include "../game/Game_local.h"	// XENON: retail's initialiser table has the game header's constants here

extern int xenonPadState[10];	// Window.cpp
void Script_ClearSavedFocus( void );	// GuiScript.cpp
extern int xenonMenuButtonDelay;	// UsercmdGen.cpp
extern idCVar g_VenomInputLatched;	// Common.cpp

void ReadProfileInt( const byte *&data, int &value );
void ReadProfileFloat( const byte *&data, float &value );
void WriteProfileInt( byte *&data, int value, int &size );
void WriteProfileFloat( byte *&data, float value, int &size );
#endif

// HUMANHEAD: punkbuster client and server switches (punkbuster/pbcl.cpp, pbsv.cpp)
extern "C" {
int		isPbClEnabled( void );
int		isPbSvEnabled( void );
void	EnablePbCl( void );
void	DisablePbCl( void );
void	EnablePbSv( void );
void	DisablePbSv( void );
}

idCVar	idSessionLocal::gui_configServerRate( "gui_configServerRate", "0", CVAR_GUI | CVAR_ARCHIVE | CVAR_ROM | CVAR_INTEGER, "" );

/*
==============
WideToChar

XENON: name UNVERIFIED
==============
*/
char *WideToChar( char *dest, const WCHAR *src ) {		// 0x827F4370
	int i = -1;
	do {
		i++;
		dest[i] = (char)src[i];
	} while ( dest[i] );
	return dest;
}

/*
==============
idSessionLocal::GetActiveMenu
==============
*/
idUserInterface *idSessionLocal::GetActiveMenu( void ) {
	return guiActive;
}

/*
==============
idSessionLocal::StartMainMenu
==============
*/
#ifdef _XENON
void idSessionLocal::StartMenu( bool playIntro ) {
	if ( guiActive == guiMainMenu ) {
		return;
	}

	// pause the game sound world
	if ( sw != NULL && !sw->IsPaused() ) {
		sw->Pause();
	}

	// start playing the menu sounds
	menuSoundWorld->StopAllSounds();
	soundSystem->SetPlayingSoundWorld( menuSoundWorld );

	SetGUI( guiMainMenu, NULL );
	Script_ClearSavedFocus();
	guiMainMenu->SetStateString( "versionNumber", va( "Internal Version : %s", VX_LIVE_VERSION ) );
	guiMainMenu->SetStateBool( "tommyIsDead", game->GetPersistentPlayerInfo( 0 ).GetInt( "health" ) <= 0 || game->PlayerIsDeathwalking() );
	guiMainMenu_ScoreList->Clear();

	if ( xenonMenuReason.reason == 5 ) {
		xenonUserState.inviteAccepted = 1;
	}
	if ( xenonUserState.inviteAccepted ) {
		g_VenomInputLatched.SetBool( true );
		DWORD controller = xenonUserState.inviteController;
		g_VenomInputControllerID.SetInteger( controller );
		xenonUserState.SetInvite( 0, controller );
		xenonMenuReason.reason = 5;
		xenonMenuReason.param = 0;
	}

	switch ( xenonMenuReason.reason ) {
		case 6:
			guiMainMenu->SetStateString( "errorString", xenonMenuReason.GetString() );
			guiMainMenu->HandleNamedEvent( "handleError" );
			xenonUserState.unknown5C = 1;
			XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_PRESENCE, 0 );
			g_VenomInputLatched.SetBool( false );
			break;
		case 8:
			guiMainMenu->SetStateString( "errorString", xenonMenuReason.GetString() );
			guiMainMenu->SetStateBool( "errorBranchToMain", true );
			guiMainMenu->HandleNamedEvent( "handleDisconnect" );
			xenonUserState.unknown5C = 1;
			XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_PRESENCE, 0 );
			break;
		case 7:
			guiMainMenu->SetStateString( "errorString", xenonMenuReason.GetString() );
			guiMainMenu->SetStateBool( "lanSet", cvarSystem->GetCVarBool( "net_LANServer" ) );
			guiMainMenu->HandleNamedEvent( "handleDisconnect" );
			xenonUserState.unknown5C = 0;
			vxLive::GetInstance()->EndSession( true, false );
			break;
		case 1:
			guiMainMenu->HandleNamedEvent( "showScoreboard" );
			guiMainMenu->SetStateBool( "isHost", false );
			xenonUserState.unknown5C = 0;
			guiMainMenu->SetStateBool( "lanSet", cvarSystem->GetCVarBool( "net_LANServer" ) );
			guiMainMenu->SetStateBool( "rankedFilter", cvarSystem->GetCVarBool( "si_rankedMatch" ) );
			XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_PRESENCE, 3 );
			xenonPlayerList.ListFeedback( guiMainMenu_FeedbackList );
			break;
		case 0:
			guiMainMenu->HandleNamedEvent( "showScoreboard" );
			guiMainMenu->SetStateBool( "isHost", true );
			xenonUserState.unknown5C = 0;
			guiMainMenu->SetStateBool( "lanSet", cvarSystem->GetCVarBool( "net_LANServer" ) );
			guiMainMenu->SetStateBool( "rankedFilter", cvarSystem->GetCVarBool( "si_rankedMatch" ) );
			XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_PRESENCE, 3 );
			xenonPlayerList.ListFeedback( guiMainMenu_FeedbackList );
			break;
		case 3:
			guiMainMenu->HandleNamedEvent( "handleQuitLiveGame" );
			xenonUserState.unknown5C = 0;
			guiMainMenu->SetStateBool( "lanSet", false );
			XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_PRESENCE, 0 );
			break;
		case 4:
			guiMainMenu->HandleNamedEvent( "handleQuitSysLinkGame" );
			xenonUserState.unknown5C = 0;
			guiMainMenu->SetStateBool( "lanSet", true );
			XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_PRESENCE, 0 );
			break;
		case 5:
			guiMainMenu->HandleNamedEvent( "handleInvite" );
			xenonUserState.unknown5C = 0;
			guiMainMenu->SetStateBool( "lanSet", false );
			guiMainMenu->SetStateBool( "rankedFilter", false );
			XUserSetContext( g_VenomInputControllerID.GetInteger(), X_CONTEXT_PRESENCE, 0 );
			break;
		case 9:
			guiMainMenu->HandleNamedEvent( "showAutosaveErrorBox" );
			xenonUserState.unknown5C = 0;
			break;
		case 11:
			guiMainMenu->HandleNamedEvent( "showInviteWarningBox" );
			xenonUserState.unknown5C = 0;
			break;
		default:
			guiMainMenu->HandleNamedEvent( playIntro ? "playIntro" : "noIntro" );
			xenonUserState.unknown5C = playIntro;
			if ( playIntro ) {
				g_VenomInputLatched.SetBool( false );
			} else {
				UseMenuPad();
			}
			vxLive::GetInstance()->EndSession( true, false );
			break;
	}

	for ( int i = 0; i < 10; i++ ) {
		xenonPadState[i] = -1;
	}
	xenonMenuReason.reason = -1;
	xenonMenuReason.param = 0;
	xenonUnknownC0 = -1;
	xenonUserState.asyncState = 3;

	if ( fileSystem->HasD3XP() ) {
		guiMainMenu->SetStateString( "game_list", common->GetLanguageDict()->GetString( "#str_07202" ) );
	} else {
		guiMainMenu->SetStateString( "game_list", common->GetLanguageDict()->GetString( "#str_07212" ) );
	}

	console->Close();
}
#else
void idSessionLocal::StartMenu( bool playIntro ) {
	if ( guiActive == guiMainMenu ) {
		return;
	}

#ifndef _XENON	// XENON: no render demos
	if ( readDemo ) {
		// if we're playing a demo, esc kills it
		UnloadMap();
	}
#endif

	// pause the game sound world
	if ( sw != NULL && !sw->IsPaused() ) {
		sw->Pause();
	}

#ifndef _XENON	// XENON: no iTunes
	common->PauseiTunesTrack();	// HUMANHEAD
#endif

	// start playing the menu sounds
	menuSoundWorld->StopAllSounds();	// HUMANHEAD
	soundSystem->SetPlayingSoundWorld( menuSoundWorld );

	// HUMANHEAD: start the menu music
	if ( menuSoundWorld && !com_editors ) {
		if ( menuSoundWorld->IsPaused() ) {
			menuSoundWorld->UnPause();
		}
		menuSoundWorld->PlayShaderDirectly( "guisounds_menu_music", 3 );
	}

	// HUMANHEAD: grab the current frame, without glow, as the menu background
	renderSystem->CropRenderSize( 640, 480, true, false );
	bool skipGlow = cvarSystem->GetCVarBool( "r_skipGlowOverlay" );
	cvarSystem->SetCVarBool( "r_skipGlowOverlay", true );
	unknownStartMenuFlag = true;
	Draw();
	unknownStartMenuFlag = false;
	cvarSystem->SetCVarBool( "r_skipGlowOverlay", skipGlow );
	renderSystem->CaptureRenderToImage( "_menushot" );
	renderSystem->UnCrop();
	// HUMANHEAD END

	SetGUI( guiMainMenu, NULL );
	guiMainMenu->HandleNamedEvent( playIntro ? "playIntro" : "noIntro" );


	if(fileSystem->HasD3XP()) {
		guiMainMenu->SetStateString("game_list", common->GetLanguageDict()->GetString( "#str_07202" ));
	} else {
		guiMainMenu->SetStateString("game_list", common->GetLanguageDict()->GetString( "#str_07212" ));
	}

	console->Close();

}
#endif

/*
=================
idSessionLocal::SetGUI
=================
*/
void idSessionLocal::SetGUI( idUserInterface *gui, HandleGuiCommand_t handle ) {
	const char	*cmd;

	guiActive = gui;
	guiHandle = handle;
	if ( guiMsgRestore ) {
		common->DPrintf( "idSessionLocal::SetGUI: cleared an active message box\n" );
		guiMsgRestore = NULL;
	}
	if ( !guiActive ) {
		return;
	}

	if ( guiActive == guiMainMenu ) {
		SetSaveGameGuiVars();
		SetMainMenuGuiVars();
	} else if ( guiActive == guiRestartMenu ) {
		SetSaveGameGuiVars();
	}

	sysEvent_t  ev;
	memset( &ev, 0, sizeof( ev ) );
	ev.evType = SE_NONE;

	cmd = guiActive->HandleEvent( &ev, com_frameTime );
	guiActive->Activate( true, com_frameTime );
}

/*
===============
idSessionLocal::ExitMenu
===============
*/
void idSessionLocal::ExitMenu( void ) {
	guiActive = NULL;

	menuSoundWorld->StopAllSounds();	// HUMANHEAD: stop the menu music

	// go back to the game sounds
	soundSystem->SetPlayingSoundWorld( sw );

#ifndef _XENON	// XENON: no iTunes
	common->UnPauseiTunesTrack();	// HUMANHEAD
#endif

	// unpause the game sound world
	if ( sw != NULL && sw->IsPaused() ) {
		sw->UnPause();
	}
#ifdef _XENON
	UseGamePad();
#endif
}

/*
===============
idListSaveGameCompare
===============
*/
ID_INLINE int idListSaveGameCompare( const fileTime_t *a, const fileTime_t *b ) {
	return b->timeStamp - a->timeStamp;
}

/*
===============
idSessionLocal::GetSaveGameList
===============
*/
void idSessionLocal::GetSaveGameList( idStrList &fileList, idList<fileTime_t> &fileTimes ) {
	int i;
	idFileList *files;

	// NOTE: no fs_game_base for savegames
	idStr game = cvarSystem->GetCVarString( "fs_game" );
	if( game.Length() ) {
		files = fileSystem->ListFiles( "savegames", ".save", false, false, game );
	} else {
		files = fileSystem->ListFiles( "savegames", ".save" );
	}
	
	fileList = files->GetList();
	fileSystem->FreeFileList( files );

	for ( i = 0; i < fileList.Num(); i++ ) {
		ID_TIME_T timeStamp;

		fileSystem->ReadFile( "savegames/" + fileList[i], NULL, &timeStamp );
		fileList[i].StripLeading( '/' );
		fileList[i].StripFileExtension();

		fileTime_t ft;
		ft.index = i;
		ft.timeStamp = timeStamp;
		fileTimes.Append( ft );
	}

	fileTimes.Sort( idListSaveGameCompare );
}

/*
===============
idSessionLocal::SetSaveGameGuiVars
===============
*/
void idSessionLocal::SetSaveGameGuiVars( void ) {
	int i;
	idStr name;
	idStrList fileList;
	idList<fileTime_t> fileTimes;

	loadGameList.Clear();
	fileList.Clear();
	fileTimes.Clear();

	GetSaveGameList( fileList, fileTimes );

	loadGameList.SetNum( fileList.Num() );
	for ( i = 0; i < fileList.Num(); i++ ) {
		loadGameList[i] = fileList[fileTimes[i].index];

		idLexer src(LEXFL_NOERRORS|LEXFL_NOSTRINGCONCAT);
		if ( src.LoadFile( va("savegames/%s.txt", loadGameList[i].c_str()) ) ) {
			idToken tok;
			src.ReadToken( &tok );
			name = tok;
		} else {
			name = loadGameList[i];
		}

		name += "\t";

		idStr date = Sys_TimeStampToStr( fileTimes[i].timeStamp );
		name += date;

		guiActive->SetStateString( va("loadgame_item_%i", i), name);
	}
	guiActive->DeleteStateVar( va("loadgame_item_%i", fileList.Num()) );

	guiActive->SetStateString( "loadgame_sel_0", "-1" );
	guiActive->SetStateString( "loadgame_shot", "guis/assets/blankLevelShot" );

}

/*
===============
idSessionLocal::SetModsMenuGuiVars
===============
*/
void idSessionLocal::SetModsMenuGuiVars( void ) {
	int i;
	idModList *list = fileSystem->ListMods();

	modsList.SetNum( list->GetNumMods() );

	// Build the gui list
	for ( i = 0; i < list->GetNumMods(); i++ ) {
		guiActive->SetStateString( va("modsList_item_%i", i), list->GetDescription( i ) );
		modsList[i] = list->GetMod( i );
	}
	guiActive->DeleteStateVar( va("modsList_item_%i", list->GetNumMods()) );
	guiActive->SetStateString( "modsList_sel_0", "-1" );

	fileSystem->FreeModList( list );
}


// HUMANHEAD: no SetMainMenuSkin; Prey's menu has no player skins

/*
===============
idSessionLocal::SetPbMenuGuiVars
===============
*/
void idSessionLocal::SetPbMenuGuiVars( void ) {
#ifdef _XENON
	return;		// XENON: retail's copy is empty. That id's lines stand behind a return is INFERRED, see idAsyncClient::SendVersionCheck
#endif
	guiMainMenu->SetStateString( "gui_cl_punkbuster", isPbClEnabled() ? "1" : "0" );
	guiMainMenu->SetStateString( "gui_sv_punkbuster", isPbSvEnabled() ? "1" : "0" );
}

/*
===============
idSessionLocal::SetMainMenuGuiVars
===============
*/
void idSessionLocal::SetMainMenuGuiVars( void ) {

	guiMainMenu->SetStateString( "serverlist_sel_0", "-1" );
	guiMainMenu->SetStateString( "serverlist_selid_0", "-1" ); 

#ifndef _XENON
	guiMainMenu->SetStateInt( "com_imageQuality", com_imageQuality.GetInteger() );
#endif

	// "inetGame" will hold a hand-typed inet address, which is not archived to a cvar
	guiMainMenu->SetStateString( "inetGame", "" );

	// key bind names
	guiMainMenu->SetKeyBindingNames();

	// flag for in-game menu
	if ( mapSpawned ) {
		guiMainMenu->SetStateString( "inGame", IsMultiplayer() ? "2" : "1" );
	} else {
		guiMainMenu->SetStateString( "inGame", "0" );
	}

	SetCDKeyGuiVars( );
#ifdef ID_DEMO_BUILD
	guiMainMenu->SetStateString( "nightmare", "0" );
#else
	guiMainMenu->SetStateString( "nightmare", cvarSystem->GetCVarBool( "g_nightmare" ) ? "1" : "0" );
#endif
	// HUMANHEAD
	guiMainMenu->SetStateString( "roadhouseCompleted", cvarSystem->GetCVarBool( "g_roadhouseCompleted" ) ? "1" : "0" );
#ifndef _XENON
	guiMainMenu->SetStateBool( "isDemo", false );
#endif
	guiMainMenu->SetStateString( "browser_levelshot", "guis/assets/loading/thumbs/nothing" );
	// HUMANHEAD END

	// Mods Menu
	SetModsMenuGuiVars();

#ifndef _XENON
	guiMsg->SetStateString( "visible_hasxp", fileSystem->HasD3XP() ? "1" : "0" );
#endif

#if defined( __linux__ )
	guiMainMenu->SetStateString( "driver_prompt", "1" );
#else
	guiMainMenu->SetStateString( "driver_prompt", "0" );
#endif

	// HUMANHEAD: options the menu shows directly
	guiMainMenu->SetStateInt( "g_crosshair", cvarSystem->GetCVarInteger( "g_crosshair" ) );
	guiMainMenu->SetStateBool( "r_skipNewAmbient", cvarSystem->GetCVarBool( "r_skipNewAmbient" ) );
	guiMainMenu->SetStateBool( "g_runMapCycle", cvarSystem->GetCVarBool( "g_runMapCycle" ) );
	guiMainMenu->SetStateBool( "hasrecentsave", !( GetLastSave() == "" ) );
	// HUMANHEAD END

	SetPbMenuGuiVars();
}

#ifdef _XENON
// XENON: the start levels of the menu; the first is a new game. Name UNVERIFIED
static char xenonStartLevels[5][32] = {		// 0x82994930
	"base\\game\\roadhouse",
	"base\\game\\salvage",
	"base\\game\\biolabsa",
	"base\\game\\harvestera",
	"base\\game\\lotad",
};

// the pad layouts the menu offers, see vxGamepad.h
int			xenonPadStickConfigs[XENON_PAD_STICK_CONFIGS][XENON_PAD_STICKS] = { { 2, 8 }, { 8, 2 }, { 8, 2 }, { 2, 8 } };
int			xenonPadSwapSticks[XENON_PAD_STICK_CONFIGS] = { 0, 1, 0, 1 };
int			xenonPadButtonConfigs[XENON_PAD_BUTTON_CONFIGS][XENON_PAD_BUTTONS] = {
	{ 5, 6, 4, 7, 1, 2, 10, 3 },
	{ 4, 6, 5, 7, 1, 2, 10, 3 },
	{ 5, 10, 4, 3, 1, 2, 6, 7 },
	{ 4, 10, 5, 3, 1, 2, 6, 7 },
	{ 2, 1, 4, 5, 7, 6, 10, 3 },
	{ 4, 5, 2, 1, 7, 6, 10, 3 },
};
bool				xenonContentEnabled[32];	// 0x829D4FD0: in this file by its place in the data

// XENON: every single player level, for the menu's level list. Name UNVERIFIED
static const char		xenonLevelMaps[22][32] = {
		"game\\roadhouse", "game\\feedingtowera", "game\\feedingtowerb", "game\\lotaa", "game\\feedingtowerc", "game\\feedingtowerd",
		"game\\salvage", "game\\salvageboss", "game\\lotab", "game\\shuttlea", "game\\shuttleb", "game\\biolabsa", "game\\biolabsb",
		"game\\superportal", "game\\harvestera", "game\\harvesterb", "game\\spindlea", "game\\spindleb", "game\\girlfriendx", "game\\lotad",
		"game\\keeperfortress", "game\\spherebrain"
};
static const char		xenonLevelNames[22][24] = {
		"Roadhouse", "Intro Sequence", "Feeding", "Land of the Ancients", "Second Chance", "Possessed Humans", "Salvage", "Salvage Boss",
		"Guidance", "Shuttle", "The Hidden", "Biolabs", "Biolabs 2", "Superportal", "Harvester Complex", "Harvester Complex 2", "Spindle A",
		"Spindle B", "Girlfriend X", "Invasion", "Keeper Fortress", "Sphere Brain"
};
const char	xenonPadButtonKeys[XENON_PAD_BUTTONS][16] = { "JOY7", "JOY6", "JOY8", "JOY5", "JOY1", "JOY2", "JOY3", "JOY4" };
const char	xenonPadStickKeys[XENON_PAD_STICKS][16] = { "JOY15", "JOY16" };
const char	xenonPadActions[][16] = {
	" ", "_moveup", "_movedown", "_impulse54", "_attack", "_attackalt", "_impulse15", "_impulse14", "_impulse16", "_zoom", "_impulse25"
};
const char	xenonPadActionNames[][16] = {
	" ", "#str_16283", "#str_16284", "#str_16285", "#str_16286", "#str_16287", "#str_16288", "#str_16289", "#str_16290", "#str_16291", "#str_16437"
};

// XENON: the map declarations the multiplayer menus offer, filled by MAPScan. Names UNVERIFIED
static int			nextChannel = 4;		// 0x8299382C: for menu sounds without a channel. Not local to the function: those stand behind the type descriptors
static int			xenonMaps[64];			// 0x829D4ED0
static int			xenonNumMaps;			// 0x829D4EC8
byte				xenonProfileData[256];	// 0x829D4DC8
int					xenonConceptArt;		// 0x829D4DC4: which picture of the concept art gallery shows

// XENON: what the loading screen viewer shows. Names UNVERIFIED
static int			xenonSaveSize = 0;			// 0x82E81D7C: of the save in xenonAutosaveBuffer
static int			xenonLoadTestMap = 0;		// 0x82E81D80
static int			xenonLoadTestString = 0;	// 0x82E81D84
static int			xenonLoadTestCategory = 0;	// 0x82E81D88
void *				xenonAutosaveBuffer = NULL;	// 0x82E81D8C

/*
==============
XenonLevelUnlocked

XENON: 0 is a new game, 1 to 4 the chapters
==============
*/
ID_INLINE BOOL XenonLevelUnlocked( int level ) {
	if ( level > 0 ) {
		int bit = 1 << ( level - 1 );
		if ( g_wicked.GetBool() ) {
			bit <<= 4;
		}
		vxStats *stats = vxStats::GetInstance();
		if ( !( bit & stats->chaptersUnlocked ) && !( bit & xenonUserState.codeChapters ) ) {
			return FALSE;
		}
	}
	return TRUE;
}

ID_INLINE void XenonSetServerName( char *name );
ID_INLINE void XenonSetServerMap( void );


/*
==============
idSessionLocal::HandleSaveGameMenuCommand

XENON: also Venom's commands for the leaderboards, the pad setup, the storage devices, the start
levels and the sign-in changes, which the main menu and the restart menu share
==============
*/
bool idSessionLocal::HandleSaveGameMenuCommand( idCmdArgs &args, int &icmd ) {		// 0x827F96A0
	const char *cmd = args.Argv( icmd - 1 );

	if ( !idStr::Icmp( cmd, "venom_capPrivateSlots" ) ) {
		int maxSlots = cvarSystem->GetCVarInteger( "si_maxPlayers" ) - 1;
		if ( si_privateSlots.GetInteger() > maxSlots ) {
			si_privateSlots.SetInteger( maxSlots );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_capPrivateSlots2" ) ) {
		int maxSlots = cvarSystem->GetCVarInteger( "si_maxPlayers" ) - 1;
		if ( si_privateSlots.GetInteger() > maxSlots ) {
			si_privateSlots.SetInteger( 0 );
		} else if ( si_privateSlots.GetInteger() < 0 ) {
			si_privateSlots.SetInteger( maxSlots );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_playAttractMode" ) ) {
		float volume = cvarSystem->GetCVarFloat( "s_Musicvolume_dB" );
		cvarSystem->SetCVarFloat( "s_Musicvolume_dB", -100.0f );
		renderDevice.PlayVideo( "base\\video\\attract.wmv", 1, 0.0f, cvarSystem->GetCVarFloat( "s_XMPVolumeMod" ) == 0.0f );
		cvarSystem->SetCVarFloat( "s_Musicvolume_dB", volume );
		guiMainMenu->HandleNamedEvent( "ResetAttractTimer" );
		xenonPadState[0] = 100;
	}

	if ( !idStr::Icmp( cmd, "venom_handleProfileChange" ) ) {
		xenonUserState.unknown5C = 0;
		if ( UpdateProfile() ) {
			ACTIVE_CONTROLLER();
			if ( XUserGetSigninState( controller ) == eXUserSigninState_NotSignedIn ) {
				guiActive->HandleNamedEvent( "ProfileWarning" );
			} else {
				guiActive->HandleNamedEvent( "ProfileOK" );
			}
		}
	}

	if ( !idStr::Icmp( cmd, "venom_showGamerCard" ) ) {
		if ( !cvarSystem->GetCVarBool( "net_LANServer" ) ) {
			int row = guiActive->State().GetInt( "lobbyList_sel_0" );
			int player = xenonPlayerList.GetRow( row );
			xenonPlayerList.ShowGamerCard( player );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_showGamerCard2" ) ) {
		if ( !cvarSystem->GetCVarBool( "net_LANServer" ) ) {
			int row = guiActive->State().GetInt( "scoreList_sel_0" );
			xenonPlayerList.ShowDisplayGamerCard( row );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_showGamerCard3" ) ) {
		if ( !cvarSystem->GetCVarBool( "net_LANServer" ) ) {
			int row = guiActive->State().GetInt( "feedbackList_sel_0" );
			xenonPlayerList.ShowFeedbackGamerCard( row );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_submitPlayerReview" ) ) {
		int row = guiActive->State().GetInt( "feedbackList_sel_0" );
		xenonPlayerList.ShowFeedbackReview( row );
	}

	if ( !idStr::Icmp( cmd, "venom_showLeaderboardGamerCard" ) ) {
		int row = guiActive->State().GetInt( "statsList1a_sel_0" );
		xenonSaveGame.ShowGamerCard( row );
	}

	if ( !idStr::Icmp( cmd, "venom_leaderboardUp" ) ) {
		int row = guiActive->State().GetInt( "statsList1a_sel_0" );
		if ( row == 0 ) {
			if ( xenonSaveGame.GetFirstRow() > 1 ) {
				xenonSaveGame.ScrollRows( -VX_LEADERBOARD_ROWS );
				ClearStatsLists();
				xenonSaveGame.ReadLeaderboard( xenonSaveGame.GetFirstRow(), VX_LEADERBOARD_ROWS );
				guiMainMenu->HandleNamedEvent( "venom_AsyncStart" );
				guiMainMenu->SetStateString( "AsyncString", common->GetLanguageDict()->GetString( "#str_16431" ) );
				guiMainMenu->SetStateBool( "AsyncCancel", true );
				guiMainMenu->HandleNamedEvent( "forceStatsRefresh" );
			}
		} else {
			guiMainMenu_StatsList1a->SetSelection( row - 1 );
			guiMainMenu_StatsList1b->SetSelection( row - 1 );
			guiMainMenu_StatsList1c->SetSelection( row - 1 );
			guiMainMenu_StatsList1d->SetSelection( row - 1 );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_leaderboardDown" ) ) {
		int row = guiActive->State().GetInt( "statsList1a_sel_0" );
		if ( row == guiMainMenu_StatsList1a->VenomNumIds() - 1 ) {
			if ( xenonSaveGame.GetFirstRow() + row + 1 < xenonSaveGame.GetTotalRows() ) {
				xenonSaveGame.ScrollRows( VX_LEADERBOARD_ROWS );
				ClearStatsLists();
				xenonSaveGame.ReadLeaderboard( xenonSaveGame.GetFirstRow(), VX_LEADERBOARD_ROWS );
				guiMainMenu->HandleNamedEvent( "venom_AsyncStart" );
				guiMainMenu->SetStateString( "AsyncString", common->GetLanguageDict()->GetString( "#str_16431" ) );
				guiMainMenu->SetStateBool( "AsyncCancel", true );
				guiMainMenu->HandleNamedEvent( "forceStatsRefresh" );
			}
		} else {
			guiMainMenu_StatsList1a->SetSelection( row + 1 );
			guiMainMenu_StatsList1b->SetSelection( row + 1 );
			guiMainMenu_StatsList1c->SetSelection( row + 1 );
			guiMainMenu_StatsList1d->SetSelection( row + 1 );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_ScalePadAccel" ) ) {
		float scale = ( cvarSystem->GetCVarFloat( "in_yawspeed" ) - 0.3f ) / 0.9f;
		cvarSystem->SetCVarFloat( "ven_MoveAccelMax", scale * 3.0f + 1.0f );
	}

	if ( !idStr::Icmp( cmd, "venom_leaderboardFindMe" ) ) {
		ClearStatsLists();
		xenonSaveGame.ClearRows();
		xenonSaveGame.ReadLeaderboard( -1, VX_LEADERBOARD_ROWS );
		guiMainMenu->HandleNamedEvent( "venom_AsyncStart" );
		guiMainMenu->SetStateString( "AsyncString", common->GetLanguageDict()->GetString( "#str_16431" ) );
		guiMainMenu->SetStateBool( "AsyncCancel", true );
	}

	if ( !idStr::Icmp( cmd, "venom_readyUp" ) ) {
		bool ready = true;
		if ( guiMainMenu->GetStateBool( "isHost" ) && cvarSystem->GetCVarBool( "si_rankedMatch" ) ) {
			int minPlayers = idStr::Icmp( cvarSystem->GetCVarString( "si_gameType" ), "Team DM" ) ? 2 : 4;
			if ( xenonPlayerList.GetNumPlayers() < minPlayers ) {
				if ( minPlayers == 4 ) {
					guiMainMenu->HandleNamedEvent( "notEnoughPlayers2" );
				} else {
					guiMainMenu->HandleNamedEvent( "notEnoughPlayers1" );
				}
				ready = false;
			}
		}
		if ( ready ) {
			vxLive::GetInstance()->ToggleReady();
		}
	}

	if ( !idStr::Icmp( cmd, "venom_Wicked" ) ) {
		g_wicked.SetBool( atoi( args.Argv( icmd++ ) ) == 1 );
	}

	if ( !idStr::Icmp( cmd, "venom_CheckConceptArtLock" ) ) {
		int gallery = atoi( args.Argv( icmd++ ) );
		if ( gallery > vxStats::GetInstance()->difficultyUnlocked && gallery > xenonUserState.codeDifficulty ) {
			guiActive->HandleNamedEvent( va( "venom_DenyConcept%d", gallery ) );
		} else {
			guiActive->HandleNamedEvent( va( "venom_PermitConcept%d", gallery ) );
		}
		guiActive->SetStateInt( "venom_unlockGallery", gallery );
	}

	if ( !idStr::Icmp( cmd, "venom_ChangeConceptArt" ) ) {
		int step = atoi( args.Argv( icmd++ ) );
		if ( step == 0 ) {
			xenonConceptArt = 0;
		} else {
			xenonConceptArt = ( xenonConceptArt + step + 12 ) % 12;
		}
		int gallery = guiActive->GetStateInt( "venom_unlockGallery" );
		guiActive->SetStateString( "venom_conceptArt", va( "guis\\assets\\hawk4\\concept\\concept%d%c.tga", gallery, xenonConceptArt + 'A' ) );
	}

	if ( !idStr::Icmp( cmd, "venom_changePadConfig" ) ) {
		int sticks = atoi( args.Argv( icmd++ ) );
		int step = atoi( args.Argv( icmd++ ) );
		if ( sticks == 0 ) {
			step += ven_padButtons.GetInteger();
			ven_padButtons.SetInteger( ( step + XENON_PAD_BUTTON_CONFIGS ) % XENON_PAD_BUTTON_CONFIGS );
		} else {
			step += ven_padSticks.GetInteger();
			ven_padSticks.SetInteger( ( step + XENON_PAD_STICK_CONFIGS ) % XENON_PAD_STICK_CONFIGS );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_remapPad" ) ) {
		int i;

		cmdSystem->BufferCommandText( CMD_EXEC_NOW, "unbindall" );
		cmdSystem->BufferCommandText( CMD_EXEC_NOW, "bind \"UPARROW\" \"_forward\"" );
		cmdSystem->BufferCommandText( CMD_EXEC_NOW, "bind \"DOWNARROW\" \"_back\"" );
		cmdSystem->BufferCommandText( CMD_EXEC_NOW, "bind \"LEFTARROW\" \"_left\"" );
		cmdSystem->BufferCommandText( CMD_EXEC_NOW, "bind \"RIGHTARROW\" \"_right\"" );

		int config = ven_padButtons.GetInteger();
		guiActive->SetStateInt( "venom_buttonNumber", config + 1 );
		for ( i = 0; i < XENON_PAD_BUTTONS; i++ ) {
			guiActive->SetStateString( va( "venom_Pad%d", i ), common->GetLanguageDict()->GetString( xenonPadActionNames[xenonPadButtonConfigs[config][i]] ) );
			if ( xenonPadButtonConfigs[config][i] == 0 ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "unbind \"%s\"", xenonPadButtonKeys[i] ) );
			} else {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "bind \"%s\" \"%s\"", xenonPadButtonKeys[i], xenonPadActions[xenonPadButtonConfigs[config][i]] ) );
			}
		}

		config = ven_padSticks.GetInteger();
		guiActive->SetStateInt( "venom_stickNumber", config + 1 );
		for ( i = 0; i < XENON_PAD_STICKS; i++ ) {
			if ( i == 0 || i == 1 ) {
				if ( xenonPadStickConfigs[config][i] == 0 ) {
					guiActive->SetStateString( va( "venom_Stick%d", i ), "" );
				} else {
					guiActive->SetStateString( va( "venom_Stick%d", i ), va( "%s %s", common->GetLanguageDict()->GetString( "#str_16299" ), common->GetLanguageDict()->GetString( xenonPadActionNames[xenonPadStickConfigs[config][i]] ) ) );
				}
			} else {
				guiActive->SetStateString( va( "venom_Stick%d", i ), common->GetLanguageDict()->GetString( xenonPadActionNames[xenonPadStickConfigs[config][i]] ) );
			}
			if ( xenonPadStickConfigs[config][i] == 0 ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "unbind \"%s\"", xenonPadStickKeys[i] ) );
			} else {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "bind \"%s\" \"%s\"", xenonPadStickKeys[i], xenonPadActions[xenonPadStickConfigs[config][i]] ) );
			}
		}
		cvarSystem->SetCVarInteger( "ven_AxisLookPitch", xenonPadSwapSticks[config] ? 1 : 3 );
		cvarSystem->SetCVarInteger( "ven_AxisLookYaw", xenonPadSwapSticks[config] ? 0 : 2 );
		cvarSystem->SetCVarInteger( "ven_AxisMoveForward", xenonPadSwapSticks[config] ? 3 : 1 );
		cvarSystem->SetCVarInteger( "ven_AxisMoveSide", xenonPadSwapSticks[config] ? 2 : 0 );
		guiActive->SetStateString( "venom_AxisName0", common->GetLanguageDict()->GetString( xenonPadSwapSticks[config] ? "#str_16292" : "#str_16293" ) );
		guiActive->SetStateString( "venom_AxisName1", common->GetLanguageDict()->GetString( xenonPadSwapSticks[config] ? "#str_16293" : "#str_16292" ) );
	}

	if ( !idStr::Icmp( cmd, "venom_fastWriteOptions" ) ) {
		xenonSaveGame.Write( xenonProfileData, WriteProfileSettings( xenonProfileData ) );
		xenonSaveGame.SetUnknown3C11( true );
	}

	if ( !idStr::Icmp( cmd, "venom_checkForDeviceRemoval" ) ) {
		if ( !xenonUserState.systemUIOpen && xenonUserState.unknown8D ) {
			if ( xenonSaveGame.DeviceRemoved() ) {
				if ( xenonAutosaveBuffer ) {
					Mem_Free( xenonAutosaveBuffer );
					xenonAutosaveBuffer = NULL;
				}
				xenonUserState.unknown8D = false;
				guiActive->HandleNamedEvent( "ShowCardRemovedError" );
				xenonSaveGame.ClearLoadDevice();
			}
		}
	}

	if ( !idStr::Icmp( cmd, "venom_Warden" ) && !xenonUserState.systemUIOpen ) {
		if ( xenonUserState.signinChanged ) {
			int lastState = guiMainMenu->GetStateInt( "storageLocked" );
			int state = xenonUserState.signinState;
			int newUser;
			if ( lastState == 0 ) {
				newUser = 1;
			} else {
				newUser = ( state == 0 ) | xenonUserState.gamertagChanged;
				xenonUserState.gamertagChanged = 0;
				if ( !newUser ) {
					if ( lastState == 2 ) {
						if ( state != 2 ) {
							guiMainMenu->HandleNamedEvent( "connectionLost" );
						}
					} else if ( state == 2 ) {
						guiMainMenu->HandleNamedEvent( "connectionRestored" );
					}
				}
			}
			guiMainMenu->SetStateInt( "storageLocked", state );
			if ( state == 0 ) {
				guiMainMenu->SetStateBool( "LANLocked", true );
			} else {
				guiMainMenu->SetStateBool( "LANLocked", false );
			}
			int notify = 0;
			xenonUserState.SigninChanged( notify );
			if ( newUser && !xenonUserState.unknown5C ) {
				StartWipe( "wipeMaterial", true );
				CompleteWipe();
				Stop();
				uiManager->Reload( true );
				xenonMenuReason.reason = 6;
				xenonMenuReason.param = 6;
				StartMenu( true );
			}
			xenonUserState.signinToggled = 0;
			if ( state != lastState ) {
				DWORD user = g_VenomInputControllerID.GetInteger();
				if ( user == -1 ) {
					user = 0;
				}
				BOOL allowed = FALSE;
				XUserCheckPrivilege( user, XPRIVILEGE_MULTIPLAYER_SESSIONS, &allowed );
				xenonUserState.unknown70 = allowed;
				if ( allowed ) {
					guiMainMenu->SetStateBool( "mpPrivilegeOverride", false );
				} else {
					guiMainMenu->SetStateBool( "mpPrivilegeOverride", true );
				}
			}
		} else if ( xenonUserState.gamertagChanged ) {
			xenonUserState.gamertagChanged = 0;
		}

		if ( xenonUserState.liveConnectionChanged ) {
			int lastState = guiMainMenu->GetStateInt( "storageLocked" );
			if ( xenonUserState.liveConnected ) {
				if ( lastState == 3 ) {
					guiMainMenu->HandleNamedEvent( "connectionRestored" );
					guiMainMenu->SetStateInt( "storageLocked", 2 );
				}
			} else {
				if ( lastState == 2 ) {
					guiMainMenu->HandleNamedEvent( "connectionLost" );
					guiMainMenu->SetStateInt( "storageLocked", 3 );
				}
			}
			xenonUserState.liveConnectionChanged = 0;
		}

		if ( xenonUserState.inviteAccepted ) {
			StartWipe( "wipeMaterial", true );
			CompleteWipe();
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "disconnect" );
			cmdSystem->ExecuteCommandBuffer();
		}

		if ( xenonMenuReason.reason != -1 ) {
			if ( xenonMenuReason.reason == 8 ) {
				guiMainMenu->SetStateBool( "errorBranchToMain", true );
			} else {
				guiMainMenu->SetStateBool( "errorBranchToMain", false );
			}
			guiMainMenu->SetStateString( "errorString", xenonMenuReason.GetString() );
			vxLive::GetInstance()->EndSession( true, false );
			guiMainMenu->HandleNamedEvent( "errorDetected" );
			xenonMenuReason.reason = -1;
			xenonMenuReason.param = 0;
		}

		if ( xenonUserState.asyncState == 0 ) {
			guiMainMenu->HandleNamedEvent( "venom_AsyncStart" );
			guiMainMenu->SetStateString( "AsyncString", common->GetLanguageDict()->GetString( va( "#str_%05d", xenonUserState.asyncCode ) ) );
			guiMainMenu->SetStateBool( "AsyncCancel", xenonUserState.unknown8C );
			xenonUserState.SetAsyncState( 1, 0 );
		} else if ( xenonUserState.asyncState == 2 ) {
			guiMainMenu->HandleNamedEvent( "venom_AsyncEnd" );
			xenonUserState.SetAsyncState( 3, 0 );
		} else if ( xenonUserState.asyncState == 4 ) {
			guiMainMenu->HandleNamedEvent( "venom_AsyncEnd" );
			guiMainMenu->HandleNamedEvent( "QuickJoin" );
			xenonUserState.SetAsyncState( 3, 0 );
		} else if ( xenonUserState.asyncState == 5 ) {
			guiMainMenu->HandleNamedEvent( "venom_AsyncEnd" );
			guiMainMenu->HandleNamedEvent( "ServerBad" );
			xenonUserState.SetAsyncState( 3, 0 );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_enumSaveGames_start" ) ) {
		if ( !xenonSaveGame.UseLoadDevice() ) {
			guiMainMenu->HandleNamedEvent( "ShowCardRemovedWarning" );
			xenonSaveGame.ClearLoadDevice();
		} else {
			xenonSaveGame.SelectDevice();
			guiMainMenu->HandleNamedEvent( "ClearCardRemovedWarning" );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_enumSaveGames_check1" ) ) {
		int mode = atoi( args.Argv( icmd++ ) );
		if ( !xenonAutosaveBuffer ) {
			int result = xenonSaveGame.PollDeviceSelector();
			if ( result != 0 ) {
				if ( result == -1 ) {
					if ( mode == 1 ) {
						guiActive->HandleNamedEvent( "SaveStorageScanAborted" );
					} else {
						guiActive->HandleNamedEvent( "LoadStorageScanAborted" );
					}
				} else {
					xenonSaveGame.StartEnumerateDevice();
					if ( mode == 1 ) {
						guiActive->HandleNamedEvent( "SaveStorageScanComplete" );
					} else {
						guiActive->HandleNamedEvent( "LoadStorageScanComplete" );
					}
				}
			}
		}
	}

	if ( !idStr::Icmp( cmd, "venom_enumSaveGames_check2" ) ) {
		int mode = atoi( args.Argv( icmd++ ) );
		if ( xenonSaveGame.PollSlotNames() ) {
			for ( unsigned int i = 0; i < VX_MAX_SAVES; i++ ) {
				WCHAR	wideDate[32];
				char	date[32];

				xenonSaveGame.GetSlotDate( i, wideDate );
				WideToChar( date, wideDate );
				if ( !date[0] ) {
					guiActive->SetStateString( va( "venom_SlotName%d", i ), va( "%d: %s", i + 1, common->GetLanguageDict()->GetString( "#str_16300" ) ) );
				} else if ( i == VX_AUTOSAVE_SLOT ) {
					guiActive->SetStateString( va( "venom_SlotName%d", i ), va( "%s%s", common->GetLanguageDict()->GetString( "#str_16383" ), date ) );
				} else {
					guiActive->SetStateString( va( "venom_SlotName%d", i ), va( "%d: %s", i + 1, date ) );
				}
			}
			if ( mode == 1 ) {
				guiActive->HandleNamedEvent( "SaveStorageScanComplete2" );
			} else {
				guiActive->HandleNamedEvent( "LoadStorageScanComplete2" );
			}
		}
	}

	if ( !idStr::Icmp( cmd, "venom_SelectLevel" ) ) {
		int level = atoi( args.Argv( icmd++ ) );
		if ( XenonLevelUnlocked( level ) ) {
			cvarSystem->SetCVarString( "si_gameType", "singleplayer" );
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "devmap %s\n", &xenonStartLevels[level][5] ) );
		}
	}

	if ( !idStr::Icmp( cmd, "venom_initLevelSelect" ) ) {
		for ( int i = 0; i < 5; i++ ) {
			if ( !XenonLevelUnlocked( i ) ) {
				guiActive->SetStateString( va( "venom_SlotName%d", i ), common->GetLanguageDict()->GetString( "#str_16366" ) );
			} else if ( i == 1 && XGetLanguage() == XC_LANGUAGE_FRENCH ) {
				guiActive->SetStateString( va( "venom_SlotName%d", i ), "ATTERRISSAGE EN CATA." );
			} else {
				idStr map;
				idStr name;

				map = &xenonStartLevels[i][10];
				name = map;
				const char *mapName = GetMapNameFromFilename( map );
				if ( mapName ) {
					name = mapName;
				}
				name.ToUpper();
				guiActive->SetStateString( va( "venom_SlotName%d", i ), name );
			}
		}
	}

	if ( !idStr::Icmp( cmd, "venom_updateLevelSelect" ) ) {
		idStr	map;
		idStr	name;
		idStr	screenshot;

		int level = guiActive->GetStateInt( "saveSlot" );
		map = xenonStartLevels[level];
		if ( !XenonLevelUnlocked( level ) ) {
			screenshot = va( "guis/assets/hawk4/levelshots/empty.tga" );
		} else {
			map = &xenonStartLevels[level][10];
			screenshot = va( "guis/assets/hawk4/levelshots/%sload.tga", map );
		}
		declManager->FindMaterial( screenshot );
		name = map;
		if ( map != "" ) {
			idStr path = "game/";
			path += map;
			int numMaps = fileSystem->GetNumMaps();
			for ( int i = 0; i < numMaps; i++ ) {
				const idDict *dict = fileSystem->GetMapDecl( i );
				idStr mapPath = dict->GetString( "path" );
				if ( !path.Icmp( mapPath ) ) {
					const char *mapName = dict->GetString( "name" );
					if ( !mapName[0] ) {
						mapName = dict->GetString( "path" );
					}
					name = common->GetLanguageDict()->GetString( mapName );
				}
			}
		}
		guiActive->SetStateString( "loadgame_shot", screenshot );
		guiActive->SetStateString( "saveMapName", name );
	}

	if ( !idStr::Icmp( cmd, "venom_updateSaveInfo" ) ) {
		idStr	map;
		idStr	name;
		idStr	screenshot;
		WCHAR	wideDate[32];
		char	date[32];

		int slot = guiActive->GetStateInt( "saveSlot" );
		xenonSaveGame.GetSlotDate( slot, wideDate );
		WideToChar( date, wideDate );
		map = date;
		if ( map.Length() && !( map == common->GetLanguageDict()->GetString( "#str_16379" ) ) ) {
			map = xenonSaveGame.GetMapName( slot ) + strlen( "maps/game/" );
			screenshot = va( "guis/assets/hawk4/levelshots/%sload.tga", map );
		} else {
			screenshot = va( "guis/assets/hawk4/levelshots/empty.tga" );
			map = "";
		}
		declManager->FindMaterial( screenshot );
		name = map;
		if ( map != "" ) {
			idStr path = "game/";
			path += map;
			int numMaps = fileSystem->GetNumMaps();
			for ( int i = 0; i < numMaps; i++ ) {
				const idDict *dict = fileSystem->GetMapDecl( i );
				idStr mapPath = dict->GetString( "path" );
				if ( !path.Icmp( mapPath ) ) {
					const char *mapName = dict->GetString( "name" );
					if ( !mapName[0] ) {
						mapName = dict->GetString( "path" );
					}
					name = common->GetLanguageDict()->GetString( mapName );
				}
			}
		}
		guiActive->SetStateString( "loadgame_shot", screenshot );
		guiActive->SetStateString( "saveMapName", name );
	}

	if ( !idStr::Icmp( cmd, "updateSaveCycle" ) ) {
		int state = xenonSaveGame.GetState();
		if ( state > 0 ) {
			int size = VX_SAVE_SIZE;
			if ( state == 4 ) {
				if ( xenonSaveGame.Poll() ) {
					xenonAutosaveBuffer = Mem_Alloc( VX_SAVE_SIZE );
					if ( xenonAutosaveBuffer ) {
						sessLocal.WriteSaveGame( xenonAutosaveBuffer, &size );
						const char *mapName = GetMapNameFromFilename( sessLocal.currentMapName );
						if ( xenonSaveGame.GetState() == -1 ) {
							xenonSaveGame.StartSave( xenonSaveGame.GetSlot(), size, mapName );
						}
					} else {
						common->FatalError( "No memory to allocate save buffer.\n" );
					}
				}
			} else {
				int result = xenonSaveGame.Begin( xenonSaveGame.GetSlot(), xenonAutosaveBuffer, sessLocal.currentMapName );
				if ( result == -1 ) {
					if ( xenonAutosaveBuffer ) {
						Mem_Free( xenonAutosaveBuffer );
						xenonAutosaveBuffer = NULL;
					}
					if ( !xenonSaveGame.DeviceRemoved() ) {
						guiActive->HandleNamedEvent( "CardFull" );
					}
				} else if ( result == -2 ) {
					if ( xenonAutosaveBuffer ) {
						Mem_Free( xenonAutosaveBuffer );
						xenonAutosaveBuffer = NULL;
					}
				} else if ( result == 1 ) {
					if ( xenonAutosaveBuffer ) {
						Mem_Free( xenonAutosaveBuffer );
						xenonAutosaveBuffer = NULL;
					}
					xenonSaveGame.StartEnumerateDevice();
					guiActive->HandleNamedEvent( "SaveComplete" );
				}
			}
		}
	}

	if ( !idStr::Icmp( cmd, "saveGame" ) ) {
		xenonSaveGame.SetSlot( guiActive->State().GetInt( "saveSlot" ) );
		int confirmed = atoi( args.Argv( icmd++ ) );
		if ( confirmed <= 0 && xenonSaveGame.GetContent( xenonSaveGame.GetSlot() )->szDisplayName[0] ) {
			guiActive->HandleNamedEvent( "ConfirmationNeeded" );
		} else {
			xenonSaveGame.Write( xenonProfileData, WriteProfileSettings( xenonProfileData ) );
		}
	}

	if ( !idStr::Icmp( cmd, "updateLoadCycle" ) ) {
		if ( xenonSaveGame.GetState() > 0 ) {
			BOOL isCreator;
			if ( xenonSaveGame.PollLoad( xenonSaveGame.GetSlot(), xenonAutosaveBuffer, &xenonSaveSize, &isCreator ) ) {
				if ( xenonSaveSize != -1 && xenonSaveSize != 0 ) {
					int size = xenonSaveSize;
					sessLocal.ReadSaveGame( xenonAutosaveBuffer, &size );
					if ( !isCreator && !vxStats::GetInstance()->suspended ) {
						vxStats::GetInstance()->suspended = true;	// no achievements from somebody else's save
					}
				} else if ( !xenonSaveGame.DeviceRemoved() ) {
					guiMainMenu->HandleNamedEvent( "venom_DamagedSave" );
				}
				if ( xenonAutosaveBuffer ) {
					Mem_Free( xenonAutosaveBuffer );
					xenonAutosaveBuffer = NULL;
				}
			}
		}
	}

	if ( !idStr::Icmp( cmd, "loadGame" ) ) {
		cvarSystem->SetCVarString( "si_gameType", "singleplayer" );
		if ( xenonSaveGame.GetState() == -1 ) {
			xenonSaveGame.SetSlot( guiActive->State().GetInt( "saveSlot" ) );
			int confirmed = atoi( args.Argv( icmd++ ) ) > 0 ? 1 : 0;
			if ( !xenonSaveGame.GetContent( xenonSaveGame.GetSlot() )->szDisplayName[0] ) {
				guiActive->HandleNamedEvent( "ActionFailed" );
			} else if ( !confirmed ) {
				guiActive->HandleNamedEvent( "ConfirmationNeeded" );
			} else {
				xenonAutosaveBuffer = Mem_Alloc( VX_SAVE_SIZE );
				if ( xenonAutosaveBuffer ) {
					if ( xenonSaveGame.GetContent( xenonSaveGame.GetSlot() )->szFileName[0] ) {
						xenonSaveGame.StartLoad( xenonSaveGame.GetSlot() );
					}
				} else {
					common->FatalError( "No memory to allocate save buffer.\n" );
				}
			}
		}
	}

	if ( !idStr::Icmp( cmd, "deleteGame" ) ) {
		int choice = guiActive->State().GetInt( "loadgame_sel_0" );
		if ( choice >= 0 && choice < loadGameList.Num() ) {
			fileSystem->RemoveFile( va("savegames/%s.save", loadGameList[choice].c_str()) );
			fileSystem->RemoveFile( va("savegames/%s.tga", loadGameList[choice].c_str()) );
			fileSystem->RemoveFile( va("savegames/%s.txt", loadGameList[choice].c_str()) );
			SetSaveGameGuiVars( );
			guiActive->StateChanged( com_frameTime );
			guiActive->HandleNamedEvent( "SaveGameDeleted" );	// HUMANHEAD
		}
		return true;
	}

	if ( !idStr::Icmp( cmd, "updateSaveGameInfo" ) ) {
		int choice = guiActive->State().GetInt( "loadgame_sel_0" );
		if ( choice >= 0 && choice < loadGameList.Num() ) {
			idStr saveName, description, screenshot;
			int playTime;	// HUMANHEAD
			idLexer src(LEXFL_NOERRORS|LEXFL_NOSTRINGCONCAT);
			if ( src.LoadFile( va("savegames/%s.txt", loadGameList[choice].c_str()) ) ) {
				idToken tok;

				src.ReadToken( &tok );
				saveName = tok;

				src.ReadToken( &tok );
				description = tok;

				src.ReadToken( &tok );
				screenshot = tok;

				// HUMANHEAD: time played, in milliseconds
				src.ReadToken( &tok );
				playTime = atoi( tok );

			} else {
				saveName = loadGameList[choice];
				description = loadGameList[choice];
				screenshot = "";
				playTime = 0;	// HUMANHEAD
			}
			if ( screenshot.Length() == 0 ) {
				screenshot = va("savegames/%s.tga", loadGameList[choice].c_str());
			}
			declManager->FindMaterial( screenshot );
			guiActive->SetStateString( "loadgame_shot",  screenshot );

			saveName.RemoveColors();
			guiActive->SetStateString( "saveGameName", saveName );
			guiActive->SetStateString( "saveGameDescription", description );

			ID_TIME_T timeStamp;
			fileSystem->ReadFile( va("savegames/%s.save", loadGameList[choice].c_str()), NULL, &timeStamp );
			idStr date;
			// HUMANHEAD: only when the save file has a time stamp
			if ( timeStamp != FILE_NOT_FOUND_TIMESTAMP ) {
				date = Sys_TimeStampToStr(timeStamp);
				int tab = date.Find( '\t' );
				idStr time = date.Right( date.Length() - tab - 1);
				guiActive->SetStateString( "saveGameDate", date.Left( tab ) );
				guiActive->SetStateString( "saveGameTime", time );
			} else {
				date = "";
			}

			// HUMANHEAD: time played as h:mm:ss
			int seconds = playTime / 1000;
			int minutes = seconds / 60;
			int hours = minutes / 60;
			guiActive->SetStateString( "saveGameTimePlayed", va( "%i:%02i:%02i", hours, minutes - hours * 60, seconds - minutes * 60 ) );
			// HUMANHEAD END
		}
		return true;
	}

	return false;
}
#else
/*
==============
idSessionLocal::HandleSaveGameMenuCommands
==============
*/
bool idSessionLocal::HandleSaveGameMenuCommand( idCmdArgs &args, int &icmd ) {

	const char *cmd = args.Argv(icmd-1);

	if ( !idStr::Icmp( cmd, "loadGame" ) ) {
		int choice = guiActive->State().GetInt("loadgame_sel_0");
		if ( choice >= 0 && choice < loadGameList.Num() ) {
			sessLocal.LoadGame( loadGameList[choice] );
		}
		return true;
	}

	if ( !idStr::Icmp( cmd, "saveGame" ) ) {
		const char *saveGameName = guiActive->State().GetString("saveGameName");
		if ( saveGameName && saveGameName[0] ) {

			// First see if the file already exists unless they pass '1' to authorize the overwrite
			if ( icmd == args.Argc() || atoi(args.Argv( icmd++ )) == 0 ) {
				idStr saveFileName = saveGameName;
				sessLocal.ScrubSaveGameFileName( saveFileName );
				saveFileName = "savegames/" + saveFileName;
				saveFileName.SetFileExtension(".save");

				idStr game = cvarSystem->GetCVarString( "fs_game" );
				idFile *file;
				if(game.Length()) {
					file = fileSystem->OpenFileRead( saveFileName, true, game );
				} else {
					file = fileSystem->OpenFileRead( saveFileName );
				}
				
				if ( file != NULL ) {
					fileSystem->CloseFile( file );

					// The file exists, see if it's an autosave
					saveFileName.SetFileExtension(".txt");
					idLexer src(LEXFL_NOERRORS|LEXFL_NOSTRINGCONCAT);
					if ( src.LoadFile( saveFileName ) ) {
						idToken tok;
						src.ReadToken( &tok ); // Name
						src.ReadToken( &tok ); // Map
						src.ReadToken( &tok ); // Screenshot
						if ( !tok.IsEmpty() ) {
							// NOTE: base/ gui doesn't handle that one
							guiActive->HandleNamedEvent( "autosaveOverwriteError" );
							return true;
						}
					}
					guiActive->HandleNamedEvent( "saveGameOverwrite" );
					return true;
				}
			}

			sessLocal.SaveGame( saveGameName );
			SetSaveGameGuiVars( );
			guiActive->StateChanged( com_frameTime );
		}
		return true;
	}

	if ( !idStr::Icmp( cmd, "deleteGame" ) ) {
		int choice = guiActive->State().GetInt( "loadgame_sel_0" );
		if ( choice >= 0 && choice < loadGameList.Num() ) {
			fileSystem->RemoveFile( va("savegames/%s.save", loadGameList[choice].c_str()) );
			fileSystem->RemoveFile( va("savegames/%s.tga", loadGameList[choice].c_str()) );
			fileSystem->RemoveFile( va("savegames/%s.txt", loadGameList[choice].c_str()) );
			SetSaveGameGuiVars( );
			guiActive->StateChanged( com_frameTime );
			guiActive->HandleNamedEvent( "SaveGameDeleted" );	// HUMANHEAD
		}
		return true;
	}

	if ( !idStr::Icmp( cmd, "updateSaveGameInfo" ) ) {
		int choice = guiActive->State().GetInt( "loadgame_sel_0" );
		if ( choice >= 0 && choice < loadGameList.Num() ) {
			const idMaterial *material;

			idStr saveName, description, screenshot;
			int playTime;	// HUMANHEAD
			idLexer src(LEXFL_NOERRORS|LEXFL_NOSTRINGCONCAT);
			if ( src.LoadFile( va("savegames/%s.txt", loadGameList[choice].c_str()) ) ) {
				idToken tok;

				src.ReadToken( &tok );
				saveName = tok;

				src.ReadToken( &tok );
				description = tok;

				src.ReadToken( &tok );
				screenshot = tok;

				// HUMANHEAD: time played, in milliseconds
				src.ReadToken( &tok );
				playTime = atoi( tok );

			} else {
				saveName = loadGameList[choice];
				description = loadGameList[choice];
				screenshot = "";
				playTime = 0;	// HUMANHEAD
			}
			if ( screenshot.Length() == 0 ) {
				screenshot = va("savegames/%s.tga", loadGameList[choice].c_str());
			}
			material = declManager->FindMaterial( screenshot );
			if ( material ) {
				material->ReloadImages( false );
			}
			guiActive->SetStateString( "loadgame_shot",  screenshot );

			saveName.RemoveColors();
			guiActive->SetStateString( "saveGameName", saveName );
			guiActive->SetStateString( "saveGameDescription", description );

			ID_TIME_T timeStamp;
			fileSystem->ReadFile( va("savegames/%s.save", loadGameList[choice].c_str()), NULL, &timeStamp );
			idStr date;
			// HUMANHEAD: only when the save file has a time stamp
			if ( timeStamp != FILE_NOT_FOUND_TIMESTAMP ) {
				date = Sys_TimeStampToStr(timeStamp);
				int tab = date.Find( '\t' );
				idStr time = date.Right( date.Length() - tab - 1);
				guiActive->SetStateString( "saveGameDate", date.Left( tab ) );
				guiActive->SetStateString( "saveGameTime", time );
			} else {
				date = "";
			}

			// HUMANHEAD: time played as h:mm:ss
			int seconds = playTime / 1000;
			int minutes = seconds / 60;
			int hours = minutes / 60;
			guiActive->SetStateString( "saveGameTimePlayed", va( "%i:%02i:%02i", hours, minutes - hours * 60, seconds - minutes * 60 ) );
			// HUMANHEAD END
		}
		return true;
	}

	return false;
}
#endif

/*
==============
idSessionLocal::HandleRestartMenuCommands

Executes any commands returned by the gui
==============
*/
#ifdef _XENON
void idSessionLocal::HandleRestartMenuCommands( const char *menuCommand ) {		// 0x82805F90
	// execute the command from the menu
	int icmd;
	idCmdArgs args;

	args.TokenizeString( menuCommand, false );

	for( icmd = 0; icmd < args.Argc(); ) {
		const char *cmd = args.Argv( icmd++ );

		if ( HandleSaveGameMenuCommand( args, icmd ) ) {
			continue;
		}

		if ( !idStr::Icmp( cmd, "restart" ) ) {
			if ( !xenonUserState.signinToggled ) {
				MoveToNewMap( mapSpawnData.serverInfo.GetString("si_map") );
			}
			continue;
		}

		// HUMANHEAD: back to the main menu
		if ( !idStr::Icmp( cmd, "mainmenu" ) ) {
			SetGUI( guiMainMenu, NULL );
			continue;
		}

		// HUMANHEAD: reload the last save, or restart the map without one
		if ( !idStr::Icmp( cmd, "loadlastsave" ) ) {
			if ( !LoadGame( loadGameName ) ) {
				MoveToNewMap( mapSpawnData.serverInfo.GetString("si_map") );
			}
			continue;
		}
		// HUMANHEAD END

		if ( !idStr::Icmp( cmd, "quit" ) ) {
			ExitMenu();
			common->Quit();
			return;
		}

		if ( !idStr::Icmp ( cmd, "exec" ) ) {
			cmdSystem->BufferCommandText( CMD_EXEC_APPEND, args.Argv( icmd++ ) );
			continue;
		}

		if ( !idStr::Icmp( cmd, "play" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv(icmd++);
				sw->PlayShaderDirectly(snd);
			}
			continue;
		}

		// XENON: the main menu's commands work here too
		HandleMainMenuCommands( cmd );
	}
}
#else
void idSessionLocal::HandleRestartMenuCommands( const char *menuCommand ) {
	// execute the command from the menu
	int icmd;
	idCmdArgs args;

	args.TokenizeString( menuCommand, false );

	for( icmd = 0; icmd < args.Argc(); ) {
		const char *cmd = args.Argv( icmd++ );

		if ( HandleSaveGameMenuCommand( args, icmd ) ) {
			continue;
		}

		if ( !idStr::Icmp( cmd, "restart" ) ) {
			if ( !LoadGame( GetAutoSaveName( mapSpawnData.serverInfo.GetString("si_map") ) ) ) {
				// If we can't load the autosave then just restart the map
				MoveToNewMap( mapSpawnData.serverInfo.GetString("si_map") );
			}
			continue;
		}

		// HUMANHEAD: back to the main menu, skipping its intro
		if ( !idStr::Icmp( cmd, "mainmenu" ) ) {
			SetGUI( guiMainMenu, NULL );
			guiMainMenu->HandleNamedEvent( "noIntro" );
			continue;
		}

		// HUMANHEAD: reload the last save, or restart the map without one
		if ( !idStr::Icmp( cmd, "loadlastsave" ) ) {
			if ( !LoadGame( loadGameName ) ) {
				MoveToNewMap( mapSpawnData.serverInfo.GetString("si_map") );
			}
			continue;
		}
		// HUMANHEAD END

		if ( !idStr::Icmp( cmd, "quit" ) ) {
			ExitMenu();
			common->Quit();
			return;
		}

		if ( !idStr::Icmp ( cmd, "exec" ) ) {
			cmdSystem->BufferCommandText( CMD_EXEC_APPEND, args.Argv( icmd++ ) );
			continue;
		}

		if ( !idStr::Icmp( cmd, "play" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv(icmd++);
				sw->PlayShaderDirectly(snd);
			}
			continue;
		}
	}
}
#endif

/*
==============
idSessionLocal::HandleIntroMenuCommands

Executes any commands returned by the gui
==============
*/
void idSessionLocal::HandleIntroMenuCommands( const char *menuCommand ) {
	// execute the command from the menu
	int i;
	idCmdArgs args;

	args.TokenizeString( menuCommand, false );

	for( i = 0; i < args.Argc(); ) {
		const char *cmd = args.Argv( i++ );

		if ( !idStr::Icmp( cmd, "startGame" ) ) {
			menuSoundWorld->ClearAllSoundEmitters();
			ExitMenu();
			continue;
		}

		if ( !idStr::Icmp( cmd, "play" ) ) {
			if ( args.Argc() - i >= 1 ) {
				idStr snd = args.Argv(i++);
				menuSoundWorld->PlayShaderDirectly(snd);
			}
			continue;
		}
	}
}

/*
==============
idSessionLocal::UpdateMPLevelShot
==============
*/
void idSessionLocal::UpdateMPLevelShot( void ) {
	char screenshot[ MAX_STRING_CHARS ];
	fileSystem->FindMapScreenshot( cvarSystem->GetCVarString( "si_map" ), screenshot, MAX_STRING_CHARS );
#ifdef _XENON	// XENON: skips the "maps/" of the map name
	sprintf( screenshot, "guis\\assets\\hawk4\\levelshots\\%sload.tga", cvarSystem->GetCVarString( "si_map" ) + 5 );
#endif
	guiMainMenu->SetStateString( "current_levelshot", screenshot );
}
/*
===============
idSessionLocal::UpdateSoundOptions

HUMANHEAD: fills the main menu's audio option state. Written from the Mac binary.
===============
*/
void idSessionLocal::UpdateSoundOptions() {
#ifdef _XENON
	guiMainMenu->SetStateString( "device_name", "" );

	if ( cvarSystem->GetCVarBool( "s_useOpenAL" ) ) {
		cvarSystem->SetCVarBool( "s_useOpenAL", false );
	}
#else
	guiMainMenu->SetStateString( "device_name", "Apple OpenAL" );

	bool openALDLL = Sys_LoadOpenAL();
	if ( !openALDLL ) {
		if ( cvarSystem->GetCVarBool( "s_useOpenAL" ) ) {
			cvarSystem->SetCVarBool( "s_useOpenAL", false );
		}
	}
#endif

	bool useOpenAL = cvarSystem->GetCVarBool( "s_useOpenAL" );
	bool useEAX = cvarSystem->GetCVarBool( "s_useEaxReverb" );

#ifdef _XENON
	bool eaxAvailable = ( useOpenAL && soundSystem->IsEAXAvailable() == 1 );
#else
	bool eaxAvailable = false;
	int supportsEax = 0;
	if ( useOpenAL && soundSystem->IsEAXAvailable() == 1 ) {
		eaxAvailable = true;
		supportsEax = 1;
	}
#endif

	bool oldAudioDriver = !common->CanUseOpenAL();

	if ( useEAX && ( oldAudioDriver || !useOpenAL || !eaxAvailable ) ) {
		cvarSystem->SetCVarBool( "s_useEaxReverb", false );
		useEAX = false;
	}
	if ( useOpenAL && oldAudioDriver ) {
		cvarSystem->SetCVarBool( "s_useOpenAL", false );
		useOpenAL = false;
	}

	guiMainMenu->SetStateBool( "oldAudioDriver", oldAudioDriver );
#ifdef _XENON
	guiMainMenu->SetStateBool( "mixeroption", false );
#else
	guiMainMenu->SetStateBool( "mixeroption", openALDLL );
#endif
	guiMainMenu->SetStateBool( "openAL", useOpenAL );
	guiMainMenu->SetStateBool( "supportsEax", eaxAvailable );
	guiMainMenu->SetStateBool( "eax", useEAX );
	guiMainMenu->StateChanged( com_frameTime );
	guiMainMenu->HandleNamedEvent( "UpdateOptions" );
}


/*
==============
idSessionLocal::HandleMainMenuCommands

Executes any commands returned by the gui
==============
*/
#ifdef _XENON
void idSessionLocal::HandleMainMenuCommands( const char *menuCommand ) {		// 0x827FD7F0
	// execute the command from the menu
	int icmd;
	idCmdArgs args;

	args.TokenizeString( menuCommand, false );

	for( icmd = 0; icmd < args.Argc(); ) {
		const char *cmd = args.Argv( icmd++ );

		if ( HandleSaveGameMenuCommand( args, icmd ) ) {
			continue;
		}

		if ( !idStr::Icmp( cmd, "startGame" ) ) {
			vxStats::GetInstance()->suspended = false;
			vxStats::GetInstance()->unknownC0D = false;
			vxStats::GetInstance()->unknownC0E = false;
			// HUMANHEAD: the menu picks which roadhouse branch the new game starts on;
			// the casino needs the roadhouse finished first
			bool wicked = guiMainMenu->State().GetBool( "wicked" );
			bool casino = guiMainMenu->State().GetBool( "casino" );
			if ( wicked ) {
				cvarSystem->SetCVarInteger( "g_wicked", 1 );
				cvarSystem->SetCVarInteger( "g_casino", 0 );
			} else if ( casino && cvarSystem->GetCVarBool( "g_roadhouseCompleted" ) ) {
				cvarSystem->SetCVarInteger( "g_wicked", 0 );
				cvarSystem->SetCVarInteger( "g_casino", 1 );
			} else {
				cvarSystem->SetCVarInteger( "g_wicked", 0 );
				cvarSystem->SetCVarInteger( "g_casino", 0 );
			}
			if ( icmd < args.Argc() ) {
				StartNewGame( args.Argv( icmd++ ), false );
			} else {
				StartNewGame( "feedingtowera", false );
			}
			continue;
		}

		// HUMANHEAD: continue from the most recent save
		if ( !idStr::Icmp( cmd, "resumegame" ) ) {
			idStr lastSave = GetLastSave();
			if ( !lastSave.IsEmpty() ) {
				LoadGame( lastSave.c_str() );
			}
			return;
		}

		if ( !idStr::Icmp( cmd, "quit" ) ) {
			ExitMenu();
			common->Quit();
			return;
		}

		if ( !idStr::Icmp( cmd, "loadMod" ) ) {
			int choice = guiActive->State().GetInt( "modsList_sel_0" );
			if ( choice >= 0 && choice < modsList.Num() ) {
				cvarSystem->SetCVarString( "fs_game", modsList[ choice ] );
				cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "reloadEngine menu\n" );
			}
		}

		if ( !idStr::Icmp( cmd, "UpdateServers" ) ) {
			if ( guiActive->State().GetBool( "lanSet" ) ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "LANScan" );
			} else {
				idAsyncNetwork::GetNETServers();
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "RefreshServers" ) ) {
			if ( guiActive->State().GetBool( "lanSet" ) ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "LANScan" );
			} else {
				idAsyncNetwork::client.GetServerList()->NetScan( );
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "FilterServers" ) ) {
			idAsyncNetwork::client.GetServerList()->ApplyFilter( );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortServerName" ) ) {
			idAsyncNetwork::client.GetServerList()->SetSorting( SORT_SERVERNAME );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortPB" ) ) {
			idAsyncNetwork::client.GetServerList()->SetSorting( SORT_PUNKBUSTER );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortLocked" ) ) {
			idAsyncNetwork::client.GetServerList()->SetSorting( SORT_LOCKED );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortGame" ) ) {
			idAsyncNetwork::client.GetServerList()->SetSorting( SORT_GAME );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortPlayers" ) ) {
			idAsyncNetwork::client.GetServerList()->SetSorting( SORT_PLAYERS );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortPing" ) ) {
			idAsyncNetwork::client.GetServerList()->SetSorting( SORT_PING );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortGameType" ) ) {
			idAsyncNetwork::client.GetServerList()->SetSorting( SORT_GAMETYPE );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortMap" ) ) {
			idAsyncNetwork::client.GetServerList()->SetSorting( SORT_MAP );
			continue;
		}

		if ( !idStr::Icmp( cmd, "serverList" ) ) {
			idAsyncNetwork::client.GetServerList()->GUIUpdateSelected();
			continue;
		}

		if ( !idStr::Icmp( cmd, "LANConnect" ) ) {
			int sel = guiActive->State().GetInt( "serverList_selid_0" ); 
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "Connect %d\n", sel ) );
			return;
		}

		// HUMANHEAD: list the multiplayer player models from the tommy def
		if ( !idStr::Icmp( cmd, "ModelScan" ) ) {
			idStr unused;
			idStr text;
			bool precache = com_precache.GetBool();
			com_precache.SetBool( false );
			const idDecl *decl = declManager->FindType( DECL_ENTITYDEF, "player_tommy_mp", false );
			com_precache.SetBool( precache );
			if ( decl ) {
				idDict &dict = const_cast<idDict &>( static_cast<const idDeclEntityDef *>( decl )->dict );
				// the player models of the downloaded content
				for ( int i = 0; i < xenonContentNames.Num(); i++ ) {
					char line[256];
					strcpy( line, xenonContentNames[ i ].c_str() );
					char *p = line;
					idStr key;
					idStr value;
					vxPak::ParseQuoted( &p, key );
					vxPak::ParseQuoted( &p, value );
					dict.Set( key, value );
				}
				const idKeyValue *kv = dict.MatchPrefix( "model_mp" );
				while ( kv ) {
					idStr numText = kv->GetKey();
					numText.StripLeading( "model_mp" );
					int num = atoi( numText );
					text = dict.GetString( va( "mtr_modelPortrait%d", num ), "guis/assets/menu/questionmark" );
					text = common->GetLanguageDict()->GetString( text );
					guiMainMenu->SetStateString( va( "mp_modelportrait%d", num ), text );
					text = dict.GetString( va( "text_modelname%d", num ) );
					text = common->GetLanguageDict()->GetString( text );
					guiMainMenu->SetStateString( va( "mp_modelname%d", num ), text );
					kv = dict.MatchPrefix( "model_mp", kv );
				}
				int modelNum = cvarSystem->GetCVarInteger( "ui_modelNum" );
				idStr portrait;
				portrait = guiMainMenu->GetStateString( va( "mp_modelportrait%d", modelNum ), "" );
				while ( !portrait.Length() ) {
					modelNum = ( modelNum + 33 ) % 32;
					portrait = guiMainMenu->GetStateString( va( "mp_modelportrait%d", modelNum ), "" );
				}
				guiMainMenu->SetStateString( "mp_currentmodelportrait", guiMainMenu->GetStateString( va( "mp_modelportrait%d", modelNum ), "" ) );
				guiMainMenu->SetStateString( "mp_currentmodelname", guiMainMenu->GetStateString( va( "mp_modelname%d", modelNum ), "" ) );
				guiMainMenu->SetStateString( "mp_currentprofilename", "No Profile" );
				int controller = g_VenomInputControllerID.GetInteger();
				if ( controller == -1 ) {
					controller = 0;
				}
				if ( XUserGetSigninState( controller ) != eXUserSigninState_NotSignedIn ) {
					char profileName[32];
					XUserGetName( controller, profileName, sizeof( profileName ) );
					if ( !profileName[0] ) {
						strcpy( profileName, "No Profile" );
					}
					guiMainMenu->SetStateString( "mp_currentprofilename", profileName );
				}
				const_cast<idDecl *>( decl )->Invalidate();
			}
			continue;
		}

		// steps to the next model that has a portrait and is available
		if ( !idStr::Icmp( cmd, "click_modelList" ) ) {
			if ( icmd >= args.Argc() ) {
				return;
			}
			int step = atoi( args.Argv( icmd++ ) );
			int num = cvarSystem->GetCVarInteger( "ui_ModelNum" );
			idStr found;
			do {
				num = ( step + 32 + num ) % 32;
				found = guiMainMenu->GetStateString( va( "mp_modelportrait%d", num ), "" );
			} while ( !found.Length() || !xenonContentEnabled[ num ] );
			idStr portrait = guiMainMenu->GetStateString( va( "mp_modelportrait%d", num ), "" );
			if ( portrait.Length() ) {
				cvarSystem->SetCVarInteger( "ui_modelNum", num );
				guiMainMenu->SetStateString( "mp_currentmodelportrait", portrait );
				guiMainMenu->SetStateString( "mp_currentmodelname", guiMainMenu->GetStateString( va( "mp_modelname%d", num ), "" ) );
				guiMainMenu->SetStateString( "mp_currentprofilename", "No Profile" );
				int controller = g_VenomInputControllerID.GetInteger();
				if ( controller == -1 ) {
					controller = 0;
				}
				if ( XUserGetSigninState( controller ) != eXUserSigninState_NotSignedIn ) {
					char profileName[32];
					XUserGetName( controller, profileName, sizeof( profileName ) );
					if ( !profileName[0] ) {
						strcpy( profileName, "No Profile" );
					}
					guiMainMenu->SetStateString( "mp_currentprofilename", profileName );
				}
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "MAPScan" ) ) {
			const char *gametype = cvarSystem->GetCVarString( "si_gameType" );
			if ( gametype == NULL || *gametype == 0 || idStr::Icmp( gametype, "singleplayer" ) == 0 ) {
				gametype = "Deathmatch";
			}

			int i, num;
			idStr si_map = cvarSystem->GetCVarString("si_map");
			const idDict *dict;

			// HUMANHEAD: reading the map decls must not precache them
			bool precache = cvarSystem->GetCVarBool( "com_precache" );
			cvarSystem->SetCVarBool( "com_precache", false );

			char name[32];
			int controller = g_VenomInputControllerID.GetInteger();
			if ( controller == -1 ) {
				controller = 0;
			}
			if ( XUserGetSigninState( controller ) != eXUserSigninState_NotSignedIn ) {
				XUserGetName( controller, name, 32 );
				if ( !name[0] ) {
					strcpy( name, "No Profile" );
				}
				cvarSystem->SetCVarString( "si_name", name );
			} else {
				cvarSystem->SetCVarString( "si_name", "No Profile" );
			}
			xenonNumMaps = 0;
			if ( !idStr::Icmp( args.Argv( icmd++ ), "1" ) ) {
				cvarSystem->SetCVarInteger( "si_mapNumber", 0 );
				cvarSystem->SetCVarInteger( "si_filter_mapNumber", -1 );
				cvarSystem->SetCVarString( "si_gametype", "deathmatch" );
				cvarSystem->SetCVarString( "si_filter_gametype", "any" );
			}

			guiMainMenu_MapList->Clear();
			guiMainMenu_MapList->SetSelection( 0 );
			num = fileSystem->GetNumMaps();
			for ( i = 0; i < num; i++ ) {
				dict = fileSystem->GetMapDecl( i );
				if ( dict && dict->GetBool( gametype ) ) {
					const char *mapName = dict->GetString( "name" );
					if ( mapName[ 0 ] == '\0' ) {
						mapName = dict->GetString( "path" );
					}
					mapName = common->GetLanguageDict()->GetString( mapName );
					if ( vxLive::GetInstance()->MapIndex( mapName ) ) {
						guiMainMenu_MapList->Add( i, mapName );
						xenonMaps[ xenonNumMaps++ ] = i;
						if ( !si_map.Icmp( dict->GetString( "path" ) ) ) {
							guiMainMenu_MapList->SetSelection( guiMainMenu_MapList->Num() - 1 );
						}
					}
				}
			}
			i = guiMainMenu_MapList->GetSelection( NULL, 0 );
			if ( i >= 0 ) {
				dict = fileSystem->GetMapDecl( i);
			} else {
				dict = NULL;
			}
			cvarSystem->SetCVarString( "si_map", ( dict ? dict->GetString( "path" ) : "" ) );
			cvarSystem->SetCVarBool( "com_precache", precache );

			// set the current level shot
			UpdateMPLevelShot();
			continue;
		}

		if ( !idStr::Icmp( cmd, "click_mapList" ) ) {
			int mapNum = guiMainMenu_MapList->GetSelection( NULL, 0 );
			const idDict *dict = fileSystem->GetMapDecl( mapNum );
			if ( dict ) {
				cvarSystem->SetCVarString( "si_map", dict->GetString( "path" ) );
			}
			UpdateMPLevelShot();
			continue;
		}

		if ( !idStr::Icmp( cmd, "UnlatchPad" ) ) {
			g_VenomInputLatched.SetBool( false );
		}

		if ( !idStr::Icmp( cmd, "venom_changeTeam" ) ) {
			if ( !idStr::Icmp( cvarSystem->GetCVarString( "si_gameType" ), "Team DM" ) && !cvarSystem->GetCVarBool( "si_rankedMatch" ) ) {
				const char *team = cvarSystem->GetCVarString( "ui_team" );
				vxLive::GetInstance()->SetTeam( team[0] == 'R' ? 1 : 0 );
			}
		}

		if ( !idStr::Icmp( cmd, "venom_leaveLobby" ) ) {
			idStr unused = args.Argv( icmd++ );
			vxLive::GetInstance()->EndSession( true, false );
		}

		// downloaded content
		if ( !idStr::Icmp( cmd, "checkMarketPlaceClosed" ) ) {
			if ( !xenonUserState.systemUIOpen ) {
				ACTIVE_CONTROLLER();
				fileSystem->VenomStartContent( controller );
				guiMainMenu->HandleNamedEvent( "MarketPlaceDone" );
			}
		}

		if ( !idStr::Icmp( cmd, "updateEnumerateMarketplace" ) ) {
			ULONGLONG mask;
			ACTIVE_CONTROLLER();
			if ( fileSystem->VenomPollContent( controller, &mask ) ) {
				xenonUserState.SetUnknown74( 1 );
				guiMainMenu->HandleNamedEvent( "MarketPlaceDone2" );
			}
		}

		// leaderboards
		if ( !idStr::Icmp( cmd, "venom_clearStats" ) ) {
			int flags;
			if ( cvarSystem->GetCVarBool( "si_rankedMatch" ) ) {
				flags = VX_LB_RANKED | VX_LB_BOARD_A | 4;
			} else {
				flags = VX_LB_UNRANKED | VX_LB_BOARD_A | 4;
			}
			flags |= VX_LB_ALL_PLAYERS;
			xenonSaveGame.SetLeaderboardFlags( flags );
			xenonSaveGame.SetFirstRow( 0 );
			ClearStatsLists();
		}

		if ( !idStr::Icmp( cmd, "venom_startLoadStats" ) ) {
			ClearStatsLists();
			xenonSaveGame.ClearRows();
			xenonSaveGame.ReadLeaderboard( xenonSaveGame.GetFirstRow(), VX_LEADERBOARD_ROWS );
			guiMainMenu->HandleNamedEvent( "venom_AsyncStart" );
			guiMainMenu->SetStateString( "AsyncString", common->GetLanguageDict()->GetString( "#str_16431" ) );
			guiMainMenu->SetStateBool( "AsyncCancel", true );
		}

		if ( !idStr::Icmp( cmd, "venom_cycleStats" ) ) {
			int flags = xenonSaveGame.ToggleFilter( atoi( args.Argv( icmd++ ) ) );
			switch ( flags & VX_LB_VIEW_MASK ) {
				case 1:
					guiMainMenu->SetStateString( "leaderboardTime", common->GetLanguageDict()->GetString( "#str_16326" ) );
					break;
				case 2:
					guiMainMenu->SetStateString( "leaderboardTime", common->GetLanguageDict()->GetString( "#str_16327" ) );
					break;
				case 4:
					guiMainMenu->SetStateString( "leaderboardTime", common->GetLanguageDict()->GetString( "#str_16325" ) );
					break;
			}
			if ( flags & VX_LB_BOARD_A ) {
				guiMainMenu->SetStateString( "leaderboardType", common->GetLanguageDict()->GetString( "#str_16048" ) );
			} else {
				guiMainMenu->SetStateString( "leaderboardType", common->GetLanguageDict()->GetString( "#str_16049" ) );
			}
			if ( flags & VX_LB_ALL_PLAYERS ) {
				guiMainMenu->SetStateString( "leaderboardFilter", common->GetLanguageDict()->GetString( "#str_16433" ) );
			} else {
				guiMainMenu->SetStateString( "leaderboardFilter", common->GetLanguageDict()->GetString( "#str_16434" ) );
			}
		}

		if ( !idStr::Icmp( cmd, "venom_updateLoadStats" ) ) {
			int result = xenonSaveGame.PollLeaderboard();
			if ( result == 2 ) {
				guiMainMenu->HandleNamedEvent( "venom_AsyncEnd" );
				if ( xenonUserState.signinToggled ) {
					xenonMenuReason.reason = 6;
					xenonMenuReason.param = 6;
				} else {
					xenonMenuReason.reason = 8;
					xenonMenuReason.param = 4;
				}
			} else if ( result != -1 ) {
				char rank[8];
				for ( int i = 0; i < xenonSaveGame.GetNumRows(); i++ ) {
					vxLeaderboardRow_t *row = xenonSaveGame.GetRow( i );
					rank[0] = '-';
					rank[1] = '\0';
					if ( row->rank > 0 ) {
						sprintf( rank, "%d", row->rank );
					}
					const char *text = va( "%s\t\t%s\t%d\t%d\t%d", rank, row->name.c_str(), row->column6, row->column7, row->rating );
					guiMainMenu_StatsList1a->Add( i, text );
					guiMainMenu_StatsList1b->Add( i, va( "%s\t\t%s\t%d\t%s", rank, row->name.c_str(), row->skill, xenonSaveGame.SkillText( row->skill ) ) );
					guiMainMenu_StatsList1c->Add( i, va( "%s\t\t%s\t%d\t%d\t%d", rank, row->name.c_str(), row->column2, row->column4, row->column3 ) );
					guiMainMenu_StatsList1d->Add( i, va( "%s\t\t%s\t%d\t%d\t", rank, row->name.c_str(), row->column1, row->column5 ) );
				}
				// the local player
				vxLeaderboardRow_t *row = xenonSaveGame.GetLocalRow();
				rank[0] = '-';
				rank[1] = '\0';
				if ( row->rank > 0 ) {
					sprintf( rank, "%d", row->rank );
				}
				guiMainMenu_StatsList2a->Add( 0, va( "%s\t\t%s\t%d\t%d\t%d", rank, row->name.c_str(), row->column6, row->column7, row->rating ) );
				guiMainMenu_StatsList2b->Add( 0, va( "%s\t\t%s\t%d\t%s", rank, row->name.c_str(), row->skill, xenonSaveGame.SkillText( row->skill ) ) );
				guiMainMenu_StatsList2c->Add( 0, va( "%s\t\t%s\t%d\t%d\t%d", rank, row->name.c_str(), row->column2, row->column4, row->column3 ) );
				guiMainMenu_StatsList2d->Add( 0, va( "%s\t\t%s\t%d\t%d\t", rank, row->name.c_str(), row->column1, row->column5 ) );
				guiMainMenu_StatsList1a->SetSelection( 0 );
				guiMainMenu_StatsList1b->SetSelection( 0 );
				guiMainMenu_StatsList1c->SetSelection( 0 );
				guiMainMenu_StatsList1d->SetSelection( 0 );
				guiMainMenu->HandleNamedEvent( "venom_AsyncEnd" );
			}
		}

		// the lobby and the scoreboard after a match
		if ( !idStr::Icmp( cmd, "venom_setupLobby" ) ) {
			xenonPlayerList.Clear();
			if ( cvarSystem->GetCVarBool( "net_LANServer" ) ) {
				vxLive::GetInstance()->HostSystemLink();
			} else {
				vxLive::GetInstance()->HostMatch();
			}
		}

		if ( !idStr::Icmp( cmd, "venom_setupScoreboard" ) ) {
			int teamGame = vxLive::GetInstance()->GameTypeIndex( cvarSystem->GetCVarString( "si_gameType" ) ) == 3;
			xenonPlayerList.SetScoreboardOrder( teamGame );
			if ( teamGame ) {
				if ( xenonPlayerList.GetTeamScore( 0 ) == xenonPlayerList.GetTeamScore( 1 ) ) {
					guiMainMenu->SetStateString( "scoreboardinfo1", common->GetLanguageDict()->GetString( "#str_16440" ) );
				} else {
					const char *team = common->GetLanguageDict()->GetString( xenonPlayerList.GetTeamScore( 0 ) > xenonPlayerList.GetTeamScore( 1 ) ? "#str_16368" : "#str_16369" );
					guiMainMenu->SetStateString( "scoreboardinfo1", va( common->GetLanguageDict()->GetString( "#str_16372" ), team ) );
				}
			} else if ( xenonPlayerList.GetNumRows() < 2 ) {
				guiMainMenu->SetStateString( "scoreboardinfo1", " " );
			} else {
				if ( xenonPlayerList.GetScore( xenonPlayerList.GetRow( 0 ) ) == xenonPlayerList.GetScore( xenonPlayerList.GetRow( 1 ) )
					&& xenonPlayerList.GetDeaths( xenonPlayerList.GetRow( 0 ) ) == xenonPlayerList.GetDeaths( xenonPlayerList.GetRow( 1 ) ) ) {
					guiMainMenu->SetStateString( "scoreboardinfo1", common->GetLanguageDict()->GetString( "#str_16440" ) );
				} else {
					const char *name = xenonPlayerList.GetName( xenonPlayerList.GetRow( 0 ) );
					guiMainMenu->SetStateString( "scoreboardinfo1", va( common->GetLanguageDict()->GetString( "#str_16372" ), name ) );
				}
			}
		}

		if ( !idStr::Icmp( cmd, "venom_updateScoreboard" ) ) {
			int select = -1;
			int current = guiMainMenu_ScoreList->VenomGetSelectionIndex();
			if ( current != -1 ) {
				current = guiMainMenu_ScoreList->GetSelection( NULL, 0 );
			}
			for ( int i = 0; i < xenonPlayerList.GetNumRows(); i++ ) {
				int row = xenonPlayerList.GetRow( i );
				switch ( row ) {
					case VX_ROW_TEAM1:
						guiMainMenu_ScoreList->Add( 103, va( "^1%s\t\t\t\tmtr_blank", common->GetLanguageDict()->GetString( "#str_16368" ) ) );
						break;
					case VX_ROW_TEAM0:
						guiMainMenu_ScoreList->Add( 102, va( "^4%s\t\t\t\tmtr_blank", common->GetLanguageDict()->GetString( "#str_16369" ) ) );
						break;
					case VX_ROW_SPACE:
						guiMainMenu_ScoreList->Add( 101, " \t\t\t\tmtr_blank" );
						break;
					default:
						if ( select == -1 ) {
							select = i;
						}
						if ( current == row ) {
							select = i;
						}
						guiMainMenu_ScoreList->Add( row, va( "%s\t%d\t%d\t%d\t%s", xenonPlayerList.GetDisplayName( row ),
							xenonPlayerList.GetScore( row ), xenonPlayerList.GetDeaths( row ), xenonPlayerList.GetScoreboardValue( row ),
							xenonPlayerList.CheckTalking( xenonPlayerList.GetDisplayXuid( row ) ) ? "mtr_speaking" : "mtr_silent" ) );
						break;
				}
			}
			guiMainMenu_ScoreList->SetSelection( select );
		}

		if ( !idStr::Icmp( cmd, "venom_displayMarketplace" ) ) {
			DWORD user = g_VenomInputControllerID.GetInteger();
			if ( user == -1 ) {
				user = 0;
			}
			XShowMarketplaceUI( user, 0, 0, (DWORD)-1 );
		}

		if ( !idStr::Icmp( cmd, "venom_permitStorage" ) ) {
			int controller = g_VenomInputControllerID.GetInteger();
			if ( controller == -1 ) {
				controller = 0;
			}
			BOOL allowed = FALSE;
			XUserCheckPrivilege( controller, XPRIVILEGE_MULTIPLAYER_SESSIONS, &allowed );
			xenonUserState.unknown70 = allowed;
			if ( allowed ) {
				guiMainMenu->SetStateBool( "mpPrivilegeOverride", false );
			} else {
				guiMainMenu->SetStateBool( "mpPrivilegeOverride", true );
			}
			guiMainMenu->SetStateBool( "LANLocked", false );
			XUSER_SIGNIN_STATE state = XUserGetSigninState( controller );
			if ( state == eXUserSigninState_NotSignedIn ) {
				guiMainMenu->SetStateInt( "storageLocked", 0 );
				guiMainMenu->SetStateBool( "LANLocked", true );
			} else if ( state == eXUserSigninState_SignedInLocally ) {
				guiMainMenu->SetStateInt( "storageLocked", 1 );
			} else if ( !xenonUserState.liveConnected ) {
				guiMainMenu->SetStateInt( "storageLocked", 3 );
			} else {
				guiMainMenu->SetStateInt( "storageLocked", 2 );
			}
		}

		if ( !idStr::Icmp( cmd, "venom_resetSoundVolumes" ) ) {
			cvarSystem->SetCVarInteger( "s_volume_dB", -4 );
			cvarSystem->SetCVarInteger( "s_Musicvolume_dB", -4 );
			cvarSystem->SetCVarInteger( "s_Speechvolume_dB", -8 );
			g_subtitles.SetBool( xenonUserState.language != XC_LANGUAGE_ENGLISH );
		}

		if ( !idStr::Icmp( cmd, "venom_resetVideoSettings" ) ) {
			cvarSystem->SetCVarFloat( "r_brightness", 1.0f );
			cvarSystem->SetCVarFloat( "r_gamma", 1.0f );
		}

		if ( !idStr::Icmp( cmd, "venom_updateLobby" ) ) {
			int current = guiMainMenu_LobbyList->VenomGetSelectionIndex();
			if ( current != -1 ) {
				current = guiMainMenu_LobbyList->GetSelection( NULL, 0 );
			}
			guiMainMenu_LobbyList->Clear();
			int teamGame = vxLive::GetInstance()->GameTypeIndex( cvarSystem->GetCVarString( "si_gameType" ) ) == 3;
			guiMainMenu->SetStateBool( "teamSet", teamGame != 0 );
			xenonPlayerList.SetLobbyOrder( teamGame );

			int select = -1;
			for ( int i = 0; i < xenonPlayerList.GetNumRows(); i++ ) {
				int row = xenonPlayerList.GetRow( i );
				switch ( row ) {
					case VX_ROW_TEAM1:
						guiMainMenu_LobbyList->Add( 103, va( "^1%s\tmtr_blank\tmtr_blank\tmtr_blank", common->GetLanguageDict()->GetString( "#str_16368" ) ) );
						break;
					case VX_ROW_TEAM0:
						guiMainMenu_LobbyList->Add( 102, va( "^4%s\tmtr_blank\tmtr_blank\tmtr_blank", common->GetLanguageDict()->GetString( "#str_16369" ) ) );
						break;
					case VX_ROW_SPACE:
						guiMainMenu_LobbyList->Add( 101, " \tmtr_blank\tmtr_blank\tmtr_blank" );
						break;
					default: {
						if ( select == -1 ) {
							select = i;
						}
						if ( current == row ) {
							select = i;
						}
						const char *warning = xenonPlayerList.GetUnknown888( row ) ? "mtr_warning" : "mtr_blank";
						const char *talking = xenonPlayerList.CheckTalking( (char)row ) ? "mtr_speaking" : "mtr_silent";
						const char *ready = xenonPlayerList.IsReady( row ) ? "mtr_ready" : "mtr_unready";
						guiMainMenu_LobbyList->Add( row, va( "%s\t%s\t%s\t%s", xenonPlayerList.GetName( row ), ready, talking, warning ) );
						break;
					}
				}
			}
			guiMainMenu_LobbyList->SetSelection( select );

			guiMainMenu->SetStateString( "lobbyinfo1a", va( "%s %d", common->GetLanguageDict()->GetString( "#str_01982" ), si_fragLimit.GetInteger() ) );
			int timeLimit = si_timeLimit.GetInteger();
			if ( timeLimit == 0 ) {
				const char *noLimit = common->GetLanguageDict()->GetString( "#str_16458" );
				guiMainMenu->SetStateString( "lobbyinfo1b", va( "%s : %s", common->GetLanguageDict()->GetString( "#str_01983" ), noLimit ) );
			} else {
				guiMainMenu->SetStateString( "lobbyinfo1b", va( "%s %d", common->GetLanguageDict()->GetString( "#str_01983" ), timeLimit ) );
			}

			int map = vxLive::GetInstance()->MapIndex( cvarSystem->GetCVarString( "si_map" ) );
			if ( map < 0 ) {
				guiMainMenu->SetStateString( "lobbyinfo1c", common->GetLanguageDict()->GetString( "#str_07186" ) );
			} else {
				for ( int i = 0; i < xenonNumMaps; i++ ) {
					int num = xenonMaps[ i ];
					const idDict *dict = fileSystem->GetMapDecl( num );
					if ( dict ) {
						const char *mapName = dict->GetString( "name" );
						if ( mapName[0] == '\0' ) {
							mapName = dict->GetString( "path" );
						}
						mapName = common->GetLanguageDict()->GetString( mapName );
						idStr path = dict->GetString( "path" );
						idStr file = path;
						file.StripPath();
						if ( !path.Icmp( cvarSystem->GetCVarString( "si_map" ) ) || !file.Icmp( cvarSystem->GetCVarString( "si_map" ) ) ) {
							cvarSystem->SetCVarString( "si_mapName", dict->GetString( "name" ) );
							cvarSystem->SetCVarInteger( "si_mapNumber", i );
							guiMainMenu->SetStateString( "lobbyinfo1c", common->GetLanguageDict()->GetString( cvarSystem->GetCVarString( "si_mapName" ) ) );
							break;
						}
					}
				}
			}
			if ( vxLive::GetInstance()->teamVoice ) {
				if ( map < 0 ) {
					guiMainMenu->SetStateString( "lobbyinfo2", common->GetLanguageDict()->GetString( "#str_16463" ) );
				} else {
					guiMainMenu->SetStateString( "lobbyinfo2", common->GetLanguageDict()->GetString( "#str_16371" ) );
				}
			} else {
				guiMainMenu->SetStateString( "lobbyinfo2", common->GetLanguageDict()->GetString( "#str_16370" ) );
			}
		}

		// keep the selection on the players, in the direction the user moved
		if ( !idStr::Icmp( cmd, "venom_validateLobbySelection" ) ) {
			int step = atoi( args.Argv( icmd++ ) );
			int row = guiMainMenu_LobbyList->VenomGetSelectionIndex();
			do {
				int player = xenonPlayerList.GetRow( row );
				if ( player == VX_SCORE_NONE ) {
					row--;
					step = -1;
				} else {
					if ( player >= 0 ) {
						break;
					}
					if ( row == 0 && step == -1 ) {
						step = 1;
					}
					row += step;
				}
			} while ( row >= 0 );
			if ( row != guiMainMenu_LobbyList->VenomGetSelectionIndex() ) {
				guiMainMenu_LobbyList->SetSelection( row );
			}
		}

		if ( !idStr::Icmp( cmd, "venom_validateScoreboardSelection" ) ) {
			int step = atoi( args.Argv( icmd++ ) );
			int row = guiMainMenu_ScoreList->VenomGetSelectionIndex();
			do {
				if ( xenonPlayerList.GetRow( row ) >= 0 ) {
					break;
				}
				if ( row == 0 && step == -1 ) {
					step = 1;
				}
				row += step;
			} while ( row >= 0 );
			if ( row != guiMainMenu_ScoreList->VenomGetSelectionIndex() ) {
				guiMainMenu_ScoreList->SetSelection( row );
			}
		}

		// a viewer for the loading screens
		if ( !idStr::Icmp( cmd, "venom_loadtest_prevmap" ) ) {
			xenonLoadTestMap = ( xenonLoadTestMap + 1 ) % 22;
			sessLocal.LoadTestGui( xenonLoadTestMap, xenonLoadTestString, xenonLoadTestCategory );
		}

		if ( !idStr::Icmp( cmd, "venom_loadtest_nextmap" ) ) {
			xenonLoadTestMap = ( xenonLoadTestMap + 21 ) % 22;
			sessLocal.LoadTestGui( xenonLoadTestMap, xenonLoadTestString, xenonLoadTestCategory );
		}

		if ( !idStr::Icmp( cmd, "venom_loadtest_prevstring" ) ) {
			xenonLoadTestString = ( xenonLoadTestString + 1 ) % 256;
			sessLocal.LoadTestGui( xenonLoadTestMap, xenonLoadTestString, xenonLoadTestCategory );
		}

		if ( !idStr::Icmp( cmd, "venom_loadtest_nextstring" ) ) {
			xenonLoadTestString = ( xenonLoadTestString + 255 ) % 256;
			sessLocal.LoadTestGui( xenonLoadTestMap, xenonLoadTestString, xenonLoadTestCategory );
		}

		if ( !idStr::Icmp( cmd, "venom_loadtest_prevcategory" ) ) {
			xenonLoadTestCategory = ( xenonLoadTestCategory + 1 ) % 256;
			sessLocal.LoadTestGui( xenonLoadTestMap, xenonLoadTestString, xenonLoadTestCategory );
		}

		if ( !idStr::Icmp( cmd, "venom_loadtest_nextcategory" ) ) {
			xenonLoadTestCategory = ( xenonLoadTestCategory + 255 ) % 256;
			sessLocal.LoadTestGui( xenonLoadTestMap, xenonLoadTestString, xenonLoadTestCategory );
		}

		if ( !idStr::Icmp( cmd, "venom_loadtest_randomise" ) ) {
			xenonLoadTestMap = rand() % 22;
			xenonLoadTestString = rand() % 256;
			xenonLoadTestCategory = rand() % 256;
			sessLocal.LoadTestGui( xenonLoadTestMap, xenonLoadTestString, xenonLoadTestCategory );
		}

		if ( !idStr::Icmp( cmd, "venom_mapList" ) ) {
			int num = cvarSystem->GetCVarInteger( "si_mapNumber" );
			if ( num == -1 ) {
				num = xenonNumMaps - 1;
				cvarSystem->SetCVarInteger( "si_mapNumber", num );
			} else if ( num == xenonNumMaps ) {
				num = 0;
				cvarSystem->SetCVarInteger( "si_mapNumber", num );
			}
			const idDict *dict = fileSystem->GetMapDecl( xenonMaps[ num ] );
			if ( dict ) {
				const char *mapName = dict->GetString( "name" );
				if ( mapName[0] == '\0' ) {
					mapName = dict->GetString( "path" );
				}
				idStr upper = common->GetLanguageDict()->GetString( mapName );
				upper.ToUpper();
				cvarSystem->SetCVarString( "si_mapName", upper );
				cvarSystem->SetCVarString( "si_map", dict->GetString( "path" ) );
			}
			UpdateMPLevelShot();
			continue;
		}

		if ( !idStr::Icmp( cmd, "venom_mapListFromName" ) ) {
			for ( int i = 0; i < xenonNumMaps; i++ ) {
				const idDict *dict = fileSystem->GetMapDecl( xenonMaps[ i ] );
				if ( dict ) {
					const char *mapName = dict->GetString( "name" );
					if ( mapName[0] == '\0' ) {
						mapName = dict->GetString( "path" );
					}
					mapName = common->GetLanguageDict()->GetString( mapName );
					idStr path = dict->GetString( "path" );
					idStr file = path;
					file.StripPath();
					if ( !path.Icmp( cvarSystem->GetCVarString( "si_map" ) ) || !file.Icmp( cvarSystem->GetCVarString( "si_map" ) ) ) {
						cvarSystem->SetCVarString( "si_mapName", dict->GetString( "name" ) );
						cvarSystem->SetCVarInteger( "si_mapNumber", i );
						UpdateMPLevelShot();
						break;
					}
				}
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "venom_filter_mapList" ) ) {
			int num = cvarSystem->GetCVarInteger( "si_filter_mapNumber" );
			if ( num == -2 ) {
				num = xenonNumMaps - 1;
				cvarSystem->SetCVarInteger( "si_filter_mapNumber", num );
			} else if ( num == xenonNumMaps ) {
				num = -1;
				cvarSystem->SetCVarInteger( "si_filter_mapNumber", num );
			}
			if ( num == -1 ) {
				cvarSystem->SetCVarString( "si_mapName", "ANY" );
				cvarSystem->SetCVarString( "si_map", "ANY" );
			} else {
				const idDict *dict = fileSystem->GetMapDecl( xenonMaps[ num ] );
				if ( dict ) {
					const char *mapName = dict->GetString( "name" );
					if ( mapName[0] == '\0' ) {
						mapName = dict->GetString( "path" );
					}
					idStr upper = common->GetLanguageDict()->GetString( mapName );
					upper.ToUpper();
					cvarSystem->SetCVarString( "si_mapName", upper );
					cvarSystem->SetCVarString( "si_map", dict->GetString( "path" ) );
				}
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "venom_filterRanked" ) ) {
			idStr ranked = args.Argv( icmd++ );
			cvarSystem->SetCVarBool( "si_rankedMatch", ranked != "0" );
			guiMainMenu->SetStateBool( "rankedFilter", ranked != "0" );
		}

		if ( !idStr::Icmp( cmd, "venom_filterType" ) ) {
			idStr type = args.Argv( icmd++ );
			cvarSystem->SetCVarString( "si_gameType", type == "1" ? "Team DM" : "Deathmatch" );
			cvarSystem->SetCVarString( "si_filter_gameType", type == "1" ? "Team DM" : "Deathmatch" );
		}

		if ( !idStr::Icmp( cmd, "venom_QuickMatch" ) ) {
			char name[32];
			XenonSetServerName( name );
			cvarSystem->SetCVarInteger( "si_mapNumber", 0 );
			cvarSystem->SetCVarString( "si_gametype", "deathmatch" );
			cvarSystem->SetCVarInteger( "si_filter_mapNumber", -1 );
			cvarSystem->SetCVarInteger( "si_filter_maxPlayers", -1 );
			cvarSystem->SetCVarInteger( "si_filter_teamDamage", -1 );
			cvarSystem->SetCVarString( "si_filter_gameType", "any" );
			cvarSystem->SetCVarString( "si_map", "" );
			vxLive::GetInstance()->unknown202C = true;
			idAsyncNetwork::GetNETServers();
		}

		if ( !idStr::Icmp( cmd, "venom_inviteAccepted" ) ) {
			xenonUserState.inviteAccepted = 1;
			xenonMenuReason.reason = 5;
			xenonMenuReason.param = 0;
		}

		if ( !idStr::Icmp( cmd, "venom_showplayerlist" ) ) {
			ACTIVE_CONTROLLER();
			XShowFriendsUI( controller );
		}

		if ( !idStr::Icmp( cmd, "venom_inviteMatch" ) ) {
			char name[32];
			int controller = g_VenomInputControllerID.GetInteger();
			if ( controller == -1 ) {
				controller = 0;
			}
			if ( XUserGetSigninState( controller ) != eXUserSigninState_NotSignedIn ) {
				XUserGetName( controller, name, 32 );
				if ( !name[0] ) {
					strcpy( name, "No Profile" );
				}
				cvarSystem->SetCVarString( "si_name", name );
			} else {
				cvarSystem->SetCVarString( "si_name", "No Profile" );
			}
			guiMainMenu->HandleNamedEvent( "ServerGood" );
			vxLive::GetInstance()->JoinMatch( 0, true );
		}

		if ( !idStr::Icmp( cmd, "venom_LANCreate" ) ) {
			cvarSystem->SetCVarBool( "net_LANServer", true );
			cvarSystem->SetCVarInteger( "net_serverDedicated", 0 );
			cvarSystem->SetCVarInteger( "si_pure", 0 );
			XenonSetServerMap();
		}

		if ( !idStr::Icmp( cmd, "venom_resetAvatar" ) ) {
			cvarSystem->SetCVarInteger( "ui_modelnum", 0 );
		}

		if ( !idStr::Icmp( cmd, "venom_checkMapOK" ) ) {
			ULONGLONG content = vxLive::GetInstance()->MapContent( cvarSystem->GetCVarString( "si_map" ) );
			if ( vxLive::GetInstance()->NumPeersWithout( content ) ) {
				guiMainMenu->HandleNamedEvent( "mapWarning" );
			} else {
				guiMainMenu->HandleNamedEvent( "mapOK" );
			}
		}

		if ( !idStr::Icmp( cmd, "venom_LiveLobbyJoin" ) ) {
			int result;
			if ( vxLive::GetInstance()->unknown202C ) {
				result = vxLive::GetInstance()->quickResult;
			} else {
				result = vxLive::GetInstance()->SelectedResult();
			}
			xenonPlayerList.Clear();
			if ( idAsyncNetwork::client.serverList.GetListGUI()->Num() ) {
				ULONGLONG content = vxLive::GetInstance()->ResultContent( result );
				if ( ( content & ~vxLive::GetInstance()->local.contentMask ) & 0xFFFFFFFF ) {
					guiMainMenu->HandleNamedEvent( "ContentBad" );
				} else if ( !xenonMapKnown[ result ] ) {
					guiMainMenu->HandleNamedEvent( "ContentBad" );
				} else {
					int model = cvarSystem->GetCVarInteger( "ui_modelnum" );
					ULONGLONG bit = 1;
					if ( model > 13 ) {
						bit <<= model - 14;
					}
					if ( model > 13 && !( bit & content ) ) {
						guiMainMenu->HandleNamedEvent( "ContentWarning" );
					} else if ( cvarSystem->GetCVarBool( "net_LANServer" ) ) {
						cvarSystem->SetCVarBool( "net_LANServer", true );
						vxLive::GetInstance()->JoinSystemLink( result );
						guiMainMenu->HandleNamedEvent( "ServerGood" );
					} else {
						cvarSystem->SetCVarBool( "net_LANServer", false );
						if ( vxLive::GetInstance()->unknown202C ) {
							vxLive::GetInstance()->JoinMatch( 0, false );
							guiMainMenu->HandleNamedEvent( "ServerGood" );
						} else {
							vxLive::GetInstance()->JoinMatch( result, false );
							guiMainMenu->HandleNamedEvent( "ServerGood" );
						}
					}
				}
			} else {
				guiMainMenu->HandleNamedEvent( "ServerBad" );
			}
		}

		if ( !idStr::Icmp( cmd, "venom_showHostGamercard" ) ) {
			if ( !cvarSystem->GetCVarBool( "net_LANServer" ) && idAsyncNetwork::client.serverList.GetListGUI()->Num() ) {
				int result = vxLive::GetInstance()->SelectedResult();
				int controller = g_VenomInputControllerID.GetInteger();
				if ( controller == -1 ) {
					controller = 0;
				}
				XShowGamerCardUI( controller, xenonSearchHosts.FindHost( result ) );
			}
		}

		if ( !idStr::Icmp( cmd, "venom_LobbyCount" ) ) {
			if ( !vxLive::GetInstance()->unknown202C && !idAsyncNetwork::client.serverList.GetListGUI()->Num() ) {
				guiMainMenu->HandleNamedEvent( "ServerBad" );
			}
		}

		if ( !idStr::Icmp( cmd, "venom_LiveLobbyCreate" ) ) {
			cvarSystem->SetCVarBool( "net_LANServer", false );
			cvarSystem->SetCVarInteger( "net_serverDedicated", 0 );
			cvarSystem->SetCVarInteger( "si_pure", 0 );
			XenonSetServerMap();
		}

		if ( !idStr::Icmp( cmd, "venom_LiveCreate" ) ) {
			ExitMenu();
			cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "SpawnServer\n" );
			return;
		}

		if ( !idStr::Icmp( cmd, "venom_refreshLANServers" ) ) {
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "LANScan" );
			guiMainMenu->SetStateString( "serverlist_sel_0", "0" );
			guiMainMenu->SetStateString( "serverlist_selid_0", "0" );
			continue;
		}

		if ( !idStr::Icmp( cmd, "venom_refreshLiveServers" ) ) {
			vxLive::GetInstance()->unknown202C = false;
			idAsyncNetwork::GetNETServers();
			guiMainMenu->SetStateString( "serverlist_sel_0", "0" );
			guiMainMenu->SetStateString( "serverlist_selid_0", "0" );
			continue;
		}

		// where the autosaves go
		if ( !idStr::Icmp( cmd, "venom_changeAutosaveDevice" ) ) {
			xenonSaveGame.SelectAutosaveDevice( 1 );
		}

		if ( !idStr::Icmp( cmd, "venom_updateAutosaveDevice" ) ) {
			int result = xenonSaveGame.PollAutosaveDevice();
			if ( result == -1 ) {
				guiMainMenu->HandleNamedEvent( "AutosaveAborted" );
			} else if ( result == 1 ) {
				guiMainMenu->HandleNamedEvent( "AutosaveChosen" );
				Autosave();
			}
		}

		if ( !idStr::Icmp( cmd, "venom_updateAutosaveDevice2" ) ) {
			guiMainMenu->HandleNamedEvent( "AutosaveChosen2" );
		}

		if ( !idStr::Icmp( cmd, "venom_CardLock" ) ) {
			xenonUserState.unknown8D = ( atoi( args.Argv( icmd++ ) ) == 1 ) ? true : false;
		}

		if ( !idStr::Icmp( cmd, "venom_CardRemoved" ) ) {
			guiMainMenu->HandleNamedEvent( "CardRemoved" );
		}

		// load the newest save
		if ( !idStr::Icmp( cmd, "venom_resumeGame_start" ) ) {
			if ( xenonSaveGame.GetState() < 0 ) {
				xenonSaveGame.StartEnumerate();
			}
		}

		if ( !idStr::Icmp( cmd, "venom_resumeGame_update" ) ) {
			unsigned int count;
			if ( xenonSaveGame.GetState() == 0 && xenonSaveGame.PollEnumerate( (int *)&count ) ) {
				if ( count ) {
					xenonSaveGame.StartNewest( 0 );
					guiActive->HandleNamedEvent( "ResumeScanComplete" );
				} else {
					guiActive->HandleNamedEvent( "ResumeScanAborted" );
				}
			}
		}

		if ( !idStr::Icmp( cmd, "venom_resumeGame_update2" ) ) {
			if ( xenonSaveGame.GetState() == -1 ) {
				int newest = xenonSaveGame.PollNewest( 0 );
				if ( newest != -2 ) {
					if ( newest == -1 ) {
						guiActive->HandleNamedEvent( "ResumeScanAborted" );
					} else if ( newest == -3 ) {
						if ( xenonSaveGame.DeviceRemoved() ) {
							guiActive->HandleNamedEvent( "StorageRemoved" );
						} else {
							guiActive->HandleNamedEvent( "ActionFailed" );
						}
					} else {
						int size = VX_SAVE_SIZE;
						xenonAutosaveBuffer = Mem_Alloc( size );
						if ( xenonAutosaveBuffer ) {
							if ( xenonSaveGame.GetContent( newest )->szFileName[0] ) {
								xenonSaveGame.StartLoad( newest );
							}
						} else {
							common->FatalError( "No memory to allocate save buffer.\n" );
						}
					}
				}
			} else {
				static BOOL isCreator;
				if ( xenonSaveGame.PollLoad( xenonSaveGame.GetSlot(), xenonAutosaveBuffer, &xenonSaveSize, &isCreator ) ) {
					int size = xenonSaveSize;
					if ( size != 0 && size != -1 ) {
						sessLocal.ReadSaveGame( xenonAutosaveBuffer, &size );
						if ( !isCreator && !vxStats::GetInstance()->suspended ) {
							vxStats::GetInstance()->suspended = true;	// no achievements from somebody else's save
						}
					} else {
						guiActive->HandleNamedEvent( "StorageRemoved" );
					}
					if ( xenonAutosaveBuffer ) {
						Mem_Free( xenonAutosaveBuffer );
						xenonAutosaveBuffer = NULL;
					}
				}
			}
		}

		if ( !idStr::Icmp( cmd, "inetConnect" ) ) {
			const char	*s = guiMainMenu->State().GetString( "inetGame" );

			if ( !s || s[0] == 0 ) {
				// don't put the menu away if there isn't a valid selection
				continue;
			}

			cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "connect %s", s ) );
			return;
		}

		if ( !idStr::Icmp( cmd, "close" ) ) {
			// if we aren't in a game, the menu can't be closed
			if ( mapSpawned ) {
				ExitMenu();
			}
			xenonMenuButtonDelay = 30;
			continue;
		}

		// HUMANHEAD: save the current bindings as a named profile
		if ( !idStr::Icmp( cmd, "saveProfile" ) ) {
			idStr name = guiActive->State().GetString( "saveProfileName" );
			if ( name.Length() ) {
				name.DefaultFileExtension( ".binds" );
				sessLocal.ScrubSaveGameFileName( name );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "writebindings %s", name.c_str() ) );
				guiActive->SetStateString( "saveProfileName", "" );
			}
		} else if ( !idStr::Icmp( cmd, "deleteProfile" ) ) {
			char name[40];
			profileListGUI->GetSelection( name, sizeof( name ) );
			idStr fileName = name;
			fileName.DefaultFileExtension( ".binds" );
			fileSystem->RemoveFile( fileName );
			guiActive->StateChanged( com_frameTime );
		} else if ( !idStr::Icmp( cmd, "loadProfile" ) ) {
			char name[40];
			profileListGUI->GetSelection( name, sizeof( name ) );
			idStr fileName = name;
			fileName.DefaultFileExtension( ".binds" );
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "execnow %s", fileName.c_str() ) );
			guiActive->SetKeyBindingNames();
		} else if ( !idStr::Icmp( cmd, "updateProfileInfo" ) ) {
			char name[40];
			profileListGUI->GetSelection( name, sizeof( name ) );
			guiActive->SetStateString( "saveProfileName", name );
			guiActive->StateChanged( com_frameTime );
		} else if ( !idStr::Icmp( cmd, "scanforprofiles" ) ) {
			idFileList *files = fileSystem->ListFiles( "", ".binds" );
			idStrList profiles = files->GetList();
			fileSystem->FreeFileList( files );
			idStr name;
			profileListGUI->Clear();
			profileListGUI->SetSelection( 0 );
			for ( int i = 0; i < profiles.Num(); i++ ) {
				name = profiles[i];
				name.StripFileExtension();
				profileListGUI->Add( i, name );
			}
		} else if ( !idStr::Icmp( cmd, "resetgame" ) ) {
			cvarSystem->MenuResetFlaggedVariables( CVAR_GAME );
			guiActive->HandleNamedEvent( "cvar read game" );
			continue;
		} else if ( !idStr::Icmp( cmd, "resetvideo" ) ) {
			cvarSystem->MenuResetFlaggedVariables( CVAR_RENDERER );
			guiActive->HandleNamedEvent( "cvar read render" );
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "setMachineSpec\n" );

			// make sure any r_brightness change takes effect
			float bright = cvarSystem->GetCVarFloat( "r_brightness" );
			cvarSystem->SetCVarFloat( "r_brightness", 0.0f );
			cvarSystem->SetCVarFloat( "r_brightness", bright );

			guiActive->SetStateInt( "com_imageQuality", 3 );
			guiActive->HandleNamedEvent( "videoupdated" );
			continue;
		} else if ( !idStr::Icmp( cmd, "resetaudio" ) ) {
			cvarSystem->MenuResetFlaggedVariables( CVAR_SOUND );
			guiActive->HandleNamedEvent( "cvar read sound" );
			continue;
		} else if ( !idStr::Icmp( cmd, "resetbindings" ) ) {
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "execnow default.cfg" );
			guiMainMenu->SetKeyBindingNames();
			continue;
		}

		if ( !idStr::Icmp( cmd, "bind" ) ) {
			if ( args.Argc() - icmd >= 2 ) {
				int key = atoi( args.Argv( icmd++ ) );
				idStr bind = args.Argv( icmd++ );
				if ( idKeyInput::NumBinds( bind ) >= 2 && !idKeyInput::KeyIsBoundTo( key, bind ) ) {
					idKeyInput::UnbindBinding( bind );
				}
				idKeyInput::SetBinding( key, bind );
				guiMainMenu->SetKeyBindingNames();
			}
			continue;
		}

		// without a channel, the sounds take turns on channels 4 to 7
		if ( !idStr::Icmp( cmd, "play" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv( icmd++ );
				int channel = nextChannel++;
				if ( nextChannel == 8 ) {
					nextChannel = 4;
				}
				if ( snd.Length() == 1 ) {
					channel = atoi( snd );
					snd = args.Argv( icmd++ );
				}
				menuSoundWorld->PlayShaderDirectly( snd, channel );
			}
			continue;
		}

		// HUMANHEAD: fixed-channel variants of play, plus a music channel that can be stopped
		if ( !idStr::Icmp( cmd, "play1" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv( icmd++ );
				menuSoundWorld->PlayShaderDirectly( snd, 1 );
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "play2" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv( icmd++ );
				menuSoundWorld->PlayShaderDirectly( snd, 2 );
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "music" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv( icmd++ );
				menuSoundWorld->PlayShaderDirectly( snd, 3 );
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "stopmusic" ) ) {
			menuSoundWorld->StopAllSounds();
			continue;
		}

		// triggered from mainmenu or mpmain
		if ( !idStr::Icmp( cmd, "sound" ) ) {
			idStr vcmd;
			if ( args.Argc() - icmd >= 1 ) {
				vcmd = args.Argv( icmd++ );
			}
			// HUMANHEAD: every audio change restarts the sound system behind a wait box
			// and refreshes the audio options page
			if ( !vcmd.Icmp( "init" ) ) {
				UpdateSoundOptions();
			} else if ( !vcmd.Icmp( "system" ) ) {
				MessageBox( MSG_WAIT, common->GetLanguageDict()->GetString( "#str_09002" ), common->GetLanguageDict()->GetString( "#str_09003" ) );
				UpdateScreen();
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "s_restart\n" );
				UpdateSoundOptions();
				StopBox();
			} else if ( !vcmd.Icmp( "device" ) ) {
				MessageBox( MSG_WAIT, common->GetLanguageDict()->GetString( "#str_09002" ), common->GetLanguageDict()->GetString( "#str_09003" ) );
				UpdateScreen();
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "s_restart\n" );
				UpdateSoundOptions();
				StopBox();
			} else if ( !vcmd.Icmp( "eax" ) ) {
				MessageBox( MSG_WAIT, common->GetLanguageDict()->GetString( "#str_09002" ), common->GetLanguageDict()->GetString( "#str_09003" ) );
				UpdateScreen();
				if ( cvarSystem->GetCVarBool( "s_useEAXReverb" ) ) {
					switch ( soundSystem->IsEAXAvailable() ) {
					case -1:
						cvarSystem->SetCVarBool( "s_useEAXReverb", false );
						// disabled
						MessageBox( MSG_OK, common->GetLanguageDict()->GetString( "#str_07233" ), common->GetLanguageDict()->GetString( "#str_07231" ), true );
						break;
					case 0:
						cvarSystem->SetCVarBool( "s_useEAXReverb", false );
						// not available
						MessageBox( MSG_OK, common->GetLanguageDict()->GetString( "#str_07232" ), common->GetLanguageDict()->GetString( "#str_07231" ), true );
						break;
					case 2:
						// OpenAL subsystem load failed
						MessageBox( MSG_OK, common->GetLanguageDict()->GetString( "#str_07238" ), common->GetLanguageDict()->GetString( "#str_07231" ), true );
						break;
					}
				}
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "s_restart\n" );
				UpdateSoundOptions();
				StopBox();
			} else if ( !vcmd.Icmp( "speakers" ) ) {
				int old = cvarSystem->GetCVarInteger( "s_numberOfSpeakers" );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "s_restart\n" );
				if ( old != cvarSystem->GetCVarInteger( "s_numberOfSpeakers" ) ) {
					MessageBox( MSG_OK, common->GetLanguageDict()->GetString( "#str_04142" ), common->GetLanguageDict()->GetString( "#str_04141" ), true );
				}
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "video" ) ) {
			idStr vcmd;
			if ( args.Argc() - icmd >= 1 ) {
				vcmd = args.Argv( icmd++ );
			}

			if ( idStr::Icmp( vcmd, "recommended" ) == 0 ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "setMachineSpec\n" );
			}

			if ( idStr::Icmp( vcmd, "restart" )  == 0) {
				guiActive->HandleNamedEvent( "cvar write render" );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "vid_restart\n" );
			}

			continue;
		}

		if ( !idStr::Icmp( cmd, "clearBind" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idKeyInput::UnbindBinding( args.Argv( icmd++ ) );
				guiMainMenu->SetKeyBindingNames();
			}
			continue;
		}

		// FIXME: obsolete
		if ( !idStr::Icmp( cmd, "chatdone" ) ) {
			idStr temp = guiActive->State().GetString( "chattext" );
			temp += "\r";
			guiActive->SetStateString( "chattext", "" );
			continue;
		}

		// HUMANHEAD: web links leave fullscreen first
		if ( !idStr::Icmp( cmd, "http" ) ) {
			idStr vcmd;
			if ( args.Argc() - icmd >= 1 ) {
				vcmd = args.Argv( icmd++ );
			}
			if ( cvarSystem->GetCVarBool( "r_fullscreen" ) ) {
				cvarSystem->SetCVarBool( "r_fullscreen", false );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "vid_restart\n" );
			}
			if ( !vcmd.Icmp( "drivers" ) ) {
				sys->OpenURL( "http://www.prey.com", false );
			} else if ( !vcmd.Icmp( "sounddriver" ) ) {
				sys->OpenURL( "http://www.creative.com/language.asp?sDestUrl=/support/downloads", false );
			} else if ( !vcmd.Icmp( "prey" ) ) {
				sys->OpenURL( "http://www.prey.com", false );
			}
			continue;
		}

		if ( !idStr::Icmp ( cmd, "exec" ) ) {

			//Backup the language so we can restore it after defaults.
			idStr lang = cvarSystem->GetCVarString("sys_lang");

			cmdSystem->BufferCommandText( CMD_EXEC_NOW, args.Argv( icmd++ ) );
			if ( idStr::Icmp( "cvar_restart", args.Argv( icmd - 1 ) ) == 0 ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "exec default.cfg" );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "setMachineSpec\n" );

				//Make sure that any r_brightness changes take effect
				float bright = cvarSystem->GetCVarFloat("r_brightness");
				cvarSystem->SetCVarFloat("r_brightness", 0.0f);
				cvarSystem->SetCVarFloat("r_brightness", bright);

				//Force user info modified after a reset to defaults
				cvarSystem->SetModifiedFlags(CVAR_USERINFO);

				guiActive->SetStateInt( "com_imageQuality", 3 );
				guiActive->HandleNamedEvent( "videoupdated" );

				//Restore the language
				cvarSystem->SetCVarString("sys_lang", lang);

			}
			continue;
		}

		if ( !idStr::Icmp ( cmd, "loadBinds" ) ) {
			guiMainMenu->SetKeyBindingNames();
			continue;
		}
		
		if ( !idStr::Icmp( cmd, "systemCvars" ) ) {
			guiActive->HandleNamedEvent( "cvar read render" );
			guiActive->HandleNamedEvent( "cvar read sound" );
			continue;
		}

		if ( !idStr::Icmp( cmd, "SetCDKey" ) ) {
			// we can't do this from inside the HandleMainMenuCommands code, otherwise the message box stuff gets confused
			cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "promptKey\n" );
			continue;
		}

		if ( !idStr::Icmp( cmd, "CheckUpdate" ) ) {
			idAsyncNetwork::client.SendVersionCheck();
			SetPbMenuGuiVars();
			continue;
		}

		if ( !idStr::Icmp( cmd, "CheckUpdate2" ) ) {
			idAsyncNetwork::client.SendVersionCheck( true );
			continue;
		}

		if ( !idStr::Icmp( cmd, "checkKeys" ) ) {
			// not a strict check so you silently auth in the background without bugging the user
			if ( !session->CDKeysAreValid( false ) ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "promptKey force" );
				cmdSystem->ExecuteCommandBuffer();
			}
			continue;
		}

		// triggered from mainmenu or mpmain
		if ( !idStr::Icmp( cmd, "punkbuster" ) ) {
			idStr vcmd;
			if ( args.Argc() - icmd >= 1 ) {
				vcmd = args.Argv( icmd++ );
			}
			// filtering PB based on enabled/disabled
			idAsyncNetwork::client.GetServerList()->ApplyFilter( );
			SetPbMenuGuiVars();
			continue;
		}

		// ask for a sign-in once
		if ( !idStr::Icmp( cmd, "showProfiles" ) ) {
			cvarSystem->SetCVarInteger( "s_volume_dB", -4 );
			cvarSystem->SetCVarInteger( "s_Musicvolume_dB", -4 );
			cvarSystem->SetCVarInteger( "s_Speechvolume_dB", -8 );
			ACTIVE_CONTROLLER();
			if ( XUserGetSigninState( controller ) == eXUserSigninState_NotSignedIn ) {
				if ( xenonUserState.unknown24 == -1 ) {
					XShowSigninUI( 1, 0 );
					xenonUserState.SetUnknown24( 0 );
					guiActive->HandleNamedEvent( "ProfilePending" );
				}
			} else {
				guiActive->HandleNamedEvent( "ProfileSelected" );
			}
		}

		if ( !idStr::Icmp( cmd, "venom_waitForProfile" ) ) {
			if ( xenonUserState.unknown24 == 1 ) {
				xenonUserState.SetUnknown24( -1 );
				xenonUserState.SigninChanged( FALSE );
				guiActive->HandleNamedEvent( "ProfileSelected" );
			}
		}

		// every level, for testing
		if ( !idStr::Icmp( cmd, "listLevels" ) ) {
			for ( int i = 0; i < 22; i++ ) {
				guiActive->SetStateString( va( "LevelList_item_%d", i ), xenonLevelNames[ i ] );
			}
			guiActive->StateChanged( com_frameTime, true );
		}

		if ( !idStr::Icmp( cmd, "startLevel" ) ) {
			cvarSystem->SetCVarString( "si_gameType", "singleplayer" );
			int level = guiActive->State().GetInt( "LevelList_sel_0" );
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "devmap %s\n", xenonLevelMaps[ level ] ) );
		}

		// only team games have team damage
		if ( !idStr::Icmp( cmd, "venom_CheckTeamDamageSetting" ) ) {
			const char *gameType;
			if ( !idStr::Icmp( args.Argv( icmd++ ), "0" ) ) {
				gameType = cvarSystem->GetCVarString( "si_gameType" );
			} else {
				gameType = cvarSystem->GetCVarString( "si_filter_gameType" );
			}
			if ( !idStr::Icmp( gameType, "Team DM" ) || !idStr::Icmp( gameType, "Any" ) ) {
				guiActive->HandleNamedEvent( "TeamDamagePermitted" );
			} else {
				guiActive->HandleNamedEvent( "TeamDamageDenied" );
				cvarSystem->SetCVarInteger( "si_teamDamage", 0 );
				cvarSystem->SetCVarInteger( "si_filter_teamDamage", -1 );
			}
		}
	}
}
#else
void idSessionLocal::HandleMainMenuCommands( const char *menuCommand ) {
	// execute the command from the menu
	int icmd;
	idCmdArgs args;

	args.TokenizeString( menuCommand, false );

	for( icmd = 0; icmd < args.Argc(); ) {
		const char *cmd = args.Argv( icmd++ );

		if ( HandleSaveGameMenuCommand( args, icmd ) ) {
			continue;
		}

		
		if ( !idStr::Icmp( cmd, "startGame" ) ) {
			// HUMANHEAD: the menu picks which roadhouse branch the new game starts on;
			// the casino needs the roadhouse finished first
			int wicked = guiMainMenu->State().GetInt( "wicked" );
			int casino = guiMainMenu->State().GetInt( "casino" );
			if ( wicked ) {
				cvarSystem->SetCVarInteger( "g_wicked", 1 );
				cvarSystem->SetCVarInteger( "g_casino", 0 );
			} else if ( casino && cvarSystem->GetCVarBool( "g_roadhouseCompleted" ) ) {
				cvarSystem->SetCVarInteger( "g_wicked", 0 );
				cvarSystem->SetCVarInteger( "g_casino", 1 );
			} else {
				cvarSystem->SetCVarInteger( "g_wicked", 0 );
				cvarSystem->SetCVarInteger( "g_casino", 0 );
			}
			if ( icmd < args.Argc() ) {
				StartNewGame( args.Argv( icmd++ ), false );
			} else {
				StartNewGame( "feedingtowerc", false );
			}
			continue;
		}

		// HUMANHEAD: continue from the most recent save
		if ( !idStr::Icmp( cmd, "resumegame" ) ) {
			idStr lastSave = GetLastSave();
			if ( !( lastSave == "" ) ) {
				LoadGame( lastSave.c_str() );
			}
			return;
		}

		if ( !idStr::Icmp( cmd, "quit" ) ) {
			ExitMenu();
			common->Quit();
			return;
		}

		if ( !idStr::Icmp( cmd, "loadMod" ) ) {
			int choice = guiActive->State().GetInt( "modsList_sel_0" );
			if ( choice >= 0 && choice < modsList.Num() ) {
				cvarSystem->SetCVarString( "fs_game", modsList[ choice ] );
				cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "reloadEngine menu\n" );
			}
		}

		if ( !idStr::Icmp( cmd, "UpdateServers" ) ) {
			if ( guiActive->State().GetBool( "lanSet" ) ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "LANScan" );
			} else {
				idAsyncNetwork::GetNETServers();
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "RefreshServers" ) ) {
			if ( guiActive->State().GetBool( "lanSet" ) ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "LANScan" );
			} else {
				idAsyncNetwork::client.serverList.NetScan( );
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "FilterServers" ) ) {
			idAsyncNetwork::client.serverList.ApplyFilter( );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortServerName" ) ) {
			idAsyncNetwork::client.serverList.SetSorting( SORT_SERVERNAME );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortPB" ) ) {
			idAsyncNetwork::client.serverList.SetSorting( SORT_PUNKBUSTER );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortLocked" ) ) {
			idAsyncNetwork::client.serverList.SetSorting( SORT_LOCKED );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortGame" ) ) {
			idAsyncNetwork::client.serverList.SetSorting( SORT_GAME );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortPlayers" ) ) {
			idAsyncNetwork::client.serverList.SetSorting( SORT_PLAYERS );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortPing" ) ) {
			idAsyncNetwork::client.serverList.SetSorting( SORT_PING );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortGameType" ) ) {
			idAsyncNetwork::client.serverList.SetSorting( SORT_GAMETYPE );
			continue;
		}

		if ( !idStr::Icmp( cmd, "sortMap" ) ) {
			idAsyncNetwork::client.serverList.SetSorting( SORT_MAP );
			continue;
		}

		if ( !idStr::Icmp( cmd, "serverList" ) ) {
			idAsyncNetwork::client.serverList.GUIUpdateSelected();
			continue;
		}

		if ( !idStr::Icmp( cmd, "LANConnect" ) ) {
			int sel = guiActive->State().GetInt( "serverList_selid_0" ); 
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "Connect %d\n", sel ) );
			return;
		}

		// HUMANHEAD: list the multiplayer player models from the tommy def
		if ( !idStr::Icmp( cmd, "ModelScan" ) ) {
			idStr unused;
			idStr text;
			bool precache = com_precache.GetBool();
			com_precache.SetBool( false );
			const idDecl *decl = declManager->FindType( DECL_ENTITYDEF, "player_tommy_mp", false );
			com_precache.SetBool( precache );
			if ( decl ) {
				const idDict &dict = static_cast<const idDeclEntityDef *>( decl )->dict;
				const idKeyValue *kv = dict.MatchPrefix( "model_mp" );
				while ( kv ) {
					idStr numText = kv->GetKey();
					numText.StripLeading( "model_mp" );
					int num = atoi( numText );
					text = dict.GetString( va( "mtr_modelPortrait%d", num ), "guis/assets/menu/questionmark" );
					guiMainMenu->SetStateString( va( "mp_modelportrait%d", num ), text );
					text = dict.GetString( va( "text_modelname%d", num ) );
					text = common->GetLanguageDict()->GetString( text );
					guiMainMenu->SetStateString( va( "mp_modelname%d", num ), text );
					kv = dict.MatchPrefix( "model_mp", kv );
				}
				int modelNum = cvarSystem->GetCVarInteger( "ui_modelNum" );
				guiMainMenu->SetStateString( "mp_currentmodelportrait", guiMainMenu->GetStateString( va( "mp_modelportrait%d", modelNum ), "" ) );
				guiMainMenu->SetStateString( "mp_currentmodelname", guiMainMenu->GetStateString( va( "mp_modelname%d", modelNum ), "" ) );
				const_cast<idDecl *>( decl )->Invalidate();	// XENON: MSVC rejects the call through a const pointer
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "click_modelList" ) ) {
			if ( icmd < args.Argc() ) {
				int num = atoi( args.Argv( icmd++ ) );
				idStr portrait = guiMainMenu->GetStateString( va( "mp_modelportrait%d", num ), "" );
				if ( portrait.Length() ) {
					cvarSystem->SetCVarInteger( "ui_modelNum", num );
					guiMainMenu->SetStateString( "mp_currentmodelportrait", portrait );
					guiMainMenu->SetStateString( "mp_currentmodelname", guiMainMenu->GetStateString( va( "mp_modelname%d", num ), "" ) );
				}
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "MAPScan" ) ) {
			const char *gametype = cvarSystem->GetCVarString( "si_gameType" );
			if ( gametype == NULL || *gametype == 0 || idStr::Icmp( gametype, "singleplayer" ) == 0 ) {
				gametype = "Deathmatch";
			}

			int i, num;
			idStr si_map = cvarSystem->GetCVarString("si_map");
			const idDict *dict;

			// HUMANHEAD: reading the map decls must not precache them
			bool precache = cvarSystem->GetCVarBool( "com_precache" );
			cvarSystem->SetCVarBool( "com_precache", false );

			guiMainMenu_MapList->Clear();
			guiMainMenu_MapList->SetSelection( 0 );
			num = fileSystem->GetNumMaps();
			for ( i = 0; i < num; i++ ) {
				dict = fileSystem->GetMapDecl( i );
				if ( dict && dict->GetBool( gametype ) ) {
					const char *mapName = dict->GetString( "name" );
					if ( mapName[ 0 ] == '\0' ) {
						mapName = dict->GetString( "path" );
					}
					mapName = common->GetLanguageDict()->GetString( mapName );
					guiMainMenu_MapList->Add( i, mapName );
					if ( !si_map.Icmp( dict->GetString( "path" ) ) ) {
						guiMainMenu_MapList->SetSelection( guiMainMenu_MapList->Num() - 1 );
					}
				}
			}
			i = guiMainMenu_MapList->GetSelection( NULL, 0 );
			if ( i >= 0 ) {
				dict = fileSystem->GetMapDecl( i);
			} else {
				dict = NULL;
			}
			cvarSystem->SetCVarString( "si_map", ( dict ? dict->GetString( "path" ) : "" ) );
			cvarSystem->SetCVarBool( "com_precache", precache );

			// set the current level shot
			UpdateMPLevelShot();
			continue;
		}

		if ( !idStr::Icmp( cmd, "click_mapList" ) ) {
			int mapNum = guiMainMenu_MapList->GetSelection( NULL, 0 );
			const idDict *dict = fileSystem->GetMapDecl( mapNum );
			if ( dict ) {
				cvarSystem->SetCVarString( "si_map", dict->GetString( "path" ) );
			}
			UpdateMPLevelShot();
			continue;
		}

		if ( !idStr::Icmp( cmd, "inetConnect" ) ) {
			const char	*s = guiMainMenu->State().GetString( "inetGame" );

			if ( !s || s[0] == 0 ) {
				// don't put the menu away if there isn't a valid selection
				continue;
			}

			cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "connect %s", s ) );
			return;
		}

		if ( !idStr::Icmp( cmd, "startMultiplayer" ) ) {
			int dedicated = guiActive->State().GetInt( "dedicated" );
			cvarSystem->SetCVarBool( "net_LANServer", guiActive->State().GetBool( "server_type" ) );
			if ( gui_configServerRate.GetInteger() > 0 ) {
				// guess the best rate for upstream, number of internet clients
				if ( gui_configServerRate.GetInteger() == 5 || cvarSystem->GetCVarBool( "net_LANServer" ) ) {
					cvarSystem->SetCVarInteger( "net_serverMaxClientRate", 32000 );	// HUMANHEAD: Prey's rates, from the Mac binary
				} else {
					// internet players
					int n_clients = cvarSystem->GetCVarInteger( "si_maxPlayers" );
					if ( !dedicated ) {
						n_clients--;
					}
					int maxclients = 0;
					switch ( gui_configServerRate.GetInteger() ) {
						case 1:
							cvarSystem->SetCVarInteger( "net_serverMaxClientRate", 12000 );
							maxclients = 2;
							break;
						case 2:
							cvarSystem->SetCVarInteger( "net_serverMaxClientRate", 14000 );
							maxclients = 3;
							break;
						case 3:
							cvarSystem->SetCVarInteger( "net_serverMaxClientRate", 18000 );
							maxclients = 4;
							break;
						case 4:
							cvarSystem->SetCVarInteger( "net_serverMaxClientRate", 24000 );
							maxclients = 4;
							break;
						default:
							cvarSystem->SetCVarInteger( "net_serverMaxClientRate", 32000 );
							maxclients = 8;
							break;
					}
					if ( n_clients > maxclients ) {
						if ( MessageBox( MSG_OKCANCEL, va( common->GetLanguageDict()->GetString( "#str_04315" ), dedicated ? maxclients : Min( 8, maxclients + 1 ) ), common->GetLanguageDict()->GetString( "#str_04316" ), true, "OK" )[ 0 ] == '\0' ) {
							continue;
						}
						cvarSystem->SetCVarInteger( "si_maxPlayers", dedicated ? maxclients : Min( 8, maxclients + 1 ) );
					}
				}
			}

			if ( !dedicated && !cvarSystem->GetCVarBool( "net_LANServer" ) && cvarSystem->GetCVarInteger("si_maxPlayers") > 4 ) {
				// "Dedicated server mode is recommended for internet servers with more than 4 players. Continue in listen mode?"
				if ( !MessageBox( MSG_YESNO, common->GetLanguageDict()->GetString ( "#str_00625" ), common->GetLanguageDict()->GetString ( "#str_00626" ), true, "yes" )[ 0 ] ) {
					continue;
				}
			}

			if ( dedicated ) {
				cvarSystem->SetCVarInteger( "net_serverDedicated", 1 );
			} else {
				cvarSystem->SetCVarInteger( "net_serverDedicated", 0 );
			}



			ExitMenu();
			// may trigger a reloadEngine - APPEND
			cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "SpawnServer\n" );
			return;
		}

		if ( !idStr::Icmp( cmd, "close" ) ) {
			// if we aren't in a game, the menu can't be closed
			if ( mapSpawned ) {
				ExitMenu();
			}
#ifdef _XENON
			xenonMenuButtonDelay = 30;
#endif
			continue;
		}

		// HUMANHEAD: save the current bindings as a named profile
		if ( !idStr::Icmp( cmd, "saveProfile" ) ) {
			idStr name = guiActive->State().GetString( "saveProfileName" );
			if ( name.Length() ) {
				name.DefaultFileExtension( ".binds" );
				sessLocal.ScrubSaveGameFileName( name );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "writebindings %s", name.c_str() ) );
				guiActive->SetStateString( "saveProfileName", "" );
			}
		} else if ( !idStr::Icmp( cmd, "deleteProfile" ) ) {
			char name[40];
			profileListGUI->GetSelection( name, sizeof( name ) );
			idStr fileName = name;
			fileName.DefaultFileExtension( ".binds" );
			fileSystem->RemoveFile( fileName );
			guiActive->StateChanged( com_frameTime );
		} else if ( !idStr::Icmp( cmd, "loadProfile" ) ) {
			char name[40];
			profileListGUI->GetSelection( name, sizeof( name ) );
			idStr fileName = name;
			fileName.DefaultFileExtension( ".binds" );
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, va( "execnow %s", fileName.c_str() ) );
			guiActive->SetKeyBindingNames();
		} else if ( !idStr::Icmp( cmd, "updateProfileInfo" ) ) {
			char name[40];
			profileListGUI->GetSelection( name, sizeof( name ) );
			guiActive->SetStateString( "saveProfileName", name );
			guiActive->StateChanged( com_frameTime );
		} else if ( !idStr::Icmp( cmd, "scanforprofiles" ) ) {
			// HUMANHEAD: fill the profile list with every .binds file
			idStrList profiles;
			idFileList *files = fileSystem->ListFiles( "", ".binds" );
			profiles = files->GetList();
			fileSystem->FreeFileList( files );
			idStr name;
			profileListGUI->Clear();
			profileListGUI->SetSelection( 0 );
			for ( int i = 0; i < profiles.Num(); i++ ) {
				name = profiles[i];
				name.StripFileExtension();
				profileListGUI->Add( i, name );
			}
		} else if ( !idStr::Icmp( cmd, "resetgame" ) ) {
			// HUMANHEAD: the options pages reset their own group of cvars
			cvarSystem->MenuResetFlaggedVariables( CVAR_GAME );
			guiActive->HandleNamedEvent( "cvar read game" );
			continue;
		} else if ( !idStr::Icmp( cmd, "resetvideo" ) ) {
			cvarSystem->MenuResetFlaggedVariables( CVAR_RENDERER );
			guiActive->HandleNamedEvent( "cvar read render" );
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "setMachineSpec\n" );

			// make sure any r_brightness change takes effect
			float bright = cvarSystem->GetCVarFloat( "r_brightness" );
			cvarSystem->SetCVarFloat( "r_brightness", 0.0f );
			cvarSystem->SetCVarFloat( "r_brightness", bright );

			guiActive->SetStateInt( "com_imageQuality", com_imageQuality.GetInteger() );
			guiActive->HandleNamedEvent( "videoupdated" );
			continue;
		} else if ( !idStr::Icmp( cmd, "resetaudio" ) ) {
			cvarSystem->MenuResetFlaggedVariables( CVAR_SOUND );
			guiActive->HandleNamedEvent( "cvar read sound" );
			continue;
		} else if ( !idStr::Icmp( cmd, "resetbindings" ) ) {
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "execnow default.cfg" );
			guiMainMenu->SetKeyBindingNames();
			continue;
		}

		if ( !idStr::Icmp( cmd, "bind" ) ) {
			if ( args.Argc() - icmd >= 2 ) {
				int key = atoi( args.Argv( icmd++ ) );
				idStr bind = args.Argv( icmd++ );
				if ( idKeyInput::NumBinds( bind ) >= 2 && !idKeyInput::KeyIsBoundTo( key, bind ) ) {
					idKeyInput::UnbindBinding( bind );
				}
				idKeyInput::SetBinding( key, bind );
				guiMainMenu->SetKeyBindingNames();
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

		// HUMANHEAD: fixed-channel variants of play, plus a music channel that can be stopped
		if ( !idStr::Icmp( cmd, "play1" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv( icmd++ );
				menuSoundWorld->PlayShaderDirectly( snd, 1 );
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "play2" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv( icmd++ );
				menuSoundWorld->PlayShaderDirectly( snd, 2 );
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "music" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idStr snd = args.Argv( icmd++ );
				menuSoundWorld->PlayShaderDirectly( snd, 3 );
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "stopmusic" ) ) {
			menuSoundWorld->StopAllSounds();
			continue;
		}

		// triggered from mainmenu or mpmain
		if ( !idStr::Icmp( cmd, "sound" ) ) {
			idStr vcmd;
			if ( args.Argc() - icmd >= 1 ) {
				vcmd = args.Argv( icmd++ );
			}
			// HUMANHEAD: every audio change restarts the sound system behind a wait box
			// and refreshes the audio options page
			if ( !vcmd.Icmp( "init" ) ) {
				UpdateSoundOptions();
			} else if ( !vcmd.Icmp( "system" ) ) {
				MessageBox( MSG_WAIT, common->GetLanguageDict()->GetString( "#str_09002" ), common->GetLanguageDict()->GetString( "#str_09003" ) );
				UpdateScreen();
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "s_restart\n" );
				UpdateSoundOptions();
				StopBox();
			} else if ( !vcmd.Icmp( "device" ) ) {
				MessageBox( MSG_WAIT, common->GetLanguageDict()->GetString( "#str_09002" ), common->GetLanguageDict()->GetString( "#str_09003" ) );
				UpdateScreen();
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "s_restart\n" );
				UpdateSoundOptions();
				StopBox();
			} else if ( !vcmd.Icmp( "eax" ) ) {
				MessageBox( MSG_WAIT, common->GetLanguageDict()->GetString( "#str_09002" ), common->GetLanguageDict()->GetString( "#str_09003" ) );
				UpdateScreen();
				if ( cvarSystem->GetCVarBool( "s_useEAXReverb" ) ) {
					switch ( soundSystem->IsEAXAvailable() ) {
					case -1:
						cvarSystem->SetCVarBool( "s_useEAXReverb", false );
						// disabled
						MessageBox( MSG_OK, common->GetLanguageDict()->GetString( "#str_07233" ), common->GetLanguageDict()->GetString( "#str_07231" ), true );
						break;
					case 0:
						cvarSystem->SetCVarBool( "s_useEAXReverb", false );
						// not available
						MessageBox( MSG_OK, common->GetLanguageDict()->GetString( "#str_07232" ), common->GetLanguageDict()->GetString( "#str_07231" ), true );
						break;
					case 2:
						// OpenAL subsystem load failed
						MessageBox( MSG_OK, common->GetLanguageDict()->GetString( "#str_07238" ), common->GetLanguageDict()->GetString( "#str_07231" ), true );
						break;
					}
				}
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "s_restart\n" );
				UpdateSoundOptions();
				StopBox();
			} else if ( !vcmd.Icmp( "speakers" ) ) {
				int old = cvarSystem->GetCVarInteger( "s_numberOfSpeakers" );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "s_restart\n" );
				if ( old != cvarSystem->GetCVarInteger( "s_numberOfSpeakers" ) ) {
					// a message that doesn't mention the windows control panel
					MessageBox( MSG_OK, common->GetLanguageDict()->GetString( "#str_07230" ), common->GetLanguageDict()->GetString( "#str_04141" ), true );
				}
			}
			continue;
		}

		if ( !idStr::Icmp( cmd, "video" ) ) {
			idStr vcmd;
			if ( args.Argc() - icmd >= 1 ) {
				vcmd = args.Argv( icmd++ );
			}

			int oldSpec = com_imageQuality.GetInteger();

			if ( idStr::Icmp( vcmd, "low" ) == 0 ) {
				com_imageQuality.SetInteger( 0 );
			} else if ( idStr::Icmp( vcmd, "medium" ) == 0 ) {
				com_imageQuality.SetInteger( 1 );
			} else  if ( idStr::Icmp( vcmd, "high" ) == 0 ) {
				com_imageQuality.SetInteger( 2 );
			} else if ( idStr::Icmp( vcmd, "recommended" ) == 0 ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "setMachineSpec\n" );
			}

			if ( oldSpec != com_imageQuality.GetInteger() ) {
				guiActive->SetStateInt( "com_imageQuality", com_imageQuality.GetInteger() );
				guiActive->StateChanged( com_frameTime );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "execImageQuality\n" );
			}

			if ( idStr::Icmp( vcmd, "restart" )  == 0) {
				guiActive->HandleNamedEvent( "cvar write render" );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "vid_restart\n" );
			}

			continue;
		}

		if ( !idStr::Icmp( cmd, "clearBind" ) ) {
			if ( args.Argc() - icmd >= 1 ) {
				idKeyInput::UnbindBinding( args.Argv( icmd++ ) );
				guiMainMenu->SetKeyBindingNames();
			}
			continue;
		}

		// FIXME: obsolete
		if ( !idStr::Icmp( cmd, "chatdone" ) ) {
			idStr temp = guiActive->State().GetString( "chattext" );
			temp += "\r";
			guiActive->SetStateString( "chattext", "" );
			continue;
		}

		// HUMANHEAD: web links leave fullscreen first
		if ( !idStr::Icmp( cmd, "http" ) ) {
			idStr vcmd;
			if ( args.Argc() - icmd >= 1 ) {
				vcmd = args.Argv( icmd++ );
			}
			if ( cvarSystem->GetCVarBool( "r_fullscreen" ) ) {
				cvarSystem->SetCVarBool( "r_fullscreen", false );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "vid_restart\n" );
			}
			if ( !vcmd.Icmp( "drivers" ) ) {
				sys->OpenURL( "http://www.prey.com", false );
			} else if ( !vcmd.Icmp( "sounddriver" ) ) {
				sys->OpenURL( "http://www.creative.com/language.asp?sDestUrl=/support/downloads", false );
			} else if ( !vcmd.Icmp( "triton" ) ) {
				sys->OpenURL( "http://www.playtriton.com/prey", false );
			} else if ( !vcmd.Icmp( "prey" ) ) {
				sys->OpenURL( "http://www.prey.com", false );
			}
			continue;
		}

		if ( !idStr::Icmp ( cmd, "exec" ) ) {

			//Backup the language so we can restore it after defaults.
			idStr lang = cvarSystem->GetCVarString("sys_lang");

			cmdSystem->BufferCommandText( CMD_EXEC_NOW, args.Argv( icmd++ ) );
			if ( idStr::Icmp( "cvar_restart", args.Argv( icmd - 1 ) ) == 0 ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "exec default.cfg" );
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "setMachineSpec\n" );

				//Make sure that any r_brightness changes take effect
				float bright = cvarSystem->GetCVarFloat("r_brightness");
				cvarSystem->SetCVarFloat("r_brightness", 0.0f);
				cvarSystem->SetCVarFloat("r_brightness", bright);

				//Force user info modified after a reset to defaults
				cvarSystem->SetModifiedFlags(CVAR_USERINFO);

				guiActive->SetStateInt( "com_imageQuality", com_imageQuality.GetInteger() );
				guiActive->HandleNamedEvent( "videoupdated" );

				//Restore the language
				cvarSystem->SetCVarString("sys_lang", lang);

			}
			continue;
		}

		if ( !idStr::Icmp ( cmd, "loadBinds" ) ) {
			guiMainMenu->SetKeyBindingNames();
			continue;
		}
		
		if ( !idStr::Icmp( cmd, "systemCvars" ) ) {
			guiActive->HandleNamedEvent( "cvar read render" );
			guiActive->HandleNamedEvent( "cvar read sound" );
			continue;
		}

		if ( !idStr::Icmp( cmd, "SetCDKey" ) ) {
			// we can't do this from inside the HandleMainMenuCommands code, otherwise the message box stuff gets confused
			cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "promptKey\n" );
			continue;
		}

		if ( !idStr::Icmp( cmd, "CheckUpdate" ) ) {
			idAsyncNetwork::client.SendVersionCheck();
			SetPbMenuGuiVars();
			continue;
		}

		if ( !idStr::Icmp( cmd, "CheckUpdate2" ) ) {
			idAsyncNetwork::client.SendVersionCheck( true );
			continue;
		}

		if ( !idStr::Icmp( cmd, "checkKeys" ) ) {
			// not a strict check so you silently auth in the background without bugging the user
			if ( !session->CDKeysAreValid( false ) ) {
				cmdSystem->BufferCommandText( CMD_EXEC_NOW, "promptKey force" );
				cmdSystem->ExecuteCommandBuffer();
			}
			continue;
		}

		// triggered from mainmenu or mpmain
		if ( !idStr::Icmp( cmd, "punkbuster" ) ) {
			idStr vcmd;
			if ( args.Argc() - icmd >= 1 ) {
				vcmd = args.Argv( icmd++ );
			}
			// HUMANHEAD: the menu's punkbuster checkboxes switch the client and server on or off
			if ( !vcmd.Icmp( "client" ) ) {
				if ( !idStr::Icmp( guiMainMenu->GetStateString( "gui_cl_punkbuster" ), "1" ) ) {
					EnablePbCl();
				} else {
					DisablePbCl();
				}
			}
			if ( !vcmd.Icmp( "server" ) ) {
				if ( !idStr::Icmp( guiMainMenu->GetStateString( "gui_sv_punkbuster" ), "1" ) ) {
					EnablePbSv();
				} else {
					DisablePbSv();
				}
			}
			// filtering PB based on enabled/disabled
			idAsyncNetwork::client.serverList.ApplyFilter( );
			SetPbMenuGuiVars();
			continue;
		}
	}
}
#endif

/*
==============
idSessionLocal::HandleChatMenuCommands

Executes any commands returned by the gui
==============
*/
void idSessionLocal::HandleChatMenuCommands( const char *menuCommand ) {
	// execute the command from the menu
	int i;
	idCmdArgs args;

	args.TokenizeString( menuCommand, false );

	for ( i = 0; i < args.Argc(); ) {
		const char *cmd = args.Argv( i++ );

		if ( idStr::Icmp( cmd, "chatactive" ) == 0 ) {
			//chat.chatMode = CHAT_GLOBAL;
			continue;
		}
		if ( idStr::Icmp( cmd, "chatabort" ) == 0 ) {
			//chat.chatMode = CHAT_NONE;
			continue;
		}
		if ( idStr::Icmp( cmd, "netready" ) == 0 ) {
			bool b = cvarSystem->GetCVarBool( "ui_ready" );
			cvarSystem->SetCVarBool( "ui_ready", !b );
			continue;
		}
		if ( idStr::Icmp( cmd, "netstart" ) == 0 ) {
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, "netcommand start\n" );
			continue;
		}
	}
}

/*
==============
idSessionLocal::HandleInGameCommands

Executes any commands returned by the gui
==============
*/
void idSessionLocal::HandleInGameCommands( const char *menuCommand ) {
	// execute the command from the menu
	idCmdArgs args;

	args.TokenizeString( menuCommand, false );

	const char *cmd = args.Argv( 0 );
	if ( !idStr::Icmp( cmd, "close" ) ) {
		if ( guiActive ) {
			sysEvent_t  ev;
			ev.evType = SE_NONE;
			const char	*cmd;
			cmd = guiActive->HandleEvent( &ev, com_frameTime );
			guiActive->Activate( false, com_frameTime );
			guiActive = NULL;
		}
	}
}

/*
==============
idSessionLocal::DispatchCommand
==============
*/
void idSessionLocal::DispatchCommand( idUserInterface *gui, const char *menuCommand, bool doIngame ) {

	if ( !gui ) {
		gui = guiActive;
	}

	if ( gui == guiMainMenu ) {
		HandleMainMenuCommands( menuCommand );
		return;
	} else if ( gui == guiIntro) {
		HandleIntroMenuCommands( menuCommand );
	} else if ( gui == guiMsg ) {
		HandleMsgCommands( menuCommand );
	} else if ( gui == guiTakeNotes ) {
		HandleNoteCommands( menuCommand );
	} else if ( gui == guiHelp ) {	// HUMANHEAD
		HandleHelpMenuCommands( menuCommand );
	} else if ( gui == guiRestartMenu ) {
		HandleRestartMenuCommands( menuCommand );
	} else if ( game && guiActive && guiActive->State().GetBool( "gameDraw" ) ) {
		const char *cmd = game->HandleGuiCommands( menuCommand );
		if ( !cmd ) {
			guiActive = NULL;
		} else if ( idStr::Icmp( cmd, "main" ) == 0 ) {
			StartMenu();
		} else if ( strstr( cmd, "sound " ) == cmd ) {
			// pipe the GUI sound commands not handled by the game to the main menu code
			HandleMainMenuCommands( cmd );
		}
	} else if ( guiHandle ) {
		if ( (*guiHandle)( menuCommand ) ) {
			return;
		}
	} else if ( !doIngame ) {
		common->DPrintf( "idSessionLocal::DispatchCommand: no dispatch found for command '%s'\n", menuCommand );
	}

	if ( doIngame ) {
		HandleInGameCommands( menuCommand );
	}
}


/*
==============
idSessionLocal::MenuEvent

Executes any commands returned by the gui
==============
*/
void idSessionLocal::MenuEvent( const sysEvent_t *event ) {
	const char	*menuCommand;

	if ( guiActive == NULL ) {
		return;
	}

	menuCommand = guiActive->HandleEvent( event, com_frameTime );

	if ( !menuCommand || !menuCommand[0] ) {
		// If the menu didn't handle the event, and it's a key down event for an F key, run the bind
		if ( event->evType == SE_KEY && event->evValue2 == 1 && event->evValue >= K_F1 && event->evValue <= K_F12 ) {
			idKeyInput::ExecKeyBinding( event->evValue );
		}
		return;
	}

	DispatchCommand( guiActive, menuCommand );
}

/*
=================
idSessionLocal::GuiFrameEvents
=================
*/
void idSessionLocal::GuiFrameEvents() {
	const char	*cmd;
	sysEvent_t  ev;
	idUserInterface	*gui;

	// stop generating move and button commands when a local console or menu is active
	// running here so SP, async networking and no game all go through it
	if ( console->Active() || guiActive ) {
		usercmdGen->InhibitUsercmd( INHIBIT_SESSION, true );
	} else {
		usercmdGen->InhibitUsercmd( INHIBIT_SESSION, false );
	}

	if ( guiTest ) {
		gui = guiTest;
	} else if ( guiActive ) {
		gui = guiActive;
	} else {
		return;
	}

	memset( &ev, 0, sizeof( ev ) );

	ev.evType = SE_NONE;
	cmd = gui->HandleEvent( &ev, com_frameTime );
	if ( cmd && cmd[0] ) {
		DispatchCommand( guiActive, cmd );
	}
}

/*
=================
idSessionLocal::BoxDialogSanityCheck
=================
*/
bool idSessionLocal::BoxDialogSanityCheck( void ) {
	if ( !common->IsInitialized() ) {
		common->DPrintf( "message box sanity check: !common->IsInitialized()\n" );
		return false;
	}
	if ( !guiMsg ) {
		return false;
	}
	if ( guiMsgRestore ) {
		common->DPrintf( "message box sanity check: recursed\n" );
		return false;
	}
	if ( cvarSystem->GetCVarInteger( "net_serverDedicated" ) ) {
		common->DPrintf( "message box sanity check: not compatible with dedicated server\n" );
		return false;
	}
	return true;
}

#ifdef _XENON
void WriteProfileInt( byte *&data, int value, int &size ) {			// 0x827F3EC0
	*(int *)data = value;
	data += sizeof( value );
	size += sizeof( value );
}

void ReadProfileInt( const byte *&data, int &value ) {				// 0x827F3EA8
	value = *(const int *)data;
	data += sizeof( value );
}

void WriteProfileFloat( byte *&data, float value, int &size ) {		// 0x827F3E88
	*(float *)data = value;
	data += sizeof( value );
	size += sizeof( value );
}

// implements the setup for, and commands from, the main menu

/*
==============
ReadProfileFloat, WriteProfileFloat, ReadProfileInt, WriteProfileInt

XENON: one value of the profile's settings. Names UNVERIFIED
==============
*/
void ReadProfileFloat( const byte *&data, float &value ) {			// 0x827F3E70
	value = *(const float *)data;
	data += sizeof( value );
}
#endif

/*
=================
idSessionLocal::MessageBox
=================
*/
const char* idSessionLocal::MessageBox( msgBoxType_t type, const char *message, const char *title, bool wait, const char *fire_yes, const char *fire_no, bool network ) {
	
	common->DPrintf( "MessageBox: %s - %s\n", title ? title : "", message ? message : "" );
	
	if ( !BoxDialogSanityCheck() ) {
		return NULL;
	}

	guiMsg->SetStateString( "title", title ? title : "" );
	guiMsg->SetStateString( "message", message ? message : "" );
	if ( type == MSG_WAIT ) {
		guiMsg->SetStateString( "visible_msgbox", "0" );
		guiMsg->SetStateString( "visible_waitbox", "1" );
	} else {
		guiMsg->SetStateString( "visible_msgbox", "1" );
		guiMsg->SetStateString( "visible_waitbox", "0" );
	}

	guiMsg->SetStateString( "visible_entry", "0" );
	guiMsg->SetStateString( "visible_cdkey", "0" );
	switch ( type ) {
		case MSG_INFO:
			guiMsg->SetStateString( "mid", "" );
			guiMsg->SetStateString( "visible_mid", "0" );
			guiMsg->SetStateString( "visible_left", "0" );
			guiMsg->SetStateString( "visible_right", "0" );
			break;
		case MSG_OK:
			guiMsg->SetStateString( "mid", common->GetLanguageDict()->GetString( "#str_04339" ) );
			guiMsg->SetStateString( "visible_mid", "1" );
			guiMsg->SetStateString( "visible_left", "0" );
			guiMsg->SetStateString( "visible_right", "0" );
			break;
		case MSG_ABORT:
			guiMsg->SetStateString( "mid", common->GetLanguageDict()->GetString( "#str_04340" ) );
			guiMsg->SetStateString( "visible_mid", "1" );
			guiMsg->SetStateString( "visible_left", "0" );
			guiMsg->SetStateString( "visible_right", "0" );
			break;
		case MSG_OKCANCEL:
			guiMsg->SetStateString( "left", common->GetLanguageDict()->GetString( "#str_04339" ) );
			guiMsg->SetStateString( "right", common->GetLanguageDict()->GetString( "#str_04340" ) );
			guiMsg->SetStateString( "visible_mid", "0" );
			guiMsg->SetStateString( "visible_left", "1" );
			guiMsg->SetStateString( "visible_right", "1" );
			break;
		case MSG_YESNO:
			guiMsg->SetStateString( "left", common->GetLanguageDict()->GetString( "#str_04341" ) );
			guiMsg->SetStateString( "right", common->GetLanguageDict()->GetString( "#str_04342" ) );
			guiMsg->SetStateString( "visible_mid", "0" );
			guiMsg->SetStateString( "visible_left", "1" );
			guiMsg->SetStateString( "visible_right", "1" );
			break;
		case MSG_PROMPT:
			guiMsg->SetStateString( "left", common->GetLanguageDict()->GetString( "#str_04339" ) );
			guiMsg->SetStateString( "right", common->GetLanguageDict()->GetString( "#str_04340" ) );
			guiMsg->SetStateString( "visible_mid", "0" );
			guiMsg->SetStateString( "visible_left", "1" );
			guiMsg->SetStateString( "visible_right", "1" );
			guiMsg->SetStateString( "visible_entry", "1" );			
			guiMsg->HandleNamedEvent( "Prompt" );
			break;
		case MSG_CDKEY:
			guiMsg->SetStateString( "left", common->GetLanguageDict()->GetString( "#str_04339" ) );
			guiMsg->SetStateString( "right", common->GetLanguageDict()->GetString( "#str_04340" ) );
			// HUMANHEAD: show the left and right buttons
			guiMsg->SetStateString( "visible_left", "1" );
			guiMsg->SetStateString( "visible_mid", "0" );
			guiMsg->SetStateString( "visible_right", "1" );
			// HUMANHEAD END
			guiMsg->SetStateString( "visible_msgbox", "0" );
			guiMsg->SetStateString( "visible_cdkey", "1" );
			guiMsg->SetStateString( "visible_hasxp", fileSystem->HasD3XP() ? "1" : "0" );
			// the current cdkey / xpkey values may have bad/random data in them
			// it's best to avoid printing them completely, unless the key is good
			if ( cdkey_state == CDKEY_OK ) {
				guiMsg->SetStateString( "str_cdkey", cdkey );
				guiMsg->SetStateString( "visible_cdchk", "0" );
			} else {
				guiMsg->SetStateString( "str_cdkey", "" );
				guiMsg->SetStateString( "visible_cdchk", "1" );
			}
			guiMsg->SetStateString( "str_cdchk", "" );
#ifdef HUMANHEAD_XP
			if ( xpkey_state == CDKEY_OK ) {
				guiMsg->SetStateString( "str_xpkey", xpkey );
				guiMsg->SetStateString( "visible_xpchk", "0" );
			} else {
				guiMsg->SetStateString( "str_xpkey", "" );
				guiMsg->SetStateString( "visible_xpchk", "1" );
			}
#else	// HUMANHEAD: no expansion key in Prey
			guiMsg->SetStateString( "str_xpkey", "" );
			guiMsg->SetStateString( "visible_xpchk", "0" );
#endif
			guiMsg->SetStateString( "str_xpchk", "" );
			guiMsg->HandleNamedEvent( "CDKey" );
			break;
		case MSG_WAIT:
			break;
		default:
			common->Printf( "idSessionLocal::MessageBox: unknown msg box type\n" );
	}
	msgFireBack[ 0 ] = fire_yes ? fire_yes : "";
	msgFireBack[ 1 ] = fire_no ? fire_no : "";
	guiMsgRestore = guiActive;
	guiActive = guiMsg;
	guiMsg->SetCursor( 325, 290 );
	guiActive->Activate( true, com_frameTime );
	msgRunning = true;
	msgRetIndex = -1;
	
	if ( wait ) {
		// play one frame ignoring events so we don't get confused by parasite button releases
		msgIgnoreButtons = true;
		common->GUIFrame( true, network );
		msgIgnoreButtons = false;
		while ( msgRunning ) {
			common->GUIFrame( true, network );
		}
		if ( msgRetIndex < 0 ) {
			// MSG_WAIT and other StopBox calls
			return NULL;
		}
		if ( type == MSG_PROMPT ) {
			if ( msgRetIndex == 0 ) {
				guiMsg->State().GetString( "str_entry", "", msgFireBack[ 0 ] );
				return msgFireBack[ 0 ].c_str();
			} else {
				return NULL;
			}
		} else if ( type == MSG_CDKEY ) {
			if ( msgRetIndex == 0 ) {
				// the visible_ values distinguish looking at a valid key, or editing it
				sprintf( msgFireBack[ 0 ], "%1s;%16s;%2s;%1s;%16s;%2s",
						 guiMsg->State().GetString( "visible_cdchk" ),
						 guiMsg->State().GetString( "str_cdkey" ),
						 guiMsg->State().GetString( "str_cdchk" ),
						 guiMsg->State().GetString( "visible_xpchk" ),						 
						 guiMsg->State().GetString( "str_xpkey" ),
						 guiMsg->State().GetString( "str_xpchk" ) );
				return msgFireBack[ 0 ].c_str();
			} else {
				return NULL;
			}
		} else {
			return msgFireBack[ msgRetIndex ].c_str();
		}
	}
	return NULL;
}

/*
=================
idSessionLocal::DownloadProgressBox
=================
*/
void idSessionLocal::DownloadProgressBox( backgroundDownload_t *bgl, const char *title, int progress_start, int progress_end ) {
	int dlnow = 0, dltotal = 0;
	int startTime = Sys_Milliseconds();
	int lapsed;
	idStr sNow, sTotal, sBW, sETA, sMsg;

	if ( !BoxDialogSanityCheck() ) {
		return;
	}

	guiMsg->SetStateString( "visible_msgbox", "1" );
	guiMsg->SetStateString( "visible_waitbox", "0" );

	guiMsg->SetStateString( "visible_entry", "0" );
	guiMsg->SetStateString( "visible_cdkey", "0" );

	guiMsg->SetStateString( "mid", "Cancel" );
	guiMsg->SetStateString( "visible_mid", "1" );
	guiMsg->SetStateString( "visible_left", "0" );
	guiMsg->SetStateString( "visible_right", "0" );

	guiMsg->SetStateString( "title", title );
	guiMsg->SetStateString( "message", "Connecting.." );

	guiMsgRestore = guiActive;
	guiActive = guiMsg;
	msgRunning = true;

	while ( 1 ) {
		while ( msgRunning ) {
			common->GUIFrame( true, false );
			if ( bgl->completed ) {
				guiActive = guiMsgRestore;
				guiMsgRestore = NULL;
				return;
			} else if ( bgl->url.dltotal != dltotal || bgl->url.dlnow != dlnow ) {
				dltotal = bgl->url.dltotal;
				dlnow = bgl->url.dlnow;
				lapsed = Sys_Milliseconds() - startTime;
				sNow.BestUnit( "%.2f", dlnow, MEASURE_SIZE );
				if ( lapsed > 2000 ) {
					sBW.BestUnit( "%.1f", ( 1000.0f * dlnow ) / lapsed, MEASURE_BANDWIDTH );
				} else {
					sBW = "-- KB/s";
				}
				if ( dltotal ) {
					sTotal.BestUnit( "%.2f", dltotal, MEASURE_SIZE );
					if ( lapsed < 2000 ) {
						sprintf( sMsg, "%s / %s", sNow.c_str(), sTotal.c_str() );
					} else {
						sprintf( sETA, "%.0f sec", ( (float)dltotal / (float)dlnow - 1.0f ) * lapsed / 1000 );
						sprintf( sMsg, "%s / %s ( %s - %s )", sNow.c_str(), sTotal.c_str(), sBW.c_str(), sETA.c_str() );
					}
				} else {
					if ( lapsed < 2000 ) {
						sMsg = sNow;
					} else {
						sprintf( sMsg, "%s - %s", sNow.c_str(), sBW.c_str() );
					}
				}
				if ( dltotal ) {
					guiMsg->SetStateString( "progress", va( "%d", progress_start + dlnow * ( progress_end - progress_start ) / dltotal ) );
				} else {
					guiMsg->SetStateString( "progress", "0" );
				}
				guiMsg->SetStateString( "message", sMsg.c_str() );
			}
		}
		// abort was used - tell the downloader and wait till final stop
		bgl->url.status = DL_ABORTING;
		guiMsg->SetStateString( "title", "Aborting.." );
		guiMsg->SetStateString( "visible_mid", "0" );
		// continue looping
		guiMsgRestore = guiActive;
		guiActive = guiMsg;
		msgRunning = true;
	}
}

/*
=================
idSessionLocal::StopBox
=================
*/
void idSessionLocal::StopBox() {
	if ( guiActive == guiMsg ) {
		HandleMsgCommands( "stop" );
	}
}

/*
=================
idSessionLocal::HandleMsgCommands
=================
*/
void idSessionLocal::HandleMsgCommands( const char *menuCommand ) {
	assert( guiActive == guiMsg );
	// "stop" works even on first frame
	if ( idStr::Icmp( menuCommand, "stop" ) == 0 ) {
		// force hiding the current dialog
		guiActive = guiMsgRestore;
		guiMsgRestore = NULL;
		msgRunning = false;
		msgRetIndex = -1;
	}
	if ( msgIgnoreButtons ) {
		common->DPrintf( "MessageBox HandleMsgCommands 1st frame ignore\n" );
		return;
	}
	if ( idStr::Icmp( menuCommand, "mid" ) == 0 || idStr::Icmp( menuCommand, "left" ) == 0 ) {
		guiActive = guiMsgRestore;
		guiMsgRestore = NULL;
		msgRunning = false;
		msgRetIndex = 0;
		DispatchCommand( guiActive, msgFireBack[ 0 ].c_str() );
	} else if ( idStr::Icmp( menuCommand, "right" ) == 0 ) {
		guiActive = guiMsgRestore;
		guiMsgRestore = NULL;
		msgRunning = false;
		msgRetIndex = 1;
		DispatchCommand( guiActive, msgFireBack[ 1 ].c_str() );
	}
}

/*
=================
idSessionLocal::HandleNoteCommands
=================
*/
#define NOTEDATFILE "p:/base/viewnotes/notenumber.dat"	// HUMANHEAD

void idSessionLocal::HandleNoteCommands( const char *menuCommand ) {
	guiActive = NULL;

	if ( idStr::Icmp( menuCommand,  "note" ) == 0 && mapSpawned ) {

		idFile *file = NULL;
		for ( int tries = 0; tries < 10; tries++ ) {
			file = fileSystem->OpenExplicitFileRead( NOTEDATFILE );
			if ( file != NULL ) {
				break;
			}
			Sys_Sleep( 500 );
		}
		int noteNumber = 1000;
		if ( file ) {
			file->Read( &noteNumber, 4 );
			fileSystem->CloseFile( file );
		}

		int i;
		idStr str, noteNum, shotName, workName, fileName = "viewnotes/";
		idStrList fileList;

		const char *severity = NULL;
		const char *p = guiTakeNotes->State().GetString( "notefile" );
		if ( p == NULL || *p == '\0' ) {
			p = "comments";	// HUMANHEAD
		}

		bool extended = guiTakeNotes->State().GetBool( "extended" );
		if ( extended ) {
			if ( guiTakeNotes->State().GetInt( "severity" ) == 1 ) {
				severity = "WishList_Viewnotes/";
			} else {
				severity = "MustFix_Viewnotes/";
			}
			fileName += severity;

			const idDecl *mapDecl = declManager->FindType(DECL_ENTITYDEF, mapSpawnData.serverInfo.GetString( "si_map" ), false );
			const idDeclEntityDef *mapInfo = static_cast<const idDeclEntityDef *>(mapDecl);

			if ( mapInfo ) {
				fileName += mapInfo->dict.GetString( "devname" );
			} else {
				const char *mapName = mapSpawnData.serverInfo.GetString( "si_map" );
				fileName += mapName;
				fileName.StripFileExtension();
			}

			int count = guiTakeNotes->State().GetInt( "person_numsel" );
			if ( count == 0 ) {
				fileList.Append( fileName + "/Nobody" );
			} else {
				for ( i = 0; i < count; i++ ) {
					int person = guiTakeNotes->State().GetInt( va( "person_sel_%i", i ) );
					workName = fileName + "/";
					workName += guiTakeNotes->State().GetString( va( "person_item_%i", person ), "Nobody" );
					fileList.Append( workName );
				}
			}
		} else {
			fileName += "maps/";
			fileName += mapSpawnData.serverInfo.GetString( "si_map" );
			fileName.StripFileExtension();
			fileList.Append( fileName );
		}

		bool bCon = cvarSystem->GetCVarBool( "con_noPrint" );
		cvarSystem->SetCVarBool( "con_noPrint", true );
		for ( i = 0; i < fileList.Num(); i++ ) {
			workName = fileList[i];
			workName += "/";
			workName += p;
#ifndef _XENON	// XENON: shotName stays empty
			int workNote = noteNumber;
			R_ScreenshotFilename( workNote, workName, shotName );
#endif

			noteNum = shotName;
			noteNum.StripPath();
			noteNum.StripFileExtension();

			if ( severity && *severity ) {
				workName = severity;
				workName += "viewNotes";
			}

			sprintf( str, "recordViewNotes \"%s\" \"%s\" \"%s\"\n", workName.c_str(), noteNum.c_str(), guiTakeNotes->State().GetString( "note" ) );
			
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, str );
			cmdSystem->ExecuteCommandBuffer();

			UpdateScreen();
#ifndef _XENON	// XENON: TakeScreenshot is not in the interface. UNVERIFIED what retail does here
			renderSystem->TakeScreenshot( renderSystem->GetScreenWidth(), renderSystem->GetScreenHeight(), shotName, 1, NULL );
#endif
		}
		noteNumber++;

		for ( int tries = 0; tries < 10; tries++ ) {
			file = fileSystem->OpenExplicitFileWrite( "p:/base/viewnotes/notenumber.dat" );
			if ( file != NULL ) {
				break;
			}
			Sys_Sleep( 500 );
		}
		if ( file ) {
			file->Write( &noteNumber, 4 );
			fileSystem->CloseFile( file );
		}

		cmdSystem->BufferCommandText( CMD_EXEC_NOW, "closeViewNotes\n" );
		cvarSystem->SetCVarBool( "con_noPrint", bCon );
	}
}

/*
===============
idSessionLocal::SetCDKeyGuiVars
===============
*/
void idSessionLocal::SetCDKeyGuiVars( void ) {
	if ( !guiMainMenu ) {
		return;
	}
	guiMainMenu->SetStateString( "str_d3key_state", common->GetLanguageDict()->GetString( va( "#str_071%d", 86 + cdkey_state ) ) );
#ifdef HUMANHEAD_XP
	guiMainMenu->SetStateString( "str_xpkey_state", common->GetLanguageDict()->GetString( va( "#str_071%d", 86 + xpkey_state ) ) );
#else	// HUMANHEAD: no expansion key in Prey
	guiMainMenu->SetStateString( "str_xpkey_state", "" );
#endif
}



/*
==============
XenonSetServerMap

XENON: the map a new match starts on, for system link and Live. That this is an inline function is a GUESS: the main menu handler has a
few names more than its commands written out give, and these lines stand there twice
==============
*/
ID_INLINE void XenonSetServerMap( void ) {
	const idDict *dict = fileSystem->GetMapDecl( xenonMaps[ cvarSystem->GetCVarInteger( "si_mapNumber" ) ] );
	if ( dict ) {
		cvarSystem->SetCVarString( "si_map", dict->GetString( "path" ) );
	}
}

/*
==============
XenonSetServerName

XENON: the server is named after the player
==============
*/
ID_INLINE void XenonSetServerName( char *name ) {
	int controller = g_VenomInputControllerID.GetInteger();
	if ( controller == -1 ) {
		controller = 0;
	}
	if ( XUserGetSigninState( controller ) != eXUserSigninState_NotSignedIn ) {
		XUserGetName( controller, name, 32 );
		if ( !name[0] ) {
			strcpy( name, "No Profile" );
		}
		cvarSystem->SetCVarString( "si_name", name );
	} else {
		cvarSystem->SetCVarString( "si_name", "No Profile" );
	}
}

/*
=================
idSessionLocal::WriteProfileSettings

XENON: the options and stats the profile keeps, version 6
=================
*/
int idSessionLocal::WriteProfileSettings( void *buffer ) {
	int size = 0;

	WriteProfileInt( (byte *&)buffer, 6, size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarInteger( "ui_modelNum" ), size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarInteger( "ven_padSticks" ), size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarInteger( "ven_padButtons" ), size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarBool( "ui_padVibration" ) != false, size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarBool( "ui_autoSwitch" ) != false, size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarBool( "ui_autoCentre" ) != false, size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarBool( "ui_aimAssist" ) != false, size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarBool( "ven_AxisLookPitchInvert" ) != false, size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarBool( "in_toggleCrouch" ) != false, size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarBool( "pm_viewbob" ) != false, size );
	WriteProfileFloat( (byte *&)buffer, cvarSystem->GetCVarFloat( "in_yawspeed" ), size );
	WriteProfileFloat( (byte *&)buffer, cvarSystem->GetCVarFloat( "in_pitchspeed" ), size );
	WriteProfileFloat( (byte *&)buffer, cvarSystem->GetCVarFloat( "s_volume_db" ), size );
	WriteProfileFloat( (byte *&)buffer, cvarSystem->GetCVarFloat( "s_Musicvolume_db" ), size );
	WriteProfileFloat( (byte *&)buffer, cvarSystem->GetCVarFloat( "s_Speechvolume_dB" ), size );
	WriteProfileFloat( (byte *&)buffer, cvarSystem->GetCVarFloat( "r_brightness" ), size );
	WriteProfileFloat( (byte *&)buffer, cvarSystem->GetCVarFloat( "r_gamma" ), size );
	WriteProfileInt( (byte *&)buffer, cvarSystem->GetCVarInteger( "g_subtitles" ), size );
	WriteProfileInt( (byte *&)buffer, vxStats::GetInstance()->chaptersUnlocked & 0xFF, size );
	WriteProfileInt( (byte *&)buffer, vxStats::GetInstance()->difficultyUnlocked, size );
	size += vxStats::GetInstance()->SaveStats( buffer );
	return size;
}

/*
===============
idSessionLocal::ReadProfileSettings

XENON: name UNVERIFIED
===============
*/
void idSessionLocal::ReadProfileSettings( const void *buffer ) {		// 0x827F43A0
	int version;

	ReadProfileInt( (const byte *&)buffer, version );
	if ( version == 6 ) {
		int value;
		float level;

		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarInteger( "ui_modelNum", value );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarInteger( "ven_padSticks", value );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarInteger( "ven_padButtons", value );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarBool( "ui_padVibration", value > 0 );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarBool( "ui_autoSwitch", value > 0 );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarBool( "ui_autoCentre", value > 0 );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarBool( "ui_aimAssist", value > 0 );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarBool( "ven_AxisLookPitchInvert", value > 0 );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarBool( "in_toggleCrouch", value > 0 );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarBool( "pm_viewbob", value > 0 );
		ReadProfileFloat( (const byte *&)buffer, level );
		cvarSystem->SetCVarFloat( "in_yawspeed", level );
		ReadProfileFloat( (const byte *&)buffer, level );
		cvarSystem->SetCVarFloat( "in_pitchspeed", level );
		ReadProfileFloat( (const byte *&)buffer, level );
		cvarSystem->SetCVarFloat( "s_volume_db", level );
		ReadProfileFloat( (const byte *&)buffer, level );
		cvarSystem->SetCVarFloat( "s_Musicvolume_db", level );
		ReadProfileFloat( (const byte *&)buffer, level );
		cvarSystem->SetCVarFloat( "s_Speechvolume_dB", level );
		ReadProfileFloat( (const byte *&)buffer, level );
		cvarSystem->SetCVarFloat( "r_brightness", level );
		ReadProfileFloat( (const byte *&)buffer, level );
		cvarSystem->SetCVarFloat( "r_gamma", level );
		ReadProfileInt( (const byte *&)buffer, value );
		cvarSystem->SetCVarInteger( "g_subtitles", value );
		ReadProfileInt( (const byte *&)buffer, value );
		vxStats::GetInstance()->chaptersUnlocked = value;
		ReadProfileInt( (const byte *&)buffer, value );
		if ( !value || vxStats::GetInstance()->difficultyUnlocked < value ) {
			vxStats::GetInstance()->difficultyUnlocked = value;
		}
		vxStats::GetInstance()->LoadStats( buffer );
	}
}

#ifdef _XENON
/*
===============
idSessionLocal::GetMapNameFromFilename

XENON: the translated name of a map file.
===============
*/
const char *idSessionLocal::GetMapNameFromFilename( const char *mapName ) {
	if ( mapName != NULL && mapName != "" ) {
		idStr path = "";
		if ( !idStr::Cmpn( mapName, "maps", 4 ) ) {
			mapName += 5;
		}
		if ( idStr::Cmpn( mapName, "game", 4 ) ) {
			path += "game/";
		}
		path += mapName;
		path.BackSlashesToSlashes();
		int numMaps = fileSystem->GetNumMaps();
		for ( int i = 0; i < numMaps; i++ ) {
			const idDict *dict = fileSystem->GetMapDecl( i );
			idStr mapPath = dict->GetString( "path" );
			if ( !path.Icmp( mapPath ) ) {
				const char *name = dict->GetString( "name" );
				if ( !name[0] ) {
					name = dict->GetString( "path" );
				}
				return common->GetLanguageDict()->GetString( name );
			}
		}
	}
	common->Printf( "idSessionLocal::GetMapNameFromFilename -> UnknownMap: %s\n", mapName );
	return common->GetLanguageDict()->GetString( "#str_07186" );
}
#endif
