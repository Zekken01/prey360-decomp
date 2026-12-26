/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company. 

This file is part of the Doom 3 GPL Source Code (?Doom 3 Source Code?).  

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

// XENON: Venom's version reads the controllers with XInput through its gamepad object
// (win32.gamepad). There is no DirectInput and no mouse. The scan code table is still there, unused.

#include "../../idlib/precompiled.h"
#pragma hdrstop

#include "win_local.h"
#include "../../venom/vxGamepad.h"

// XENON: at 0x8205D250. Nothing in the image reads it
static const unsigned char s_scantokey[256] = { 
//  0            1       2          3          4       5            6         7
//  8            9       A          B          C       D            E         F
	0,           27,    '1',       '2',        '3',    '4',         '5',      '6', 
	'7',        '8',    '9',       '0',        '-',    '=',          K_BACKSPACE, 9, // 0
	'q',        'w',    'e',       'r',        't',    'y',         'u',      'i', 
	'o',        'p',    '[',       ']',        K_ENTER,K_CTRL,      'a',      's',   // 1
	'd',        'f',    'g',       'h',        'j',    'k',         'l',      ';', 
	'\'',       '`',    K_SHIFT,   '\\',       'z',    'x',         'c',      'v',   // 2
	'b',        'n',    'm',       ',',        '.',    '/',         K_SHIFT,  K_KP_STAR, 
	K_ALT,      ' ',    K_CAPSLOCK,K_F1,       K_F2,   K_F3,        K_F4,     K_F5,  // 3
	K_F6,       K_F7,   K_F8,      K_F9,       K_F10,  K_PAUSE,     K_SCROLL, K_HOME, 
	K_UPARROW,  K_PGUP, K_KP_MINUS,K_LEFTARROW,K_KP_5, K_RIGHTARROW,K_KP_PLUS,K_END, // 4
	K_DOWNARROW,K_PGDN, K_INS,     K_DEL,      0,      0,           0,        K_F11, 
	K_F12,      0,      0,         K_LWIN,     K_RWIN, K_MENU,      0,        0,     // 5
	0,          0,      0,         0,          0,      0,           0,        0, 
	0,          0,      0,         0,          0,      0,           0,        0,     // 6
	0,          0,      0,         0,          0,      0,           0,        0, 
	0,          0,      0,         0,          0,      0,           0,        0,      // 7
// shifted
	0,           27,    '!',       '@',        '#',    '$',         '%',      '^', 
	'&',        '*',    '(',       ')',        '_',    '+',          K_BACKSPACE, 9, // 0
	'q',        'w',    'e',       'r',        't',    'y',         'u',      'i', 
	'o',        'p',    '[',       ']',        K_ENTER,K_CTRL,      'a',      's',   // 1
	'd',        'f',    'g',       'h',        'j',    'k',         'l',      ';', 
	'\'',       '~',    K_SHIFT,   '\\',       'z',    'x',         'c',      'v',   // 2
	'b',        'n',    'm',       ',',        '.',    '/',         K_SHIFT,  K_KP_STAR, 
	K_ALT,      ' ',    K_CAPSLOCK,K_F1,       K_F2,   K_F3,        K_F4,     K_F5,  // 3
	K_F6,       K_F7,   K_F8,      K_F9,       K_F10,  K_PAUSE,     K_SCROLL, K_HOME, 
	K_UPARROW,  K_PGUP, K_KP_MINUS,K_LEFTARROW,K_KP_5, K_RIGHTARROW,K_KP_PLUS,K_END, // 4
	K_DOWNARROW,K_PGDN, K_INS,     K_DEL,      0,      0,           0,        K_F11, 
	K_F12,      0,      0,         K_LWIN,     K_RWIN, K_MENU,      0,        0,     // 5
	0,          0,      0,         0,          0,      0,           0,        0, 
	0,          0,      0,         0,          0,      0,           0,        0,     // 6
	0,          0,      0,         0,          0,      0,           0,        0, 
	0,          0,      0,         0,          0,      0,           0,        0      // 7
};

int IN_XenonMapKey( int key );

// keystrokes the gamepad object read this frame
XINPUT_KEYSTROKE	polled_keystrokes[ 32 ];				// 0x82E3C980: UNKNOWN size


int		xenonMouseEvents = 0;	// 0x82E81E1C: only ever cleared. Name UNKNOWN
char	unusedText0[255] = "";	// 0x82E81E20 and 0x82E81F20: nothing refers to them. Names UNKNOWN, file UNVERIFIED
char	unusedText1[255] = "";

/*
==================
Sys_GetScanTable
==================
*/
const unsigned char *Sys_GetScanTable( void ) {
	return s_scantokey;
}

/*
===========
Sys_InitInput
===========
*/
void Sys_InitInput( void ) {
	win32.gamepad = new vxGamepad;
}

/*
===========
Sys_ShutdownInput
===========
*/
void Sys_ShutdownInput( void ) {
	if ( win32.gamepad ) {
		delete win32.gamepad;
	}
}

/*
===========
Sys_InitScanTable

XENON: only the language default is left
===========
*/
void Sys_InitScanTable( void ) {
	idStr lang = cvarSystem->GetCVarString( "sys_lang" );
	if ( lang.Length() == 0 ) {
		lang = "english";
	}
}

/*
===============
Sys_MapCharForKey
===============
*/
unsigned char Sys_MapCharForKey( int key ) {
	return (unsigned char)key;
}

/*
====================
Sys_PollMouseInputEvents
====================
*/
int Sys_PollMouseInputEvents( void ) {
	xenonMouseEvents = 0;
	return 0;
}

/*
====================
Sys_ReturnKeyboardInputEvent
====================
*/
int Sys_ReturnKeyboardInputEvent( const int n, int &ch, bool &state ) {
	int key = IN_XenonMapKey( polled_keystrokes[ n ].VirtualKey );
	ch = key;
	state = ( polled_keystrokes[ n ].Flags & XINPUT_KEYSTROKE_KEYDOWN ) != 0;
	return key;
}

/*
====================
Sys_EndKeyboardInputEvents
====================
*/
void Sys_EndKeyboardInputEvents( void ) {
}

/*
====================
Sys_PollKeyboardInputEvents

XENON: no keyboard. INFERRED: retail keeps Sys_ReturnKeyboardInputEvent and IN_XenonMapKey, which only idUsercmdGenLocal::Keyboard
calls, and has a second function here that only returns 0 (0x82742880 and 0x82742888; the other one is Sys_ReturnMouseInputEvent)
====================
*/
int Sys_PollKeyboardInputEvents( void ) {
	return 0;
}

/*
====================
Sys_ReturnMouseInputEvent
====================
*/
int Sys_ReturnMouseInputEvent( const int n, int &action, int &value ) {
	return 0;
}

/*
====================
Sys_EndMouseInputEvents
====================
*/
void Sys_EndMouseInputEvents( void ) {
}

/*
===============
Sys_GetConsoleKey
===============
*/
unsigned char Sys_GetConsoleKey( bool shifted ) {
	return 0xAF;	// XENON: one key for both; UNKNOWN which (K_KP_INS in id's keyNum_t)
}

/*
===========
IN_XenonMapKey

XENON: maps an XInput keyboard virtual key (chatpad or USB keyboard) to a keyNum_t.
Digits pass through, letters become lower case.
===========
*/
int IN_XenonMapKey( int key ) {
	switch ( key ) {
		case VK_CANCEL:
		case VK_BACK:
		case VK_CLEAR:
		case VK_KANA:
		case VK_JUNJA:
		case VK_FINAL:
		case VK_KANJI:
		case VK_CONVERT:
		case VK_NONCONVERT:
		case VK_ACCEPT:
		case VK_MODECHANGE:
		case VK_SELECT:
		case VK_PRINT:
		case VK_EXECUTE:
		case VK_SNAPSHOT:
		case VK_HELP:
		case VK_RWIN:
		case VK_APPS:
		case VK_SLEEP:
		case VK_SEPARATOR:
		case VK_F16:
		case VK_F17:
		case VK_F18:
		case VK_F19:
		case VK_F20:
		case VK_F21:
		case VK_F22:
		case VK_F23:
		case VK_F24:
		case VK_OEM_NEC_EQUAL:
		case 0x95:
		case 0x96:
		case VK_BROWSER_BACK:
		case VK_BROWSER_FORWARD:
		case VK_BROWSER_REFRESH:
		case VK_BROWSER_STOP:
		case VK_BROWSER_SEARCH:
		case VK_BROWSER_FAVORITES:
		case VK_BROWSER_HOME:
		case VK_VOLUME_MUTE:
		case VK_VOLUME_DOWN:
		case VK_VOLUME_UP:
		case VK_MEDIA_NEXT_TRACK:
		case VK_MEDIA_PREV_TRACK:
		case VK_MEDIA_STOP:
		case VK_MEDIA_PLAY_PAUSE:
		case VK_LAUNCH_MAIL:
		case VK_LAUNCH_MEDIA_SELECT:
		case VK_LAUNCH_APP1:
		case VK_LAUNCH_APP2:
		case VK_OEM_1:
		case VK_OEM_2:
		case VK_OEM_4:
		case VK_OEM_5:
		case VK_OEM_6:
		case VK_OEM_7:
		case VK_OEM_8:
		case VK_OEM_AX:
		case VK_OEM_102:
		case VK_ICO_HELP:
		case VK_ICO_00:
		case VK_PROCESSKEY:
		case VK_ICO_CLEAR:
		case VK_PACKET:
		case VK_PLAY:
			return 0;
		case VK_NUMPAD0:
		case VK_OEM_3:
			return K_KP_INS;
		case VK_ADD:
		case VK_OEM_PLUS:
			return K_KP_PLUS;
		case VK_OEM_COMMA:
			return ',';
		case VK_SUBTRACT:
		case VK_OEM_MINUS:
			return K_KP_MINUS;
		case VK_OEM_PERIOD:
			return '.';
		case VK_PRIOR:
			return K_PGDN;
		case VK_NEXT:
			return K_PGUP;
		case VK_TAB:
			return K_TAB;
		case VK_RETURN:
			return K_ENTER;
		case VK_SHIFT:
		case VK_LSHIFT:
		case VK_RSHIFT:
			return K_SHIFT;
		case VK_CONTROL:
		case VK_LCONTROL:
		case VK_RCONTROL:
			return K_CTRL;
		case VK_MENU:
			return K_MENU;
		case VK_CAPITAL:
			return K_CAPSLOCK;
		case VK_ESCAPE:
			return K_ESCAPE;
		case VK_SPACE:
			return K_SPACE;
		case VK_PAUSE:
			return K_PAUSE;
		case VK_END:
			return K_END;
		case VK_HOME:
			return K_HOME;
		case VK_LEFT:
			return K_LEFTARROW;
		case VK_UP:
			return K_UPARROW;
		case VK_RIGHT:
			return K_RIGHTARROW;
		case VK_DOWN:
			return K_DOWNARROW;
		case VK_INSERT:
			return K_INS;
		case VK_DELETE:
			return K_DEL;
		case VK_NUMPAD1:
			return K_KP_END;
		case VK_NUMPAD2:
			return K_KP_DOWNARROW;
		case VK_NUMPAD3:
			return K_KP_PGDN;
		case VK_NUMPAD4:
			return K_KP_LEFTARROW;
		case VK_NUMPAD5:
			return K_KP_5;
		case VK_NUMPAD6:
			return K_KP_RIGHTARROW;
		case VK_NUMPAD7:
			return K_KP_HOME;
		case VK_NUMPAD8:
			return K_KP_UPARROW;
		case VK_NUMPAD9:
			return K_KP_PGUP;
		case VK_MULTIPLY:
			return K_KP_STAR;
		case VK_DECIMAL:
			return K_KP_DEL;
		case VK_DIVIDE:
			return K_KP_SLASH;
		case VK_F1:
			return K_F1;
		case VK_F2:
			return K_F2;
		case VK_F3:
			return K_F3;
		case VK_F4:
			return K_F4;
		case VK_F5:
			return K_F5;
		case VK_F6:
			return K_F6;
		case VK_F7:
			return K_F7;
		case VK_F8:
			return K_F8;
		case VK_F9:
			return K_F9;
		case VK_F10:
			return K_F10;
		case VK_F11:
			return K_F11;
		case VK_F12:
			return K_F12;
		case VK_F13:
			return K_F13;
		case VK_F14:
			return K_F14;
		case VK_F15:
			return K_F15;
		case VK_NUMLOCK:
			return K_KP_NUMLOCK;
		case VK_SCROLL:
			return K_SCROLL;
		case VK_LMENU:
			return K_LWIN;
		case VK_RMENU:
			return K_RWIN;
		default:
			if ( key >= 128 ) {
				return 0;
			}
			return key + 32;
		case '0':
		case '1':
		case '2':
		case '3':
		case '4':
		case '5':
		case '6':
		case '7':
		case '8':
		case '9':
			return key;
	}
}

/*
==================
Sys_GrabMouseCursor
==================
*/
void Sys_GrabMouseCursor( bool grabIt ) {
}

/*
====================
Sys_UpdateJoystick

XENON: declared in the Prey SDK's sys_public.h. INFERRED: retail has one more empty function here than the others explain
====================
*/
void Sys_UpdateJoystick( void ) {
}

/*
====================
Sys_PollJockstickEvents

XENON: the name is spelled so in the Prey SDK
====================
*/
int Sys_PollJockstickEvents( void ) {
	int numEvents = 0;
	if ( win32.gamepad ) {
		win32.gamepad->Update();
		numEvents = win32.gamepad->numKeystrokes;
	}
	return numEvents;
}

/*
===========
Sys_ReturnJoyStickInputEvent

XENON: a button change from the last poll
===========
*/
void Sys_ReturnJoyStickInputEvent( int iEvent, int &iKey, int &iState ) {
	win32.gamepad->ReturnEvent( iEvent, iKey, iState );
}

/*
===========
Sys_GetJoyStickModifier

XENON: extra turn speed for a stick axis. This and the next two are named in the sys_public.h of the Prey SDK.
===========
*/
float Sys_GetJoyStickModifier( int axis ) {
	return win32.gamepad->GetAxisAccel( axis );
}

/*
===========
Sys_GetJoyStickAxis

XENON: position of a stick axis, -127 to 127
===========
*/
SHORT Sys_GetJoyStickAxis( int axis ) {
	return win32.gamepad->GetAxis( axis );
}
