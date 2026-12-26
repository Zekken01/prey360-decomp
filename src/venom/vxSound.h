#ifndef __VXSOUND_H__
#define __VXSOUND_H__

#include <xaudio.h>
#include <xaudfx.h>
#include <PeakMeterEffect.h>		// XDK sample code, see tools/xdksamples.py

class CWavebankStream;				// XDK sample code; its header needs <vector> before idlib's
class CStreamVoice;

/*
===============================================================================

	Venom's sound system: id's snd_local.h with the software mixer and OpenAL taken out and an
	XAudio source voice for each playing channel. Samples are XMA files, or streaming wave banks.
	The class names vxSoundWorld, vxSoundEmitter, vxSoundSystem and vxSoundCache come from
	retail's strings; the names of new methods and fields are UNVERIFIED.

===============================================================================
*/

const int SOUND_MAX_CHANNELS		= 8;
const int PRIMARYFREQ				= 44100;			// samples per second
const int ROOM_SLICES_IN_BUFFER		= 2;
const float SND_EPSILON				= 1.0f / 32768.0f;	// if volume is below this, it will always multiply to zero

class idSoundSample;
class vxSoundWorld;
class vxSoundChannel;

#pragma pack( push, 1 )
struct waveformatex_s {
	word				wFormatTag;
	word				nChannels;
	dword				nSamplesPerSec;
	dword				nAvgBytesPerSec;
	word				nBlockAlign;
	word				wBitsPerSample;
	word				cbSize;
	int *				seekTable;				// XENON: an XMA file's "seek" chunk
};
typedef waveformatex_s waveformatex_t;

struct waveformat_s {
	word				wFormatTag;
	word				nChannels;
	dword				nSamplesPerSec;
	dword				nAvgBytesPerSec;
	word				nBlockAlign;
};
typedef waveformat_s waveformat_t;

struct pcmwaveformat_s {
	waveformat_t		wf;
	word				wBitsPerSample;
};
typedef pcmwaveformat_s pcmwaveformat_t;

struct waveformatextensible_s {
	waveformatex_t		Format;
	union {
		word			wValidBitsPerSample;
		word			wSamplesPerBlock;
		word			wReserved;
	} Samples;
	dword				dwChannelMask;
	int					SubFormat;
};
typedef waveformatextensible_s waveformatextensible_t;

typedef dword fourcc;

struct mminfo_s {
	fourcc				ckid;
	dword				cksize;
	fourcc				fccType;
	dword				dwDataOffset;
};
typedef mminfo_s mminfo_t;
#pragma pack( pop )

enum {
	WAVE_FORMAT_TAG_PCM		= 1,
	WAVE_FORMAT_TAG_OGG		= 2,
	WAVE_FORMAT_TAG_XMA		= 0x165
};

#ifdef mmioFOURCC
#undef mmioFOURCC
#endif
#define mmioFOURCC( ch0, ch1, ch2, ch3 )				\
		( (dword)(byte)(ch0) | ( (dword)(byte)(ch1) << 8 ) |	\
		( (dword)(byte)(ch2) << 16 ) | ( (dword)(byte)(ch3) << 24 ) )

#define fourcc_riff     mmioFOURCC('R', 'I', 'F', 'F')

class idWaveFile {
public:
							idWaveFile( void );									// 0x824148C8
							~idWaveFile( void );								// 0x82415150

	int						Open( const char *strFileName, waveformatex_t *pwfx = NULL );		// 0x82415498
	int						Read( byte *pBuffer, int dwSizeToRead, int *pdwSizeRead );			// 0x82414908
	int						Close( void );										// 0x82414870
	int						ResetFile( void );									// 0x82414A18

	int						GetOutputSize( void ) { return mdwSize; }
	int						GetMemorySize( void ) { return mMemSize; }

	waveformatextensible_t	mpwfx;

private:
	idFile *				mhmmio;
	mminfo_t				mck;
	mminfo_t				mckRiff;
	dword					mdwSize;		// size in samples
	dword					mMemSize;		// size of the wave data in memory
	dword					mseekBase;
	ID_TIME_T				mfileTime;

	bool					mbIsReadingFromMemory;
	short *					mpbData;
	short *					mpbDataCur;
	dword					mulDataSize;

	void *					ogg;
	bool					isOgg;

public:
	XMAWAVEFORMAT			xmaFormat;		// 108
private:
	bool					isXma;			// 140

	int						ReadMMIO( void );									// 0x82414B48
	int						ReadMMIOXMA( void );								// 0x82414D78
	int						OpenXMA( const char *strFileName, waveformatex_t *pwfx = NULL );	// 0x824151C8
};

class idAudioHardware {
public:
	static idAudioHardware *Alloc();

						idAudioHardware( void ) {}		// a guess: the derived constructor stands a round of the linker later than without it
	virtual				~idAudioHardware();
	virtual bool		Initialize( void ) = 0;
	virtual bool		Lock( void **pDSLockedBuffer, ulong *dwDSLockedBufferSize ) = 0;
	virtual bool		Unlock( void *pDSLockedBuffer, dword dwDSLockedBufferSize ) = 0;
	virtual bool		GetCurrentPosition( ulong *pdwCurrentWriteCursor ) = 0;
	virtual bool		Flush( void ) = 0;
	virtual void		Write( bool flushing ) = 0;
	virtual int			GetNumberOfSpeakers( void ) = 0;
	virtual int			GetMixBufferSize( void ) = 0;
	virtual short *		GetMixBuffer( void ) = 0;
};

/*
===============================================================================

	vxSoundEmitter

===============================================================================
*/

typedef enum {
	REMOVE_STATUS_INVALID				= -1,
	REMOVE_STATUS_ALIVE					=  0,
	REMOVE_STATUS_WAITSAMPLEFINISHED	=  1,
	REMOVE_STATUS_SAMPLEFINISHED		=  2
} removeStatus_t;

class idSoundFade {
public:
	int					fadeStart44kHz;
	int					fadeEnd44kHz;
	float				fadeStartVolume;		// in dB
	float				fadeEndVolume;			// in dB
	bool				fadeFrom;

	void				Clear();
	float				FadeDbAt44kHz( int current44kHz );
};

class SoundFX {
protected:
	bool				initialized;

	int					channel;
	int					maxlen;

	float *				buffer;
	float				continuitySamples[4];

	float				param;

public:
						SoundFX()										{ param = 0.0f; channel = 0; buffer = NULL; initialized = false; maxlen = 0; memset( continuitySamples, 0, sizeof( float ) * 4 ); };
	virtual				~SoundFX()										{ if ( buffer ) Mem_Free( buffer ); };

	virtual void		Initialize()									{ };
	virtual void		ProcessSample( float *in, float *out ) = 0;

	void				SetChannel( int chan )							{ channel = chan; };
	int					GetChannel()									{ return channel; };

	void				SetContinuitySamples( float in1, float in2, float out1, float out2 )		{ continuitySamples[0] = in1; continuitySamples[1] = in2; continuitySamples[2] = out1; continuitySamples[3] = out2; };
	void				GetContinuitySamples( float &in1, float &in2, float &out1, float &out2 )	{ in1 = continuitySamples[0]; in2 = continuitySamples[1]; out1 = continuitySamples[2]; out2 = continuitySamples[3]; };

	void				SetParameter( float val )						{ param = val; };
};

class SoundFX_Lowpass : public SoundFX {
public:
	virtual void		ProcessSample( float *in, float *out );
};

class SoundFX_LowpassFast : public SoundFX {
	float				freq;
	float				res;
	float				a1, a2, a3;
	float				b1, b2;

public:
	virtual void		ProcessSample( float *in, float *out );
	void				SetParms( float p1 = 0, float p2 = 0, float p3 = 0 );
};

class SoundFX_Comb : public SoundFX {
	int					currentTime;

public:
	virtual void		Initialize();
	virtual void		ProcessSample( float *in, float *out );
};

class FracTime {
public:
	int					time;
	float				frac;

	void				Set( int val )					{ time = val; frac = 0; };
	void				Increment( float val )			{ frac += val; while ( frac >= 1.f ) { time++; frac--; } };
};

enum {
	PLAYBACK_RESET,
	PLAYBACK_ADVANCING
};

class idSlowChannel {
	bool					active;
	const vxSoundChannel *	chan;

	int						playbackState;
	int						triggerOffset;

	FracTime				newPosition;
	int						newSampleOffset;

	FracTime				curPosition;
	int						curSampleOffset;

	SoundFX_LowpassFast		lowpass;

	void					GenerateSlowChannel( FracTime &playPos, int sampleCount44k, float *finalBuffer );	// 0x8241A1C8

	float					GetSlowmoSpeed();

public:

	void					AttachSoundChannel( const vxSoundChannel *chan );
	void					Reset();												// 0x8241A400

	void					GatherChannelSamples( int sampleOffset44k, int sampleCount44k, float *dest );		// 0x8241ADF0

	bool					IsActive()				{ return active; };
	FracTime				GetCurrentPosition()	{ return curPosition; };
};

class vxSoundChannel {
public:
						vxSoundChannel( void );									// 0x8241BCF8
						~vxSoundChannel( void );								// 0x8241BCF0

	void				Clear( void );											// 0x8241BC40
	void				Start( void );											// 0x8241A0F8
	void				StartVoice( void );										// 0x8241C438
	void				Stop( void );											// 0x8241BBA0
	void				CreateVoice( void );									// 0x8241AA48
	void				Update( void );											// 0x8241AC68: notices when the voice has finished and reads its peak meter
	void				ReleaseVoice( void );
	int					GatherChannelSamples( int sampleOffset44k, int sampleCount44k, float *dest ) const;	// 0x8241A0F0

	bool				triggerState;
	int					trigger44kHzTime;		// hardware time sample the channel started
	int					triggerGame44kHzTime;	// game time sample time the channel started
	soundShaderParms_t	parms;					// combines the shader parms and the per-channel overrides
	idSoundSample *		leadinSample;			// if not looped, this is the only sample
	s_channelType		triggerChannel;
	const idSoundShader *soundShader;
	float				diversity;
	float				lastVolume;				// last calculated volume based on distance
	float				lastV[6];				// last calculated volume for each speaker, so we can smoothly fade
	idSoundFade			channelFade;
	bool				triggered;
	bool				disallowSlow;

	XAUDIOSOURCEVOICEINIT	voiceInit;			// 128
	void *				unknown220;				// 220, cleared with the voice and never set
	IXAudioSourceVoice *sourceVoice;			// 224
	XAUDIOPACKET		packet;					// 228
	float				lengthScale;			// 316, how much longer the sample plays because of its pitch
	XAUDIOVOICEFXCHAIN	effectChain;			// 320
	PEAKMETEREFFECT_INIT meterInit;				// 328
	DWORD				unknown344;				// 344
	PEAKMETEREFFECTDATA	meterData;				// 348
	CStreamVoice *		stream;					// 452
};

class vxSoundEmitter : public idSoundEmitter {
public:

						vxSoundEmitter( void );									// 0x8241C2E0
	virtual				~vxSoundEmitter( void );								// 0x8241C1D8

	virtual void		Free( bool immediate );									// 0x8241C398

	virtual void		UpdateEmitter( const idVec3 &origin, int listenerId, const soundShaderParms_t *parms );		// 0x8241AE88

	virtual int			StartSound( const idSoundShader *shader, const s_channelType channel, float diversity = 0, int shaderFlags = 0, bool allowSlow = true );	// 0x8241C700

	virtual void		ModifySound( const s_channelType channel, const soundShaderParms_t *parms );				// 0x8241A940
	virtual void		StopSound( const s_channelType channel );													// 0x8241BD38
	virtual void		FadeSound( const s_channelType channel, float to, float over );								// 0x8241A7E0
	void				FadeSoundFrom( const s_channelType channel, float startDelay, float to, float over );		// 0x8241A4F0
	void				UpdateSubtitle( int ch );																	// 0x8241AF20

	virtual bool		CurrentlyPlaying( void ) const;																// 0x82419F08

	virtual	float		CurrentAmplitude( void );
	virtual float		CurrentAmplitude( const s_channelType channel );
	virtual float		CurrentVoiceAmplitude( const s_channelType channel );
	virtual soundShaderParms_t *GetSoundParms( idSoundShader *shader, const s_channelType channel );				// 0x82419F10
	virtual void		ModifySound( idSoundShader *shader, const s_channelType channel, const hhSoundShaderParmsModifier &parmModifier );	// 0x82419F78

	virtual	int			Index( void ) const;
	virtual bool		ShouldFlowThroughGamePortals();																// 0x82419E50

	void				Clear( void );																				// 0x8241C130

	static void			OverrideParms( const soundShaderParms_t *base, const soundShaderParms_t *over, soundShaderParms_t *out );	// 0x8241A030
	void				CheckForCompletion( int current44kHzTime );													// 0x8241BE38
	void				Spatialize( idVec3 listenerPos, int listenerArea, idRenderWorld *rw );						// 0x8241B4A0

	vxSoundWorld *		soundWorld;				// the world that holds this emitter

	int					index;						// in world emitter list
	removeStatus_t		removeStatus;

	idVec3				origin;
	int					listenerId;
	soundShaderParms_t	parms;						// default overrides for all channels
	int					subtitleLast[SOUND_MAX_CHANNELS];
	bool				subtitleActive[SOUND_MAX_CHANNELS];

	float				maxDistance;				// greatest of all playing channel distances
	int					lastValidPortalArea;		// so an emitter that slides out of the world continues playing
	bool				playing;					// if false, no channel is active
	bool				hasShakes;
	idVec3				spatializedOrigin;			// the virtual sound origin, either the real sound origin,
	float				realDistance;				// in meters
	float				distance;					// in meters, this may be the straight-line distance, or
	int					unknown90;

	vxSoundChannel		channels[SOUND_MAX_CHANNELS];

	idSlowChannel		slowChannels[SOUND_MAX_CHANNELS];

	idSlowChannel		GetSlowChannel( const vxSoundChannel *chan );												// 0x8241BB40
	void				SetSlowChannel( const vxSoundChannel *chan, idSlowChannel slow );							// 0x8241B9E0
	void				ResetSlowChannel( const vxSoundChannel *chan );												// 0x8241A460

	int					ampTime;
	float				amplitude;
};

/*
===============================================================================

	vxSoundWorld

===============================================================================
*/

class s_stats {
public:
	s_stats( void ) {
		rinuse = 0;
		runs = 1;
		timeinprocess = 0;
		missedWindow = 0;
		missedUpdateWindow = 0;
		activeSounds = 0;
	}
	int		rinuse;
	int		runs;
	int		timeinprocess;
	int		missedWindow;
	int		missedUpdateWindow;
	int		activeSounds;
};

class vxSoundWorld : public idSoundWorld {
public:
	virtual					~vxSoundWorld( void );								// 0x824102E8

	virtual void			ClearAllSoundEmitters( void );						// 0x824118D8
	virtual void			StopAllSounds( void );								// 0x8240F300

	virtual idSoundEmitter *AllocSoundEmitter( void );							// 0x82412728
	virtual idSoundEmitter *EmitterForIndex( int index );						// 0x8240F370

	virtual float			CurrentShakeAmplitudeForPosition( const int time, const idVec3 &listererPosition );		// 0x82410208

	virtual void			PlaceListener( const idVec3 &origin, const idMat3 &axis, const int listenerId, const int gameTime, const idStr &areaName );	// 0x82413A00

	virtual void			FadeSoundClasses( const int soundClass, const float to, const float over );				// 0x8240F620

	virtual void			PlayShaderDirectly( const char *name, int channel = -1 );								// 0x824146E8
	virtual void			StopShaderDirectly();								// 0x8240EB18
	virtual float			GetLocalRefSoundVolume();							// 0x8240EAB0
	virtual void			SetLocalRefSoundVolume( float volume );				// 0x8240F278
	virtual void			FadeLocalRefSound( float to, float over );			// 0x8240EA88
	virtual bool			LocalRefSoundIsPlaying();							// 0x8240EA60
	virtual void			RegisterLocation( int area, const char *locationName );		// 0x824112B0
	virtual void			ClearAreaLocations();								// 0x8240F5D0

	virtual void			Pause( void );										// 0x8240FC88
	virtual void			UnPause( void );									// 0x82412438
	virtual bool			IsPaused( void );									// 0x8240EB40

	virtual void			AVIOpen( const char *path, const char *name );		// 0x82410A10
	virtual void			AVIClose( void );									// 0x82413D20

	virtual void			WriteToSaveGame( idFile *savefile );				// 0x8240FD98
	virtual void			ReadFromSaveGame( idFile *savefile );				// 0x82412798

	virtual void			SetSlowmo( bool active );
	virtual void			SetSlowmoSpeed( float speed );
	virtual void			SetEnviroSuit( bool active );
	virtual void			SetSpiritWalkEffect( bool active );
	virtual void			SetVoiceDucker( bool active );						// 0x8240F190

	virtual void			ReadFromSaveGameSoundChannel( idFile *saveGame, vxSoundChannel *ch );					// 0x8240EB60
	virtual void			ReadFromSaveGameSoundShaderParams( idFile *saveGame, soundShaderParms_t *params );		// 0x8240ED50
	virtual void			WriteToSaveGameSoundChannel( idFile *saveGame, vxSoundChannel *ch );					// 0x8240EE78
	virtual void			WriteToSaveGameSoundShaderParams( idFile *saveGame, soundShaderParms_t *params );		// 0x8240F068

							vxSoundWorld( void );								// 0x824103F8

	void					Shutdown( void );									// 0x8240F520
	void					Init( idRenderWorld *rw );							// 0x82411950

	void					ForegroundUpdate( int currentTime );				// 0x824134D8
	void					OffsetSoundTime( int offset44kHz );					// 0x8240F3F0

	vxSoundEmitter *		AllocLocalSoundEmitter();							// 0x82411610
	void					CalcEars( int numSpeakers, idVec3 realOrigin, idVec3 listenerPos, idMat3 listenerAxis, float ears[6], float spatialize );	// 0x8240F8D0
	void					AddChannelContribution( vxSoundEmitter *sound, vxSoundChannel *chan,
									int current44kHz, int numSpeakers, float *finalMixBuffer );						// 0x82411CF0
	void					MixLoop( int current44kHz, int numSpeakers, float *finalMixBuffer );					// 0x82412570
	void					AVIUpdate( void );									// 0x82413360
	void					ResolveOrigin( const int stackDepth, const soundPortalTrace_t *prevStack, const int soundArea, const float dist, int occlusions, const idVec3 &soundOrigin, vxSoundEmitter *def );	// 0x824104A0
	float					FindAmplitude( vxSoundEmitter *sound, const int localTime, const idVec3 *listenerPosition, const s_channelType channel, bool shakesOnly, bool voiceOnly );	// 0x8240F738

	idRenderWorld *			rw;				// for portals and debug drawing

	idMat3					listenerAxis;
	idVec3					listenerPos;		// position in meters
	int						listenerPrivateId;
	idVec3					listenerQU;			// position in "quake units"
	int						listenerArea;
	idStr					listenerAreaName;
	int						listenerEnvironmentID;

	int						gameMsec;
	int						game44kHz;
	int						pause44kHz;
	int						lastAVI44kHz;		// determine when we need to mix and write another block

	idList<vxSoundEmitter *>emitters;

	idSoundFade				soundClassFade[SOUND_MAX_CLASSES];	// for global sound fading

	idFile *				fpa[6];
	idStr					aviDemoPath;
	idStr					aviDemoName;

	vxSoundEmitter *		localSound;		// just for playShaderDirectly()

	bool					slowmoActive;
	float					slowmoSpeed;
	bool					enviroSuitActive;
	bool					spiritWalkActive;
	idList<idStr>			areaLocations;
	idStr					unknown364;			// XENON: only ever emptied; looks like the text of a debug display
};

/*
===============================================================================

	vxSoundSystem

===============================================================================
*/

class vxSoundCache;

class vxSoundSystem : public idSoundSystem {
public:
	vxSoundSystem( void ) {
		isInitialized = false;
	}

	virtual void			Init( void );										// 0x824181F8
	virtual	void			Shutdown( void );									// 0x82417AF0
	virtual void			ClearBuffer( void );								// 0x82415930

	virtual bool			InitHW( void );										// 0x82416900
	virtual bool			ShutdownHW( void );									// 0x824167F8

	virtual int				AsyncUpdate( int time );							// 0x82417EA0
	virtual int				AsyncUpdateWrite( int time );						// 0x82417C48
	virtual int				AsyncMix( int soundTime, float *mixBuffer );		// 0x82417FE0

	virtual void			SetMute( bool mute );								// 0x82415890

	virtual cinData_t		ImageForTime( const int milliseconds, const bool waveform );		// 0x82416040

	virtual int				GetSoundDecoderInfo( int index, soundDecoderInfo_t &decoderInfo );	// 0x824158A0

	virtual idSoundWorld *	AllocSoundWorld( idRenderWorld *rw );				// 0x82417BE8

	virtual void			SetPlayingSoundWorld( idSoundWorld *soundWorld );	// 0x82415860
	virtual idSoundWorld *	GetPlayingSoundWorld( void );						// 0x82415858

	virtual	void			BeginLevelLoad( bool reloadingSameMap );			// 0x82417440
	virtual	void			EndLevelLoad( const char *mapString );				// 0x82417910

	virtual void			PrintMemInfo( MemInfo_t *mi );						// 0x82415AC0

	virtual int				IsEAXAvailable( void );								// 0x824157F8
	virtual const char *	GetDeviceName( int index );							// 0x824157E8
	virtual const char *	GetDefaultDeviceName( void );						// 0x824157D8
	virtual int				GetSubtitleIndex( const char *soundName );			// 0x82417470
	virtual void			SetSubtitleData( int subIndex, int subNum, const char *subText, float subTime, int subChannel );	// 0x82416FF8
	virtual soundSub_t *	GetSubtitle( int subIndex, int subNum );			// 0x824159E0
	virtual soundSubtitleList_t *GetSubtitleList( int subIndex );				// 0x824157B0
	virtual const char *	GetSubNameFromIndex( int subIndex );				// 0x824157A0

	int						GetCurrent44kHzTime( void ) const;				// 0x82415F10: only its second branch; the linker puts the first into the callers
	// the time the sound hardware is at (name UNVERIFIED)
	float					dB2Scale( const float val ) const;					// 0x82415E50
	void					DoEnviroSuit( float *samples, int numSamples, int numSpeakers );	// not in retail
	int						SamplesToMilliseconds( int samples ) const;			// 0x82415870
	int						MillisecondsToSamples( int ms ) const;				// 0x82415868

	idAudioHardware *		snd_audio_hw;
	vxSoundCache *			soundCache;

	vxSoundWorld *			currentSoundWorld;	// the one to mix each async tic

	int						olddwCurrentWritePos;	// statistics
	int						buffers;				// statistics
	int						CurrentSoundTime;		// set by the async thread and only used by the main thread

	unsigned int			nextWriteBlock;

	float 					realAccum[6*MIXBUFFER_SAMPLES+16];
	float *					finalMixBuffer;			// points inside realAccum at a 16 byte aligned boundary

	bool					isInitialized;
	bool					muted;
	bool					shutdown;

	s_stats					soundStats;				// NOTE: updated throughout the code, not displayed anywhere

	int						meterTops[256];
	int						meterTopsTime[256];

	dword *					graph;

	float					volumesDB[1200];		// dB to float volume conversion

	idList<SoundFX *>		fxList;
	idHashIndex				subtitleHash;			// 105300
	idList<soundSubtitleList_t>	subtitleList;		// 105328

	static bool				useOpenAL;				// 0x82E82129, always false
	static bool				useEAXReverb;			// 0x82E8212A, always false
	static bool				useEAXOcclusion;		// 0x82E8212B, always false
	static int				EAXAvailable;			// 0x8298A300

	static idCVar			s_noSound;
	static idCVar			s_quadraticFalloff;
	static idCVar			s_drawSounds;
	static idCVar			s_minVolume6;
	static idCVar			s_dotbias6;
	static idCVar			s_minVolume2;
	static idCVar			s_dotbias2;
	static idCVar			s_spatializationDecay;
	static idCVar			s_showStartSound;
	static idCVar			s_maxSoundsPerShader;
	static idCVar			s_reverse;
	static idCVar			s_showLevelMeter;
	static idCVar			s_meterTopTime;
	static idCVar			s_volume;
	static idCVar			s_musicvolume;
	static idCVar			s_xmpVolumeMod;
	static idCVar			s_speechvolume;
	static idCVar			s_disableSound;
	static idCVar			s_shaderOffset;
	static idCVar			s_constantAmplitude;
	static idCVar			s_playDefaultSound;
	static idCVar			s_useOcclusion;
	static idCVar			s_subFraction;
	static idCVar			s_globalFraction;
	static idCVar			s_doorDistanceAdd;
	static idCVar			s_singleEmitter;
	static idCVar			s_numberOfSpeakers;
	static idCVar			s_force22kHz;
	static idCVar			s_clipVolumes;
	static idCVar			s_realTimeDecoding;
	static idCVar			s_libOpenAL;
	static idCVar			s_useOpenAL;
	static idCVar			s_useEAXReverb;
	static idCVar			s_muteEAXReverb;
	static idCVar			s_decompressionLimit;
	static idCVar			s_showSoundsInWalls;
	static idCVar			s_debugshakes;
	static idCVar			s_lowPassPortals;
	static idCVar			s_eaxtools;
	static idCVar			s_voiceDucking;
	static idCVar			s_voiceDuckVolume;
	static idCVar			s_voiceDuckFadeTimeOut;
	static idCVar			s_voiceDuckFadeTimeIn;
	static idCVar			s_lowPassSpirit;
	static idCVar			s_useEAXOcclusion;
	static idCVar			s_loadOpenALFailed;
	static idCVar			s_deviceName;
	static idCVar			s_minStereo;
	static idCVar			s_useDeferredSettings;

	static idCVar			s_slowAttenuate;

	static idCVar			s_enviroSuitCutoffFreq;
	static idCVar			s_enviroSuitCutoffQ;
	static idCVar			s_reverbTime;
	static idCVar			s_reverbFeedback;
	static idCVar			s_enviroSuitVolumeScale;
	static idCVar			s_skipHelltimeFX;
};

extern	vxSoundSystem	soundSystemLocal;

/*
===============================================================================

	idSoundSample: one XMA file in memory, or one streaming wave bank.

===============================================================================
*/

class idSoundSample {
public:
							idSoundSample();									// 0x8241D120
							~idSoundSample();									// 0x8241D468

	idStr					name;						// name of the sample file
	ID_TIME_T		 		timestamp;					// the most recent of all images used in creation, for reloadImages command
	bool					permanent;					// "permanent" shaders: never purged
	XMAWAVEFORMAT			xmaFormat;					// 40
	bool					streaming;					// 72
	CWavebankStream *		stream;						// 76

	waveformatex_t			objectInfo;					// 80, what are we caching
	int						objectSize;					// 104, size of waveform in samples, excludes the header
	int						objectMemSize;				// object size in memory
	byte *					nonCacheData;				// physical memory, XAudio reads it
	byte *					amplitudeData;				// precomputed min,max amplitude pairs
	bool					defaultSound;				// 120
	bool					onDemand;
	bool					purged;
	bool					levelLoadReferenced;		// so we can tell which samples aren't needed any more

	int						LengthIn44kHzSamples() const;						// 0x8241D0B0
	ID_TIME_T		 		GetNewTimeStamp( void ) const;						// 0x8241D648
	void					MakeDefault();				// 0x8241D000: silence
	void					Load();						// 0x8241D7F8
	void					Reload( bool force );		// 0x8241E110
	void					PurgeSoundSample();			// 0x8241D3C0
};

class vxSoundCache {
public:
							vxSoundCache();										// 0x8241D180
							~vxSoundCache();									// 0x8241D730

	idSoundSample *			FindSound( const idStr &fname, bool loadOnDemandOnly, bool stream = false, bool unknown = false );	// 0x8241DC08

	const int				GetNumObjects( void ) { return listCache.Num(); }
	const idSoundSample *	GetObject( const int index ) const;					// 0x8241D0F0

	void					ReloadSounds( bool force );							// 0x8241E1E8

	void					BeginLevelLoad();									// 0x8241D5E0
	void					EndLevelLoad( const char *mapString );									// 0x8241D4C0

	void					PrintMemInfo( MemInfo_t *mi );

private:
	bool					insideLevelLoad;
	idList<idSoundSample *>	listCache;
};

#endif /* !__VXSOUND_H__ */
