#ifndef __VXSTATS_H__
#define __VXSTATS_H__

/*
===============================================================================

	Venom's achievement and multiplayer stats tracker. One global (xenonStats,
	0x836D7FB8). The minigames, god mode, the level end and the multiplayer death
	messages report to it. Class, method and field names are UNVERIFIED.

===============================================================================
*/

#include <xonline.h>

static const int VX_NUM_ACHIEVEMENTS = 44;

struct vxAchievementState_t {
	DWORD				id;						// the title's achievement id
	bool				earned;
	byte				state;					// 1 while its write is pending
	byte				unknown6[2];
};

struct vxStatEntry_t {							// 0x4C bytes, the value type of the stats table. Names from the
	bool				local;						// projectile that raises each count; UNVERIFIED. local: this console's player
	int					unknown04;
	int					unknown08;
	int					unknown0C;
	int					teamKills;					// 0x10: kills in Team DM
	int					kills;						// 0x14
	int					deaths;						// 0x18
	int					suicides;					// 0x1C
	int					wrenchKills;				// 0x20
	int					explosiveKills;				// 0x24: grenade, crawler and rocket
	int					unknown28;
	int					bowKills;					// 0x2C
	int					rifleKills;					// 0x30
	int					sniperKills;				// 0x34
	int					crawlerKills;				// 0x38
	int					autoCannonKills;			// 0x3C
	int					rocketKills;				// 0x40
	int					acidKills;					// 0x44
	int					leechKills;					// 0x48
};

struct vxSavedStats_t : public vxStatEntry_t {	// 0x58 bytes, kept in the profile settings
	int					unknown4C;
	int					matchesStarted;				// 0x50
	int					rankedMatches;					// 0x54
};

class vxStats {
public:
						vxStats( void );						// 0x827F1488

	void				ClearPlayerName( void );				// 0x827F1018
	void				SetPlayerName( const char *name );		// 0x827F1018
	void				ListStats( void );						// 0x827F1010: UNVERIFIED name
	void				TriggerAllAchievements( void );			// 0x827F1028: UNVERIFIED name
	int					SaveStats( void *data );				// 0x827F1030: returns the size
	int					LoadStats( const void *data );			// 0x827F1060
	bool				Suspended( void );						// 0x827F1098
	void				Resume( void );							// 0x827F10A0
	void				Suspend( void );						// 0x827F10B0
	void				SetDifficultyUnlocked( int level );		// 0x827F10C8
	static vxStats *	GetInstance( void );					// 0x827F10E0

	void				RetryAchievements( void );				// 0x827F1100: re-sends finished achievement writes
	void				StartReadAchievements( void );			// 0x827F1180: asks for the list of earned achievements
	void				Reset( bool full );						// 0x827F1288
	vxStatEntry_t *		GetStats( const char *name );			// 0x827F1538: adds the player if new
	void				ReadAchievements( void );				// 0x827F18B8: takes the finished list
	bool				AwardAchievement( int index );			// 0x827F1E88
	void				AwardArcadeAchievement( void );			// 0x827F1F98: at most once between resets
	void				AwardBlackJackAchievement( void );		// 0x827F1FB8
	void				AwardPokerAchievement( void );			// 0x827F1FC0
	void				CheckKillAchievements( void );			// 0x827F1FC8
	void				LevelCompleted( const char *map, bool wicked );	// 0x827F2140: wicked is unused
	void				MatchFinished( bool ranked );				// 0x827F2BD8
	void				StartMatch( bool ranked );				// 0x827F2C08: ranked is unused
	void				LearnProjectile( const char *name, int def );	// 0x827F2D10: notes which decl index each projectile has
	void				AwardRankedAchievement( void );			// 0x827F3508

	void				AddRocketKill( const char *name );		// 0x827F3510
	void				AddBowKill( const char *name );			// 0x827F3560
	void				AddLeechKill( const char *name );		// 0x827F35B0
	void				AddAcidKill( const char *name );		// 0x827F3600
	void				AddAutoCannonKill( const char *name );	// 0x827F3650
	void				AddCrawlerKill( const char *name );		// 0x827F3698
	void				AddRifleKill( const char *name );		// 0x827F36E8
	void				AddSniperKill( const char *name );		// 0x827F3738
	void				AddWrenchKill( const char *name );		// 0x827F3788
	void				RemoveTeamKill( const char *name );		// 0x827F37D8
	void				RemoveKill( const char *name );			// 0x827F3840
	void				AddExplosiveKill( const char *name );	// 0x827F3890
	void				AddSuicide( const char *name );			// 0x827F38E0
	void				AddDeath( const char *name );			// 0x827F3930
	void				AddTeamKill( const char *name );		// 0x827F3980
	void				AddKill( const char *name );			// 0x827F39E8
	void				AddWeaponKill( int def, const char *name );	// 0x827F3A38
	void				LevelStarted( const char *map, bool multiplayer );	// 0x827F3C28: sets the rich presence

	vxAchievementState_t	achievementStates[VX_NUM_ACHIEVEMENTS];	// 0x000
	char				playerName[16];							// 0x160: the local player's gamertag
	vxStatEntry_t		unknown170[32];							// 0x170: cleared by Reset one by one. UNVERIFIED: the type is taken from the size, 32 * 0x4C
	idHashTable<vxStatEntry_t>	table;							// 0xAF0: the other players, by name
	vxStatEntry_t		current;								// 0xB00: the local player, this match
	vxSavedStats_t		savedStats;								// 0xB4C: the local player, all matches
	bool				unknownBA4;
	int					rifleDef;								// 0xBA8: projectile decl indices, -1 until LearnProjectile
	int					sniperDef;
	int					autoCannonDef;
	int					grenadeDef;
	int					rocketDef;
	int					wrenchDef;
	int					altWrenchDef;
	int					acidSprayDef;
	int					acidCartridgeDef;
	int					acidRicochetDef;
	int					crawlerDef;
	int					stickyCrawlerDef;
	int					arrowDef;
	int					plasmaDef;
	int					sunbeamDef;
	int					railDef;
	int					numDefs;								// 0xBE8: how many of the above are known
	int					achievementUser;						// 0xBEC: the controller the list is read for
	int					unknownBF0;								// 1 at start
	byte				unknownBF4[0xC00 - 0xBF4];
	double				unknownC00;
	byte				unknownC08[0xC0C - 0xC08];
	bool				suspended;								// 0xC0C: finished achievement writes are dropped, not re-sent
	bool				unknownC0D;								// 0xC0D: kept in save games, like the next and unknownC14
	bool				unknownC0E;
	int					unknownC10;								// 0 on feedingtowera and b, 1 on shuttlea, else -1
	int					unknownC14;
	int					difficultyUnlocked;						// 0xC18: 1 game finished, 2 on Cherokee. Kept in the profile settings
	int					chaptersUnlocked;						// 0xC1C: bits 0-3 finished feedingtowerd, shuttleb, superportal and girlfriendx; 4-7 on Cherokee. Kept in the profile settings, as a byte
	int					unknownC20;								// 100 at start; the list read's completion context
	XUSER_ACHIEVEMENT	achievements[VX_NUM_ACHIEVEMENTS];		// 0xC24
	XOVERLAPPED			achievementOverlapped[VX_NUM_ACHIEVEMENTS];	// 0xD84
	XOVERLAPPED			readOverlapped;							// 0x1254
	HANDLE				readEnumerator;							// 0x1270
	XACHIEVEMENT_DETAILS	details[VX_NUM_ACHIEVEMENTS];		// 0x1274
	bool				achievementsRead;						// 0x18A4: ReadAchievements took the list
	bool				readFailed;								// 0x18A5: the list must be asked for again
	bool				arcadeAwarded;							// 0x18A6
};

extern vxStats			xenonStats;

#endif /* !__VXSTATS_H__ */
