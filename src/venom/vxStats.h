#ifndef __VXSTATS_H__
#define __VXSTATS_H__

/*
===============================================================================

	Venom's achievement and multiplayer stats tracker. One global (xenonStats,
	0x836D7FB8). The minigames, god mode, the level end and the multiplayer death
	messages report to it. Names and most fields UNVERIFIED.

===============================================================================
*/

#include <xonline.h>

static const int VX_NUM_ACHIEVEMENTS = 44;

struct vxAchievementState_t {
	int					unknown0;
	byte				earned;					// 1 once awarded. Name UNVERIFIED
	byte				state;					// 1 while its write is pending
	byte				unknown6[2];
};

struct vxStatEntry_t {							// 0x4C bytes, the value type of the stats table
	bool				unknown00;
	byte				unknown01[0x4C - 1];
};

class vxStats {
public:
						vxStats( void );						// 0x827F1488

	void				Reset( bool full );						// 0x827F1288
	bool				AwardAchievement( int index );			// 0x827F1E88
	void				ReadAchievements( void );				// 0x827F18B8: fills in which are earned. UNVERIFIED name
	void				RetryAchievements( void );				// 0x827F1100: re-sends finished achievement writes

	vxAchievementState_t	achievementStates[VX_NUM_ACHIEVEMENTS];	// 0x000
	byte				unknown160[0x170 - 0x160];
	byte				unknown170[0xAF0 - 0x170];				// cleared by Reset
	idHashTable<vxStatEntry_t>	table;							// 0xAF0
	vxStatEntry_t		current;								// 0xB00
	int					savedStats[22];							// 0xB4C: kept in the profile settings
	bool				unknownBA4;
	int					unknownBA8[4];							// 0xBA8: -1 after Reset
	int					unknownBB8;
	int					unknownBBC[10];
	int					unknownBE4;
	int					unknownBE8;
	byte				unknownBEC[0xBF0 - 0xBEC];
	int					unknownBF0;								// 1 at start
	byte				unknownBF4[0xC00 - 0xBF4];
	double				unknownC00;
	byte				unknownC08[0xC0C - 0xC08];
	bool				unknownC0C;								// set: finished achievement writes are dropped, not re-sent
	int					unknownC10;
	int					unknownC14;
	int					unknownC18;								// kept in the profile settings
	int					unknownC1C;								// kept in the profile settings, as a byte
	int					unknownC20;								// 100 at start
	XUSER_ACHIEVEMENT	achievements[VX_NUM_ACHIEVEMENTS];		// 0xC24
	XOVERLAPPED			achievementOverlapped[VX_NUM_ACHIEVEMENTS];	// 0xD84
	byte				unknown1254[0x18A4 - 0x1254];
	bool				achievementsRead;						// 0x18A4: set by ReadAchievements. Name UNVERIFIED
	bool				unknown18A5;
	bool				unknown18A6;
};

extern vxStats			xenonStats;

#endif /* !__VXSTATS_H__ */
