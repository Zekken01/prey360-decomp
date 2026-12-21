/*
===============================================================================

	Venom's controller reader (see vxGamepad.h). Written from retail; the rest of the
	class (constructor 0x82744F98, Update 0x82745078, the stick and trigger readers)
	is not written yet.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxGamepad.h"

extern idCVar		g_VenomInputLatched;
extern idCVar		g_VenomInputControllerID;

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

