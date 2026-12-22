#ifndef __VXVOICE_H__
#define __VXVOICE_H__

#include <xaudio.h>
#include <xonline.h>
#include <xhv.h>

/*
===============================================================================

	Venom's voice chat for Live and system link matches, on the XDK's XHV library. Voice data
	goes to the other consoles over its own VDP port. One global (xenonVoice, 0x829B9BF8), used
	by vxLive. Class, method and field names are UNVERIFIED.

===============================================================================
*/

static const int VX_PORT_VOICE			= 19997;
static const int VX_MAX_TALKERS			= 8;
static const int VX_VOICE_BUFFER		= 100;		// bytes of voice data kept for each controller
static const int VX_VOICE_SEND_SIZE		= 70;		// send when a controller has more than this,
static const int VX_VOICE_SEND_TIME		= 200;		// or this many milliseconds after the last send

#pragma pack( push, 1 )
// XENON: one controller's voice data in a voice message
struct vxVoiceChunk_t {
	byte				controller;
	WORD				size;
	byte				data[16000 - 3];
};
#pragma pack( pop )

class vxVoice {
public:
						vxVoice( void );								// 0x828DBB18
						~vxVoice( void );								// 0x828DBAD0

	int					IsAllowed( XUID xuid );							// 0x828DB188: not muted and allowed to talk to us
	void				UpdateMutes( void );							// 0x828DB248
	void				SubmitVoice( const byte *data, WORD size, XUID xuid );	// 0x828DB320
	void				RemovePlayer( XUID xuid );						// 0x828DB3D0
	void				AddPlayer( XUID xuid );							// 0x828DB498
	void				UpdateLocalTalker( void );						// 0x828DB5F8
	BOOL				IsTalking( XUID xuid );							// 0x828DB738
	int					Update( void );									// 0x828DB7D8: 1 when there is voice data to send
	void				RemoveAll( void );								// 0x828DB968
	void				Shutdown( void );								// 0x828DBA28
	static void			SendTo( const IN_ADDR &addr );					// 0x828DBB78: the message built by BuildMessage
	int					ReadMessages( void );							// 0x828DBBE8
	int					Init( void );									// 0x828DBF20
	int					BuildMessage( XUID xuid );						// 0x828DC178: returns the size of the voice data

	int					initialized;									// 0x000
	PIXHVENGINE			engine;											// 0x004
	DWORD				sendTime;										// 0x008
	int					registered[XUSER_MAX_COUNT];					// 0x00C: local talkers known to the engine
	byte				localData[XUSER_MAX_COUNT][VX_VOICE_BUFFER];	// 0x01C
	WORD				localSize[XUSER_MAX_COUNT];						// 0x1AC
	HANDLE				notifyListener;									// 0x1B4: XNotifyCreateListener( XNOTIFY_SYSTEM )
	idPort				port;											// 0x1B8
	idBitMsg			msg;											// 0x1E0
	byte				msgBuf[0x4000];									// 0x204
	WORD				sendSize;										// 0x4204
	DWORD				numTalkers;										// 0x4208
	XUID				talkers[VX_MAX_TALKERS];						// 0x4210
	int					allowed[VX_MAX_TALKERS];						// 0x4250: from the Live privileges and the friends list
	int					talkingMask;									// 0x4270: talkers heard in the last ReadMessages
};

extern vxVoice			xenonVoice;

#endif /* !__VXVOICE_H__ */
