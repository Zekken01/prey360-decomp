/*
===============================================================================

	Venom's vxSoundSystem: id's idSoundSystemLocal (snd_system.cpp) without OpenAL, EAX, sample
	decoders and demos. The async tics only call vxSoundWorld::MixLoop, which sets the voices'
	volumes.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include <new>			// retail calls the array forms of new and delete here. Which header declared them is a guess

#include "vxSound.h"

idCVar vxSoundSystem::s_noSound( "s_noSound", "0", CVAR_BOOL | CVAR_SOUND | CVAR_NOCHEAT, "" );
idCVar vxSoundSystem::s_quadraticFalloff( "s_quadraticFalloff", "1", CVAR_BOOL | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_drawSounds( "s_drawSounds", "0", CVAR_INTEGER | CVAR_SOUND, "", 0.0f, 2.0f, idCmdSystem::ArgCompletion_Integer<0,2> );
idCVar vxSoundSystem::s_showStartSound( "s_showStartSound", "0", CVAR_BOOL | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_useOcclusion( "s_useOcclusion", "1", CVAR_BOOL | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_maxSoundsPerShader( "s_maxSoundsPerShader", "0", CVAR_SOUND | CVAR_ARCHIVE, "", 0.0f, 10.0f, idCmdSystem::ArgCompletion_Integer<0,10> );
idCVar vxSoundSystem::s_showLevelMeter( "s_showLevelMeter", "0", CVAR_INTEGER | CVAR_SOUND, "", 0.0f, 2.0f, idCmdSystem::ArgCompletion_Integer<0,2> );
idCVar vxSoundSystem::s_constantAmplitude( "s_constantAmplitude", "-1", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_minVolume6( "s_minVolume6", "0", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_dotbias6( "s_dotbias6", "0.8", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_minVolume2( "s_minVolume2", "0.25", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_dotbias2( "s_dotbias2", "1.1", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_spatializationDecay( "s_spatializationDecay", "2", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "" );
idCVar vxSoundSystem::s_reverse( "s_reverse", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "" );
idCVar vxSoundSystem::s_meterTopTime( "s_meterTopTime", "2000", CVAR_INTEGER | CVAR_SOUND | CVAR_ARCHIVE, "" );
idCVar vxSoundSystem::s_libOpenAL( "s_libOpenAL", "openal32.dll", CVAR_SOUND | CVAR_ARCHIVE, "OpenAL is not supported in this build" );
idCVar vxSoundSystem::s_useOpenAL( "s_useOpenAL", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ROM, "OpenAL is not supported in this build" );
idCVar vxSoundSystem::s_useEAXOcclusion( "s_useEAXOcclusion", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "use EAX occlusion" );
idCVar vxSoundSystem::s_useEAXReverb( "s_useEAXReverb", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ROM, "EAX not available in this build" );
idCVar vxSoundSystem::s_muteEAXReverb( "s_muteEAXReverb", "1", CVAR_BOOL | CVAR_SOUND | CVAR_ROM, "mute eax reverb" );
idCVar vxSoundSystem::s_decompressionLimit( "s_decompressionLimit", "1", CVAR_INTEGER | CVAR_SOUND | CVAR_ROM, "specifies maximum uncompressed sample length in seconds" );
idCVar vxSoundSystem::s_loadOpenALFailed( "s_loadOpenALFailed", "0", CVAR_BOOL | CVAR_SOUND, "set to true if the OpenAL dll failed to load" );
idCVar vxSoundSystem::s_deviceName( "s_deviceName", "", CVAR_SOUND | CVAR_INIT | CVAR_ARCHIVE, "OpenAL device name" );
idCVar vxSoundSystem::s_minStereo( "s_minStereo", "8", CVAR_INTEGER | CVAR_SOUND | CVAR_ARCHIVE, "minimum number of stereo sounds" );
idCVar vxSoundSystem::s_useDeferredSettings( "s_useDeferredSettings", "1", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "use OpenAL deferred settings" );
idCVar vxSoundSystem::s_volume( "s_volume_dB", "-8", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "volume in dB" );
idCVar vxSoundSystem::s_musicvolume( "s_Musicvolume_dB", "-4", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "volume in dB for music" );
idCVar vxSoundSystem::s_xmpVolumeMod( "s_XMPVolumeMod", "1.0", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "XMP volume multiplyer" );
idCVar vxSoundSystem::s_speechvolume( "s_Speechvolume_dB", "-4", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "volume in dB for speech" );
idCVar vxSoundSystem::s_disableSound( "s_DisableSound", "0", CVAR_BOOL | CVAR_FLOAT | CVAR_ARCHIVE, "disable the sound (needs to be set before starting the game)" );
idCVar vxSoundSystem::s_shaderOffset( "s_shaderOffset", "-4", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "global volume offset applied at the shader level" );
idCVar vxSoundSystem::s_playDefaultSound( "s_playDefaultSound", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "play a beep for missing sounds" );
idCVar vxSoundSystem::s_subFraction( "s_subFraction", "0.5", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "volume to subwoofer in 5.1" );
idCVar vxSoundSystem::s_globalFraction( "s_globalFraction", "0.8", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "volume to all speakers when not spatialized" );
idCVar vxSoundSystem::s_doorDistanceAdd( "s_doorDistanceAdd", "150", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "reduce sound volume with this distance when going through a door" );
idCVar vxSoundSystem::s_singleEmitter( "s_singleEmitter", "0", CVAR_INTEGER | CVAR_SOUND, "mute all sounds but this emitter" );
idCVar vxSoundSystem::s_numberOfSpeakers( "s_numberOfSpeakers", "2", CVAR_SOUND | CVAR_ARCHIVE, "number of speakers" );
idCVar vxSoundSystem::s_force22kHz( "s_force22kHz", "0", CVAR_BOOL | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_clipVolumes( "s_clipVolumes", "1", CVAR_BOOL | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_realTimeDecoding( "s_realTimeDecoding", "1", CVAR_BOOL | CVAR_SOUND | CVAR_INIT, "" );
idCVar vxSoundSystem::s_slowAttenuate( "s_slowAttenuate", "1", CVAR_BOOL | CVAR_SOUND, "slowmo sounds attenuate over shorted distance" );
idCVar vxSoundSystem::s_enviroSuitCutoffFreq( "s_enviroSuitCutoffFreq", "2000", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_enviroSuitCutoffQ( "s_enviroSuitCutoffQ", "2", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_reverbTime( "s_reverbTime", "1000", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_reverbFeedback( "s_reverbFeedback", "0.333", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_enviroSuitVolumeScale( "s_enviroSuitVolumeScale", "0.9", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_skipHelltimeFX( "s_skipHelltimeFX", "0", CVAR_BOOL | CVAR_SOUND, "" );
idCVar vxSoundSystem::s_showSoundsInWalls( "s_showSoundsInWalls", "0", CVAR_BOOL | CVAR_SOUND, "Show sounds that are placed outside the world" );
idCVar vxSoundSystem::s_debugshakes( "s_debugshakes", "0", CVAR_BOOL | CVAR_SOUND, "Show sounds contributing to shakes" );
idCVar vxSoundSystem::s_lowPassPortals( "s_lowPassPortals", "-1500", CVAR_INTEGER | CVAR_SOUND, "Portal low-pass frequency" );
idCVar vxSoundSystem::s_eaxtools( "s_eaxtools", "0", CVAR_BOOL, "Allows use of eax zone placement tools" );
idCVar vxSoundSystem::s_voiceDucking( "s_voiceDucking", "1", CVAR_BOOL | CVAR_SOUND, "Whether voice ducking is enabled" );
idCVar vxSoundSystem::s_voiceDuckVolume( "s_voiceDuckVolume", "-4.5", CVAR_FLOAT | CVAR_SOUND, "Volume, in dB, to lower non-voice during voice playback" );
idCVar vxSoundSystem::s_voiceDuckFadeTimeOut( "s_voiceDuckFadeTimeOut", "0.2", CVAR_FLOAT | CVAR_SOUND, "Fade out transition time" );
idCVar vxSoundSystem::s_voiceDuckFadeTimeIn( "s_voiceDuckFadeTimeIn", "0.5", CVAR_FLOAT | CVAR_SOUND, "Fade in transition time" );
idCVar vxSoundSystem::s_lowPassSpirit( "s_lowPassSpirit", "-3000", CVAR_INTEGER | CVAR_SOUND, "Spiritwalk low-pass frequency" );

bool vxSoundSystem::useOpenAL = false;
bool vxSoundSystem::useEAXReverb = false;
bool vxSoundSystem::useEAXOcclusion = false;
int vxSoundSystem::EAXAvailable = -1;

vxSoundSystem	soundSystemLocal;
idSoundSystem	*soundSystem  = &soundSystemLocal;

/*
===============
SoundReloadSounds_f

  this is called from the main thread
===============
*/
void SoundReloadSounds_f( const idCmdArgs &args ) {
	if ( !soundSystemLocal.soundCache ) {
		return;
	}
	bool force = false;
	if ( args.Argc() == 2 ) {
		force = true;
	}
	soundSystem->SetMute( true );
	soundSystemLocal.soundCache->ReloadSounds( force );
	soundSystem->SetMute( false );
	common->Printf( "sound: changed sounds reloaded\n" );
}

/*
===============
ListSounds_f

Optional parameter to only list sounds containing that string
===============
*/
void ListSounds_f( const idCmdArgs &args ) {
	int i;
	const char	*snd = args.Argv( 1 );

	if ( !soundSystemLocal.soundCache ) {
		common->Printf( "No sound.\n" );
		return;
	}

	int	totalSounds = 0;
	int totalSamples = 0;
	int totalMemory = 0;
	int totalOpenALMemory = 0;	// HUMANHEAD
	int totalPCMMemory = 0;
	int totalOggMemory = 0;		// HUMANHEAD
	int totalXMAMemory = 0;		// XENON
	for( i = 0; i < soundSystemLocal.soundCache->GetNumObjects(); i++ ) {
		const idSoundSample *sample = soundSystemLocal.soundCache->GetObject(i);
		if ( !sample ) {
			continue;
		}
		if ( snd && sample->name.Find( snd, false ) < 0 ) {
			continue;
		}

		const waveformatex_t &info = sample->objectInfo;

		const char *stereo = ( info.nChannels == 2 ? "ST" : "  " );
		const char *format = ( info.wFormatTag == WAVE_FORMAT_TAG_XMA ) ? "XMA" : "WAV";
		const char *defaulted = ( sample->defaultSound ? "(DEFAULTED)" : sample->purged ? "(PURGED)" : "" );

		common->Printf( "%s %dkHz %6dms %5dkB %4s %s%s\n", stereo, sample->objectInfo.nSamplesPerSec / 1000,
					soundSystemLocal.SamplesToMilliseconds( sample->LengthIn44kHzSamples() ),
					sample->objectMemSize >> 10, format, sample->name.c_str(), defaulted );

		// HUMANHEAD: memory split by format and by where it lives
		if ( !sample->purged ) {
			totalSamples += sample->objectSize;
			if ( sample->nonCacheData ) {
				if ( info.wFormatTag == WAVE_FORMAT_TAG_OGG ) {
					totalOggMemory += sample->objectMemSize;
				}
				if ( info.wFormatTag == WAVE_FORMAT_TAG_PCM ) {
					totalPCMMemory += sample->objectMemSize;
				}
				if ( info.wFormatTag == WAVE_FORMAT_TAG_XMA ) {
					totalXMAMemory += sample->objectMemSize;
				}
			}
		}
		totalSounds++;
	}
	common->Printf( "%8d total sounds\n", totalSounds );
	common->Printf( "%8d total samples loaded\n", totalSamples );
	common->Printf( "%8d kb XMA samples loaded\n", totalXMAMemory >> 10 );
	common->Printf( "%8d kB OGG samples loaded\n", totalOggMemory >> 10 );
	common->Printf( "%8d kB PCM samples loaded\n", totalPCMMemory >> 10 );
	common->Printf( "%8d kB total system memory used\n", totalMemory >> 10 );
	common->Printf( "%8d kB total openal memory used\n", totalOpenALMemory >> 10 );
}

/*
===============
ListSoundDecoders_f

XENON: the hardware decodes
===============
*/
void ListSoundDecoders_f( const idCmdArgs &args ) {
}

/*
===============
TestSound_f

  this is called from the main thread
===============
*/
void TestSound_f( const idCmdArgs &args ) {
	if ( args.Argc() != 2 ) {
		common->Printf( "Usage: testSound <file>\n" );
		return;
	}
	if ( soundSystemLocal.currentSoundWorld ) {
		soundSystemLocal.currentSoundWorld->PlayShaderDirectly( args.Argv( 1 ) );
	}
}

/*
===============
SoundSystemRestart_f

restart the sound thread

  this is called from the main thread
===============
*/
void SoundSystemRestart_f( const idCmdArgs &args ) {
	soundSystem->SetMute( true );
	soundSystemLocal.ShutdownHW();
	soundSystemLocal.InitHW();
	soundSystemLocal.soundCache->ReloadSounds( true );	// HUMANHEAD
	soundSystem->SetMute( false );
}

/*
===============
vxSoundSystem::Init

initialize the sound system
===============
*/
void vxSoundSystem::Init() {

	isInitialized = false;
	if ( cvarSystem->GetCVarBool( "s_DisableSound" ) ) {
		return;
	}

	common->Printf( "----- Initializing Sound System ------\n" );

	isInitialized = false;
	muted = false;
	shutdown = false;

	currentSoundWorld = NULL;
	soundCache = NULL;

	olddwCurrentWritePos = 0;
	buffers = 0;
	CurrentSoundTime = 0;

	nextWriteBlock = 0xffffffff;

	memset( meterTops, 0, sizeof( meterTops ) );
	memset( meterTopsTime, 0, sizeof( meterTopsTime ) );

	for( int i = -600; i < 600; i++ ) {
		float pt = i * 0.1f;
		volumesDB[i+600] = pow( 2.0f,( pt * ( 1.0f / 6.0f ) ) );
	}

	// make a 16 byte aligned finalMixBuffer
	finalMixBuffer = (float *) ( ( ( (int)realAccum ) + 15 ) & ~15 );

	graph = NULL;

	if ( !s_noSound.GetBool() ) {
		soundCache = new vxSoundCache();
	}

	cmdSystem->AddCommand( "listSounds", ListSounds_f, CMD_FL_SOUND, "lists all sounds" );
	cmdSystem->AddCommand( "listSoundDecoders", ListSoundDecoders_f, CMD_FL_SOUND, "list active sound decoders" );
	cmdSystem->AddCommand( "reloadSounds", SoundReloadSounds_f, CMD_FL_SOUND|CMD_FL_CHEAT, "reloads all sounds" );
	cmdSystem->AddCommand( "testSound", TestSound_f, CMD_FL_SOUND | CMD_FL_CHEAT, "tests a sound", idCmdSystem::ArgCompletion_SoundName );
	cmdSystem->AddCommand( "s_restart", SoundSystemRestart_f, CMD_FL_SOUND, "restarts the sound system" );

	common->Printf( "sound system initialized.\n" );
	common->Printf( "--------------------------------------\n" );

	// set up openal device and context
}

/*
===============
vxSoundSystem::Shutdown
===============
*/
void vxSoundSystem::Shutdown() {
	ShutdownHW();

	// destroy all the sounds (hardware buffers as well)
	delete soundCache;
	soundCache = NULL;

	fxList.DeleteContents( true );
	subtitleList.Clear();
	subtitleHash.Free();
}

/*
===============
vxSoundSystem::InitHW
===============
*/
bool vxSoundSystem::InitHW() {
	if ( cvarSystem->GetCVarBool( "s_DisableSound" ) ) {
		isInitialized = false;
		s_loadOpenALFailed.SetBool( true );
		s_useOpenAL.SetBool( false );
		s_useEAXReverb.SetBool( false );
		s_useEAXOcclusion.SetBool( false );
		return false;
	}

	if ( s_noSound.GetBool() ) {
		return false;
	}

	delete snd_audio_hw;
	snd_audio_hw = idAudioHardware::Alloc();
	if ( snd_audio_hw == NULL ) {
		return false;
	}

	s_loadOpenALFailed.SetBool( true );
	s_deviceName.SetString( "" );
	s_useOpenAL.SetBool( false );
	s_useEAXReverb.SetBool( false );
	s_useEAXOcclusion.SetBool( false );
	isInitialized = true;
	shutdown = false;

	s_useOpenAL.SetBool( false );
	s_useEAXReverb.SetBool( false );
	s_useEAXOcclusion.SetBool( false );
	s_useOcclusion.SetBool( true );

	useOpenAL = s_useOpenAL.GetBool();
	useEAXReverb = s_useEAXReverb.GetBool();
	useEAXOcclusion = useEAXReverb && s_useEAXOcclusion.GetBool();

	if ( !useOpenAL ) {
		if ( !snd_audio_hw->Initialize() ) {
			delete snd_audio_hw;
			snd_audio_hw = NULL;
			return false;
		}
		if ( snd_audio_hw->GetNumberOfSpeakers() == 0 ) {
			return false;
		}
		// put the real number in there
		s_numberOfSpeakers.SetInteger( snd_audio_hw->GetNumberOfSpeakers() );
	}

	isInitialized = true;
	shutdown = false;

	return true;
}

/*
===============
vxSoundSystem::ShutdownHW
===============
*/
bool vxSoundSystem::ShutdownHW() {
	if ( !isInitialized ) {
		return false;
	}

	shutdown = true;		// don't do anything at AsyncUpdate() time
	Sys_Sleep( 0 );			// sleep long enough to make sure any async sound talking to hardware has returned

	common->Printf( "Shutting down sound hardware\n" );

	Sys_EnterCriticalSection();

	useOpenAL = false;
	useEAXReverb = false;
	useEAXOcclusion = false;
	EAXAvailable = -1;

	delete snd_audio_hw;
	snd_audio_hw = NULL;

	isInitialized = false;

	if ( graph ) {
		Mem_Free( graph );
		graph = NULL;
	}

	Sys_LeaveCriticalSection();

	return true;
}

/*
===============
vxSoundSystem::GetCurrent44kHzTime
===============
*/
int vxSoundSystem::GetCurrent44kHzTime( void ) const {
	if ( snd_audio_hw ) {
		return CurrentSoundTime;
	} else {
		return idMath::FtoiFast( (float)Sys_Milliseconds() * 176.4f );
	}
}

/*
===================
vxSoundSystem::ClearBuffer
===================
*/
void vxSoundSystem::ClearBuffer( void ) {

	// check to make sure hardware actually exists
	if ( !snd_audio_hw ) {
		return;
	}

	short *fBlock;
	ulong fBlockLen;

	if ( !snd_audio_hw->Lock( (void **)&fBlock, &fBlockLen ) ) {
		return;
	}

	if ( fBlock ) {
		SIMDProcessor->Memset( fBlock, 0, fBlockLen );
		snd_audio_hw->Unlock( fBlock, fBlockLen );
	}
}

/*
===================
vxSoundSystem::AsyncMix
Mac OSX version. The system uses it's own thread and an IOProc callback
===================
*/
int vxSoundSystem::AsyncMix( int soundTime, float *mixBuffer ) {
	int	inTime, numSpeakers;

	if ( !isInitialized || shutdown || !snd_audio_hw ) {
		return 0;
	}

	inTime = Sys_Milliseconds();
	numSpeakers = snd_audio_hw->GetNumberOfSpeakers();
	
	// let the active sound world mix all the channels in unless muted or avi demo recording
	if ( !muted && currentSoundWorld && !currentSoundWorld->fpa[0] && !currentSoundWorld->IsPaused() ) {	// HUMANHEAD: not when paused
		currentSoundWorld->MixLoop( soundTime, numSpeakers, mixBuffer );
	}

	CurrentSoundTime = soundTime;
	
	return Sys_Milliseconds() - inTime;
}

/*
===============
vxSoundSystem::AsyncUpdate

called from async sound thread when com_asyncSound == 1 ( Windows )
===============
*/
int vxSoundSystem::AsyncUpdate( int inTime ) {
	ulong dwCurrentWritePos = idMath::Ftol( (float)Sys_Milliseconds() * 44.1f ) % ( MIXBUFFER_SAMPLES * ROOM_SLICES_IN_BUFFER );
	dword dwCurrentBlock = dwCurrentWritePos / MIXBUFFER_SAMPLES;

	if ( nextWriteBlock == 0xffffffff ) {
		nextWriteBlock = dwCurrentBlock;
	}

	if ( dwCurrentBlock != nextWriteBlock ) {
		return 0;
	}

	nextWriteBlock++;
	nextWriteBlock %= ROOM_SLICES_IN_BUFFER;

	int newPosition = nextWriteBlock * MIXBUFFER_SAMPLES;

	if ( newPosition < olddwCurrentWritePos ) {
		buffers++;					// buffer wrapped
	}
	olddwCurrentWritePos = newPosition;

	int newSoundTime = ( buffers * ROOM_SLICES_IN_BUFFER + nextWriteBlock ) * MIXBUFFER_SAMPLES;

	// let the active sound world start its voices and set their volumes
	if ( !muted && currentSoundWorld && !currentSoundWorld->fpa[0] && !currentSoundWorld->IsPaused() ) {
		currentSoundWorld->MixLoop( CurrentSoundTime, 6, finalMixBuffer );
	}

	CurrentSoundTime = newSoundTime;

	return soundStats.timeinprocess;
}

/*
===================
vxSoundSystem::AsyncUpdateWrite
sound output using a write API. all the scheduling based on time
we mix MIXBUFFER_SAMPLES at a time, but we feed the audio device with smaller chunks (and more often)
called by the sound thread when com_asyncSound is 3 ( Linux )
===================
*/
int vxSoundSystem::AsyncUpdateWrite( int inTime ) {

	if ( !isInitialized || shutdown || !snd_audio_hw ) {
		return 0;
	}

	if ( !useOpenAL ) {
		snd_audio_hw->Flush();
	}

	unsigned int dwCurrentBlock = (unsigned int)( inTime * 44.1f / MIXBUFFER_SAMPLES );

	if ( nextWriteBlock == 0xffffffff ) {
		nextWriteBlock = dwCurrentBlock;
	}

	if ( dwCurrentBlock < nextWriteBlock ) {
		return 0;
	}

	if ( nextWriteBlock != dwCurrentBlock ) {
		Sys_Printf( "missed %d sound updates\n", dwCurrentBlock - nextWriteBlock );
	}

	int sampleTime = dwCurrentBlock * MIXBUFFER_SAMPLES;	
	int numSpeakers = snd_audio_hw->GetNumberOfSpeakers();

	if ( !useOpenAL ) {
		// clear the buffer for all the mixing output
		SIMDProcessor->Memset( finalMixBuffer, 0, MIXBUFFER_SAMPLES * sizeof(float) * numSpeakers );
	}

	// let the active sound world mix all the channels in unless muted or avi demo recording
	if ( !muted && currentSoundWorld && !currentSoundWorld->fpa[0] && !currentSoundWorld->IsPaused() ) {	// HUMANHEAD: not when paused
		currentSoundWorld->MixLoop( sampleTime, numSpeakers, finalMixBuffer );
	}

	if ( !useOpenAL ) {
		short *dest = snd_audio_hw->GetMixBuffer();

		SIMDProcessor->MixedSoundToSamples( dest, finalMixBuffer, MIXBUFFER_SAMPLES * numSpeakers );

		// allow swapping the left / right speaker channels for people with miswired systems
		if ( numSpeakers == 2 && s_reverse.GetBool() ) {
			int j;
			for( j = 0; j < MIXBUFFER_SAMPLES; j++ ) {
				short temp = dest[j*2];
				dest[j*2] = dest[j*2+1];
				dest[j*2+1] = temp;
			}
		}
		snd_audio_hw->Write( false );
	}

	// only move to the next block if the write was successful
	nextWriteBlock = dwCurrentBlock + 1;
	CurrentSoundTime = sampleTime;

	return Sys_Milliseconds() - inTime;
}

/*
===================
vxSoundSystem::dB2Scale
===================
*/
float vxSoundSystem::dB2Scale( const float val ) const {
	if ( val == 0.0f ) {
		return 1.0f;				// most common
	} else if ( val <= -60.0f ) {
		return 0.0f;
	} else if ( val >= 60.0f ) {
		return powf( 2.0f, val * ( 1.0f / 6.0f ) ); 
	}
	int ival = (int)( ( val + 60.0f ) * 10.0f );
	return volumesDB[ival];
}

/*
===================
vxSoundSystem::ImageForTime
===================
*/
cinData_t vxSoundSystem::ImageForTime( const int milliseconds, const bool waveform ) {
	cinData_t ret;
	int i, j;

	if ( !isInitialized || !snd_audio_hw ) {
		memset( &ret, 0, sizeof( ret ) );
		return ret;
	}

	Sys_EnterCriticalSection();

	if ( !graph ) {
		graph = (dword *)Mem_Alloc( 256*128 * 4);
	}
	memset( graph, 0, 256*128 * 4 );
	float *accum = finalMixBuffer;	// unfortunately, these are already clamped
	int time = Sys_Milliseconds();

	int numSpeakers = snd_audio_hw->GetNumberOfSpeakers();

	if ( !waveform ) {
		for( j = 0; j < numSpeakers; j++ ) {
			int meter = 0;
			for( i = 0; i < MIXBUFFER_SAMPLES; i++ ) {
				float result = idMath::Fabs(accum[i*numSpeakers+j]);
				if ( result > meter ) {
					meter = result;
				}
			}

			meter /= 256;		// 32768 becomes 128
			if ( meter > 128 ) {
				meter = 128;
			}
			int offset;
			int xsize;
			if ( numSpeakers == 6 ) {
				offset = j * 40;
				xsize = 20;
			} else {
				offset = j * 128;
				xsize = 63;
			}
			int x,y;
			dword color = 0xff00ff00;
			for ( y = 0; y < 128; y++ ) {
				for ( x = 0; x < xsize; x++ ) {
					graph[(127-y)*256 + offset + x ] = color;
				}
#if 0
				if ( y == 80 ) {
					color = 0xff00ffff;
				} else if ( y == 112 ) {
					color = 0xff0000ff;
				}
#endif
				if ( y > meter ) {
					break;
				}
			}

			if ( meter > meterTops[j] ) {
				meterTops[j] = meter;
				meterTopsTime[j] = time + s_meterTopTime.GetInteger();
			} else if ( time > meterTopsTime[j] && meterTops[j] > 0 ) {
				meterTops[j]--;
				if (meterTops[j]) {
					meterTops[j]--;
				}
			}
		}

		for( j = 0; j < numSpeakers; j++ ) {
			int meter = meterTops[j];

			int offset;
			int xsize;
			if ( numSpeakers == 6 ) {
				offset = j*40;
				xsize = 20;
			} else {
				offset = j*128;
				xsize = 63;
			}
			int x,y;
			dword color;
			if ( meter <= 80 ) {
				color = 0xff007f00;
			} else if ( meter <= 112 ) {
				color = 0xff007f7f;
			} else {
				color = 0xff00007f;
			}
			for ( y = meter; y < 128 && y < meter + 4; y++ ) {
				for ( x = 0; x < xsize; x++ ) {
					graph[(127-y)*256 + offset + x ] = color;
				}
			}
		}
	} else {
		dword colors[] = { 0xff007f00, 0xff007f7f, 0xff00007f, 0xff00ff00, 0xff00ffff, 0xff0000ff };

		for( j = 0; j < numSpeakers; j++ ) {
			int xx = 0;
			float fmeter;
			int step = MIXBUFFER_SAMPLES / 256;
			for( i = 0; i < MIXBUFFER_SAMPLES; i += step ) {
				fmeter = 0.0f;
				for( int x = 0; x < step; x++ ) {
					float result = accum[(i+x)*numSpeakers+j];
					result = result / 32768.0f;
					fmeter += result;
				}
				fmeter /= 4.0f;
				if ( fmeter < -1.0f ) {
					fmeter = -1.0f;
				} else if ( fmeter > 1.0f ) {
					fmeter = 1.0f;
				}
				int meter = (fmeter * 63.0f);
				graph[ (meter + 64) * 256 + xx ] = colors[j];

				if ( meter < 0 ) {
					meter = -meter;
				}
				if ( meter > meterTops[xx] ) {
					meterTops[xx] = meter;
					meterTopsTime[xx] = time + 100;
				} else if ( time>meterTopsTime[xx] && meterTops[xx] > 0 ) {
					meterTops[xx]--;
					if ( meterTops[xx] ) {
						meterTops[xx]--;
					}
				}
				xx++;
			}
		}
		for( i = 0; i < 256; i++ ) {
			int meter = meterTops[i];
			for ( int y = -meter; y < meter; y++ ) {
				graph[ (y+64)*256 + i ] = colors[j];
			}
		}
	}
	ret.imageHeight = 128;
	ret.imageWidth = 256;
	ret.image = (unsigned char *)graph;

	Sys_LeaveCriticalSection();

	return ret;
}

/*
===================
vxSoundSystem::GetSoundDecoderInfo
===================
*/
int vxSoundSystem::GetSoundDecoderInfo( int index, soundDecoderInfo_t &decoderInfo ) {
	int i, j, firstEmitter, firstChannel;
	vxSoundWorld *sw = soundSystemLocal.currentSoundWorld;

	if ( index < 0 ) {
		firstEmitter = 0;
		firstChannel = 0;
	} else {
		firstEmitter = index / SOUND_MAX_CHANNELS;
		firstChannel = index - firstEmitter * SOUND_MAX_CHANNELS + 1;
	}

	for ( i = firstEmitter; i < sw->emitters.Num(); i++ ) {
		vxSoundEmitter *sound = sw->emitters[i];

		if ( !sound ) {
			continue;
		}

		// run through all the channels
		for ( j = firstChannel; j < SOUND_MAX_CHANNELS; j++ ) {
			return ( i * SOUND_MAX_CHANNELS + j );
		}

		firstChannel = 0;
	}
	return -1;
}

/*
===================
vxSoundSystem::AllocSoundWorld
===================
*/
idSoundWorld *vxSoundSystem::AllocSoundWorld( idRenderWorld *rw ) {
	vxSoundWorld	*local = new vxSoundWorld;

	local->Init( rw );

	return local;
}

/*
===================
vxSoundSystem::SetMute
===================
*/
void vxSoundSystem::SetMute( bool muteOn ) {
	muted = muteOn;
}

/*
===================
vxSoundSystem::SamplesToMilliseconds
===================
*/
int vxSoundSystem::SamplesToMilliseconds( int samples ) const {
	return ( samples / (PRIMARYFREQ/1000) );
}

/*
===================
vxSoundSystem::SamplesToMilliseconds
===================
*/
int vxSoundSystem::MillisecondsToSamples( int ms ) const {
	return ( ms * (PRIMARYFREQ/1000) );
}

/*
===================
vxSoundSystem::SetPlayingSoundWorld

specifying NULL will cause silence to be played
===================
*/
void vxSoundSystem::SetPlayingSoundWorld( idSoundWorld *soundWorld ) {
	currentSoundWorld = static_cast<vxSoundWorld *>(soundWorld);
}

/*
===================
vxSoundSystem::GetPlayingSoundWorld
===================
*/
idSoundWorld *vxSoundSystem::GetPlayingSoundWorld( void ) {
	return currentSoundWorld;
}

/*
===================
vxSoundSystem::ProcessSample
===================
*/
void SoundFX_Lowpass::ProcessSample( float* in, float* out ) {
	float c, a1, a2, a3, b1, b2;
	float resonance = vxSoundSystem::s_enviroSuitCutoffQ.GetFloat();
	float cutoffFrequency = vxSoundSystem::s_enviroSuitCutoffFreq.GetFloat();

	Initialize();

	c = 1.0 / idMath::Tan16( idMath::PI * cutoffFrequency / 44100 );

	// compute coefs
	a1 = 1.0 / ( 1.0 + resonance * c + c * c );
	a2 = 2* a1;
	a3 = a1;
	b1 = 2.0 * ( 1.0 - c * c) * a1;
	b2 = ( 1.0 - resonance * c + c * c ) * a1;

	// compute output value
	out[0] = a1 * in[0] + a2 * in[-1] + a3 * in[-2] - b1 * out[-1] - b2 * out[-2];
}

void SoundFX_LowpassFast::SetParms( float p1, float p2, float p3 ) {
	float c;

	// set the vars
	freq = p1;
	res = p2;

	// precompute the coefs
	c = 1.0 / idMath::Tan( idMath::PI * freq / 44100 );

	// compute coefs
	a1 = 1.0 / ( 1.0 + res * c + c * c );
	a2 = 2* a1;
	a3 = a1;

	b1 = 2.0 * ( 1.0 - c * c) * a1;
	b2 = ( 1.0 - res * c + c * c ) * a1;
}

void SoundFX_LowpassFast::ProcessSample( float* in, float* out ) {
	// compute output value
	out[0] = a1 * in[0] + a2 * in[-1] + a3 * in[-2] - b1 * out[-1] - b2 * out[-2];
}

void SoundFX_Comb::Initialize() {
	if ( initialized )
		return;

	initialized = true;
	maxlen = 50000;
	buffer = (float *)Mem_Alloc( maxlen * sizeof( float ) );	// HUMANHEAD: the original calls Mem_Alloc here
	memset( buffer, 0, maxlen * sizeof( float ) );	// HUMANHEAD
	currentTime = 0;
}

void SoundFX_Comb::ProcessSample( float* in, float* out ) {
	float gain = vxSoundSystem::s_reverbFeedback.GetFloat();
	int len = vxSoundSystem::s_reverbTime.GetFloat() + param;
	if ( len == 0 ) {	// HUMANHEAD: avoid a zero-length delay line
		len = 1;
	}

	Initialize();

	// sum up and output
	out[0] = buffer[currentTime];
	buffer[currentTime] = buffer[currentTime] * gain + in[0];

	// increment current time
	currentTime++;
	if ( currentTime >= len )
		currentTime -= len;
}

/*
===================
vxSoundSystem::DoEnviroSuit

INFERRED: id's code. Retail does not have this function, but it has the three functions of the two filters that only this one creates
===================
*/
void vxSoundSystem::DoEnviroSuit( float* samples, int numSamples, int numSpeakers ) {
	float out[10000], *out_p = out + 2;
	float in[10000], *in_p = in + 2;

	assert( !vxSoundSystem::useOpenAL );

	if ( !fxList.Num() ) {
		for ( int i = 0; i < 6; i++ ) {
			SoundFX* fx;

			// lowpass filter
			fx = new SoundFX_Lowpass();
			fx->SetChannel( i );
			fxList.Append( fx );

			// comb
			fx = new SoundFX_Comb();
			fx->SetChannel( i );
			fx->SetParameter( i * 100 );
			fxList.Append( fx );

			// comb
			fx = new SoundFX_Comb();
			fx->SetChannel( i );
			fx->SetParameter( i * 100 + 5 );
			fxList.Append( fx );
		}
	}

	for ( int i = 0; i < numSpeakers; i++ ) {
		int j;

		// restore previous samples
		memset( in, 0, 10000 * sizeof( float ) );
		memset( out, 0, 10000 * sizeof( float ) );

		// fx loop
		for ( int k = 0; k < fxList.Num(); k++ ) {
			SoundFX* fx = fxList[k];

			// skip if we're not the right channel
			if ( fx->GetChannel() != i )
				continue;

			// get samples and continuity
			fx->GetContinuitySamples( in_p[-1], in_p[-2], out_p[-1], out_p[-2] );
			for ( j = 0; j < numSamples; j++ ) {
				in_p[j] = samples[j * numSpeakers + i] * s_enviroSuitVolumeScale.GetFloat();
			}

			// process fx loop
			for ( j = 0; j < numSamples; j++ ) {
				fx->ProcessSample( in_p + j, out_p + j );
			}

			// store samples and continuity
			fx->SetContinuitySamples( in_p[numSamples-2], in_p[numSamples-3], out_p[numSamples-2], out_p[numSamples-3] );

			for ( j = 0; j < numSamples; j++ ) {
				samples[j * numSpeakers + i] = out_p[j];
			}
		}
	}
}

/*
=================
vxSoundSystem::PrintMemInfo
=================
*/
void vxSoundSystem::PrintMemInfo( MemInfo_t *mi ) {
	soundCache->PrintMemInfo( mi );
}

/*
===================
CleanSoundName

Lower case, forward slashes and no extension. (name UNVERIFIED)
===================
*/
void CleanSoundName( const char *soundName, char *name, int size ) {
	int		extension = -1;
	int		i;
	for ( i = 0; i < size; i++ ) {
		if ( !soundName[i] ) {
			break;
		}
		int c = soundName[i];
		if ( c == '\\' ) {
			name[i] = '/';
		} else if ( c == '.' ) {
			name[i] = '.';
			extension = i;
		} else {
			name[i] = idStr::ToLower( c );
		}
	}
	if ( extension != -1 ) {
		name[extension] = '\0';
		return;
	}
	name[i] = '\0';
}

/*
===================
vxSoundSystem::GetSubtitle

HUMANHEAD: written from the Mac binary; both indexes are 1-based
===================
*/
soundSub_t *vxSoundSystem::GetSubtitle( int subIndex, int subNum ) {
	return &subtitleList[subIndex-1].subList[subNum-1];
}

/*
===================
vxSoundSystem::BeginLevelLoad
===================
*/

void vxSoundSystem::BeginLevelLoad( bool reloadingSameMap ) {
	if ( reloadingSameMap ) {	// HUMANHEAD: keep sounds when reloading the same map
		return;
	}
	if ( !isInitialized ) {
		return;
	}
	soundCache->BeginLevelLoad();
	
}

/*
===================
vxSoundSystem::SetSubtitleData

HUMANHEAD: written from the Mac binary; indexes are 1-based
===================
*/
void vxSoundSystem::SetSubtitleData( int subIndex, int subNum, const char *subText, float subTime, int subChannel ) {
	subNum--;	// HUMANHEAD: 1-based
	idList<soundSub_t> &subs = subtitleList[subIndex-1].subList;
	soundSub_t blank;
	memset( &blank, 0, sizeof( blank ) );
	while ( subs.Num() <= subNum ) {
		subs.Append( blank );
	}
	subs[subNum].subText = subText;
	subs[subNum].subTime = subTime;
	subs[subNum].subChannel = subChannel;
}

/*
===================
vxSoundSystem::EndLevelLoad
===================
*/
void vxSoundSystem::EndLevelLoad( const char *mapstring ) {
	if ( !isInitialized ) {
		return;
	}
	soundCache->EndLevelLoad( mapstring );

	idStr efxname( "efxs/" );
	idStr mapname( mapstring );

	mapname.SetFileExtension( ".efx" );
	mapname.StripPath();
	efxname += mapname;

	common->Printf("sound: missing %s\n", efxname.c_str() );
}

/*
===================
vxSoundSystem::GetSubtitleIndex

HUMANHEAD: written from the Mac binary. Returns the 1-based index of the
subtitle list for a sound, adding an empty one the first time a sound is seen.
Sounds are keyed by lower case path without extension.
===================
*/
int vxSoundSystem::GetSubtitleIndex( const char *soundName ) {
	char	name[1024];
	int		i;

	CleanSoundName( soundName, name, sizeof( name ) );

	int key = subtitleHash.GenerateKey( name, false );
	for ( i = subtitleHash.First( key ); i >= 0; i = subtitleHash.Next( i ) ) {
		if ( !idStr::Icmp( subtitleList[i].soundName, name ) ) {
			return i + 1;
		}
	}

	soundSubtitleList_t newList;
	newList.soundName = soundName;
	i = subtitleList.Append( newList );
	subtitleHash.Add( key, i );
	return i + 1;
}

/*
============================================================
SoundFX and misc effects
============================================================
*/

/*
===============
vxSoundSystem::EAXAvailable
===============
*/
int vxSoundSystem::IsEAXAvailable( void ) {
	EAXAvailable = 1;
	return EAXAvailable;
}

/*
===================
vxSoundSystem::GetDeviceName
===================
*/
const char *vxSoundSystem::GetDeviceName( int index ) {
	return "Xbox360";
}

/*
===================
vxSoundSystem::GetDefaultDeviceName
===================
*/
const char *vxSoundSystem::GetDefaultDeviceName( void ) {
	return "Xbox360-default";
}

/*
===================
vxSoundSystem::GetSubtitleList

HUMANHEAD: written from the Mac binary; subIndex is 1-based
===================
*/
soundSubtitleList_t *vxSoundSystem::GetSubtitleList( int subIndex ) {
	return &subtitleList[subIndex-1];
}

/*
===================
vxSoundSystem::GetSubNameFromIndex

HUMANHEAD: written from the Mac binary; the index is 1-based
===================
*/
const char *vxSoundSystem::GetSubNameFromIndex( int subIndex ) {
	return "";
}
