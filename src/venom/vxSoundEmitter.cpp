/*
===============================================================================

	Venom's vxSoundEmitter: id's idSoundEmitterLocal (snd_emitter.cpp) without demos, OpenAL and
	sample decoders. Each channel plays its sample on an XAudio source voice, or through a
	CStreamVoice when the sample is a streaming wave bank.

===============================================================================
*/

#include <vector>					// before idlib's strcmp macros
#include "../idlib/precompiled.h"
#pragma hdrstop

#include "../framework/Session_local.h"
#include "vxSound.h"
#include <CWavebankStream.h>


/*
===================
idSoundFade::Clear
===================
*/
void idSoundFade::Clear() {
	fadeStart44kHz = 0;
	fadeEnd44kHz = 0;
	fadeStartVolume = 0;
	fadeEndVolume = 0;
	fadeFrom = false;	// HUMANHEAD
}

/*
===================
idSoundFade::FadeDbAt44kHz
===================
*/
float idSoundFade::FadeDbAt44kHz( int current44kHz ) {
	float	fadeDb;

	if ( fadeFrom ) {
		if ( current44kHz < fadeStart44kHz || current44kHz > fadeEnd44kHz ) {
			fadeDb = fadeStartVolume;
		} else {
			fadeDb = fadeEndVolume;
		}
	} else if ( current44kHz >= fadeEnd44kHz ) {
		fadeDb = fadeEndVolume;
	} else if ( current44kHz > fadeStart44kHz ) {
		float fraction = ( fadeEnd44kHz - fadeStart44kHz );
		float over = ( current44kHz - fadeStart44kHz );
		fadeDb = fadeStartVolume + over * ( fadeEndVolume - fadeStartVolume ) / fraction;
	} else {
		fadeDb = fadeStartVolume;
	}
	return fadeDb;
}

//=====================================================================================

static int activeVoices;			// 0x82E82400: how many source voices exist

/*
===============
vxSoundChannel::vxSoundChannel
===============
*/
vxSoundChannel::vxSoundChannel( void ) {
	sourceVoice = NULL;
	stream = NULL;
	Clear();
}

/*
===============
vxSoundChannel::~vxSoundChannel
===============
*/
vxSoundChannel::~vxSoundChannel( void ) {
	Clear();
}

/*
===============
vxSoundChannel::Clear
===============
*/
void vxSoundChannel::Clear( void ) {
	int j;

	Stop();
	soundShader = NULL;
	lastVolume = 0.0f;
	triggerChannel = SCHANNEL_ANY;
	channelFade.Clear();
	diversity = 0.0f;
	leadinSample = NULL;
	trigger44kHzTime = 0;
	for( j = 0; j < 6; j++ ) {
		lastV[j] = 0.0f;
	}
	memset( &parms, 0, sizeof(parms) );

	triggered = false;
	unknown220 = NULL;
	sourceVoice = NULL;
	stream = NULL;
	memset( &meterData, 0, sizeof( meterData ) );
	lengthScale = 1.0f;
}

/*
===============
VoicePacketDone

The voice's packet completion callback does nothing; Update() polls the voice instead.
===============
*/
static void CALLBACK VoicePacketDone( LPCXAUDIOVOICEPACKETCALLBACK callbackData ) {
}

/*
===============
vxSoundChannel::ReleaseVoice
===============
*/
void vxSoundChannel::ReleaseVoice( void ) {
	sourceVoice->Stop( XAUDIOSTOP_IMMEDIATE );
	sourceVoice->Release();
	sourceVoice = NULL;
}

/*
===============
vxSoundChannel::CreateVoice

Makes a silent voice for the current sample, with a peak meter on it for lip sync.
vxSoundWorld::AddChannelContribution turns the speakers up.
===============
*/
void vxSoundChannel::CreateVoice( void ) {
	XAUDIOCHANNELMAPENTRY entries[6] = {
		{ 0, 0, 0.0f },
		{ 0, 1, 0.0f },
		{ 0, 2, 0.0f },
		{ 0, 3, 0.0f },
		{ 0, 4, 0.0f },
		{ 0, 5, 0.0f },
	};
	XAUDIOCHANNELMAP map = { 6, entries };
	XAUDIOVOICEOUTPUTENTRY outputEntry;
	outputEntry.pChannelMap = &map;
	outputEntry.pDestVoice = NULL;
	XAUDIOVOICEOUTPUT output = { 1, &outputEntry };

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );
	if ( sourceVoice ) {
		printf( "Active XAudio Contexts %u\n", --activeVoices );
		sourceVoice->Stop( 0 );
		sourceVoice->Release();
		sourceVoice = NULL;
	}
	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );

	if ( leadinSample->defaultSound ) {
		memset( &voiceInit, 0, sizeof( voiceInit ) );
		voiceInit.Format.NumStreams = 1;
		voiceInit.Format.SampleType = XAUDIOSAMPLETYPE_16BITPCM;
		voiceInit.Format.Stream[0].ChannelCount = leadinSample->objectInfo.nChannels;
		voiceInit.Format.Stream[0].SampleRate = leadinSample->objectInfo.nSamplesPerSec;
	} else {
		memset( &voiceInit, 0, sizeof( voiceInit ) );
		voiceInit.Format.NumStreams = 1;
		voiceInit.Format.SampleType = XAUDIOSAMPLETYPE_XMA;
		voiceInit.Format.Stream[0].ChannelCount = leadinSample->objectInfo.nChannels;
		voiceInit.Format.Stream[0].SampleRate = leadinSample->objectInfo.nSamplesPerSec;
	}

	meterInit.dwNumChannels = leadinSample->objectInfo.nChannels;
	meterInit.dwNumFramesStored = 1;
	meterInit.EffectHeader.EffectId = 4;		// the peak meter's place in the effect table
	meterInit.EffectHeader.pContext = NULL;

	// NOTE: static, so every channel shares the first channel's meter settings
	static LPCXAUDIOFXINIT effects[1] = { &meterInit.EffectHeader };
	effectChain.EffectCount = 1;
	effectChain.papEffects = effects;

	voiceInit.MaxPitchShift = 1.0f;
	voiceInit.Category = 0;
	voiceInit.Flags = 0;
	voiceInit.MaxChannelMapEntryCount = 0;
	voiceInit.MaxPacketCount = 2;
	voiceInit.pEffectChain = &effectChain;
	voiceInit.pVoiceOutput = &output;
	voiceInit.pfnPacketCompletionCallback = VoicePacketDone;
	voiceInit.pfnProcessCallback = NULL;
	voiceInit.pfnPacketLoopCallback = NULL;
	voiceInit.pContext = this;
	activeVoices++;

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );
	XAudioCreateSourceVoice( &voiceInit, &sourceVoice );
	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}

/*
===============
vxSoundChannel::Start

Called from vxSoundWorld::AddChannelContribution, once the channel's volumes are known.
===============
*/
void vxSoundChannel::Start( void ) {
	if ( leadinSample->streaming ) {
		leadinSample->stream->CreateStream( 0, &stream );
		if ( stream ) {
			stream->Initialize( leadinSample->stream, 0, 0 );
			stream->Start();
		}
		return;
	}

	CreateVoice();

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );
	if ( sourceVoice ) {
		memset( &packet, 0, sizeof( packet ) );
		packet.pBuffer = leadinSample->nonCacheData;
		packet.BufferSize = leadinSample->objectMemSize;
		packet.LoopCount = 0;
		packet.pContext = NULL;

		bool loops = false;
		if ( soundShader->parms.soundShaderFlags & SSF_LOOPING ) {
			if ( soundShader->leadins[0] ) {
				loops = ( leadinSample == soundShader->entries[0] ) ? true : false;
			} else {
				loops = true;
			}
		}
		if ( loops && !leadinSample->defaultSound ) {
			packet.XMALoop[0].LoopStart = leadinSample->xmaFormat.XmaStreams[0].LoopStart;
			packet.XMALoop[0].LoopEnd = leadinSample->xmaFormat.XmaStreams[0].LoopEnd;
			packet.XMALoop[0].LoopSubframeEnd = leadinSample->xmaFormat.XmaStreams[0].SubframeData >> 4;
			packet.XMALoop[0].LoopSubframeSkip = leadinSample->xmaFormat.XmaStreams[0].SubframeData & 15;
			packet.LoopCount = 255;
			packet.pContext = this;
		}
		sourceVoice->SubmitPacket( &packet, XAUDIOSUBMITPACKET_DISCONTINUITY );

		static idRandom rnd;
		float pitch = parms.minPitch;
		if ( parms.minPitch != parms.maxPitch ) {
			pitch = rnd.RandomFloat() * ( parms.maxPitch - parms.minPitch ) + parms.minPitch;
		}
		sourceVoice->SetPitch( idMath::ClampFloat( -0.9f, 0.9f, pitch ) );

		// how much longer or shorter the sample plays at this pitch
		float semitones = idMath::Fabs( pitch ) * 12.0;
		lengthScale = pow( 1.0594631433486938, (double)semitones );
		if ( pitch >= 0.0f ) {
			lengthScale = 1.0f / lengthScale;
		}

		XAUDIOSOURCESTATE state;
		if ( FAILED( sourceVoice->GetVoiceState( &state ) ) ) {
			OutputDebugString( "Failed to get output string\n" );
		}
		if ( !( state & XAUDIOSOURCESTATE_STARTED ) ) {
			sourceVoice->Start( 0 );
		}
		if ( unknown220 ) {
			unknown220 = NULL;
		}
	}
	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}

/*
===============
vxSoundChannel::Stop
===============
*/
void vxSoundChannel::Stop( void ) {
	triggerState = false;
	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );
	if ( sourceVoice ) {
		activeVoices--;
		sourceVoice->Stop( XAUDIOSTOP_IMMEDIATE );
		sourceVoice->Release();
		sourceVoice = NULL;
		if ( unknown220 ) {
			unknown220 = NULL;
		}
	} else if ( stream ) {
		stream->Stop();
		stream = NULL;
	}
	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}


/*
===============
vxSoundChannel::Pause
===============
*/
void vxSoundChannel::Pause( void ) {
	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );
	if ( sourceVoice ) {
		sourceVoice->Stop( XAUDIOSTOP_IMMEDIATE );
	}
	if ( stream ) {
		stream->Pause();
	}
	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}

/*
===============
vxSoundChannel::Resume
===============
*/
void vxSoundChannel::Resume( void ) {
	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );
	if ( sourceVoice ) {
		sourceVoice->Start( 0 );
	}
	if ( stream ) {
		stream->Resume();
	}
	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}

/*
===============
vxSoundChannel::Update

Goes on from the lead-in to the looping sample when the voice runs dry, and otherwise reads the
voice's peak meter.
===============
*/
void vxSoundChannel::Update( void ) {
	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );
	if ( sourceVoice ) {
		XAUDIOSOURCESTATE state;
		if ( FAILED( sourceVoice->GetVoiceState( &state ) ) ) {
			OutputDebugString( "Failed to get output string\n" );
		}
		if ( state & XAUDIOSOURCESTATE_STARTED ) {
			if ( state & XAUDIOSOURCESTATE_STOPPING ) {
				triggerState = false;
				activeVoices--;
				sourceVoice->Stop( 0 );
				sourceVoice->Release();
				sourceVoice = NULL;
				if ( unknown220 ) {
					unknown220 = NULL;
				}
				if ( soundShader->parms.soundShaderFlags & SSF_LOOPING ) {
					if ( soundShader->leadins[0] && soundShader->entries[0] ) {
						leadinSample = soundShader->entries[0];
						triggerState = true;
					}
				}
			} else {
				XAUDIOFXPARAM param = { 0 };
				param.Data.pBuffer = &meterData;
				param.Data.BufferSize = sizeof( meterData );
				memset( &meterData, 0, sizeof( meterData ) );
				if ( !sessLocal.insideExecuteMapChange ) {
					HRESULT hr = sourceVoice->GetEffectParam( 0, PEAKMETEREFFECT_GETDATA_PARAMID, XAUDIOFXPARAMTYPE_DATA, &param );
					if ( FAILED( hr ) ) {
						common->Error( "Error %#X calling GetEffectParam\n", hr );
					}
				}
			}
		}
	}
	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}

/*
===============
vxSoundChannel::GatherChannelSamples

The hardware mixes the voices; nothing is left of the software mixer's read.
===============
*/
int vxSoundChannel::GatherChannelSamples( int sampleOffset44k, int sampleCount44k, float *dest ) const {
	return 0;
}

//=====================================================================================

/*
===============
vxSoundEmitter::vxSoundEmitter
  
===============
*/
vxSoundEmitter::vxSoundEmitter( void ) {	
	soundWorld = NULL;
	Clear();
}

/*
===============
vxSoundEmitter::~vxSoundEmitter
===============
*/
vxSoundEmitter::~vxSoundEmitter( void ) {
	Clear();
}

/*
===============
vxSoundEmitter::Clear
===============
*/
void vxSoundEmitter::Clear( void ) {
	int i;

	for( i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		channels[i].Clear();
		subtitleLast[i] = -1;		// HUMANHEAD
		subtitleActive[i] = false;
	}

	removeStatus = REMOVE_STATUS_SAMPLEFINISHED;
	distance = 0.0f;
	unknown90 = 0;	// HUMANHEAD

	lastValidPortalArea = -1;

	playing = false;
	hasShakes = false;
	ampTime = 0;								// last time someone queried
	amplitude = 0;
	maxDistance = 10.0f;						// meters
	spatializedOrigin.Zero();

	memset( &parms, 0, sizeof( parms ) );
}

/*
==================
vxSoundEmitter::OverrideParms
==================
*/
void vxSoundEmitter::OverrideParms( const soundShaderParms_t *base, 
									  const soundShaderParms_t *over, soundShaderParms_t *out ) {
	if ( !over ) {
		*out = *base;
		return;
	}
	if ( over->minDistance ) {
		out->minDistance = over->minDistance;
	} else {
		out->minDistance = base->minDistance;
	}
	if ( over->maxDistance ) {
		out->maxDistance = over->maxDistance;
	} else {
		out->maxDistance = base->maxDistance;
	}
	if ( over->shakes ) {
		out->shakes = over->shakes;
	} else {
		out->shakes = base->shakes;
	}
	if ( over->volume ) {
		out->volume = over->volume;
	} else {
		out->volume = base->volume;
	}
	if ( over->soundClass ) {
		out->soundClass = over->soundClass;
	} else {
		out->soundClass = base->soundClass;
	}
	out->soundShaderFlags = base->soundShaderFlags | over->soundShaderFlags;
}

/*
==================
vxSoundEmitter::CheckForCompletion

Checks to see if all the channels have completed, clearing the playing flag if necessary.
Sets the playing and shakes bools.
==================
*/
void vxSoundEmitter::CheckForCompletion( int current44kHzTime ) {
	bool hasActive;
	int i;

	hasActive = false;
	hasShakes = false;

	if ( playing ) {
		for ( i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
			vxSoundChannel	*chan = &channels[i];

			if ( !chan->triggerState ) {
				continue;
			}
			const idSoundShader *shader = chan->soundShader;
			if ( !shader ) {
				continue;
			}

			// HUMANHEAD: keep the session's subtitle lines in step with the channel
			UpdateSubtitle( i );

			// see if this channel has completed; HUMANHEAD: looping sounds also
			// finish when the emitter is waiting to be freed
			if ( !( chan->parms.soundShaderFlags & SSF_LOOPING ) || removeStatus == REMOVE_STATUS_WAITSAMPLEFINISHED ) {
				int length = (int)( chan->leadinSample->LengthIn44kHzSamples() * chan->lengthScale );
				// HUMANHEAD: stereo samples play in half their length
				if ( chan->leadinSample->objectInfo.nChannels == 2 ) {
					length /= 2;
				}
				idSlowChannel slow = GetSlowChannel( chan );

				if ( soundWorld->slowmoActive && slow.IsActive() ) {
					if ( slow.GetCurrentPosition().time >= (int)( chan->leadinSample->LengthIn44kHzSamples() * chan->lengthScale ) / 2 ) {
						// HUMANHEAD pdm: a finished voice lets the other sound classes back up
						if ( vxSoundSystem::s_voiceDucking.GetBool() && chan->parms.soundClass == SOUNDCLASS_VOICEDUCKER ) {
							soundWorld->SetVoiceDucker( false );
						}
						subtitleActive[i] = false;
						chan->Stop();
						// if this was an onDemand sound, purge the sample now
						if ( chan->leadinSample->onDemand ) {
							chan->leadinSample->PurgeSoundSample();
						}
						continue;
					}
				} else if ( chan->trigger44kHzTime + length < current44kHzTime ) {
					if ( vxSoundSystem::s_voiceDucking.GetBool() && chan->parms.soundClass == SOUNDCLASS_VOICEDUCKER ) {
						soundWorld->SetVoiceDucker( false );
					}
					subtitleActive[i] = false;
					chan->Stop();
					// if this was an onDemand sound, purge the sample now
					if ( chan->leadinSample->onDemand ) {
						chan->leadinSample->PurgeSoundSample();
					}
					continue;
				}
			}

			hasActive = true;

			if ( chan->parms.shakes > 0.0f ) {
				hasShakes = true;
			}
		}
	}

	// mark the entire sound emitter as non-playing if there aren't any active channels
	if ( !hasActive ) {
		playing = false;
		if ( removeStatus == REMOVE_STATUS_WAITSAMPLEFINISHED ) {
			// this can now be reused by the next request for a new soundEmitter
			removeStatus = REMOVE_STATUS_SAMPLEFINISHED;
		}
	}
}

/*
===================
vxSoundEmitter::Spatialize

Called once each sound frame by the main thread from vxSoundWorld::PlaceOrigin
===================
*/
void vxSoundEmitter::Spatialize( idVec3 listenerPos, int listenerArea, idRenderWorld *rw ) {
	int			i;

	//
	// work out the maximum distance of all the playing channels
	//
	maxDistance = 0;

	for ( i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		vxSoundChannel	*chan = &channels[i];

		if ( !chan->triggerState ) {
			continue;
		}
		if ( chan->parms.maxDistance > maxDistance ) {
			maxDistance = chan->parms.maxDistance;
		}
	}

	//
	// work out where the sound comes from
	//
	idVec3 realOrigin = origin * DOOM_TO_METERS;
	idVec3 len = listenerPos - realOrigin;
	realDistance = len.LengthFast();

	//
	// work out virtual origin and distance, which may be from a portal instead of the actual origin
	//
	distance = maxDistance * METERS_TO_DOOM;
	if ( listenerArea == -1 ) {		// listener is outside the world
		return;
	}
	if ( rw ) {
		// we have a valid renderWorld
		int soundInArea = rw->PointInArea( origin );
		if ( soundInArea == -1 ) {
			if ( lastValidPortalArea == -1 ) {		// sound is outside the world
				// HUMANHEAD: show where the sound is
				if ( vxSoundSystem::s_showSoundsInWalls.GetBool() ) {
					common->Warning( "Entity placed outside of world playing sound" );
					common->Warning( "  these sounds will not be localized through portals:" );

					idBounds bounds( idVec3( -10.0f, -10.0f, -10.0f ), idVec3( 10.0f, 10.0f, 10.0f ) );
					rw->DebugBounds( colorYellow, bounds, origin, 0 );

					idVec3 textPos = origin;
					for ( int j = 0; j < SOUND_MAX_CHANNELS; j++ ) {
						if ( !channels[j].triggerState ) {
							continue;
						}
						rw->DrawText( va( "%d: %s", j, channels[j].soundShader->GetName() ), textPos, 0.1f, idVec4( 1.0f, 0.0f, 0.0f, 1.0f ), soundWorld->listenerAxis, 1, 0, false );
						textPos.z += 8.0f;
					}
				}
				distance = realDistance;
				spatializedOrigin = origin;			// sound is in our area
				unknown90 = 0;
				return;
			}
			// HUMANHEAD: the last valid area may be from an older map
			if ( lastValidPortalArea >= 0 && lastValidPortalArea < rw->NumAreas() ) {
				soundInArea = lastValidPortalArea;
			}
		}
		lastValidPortalArea = soundInArea;
		if ( soundInArea == listenerArea ) {
			distance = realDistance;
			spatializedOrigin = origin;			// sound is in our area
			unknown90 = 0;
			return;
		}

		// HUMANHEAD: the listener's sound flood decides what can be heard
		if ( !rw->ValidSoundArea( soundInArea ) ) {
			distance = maxDistance;
			unknown90 = 0;
			return;
		}
		float areaExtents, areaDist;
		areaDist = rw->DistanceToSoundArea( soundInArea );
		areaExtents = rw->MaxSoundAreaExtents( soundInArea );
		if ( areaDist - areaExtents > maxDistance ) {
			if ( realDistance > maxDistance ) {
				distance = realDistance;
			} else {
				distance = maxDistance;
			}
			unknown90 = 0;
			return;
		}

		soundWorld->ResolveOrigin( 0, NULL, soundInArea, 0.0f, 0, origin, this );
		distance *= DOOM_TO_METERS;
	} else {
		// no portals available
		distance = realDistance;
		spatializedOrigin = origin;			// sound is in our area
		unknown90 = 0;						// HUMANHEAD
	}
}


/*
===========================================================================================

PUBLIC FUNCTIONS

===========================================================================================
*/

/*
=====================
vxSoundEmitter::UpdateEmitter
=====================
*/
void vxSoundEmitter::UpdateEmitter( const idVec3 &origin, int listenerId, const soundShaderParms_t *parms ) {
	if ( !parms ) {
		common->Error( "vxSoundEmitter::UpdateEmitter: NULL parms" );
	}
	this->origin = origin;
	this->listenerId = listenerId;
	this->parms = *parms;

	for ( int i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		channels[i].Update();
	}

	// FIXME: change values on all channels?
}

/*
=====================
vxSoundEmitter::Free

They are never truly freed, just marked so they can be reused by the soundWorld
=====================
*/
void vxSoundEmitter::Free( bool immediate ) {
	if ( removeStatus != REMOVE_STATUS_ALIVE ) {
		return;
	}

	if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
		common->Printf( "FreeSound (%i,%i)\n",  index, (int)immediate );
	}
	if ( !immediate ) {
		removeStatus = REMOVE_STATUS_WAITSAMPLEFINISHED;
	} else {
		Clear();
	}
}

/*
=====================
vxSoundEmitter::StartSound

returns the length of the started sound in msec
=====================
*/
int vxSoundEmitter::StartSound( const idSoundShader *shader, const s_channelType channel, float diversity, int soundShaderFlags, bool allowSlow ) {
	int i;

	if ( !shader ) {
		return 0;
	}

	if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
		common->Printf( "StartSound %ims (%i,%i,%s) = ", soundWorld->gameMsec, index, (int)channel, shader->GetName() );
	}

	// HUMANHEAD: the whole start runs inside the critical section
	Sys_EnterCriticalSection();

	// build the channel parameters by taking the shader parms and optionally overriding
	soundShaderParms_t	chanParms;

	chanParms = shader->parms;
	OverrideParms( &chanParms, &this->parms, &chanParms );
	chanParms.soundShaderFlags |= soundShaderFlags;

	if ( chanParms.shakes > 0.0f ) {
		shader->CheckShakesAndOgg();
	}

	// this is the sample time it will be first mixed
	int start44kHz = soundSystemLocal.GetHardwareTime() + MIXBUFFER_SAMPLES;

	//
	// pick which sound to play from the shader
	//
	if ( !shader->numEntries ) {
		if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
			common->Printf( "no samples in sound shader\n" );
		}
		Sys_LeaveCriticalSection();
		return 0;				// no sounds
	}
	int choice;

	// pick a sound from the list based on the passed diversity
	choice = (int)(diversity * shader->numEntries);
	if ( choice < 0 || choice >= shader->numEntries ) {
		choice = 0;
	}

	// bump the choice if the exact sound was just played and we are NO_DUPS
	if ( chanParms.soundShaderFlags & SSF_NO_DUPS ) {
		idSoundSample	*sample;
		if ( shader->leadins[ choice ] ) {
			sample = shader->leadins[ choice ];
		} else {
			sample = shader->entries[ choice ];
		}
		for( i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
			vxSoundChannel	*chan = &channels[i];
			if ( chan->leadinSample == sample ) {
				choice = ( choice + 1 ) % shader->numEntries;
				break;
			}
		}
	}

	// PLAY_ONCE sounds will never be restarted while they are running
	if ( chanParms.soundShaderFlags & SSF_PLAY_ONCE ) {
		for( i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
			vxSoundChannel	*chan = &channels[i];
			if ( chan->triggerState && chan->soundShader == shader ) {
				if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
					common->Printf( "PLAY_ONCE not restarting\n" );
				}
				Sys_LeaveCriticalSection();
				return 0;
			}
		}
	}

	// never play the same sound twice with the same starting time, even
	// if they are on different channels
	for( i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		vxSoundChannel	*chan = &channels[i];
		if ( chan->triggerState && chan->soundShader == shader && chan->trigger44kHzTime == start44kHz ) {
			if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
				common->Printf( "already started this frame\n" );
			}
			Sys_LeaveCriticalSection();
			return 0;
		}
	}

	// kill any sound that is currently playing on this channel
	if ( channel != SCHANNEL_ANY ) {
		for( i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
			vxSoundChannel	*chan = &channels[i];
			if ( chan->triggerState && chan->soundShader && chan->triggerChannel == channel ) {
				if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
					common->Printf( "(override %s)", chan->soundShader->base->GetName() );
				}
				
				chan->Stop();

				// if this was an onDemand sound, purge the sample now
				if ( chan->leadinSample->onDemand ) {
					chan->leadinSample->PurgeSoundSample();
				}
				break;
			}
		}
	}

	// find a free channel to play the sound on
	vxSoundChannel	*chan;
	for( i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		chan = &channels[i];
		if ( !chan->triggerState ) {
			break;
		}
	}

	if ( i == SOUND_MAX_CHANNELS ) {
		// we couldn't find a channel for it
		Sys_LeaveCriticalSection();
		if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
			common->Printf( "no channels available\n" );
		}
		return 0;
	}

	chan = &channels[i];

	if ( shader->leadins[ choice ] ) {
		chan->leadinSample = shader->leadins[ choice ];
	} else {
		chan->leadinSample = shader->entries[ choice ];
	}

	// if the sample is onDemand (voice mails, etc), load it now
	if ( chan->leadinSample->purged ) {
		int		start = Sys_Milliseconds();
		chan->leadinSample->Load();
		int		end = Sys_Milliseconds();
		session->TimeHitch( end - start );
		// recalculate start44kHz, because loading may have taken a fair amount of time
		if ( !soundWorld->fpa[0] ) {
			start44kHz = soundSystemLocal.GetHardwareTime() + MIXBUFFER_SAMPLES;
		}
	}

	if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
		common->Printf( "'%s'\n", chan->leadinSample->name.c_str() );
	}

	if ( vxSoundSystem::s_skipHelltimeFX.GetBool() ) {
		chan->disallowSlow = true;
	} else {
		chan->disallowSlow = !allowSlow;
	}

	ResetSlowChannel( chan );

	// we need to start updating the def and mixing it in
	playing = true;

	// the sound will start mixing in the next async mix block
	chan->triggered = true;
	chan->trigger44kHzTime = start44kHz;
	chan->parms = chanParms;
	chan->triggerGame44kHzTime = soundWorld->game44kHz;
	chan->soundShader = shader;
	chan->triggerChannel = channel;

	// spatialize it immediately, so it will start the next mix block
	// even if that happens before the next PlaceOrigin()
	Spatialize( soundWorld->listenerPos, soundWorld->listenerArea, soundWorld->rw );

	// XENON: the voice itself starts in vxSoundWorld::AddChannelContribution
	chan->triggerState = true;

	// return length of sound in milliseconds
	int length = (int)( chan->leadinSample->LengthIn44kHzSamples() * chan->lengthScale );

	if ( chan->leadinSample->objectInfo.nChannels == 2 ) {
		length /= 2;	// stereo samples
	}

	// adjust the start time based on diversity for looping sounds, so they don't all start
	// at the same point
	if ( chan->parms.soundShaderFlags & SSF_LOOPING && !chan->leadinSample->LengthIn44kHzSamples() ) {
		chan->trigger44kHzTime -= diversity * length;
		chan->trigger44kHzTime &= ~7;		// so we don't have to worry about the 22kHz and 11kHz expansions
											// starting in fractional samples
		chan->triggerGame44kHzTime -= diversity * length;
		chan->triggerGame44kHzTime &= ~7;
	}

	// HUMANHEAD pdm: voices lower the other sound classes while they play
	if ( vxSoundSystem::s_voiceDucking.GetBool() && chan->parms.soundClass == SOUNDCLASS_VOICEDUCKER ) {
		soundWorld->SetVoiceDucker( true );
	}

	// HUMANHEAD pdm: bleep the profanity in this sample unless profanity is allowed
	if ( !com_profanity.GetBool() && chan->parms.profanityDuration != 0.0f && chan->parms.profanityIndex == choice ) {
		FadeSoundFrom( channel, chan->parms.profanityDelay, -60.0f, chan->parms.profanityDuration );
	}

	length *= 1000 / (float)PRIMARYFREQ;

	// HUMANHEAD: start the subtitles for this sound
	UpdateSubtitle( i );

	Sys_LeaveCriticalSection();

	return length;
}

/*
===================
vxSoundEmitter::ModifySound
===================
*/
void vxSoundEmitter::ModifySound( const s_channelType channel, const soundShaderParms_t *parms ) {
	if ( !parms ) {
		common->Error( "vxSoundEmitter::ModifySound: NULL parms" );
	}
	if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
		common->Printf( "ModifySound(%i,%i)\n", index, channel );
	}
	for ( int i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		vxSoundChannel	*chan = &channels[i];

		if ( !chan->triggerState ) {
			continue;
		}
		if ( channel != SCHANNEL_ANY && chan->triggerChannel != channel ) {
			continue;
		}

		OverrideParms( &chan->parms, parms, &chan->parms );

		if ( chan->parms.shakes > 0.0f && chan->soundShader != NULL ) {
			chan->soundShader->CheckShakesAndOgg();
		}
	}
}

/*
===================
vxSoundEmitter::StopSound

can pass SCHANNEL_ANY
===================
*/
void vxSoundEmitter::StopSound( const s_channelType channel ) {
	int i;

	Sys_EnterCriticalSection();

	for( i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		vxSoundChannel	*chan = &channels[i];

		if ( !chan->triggerState ) {
			continue;
		}
		if ( channel != SCHANNEL_ANY && chan->triggerChannel != channel ) {
			continue;
		}

		// HUMANHEAD: a stopped voice no longer ducks the other sounds, and its subtitle goes away
		if ( chan->parms.soundClass == 1 ) {
			soundWorld->SetVoiceDucker( false );
		}
		subtitleActive[i] = false;
		// HUMANHEAD END

		// stop it
		chan->Stop();
		if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
			common->Printf( "StopSound(%i,%i)\n", index, i );
		}

		// if this was an onDemand sound, purge the sample now
		if ( chan->leadinSample->onDemand ) {
			chan->leadinSample->PurgeSoundSample();
		}

		chan->leadinSample = NULL;
		chan->soundShader = NULL;
	}

	Sys_LeaveCriticalSection();
}

/*
===================
vxSoundEmitter::ModifySound

HUMANHEAD: changes the parms of playing channels; written from the Mac binary.
A NULL shader or SCHANNEL_ANY matches every channel.
===================
*/
void vxSoundEmitter::ModifySound( idSoundShader *shader, const s_channelType channel, const hhSoundShaderParmsModifier &parmModifier ) {
	for ( int i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		vxSoundChannel *chan = &channels[i];
		if ( !chan->triggerState ) {
			continue;
		}
		if ( shader && chan->soundShader != shader ) {
			continue;
		}
		if ( channel != SCHANNEL_ANY && chan->triggerChannel != channel ) {
			continue;
		}
		parmModifier.ModifyParms( chan->parms );
	}
}

/*
===================
vxSoundEmitter::FadeSound

to is in Db (sigh), over is in seconds
===================
*/
void vxSoundEmitter::FadeSound( const s_channelType channel, float to, float over ) {
	if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
		common->Printf( "FadeSound(%i,%i,%f,%f )\n", index, channel, to, over );
	}
	if ( !soundWorld ) {
		return;
	}
	int	start44kHz;

	if ( soundWorld->fpa[0] ) {
		// if we are recording an AVI demo, don't use hardware time
		start44kHz = soundWorld->lastAVI44kHz + MIXBUFFER_SAMPLES;
	} else {
		start44kHz = soundSystemLocal.GetHardwareTime() + MIXBUFFER_SAMPLES;
	}

	int	length44kHz = soundSystemLocal.MillisecondsToSamples( over * 1000 );

	for( int i = 0; i < SOUND_MAX_CHANNELS ; i++ ) {
		vxSoundChannel	*chan = &channels[i];

		if ( !chan->triggerState ) {
			continue;
		}
		if ( channel != SCHANNEL_ANY && chan->triggerChannel != channel ) {
			continue;
		}

		// if it is already fading to this volume at this rate, don't change it
		if ( chan->channelFade.fadeEndVolume == to && 
			chan->channelFade.fadeEnd44kHz - chan->channelFade.fadeStart44kHz == length44kHz ) {
			continue;
		}

		// fade it
		chan->channelFade.fadeStartVolume = chan->channelFade.FadeDbAt44kHz( start44kHz );
		chan->channelFade.fadeStart44kHz = start44kHz;
		chan->channelFade.fadeEnd44kHz = start44kHz + length44kHz;
		chan->channelFade.fadeEndVolume = to;
	}
}


/*
===================
vxSoundEmitter::UpdateSubtitle

HUMANHEAD: drives the session's subtitle slots from the subtitle table of the
sound playing on a channel. Written from the Mac binary; local names UNVERIFIED.

subtitleLast[ch]: -1 = use each line's own subChannel as the slot,
-2 = no free slot, otherwise the session slot to use.
===================
*/
void vxSoundEmitter::UpdateSubtitle( int ch ) {
	vxSoundChannel *chan = &channels[ch];
	int subIndex = chan->parms.subIndex;

	if ( !subIndex ) {
		subtitleActive[ch] = false;
		return;
	}
	if ( subIndex >= soundSystemLocal.subtitleList.Num() ) {
		return;
	}

	int current44kHz = soundSystemLocal.GetHardwareTime();

	bool global = ( chan->parms.soundShaderFlags & SSF_GLOBAL ) != 0;
	bool noOcclusion = ( chan->parms.soundShaderFlags & SSF_NO_OCCLUSION ) || !vxSoundSystem::s_useOcclusion.GetBool();
	if ( listenerId == soundWorld->listenerPrivateId ) {
		global = true;
	}

	float dist;
	if ( noOcclusion ) {
		dist = realDistance;
	} else {
		dist = distance;
	}

	bool inRange;
	if ( chan->parms.maxDistance == 0.0f || global || dist < chan->parms.maxDistance ) {
		inRange = true;
	} else {
		inRange = false;
	}

	if ( !subtitleActive[ch] ) {
		if ( !inRange ) {
			return;
		}
		subtitleActive[ch] = true;
		subtitleLast[ch] = -1;

		soundSubtitleList_t *list = soundSystemLocal.GetSubtitleList( subIndex );
		int firstChannel = list->subList[0].subChannel;
		bool mixedChannels = false;
		for ( int i = 1; i < list->subList.Num(); i++ ) {
			if ( list->subList[i].subChannel != firstChannel ) {
				mixedChannels = true;
				break;
			}
		}

		if ( !mixedChannels ) {
			int start = 0;
			int end = 3;
			if ( firstChannel >= 3 ) {
				start = 3;
				end = 4;
			}

			if ( session->subtitles[firstChannel].unknown00 == listenerId ) {
				session->subtitles[firstChannel].endTime = 0;
				session->subtitles[firstChannel].unknown00 = 0;
			}
			if ( session->subtitles[firstChannel].endTime >= com_frameTime ) {
				if ( end - start == 1 ) {
					subtitleLast[ch] = -2;
				} else {
					for ( int i = start; i < end; i++ ) {
						if ( session->subtitles[i].unknown00 == listenerId ) {
							session->subtitles[i].endTime = 0;
							session->subtitles[i].unknown00 = 0;
						}
						if ( session->subtitles[i].endTime < com_frameTime ) {
							subtitleLast[ch] = i;
							break;
						}
					}
				}
			}
		}
	}

	if ( subtitleLast[ch] == -2 ) {
		return;
	}

	float time = ( (float)current44kHz - (float)chan->trigger44kHzTime ) / 44100.0f;
	if ( time < 0.01f ) {
		time = 0.01f;
	}

	soundSubtitleList_t *list = soundSystemLocal.GetSubtitleList( subIndex );
	int best = -1;
	for ( int i = 0; i < list->subList.Num(); i++ ) {
		if ( time > list->subList[i].subTime ) {
			if ( best == -1 || list->subList[i].subTime > list->subList[best].subTime ) {
				best = i;
			}
		}
	}
	if ( best == -1 ) {
		return;
	}

	int slot = list->subList[best].subChannel;
	if ( subtitleLast[ch] != -1 ) {
		slot = subtitleLast[ch];
	}

	if ( inRange ) {
		float alpha;
		if ( chan->parms.maxDistance == 0.0f || global ) {
			alpha = 1.0f;
		} else {
			dist /= chan->parms.maxDistance;
			alpha = ( 1.0f - dist ) * 2.0f;
			if ( alpha > 1.0f ) {
				alpha = 1.0f;
			} else if ( alpha < 0.0f ) {
				alpha = 0.0f;
			}
		}

		session->subtitles[slot].alpha = alpha;
		session->subtitles[slot].text = list->subList[best].subText;

		int numChannels = 1;
		if ( chan->leadinSample->objectInfo.nChannels == 2 ) {
			numChannels = 2;
		}
		float length = chan->leadinSample->LengthIn44kHzSamples() / (float)numChannels;
		current44kHz -= chan->trigger44kHzTime;
		float remaining = ( length - current44kHz ) / 44100.0f;
		if ( remaining <= 0.0f ) {
			remaining = 0.02f;
		}
		session->subtitles[slot].endTime = com_frameTime + (int)( remaining * 1000.0f );
		session->subtitles[slot].unknown00 = listenerId;
	} else {
		session->subtitles[slot].endTime = 0;
		session->subtitles[slot].unknown00 = 0;
		subtitleActive[ch] = false;
	}
}

/*
===================
vxSoundEmitter::FadeSoundFrom

HUMANHEAD: fades from the channel's shader volume, starting after a delay.
Written from the Mac binary; parameter names UNVERIFIED.
===================
*/
void vxSoundEmitter::FadeSoundFrom( const s_channelType channel, float startDelay, float to, float over ) {
	if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
		common->Printf( "FadeSoundFrom(%i,%i,%f,%f,%f )\n", index, channel, startDelay, to, over );
	}
	if ( !soundWorld ) {
		return;
	}

	int	delay44kHz = soundSystemLocal.MillisecondsToSamples( startDelay * 1000 );
	int	length44kHz = soundSystemLocal.MillisecondsToSamples( over * 1000 );

	int	start44kHz = soundSystemLocal.GetHardwareTime() + MIXBUFFER_SAMPLES;
	start44kHz += delay44kHz;

	for ( int i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		vxSoundChannel *chan = &channels[i];
		if ( !chan->triggerState ) {
			continue;
		}
		if ( channel != SCHANNEL_ANY && chan->triggerChannel != channel ) {
			continue;
		}
		chan->channelFade.fadeFrom = true;
		chan->channelFade.fadeStartVolume = chan->parms.volume;
		chan->channelFade.fadeStart44kHz = start44kHz;
		chan->channelFade.fadeEnd44kHz = start44kHz + length44kHz;
		chan->channelFade.fadeEndVolume = to;
	}
}



/*
===================
vxSoundEmitter::GetSoundParms

HUMANHEAD: parms of the first playing channel that matches; written from the Mac binary
===================
*/
soundShaderParms_t *vxSoundEmitter::GetSoundParms( idSoundShader *shader, const s_channelType channel ) {
	soundShaderParms_t *parms = NULL;

	if ( channel == SCHANNEL_ANY ) {
		return parms;
	}
	for ( int i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		vxSoundChannel *chan = &channels[i];
		if ( !chan->triggerState ) {
			continue;
		}
		if ( shader && chan->soundShader != shader ) {
			continue;
		}
		if ( chan->triggerChannel == channel ) {
			parms = &chan->parms;
			break;
		}
	}
	return parms;
}


/*
===================
vxSoundEmitter::CurrentlyPlaying
===================
*/
bool vxSoundEmitter::CurrentlyPlaying( void ) const {
	return playing;
}


/*
===================
vxSoundEmitter::Index
===================
*/
int	vxSoundEmitter::Index( void ) const {
	return index;
}

/*
===================
vxSoundEmitter::CurrentAmplitude

this is called from the main thread by the material shader system
to allow lights and surface flares to vary with the sound amplitude
===================
*/
float vxSoundEmitter::CurrentAmplitude( void ) {
	return CurrentAmplitude( SCHANNEL_ANY );	// HUMANHEAD: forwards to the per-channel version
}

/*
===================
vxSoundEmitter::CurrentAmplitude

HUMANHEAD: per channel; written from the Mac binary
===================
*/
float vxSoundEmitter::CurrentAmplitude( const s_channelType channel ) {
	// XENON: whatever channel is asked for, the first one's peak meter answers
	if ( channels[0].sourceVoice ) {
		return channels[0].meterData.fPeakLevels[0];
	}
	return 0.0f;
}

/*
===================
vxSoundEmitter::CurrentVoiceAmplitude

HUMANHEAD: as CurrentAmplitude, counting only voice sounds; written from the Mac binary
===================
*/
float vxSoundEmitter::CurrentVoiceAmplitude( const s_channelType channel ) {
	if ( channels[0].sourceVoice ) {
		return channels[0].meterData.fPeakLevels[0];
	}
	return 0.0f;
}

/*
===================
vxSoundEmitter::GetSlowChannel
===================
*/
idSlowChannel vxSoundEmitter::GetSlowChannel( const vxSoundChannel *chan ) {
	return slowChannels[chan - channels];
}

/*
===================
vxSoundEmitter::SetSlowChannel
===================
*/
void vxSoundEmitter::SetSlowChannel( const vxSoundChannel *chan, idSlowChannel slow ) {
	slowChannels[chan - channels] = slow;
}

/*
===================
vxSoundEmitter::ResetSlowChannel
===================
*/
void vxSoundEmitter::ResetSlowChannel( const vxSoundChannel *chan ) {
	int index = chan - channels;
	slowChannels[index].Reset();
}

/*
===================
idSlowChannel::Reset
===================
*/
void idSlowChannel::Reset() {
	memset( this, 0, sizeof( *this ) );

	this->chan = chan;

	curPosition.Set( 0 );
	newPosition.Set( 0 );

	curSampleOffset = -10000;
	newSampleOffset = -10000;

	triggerOffset = 0;
}

/*
===================
idSlowChannel::AttachSoundChannel
===================
*/
void idSlowChannel::AttachSoundChannel( const vxSoundChannel *chan ) {
	this->chan = chan;
}

/*
===================
idSlowChannel::GetSlowmoSpeed
===================
*/
float idSlowChannel::GetSlowmoSpeed() {
	vxSoundWorld *sw = static_cast<vxSoundWorld*>( soundSystemLocal.GetPlayingSoundWorld() );

	if ( sw ) {
		return sw->slowmoSpeed;
	} else {
		return 0;
	}
}

/*
===================
vxSoundEmitter::ShouldFlowThroughGamePortals

HUMANHEAD: written from the Mac binary
===================
*/
bool vxSoundEmitter::ShouldFlowThroughGamePortals() {
	for ( int i = 0; i < SOUND_MAX_CHANNELS; i++ ) {
		vxSoundChannel *chan = &channels[i];
		if ( chan->triggerState && chan->soundShader && ( chan->parms.soundShaderFlags & SSF_NOPORTALFLOW ) ) {
			return false;
		}
	}
	return true;
}

/*
===================
idSlowChannel::GenerateSlowChannel
===================
*/
void idSlowChannel::GenerateSlowChannel( FracTime& playPos, int sampleCount44k, float* finalBuffer ) {
	vxSoundWorld *sw = static_cast<vxSoundWorld*>( soundSystemLocal.GetPlayingSoundWorld() );
	float in[MIXBUFFER_SAMPLES+3], out[MIXBUFFER_SAMPLES+3], *src, *spline, slowmoSpeed;
	int i, neededSamples, orgTime, zeroedPos, count = 0;

	src = in + 2;
	spline = out + 2;

	if ( sw ) {
		slowmoSpeed = sw->slowmoSpeed;
	}
	else {
		slowmoSpeed = 1;
	}

	neededSamples = sampleCount44k * slowmoSpeed + 4;
	orgTime = playPos.time;

	// get the channel's samples
	chan->GatherChannelSamples( playPos.time * 2, neededSamples, src );
	for ( i = 0; i < neededSamples >> 1; i++ ) {
		spline[i] = src[i*2];
	}

	// interpolate channel
	zeroedPos = playPos.time;
	playPos.time = 0;

	for ( i = 0; i < sampleCount44k >> 1; i++, count += 2 ) {
		float val;
		val = spline[playPos.time];
		src[i] = val;
		playPos.Increment( slowmoSpeed );
	}

	// lowpass filter
	float *in_p = in + 2, *out_p = out + 2;
	int numSamples = sampleCount44k >> 1;

	lowpass.GetContinuitySamples( in_p[-1], in_p[-2], out_p[-1], out_p[-2] );
	lowpass.SetParms( slowmoSpeed * 15000, 1.2f );

	for ( int i = 0, count = 0; i < numSamples; i++, count += 2 ) {
		lowpass.ProcessSample( in_p + i, out_p + i );
		finalBuffer[count] = finalBuffer[count+1] = out[i];
	}

	lowpass.SetContinuitySamples( in_p[numSamples-2], in_p[numSamples-3], out_p[numSamples-2], out_p[numSamples-3] );

	playPos.time += zeroedPos;
}

/*
===================
idSlowChannel::GatherChannelSamples
===================
*/
void idSlowChannel::GatherChannelSamples( int sampleOffset44k, int sampleCount44k, float *dest ) {
	int state = 0;

	// setup chan
	active = true;
	newSampleOffset = sampleOffset44k >> 1;

	// set state
	if ( newSampleOffset < curSampleOffset ) {
		state = PLAYBACK_RESET;
	} else if ( newSampleOffset > curSampleOffset ) {
		state = PLAYBACK_ADVANCING;
	}

	if ( state == PLAYBACK_RESET ) {
		curPosition.Set( newSampleOffset );
	}

	// set current vars
	curSampleOffset = newSampleOffset;
	newPosition = curPosition;

	// do the slow processing
	GenerateSlowChannel( newPosition, sampleCount44k, dest );

	// finish off
	if ( state == PLAYBACK_ADVANCING )
		curPosition = newPosition;
}
