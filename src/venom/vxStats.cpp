/*
===============================================================================

	Venom's achievement and multiplayer stats tracker. See vxStats.h.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "../game/Game_local.h"	// XENON: retail's initializer table has this file's header constants before xenonStats
#include "vxStats.h"
#include "vxLive.h"
#include "../framework/Session_local.h"

extern idCVar			g_VenomInputLatched;
extern idCVar			g_VenomInputControllerID;

vxStats					xenonStats;

static void ListMPStats_f( const idCmdArgs &args );
static void TriggerAllAchievements_f( const idCmdArgs &args );

// UNVERIFIED name: the strings of the two commands stand in the image before those of every other function of this file
ID_INLINE void AddStatsCommands( void ) {
	cmdSystem->AddCommand( "TriggerAllAchievements", TriggerAllAchievements_f, CMD_FL_SYSTEM, "Triggers All Achievements" );
	cmdSystem->AddCommand( "ListMPStats", ListMPStats_f, CMD_FL_SYSTEM, "List All Collected MP Stats" );
}

/*
===========
vxStats::AddWeaponKill
===========
*/
void vxStats::AddWeaponKill( int def, const char *name ) {
	RetryAchievements();
	if ( def == rifleDef ) {
		AddRifleKill( name );
		return;
	}
	if ( def == sniperDef ) {
		AddSniperKill( name );
		return;
	}
	if ( def == autoCannonDef ) {
		AddAutoCannonKill( name );
		return;
	}
	if ( def == grenadeDef ) {
		AddAutoCannonKill( name );
		AddExplosiveKill( name );
		return;
	}
	if ( def == wrenchDef ) {
		AddWrenchKill( name );
		return;
	}
	if ( def == altWrenchDef ) {
		AddWrenchKill( name );
		return;
	}
	if ( def == acidSprayDef ) {
		AddAcidKill( name );
		return;
	}
	if ( def == acidCartridgeDef ) {
		AddAcidKill( name );
		return;
	}
	if ( def == crawlerDef ) {
		AddCrawlerKill( name );
		AddExplosiveKill( name );
		return;
	}
	if ( def == stickyCrawlerDef ) {
		AddCrawlerKill( name );
		AddExplosiveKill( name );
		return;
	}
	if ( def == arrowDef ) {
		AddBowKill( name );
		return;
	}
	if ( def == plasmaDef || def == sunbeamDef || def == railDef ) {
		AddLeechKill( name );
		return;
	}
	if ( def == rocketDef ) {
		AddRocketKill( name );
		AddExplosiveKill( name );
		return;
	}
}

/*
===========
vxStats::AddKill
===========
*/
void vxStats::AddKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->kills++;
	if ( stats->local ) {
		savedStats.kills++;
	}
}

/*
===========
vxStats::AddTeamKill
===========
*/
void vxStats::AddTeamKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->teamKills++;
	stats->kills++;
	if ( stats->local ) {
		savedStats.teamKills++;
		savedStats.kills++;
	}
}

/*
===========
vxStats::AddDeath
===========
*/
void vxStats::AddDeath( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->deaths++;
	if ( stats->local ) {
		savedStats.deaths++;
	}
}

/*
===========
vxStats::AddSuicide
===========
*/
void vxStats::AddSuicide( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->suicides++;
	if ( stats->local ) {
		savedStats.suicides++;
	}
}

/*
===========
vxStats::AddExplosiveKill
===========
*/
void vxStats::AddExplosiveKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->explosiveKills++;
	if ( stats->local ) {
		savedStats.explosiveKills++;
	}
}

/*
===========
vxStats::RemoveKill
===========
*/
void vxStats::RemoveKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->kills--;
	if ( stats->local ) {
		savedStats.kills--;
	}
}

/*
===========
vxStats::RemoveTeamKill
===========
*/
void vxStats::RemoveTeamKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->teamKills--;
	stats->kills--;
	if ( stats->local ) {
		savedStats.teamKills--;
		savedStats.kills--;
	}
}

/*
===========
vxStats::AddWrenchKill
===========
*/
void vxStats::AddWrenchKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->wrenchKills++;
	if ( stats->local ) {
		savedStats.wrenchKills++;
	}
}

/*
===========
vxStats::AddSniperKill
===========
*/
void vxStats::AddSniperKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->sniperKills++;
	if ( stats->local ) {
		savedStats.sniperKills++;
	}
}

/*
===========
vxStats::AddRifleKill
===========
*/
void vxStats::AddRifleKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->rifleKills++;
	if ( stats->local ) {
		savedStats.rifleKills++;
	}
}

/*
===========
vxStats::AddCrawlerKill
===========
*/
void vxStats::AddCrawlerKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->crawlerKills++;
	if ( stats->local ) {
		savedStats.crawlerKills++;
	}
}

/*
===========
vxStats::AddAutoCannonKill

Only the saved count goes up; the match count is not touched
===========
*/
void vxStats::AddAutoCannonKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	if ( stats->local ) {
		savedStats.autoCannonKills++;
	}
}

/*
===========
vxStats::AddAcidKill
===========
*/
void vxStats::AddAcidKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->acidKills++;
	if ( stats->local ) {
		savedStats.acidKills++;
	}
}

/*
===========
vxStats::AddLeechKill
===========
*/
void vxStats::AddLeechKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->leechKills++;
	if ( stats->local ) {
		savedStats.leechKills++;
	}
}

/*
===========
vxStats::AddBowKill
===========
*/
void vxStats::AddBowKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->bowKills++;
	if ( stats->local ) {
		savedStats.bowKills++;
	}
}

/*
===========
vxStats::AddRocketKill
===========
*/
void vxStats::AddRocketKill( const char *name ) {
	vxStatEntry_t *stats = GetStats( name );
	stats->rocketKills++;
	if ( stats->local ) {
		savedStats.rocketKills++;
	}
}

/*
===========
vxStats::AwardRankedAchievement
===========
*/
void vxStats::AwardRankedAchievement( void ) {
	AwardAchievement( 20 );
}

/*
===========
vxStats::LearnProjectile
===========
*/
void vxStats::LearnProjectile( const char *name, int def ) {
	if ( !achievementsRead ) {
		ReadAchievements();
	}
	if ( numDefs == 17 ) {		// XENON: there are only 16, so the names are compared on every kill
		return;
	}
	if ( rifleDef < 0 && !idStr::Cmp( name, "projectile_rifle_mp" ) ) {
		rifleDef = def;
		numDefs++;
		return;
	}
	if ( sniperDef < 0 && !idStr::Cmp( name, "projectile_riflesniper" ) ) {
		sniperDef = def;
		numDefs++;
		return;
	}
	if ( autoCannonDef < 0 && !idStr::Cmp( name, "projectile_autocannon" ) ) {
		autoCannonDef = def;
		numDefs++;
		return;
	}
	if ( grenadeDef < 0 && !idStr::Cmp( name, "projectile_autocannon_grenade" ) ) {
		grenadeDef = def;
		numDefs++;
		return;
	}
	if ( wrenchDef < 0 && !idStr::Cmp( name, "projectile_wrench" ) ) {
		wrenchDef = def;
		numDefs++;
		return;
	}
	if ( altWrenchDef < 0 && !idStr::Cmp( name, "projectile_altwrench" ) ) {
		altWrenchDef = def;
		numDefs++;
		return;
	}
	if ( acidSprayDef < 0 && !idStr::Cmp( name, "projectile_acidspray_mp" ) ) {
		acidSprayDef = def;
		numDefs++;
		return;
	}
	if ( acidCartridgeDef < 0 && !idStr::Cmp( name, "projectile_acidcartridge4" ) ) {
		acidCartridgeDef = def;
		numDefs++;
		return;
	}
	if ( acidRicochetDef < 0 && !idStr::Cmp( name, "projectile_acidsprayricochet" ) ) {
		acidRicochetDef = def;
		numDefs++;
		return;
	}
	if ( crawlerDef < 0 && !idStr::Cmp( name, "projectile_crawler" ) ) {
		crawlerDef = def;
		numDefs++;
		return;
	}
	if ( stickyCrawlerDef < 0 && !idStr::Cmp( name, "projectile_stickycrawler_mp" ) ) {
		stickyCrawlerDef = def;
		numDefs++;
		return;
	}
	if ( arrowDef < 0 && !idStr::Cmp( name, "projectile_arrow_mp" ) ) {
		arrowDef = def;
		numDefs++;
		return;
	}
	if ( plasmaDef < 0 && !idStr::Cmp( name, "projectile_plasma" ) ) {
		plasmaDef = def;
		numDefs++;
		return;
	}
	if ( sunbeamDef < 0 && !idStr::Cmp( name, "projectile_sunbeam" ) ) {
		sunbeamDef = def;
		numDefs++;
		return;
	}
	if ( rocketDef < 0 && !idStr::Cmp( name, "projectile_rocket_mp" ) ) {
		rocketDef = def;
		numDefs++;
		return;
	}
	if ( railDef < 0 && !idStr::Cmp( name, "projectile_rail" ) ) {
		railDef = def;
		numDefs++;
		return;
	}
}

struct vxMapContext_t {
	const char *		name;
	int					value;
};

// UNKNOWN: in the image the names stand behind those of LearnProjectile and in the order of the table. A table alone would put them before
// the strings of all functions and backwards, so a function between the two, which the linker dropped, mentions them in this order
static const vxMapContext_t	vxLevelContexts[] = {		// 0x82068318
	{ "feedingtowera", 0 },
	{ "roadhouse", 1 },
	{ "feedingtowerb", 2 },
	{ "lotaa", 3 },
	{ "feedingtowerc", 4 },
	{ "feedingtowerd", 21 },
	{ "salvage", 5 },
	{ "salvageboss", 6 },
	{ "lotab", 7 },
	{ "shuttlea", 8 },
	{ "shuttleb", 20 },
	{ "biolabsa", 9 },
	{ "biolabsb", 10 },
	{ "superportal", 11 },
	{ "harvestera", 12 },
	{ "harvesterb", 13 },
	{ "spindlea", 14 },
	{ "spindleb", 15 },
	{ "girlfriendx", 16 },
	{ "lotad", 17 },
	{ "keeperfortress", 18 },
	{ "spherebrain", 19 }
};

ID_INLINE int LevelContext( const char *map ) {
	for ( unsigned int i = 0; i < sizeof( vxLevelContexts ) / sizeof( vxLevelContexts[0] ); i++ ) {
		if ( !idStr::Icmp( map, vxLevelContexts[i].name ) ) {
			return vxLevelContexts[i].value;
		}
	}
	return -1;
}

/*
===========
vxStats::LevelStarted
===========
*/
void vxStats::LevelStarted( const char *map, bool multiplayer ) {
	RetryAchievements();
	if ( multiplayer ) {
		XUserSetContext( XenonControllerID(), X_CONTEXT_PRESENCE, 2 );
		if ( cvarSystem->GetCVarBool( "si_RankedMatch" ) ) {
			XUserSetContext( XenonControllerID(), X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_RANKED );
		} else {
			XUserSetContext( XenonControllerID(), X_CONTEXT_GAME_TYPE, X_CONTEXT_GAME_TYPE_STANDARD );
		}
		int index = vxLive::GetInstance()->MapIndex( map );
		if ( index != -1 ) {
			XUserSetContext( XenonControllerID(), 1, index );
		}
	} else {
		XUserSetContext( XenonControllerID(), X_CONTEXT_PRESENCE, 1 );
		int index = LevelContext( map );
		if ( index != -1 ) {
			XUserSetContext( XenonControllerID(), 4, index );
		}
	}
	if ( !idStr::Cmp( map, "feedingtowera" ) || !idStr::Cmp( map, "feedingtowerb" ) ) {
		unknownC10 = 0;
	} else if ( !idStr::Cmp( map, "shuttlea" ) ) {
		unknownC10 = 1;
	} else {
		unknownC10 = -1;
	}
}

/*
===========
vxStats::StartMatch
===========
*/
void vxStats::StartMatch( bool ranked ) {
	if ( !achievementsRead ) {
		ReadAchievements();
	}
	RetryAchievements();
	current.autoCannonKills = 0;
	current.crawlerKills = 0;
	current.rocketKills = 0;
	current.acidKills = 0;
	current.deaths = 0;
	current.explosiveKills = 0;
	current.kills = 0;
	current.unknown28 = 0;
	current.unknown08 = 0;
	current.unknown0C = 0;
	current.bowKills = 0;
	current.teamKills = 0;
	current.wrenchKills = 0;
	current.leechKills = 0;
	current.rifleKills = 0;
	current.sniperKills = 0;
	current.suicides = 0;
	savedStats.matchesStarted++;
	table.Clear();
}

/*
===========
vxStats::MatchFinished
===========
*/
void vxStats::MatchFinished( bool ranked ) {
	if ( ranked ) {
		savedStats.rankedMatches++;
	}
	if ( savedStats.rankedMatches >= 10 ) {
		AwardAchievement( 21 );
	}
}

/*
===========
vxStats::LevelCompleted
===========
*/
void vxStats::LevelCompleted( const char *map, bool wicked ) {
	XUserSetContext( XenonControllerID(), 1, 0 );
	if ( !achievementsRead ) {
		ReadAchievements();
	}
	RetryAchievements();
	if ( suspended ) {
		return;
	}
	if ( !idStr::Cmp( map, "roadhouse" ) ) {
		AwardAchievement( 22 );
	} else if ( !idStr::Cmp( map, "feedingtowera" ) ) {
		AwardAchievement( 23 );
	} else if ( !idStr::Cmp( map, "feedingtowerb" ) ) {
		AwardAchievement( 24 );
	} else if ( !idStr::Cmp( map, "lotaa" ) ) {
		AwardAchievement( 25 );
	} else if ( !idStr::Cmp( map, "feedingtowerc" ) ) {
		AwardAchievement( 26 );
	} else if ( !idStr::Cmp( map, "feedingtowerd" ) ) {
		AwardAchievement( 27 );
		if ( g_wicked.GetBool() ) {
			chaptersUnlocked |= 0x10;
		} else {
			chaptersUnlocked |= 0x01;
		}
	} else if ( !idStr::Cmp( map, "salvage" ) ) {
		AwardAchievement( 28 );
	} else if ( !idStr::Cmp( map, "salvageboss" ) ) {
		AwardAchievement( 29 );
	} else if ( !idStr::Cmp( map, "lotab" ) ) {
		AwardAchievement( 30 );
	} else if ( !idStr::Cmp( map, "shuttlea" ) ) {
		AwardAchievement( 31 );
	} else if ( !idStr::Cmp( map, "shuttleb" ) ) {
		if ( g_wicked.GetBool() ) {
			chaptersUnlocked |= 0x20;
		} else {
			chaptersUnlocked |= 0x02;
		}
		AwardAchievement( 32 );
	} else if ( !idStr::Cmp( map, "biolabsa" ) ) {
		AwardAchievement( 33 );
	} else if ( !idStr::Cmp( map, "biolabsb" ) ) {
		AwardAchievement( 34 );
	} else if ( !idStr::Cmp( map, "superportal" ) ) {
		AwardAchievement( 35 );
		if ( g_wicked.GetBool() ) {
			chaptersUnlocked |= 0x40;
		} else {
			chaptersUnlocked |= 0x04;
		}
	} else if ( !idStr::Cmp( map, "harvestera" ) ) {
		AwardAchievement( 36 );
	} else if ( !idStr::Cmp( map, "harvesterb" ) ) {
		AwardAchievement( 37 );
	} else if ( !idStr::Cmp( map, "spindlea" ) ) {
		AwardAchievement( 38 );
	} else if ( !idStr::Cmp( map, "spindleb" ) ) {
		AwardAchievement( 39 );
	} else if ( !idStr::Cmp( map, "girlfriendx" ) ) {
		AwardAchievement( 40 );
		if ( g_wicked.GetBool() ) {
			chaptersUnlocked |= 0x80;
		} else {
			chaptersUnlocked |= 0x08;
		}
	} else if ( !idStr::Cmp( map, "lotad" ) ) {
		AwardAchievement( 41 );
	} else if ( !idStr::Cmp( map, "keeperfortress" ) ) {
		AwardAchievement( 42 );
	} else if ( !idStr::Cmp( map, "spherebrain" ) ) {
		AwardAchievement( 43 );
		if ( g_wicked.GetBool() ) {
			AwardAchievement( 2 );
			SetDifficultyUnlocked( 2 );
		} else {
			AwardAchievement( 8 );
			SetDifficultyUnlocked( 1 );
		}
	}
}

/*
===========
vxStats::CheckKillAchievements
===========
*/
void vxStats::CheckKillAchievements( void ) {
	RetryAchievements();
	if ( savedStats.kills >= 50 ) {
		if ( savedStats.kills >= 125 ) {
			if ( savedStats.kills >= 250 ) {
				AwardAchievement( 11 );
			} else {
				AwardAchievement( 10 );
			}
		} else {
			AwardAchievement( 9 );
		}
	}
	if ( savedStats.teamKills >= 50 ) {
		if ( savedStats.teamKills >= 125 ) {
			if ( savedStats.teamKills >= 250 ) {
				AwardAchievement( 14 );
			} else {
				AwardAchievement( 13 );
			}
		} else {
			AwardAchievement( 12 );
		}
	}
	if ( savedStats.sniperKills >= 25 ) {
		AwardAchievement( 0 );
	}
	if ( savedStats.bowKills >= 25 ) {
		AwardAchievement( 15 );
	}
	if ( savedStats.wrenchKills >= 25 ) {
		AwardAchievement( 1 );
	}
	if ( savedStats.rifleKills >= 25 ) {
		AwardAchievement( 3 );
	}
	if ( savedStats.crawlerKills >= 25 ) {
		AwardAchievement( 4 );
	}
	if ( savedStats.autoCannonKills >= 25 ) {
		AwardAchievement( 5 );
	}
	if ( savedStats.rocketKills >= 25 ) {
		AwardAchievement( 6 );
	}
	if ( savedStats.leechKills >= 25 ) {
		AwardAchievement( 7 );
	}
	if ( savedStats.acidKills >= 25 ) {
		AwardAchievement( 16 );
	}
}

/*
===========
vxStats::AwardPokerAchievement
===========
*/
void vxStats::AwardPokerAchievement( void ) {
	AwardAchievement( 18 );
}

/*
===========
vxStats::AwardBlackJackAchievement
===========
*/
void vxStats::AwardBlackJackAchievement( void ) {
	AwardAchievement( 19 );
}

/*
===========
vxStats::AwardArcadeAchievement
===========
*/
void vxStats::AwardArcadeAchievement( void ) {
	if ( !arcadeAwarded ) {
		arcadeAwarded = true;
		AwardAchievement( 17 );
	}
}

/*
===========
vxStats::AwardAchievement
===========
*/
bool vxStats::AwardAchievement( int index ) {
	if ( Suspended() && !idAsyncNetwork::IsActive() ) {
		return true;
	}
	RetryAchievements();
	vxAchievementState_t *state = &achievementStates[index];
	if ( state->earned == 1 || state->state ) {
		return true;
	}
	if ( !achievementsRead ) {
		ReadAchievements();
		if ( !achievementsRead ) {
			return false;
		}
	}
	state->state = 1;
	achievements[index].dwAchievementId = state->id;
	achievements[index].dwUserIndex = XenonControllerID();
	achievementOverlapped[index].dwCompletionContext = index;
	if ( XUserWriteAchievements( 1, &achievements[index], &achievementOverlapped[index] ) == ERROR_SUCCESS ) {
		state->state = 0;
	}
	return true;
}

/*
===========
vxStats::vxStats
===========
*/
vxStats::vxStats( void ) {
	unknownC00 = 0.0;
	unknownBF0 = 1;
	difficultyUnlocked = 0;
	chaptersUnlocked = 0;
	unknownC20 = 100;
	achievementsRead = false;
	readFailed = true;
	Reset( false );
}

/*
===========
vxStats::ClearPlayerName
===========
*/
void vxStats::ClearPlayerName( void ) {
	memset( playerName, 0, sizeof( playerName ) );
}

/*
===========
vxStats::Reset
===========
*/
void vxStats::Reset( bool full ) {
	rifleDef = -1;
	sniperDef = -1;
	autoCannonDef = -1;
	grenadeDef = -1;
	wrenchDef = -1;
	altWrenchDef = -1;
	acidSprayDef = -1;
	acidCartridgeDef = -1;
	acidRicochetDef = -1;
	crawlerDef = -1;
	stickyCrawlerDef = -1;
	arrowDef = -1;
	plasmaDef = -1;
	sunbeamDef = -1;
	rocketDef = -1;
	railDef = -1;
	numDefs = 0;
	suspended = false;
	unknownC10 = -1;
	unknownBA4 = false;
	if ( full ) {
		achievementsRead = false;
		readFailed = true;
	}
	arcadeAwarded = false;
	unknownC14 = 0;
	for ( int i = 0; i < 32; i++ ) {
		memset( &unknown170[i], 0, sizeof( unknown170[i] ) );
	}
	memset( &current, 0, sizeof( current ) );
	current.local = true;
	memset( achievements, 0, sizeof( achievements ) );
	memset( achievementOverlapped, 0, sizeof( achievementOverlapped ) );
	memset( achievementStates, 0, sizeof( achievementStates ) );
	if ( full ) {
		memset( &savedStats, 0, sizeof( savedStats ) );
	}
	AddStatsCommands();
	table.Clear();
}

/*
===========
vxStats::StartReadAchievements
===========
*/
void vxStats::StartReadAchievements( void ) {
	if ( unknownBA4 || !g_VenomInputLatched.GetBool() ) {
		return;
	}
	achievementUser = g_VenomInputControllerID.GetInteger();
	memset( &readOverlapped, 0, sizeof( readOverlapped ) );
	readOverlapped.dwCompletionContext = unknownC20;
	DWORD size;
	HRESULT result = XUserCreateAchievementEnumerator( 0, g_VenomInputControllerID.GetInteger(), INVALID_XUID, XACHIEVEMENT_DETAILS_TFC, 0, VX_NUM_ACHIEVEMENTS, &size, &readEnumerator );
	if ( result != S_OK ) {
		readFailed = true;
		return;
	}
	readFailed = false;
	if ( size != sizeof( details ) ) {
		readFailed = true;
		return;
	}
	XEnumerate( readEnumerator, details, sizeof( details ), NULL, &readOverlapped );
	achievementsRead = false;
}

/*
===========
vxStats::RetryAchievements
===========
*/
void vxStats::RetryAchievements( void ) {
	for ( int i = 0; i < VX_NUM_ACHIEVEMENTS; i++ ) {
		if ( achievementStates[i].state == 1 && XHasOverlappedIoCompleted( &achievementOverlapped[i] ) ) {
			XGetOverlappedExtendedError( &achievementOverlapped[i] );
			if ( suspended ) {
				achievementStates[i].state = 0;
			} else {
				XUserWriteAchievements( 1, &achievements[i], &achievementOverlapped[i] );
			}
		}
	}
}

/*
===========
ListMPStats_f

Retail's command does nothing
===========
*/
static void ListMPStats_f( const idCmdArgs &args ) {
	xenonStats.ListStats();
}

/*
===========
TriggerAllAchievements_f

Retail's command does nothing
===========
*/
static void TriggerAllAchievements_f( const idCmdArgs &args ) {
	xenonStats.TriggerAllAchievements();
}

/*
===========
vxStats::GetInstance
===========
*/
vxStats *vxStats::GetInstance( void ) {
	return &xenonStats;
}

/*
===========
vxStats::SetDifficultyUnlocked
===========
*/
void vxStats::SetDifficultyUnlocked( int level ) {
	if ( difficultyUnlocked < level ) {
		difficultyUnlocked = level;
	}
}

/*
===========
vxStats::Suspend
===========
*/
void vxStats::Suspend( void ) {
	if ( !suspended ) {
		suspended = true;
	}
}

/*
===========
vxStats::Resume
===========
*/
void vxStats::Resume( void ) {
	suspended = false;
}

/*
===========
vxStats::Suspended
===========
*/
bool vxStats::Suspended( void ) {
	return suspended;
}

/*
===========
vxStats::SaveStats
===========
*/
int vxStats::SaveStats( void *data ) {
	memcpy( data, &savedStats, sizeof( savedStats ) );
	return sizeof( savedStats );
}

/*
===========
vxStats::LoadStats
===========
*/
int vxStats::LoadStats( const void *data ) {
	memcpy( &savedStats, data, sizeof( savedStats ) );
	return sizeof( savedStats );
}

/*
===========
vxStats::ReadAchievements

The title's achievement ids are not in award order
===========
*/
void vxStats::ReadAchievements( void ) {
	if ( unknownBA4 || readFailed ) {
		StartReadAchievements();
		return;
	}
	if ( !XHasOverlappedIoCompleted( &readOverlapped ) || XGetOverlappedExtendedError( &readOverlapped ) != ERROR_SUCCESS ) {
		return;
	}
	achievementsRead = true;
	for ( int i = 0; i < VX_NUM_ACHIEVEMENTS; i++ ) {
		switch ( details[i].dwId ) {
			case 7:
				achievementStates[0].id = 7;
				achievementStates[0].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 9:
				achievementStates[1].id = 9;
				achievementStates[1].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 11:
				achievementStates[3].id = 11;
				achievementStates[3].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 12:
				achievementStates[4].id = 12;
				achievementStates[4].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 13:
				achievementStates[5].id = 13;
				achievementStates[5].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 15:
				achievementStates[6].id = 15;
				achievementStates[6].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 16:
				achievementStates[7].id = 16;
				achievementStates[7].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 28:
				achievementStates[8].id = 28;
				achievementStates[8].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 29:
				achievementStates[2].id = 29;
				achievementStates[2].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 30:
				achievementStates[9].id = 30;
				achievementStates[9].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 31:
				achievementStates[10].id = 31;
				achievementStates[10].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 32:
				achievementStates[11].id = 32;
				achievementStates[11].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 33:
				achievementStates[12].id = 33;
				achievementStates[12].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 34:
				achievementStates[13].id = 34;
				achievementStates[13].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 35:
				achievementStates[14].id = 35;
				achievementStates[14].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 37:
				achievementStates[15].id = 37;
				achievementStates[15].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 38:
				achievementStates[16].id = 38;
				achievementStates[16].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 42:
				achievementStates[17].id = 42;
				achievementStates[17].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 43:
				achievementStates[18].id = 43;
				achievementStates[18].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 44:
				achievementStates[19].id = 44;
				achievementStates[19].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 46:
				achievementStates[21].id = 46;
				achievementStates[21].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 45:
				achievementStates[20].id = 45;
				achievementStates[20].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 47:
				achievementStates[22].id = 47;
				achievementStates[22].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 48:
				achievementStates[23].id = 48;
				achievementStates[23].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 49:
				achievementStates[24].id = 49;
				achievementStates[24].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 50:
				achievementStates[25].id = 50;
				achievementStates[25].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 51:
				achievementStates[26].id = 51;
				achievementStates[26].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 52:
				achievementStates[27].id = 52;
				achievementStates[27].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 53:
				achievementStates[28].id = 53;
				achievementStates[28].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 54:
				achievementStates[29].id = 54;
				achievementStates[29].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 55:
				achievementStates[30].id = 55;
				achievementStates[30].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 56:
				achievementStates[31].id = 56;
				achievementStates[31].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 57:
				achievementStates[32].id = 57;
				achievementStates[32].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 58:
				achievementStates[33].id = 58;
				achievementStates[33].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 59:
				achievementStates[34].id = 59;
				achievementStates[34].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 60:
				achievementStates[35].id = 60;
				achievementStates[35].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 61:
				achievementStates[36].id = 61;
				achievementStates[36].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 62:
				achievementStates[37].id = 62;
				achievementStates[37].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 63:
				achievementStates[38].id = 63;
				achievementStates[38].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 64:
				achievementStates[39].id = 64;
				achievementStates[39].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 65:
				achievementStates[40].id = 65;
				achievementStates[40].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 66:
				achievementStates[41].id = 66;
				achievementStates[41].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 67:
				achievementStates[42].id = 67;
				achievementStates[42].earned = AchievementEarned( details[i].dwFlags );
				break;
			case 68:
				achievementStates[43].id = 68;
				achievementStates[43].earned = AchievementEarned( details[i].dwFlags );
				break;
		}
	}
	CloseHandle( readEnumerator );
}

/*
===========
vxStats::TriggerAllAchievements

Empty, as is ListStats. Retail has two empty functions, before and behind SetPlayerName, and two console commands that do nothing. That the commands
call them, and which one is which, is INFERRED. Names UNVERIFIED
===========
*/
void vxStats::TriggerAllAchievements( void ) {
}

/*
===========
vxStats::GetStats
===========
*/
vxStatEntry_t *vxStats::GetStats( const char *name ) {
	if ( !idStr::Cmpn( playerName, name, sizeof( playerName ) ) ) {
		return &current;
	}
	vxStatEntry_t *stats;
	if ( !table.Get( name, &stats ) ) {
		vxStatEntry_t empty;
		memset( &empty, 0, sizeof( empty ) );
		table.Set( name, empty );
		table.Get( name, &stats );
	}
	return stats;
}

/*
================
vxStats::SetPlayerName
================
*/
void vxStats::SetPlayerName( const char *name ) {
	strncpy( playerName, name, sizeof( playerName ) );
}

/*
================
vxStats::ListStats

See TriggerAllAchievements
================
*/
void vxStats::ListStats( void ) {
}
