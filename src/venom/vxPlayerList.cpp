/*
===============================================================================

	Venom's match player list (see vxPlayerList.h). Written from retail.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

extern idCVar		g_VenomInputControllerID;

#include "vxPlayerList.h"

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
vxPlayerList::GetScore
===========
*/
int vxPlayerList::GetScore( char player ) {
	return scores[player];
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
================
vxPlayerList::GetName
================
*/
const char *vxPlayerList::GetName( char player ) const {
	return names[player].c_str();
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
vxPlayerList::GetDisplayName
===========
*/
const char *vxPlayerList::GetDisplayName( char row ) {
	return displayNames[row].c_str();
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
