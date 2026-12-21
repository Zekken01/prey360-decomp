#ifndef __VXGAMEPAD_H__
#define __VXGAMEPAD_H__

/*
===============================================================================

	Venom's controller reader. Retail has no class name for it (no virtuals, no RTTI);
	vxGamepad follows Venom's vx sound classes and is UNVERIFIED.

	Sys_InitInput makes one (0x17C bytes, constructor 0x82744F98) and keeps it in
	win32.gamepad. Update (0x82745078) reads the pads and fills polled_keystrokes;
	numKeystrokes says how many it wrote. The XINPUT_STATE of the active pad sits at 0x28.

===============================================================================
*/

class vxGamepad {
public:
						vxGamepad( void );					// 0x82744F98
	void				Update( void );						// 0x82745078
	void				SetRumble( int effect, int priority );	// 0x82744D70

	byte				unknown00[0x38];					// UNKNOWN (XINPUT_STATE at 0x28)
	int					numKeystrokes;						// 0x38: entries Update wrote to polled_keystrokes
	int					unknown3C;							// UNKNOWN
	int					rumbleEffect;						// 0x40
	int					rumblePriority;						// 0x44
	byte				unknown48[0x17C - 0x48];			// UNKNOWN
};

#endif /* !__VXGAMEPAD_H__ */
