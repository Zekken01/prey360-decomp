#ifndef __VXPLAYERLIST_H__
#define __VXPLAYERLIST_H__

#include <xonline.h>

/*
===============================================================================

	Venom's list of the players in a Live or system link match, for the lobby, the scoreboard
	and the player review screen. One global (xenonPlayerList, 0x836D7528), used by vxLive and
	the menu code. Class, method and field names are UNVERIFIED.

===============================================================================
*/

static const int VX_MAX_PLAYERS			= 8;
static const int VX_MAX_DISPLAY_ROWS	= 12;		// the players plus the team header rows
static const int VX_MAX_FEEDBACK		= 16;

// XENON: rows of the display order that are not players
static const char VX_ROW_SPACE			= -1;
static const char VX_ROW_TEAM0			= -2;
static const char VX_ROW_TEAM1			= -3;

static const char VX_SCORE_NONE			= -99;		// a player without a score yet

class vxPlayerList {
public:
						vxPlayerList( void ) { numPlayers = 0; localXuid = 0; }
						~vxPlayerList( void ) {}						// retail's copy stands right behind the constructor's

	void				SetLobbyOrder( int teamGame );					// 0x82806C00: the local player first, by team
	int					GetDeaths( char player );						// 0x82806E58
	int					GetScore( char player );						// 0x82806E78
	void				ClearScores( void );							// 0x82806E98
	BOOL				CheckTalking( char player );					// 0x82806EE8: counts the talking mark down
	char				FindPlayer( XUID xuid );						// 0x82806F20: -1 if not in the list
	const char *		GetDisplayName( char row );						// 0x82807EC0
	void				SetScoreboardValue( const char *name, int value );	// 0x82807EE0
	void				SetScore( const char *name, int score, int deaths );	// 0x82807F88
	void				ShowFeedbackReview( int row );					// 0x82808040: the console's player review. Names of these four UNVERIFIED
	void				ShowFeedbackGamerCard( int row );				// 0x82808078
	void				ShowDisplayGamerCard( int row );				// 0x828080B0
	void				ShowGamerCard( int player );					// 0x828080E8
	void				SetReady( XUID xuid, int isReady );				// 0x82808120
	BOOL				CheckTalking( XUID xuid );						// 0x82808178
	void				SetTalking( XUID xuid, int isTalking );			// 0x828081F0
	void				AddRecentPlayer( const char *name, XUID xuid );	// 0x82809858: keeps the last 16
	void				AddFeedbackPlayer( const char *name, XUID xuid );	// 0x82809998
	void				ListFeedback( idListGUI *list );				// 0x8280C498: fills the list of players to review
	void				SetScoreboardOrder( int teamGame );				// 0x82809A58: by score, then deaths
	void				RemovePlayer( XUID xuid );						// 0x82809EE8
	void				AddPlayer( const char *name, XUID xuid, int team );	// 0x8280A028

	int					GetRow( int row ) const {
							if ( row >= numRows ) {
								return VX_SCORE_NONE;
							}
							return rows[row];
						}
	int					GetNumRows( void ) const { return numRows; }
	int					GetNumPlayers( void ) const { return numPlayers; }
	void				Clear( void ) { numPlayers = 0; }
	const char *		GetName( char player ) const { return names[player].c_str(); }
	XUID				GetDisplayXuid( int row ) const { return displayXuids[row]; }
	int					GetTeamScore( int team ) const { return teamScores[team]; }
	int					GetScoreboardValue( int player ) const { return scoreboardValues[player]; }
	int					GetUnknown888( char player ) const { return unknown888[player]; }
	int					IsReady( char player ) const { return ready[player]; }
	void				ClearFeedback( void ) { numFeedback = 0; numRecent = 0; }
	void				SetTeamScores( int score0, int score1 ) { teamScores[0] = score0; teamScores[1] = score1; }

	idStr				names[VX_MAX_PLAYERS];							// 0x000
	idStr				displayNames[VX_MAX_DISPLAY_ROWS];				// 0x100
	idStr				feedbackNames[VX_MAX_FEEDBACK];					// 0x280: the players of the last match
	idStr				recentNames[VX_MAX_FEEDBACK];					// 0x480
	XUID				xuids[VX_MAX_PLAYERS];							// 0x680
	XUID				displayXuids[VX_MAX_DISPLAY_ROWS];				// 0x6C0
	XUID				localXuid;										// 0x720
	XUID				feedbackXuids[VX_MAX_FEEDBACK];					// 0x728
	XUID				recentXuids[VX_MAX_FEEDBACK];					// 0x7A8
	char				scores[VX_MAX_PLAYERS];							// 0x828
	char				deaths[VX_MAX_PLAYERS];							// 0x830
	char				numPlayers;										// 0x838
	char				numRows;										// 0x839
	char				firstRow;										// 0x83A
	char				rows[VX_MAX_DISPLAY_ROWS + 1];					// 0x83B: player numbers and VX_ROW_ values
	int					talking[VX_MAX_PLAYERS];						// 0x848
	int					ready[VX_MAX_PLAYERS];							// 0x868
	int					unknown888[VX_MAX_PLAYERS];						// 0x888: UNKNOWN
	int					teams[VX_MAX_PLAYERS];							// 0x8A8
	int					teamScores[2];									// 0x8C8
	int					scoreboardValues[VX_MAX_PLAYERS];				// 0x8D0: UNKNOWN, set by vxLive with the scores
	int					numFeedback;									// 0x8F0
	int					numRecent;										// 0x8F4
};

extern vxPlayerList		xenonPlayerList;

#endif /* !__VXPLAYERLIST_H__ */
