/*
===============================================================================

	Venom's achievement and multiplayer stats tracker. See vxStats.h.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "../game/Game_local.h"	// XENON: retail's initializer table has this file's header constants before xenonStats
#include "vxStats.h"

extern idCVar			g_VenomInputControllerID;

vxStats					xenonStats;

/*
===========
TriggerAllAchievements_f

Retail's command does nothing
===========
*/
static void TriggerAllAchievements_f( const idCmdArgs &args ) {
}

/*
===========
ListMPStats_f

Retail's command does nothing
===========
*/
static void ListMPStats_f( const idCmdArgs &args ) {
}

/*
===========
vxStats::RetryAchievements
===========
*/
void vxStats::RetryAchievements( void ) {
	for ( int i = 0; i < VX_NUM_ACHIEVEMENTS; i++ ) {
		if ( achievementStates[i].state == 1 && achievementOverlapped[i].InternalLow != ERROR_IO_PENDING ) {
			XGetOverlappedExtendedError( &achievementOverlapped[i] );
			if ( unknownC0C ) {
				achievementStates[i].state = 0;
			} else {
				XUserWriteAchievements( 1, &achievements[i], &achievementOverlapped[i] );
			}
		}
	}
}

/*
===========
vxStats::Reset
===========
*/
void vxStats::Reset( bool full ) {
	unknownBA8[0] = -1;
	unknownBA8[1] = -1;
	unknownBA8[2] = -1;
	unknownBA8[3] = -1;
	unknownBBC[0] = -1;
	unknownBBC[1] = -1;
	unknownBBC[2] = -1;
	unknownBBC[3] = -1;
	unknownBBC[4] = -1;
	unknownBBC[5] = -1;
	unknownBBC[6] = -1;
	unknownBBC[7] = -1;
	unknownBBC[8] = -1;
	unknownBBC[9] = -1;
	unknownBB8 = -1;
	unknownBE4 = -1;
	unknownBE8 = 0;
	unknownC0C = false;
	unknownC10 = -1;
	unknownBA4 = false;
	if ( full ) {
		achievementsRead = false;
		unknown18A5 = true;
	}
	unknown18A6 = false;
	unknownC14 = 0;
	memset( unknown170, 0, sizeof( unknown170 ) );
	memset( &current, 0, sizeof( current ) );
	current.unknown00 = true;
	memset( achievements, 0, sizeof( achievements ) );
	memset( achievementOverlapped, 0, sizeof( achievementOverlapped ) );
	memset( achievementStates, 0, sizeof( achievementStates ) );
	if ( full ) {
		memset( savedStats, 0, sizeof( savedStats ) );
	}
	cmdSystem->AddCommand( "TriggerAllAchievements", TriggerAllAchievements_f, CMD_FL_SYSTEM, "Triggers All Achievements" );
	cmdSystem->AddCommand( "ListMPStats", ListMPStats_f, CMD_FL_SYSTEM, "List All Collected MP Stats" );
	table.Clear();
}

/*
===========
vxStats::vxStats
===========
*/
vxStats::vxStats( void ) {
	unknownC00 = 0.0;
	unknownBF0 = 1;
	unknownC18 = 0;
	unknownC1C = 0;
	unknownC20 = 100;
	achievementsRead = false;
	unknown18A5 = true;
	Reset( false );
}

/*
===========
vxStats::AwardAchievement
===========
*/
bool vxStats::AwardAchievement( int index ) {
	if ( unknownC0C && !idAsyncNetwork::IsActive() ) {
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
	achievements[index].dwAchievementId = state->unknown0;
	achievements[index].dwUserIndex = g_VenomInputControllerID.GetInteger();
	achievementOverlapped[index].dwCompletionContext = index;
	if ( XUserWriteAchievements( 1, &achievements[index], &achievementOverlapped[index] ) == ERROR_SUCCESS ) {
		state->state = 0;
	}
	return true;
}
