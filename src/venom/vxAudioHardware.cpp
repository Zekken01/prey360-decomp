/*
===============================================================================

	Venom's idAudioHardwareXenon and idAudioBufferXenon: the mixer's output through one XAudio
	source voice that plays two buffers in turn. The class names come from the type information
	in the executable, member names are UNVERIFIED. The sound system still allocates the hardware,
	which starts XAudio, but the voices of the sound channels play without it.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include <new>			// retail calls the array forms of new and delete here. Which header declared them is a guess

#include "vxSound.h"

// the effects XAudio may create, 0x8205D21C
static const XAUDIOFXTABLEENTRY effectTableEntries[] = {
	{ XAUDIOFXID_SOURCE, XAudioQuerySourceEffectSize, XAudioCreateSourceEffect },
	{ XAUDIOFXID_ROUTER, XAudioQueryRouterEffectSize, XAudioCreateRouterEffect },
	{ XAUDIOFXID_RENDER, XAudioQueryRenderEffectSize, XAudioCreateRenderEffect },
	{ XAUDIOFXID_FIRSTCLIENT, QuerySizePeakMeterEffect, CreatePeakMeterEffect }
};

const int NUM_OUTPUT_BUFFERS = 2;

typedef struct {
	int					numChannels;
	int					bitsPerSample;
	int					bufferSize;				// in bytes
	int					blockAlign;
} audioFormat_t;

class idAudioBuffer {
public:
	virtual int			Play( dword dwPriority=0, dword dwFlags=0 ) = 0;
	virtual int			Stop( void ) = 0;
	virtual int			Reset( void ) = 0;
	virtual bool		IsSoundPlaying( void ) = 0;
	virtual void		SetVolume( float x ) = 0;
};

class idAudioBufferXenon : public idAudioBuffer {
	friend class idAudioHardwareXenon;
public:
						idAudioBufferXenon( audioFormat_t *format );
						~idAudioBufferXenon();

	virtual int			Play( dword dwPriority=0, dword dwFlags=0 );
	virtual int			Stop( void );
	virtual int			Reset( void );
	virtual bool		IsSoundPlaying( void );
	virtual void		SetVolume( float x );

	bool				Lock( void **buffer );
	bool				Unlock( void );
	bool				GetCurrentPosition( ulong *position );

private:
	typedef struct {
		XAUDIOPACKET	packet;
		int				unknown;				// only cleared
	} outputBuffer_t;

	IXAudioSourceVoice *	voice;
	XAUDIOSOURCEVOICEINIT	voiceInit;
	outputBuffer_t		buffers[NUM_OUTPUT_BUFFERS];
	int					currentBuffer;
	int					numPending;				// packets XAudio has not finished

	static void CALLBACK PacketCompletion( LPCXAUDIOVOICEPACKETCALLBACK data );
};

class idAudioHardwareXenon : public idAudioHardware {
public:
						idAudioHardwareXenon();
						~idAudioHardwareXenon();

	bool				Initialize( void );
	bool				Lock( void **pDSLockedBuffer, ulong *dwDSLockedBufferSize );
	bool				Unlock( void *pDSLockedBuffer, dword dwDSLockedBufferSize );
	bool				GetCurrentPosition( ulong *pdwCurrentWriteCursor );
	bool				Flush( void ) { return true; }
	void				Write( bool flushing ) { }
	int					GetNumberOfSpeakers( void ) { return format.numChannels; }
	int					GetMixBufferSize( void );
	short *				GetMixBuffer( void ) { return NULL; }

private:
	audioFormat_t		format;
	idAudioBufferXenon *	buffer;
};

/*
===============
idAudioHardware::Alloc
===============
*/
idAudioHardware *idAudioHardware::Alloc() {
	return new idAudioHardwareXenon;
}

/*
===============
idAudioHardwareXenon::idAudioHardwareXenon
===============
*/
idAudioHardwareXenon::idAudioHardwareXenon() {
	XAUDIOFXTABLE effectTable = { 0 };
	XAUDIOENGINEINIT engineInit;

	engineInit.pMasteringVoiceInit = NULL;
	engineInit.MaxVoiceChannelCount = 2;
	engineInit.pEffectTable = &effectTable;
	engineInit.SubmixStageCount = 0;
	engineInit.ThreadUsage = XAUDIOTHREADUSAGE_THREAD4 | XAUDIOTHREADUSAGE_THREAD5;

	effectTable.EffectCount = sizeof( effectTableEntries ) / sizeof( effectTableEntries[0] );
	effectTable.paEffects = effectTableEntries;
	XAudioInitialize( &engineInit );

	Initialize();
}

/*
===============
idAudioHardwareXenon::~idAudioHardwareXenon
===============
*/
idAudioHardwareXenon::~idAudioHardwareXenon() {
	delete buffer;
	XAudioShutDown();
}

/*
===============
idAudioHardwareXenon::Lock
===============
*/
bool idAudioHardwareXenon::Lock( void **pDSLockedBuffer, ulong *dwDSLockedBufferSize ) {
	bool locked = buffer->Lock( pDSLockedBuffer );
	if ( locked ) {
		*dwDSLockedBufferSize = format.bufferSize;
	} else {
		*pDSLockedBuffer = NULL;
	}
	return locked;
}

/*
===============
idAudioHardwareXenon::Unlock
===============
*/
bool idAudioHardwareXenon::Unlock( void *pDSLockedBuffer, dword dwDSLockedBufferSize ) {
	return buffer->Unlock();
}

/*
===============
idAudioBufferXenon::~idAudioBufferXenon
===============
*/
idAudioBufferXenon::~idAudioBufferXenon() {
	voice->FlushPackets();
	for ( int i = 0; i < NUM_OUTPUT_BUFFERS; i++ ) {
		delete[] (byte *)buffers[i].packet.pBuffer;
	}
	voice->Release();
}

/*
===============
idAudioBufferXenon::Reset
===============
*/
int idAudioBufferXenon::Reset( void ) {
	voice->FlushPackets();
	return 0;
}

/*
===============
idAudioBufferXenon::Lock

  Returns the next buffer to fill, or none while both are queued.
===============
*/
bool idAudioBufferXenon::Lock( void **buffer ) {
	if ( numPending > 1 ) {
		XAUDIOSOURCESTATE state;
		if ( FAILED( voice->GetVoiceState( &state ) ) ) {
			OutputDebugString( "Failed to get output string\n" );
		}
		if ( !( state & XAUDIOSOURCESTATE_STARTED ) ) {
			if ( FAILED( voice->Start( 0 ) ) ) {
				printf( "MAJOR ERROR" );
			}
		}
		XAUDIOPACKETPOSITION position;
		voice->GetPacketPosition( &position );
		return false;
	}

	bool available = false;
	*buffer = buffers[currentBuffer].packet.pBuffer;
	if ( *buffer != NULL ) {
		available = true;
	}
	return available;
}

/*
===============
idAudioBufferXenon::Unlock

  Queues the filled buffer.
===============
*/
bool idAudioBufferXenon::Unlock( void ) {
	XAUDIOSOURCESTATE state;
	if ( FAILED( voice->GetVoiceState( &state ) ) ) {
		OutputDebugString( "Failed to get output string\n" );
	}
	voice->SubmitPacket( &buffers[currentBuffer].packet, XAUDIOSUBMITPACKET_DISCONTINUITY );
	if ( !( state & XAUDIOSOURCESTATE_STARTED ) ) {
		voice->Start( 0 );
		XAudioSynchStart();
	}
	currentBuffer = ( currentBuffer + 1 ) % NUM_OUTPUT_BUFFERS;
	numPending++;
	return true;
}

/*
===============
idAudioHardwareXenon::GetCurrentPosition
===============
*/
bool idAudioHardwareXenon::GetCurrentPosition( ulong *pdwCurrentWriteCursor ) {
	if ( pdwCurrentWriteCursor == NULL ) {
		return false;
	}
	ulong position;
	buffer->GetCurrentPosition( &position );
	*pdwCurrentWriteCursor = position * format.bufferSize;
	return true;
}

/*
===============
idAudioHardware::~idAudioHardware
===============
*/
idAudioHardware::~idAudioHardware() {
}


/*
===============
idAudioHardwareXenon::Initialize
===============
*/
bool idAudioHardwareXenon::Initialize( void ) {
	format.bitsPerSample = 16;
	format.numChannels = 6;
	format.blockAlign = format.numChannels * format.bitsPerSample / 8;
	format.bufferSize = MIXBUFFER_SAMPLES * format.blockAlign;

	buffer = new idAudioBufferXenon( &format );

	XAudioSynchStart();
	return true;
}

/*
===============
idAudioHardwareXenon::GetMixBufferSize
===============
*/
int idAudioHardwareXenon::GetMixBufferSize( void ) {
	return format.bufferSize;
}

/*
===============
idAudioBufferXenon::idAudioBufferXenon
===============
*/
idAudioBufferXenon::idAudioBufferXenon( audioFormat_t *format ) {
	memset( &voiceInit, 0, sizeof( voiceInit ) );
	voiceInit.Format.ChannelCount = format->numChannels;
	voiceInit.Format.SampleType = XAUDIOSAMPLETYPE_16BITPCM;
	XAUDIOCHANNELMAPENTRY channelMapEntries[XAUDIOSPEAKER_COUNT] = {
		{ XAUDIOSPEAKER_FRONTLEFT, XAUDIOSPEAKER_FRONTLEFT, 1.0f },
		{ XAUDIOSPEAKER_FRONTRIGHT, XAUDIOSPEAKER_FRONTRIGHT, 1.0f },
		{ XAUDIOSPEAKER_FRONTCENTER, XAUDIOSPEAKER_FRONTCENTER, 1.0f },
		{ XAUDIOSPEAKER_LOWFREQUENCY, XAUDIOSPEAKER_LOWFREQUENCY, 1.0f },
		{ XAUDIOSPEAKER_BACKLEFT, XAUDIOSPEAKER_BACKLEFT, 1.0f },
		{ XAUDIOSPEAKER_BACKRIGHT, XAUDIOSPEAKER_BACKRIGHT, 1.0f },
	};
	XAUDIOCHANNELMAP channelMap = { XAUDIOSPEAKER_COUNT, channelMapEntries };
	XAUDIOVOICEOUTPUTENTRY outputEntry;
	outputEntry.pChannelMap = &channelMap;
	outputEntry.pDestVoice = NULL;
	XAUDIOVOICEOUTPUT output = { 1, &outputEntry };
	voiceInit.Format.SampleRate = 44100;
	voiceInit.Category = XAUDIOVOICECATEGORY_NONE;
	voiceInit.Flags = 0;
	voiceInit.MaxChannelMapEntryCount = 0;
	voiceInit.MaxPacketCount = NUM_OUTPUT_BUFFERS;
	voiceInit.pEffectChain = NULL;
	voiceInit.pVoiceOutput = &output;
	voiceInit.pfnPacketCompletionCallback = PacketCompletion;
	voiceInit.pfnProcessCallback = NULL;
	voiceInit.pfnPacketLoopCallback = NULL;
	voiceInit.pContext = this;
	XAudioCreateSourceVoice( &voiceInit, &voice );

	for ( int i = 0; i < NUM_OUTPUT_BUFFERS; i++ ) {
		buffers[i].unknown = 0;
		buffers[i].packet.BufferSize = format->bufferSize;
		buffers[i].packet.LoopCount = 0;
		buffers[i].packet.LoopLength = 0;
		buffers[i].packet.LoopStart = 0;
		buffers[i].packet.pBuffer = new byte[format->bufferSize];
		memset( buffers[i].packet.pBuffer, 0, format->bufferSize );
		buffers[i].packet.pContext = (void *)i;
	}

	currentBuffer = 0;
	numPending = 0;
}

/*
===============
idAudioBufferXenon::Play
===============
*/
int idAudioBufferXenon::Play( dword dwPriority, dword dwFlags ) {
	return 0;
}

/*
===============
idAudioBufferXenon::Stop
===============
*/
int idAudioBufferXenon::Stop( void ) {
	return 0;
}

/*
===============
idAudioBufferXenon::IsSoundPlaying
===============
*/
bool idAudioBufferXenon::IsSoundPlaying( void ) {
	return true;
}

/*
===============
idAudioBufferXenon::SetVolume
===============
*/
void idAudioBufferXenon::SetVolume( float x ) {
}

/*
===============
idAudioBufferXenon::PacketCompletion
===============
*/
void CALLBACK idAudioBufferXenon::PacketCompletion( LPCXAUDIOVOICEPACKETCALLBACK data ) {
	( (idAudioBufferXenon *)data->pVoiceContext )->numPending--;
}

/*
===============
idAudioBufferXenon::GetCurrentPosition
===============
*/
bool idAudioBufferXenon::GetCurrentPosition( ulong *position ) {
	if ( position != NULL ) {
		*position = currentBuffer;
	}
	return true;
}
