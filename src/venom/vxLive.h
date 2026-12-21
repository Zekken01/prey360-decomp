#ifndef __VXLIVE_H__
#define __VXLIVE_H__

/*
===============================================================================

	Venom's Xbox Live code. Retail has no class name for it; vxLive follows Venom's vx sound
	classes and is UNVERIFIED.

	One static instance (retail 0x840E4248, about 0x2040 bytes) behind a function-local static
	(GetInstance, retail 0x827D4490; constructor 0x827D40F8).

	Init (retail 0x827D4688) starts XNet and Winsock 2.2, starts XOnline (DebugBreak on each
	failure), clears the session state and adds the "listLiveServers" command.

===============================================================================
*/

class vxLive {
public:
	static vxLive *		GetInstance( void );
	bool				Init( void );
};

#endif /* !__VXLIVE_H__ */
