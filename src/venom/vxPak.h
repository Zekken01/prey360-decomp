#ifndef __VXPAK_H__
#define __VXPAK_H__

/*
===============================================================================

	Venom's pak loader. idFileSystemLocal holds one at 0x28 (0xBC bytes) and
	forwards its Venom virtuals (slots 60-65) to it. Names, signatures and most
	fields UNVERIFIED; the methods are not written yet.

===============================================================================
*/

class vxPak {
public:
	int					Open( const char *name );		// 0x827CA8E8: loads a pak by name
	void				Unknown5B0( bool arg );			// 0x827BE5B0
	int					OpenLoadingPak( void );			// 0x827CB070: opens "game/Loading"
	void				Unknown7628( void );			// 0x827C7628
	void				Unknown8A00( void );			// 0x827C8A00
	void				UnknownDFD0( void );			// 0x827BDFD0

	byte				unknown00[0x64];				// UNKNOWN
	int					count;							// 0x64: entries in table
	int					unknown68[2];					// UNKNOWN
	int *				table;							// 0x70
	byte				unknown74[0xB4 - 0x74];			// UNKNOWN
	int					unknownB4;						// 0xB4: cleared by Open
	float				progress;						// 0xB8: set by Open; read and zeroed through the file system (slots 25, 26)
};

#endif /* !__VXPAK_H__ */
