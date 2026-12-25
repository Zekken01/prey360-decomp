#ifndef __VXUSERSTATE_H__
#define __VXUSERSTATE_H__

/*
===============================================================================

	Venom's signed-in user state. Retail has no names for the class, the global
	(0x836D7F18, 0x90 bytes, defined with idSessionLocal) or the fields; all are UNVERIFIED.

	The session code owns it (constructor 0x82809778, SigninChanged 0x8280C3C0); vxLive's
	notification handlers set its flags, which the menus pick up.

===============================================================================
*/

class vxUserState {
public:
						vxUserState( void );								// 0x82809778

	void				SigninChanged( BOOL notify );						// 0x8280C3C0
	void				CodeButton( int button, class idSessionLocal *session = NULL );	// 0x828069F8
	void				SetLiveConnected( int connected );					// 0x828069D0
	void				SetAsyncState( int state, int code );				// 0x82806BD8

	void				SetGamertag( const char *name );					// 0x82125390

	void				SetLanguage( int value ) { language = value; }		// Name UNVERIFIED
	void				SetStorageChanged( int value ) { storageChanged = value; }	// these three: callers' place in retail needs a
	void				SetUnknown74( int value ) { unknown74 = value; }	// function that Session.cpp uses too. Names UNVERIFIED
	void				SetUnknown24( int value ) { unknown24 = value; }

	void				SetInvite( int accepted, DWORD controller = 99 ) {	// 99 keeps the controller. Name UNVERIFIED
							inviteAccepted = accepted;
							if ( controller != 99 ) {
								inviteController = controller;
							}
						}

	idStr				gamertag;				// 0x00
	int					language;				// 0x20: XGetLanguage at start
	int					unknown24;				// 0x24: -1 at start; 1 once the system UI first closes
	int					signinState;			// 0x28: XUSER_SIGNIN_STATE of the active controller
	int					codeButtons[6];			// 0x2C: last menu buttons, 0 up, 1 down, 2 left, 3 right, -1 right shoulder; -2 empty
	int					inviteController;		// 0x44: from an accepted invite. UNVERIFIED
	int					liveConnected;			// 0x48
	int					signinChanged;			// 0x4C
	int					liveConnectionChanged;	// 0x50
	int					inviteAccepted;			// 0x54
	int					systemUIOpen;			// 0x58
	int					unknown5C;				// 0x5C: UNKNOWN, 1 at start
	int					signinToggled;			// 0x60: signed in from nothing or out to nothing
	int					storageChanged;			// 0x64
	int					gamertagChanged;		// 0x68
	int					unknown6C;				// 0x6C: UNKNOWN
	int					unknown70;				// 0x70: UNKNOWN, 1 at start
	int					unknown74;				// 0x74: UNKNOWN, cleared when the storage devices change
	bool				unknown78;				// 0x78: UNKNOWN
	int					asyncState;				// 0x7C: 3 at start, 2 when an async task stopped
	int					asyncCode;				// 0x80
	int					codeDifficulty;			// 0x84: 2 when a button code unlocked the concept art of every difficulty
	int					codeChapters;			// 0x88: chapters a button code unlocked, one bit each
	bool				unknown8C;				// 0x8C: UNKNOWN
	bool				unknown8D;				// 0x8D: UNKNOWN
	bool				controllerRemoved;		// 0x8E: UNVERIFIED
};

extern vxUserState		xenonUserState;

inline void vxUserState::SetGamertag( const char *name ) {
	xenonUserState.gamertagChanged |= ( xenonUserState.gamertag.Cmp( name ) != 0 );
	xenonUserState.gamertag = name;
}

#endif /* !__VXUSERSTATE_H__ */
