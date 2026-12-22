#ifndef __VXCONTENT_H__
#define __VXCONTENT_H__

/*
===============================================================================

	One downloaded content package (map pack, skins) and its mounted drive. vxPak keeps a
	list of them. Class, method and field names are UNVERIFIED.

===============================================================================
*/

class vxContent {
public:
						vxContent( void );					// 0x828DB0E0
						~vxContent( void );					// 0x828DB070

	bool				Close( void );						// 0x828DAF60
	bool				Open( XOVERLAPPED *overlapped );	// 0x828DAFE8: true if it is already open

	idStr				name;								// 0x00: the display name
	idStr				root;								// 0x20: drive name, content00 and up
	bool				isOpen;								// 0x40
	DWORD				userIndex;							// 0x44
	XCONTENT_DATA		data;								// 0x48
	DWORD				licenseMask;						// 0x17C: set by XContentCreate
};

#endif /* !__VXCONTENT_H__ */
