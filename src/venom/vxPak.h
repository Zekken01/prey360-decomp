#ifndef __VXPAK_H__
#define __VXPAK_H__

/*
===============================================================================

	Venom's binary pak loader. Each map ships as four files, <map>.BPak0 to
	<map>.BPak3; the loader keeps one list of open pak files for each.
	idFileSystemLocal holds one vxPak at 0x28 and forwards its Venom virtuals
	(slots 60-65) to it. Names, signatures and most fields are UNVERIFIED.

===============================================================================
*/

extern idCVar			ven_UseBinPaks;		// in FileSystem.cpp

// One open pak file. Fields UNVERIFIED.
class vxPakFile {
public:
	virtual				~vxPakFile( void );

	int					unknown04;
	idStr				name;							// 0x08: path passed to CreateFile
	int					unknown28;
	int					unknown2C;
	int					size;							// 0x30
	int					unknown34;
	int					unknown38;
	bool				unknown3C;
};

class vxPakEntry {			// 0x64 list element. UNKNOWN
public:
						~vxPakEntry( void );			// 0x828DB070
};

// The paks one map needs: up to ten files in each of six categories. Category N
// holds <map>.BPakN; multiplayer maps add Multiplayer\MPCommon.BPakN as well.
#define VX_PAK_CATEGORIES		6
#define VX_PAK_MAX_CATEGORY_FILES	10

class vxPakMap {
public:
						vxPakMap( void );				// 0x827CB780
						~vxPakMap( void );				// 0x827CB6F0

	int					GetNumFiles( unsigned int cat ) const;	// 0x827CB698
	idStr				GetFile( int index, unsigned int cat ) const;	// 0x827CB840
	bool				AddFile( const char *file, unsigned int cat );	// 0x827CB938
	bool				AddFile( const idStr &file, unsigned int cat );	// 0x827CBA90 (LTCG copy for cat 1)
	int					NameStartsWith( const char *text ) const;	// 0x827CB6B8, no callers. UNVERIFIED

	void				Clear( void ) { for ( int i = 0; i < VX_PAK_CATEGORIES + 1; i++ ) { numFiles[i] = 0; } }

	idStr				name;							// 0x00
	idStr				files[VX_PAK_CATEGORIES + 1][VX_PAK_MAX_CATEGORY_FILES];	// 0x20
	int					numFiles[VX_PAK_CATEGORIES + 1];	// 0x8E0
};

typedef struct vxPakSet_s {
	idList<vxPakFile *>	files;							// 0x00
	int					bytes;							// 0x10: total size of the open files
} vxPakSet_t;

class vxPak {
public:
						vxPak( void );					// 0x827BE230
						~vxPak( void );					// 0x827BFC90

	int					Open( const char *name );		// 0x827CA8E8: loads a pak by name
	void				Unknown5B0( bool arg );			// 0x827BE5B0
	int					OpenLoadingPak( void );			// 0x827CB070: opens "game/Loading"
	void				Unknown7628( void );			// 0x827C7628
	void				Unknown8A00( void );			// 0x827C8A00
	bool				ContentDevicesConnected( void );	// 0x827BDFD0
	bool				BuildMapList( void );			// 0x827C0F98
	void				MarkAllFiles( void );			// 0x827BE0C0: sets a flag on every open pak file. UNVERIFIED
	int					ReadInt( byte **data );			// 0x827BDFA8, no callers
	int					OpenFileSize( vxPakFile *file );	// 0x827BE1B8: the file's size, or -1
	static void			GetLine( char **line, char **text );	// 0x827BE038
	idStr				WideToStr( const WCHAR *wide );	// 0x827BE438

	vxPakSet_t			sets[4];						// 0x00: BPak0..BPak3
	idList<vxPakFile *>	unknown50;						// 0x50: element type UNKNOWN
	int					unknown60;
	idList<vxPakEntry *>	table;						// 0x64: read through the file system (slots 66, 67)
	int					unknown74;						// UNKNOWN
	ULONGLONG			unknown78;
	ULONGLONG			unknown80;
	int					openCount;						// 0x88
	int					totalBytes;						// 0x8C
	int					unknown90;
	idStr				unknown94;
	int					unknownB4;						// cleared by Open
	float				progress;						// 0xB8: set by Open; read and zeroed through the file system (slots 25, 26)
	idStr				basePath;						// 0xBC: set through the file system (slot 57)
	DWORD				fileAttributes;					// 0xDC: passed to CreateFile
	int					unknownE0;						// 0xE0: BuildMapList sets 100
	idList<vxPakMap *>	maps;							// 0xE4: filled by BuildMapList
	bool				unknownF4;
	byte				currentContent;					// 0xF5: index into contents. UNVERIFIED
	XCONTENT_DATA		contents[64];					// 0xF8
	byte				unknown4DF8[0x4E30 - 0x4DF8];	// UNKNOWN
	DWORD				contentCount;					// 0x4E30
	byte				unknown4E34[0x4E58 - 0x4E34];	// UNKNOWN
};

#endif /* !__VXPAK_H__ */
