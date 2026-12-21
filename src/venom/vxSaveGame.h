#ifndef __VXSAVEGAME_H__
#define __VXSAVEGAME_H__

#include <xonline.h>

/*
===============================================================================

	Venom's save-game storage: "save:\savegame.dat" through XContent, and the autosave,
	which goes to the profile's title-specific setting 1. One global (xenonSaveGame, 0x836D0258, 0x7CC0 bytes) sits after sessLocal. Retail has
	no names for the class or its fields; all are UNVERIFIED. Only the parts
	idCommonLocal::Frame uses are laid out so far.

===============================================================================
*/

class vxSaveGame {
public:
	int					Begin( int contentType, void *buffer, const char *mapName );	// 0x82807050: 1 when ready to write, -1/-2 on failure
	void				Write( void *buffer, int size );		// 0x82808C48: starts writing the buffer to the profile
	int					Poll( void );							// 0x828073E8: nonzero once no write is pending

	byte				unknown0000[0x3628];					// UNKNOWN
	XUSER_PROFILE_SETTING	autosaveSetting;					// 0x3628: XPROFILE_TITLE_SPECIFIC1
	byte				unknown3650[0x37A4 - 0x3650];			// UNKNOWN
	XOVERLAPPED			overlapped;								// 0x37A4
	byte				unknown37C0[0x37D8 - 0x37C0];			// UNKNOWN
	int					state;									// 0x37D8: -1 idle, 1 opening, 4 writing
	byte				unknown37DC[0x37F0 - 0x37DC];			// UNKNOWN
	HANDLE				file;									// 0x37F0
	byte				unknown37F4[0x37F8 - 0x37F4];			// UNKNOWN
	int					autosavePending;						// 0x37F8
	bool				autosaveWriting;						// 0x37FC
	byte				unknown37FD[0x3C11 - 0x37FD];			// UNKNOWN
	bool				unknown3C11;							// 0x3C11: cleared by Frame once no write is pending
	byte				unknown3C12[0x7CC0 - 0x3C12];			// UNKNOWN
};

#endif /* !__VXSAVEGAME_H__ */
