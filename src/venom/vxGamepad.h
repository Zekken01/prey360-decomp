#ifndef __VXGAMEPAD_H__
#define __VXGAMEPAD_H__

/*
===============================================================================

	Venom's controller reader. Retail has no class name for it (no virtuals, no RTTI);
	vxGamepad follows Venom's vx sound classes. Class, method and field names are UNVERIFIED.

	Sys_InitInput makes one (0x17C bytes) and keeps it in win32.gamepad. Until a player presses
	A or START on some pad, Update reads all four; that press sets g_VenomInputControllerID and
	g_VenomInputLatched, and from then on only the chosen pad is read.

===============================================================================
*/

#define VX_MAX_PADS			4
#define VX_MAX_PAD_EVENTS	32

typedef enum {
	PAD_AXIS_LEFT_TRIGGER,
	PAD_AXIS_RIGHT_TRIGGER,
	PAD_AXIS_LEFT_X,
	PAD_AXIS_LEFT_Y,
	PAD_AXIS_RIGHT_X,
	PAD_AXIS_RIGHT_Y,
	NUM_PAD_AXES
} vxPadAxis_t;

typedef struct {
	int					key;							// keyNum_t
	int					value;							// 1 down, 0 up
} vxPadEvent_t;

#define XENON_PAD_BUTTONS			8
#define XENON_PAD_STICKS			2
#define XENON_PAD_BUTTON_CONFIGS	6
#define XENON_PAD_STICK_CONFIGS		4

// the controller layouts of the menus; ven_padButtons and ven_padSticks pick the row. Names UNVERIFIED
extern idCVar	g_VenomInputControllerID;	// Common.cpp

extern const char	xenonPadButtonKeys[XENON_PAD_BUTTONS][16];		// 0x82068898
extern const char	xenonPadStickKeys[XENON_PAD_STICKS][16];		// 0x82068918
extern const char	xenonPadActions[][16];							// 0x82068938: what each action is bound to
extern const char	xenonPadActionNames[][16];						// 0x820689E8
extern int			xenonPadStickConfigs[XENON_PAD_STICK_CONFIGS][XENON_PAD_STICKS];		// 0x829949D0
extern int			xenonPadSwapSticks[XENON_PAD_STICK_CONFIGS];	// 0x829949F0
extern int			xenonPadButtonConfigs[XENON_PAD_BUTTON_CONFIGS][XENON_PAD_BUTTONS];	// 0x82994A00

class vxGamepad {
public:
						vxGamepad( void );				// 0x82744F98
						~vxGamepad( void );				// empty; only the depth of Sys_ShutdownInput shows it. UNVERIFIED
	void				Update( void );					// 0x82745078
	void				UpdateRumble( void );			// 0x82744DF0
	void				SetRumble( int effect, int priority );	// 0x82744D70
	short				GetAxis( int axis ) const;		// 0x82744CD0: the sticks, axis 0-3, -127 to 127
	float				GetAxisAccel( int axis ) const;	// 0x82744C70
	void				SetMenuActive( bool active );	// 0x82744C60: no rumble while a menu is up
	int					ReturnEvent( int n, int &key, int &value ) const;	// inlined into Sys_ReturnGamepadEvent. Name UNVERIFIED

	WORD				padButtons[VX_MAX_PADS];		// 0x00
	bool				padConnected[VX_MAX_PADS];		// 0x08
	XINPUT_STATE		state;							// 0x0C
	WORD				oldButtons;						// 0x1C
	int					unknown20;						// 0x20: UNKNOWN, never set
	int					unknown24;						// 0x24: UNKNOWN, cleared by the constructor
	int					menuActive;						// 0x28
	short				axes[NUM_PAD_AXES];				// 0x2C: the sticks have the dead zone taken out
	int					numKeystrokes;					// 0x38: entries in events
	int					rumbleFrame;					// 0x3C
	int					rumbleEffect;					// 0x40
	int					rumblePriority;					// 0x44
	int					rumbleTime;						// 0x48: when the last frame started
	int					axisTime[NUM_PAD_AXES];			// 0x4C: when a stick axis last was below ven_MoveAccelThreshold
	float				axisAccel[NUM_PAD_AXES];		// 0x64: extra turn speed for an axis held at its end
	vxPadEvent_t		events[VX_MAX_PAD_EVENTS];		// 0x7C
};

ID_INLINE int vxGamepad::ReturnEvent( int n, int &key, int &value ) const {
	int eventKey = events[n].key;
	int eventValue = events[n].value;

	value = eventValue;
	key = eventKey;
	return eventValue;
}

#endif /* !__VXGAMEPAD_H__ */
