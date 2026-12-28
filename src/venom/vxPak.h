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

#include "vxContent.h"

extern idCVar			ven_UseBinPaks;		// in FileSystem.cpp
extern idCVar			ven_AllowPakSingleFileReads;

extern idList<idStr>	xenonContentNames;				// cleared by EnumerateContent. UNVERIFIED
extern bool				xenonContentEnabled[32];		// set by EnumerateContent. UNVERIFIED
// Framework: a string table loaded in the background (Common.cpp)
void					Com_StartLanguageLoad( const char *path );	// 0x8284F1E8
bool					Com_FinishLanguageLoad( void );				// 0x82855828

extern vxContent *		xenonCurrentContent;			// 0x829D5074: the package mounted last. UNVERIFIED

// The steps of MountContent, in retail's order of values. Names UNVERIFIED.
typedef enum {
	CONTENT_IDLE,
	CONTENT_LISTING,				// XEnumerate is running
	CONTENT_OPEN,					// open package number currentContent
	CONTENT_OPENING,
	CONTENT_READING,				// reading content.txt
	CONTENT_STRINGS,				// loading its string table
	CONTENT_DEFS,					// loading its .def file
	CONTENT_MATERIALS,				// loading its .mtr file
	CONTENT_MAP,					// a map package
	CONTENT_CHARACTERS,				// a player model package
	CONTENT_CLOSE
} vxContentState_t;

// One open pak file. The class name is from retail's RTTI, the fields are UNVERIFIED.
class CVenomPakEntry {
public:
						CVenomPakEntry( void );				// 0x827CB228
	virtual				~CVenomPakEntry( void );				// 0x827CB1B8

	void				FreeBuffer( void );				// 0x827CB0F0
	bool				CopyData( const byte *data, int length );	// 0x827CB150: copies length bytes from data + offset
	void				SetPath( const char *file, bool addBasePath );	// 0x827CB2B8: [<base path>base\]<file>, lower case, backslashes. Every caller passes true
	void				SetName( const idStr &file, bool addBasePath );	// 0x827CB498: the same for an idStr. Every caller passes false, so retail lacks the first branch
	const idStr &		GetName( void ) const { return name; }	// inlined everywhere, like the next. Names UNVERIFIED
	int					GetSize( void ) const { return size; }
	idStr				GetFileName( void );			// 0x827CB5A0: name without its path

	bool				unknown04;
	idStr				name;							// 0x08: path passed to CreateFile
	int					category;						// 0x28: BPak index, 0-3 (6 until set)
	int					offset;							// 0x2C
	int					size;							// 0x30
	byte *				buffer;							// 0x34
	unsigned int		unknown38;						// 0x38: summed when the same file is added twice
	bool				keep;							// 0x3C: CloseFiles( false ) leaves the file open. UNVERIFIED
};

// A texture with the parameters it is loaded with. The class name is from retail's RTTI, the fields are UNVERIFIED.
// The loaders only allocate plain CVenomPakEntry objects, so PrecacheImage reads past their end; it does so only for
// entries of category 1.
class CVenomPakTextureEntry : public CVenomPakEntry {
public:
	virtual				~CVenomPakTextureEntry( void );	// 0x828FB238

	byte				filter;							// 0x40: textureFilter_t
	byte				repeat;							// 0x41: textureRepeat_t
	byte				depth;							// 0x42: textureDepth_t
	byte				cubeMap;						// 0x43: cubeFiles_t
	bool				allowDownSize;					// 0x44
	bool				highRes;						// 0x45
	int					unknown48;						// UNKNOWN
	CVenomPakEntry *	unknown4C;						// deleted with the entry; its class is UNKNOWN, only that it has a virtual destructor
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
	bool				NameStartsWith( const char *text ) const;	// 0x827CB6B8
						// both forms, as of AddFile. A guess: vxPak::FindMap stands a round of the linker later than without it
	bool				NameStartsWith( const idStr &text ) const { return NameStartsWith( text.c_str() ); }

	void				SetName( const char *text ) { name = text; }	// inlined in retail; the function name is a guess
	void				Clear( void ) { for ( int i = 0; i < VX_PAK_CATEGORIES + 1; i++ ) { numFiles[i] = 0; } }

	idStr				name;							// 0x00
	idStr				files[VX_PAK_CATEGORIES + 1][VX_PAK_MAX_CATEGORY_FILES];	// 0x20
	int					numFiles[VX_PAK_CATEGORIES + 1];	// 0x8E0
};

class vxPak {
public:
						vxPak( void );					// 0x827BE230
						~vxPak( void );					// 0x827BFC90

	bool				Open( const char *name );		// 0x827CA8E8: loads a pak by name
	void				CloseFiles( bool all );			// 0x827BE5B0: all, or only files without the keep flag. UNVERIFIED
	bool				OpenLoadingPak( void );			// 0x827CB070: opens "game/Loading"
	bool				EnumerateContent( DWORD userIndex );	// 0x827C7628: starts listing the user's marketplace content
	bool				MountContent( DWORD userIndex, ULONGLONG *mask );	// 0x827C8A00: one step of mounting the listed packages; true when done
	void				Init( void );					// 0x827CAFF0: map list, the always-loaded paks, then FrontEnd
	bool				ContentDevicesConnected( void );	// 0x827BDFD0
	bool				BuildMapList( void );			// 0x827C0F98
	void				MarkAllFiles( bool keep );		// 0x827BE0C0: sets the keep flag on every open pak file (LTCG made a keep = true copy)
	HANDLE				OpenPakFile( const char *path, DWORD access, DWORD share, DWORD disposition, DWORD attributes );	// 0x827BDF88: inlined everywhere
	int					ReadInt( char **text );			// 0x827BDFA8: inlined everywhere
	int					BeginBinPaks( void );			// 0x827BDFC8: UNVERIFIED names for these two
	void				WriteBinPaks( void );			// 0x827BDFC0
	int					OpenFileSize( CVenomPakEntry *file );	// 0x827BE1B8: the file's size, or -1
	static void			GetLine( char **line, char **text );	// 0x827BE038
	idStr				WideToStr( const WCHAR *wide );	// 0x827BE438
	static void			ParseQuoted( char **text, idStr &out );	// 0x827BFBF0
	idStr				ReadLine( char **text );		// 0x827BFF00
	int					ReadLineInt( char **text );		// 0x827BFFB0
	vxPakMap *			FindMap( const idStr &name );	// 0x827C0F08: first map whose name starts with name
	bool				IsNewFile( CVenomPakEntry *file );	// 0x827BEE68: false if its set already has the file
	bool				CloseFile( CVenomPakEntry *file );	// 0x827BF120: closes the open file with the same name
	int					GetFileCategory( const char *file );	// 0x827BF620: BPak index from the extension
	bool				AddFile( CVenomPakEntry *file, bool loaded );	// 0x827C0090: adds an open file to its set
	idStr				GetRelativePath( CVenomPakEntry *file );	// 0x827C0A18: path under Base\; textures lose dds\ and become .tga
	idStr				GetFullPath( const char *file );	// 0x827C0C80
	bool				LoadPak0( const char *path, bool unused );	// 0x827C61E8: reads a .BPak0 file. UNVERIFIED names
	bool				LoadPak1( const char *path, bool unused );	// 0x827C5DD8
	bool				LoadPak2( const char *path, bool unused );	// 0x827CA4D0
	bool				LoadPak3( const char *path, bool unused );	// 0x827C59C8
	findFile_t			FindFile( CVenomPakEntry **out, const char *file, bool unused );	// 0x827C7020: an open pak entry, or a single read from a front end pak
	findFile_t			ReadSingleFile( CVenomPakEntry **out, const char *pakPath, const char *file, int category, bool unused );	// 0x827C6628
	int					ListFiles( const char *directory, const char *extension, idStrList &list );	// 0x827C7818
	bool				PrecacheImage( CVenomPakEntry *file );	// 0x827C8758: loads a texture entry through the image manager

	idList<CVenomPakEntry *>	files0;							// 0x00: open files of BPak0
	int					bytes0;							// 0x10: their total size
	idList<CVenomPakEntry *>	files1;							// 0x14: BPak1
	int					bytes1;							// 0x24
	idList<CVenomPakEntry *>	files2;							// 0x28: BPak2
	int					bytes2;							// 0x38
	idList<CVenomPakEntry *>	files3;							// 0x3C: BPak3
	int					bytes3;							// 0x4C
	idList<CVenomPakEntry *>	unknown50;						// 0x50: element type UNKNOWN
	int					unknown60;
	idList<vxContent *>	contentPacks;					// 0x64: read through the file system (slots 66, 67)
	int					unknown74;						// UNKNOWN
	ULONGLONG			lastContentMask;				// 0x78
	ULONGLONG			contentMask;					// 0x80: a bit for each mounted package
	int					openCount;						// 0x88
	int					totalBytes;						// 0x8C
	int					unknown90;
	idStr				missingFiles;					// 0x94: files AddFile could not open, one per line
	int					unknownB4;						// cleared by Open
	float				progress;						// 0xB8: set by Open; read and zeroed through the file system (slots 25, 26)
	idStr				basePath;						// 0xBC: set through the file system (slot 57)
	DWORD				fileAttributes;					// 0xDC: passed to CreateFile
	int					unknownE0;						// 0xE0: BuildMapList sets 100
	idList<vxPakMap *>	maps;							// 0xE4: filled by BuildMapList
	char				contentState;					// 0xF4: vxContentState_t
	byte				currentContent;					// 0xF5: index into contents. UNVERIFIED
	XCONTENT_DATA		contents[64];					// 0xF8: filled by XEnumerate
	HANDLE				enumerator;						// 0x4DF8
	HANDLE				contentFile;					// 0x4DFC: the package's content.txt
	XOVERLAPPED			enumOverlapped;					// 0x4E00
	OVERLAPPED			contentOverlapped;				// 0x4E1C
	DWORD				contentCount;					// 0x4E30
	char *				contentText;					// 0x4E34: content.txt
	char *				contentLine;					// 0x4E38: the current line
	char *				contentPos;						// 0x4E3C: the rest of the text
	DWORD				contentSize;					// 0x4E40
	ULONGLONG			packMask;						// 0x4E48: the package's bit, from content.txt
	idStr *				contentRoot;					// 0x4E50: the package's drive name
	int					unknown4E54;
};

#endif /* !__VXPAK_H__ */
