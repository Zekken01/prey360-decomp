/*
===============================================================================

	Venom's controller reader (see vxGamepad.h). Written from retail.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include <math.h>

#include "../sys/win32/win_local.h"
#include "vxGamepad.h"

const char	xenonPadButtonKeys[XENON_PAD_BUTTONS][16] = { "JOY7", "JOY6", "JOY8", "JOY5", "JOY1", "JOY2", "JOY3", "JOY4" };
const char	xenonPadStickKeys[XENON_PAD_STICKS][16] = { "JOY15", "JOY16" };
const char	xenonPadActions[][16] = {
	" ", "_moveup", "_movedown", "_impulse54", "_attack", "_attackalt", "_impulse15", "_impulse14", "_impulse16", "_zoom", "_impulse25"
};
const char	xenonPadActionNames[][16] = {
	" ", "#str_16283", "#str_16284", "#str_16285", "#str_16286", "#str_16287", "#str_16288", "#str_16289", "#str_16290", "#str_16291", "#str_16437"
};
int			xenonPadStickConfigs[XENON_PAD_STICK_CONFIGS][XENON_PAD_STICKS] = { { 2, 8 }, { 8, 2 }, { 8, 2 }, { 2, 8 } };
int			xenonPadSwapSticks[XENON_PAD_STICK_CONFIGS] = { 0, 1, 0, 1 };
int			xenonPadButtonConfigs[XENON_PAD_BUTTON_CONFIGS][XENON_PAD_BUTTONS] = {
	{ 5, 6, 4, 7, 1, 2, 10, 3 },
	{ 4, 6, 5, 7, 1, 2, 10, 3 },
	{ 5, 10, 4, 3, 1, 2, 6, 7 },
	{ 4, 10, 5, 3, 1, 2, 6, 7 },
	{ 2, 1, 4, 5, 7, 6, 10, 3 },
	{ 4, 5, 2, 1, 7, 6, 10, 3 },
};

extern idCVar		g_VenomInputLatched;
extern idCVar		g_VenomInputControllerID;

#define PAD_TRIGGER_THRESHOLD	64
#define PAD_DEADZONE			8600
#define PAD_MOUSE_THRESHOLD		10000			// the right stick also moves the mouse past this
#define PAD_RUMBLE_MSEC			67				// length of a rumble frame
#define PAD_RUMBLE_FRAMES		5

typedef struct {
	float				right;
	float				left;
	unsigned int		control;					// 0 ends the effect, 1 goes to the next frame, 2 to the first
} vxRumbleFrame_t;

static vxRumbleFrame_t rumbleEffects[][PAD_RUMBLE_FRAMES] = {		// 0x8298F198
	{ { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 } },
	{ { 1.0f, 0.0f, 1 }, { 1.0f, 0.0f, 1 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 } },
	{ { 0.0f, 0.1f, 1 }, { 0.0f, 0.5f, 1 }, { 0.0f, 1.0f, 1 }, { 0.0f, 0.1f, 1 }, { 0.3f, 0.2f, 2 } },
	{ { 0.5f, 0.5f, 1 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 } },
	{ { 1.0f, 0.8f, 1 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 } },
	{ { 0.2f, 0.0f, 1 }, { 0.5f, 0.0f, 1 }, { 0.2f, 0.0f, 1 }, { 0.3f, 0.0f, 1 }, { 0.5f, 0.0f, 2 } },
	{ { 1.0f, 0.8f, 1 }, { 1.0f, 0.4f, 1 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 }, { 0.0f, 0.0f, 0 } },
};

/*
===========
vxGamepad::vxGamepad
===========
*/
vxGamepad::vxGamepad( void ) {
	rumblePriority = -1;
	oldButtons = 0;
	unknown24 = 0;
	menuActive = 0;
	numKeystrokes = 0;
	rumbleFrame = 0;
	rumbleEffect = 0;
	rumbleTime = 0;
	g_VenomInputControllerID.SetInteger( -1 );
	g_VenomInputLatched.SetBool( false );
	memset( &state, 0, sizeof( state ) );
	memset( axes, 0, sizeof( axes ) );
	for ( int i = 0; i < NUM_PAD_AXES; i++ ) {
		axisTime[i] = 0;
		axisAccel[i] = 0.0f;
	}
}

/*
===========
vxGamepad::SetMenuActive
===========
*/
void vxGamepad::SetMenuActive( bool active ) {
	menuActive = active;
}

/*
===========
vxGamepad::GetAxisAccel
===========
*/
float vxGamepad::GetAxisAccel( int axis ) const {
	switch( axis ) {
		case 0:
			return axisAccel[PAD_AXIS_LEFT_X];
		case 1:
			return axisAccel[PAD_AXIS_LEFT_Y];
		case 2:
			return axisAccel[PAD_AXIS_RIGHT_X];
		case 3:
			return axisAccel[PAD_AXIS_RIGHT_Y];
	}
	return 0.0f;
}

/*
===========
vxGamepad::GetAxis
===========
*/
short vxGamepad::GetAxis( int axis ) const {
	switch( axis ) {
		case 0:
			return axes[PAD_AXIS_LEFT_X] / 256;
		case 1:
			return axes[PAD_AXIS_LEFT_Y] / 256;
		case 2:
			return axes[PAD_AXIS_RIGHT_X] / 256;
		case 3:
			return axes[PAD_AXIS_RIGHT_Y] / 256;
	}
	return 0;
}

/*
===========
vxGamepad::SetRumble
===========
*/
void vxGamepad::SetRumble( int effect, int priority ) {
	if ( priority < rumblePriority ) {
		return;
	}
	rumbleEffect = effect;
	rumblePriority = priority;
	if ( effect == 0 && g_VenomInputLatched.GetBool() ) {
		XINPUT_VIBRATION vibration;
		vibration.wLeftMotorSpeed = 0;
		vibration.wRightMotorSpeed = 0;
		XInputSetState( g_VenomInputControllerID.GetInteger(), &vibration );
	}
}

/*
===========
vxGamepad::UpdateRumble
===========
*/
void vxGamepad::UpdateRumble( void ) {
	XINPUT_VIBRATION	vibration;
	int					time;

	if ( !g_VenomInputLatched.GetBool() ) {
		rumbleEffect = 0;
		rumbleFrame = 0;
		return;
	}

	time = Sys_Milliseconds();
	if ( time - rumbleTime < PAD_RUMBLE_MSEC ) {
		return;
	}
	rumbleTime = time;

	vibration.wLeftMotorSpeed = rumbleEffects[rumbleEffect][rumbleFrame].left * 65535.0f;
	vibration.wRightMotorSpeed = rumbleEffects[rumbleEffect][rumbleFrame].right * 65535.0f;
	if ( !cvarSystem->GetCVarBool( "ui_padVibration" ) || menuActive ) {
		vibration.wLeftMotorSpeed = 0;
		vibration.wRightMotorSpeed = 0;
	}
	XInputSetState( g_VenomInputControllerID.GetInteger(), &vibration );

	switch( rumbleEffects[rumbleEffect][rumbleFrame].control ) {
		case 0:
			rumbleEffect = 0;
			rumbleFrame = 0;
			rumblePriority = -1;
			break;
		case 1:
			rumbleFrame = ( rumbleFrame + 1 ) % 4;
			break;
		case 2:
			rumbleFrame = 0;
			break;
	}
}

// Queues a key event and keeps it for the usercmd generator, which polls the pad itself.
#define PAD_KEY( keyNum, down )										\
	Sys_QueEvent( 0, SE_KEY, keyNum, down, 0, NULL );				\
	Sys_QueEvent( 0, SE_CHAR, 0, 0, 0, NULL );						\
	events[numKeystrokes].key = keyNum;								\
	events[numKeystrokes].value = down;								\
	numKeystrokes++

#define PAD_BUTTON( mask, keyNum )									\
	if ( ( buttons & mask ) != ( oldButtons & mask ) ) {			\
		PAD_KEY( keyNum, (bool)( ( buttons & mask ) != 0 ) );			\
	}

// Like PAD_BUTTON, but the first pad to press this button becomes the player's pad.
#define PAD_LATCH_BUTTON( mask, keyNum )							\
	if ( ( buttons & mask ) != ( oldButtons & mask ) ) {			\
		if ( !g_VenomInputLatched.GetBool() ) {						\
			for ( i = 0; i < VX_MAX_PADS; i++ ) {					\
				if ( padConnected[i] && ( padButtons[i] & mask ) != ( oldButtons & mask ) ) {	\
					g_VenomInputControllerID.SetInteger( i );		\
					g_VenomInputLatched.SetBool( true );			\
					break;											\
				}													\
			}														\
			state.Gamepad.wButtons = buttons;						\
		}															\
		PAD_KEY( keyNum, (bool)( ( buttons & mask ) != 0 ) );			\
	}

#define PAD_TRIGGER( trigger, axis, keyNum )						\
	if ( ( abs( trigger ) > PAD_TRIGGER_THRESHOLD ) != ( abs( axes[axis] ) > PAD_TRIGGER_THRESHOLD ) ) {	\
		PAD_KEY( keyNum, (bool)( abs( trigger ) > PAD_TRIGGER_THRESHOLD ) );	\
	}

#define PAD_STICK( thumb, axis )									\
	if ( abs( thumb ) > PAD_DEADZONE ) {							\
		axes[axis] = thumb - _copysign( PAD_DEADZONE, thumb );		\
	} else {														\
		axes[axis] = 0;												\
	}

// Rescales a stick so that it starts from 0 at the edge of the dead zone and its length never passes 1.
#define PAD_STICK_CIRCLE( thumbX, thumbY, axisX, axisY )			\
	x = 0.0f;														\
	y = 0.0f;														\
	if ( (float)abs( thumbX ) > (float)PAD_DEADZONE ) {				\
		x = ( thumbX - _copysign( PAD_DEADZONE, thumbX ) ) * ( 1.0 / ( 32768 - PAD_DEADZONE ) );	\
	}																\
	if ( (float)abs( thumbY ) > (float)PAD_DEADZONE ) {				\
		y = ( thumbY - _copysign( PAD_DEADZONE, thumbY ) ) * ( 1.0 / ( 32768 - PAD_DEADZONE ) );	\
	}																\
	length = sqrtf( x * x + y * y );								\
	if ( length > 1.0f ) {											\
		length = 1.0f;												\
	}																\
	length *= 32767.0f;												\
	if ( fabs( x ) > fabs( y ) ) {									\
		axes[axisX] = length;										\
		axes[axisY] = fabs( y / x ) * length;						\
	} else {														\
		axes[axisY] = length;										\
		axes[axisX] = fabs( x / y ) * length;						\
	}																\
	if ( x < 0.0f ) {												\
		axes[axisX] = -axes[axisX];									\
	}																\
	if ( y < 0.0f ) {												\
		axes[axisY] = -axes[axisY];									\
	}

#define PAD_ACCEL( axis )											\
	if ( fabs( axes[axis] / 32767.0f ) > threshold ) {				\
		if ( Sys_Milliseconds() - axisTime[axis] > minTime ) {		\
			axisAccel[axis] = idMath::ClampFloat( 0.0f, maxAccel, axisAccel[axis] + increment );	\
		}															\
	} else {														\
		axisTime[axis] = Sys_Milliseconds();						\
		axisAccel[axis] = 0.0f;										\
	}

/*
===========
vxGamepad::Update

Reads the pad, queues its events and keeps the button changes in events.
===========
*/
void vxGamepad::Update( void ) {
	WORD	buttons;
	int		i;
	float	x, y, length;

	if ( !g_VenomInputLatched.GetBool() ) {
		memset( &buttons, 0, sizeof( buttons ) );
		for ( i = 0; i < VX_MAX_PADS; i++ ) {
			if ( XInputGetState( i, &state ) == ERROR_DEVICE_NOT_CONNECTED ) {
				padButtons[i] = 0;
				memset( &state, 0, sizeof( state ) );
				padConnected[i] = false;
			} else {
				padButtons[i] = state.Gamepad.wButtons;
				padConnected[i] = true;
			}
			buttons |= state.Gamepad.wButtons;
		}
	} else {
		if ( g_VenomInputControllerID.GetInteger() < 0 ) {
			return;
		}
		XInputGetState( g_VenomInputControllerID.GetInteger(), &state );
		buttons = state.Gamepad.wButtons;
	}

	numKeystrokes = 0;

	PAD_LATCH_BUTTON( XINPUT_GAMEPAD_A, K_JOY1 );
	PAD_BUTTON( XINPUT_GAMEPAD_B, K_JOY2 );
	PAD_BUTTON( XINPUT_GAMEPAD_X, K_JOY3 );
	PAD_BUTTON( XINPUT_GAMEPAD_Y, K_JOY4 );
	PAD_BUTTON( XINPUT_GAMEPAD_LEFT_SHOULDER, K_JOY6 );
	PAD_BUTTON( XINPUT_GAMEPAD_RIGHT_SHOULDER, K_JOY5 );
	PAD_BUTTON( XINPUT_GAMEPAD_DPAD_UP, K_JOY9 );
	PAD_BUTTON( XINPUT_GAMEPAD_DPAD_DOWN, K_JOY10 );
	PAD_BUTTON( XINPUT_GAMEPAD_DPAD_LEFT, K_JOY11 );
	PAD_BUTTON( XINPUT_GAMEPAD_DPAD_RIGHT, K_JOY12 );
	PAD_LATCH_BUTTON( XINPUT_GAMEPAD_START, K_JOY13 );
	PAD_BUTTON( XINPUT_GAMEPAD_BACK, K_JOY14 );
	PAD_BUTTON( XINPUT_GAMEPAD_LEFT_THUMB, K_JOY15 );
	PAD_BUTTON( XINPUT_GAMEPAD_RIGHT_THUMB, K_JOY16 );

	PAD_TRIGGER( state.Gamepad.bLeftTrigger, PAD_AXIS_LEFT_TRIGGER, K_JOY7 );
	PAD_TRIGGER( state.Gamepad.bRightTrigger, PAD_AXIS_RIGHT_TRIGGER, K_JOY8 );
	axes[PAD_AXIS_LEFT_TRIGGER] = state.Gamepad.bLeftTrigger;
	axes[PAD_AXIS_RIGHT_TRIGGER] = state.Gamepad.bRightTrigger;

	PAD_STICK( state.Gamepad.sThumbLX, PAD_AXIS_LEFT_X );
	PAD_STICK( state.Gamepad.sThumbLY, PAD_AXIS_LEFT_Y );
	PAD_STICK( state.Gamepad.sThumbRX, PAD_AXIS_RIGHT_X );
	PAD_STICK( state.Gamepad.sThumbRY, PAD_AXIS_RIGHT_Y );

	int		minTime = cvarSystem->GetCVarInteger( "ven_MoveAccelMinTime" );
	float	increment = cvarSystem->GetCVarFloat( "ven_MoveAccelIncrement" );
	float	maxAccel = cvarSystem->GetCVarFloat( "ven_MoveAccelMax" );
	float	threshold = cvarSystem->GetCVarFloat( "ven_MoveAccelThreshold" );

	PAD_STICK_CIRCLE( state.Gamepad.sThumbLX, state.Gamepad.sThumbLY, PAD_AXIS_LEFT_X, PAD_AXIS_LEFT_Y );
	PAD_ACCEL( PAD_AXIS_LEFT_X );
	PAD_ACCEL( PAD_AXIS_LEFT_Y );

	PAD_STICK_CIRCLE( state.Gamepad.sThumbRX, state.Gamepad.sThumbRY, PAD_AXIS_RIGHT_X, PAD_AXIS_RIGHT_Y );
	PAD_ACCEL( PAD_AXIS_RIGHT_X );
	PAD_ACCEL( PAD_AXIS_RIGHT_Y );

	Sys_QueEvent( 0, SE_JOYSTICK_AXIS, 0, state.Gamepad.sThumbLX / 256, 0, NULL );
	Sys_QueEvent( 0, SE_JOYSTICK_AXIS, 1, state.Gamepad.sThumbLY / 256, 0, NULL );
	Sys_QueEvent( 0, SE_JOYSTICK_AXIS, 2, state.Gamepad.sThumbRX / 256, 0, NULL );
	Sys_QueEvent( 0, SE_JOYSTICK_AXIS, 3, state.Gamepad.sThumbRY / 256, 0, NULL );

	UpdateRumble();

	// the right stick and A work as a mouse in the GUIs
	if ( abs( state.Gamepad.sThumbRX ) > PAD_MOUSE_THRESHOLD ) {
		Sys_QueEvent( 0, SE_MOUSE, state.Gamepad.sThumbRX / 8192, 0, 0, NULL );
	}
	if ( abs( state.Gamepad.sThumbRY ) > PAD_MOUSE_THRESHOLD ) {
		Sys_QueEvent( 0, SE_MOUSE, 0, -( state.Gamepad.sThumbRY / 8192 ), 0, NULL );
	}
	if ( ( buttons & XINPUT_GAMEPAD_A ) != ( oldButtons & XINPUT_GAMEPAD_A ) ) {
		Sys_QueEvent( 0, SE_KEY, K_MOUSE1, (bool)( ( buttons & XINPUT_GAMEPAD_A ) != 0 ), 0, NULL );
	}

	oldButtons = state.Gamepad.wButtons;
}
