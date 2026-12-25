/*
===============================================================================

	Venom's vxSoundWorld: id's idSoundWorldLocal (snd_world.cpp) without demos, environmental
	reverb and the software mixer. AddChannelContribution sets the speaker volumes of the
	channel's XAudio voice instead of mixing its samples.

===============================================================================
*/

#include <vector>					// before idlib's strcmp macros
#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxSound.h"
#include <CWavebankStream.h>

/*
===============
vxSoundChannel::Pause
===============
*/
ID_INLINE void vxSoundChannel::Pause( void ) {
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
ID_INLINE void vxSoundChannel::Resume( void ) {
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
==================
vxSoundWorld::Init
==================
*/
void vxSoundWorld::Init( idRenderWorld *renderWorld ) {
	rw = renderWorld;

	listenerAxis.Identity();
	listenerPos.Zero();
	listenerPrivateId = 0;
	listenerQU.Zero();
	listenerArea = 0;
	listenerAreaName = "Undefined";
	listenerEnvironmentID = -2;

	gameMsec = 0;
	game44kHz = 0;
	pause44kHz = -1;
	lastAVI44kHz = 0;

	for ( int i = 0; i < SOUND_MAX_CLASSES; i++ ) {
		soundClassFade[i].Clear();
	}

	// fill in the 0 index spot
	vxSoundEmitter *placeHolder = new vxSoundEmitter;
	emitters.Append( placeHolder );

	fpa[0] = fpa[1] = fpa[2] = fpa[3] = fpa[4] = fpa[5] = NULL;

	aviDemoPath = "";
	aviDemoName = "";

	localSound = NULL;

	slowmoActive		= false;
	slowmoSpeed			= 0;
	enviroSuitActive	= false;
	spiritWalkActive	= false;

	areaLocations.Clear();
	unknown364.Empty();
}

/*
===============
vxSoundWorld::vxSoundWorld
===============
*/
vxSoundWorld::vxSoundWorld() {
}

/*
===============
vxSoundWorld::~vxSoundWorld
===============
*/
vxSoundWorld::~vxSoundWorld() {
	Shutdown();
}

/*
===============
vxSoundWorld::Shutdown

  this is called from the main thread
===============
*/
void vxSoundWorld::Shutdown() {
	int i;

	if ( soundSystemLocal.currentSoundWorld == this ) {
		soundSystemLocal.currentSoundWorld = NULL;
	}

	AVIClose();

	for ( i = 0; i < emitters.Num(); i++ ) {
		if ( emitters[i] ) {
			delete emitters[i];
			emitters[i] = NULL;
		}
	}
	localSound = NULL;
}

/*
===================
vxSoundWorld::ClearAllSoundEmitters
===================
*/
void vxSoundWorld::ClearAllSoundEmitters() {
	int i;

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );

	AVIClose();

	for ( i = 0; i < emitters.Num(); i++ ) {
		vxSoundEmitter *sound = emitters[i];
		sound->Clear();
	}
	localSound = NULL;

	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}

/*
===================
vxSoundWorld::AllocLocalSoundEmitter
===================
*/
vxSoundEmitter *vxSoundWorld::AllocLocalSoundEmitter() {
	int i, index;
	vxSoundEmitter *def = NULL;

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );

	index = -1;

	// never use the 0 index spot

	for ( i = 1; i < emitters.Num(); i++ ) {
		def = emitters[i];

		// check for a completed and freed spot
		if ( def->removeStatus >= REMOVE_STATUS_SAMPLEFINISHED ) {
			index = i;
			if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
				common->Printf( "sound: recycling sound def %d\n", i );
			}
			break;
		}
	}

	if ( index == -1 ) {
		// append a brand new one
		def = new vxSoundEmitter;

		index = emitters.Append( def );
		if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
			common->Printf( "sound: appended new sound def %d\n", index );
		}
	}

	def->Clear();
	def->index = index;
	def->removeStatus = REMOVE_STATUS_ALIVE;
	def->soundWorld = this;

	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );

	return def;
}

/*
===================
vxSoundWorld::AllocSoundEmitter

  this is called from the main thread
===================
*/
idSoundEmitter *vxSoundWorld::AllocSoundEmitter() {
	vxSoundEmitter *emitter = AllocLocalSoundEmitter();

	if ( vxSoundSystem::s_showStartSound.GetInteger() ) {
		common->Printf( "AllocSoundEmitter = %i\n", emitter->index );
	}

	return emitter;
}

/*
===================
vxSoundWorld::CurrentShakeAmplitudeForPosition

  this is called from the main thread
===================
*/
float vxSoundWorld::CurrentShakeAmplitudeForPosition( const int time, const idVec3 &listererPosition ) {
	float amp = 0.0f;
	int localTime;

	if ( vxSoundSystem::s_constantAmplitude.GetFloat() >= 0.0f ) {
		return 0.0f;
	}

	localTime = soundSystemLocal.GetHardwareTime();

	for ( int i = 1; i < emitters.Num(); i++ ) {
		vxSoundEmitter *sound = emitters[i];
		if ( !sound->hasShakes ) {
			continue;
		}
		amp += FindAmplitude( sound, localTime, &listererPosition, SCHANNEL_ANY, true, false );
	}
	return amp;
}

/*
===================
vxSoundWorld::MixLoop

Sum all sound contributions into finalMixBuffer, an unclamped float buffer holding
all output channels.  MIXBUFFER_SAMPLES samples will be created, with each sample consisting
of 2 or 6 floats depending on numSpeakers.

  this is normally called from the sound thread, but also from the main thread
  for AVIdemo writing
===================
*/
void vxSoundWorld::MixLoop( int current44kHz, int numSpeakers, float *finalMixBuffer ) {
	int i, j;
	vxSoundEmitter *sound;

	unknown364.Empty();

	// if noclip flying outside the world, leave silence
	if ( listenerArea == -1 ) {
		for ( i = 1; i < emitters.Num(); i++ ) {
		}
		return;
	}

	// debugging option to mute all but a single soundEmitter
	if ( vxSoundSystem::s_singleEmitter.GetInteger() > 0 && vxSoundSystem::s_singleEmitter.GetInteger() < emitters.Num() ) {
		sound = emitters[vxSoundSystem::s_singleEmitter.GetInteger()];

		if ( sound && sound->playing ) {
			// run through all the channels
			for ( j = 0; j < SOUND_MAX_CHANNELS; j++ ) {
				vxSoundChannel *chan = &sound->channels[j];

				// see if we have a sound triggered on this channel
				if ( !chan->triggerState ) {
					chan->Stop();
					continue;
				}

				AddChannelContribution( sound, chan, current44kHz, numSpeakers, finalMixBuffer );
			}
		}
		return;
	}

	for ( i = 1; i < emitters.Num(); i++ ) {
		sound = emitters[i];

		if ( !sound ) {
			continue;
		}
		// if no channels are active, do nothing
		if ( !sound->playing ) {
			continue;
		}
		// run through all the channels
		for ( j = 0; j < SOUND_MAX_CHANNELS; j++ ) {
			vxSoundChannel *chan = &sound->channels[j];

			chan->Update();

			// see if we have a sound triggered on this channel
			if ( !chan->triggerState ) {
				chan->Stop();
				continue;
			}

			AddChannelContribution( sound, chan, current44kHz, numSpeakers, finalMixBuffer );
		}
	}
}

/*
===================
vxSoundWorld::AVIOpen

	this is called by the main thread
===================
*/
void vxSoundWorld::AVIOpen( const char *path, const char *name ) {
	aviDemoPath = path;
	aviDemoName = name;

	lastAVI44kHz = game44kHz - game44kHz % MIXBUFFER_SAMPLES;

	if ( soundSystemLocal.snd_audio_hw->GetNumberOfSpeakers() == 6 ) {
		fpa[0] = fileSystem->OpenFileWrite( aviDemoPath + "channel_51_left.raw" );
		fpa[1] = fileSystem->OpenFileWrite( aviDemoPath + "channel_51_right.raw" );
		fpa[2] = fileSystem->OpenFileWrite( aviDemoPath + "channel_51_center.raw" );
		fpa[3] = fileSystem->OpenFileWrite( aviDemoPath + "channel_51_lfe.raw" );
		fpa[4] = fileSystem->OpenFileWrite( aviDemoPath + "channel_51_backleft.raw" );
		fpa[5] = fileSystem->OpenFileWrite( aviDemoPath + "channel_51_backright.raw" );
	} else {
		fpa[0] = fileSystem->OpenFileWrite( aviDemoPath + "channel_left.raw" );
		fpa[1] = fileSystem->OpenFileWrite( aviDemoPath + "channel_right.raw" );
	}

	soundSystemLocal.SetMute( true );
}

/*
===================
vxSoundWorld::AVIUpdate

this is called by the main thread
writes one block of sound samples if enough time has passed
This can be used to write wave files even if no sound hardware exists
===================
*/
void vxSoundWorld::AVIUpdate() {
	int numSpeakers;

	if ( game44kHz - lastAVI44kHz < MIXBUFFER_SAMPLES ) {
		return;
	}

	if ( !soundSystemLocal.snd_audio_hw ) {
		numSpeakers = 2;
	} else {
		numSpeakers = soundSystemLocal.snd_audio_hw->GetNumberOfSpeakers();
	}

	float	mix[MIXBUFFER_SAMPLES*6+16];
	float	*mix_p = (float *)((( int)mix + 15 ) & ~15);

	SIMDProcessor->Memset( mix_p, 0, MIXBUFFER_SAMPLES*sizeof(float)*numSpeakers );

	MixLoop( lastAVI44kHz, numSpeakers, mix_p );

	for ( int i = 0; i < numSpeakers; i++ ) {
		short outD[MIXBUFFER_SAMPLES];

		for ( int j = 0; j < MIXBUFFER_SAMPLES; j++ ) {
			float s = mix_p[ j*numSpeakers + i];
			if ( s < -32768.0f ) {
				outD[j] = -32768;
			} else if ( s > 32767.0f ) {
				outD[j] = 32767;
			} else {
				outD[j] = idMath::FtoiFast( s );
			}
		}
		// write to file
		fpa[i]->Write( outD, MIXBUFFER_SAMPLES*sizeof(short) );
	}

	lastAVI44kHz += MIXBUFFER_SAMPLES;

	return;
}

/*
===================
vxSoundWorld::AVIClose
===================
*/
void vxSoundWorld::AVIClose( void ) {
	int i;

	if ( !fpa[0] ) {
		return;
	}

	// make sure the final block is written
	game44kHz += MIXBUFFER_SAMPLES;
	AVIUpdate();
	game44kHz -= MIXBUFFER_SAMPLES;

	for ( i = 0; i < 6; i++ ) {
		if ( fpa[i] != NULL ) {
			fileSystem->CloseFile( fpa[i] );
			fpa[i] = NULL;
		}
	}
	if ( soundSystemLocal.snd_audio_hw->GetNumberOfSpeakers() == 2 ) {
		// convert it to a wave file
		idFile *rL, *lL, *wO;
		idStr	name;

		name = aviDemoPath + aviDemoName + ".wav";
		wO = fileSystem->OpenFileWrite( name );
		if ( !wO ) {
			common->Error( "Couldn't write %s", name.c_str() );
		}

		name = aviDemoPath + "channel_right.raw";
		rL = fileSystem->OpenFileRead( name );
		if ( !rL ) {
			common->Error( "Couldn't open %s", name.c_str() );
		}

		name = aviDemoPath + "channel_left.raw";
		lL = fileSystem->OpenFileRead( name );
		if ( !lL ) {
			common->Error( "Couldn't open %s", name.c_str() );
		}

		int numSamples = rL->Length()/2;
		mminfo_t	info;
		pcmwaveformat_t format;

		info.ckid = fourcc_riff;
		info.fccType = mmioFOURCC( 'W', 'A', 'V', 'E' );
		info.cksize = (rL->Length()*2) - 8 + 4 + 16 + 8 + 8;
		info.dwDataOffset = 12;

		wO->Write( &info, 12 );

		info.ckid = mmioFOURCC( 'f', 'm', 't', ' ' );
		info.cksize = 16;

		wO->Write( &info, 8 );

		format.wBitsPerSample = 16;
		format.wf.nAvgBytesPerSec = 44100*4;		// sample rate * block align
		format.wf.nChannels = 2;
		format.wf.nSamplesPerSec = 44100;
		format.wf.wFormatTag = WAVE_FORMAT_TAG_PCM;
		format.wf.nBlockAlign = 4;					// channels * bits/sample / 8

		wO->Write( &format, 16 );

		info.ckid = mmioFOURCC( 'd', 'a', 't', 'a' );
		info.cksize = rL->Length() * 2;

		wO->Write( &info, 8 );

		short s0, s1;
		for ( i = 0; i < numSamples; i++ ) {
			lL->Read( &s0, 2 );
			rL->Read( &s1, 2 );
			wO->Write( &s0, 2 );
			wO->Write( &s1, 2 );
		}

		fileSystem->CloseFile( wO );
		fileSystem->CloseFile( lL );
		fileSystem->CloseFile( rL );

		fileSystem->RemoveFile( aviDemoPath + "channel_right.raw" );
		fileSystem->RemoveFile( aviDemoPath + "channel_left.raw" );
	}

	soundSystemLocal.SetMute( false );
}

/*
===================
vxSoundWorld::ResolveOrigin

Find out of the sound is completely occluded by a closed door portal, or
the virtual sound origin position at the portal closest to the listener.
  this is called by the main thread

dist is the distance from the orignial sound origin to the current portal that enters soundArea
def->distance is the distance we are trying to reduce.

If there is no path through open portals from the sound to the listener, def->distance will remain
set at maxDistance
===================
*/
static const int MAX_PORTAL_TRACE_DEPTH = 10;

void vxSoundWorld::ResolveOrigin( const int stackDepth, const soundPortalTrace_t *prevStack, const int soundArea, const float dist, int occlusions, const idVec3& soundOrigin, vxSoundEmitter *def ) {

	if ( dist >= def->distance ) {
		// we can't possibly hear the sound through this chain of portals
		return;
	}

	if ( soundArea == listenerArea ) {
		float	fullDist = dist + (soundOrigin - listenerQU).LengthFast();
		if ( fullDist < def->distance ) {
			def->distance = fullDist;
			def->spatializedOrigin = soundOrigin;
			def->unknown90 = occlusions;
		}
		return;
	}

	if ( stackDepth == MAX_PORTAL_TRACE_DEPTH ) {
		// don't spend too much time doing these calculations in big maps
		return;
	}

	if ( soundArea < 0 || soundArea >= rw->NumAreas() ) {
		def->distance = dist + ( soundOrigin - listenerQU ).LengthFast();
		def->spatializedOrigin = soundOrigin;
		def->unknown90 = occlusions;
		return;
	}

	soundPortalTrace_t newStack;
	newStack.portalArea = soundArea;
	newStack.prevStack = prevStack;

	int numPortals = rw->NumSoundPortalsInArea( soundArea );
	for( int p = 0; p < numPortals; p++ ) {
		exitPortal_t re = rw->GetSoundPortal( soundArea, p );

		if ( re.blockingBits & PS_BLOCK_SOUND ) {
			continue;
		}
		float	occlusionDistance = 0;

		// air blocking windows will block sound like closed doors
		if ( (re.blockingBits & ( PS_BLOCK_VIEW | PS_BLOCK_AIR ) ) ) {
			occlusionDistance = vxSoundSystem::s_doorDistanceAdd.GetFloat();
			occlusions++;
		}

		// what area are we about to go look at
		int otherArea = re.areas[0];
		if ( re.areas[0] == soundArea ) {
			otherArea = re.areas[1];
		}

		// if this area is already in our portal chain, don't bother looking into it
		const soundPortalTrace_t *prev;
		for ( prev = prevStack ; prev ; prev = prev->prevStack ) {
			if ( prev->portalArea == otherArea ) {
				break;
			}
		}
		if ( prev ) {
			continue;
		}

		idVec3	source;

		if ( rw->IsGamePortal( re.portalHandle ) ) {
			if ( !def->ShouldFlowThroughGamePortals() ) {
				continue;
			}
			occlusionDistance += vxSoundSystem::s_doorDistanceAdd.GetFloat();
			occlusions++;
			idVec3 portalSrc = rw->GetGamePortalSrc( re.portalHandle );
			idVec3 portalDst = rw->GetGamePortalDst( re.portalHandle );
			idVec3 ptlen = portalSrc - soundOrigin;
			float ptlenLength = ptlen.LengthFast();
			ResolveOrigin( stackDepth+1, &newStack, otherArea, dist+ptlenLength+occlusionDistance, occlusions, portalDst, def );
			continue;
		}

		// pick a point on the portal to serve as our virtual sound origin
		idPlane	pl;
		re.w->GetPlane( pl );

		float	scale;
		idVec3	dir = listenerQU - soundOrigin;
		if ( !pl.RayIntersection( soundOrigin, dir, scale ) ) {
			source = re.w->GetCenter();
		} else {
			source = soundOrigin + scale * dir;

			// if this point isn't inside the portal edges, slide it in
			for ( int i = 0 ; i < re.w->GetNumPoints() ; i++ ) {
				int j = ( i + 1 ) % re.w->GetNumPoints();
				idVec3	edgeDir = (*(re.w))[j].ToVec3() - (*(re.w))[i].ToVec3();
				idVec3	edgeNormal;

				edgeNormal.Cross( pl.Normal(), edgeDir );

				idVec3	fromVert = source - (*(re.w))[j].ToVec3();

				float	d = edgeNormal * fromVert;
				if ( d > 0 ) {
					// move it in
					float div = edgeNormal.Normalize();
					d /= div;

					source -= d * edgeNormal;
				}
			}
		}

		idVec3 tlen = source - soundOrigin;
		float tlenLength = tlen.LengthFast();

		ResolveOrigin( stackDepth+1, &newStack, otherArea, dist+tlenLength+occlusionDistance, occlusions, source, def );
	}
}

/*
===================
vxSoundWorld::PlaceListener

  this is called by the main thread
===================
*/
void vxSoundWorld::PlaceListener( const idVec3& origin, const idMat3& axis,
									const int listenerId, const int gameTime, const idStr& areaName  ) {

	int current44kHzTime;

	if ( listenerId == -1 ) {
		for ( int i = 1; i < emitters.Num(); i++ ) {
			vxSoundEmitter *def = emitters[i];

			if ( def->removeStatus < REMOVE_STATUS_SAMPLEFINISHED ) {
				def->playing = false;
				def->removeStatus = REMOVE_STATUS_SAMPLEFINISHED;
			}
		}
		return;
	}

	if ( !soundSystemLocal.isInitialized ) {
		return;
	}

	if ( pause44kHz >= 0 ) {
		return;
	}

	current44kHzTime = soundSystemLocal.GetHardwareTime();

	// we usually expect gameTime to be increasing by 16 or 32 msec, but when
	// a cinematic is fast-forward skipped through, it can jump by a significant
	// amount, while the hardware 44kHz position will not have changed accordingly,
	// which would make sounds (like long character speaches) continue from the
	// old time.  Fix this by killing all non-looping sounds
	if ( gameMsec > 0 && gameTime > gameMsec + 500 ) {
		OffsetSoundTime( - ( gameTime - gameMsec ) * 0.001f * 44100.0f );
	}

	gameMsec = gameTime;
	if ( fpa[0] ) {
		// exactly 30 fps so the wave file can be used for exact video frames
		game44kHz = idMath::FtoiFast( gameMsec * ( ( 1000.0f / 60.0f ) / 16.0f ) * 0.001f * 44100.0f );
	} else {
		// the normal 16 msec / frame
		game44kHz = idMath::FtoiFast( gameMsec * 0.001f * 44100.0f );
	}

	listenerPrivateId = listenerId;

	listenerQU = origin;							// Doom units
	listenerPos = origin * DOOM_TO_METERS;			// meters
	listenerAxis = axis;
	listenerAreaName = areaName;
	listenerAreaName.ToLower();

	if ( rw ) {
		listenerArea = rw->PointInArea( listenerQU );	// where are we?
	} else {
		listenerArea = 0;
	}

	if ( listenerArea < 0 ) {
		return;
	}

	ForegroundUpdate( current44kHzTime );
}

/*
==================
vxSoundWorld::ForegroundUpdate
==================
*/
void vxSoundWorld::ForegroundUpdate( int current44kHzTime ) {
	int j, k;
	vxSoundEmitter	*def;

	if ( !soundSystemLocal.isInitialized ) {
		return;
	}

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );

	// if we are recording an AVI demo, don't use hardware time
	if ( fpa[0] ) {
		current44kHzTime = lastAVI44kHz;
	}

	//
	// check to see if each sound is visible or not
	// speed up by checking maxdistance to origin
	// although the sound may still need to play if it has
	// just become occluded so it can ramp down to 0
	//
	rw->PrecalculateValidSoundAreas( listenerQU, listenerArea );

	for ( j = 1; j < emitters.Num(); j++ ) {
		def = emitters[j];

		if ( def->removeStatus >= REMOVE_STATUS_SAMPLEFINISHED ) {
			continue;
		}

		// see if our last channel just finished
		def->CheckForCompletion( current44kHzTime );

		if ( !def->playing ) {
			continue;
		}

		// update virtual origin / distance, etc
		def->Spatialize( listenerPos, listenerArea, rw );

		// per-sound debug options
		if ( vxSoundSystem::s_drawSounds.GetInteger() && rw ) {
			if ( def->distance < def->maxDistance || vxSoundSystem::s_drawSounds.GetInteger() > 1 ) {
				idBounds ref;
				ref.Clear();
				ref.AddPoint( idVec3( -10, -10, -10 ) );
				ref.AddPoint( idVec3(  10,  10,  10 ) );
				float vis = (1.0f - (def->distance / def->maxDistance));

				// draw a box
				rw->DebugBounds( idVec4( vis, 0.25f, vis, vis ), ref, def->origin );

				// draw an arrow to the audible position, possible a portal center
				if ( def->origin != def->spatializedOrigin ) {
					rw->DebugArrow( colorRed, def->origin, def->spatializedOrigin, 4 );
				}

				// draw the index
				idVec3	textPos = def->origin;
				textPos[2] -= 8;
				rw->DrawText( va("%i", def->index), textPos, 0.1f, idVec4(1,0,0,1), listenerAxis );
				textPos[2] += 8;

				textPos[2] -= 16;
				int area = rw->PointInArea( def->origin );
				rw->DrawText( va("area:\t%i", area), textPos, 0.1f, idVec4(1,0,0,1), listenerAxis );
				textPos[2] += 16;

				// run through all the channels
				for ( k = 0; k < SOUND_MAX_CHANNELS ; k++ ) {
					vxSoundChannel	*chan = &def->channels[k];

					// see if we have a sound triggered on this channel
					if ( !chan->triggerState ) {
						continue;
					}

					char	text[1024];
					float	min = chan->parms.minDistance;
					float	max = chan->parms.maxDistance;
					const char	*defaulted = chan->leadinSample->defaultSound ? "(DEFAULTED)" : "";
					sprintf( text, "%s (%i/%i %i/%i)%s", chan->soundShader->GetName(), (int)def->distance,
						(int)def->realDistance, (int)min, (int)max, defaulted );
					rw->DrawText( text, textPos, 0.1f, idVec4(1,0,0,1), listenerAxis );
					textPos[2] += 8;
				}
			}
		}
	}

	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );

	//
	// the sound meter
	//
	if ( vxSoundSystem::s_showLevelMeter.GetInteger() ) {
		const idMaterial *gui = declManager->FindMaterial( "guis/assets/soundmeter/audiobg", false );
		if ( gui ) {
			const shaderStage_t *foo = gui->GetStage(0);
			if ( !foo->texture.cinematic ) {
				((shaderStage_t *)foo)->texture.cinematic = new idSndWindow;
			}
		}
	}

	//
	// optionally dump out the generated sound
	//
	if ( fpa[0] ) {
		AVIUpdate();
	}
}

/*
===================
vxSoundWorld::OffsetSoundTime
===================
*/
void vxSoundWorld::OffsetSoundTime( int offset44kHz ) {
	int i, j;

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );

	for ( i = 0; i < emitters.Num(); i++ ) {
		if ( emitters[i] == NULL ) {
			continue;
		}
		for ( j = 0; j < SOUND_MAX_CHANNELS; j++ ) {
			vxSoundChannel *chan = &emitters[i]->channels[ j ];

			if ( !chan->triggerState ) {
				continue;
			}

			chan->trigger44kHzTime += offset44kHz;
		}
	}

	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}

/*
===================
vxSoundWorld::WriteToSaveGame
===================
*/
void vxSoundWorld::WriteToSaveGame( idFile *savefile ) {
	int i, j, num, currentSoundTime;
	const char *name;

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );

	// the game soundworld is always paused at this point, save that time down
	if ( pause44kHz > 0 ) {
		currentSoundTime = pause44kHz;
	} else {
		currentSoundTime = soundSystemLocal.GetHardwareTime();
	}

	// write listener data
	savefile->WriteVec3(listenerQU);
	savefile->WriteMat3(listenerAxis);
	savefile->WriteInt(listenerPrivateId);
	savefile->WriteInt(gameMsec);
	savefile->WriteInt(game44kHz);
	savefile->WriteInt(currentSoundTime);

	num = emitters.Num();
	savefile->WriteInt(num);

	for ( i = 1; i < emitters.Num(); i++ ) {
		vxSoundEmitter *def = emitters[i];

		if ( def->removeStatus != REMOVE_STATUS_ALIVE ) {
			int skip = -1;
			savefile->Write( &skip, sizeof( skip ) );
			continue;
		}

		savefile->WriteInt(i);

		// Write the emitter data
		savefile->WriteVec3( def->origin );
		savefile->WriteInt( def->listenerId );
		WriteToSaveGameSoundShaderParams( savefile, &def->parms );
		savefile->WriteFloat( def->amplitude );
		savefile->WriteInt( def->ampTime );
		for (int k = 0; k < SOUND_MAX_CHANNELS; k++)
			WriteToSaveGameSoundChannel( savefile, &def->channels[k] );
		savefile->WriteFloat( def->distance );
		savefile->WriteBool( def->hasShakes );
		savefile->WriteInt( def->lastValidPortalArea );
		savefile->WriteFloat( def->maxDistance );
		savefile->WriteBool( def->playing );
		savefile->WriteFloat( def->realDistance );
		savefile->WriteInt( def->removeStatus );
		savefile->WriteVec3( def->spatializedOrigin );

		// write the channel data
		for( j = 0; j < SOUND_MAX_CHANNELS; j++ ) {
			vxSoundChannel *chan = &def->channels[ j ];

			// Write out any sound commands for this def
			if ( chan->triggerState && chan->soundShader && chan->leadinSample ) {

				savefile->WriteInt( j );

				// write the pointers out separately
				name = chan->soundShader->GetName();
				savefile->WriteString( name );

				name = chan->leadinSample->name;
				savefile->WriteString( name );
			}
		}

		// End active channels with -1
		int end = -1;
		savefile->WriteInt( end );
	}

	savefile->Write( &slowmoActive, sizeof( slowmoActive ) );
	savefile->Write( &slowmoSpeed, sizeof( slowmoSpeed ) );
	savefile->Write( &enviroSuitActive, sizeof( enviroSuitActive ) );
	savefile->Write( &spiritWalkActive, sizeof( spiritWalkActive ) );

	savefile->WriteInt( areaLocations.Num() );
	for ( i = 0; i < areaLocations.Num(); i++ ) {
		savefile->WriteString( areaLocations[i] );
	}

	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}

/*
===================
vxSoundWorld::WriteToSaveGameSoundShaderParams
===================
*/
void vxSoundWorld::WriteToSaveGameSoundShaderParams( idFile *saveGame, soundShaderParms_t *params ) {
	saveGame->WriteFloat(params->minDistance);
	saveGame->WriteFloat(params->maxDistance);
	saveGame->WriteFloat(params->volume);
	saveGame->WriteFloat(params->shakes);
	saveGame->WriteInt(params->soundShaderFlags);
	saveGame->WriteInt(params->soundClass);
	saveGame->WriteInt(params->subIndex);
	saveGame->WriteInt(params->profanityIndex);
	saveGame->WriteFloat(params->profanityDelay);
	saveGame->WriteFloat(params->profanityDuration);
}

/*
===================
vxSoundWorld::WriteToSaveGameSoundChannel
===================
*/
void vxSoundWorld::WriteToSaveGameSoundChannel( idFile *saveGame, vxSoundChannel *ch ) {
	saveGame->WriteBool( ch->triggerState );
	saveGame->WriteUnsignedChar( 0 );
	saveGame->WriteUnsignedChar( 0 );
	saveGame->WriteUnsignedChar( 0 );
	saveGame->WriteInt( ch->trigger44kHzTime );
	saveGame->WriteInt( ch->triggerGame44kHzTime );
	WriteToSaveGameSoundShaderParams( saveGame, &ch->parms );
	saveGame->WriteInt( (int)ch->leadinSample );
	saveGame->WriteInt( ch->triggerChannel );
	saveGame->WriteInt( (int)ch->soundShader );
	saveGame->WriteFloat(ch->diversity );
	saveGame->WriteFloat(ch->lastVolume );
	for (int m = 0; m < 6; m++)
		saveGame->WriteFloat( ch->lastV[m] );
	saveGame->WriteInt( ch->channelFade.fadeStart44kHz );
	saveGame->WriteInt( ch->channelFade.fadeEnd44kHz );
	saveGame->WriteFloat( ch->channelFade.fadeStartVolume );
	saveGame->WriteFloat( ch->channelFade.fadeEndVolume );
	saveGame->WriteBool( ch->channelFade.fadeFrom );
}

/*
===================
vxSoundWorld::ReadFromSaveGame
===================
*/
void vxSoundWorld::ReadFromSaveGame( idFile *savefile ) {
	int i, num, handle, listenerId, gameTime, channel;
	int savedSoundTime, currentSoundTime, soundTimeOffset;
	vxSoundEmitter *def;

	idVec3 origin;
	idMat3 axis;
	idStr soundShader;
	idStr location;

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );

	ClearAllSoundEmitters();

	savefile->ReadVec3( origin );
	savefile->ReadMat3( axis );
	savefile->ReadInt( listenerId );
	savefile->ReadInt( gameTime );
	savefile->ReadInt( game44kHz );
	savefile->ReadInt( savedSoundTime );

	// we will adjust the sound starting times from those saved with the demo
	if ( soundSystemLocal.snd_audio_hw ) {
		currentSoundTime = soundSystemLocal.CurrentSoundTime;
	} else {
		currentSoundTime = idMath::FtoiFast( (float)Sys_Milliseconds() * 176.4f );	// GetCurrent44kHzTime, which retail expands only here
	}
	soundTimeOffset = currentSoundTime - savedSoundTime;

	// at the end of the level load we unpause the sound world and adjust the sound starting times once more
	pause44kHz = currentSoundTime;

	// place listener
	PlaceListener( origin, axis, listenerId, gameTime, "Undefined" );

	// make sure there are enough
	// slots to read the saveGame in.  We don't shrink the list
	// if there are extras.
	savefile->ReadInt( num );

	while( emitters.Num() < num ) {
		def = new vxSoundEmitter;
		def->index = emitters.Append( def );
		def->soundWorld = this;
	}

	// read in the state
	for ( i = 1; i < num; i++ ) {

		savefile->ReadInt( handle );
		if ( handle < 0 ) {
			continue;
		}
		if ( handle != i ) {
			common->Error( "vxSoundWorld::ReadFromSaveGame: index mismatch" );
		}
		def = emitters[i];

		def->removeStatus = REMOVE_STATUS_ALIVE;
		def->playing = true;		// may be reset by the first UpdateListener

		savefile->ReadVec3( def->origin );
		savefile->ReadInt( def->listenerId );
		ReadFromSaveGameSoundShaderParams( savefile, &def->parms );
		savefile->ReadFloat( def->amplitude );
		savefile->ReadInt( def->ampTime );
		for (int k = 0; k < SOUND_MAX_CHANNELS; k++)
			ReadFromSaveGameSoundChannel( savefile, &def->channels[k] );
		savefile->ReadFloat( def->distance );
		savefile->ReadBool( def->hasShakes );
		savefile->ReadInt( def->lastValidPortalArea );
		savefile->ReadFloat( def->maxDistance );
		savefile->ReadBool( def->playing );
		savefile->ReadFloat( def->realDistance );
		savefile->ReadInt( (int&)def->removeStatus );
		savefile->ReadVec3( def->spatializedOrigin );

		// read the individual channels
		savefile->ReadInt( channel );

		while ( channel >= 0 ) {
			if ( channel > SOUND_MAX_CHANNELS ) {
				common->Error( "vxSoundWorld::ReadFromSaveGame: channel > SOUND_MAX_CHANNELS" );
			}

			vxSoundChannel *chan = &def->channels[channel];

			savefile->ReadString( soundShader );
			chan->soundShader = declManager->FindSound( soundShader );
			const_cast<idSoundShader *>( chan->soundShader )->MarkPurgable( true );

			savefile->ReadString( soundShader );
			// load savegames with s_noSound 1
			if ( soundSystemLocal.soundCache ) {
				chan->leadinSample = soundSystemLocal.soundCache->FindSound( soundShader, false );
			} else {
				chan->leadinSample = NULL;
			}

			// adjust the hardware start time
			chan->trigger44kHzTime += soundTimeOffset;

			// make sure we start up the hardware voice if needed
			chan->triggered = chan->triggerState;
			if ( chan->triggered ) {
				chan->Start();
				if ( chan->sourceVoice ) {
					chan->sourceVoice->SetVolume( 0.0f );
				}
				chan->triggered = false;
			}

			// adjust the hardware fade time
			if ( chan->channelFade.fadeStart44kHz != 0 ) {
				chan->channelFade.fadeStart44kHz += soundTimeOffset;
				chan->channelFade.fadeEnd44kHz += soundTimeOffset;
			}

			// next command
			savefile->ReadInt( channel );
		}
	}

	savefile->Read( &slowmoActive, sizeof( slowmoActive ) );
	savefile->Read( &slowmoSpeed, sizeof( slowmoSpeed ) );
	savefile->Read( &enviroSuitActive, sizeof( enviroSuitActive ) );
	savefile->Read( &spiritWalkActive, sizeof( spiritWalkActive ) );

	areaLocations.Clear();
	savefile->ReadInt( num );
	for ( i = 0; i < num; i++ ) {
		savefile->ReadString( location );
		areaLocations.Append( location );
	}

	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );
}

/*
===================
vxSoundWorld::RegisterLocation
===================
*/
void vxSoundWorld::RegisterLocation( int area, const char *locationName ) {
	areaLocations.SetGranularity( 32 );
	areaLocations.AssureSize( area + 1 );
	areaLocations[area] = locationName;
}

/*
===================
vxSoundWorld::ReadFromSaveGameSoundShaderParams
===================
*/
void vxSoundWorld::ReadFromSaveGameSoundShaderParams( idFile *saveGame, soundShaderParms_t *params ) {
	saveGame->ReadFloat(params->minDistance);
	saveGame->ReadFloat(params->maxDistance);
	saveGame->ReadFloat(params->volume);
	saveGame->ReadFloat(params->shakes);
	saveGame->ReadInt(params->soundShaderFlags);
	saveGame->ReadInt(params->soundClass);
	saveGame->ReadInt(params->subIndex);
	saveGame->ReadInt(params->profanityIndex);
	saveGame->ReadFloat(params->profanityDelay);
	saveGame->ReadFloat(params->profanityDuration);
}

/*
===================
vxSoundWorld::ReadFromSaveGameSoundChannel
===================
*/
void vxSoundWorld::ReadFromSaveGameSoundChannel( idFile *saveGame, vxSoundChannel *ch ) {
	saveGame->ReadBool( ch->triggerState );
	char tmp;
	saveGame->ReadChar( tmp );
	saveGame->ReadChar( tmp );
	saveGame->ReadChar( tmp );
	saveGame->ReadInt( ch->trigger44kHzTime );
	saveGame->ReadInt( ch->triggerGame44kHzTime );
	ReadFromSaveGameSoundShaderParams( saveGame, &ch->parms );
	saveGame->ReadInt( (int&)ch->leadinSample );
	saveGame->ReadInt( ch->triggerChannel );
	saveGame->ReadInt( (int&)ch->soundShader );
	saveGame->ReadFloat(ch->diversity );
	saveGame->ReadFloat(ch->lastVolume );
	for (int m = 0; m < 6; m++)
		saveGame->ReadFloat( ch->lastV[m] );
	saveGame->ReadInt( ch->channelFade.fadeStart44kHz );
	saveGame->ReadInt( ch->channelFade.fadeEnd44kHz );
	saveGame->ReadFloat( ch->channelFade.fadeStartVolume );
	saveGame->ReadFloat( ch->channelFade.fadeEndVolume );
	saveGame->ReadBool( ch->channelFade.fadeFrom );
}

/*
===================
vxSoundWorld::EmitterForIndex
===================
*/
idSoundEmitter	*vxSoundWorld::EmitterForIndex( int index ) {
	if ( index == 0 ) {
		return NULL;
	}
	if ( index >= emitters.Num() ) {
		common->Error( "vxSoundWorld::EmitterForIndex: %i > %i", index, emitters.Num() );
	}
	return emitters[index];
}

/*
===============
vxSoundWorld::StopAllSounds

  this is called from the main thread
===============
*/
void vxSoundWorld::StopAllSounds() {

	Sys_EnterCriticalSection();

	for ( int i = 0; i < emitters.Num(); i++ ) {
		vxSoundEmitter * def = emitters[i];
		def->StopSound( SCHANNEL_ANY );
	}

	Sys_LeaveCriticalSection();
}

/*
===============
vxSoundWorld::Pause
===============
*/
void vxSoundWorld::Pause( void ) {
	if ( pause44kHz >= 0 ) {
		common->Warning( "vxSoundWorld::Pause: already paused" );
		return;
	}

	pause44kHz = soundSystemLocal.GetHardwareTime();

	for ( int i = 1; i < emitters.Num(); i++ ) {
		vxSoundEmitter *def = emitters[i];

		// if no channels are active, do nothing
		if ( !def || !def->playing ) {
			continue;
		}

		// run through all the channels
		for ( int j = 0; j < SOUND_MAX_CHANNELS; j++ ) {
			vxSoundChannel *chan = &def->channels[j];

			// see if we have a sound triggered on this channel
			if ( !chan->triggerState ) {
				continue;
			}

			chan->Pause();
		}
	}
}

/*
===============
vxSoundWorld::UnPause
===============
*/
void vxSoundWorld::UnPause( void ) {
	int offset44kHz;

	if ( pause44kHz < 0 ) {
		common->Warning( "vxSoundWorld::UnPause: not paused" );
		return;
	}

	offset44kHz = soundSystemLocal.GetHardwareTime() - pause44kHz;
	OffsetSoundTime( offset44kHz );

	pause44kHz = -1;

	for ( int i = 1; i < emitters.Num(); i++ ) {
		vxSoundEmitter *def = emitters[i];

		// if no channels are active, do nothing
		if ( !def || !def->playing ) {
			continue;
		}

		// run through all the channels
		for ( int j = 0; j < SOUND_MAX_CHANNELS; j++ ) {
			vxSoundChannel *chan = &def->channels[j];

			// see if we have a sound triggered on this channel
			if ( !chan->triggerState ) {
				continue;
			}

			chan->Resume();
		}
	}
}

/*
===============
vxSoundWorld::IsPaused
===============
*/
bool vxSoundWorld::IsPaused( void ) {
	return ( pause44kHz >= 0 );
}

/*
===============
vxSoundWorld::StopShaderDirectly
===============
*/
void vxSoundWorld::StopShaderDirectly() {
	if ( localSound ) {
		localSound->StopSound( SCHANNEL_ONE );
	}
}

/*
===============
vxSoundWorld::GetLocalRefSoundVolume
===============
*/
float vxSoundWorld::GetLocalRefSoundVolume() {
	if ( localSound == NULL ) {
		return -60.0f;
	}
	const soundShaderParms_t *parms = localSound->GetSoundParms( NULL, SCHANNEL_ONE );
	if ( parms == NULL ) {
		return -60.0f;
	}
	return parms->volume;
}

/*
===============
vxSoundWorld::SetLocalRefSoundVolume
===============
*/
void vxSoundWorld::SetLocalRefSoundVolume( float volume ) {
	hhSoundShaderParmsModifier modifier;

	if ( localSound ) {
		modifier.SetVolume( volume );
		localSound->ModifySound( NULL, SCHANNEL_ONE, modifier );
	}
}

/*
===============
vxSoundWorld::FadeLocalRefSound
===============
*/
void vxSoundWorld::FadeLocalRefSound( float to, float over ) {
	if ( localSound ) {
		localSound->FadeSound( SCHANNEL_ONE, to, over );
	}
}

/*
===============
vxSoundWorld::LocalRefSoundIsPlaying
===============
*/
bool vxSoundWorld::LocalRefSoundIsPlaying() {
	if ( localSound ) {
		return localSound->CurrentlyPlaying();
	}
	return false;
}

/*
===============
vxSoundWorld::PlayShaderDirectly

start a music track

  this is called from the main thread
===============
*/
void vxSoundWorld::PlayShaderDirectly( const char *shaderName, int channel ) {

	if ( localSound && channel == -1 ) {
		localSound->StopSound( SCHANNEL_ANY );
	} else if ( localSound ) {
		localSound->StopSound( channel );
	}

	if ( !shaderName || !shaderName[0] ) {
		return;
	}

	const idSoundShader *shader = declManager->FindSound( shaderName );
	if ( !shader ) {
		return;
	}

	if ( !localSound ) {
		localSound = AllocLocalSoundEmitter();
	}

	static idRandom	rnd;
	float	diversity = rnd.RandomFloat();

	localSound->StartSound( shader, ( channel == -1 ) ? SCHANNEL_ONE : channel , diversity, SSF_GLOBAL );

	// in case we are at the console without a game doing updates, force an update
	ForegroundUpdate( soundSystemLocal.GetHardwareTime() );
}

/*
===============
vxSoundWorld::CalcEars

Determine the volumes from each speaker for a given sound emitter
===============
*/
void vxSoundWorld::CalcEars( int numSpeakers, idVec3 spatializedOrigin, idVec3 listenerPos,
								 idMat3 listenerAxis, float ears[6], float spatialize ) {
	idVec3 svec = spatializedOrigin - listenerPos;
	idVec3 ovec;

	ovec[0] = svec * listenerAxis[0];
	ovec[1] = svec * listenerAxis[1];
	ovec[2] = svec * listenerAxis[2];

	ovec.Normalize();

	if ( numSpeakers == 6 ) {
		static idVec3	speakerVector[6] = {
			idVec3(  0.707f,  0.707f, 0.0f ),	// front left
			idVec3(  0.707f, -0.707f, 0.0f ),	// front right
			idVec3(  0.707f,  0.0f,   0.0f ),	// front center
			idVec3(  0.0f,    0.0f,   0.0f ),	// sub
			idVec3( -0.707f,  0.707f, 0.0f ),	// rear left
			idVec3( -0.707f, -0.707f, 0.0f )	// rear right
		};
		for ( int i = 0 ; i < 6 ; i++ ) {
			if ( i == 3 ) {
				ears[i] = vxSoundSystem::s_subFraction.GetFloat();		// subwoofer
				continue;
			}
			float dot = ovec * speakerVector[i];
			ears[i] = (vxSoundSystem::s_dotbias6.GetFloat() + dot) / ( 1.0f + vxSoundSystem::s_dotbias6.GetFloat() );
			if ( ears[i] < vxSoundSystem::s_minVolume6.GetFloat() ) {
				ears[i] = vxSoundSystem::s_minVolume6.GetFloat();
			}
		}
	} else {
		float dot = ovec.y;
		float dotBias = vxSoundSystem::s_dotbias2.GetFloat();

		// when we are inside the minDistance, start reducing the amount of spatialization
		// so NPC voices right in front of us aren't quieter that off to the side
		dotBias += ( vxSoundSystem::s_spatializationDecay.GetFloat() - dotBias ) * ( 1.0f - spatialize );

		ears[0] = (vxSoundSystem::s_dotbias2.GetFloat() + dot) / ( 1.0f + dotBias );
		ears[1] = (vxSoundSystem::s_dotbias2.GetFloat() - dot) / ( 1.0f + dotBias );

		if ( ears[0] < vxSoundSystem::s_minVolume2.GetFloat() ) {
			ears[0] = vxSoundSystem::s_minVolume2.GetFloat();
		}
		if ( ears[1] < vxSoundSystem::s_minVolume2.GetFloat() ) {
			ears[1] = vxSoundSystem::s_minVolume2.GetFloat();
		}

		ears[2] =
		ears[3] =
		ears[4] =
		ears[5] = 0.0f;
	}
}

/*
===============
vxSoundWorld::AddChannelContribution

Sets the speaker volumes of the channel's XAudio voice, starting it if it was just triggered.
===============
*/
void vxSoundWorld::AddChannelContribution( vxSoundEmitter *sound, vxSoundChannel *chan,
				   int current44kHz, int numSpeakers, float *finalMixBuffer ) {
	int j;
	float volume;

	//
	// get the sound definition and parameters from the entity
	//
	soundShaderParms_t *parms = &chan->parms;

	// assume we have a sound triggered on this channel
	assert( chan->triggerState );

	// fetch the actual wave file and see if it's valid
	idSoundSample *sample = chan->leadinSample;
	if ( sample == NULL ) {
		return;
	}

	// if you don't want to hear all the beeps from missing sounds
	if ( sample->defaultSound ) {
		return;
	}

	// get the actual shader
	const idSoundShader *shader = chan->soundShader;

	// this might happen if the foreground thread just deleted the sound emitter
	if ( !shader ) {
		return;
	}

	float maxd = parms->maxDistance;
	float mind = parms->minDistance;

	int  mask = shader->speakerMask;
	bool omni = ( parms->soundShaderFlags & SSF_OMNIDIRECTIONAL) != 0;
	bool global = ( parms->soundShaderFlags & SSF_GLOBAL ) != 0;
	bool noOcclusion = ( parms->soundShaderFlags & SSF_NO_OCCLUSION ) || !vxSoundSystem::s_useOcclusion.GetBool();

	if ( vxSoundSystem::s_slowAttenuate.GetBool() && slowmoActive && !chan->disallowSlow ) {
		maxd *= slowmoSpeed;
	}

	// stereo samples are always omni
	if ( sample->objectInfo.nChannels == 2 ) {
		omni = true;
	}

	// if the sound is playing from the current listener, it will not be spatialized at all
	if ( sound->listenerId == listenerPrivateId ) {
		global = true;
	}

	//
	// see if it's in range
	//

	// convert volumes from decibels to float scale

	// leadin volume scale for shattering lights
	// this isn't exactly correct, because the modified volume will get applied to
	// some initial chunk of the loop as well, because the volume is scaled for the
	// entire mix buffer
	if ( shader->leadinVolume && current44kHz - chan->trigger44kHzTime < sample->LengthIn44kHzSamples() ) {
		volume = soundSystemLocal.dB2Scale( shader->leadinVolume );
	} else {
		volume = soundSystemLocal.dB2Scale( parms->volume );
	}

	// global volume scale
	switch( parms->soundClass ) {
	case SOUNDCLASS_NORMAL:
	case SOUNDCLASS_SPIRITWALK:
		volume *= soundSystemLocal.dB2Scale( vxSoundSystem::s_volume.GetFloat() );
		break;
	case SOUNDCLASS_VOICEDUCKER:
	case SOUNDCLASS_VOICE:
		volume *= soundSystemLocal.dB2Scale( vxSoundSystem::s_speechvolume.GetFloat() );
		break;
	case SOUNDCLASS_MUSIC:
		volume *= vxSoundSystem::s_xmpVolumeMod.GetFloat();
		volume *= soundSystemLocal.dB2Scale( vxSoundSystem::s_musicvolume.GetFloat() );
		break;
	}

	// volume fading
	float	fadeDb = chan->channelFade.FadeDbAt44kHz( current44kHz );
	volume *= soundSystemLocal.dB2Scale( fadeDb );

	fadeDb = soundClassFade[parms->soundClass].FadeDbAt44kHz( current44kHz );
	volume *= soundSystemLocal.dB2Scale( fadeDb );

	//
	// if it's a global sound then
	// it's not affected by distance or occlusion
	//
	float	spatialize = 1;
	idVec3 spatializedOriginInMeters;
	if ( !global ) {
		float	dlen;

		if ( noOcclusion ) {
			// use the real origin and distance
			spatializedOriginInMeters = sound->origin * DOOM_TO_METERS;
			dlen = sound->realDistance;
		} else {
			// use the possibly portal-occluded origin and distance
			spatializedOriginInMeters = sound->spatializedOrigin * DOOM_TO_METERS;
			dlen = sound->distance;
		}

		// reduce volume based on distance
		if ( dlen >= maxd ) {
			volume = 0.0f;
		} else if ( dlen > mind ) {
			float frac = idMath::ClampFloat( 0.0f, 1.0f, 1.0f - ((dlen - mind) / (maxd - mind)));
			if ( vxSoundSystem::s_quadraticFalloff.GetBool() ) {
				frac *= frac;
			}
			volume *= frac;
		} else if ( mind > 0.0f ) {
			// we tweak the spatialization bias when you are inside the minDistance
			spatialize = dlen / mind;

			if ( parms->soundShaderFlags & SSF_OMNI_WHEN_CLOSE ) {
				omni = true;
			}
		}
	}

	//
	// if this is a private sound, set the volume to zero
	// unless we are the listenerId
	//
	if ( parms->soundShaderFlags & SSF_PRIVATE_SOUND ) {
		if ( sound->listenerId != listenerPrivateId ) {
			volume = 0;
		}
	}
	if ( parms->soundShaderFlags & SSF_ANTI_PRIVATE_SOUND ) {
		if ( sound->listenerId == listenerPrivateId ) {
			volume = 0;
		}
	}

	//
	// do we have anything to add?
	//
	if ( volume < SND_EPSILON && chan->lastVolume < SND_EPSILON ) {
		return;
	}
	chan->lastVolume = volume;

	//
	// fetch the sound from the cache as 44kHz, 16 bit samples
	//
	int offset = current44kHz - chan->trigger44kHzTime;
	float inputSamples[MIXBUFFER_SAMPLES*2+16];
	float *alignedInputSamples = (float *) ( ( ( (int)inputSamples ) + 15 ) & ~15 );

	if ( slowmoActive && !chan->disallowSlow ) {
		idSlowChannel slow = sound->GetSlowChannel( chan );

		slow.AttachSoundChannel( chan );

		if ( sample->objectInfo.nChannels != 2 ) {
			slow.GatherChannelSamples( offset, MIXBUFFER_SAMPLES, alignedInputSamples );
		}

		sound->SetSlowChannel( chan, slow );
	} else {
		sound->ResetSlowChannel( chan );
	}

	//
	// work out the left / right ear values
	//
	float	ears[6];
	if ( global || omni ) {
		// same for all speakers
		for ( int i = 0 ; i < 6 ; i++ ) {
			ears[i] = vxSoundSystem::s_globalFraction.GetFloat() * volume;
		}
		ears[3] = vxSoundSystem::s_subFraction.GetFloat() * volume;		// subwoofer

	} else {
		CalcEars( numSpeakers, spatializedOriginInMeters, listenerPos, listenerAxis, ears, spatialize );

		for ( int i = 0 ; i < 6 ; i++ ) {
			ears[i] *= volume;
		}
	}

	// if the mask is 0, it really means do every channel
	if ( !mask ) {
		mask = 255;
	}
	// cleared mask bits set the mix volume to zero
	for ( int i = 0 ; i < 6 ; i++ ) {
		if ( !(mask & ( 1 << i ) ) ) {
			ears[i] = 0;
		}
	}

	// if sounds are generally normalized, using a mixing volume over 1.0 will
	// almost always cause clipping noise.  If samples aren't normalized, there
	// is a good call to allow overvolumes
	if ( vxSoundSystem::s_clipVolumes.GetBool() && !( parms->soundShaderFlags & SSF_UNCLAMPED )  ) {
		for ( int i = 0 ; i < 6 ; i++ ) {
			if ( ears[i] > 1.0f ) {
				ears[i] = 1.0f;
			}
		}
	}

	// if this is the very first mixing block, set the lastV
	// to the current volume
	if ( current44kHz == chan->trigger44kHzTime ) {
		for ( j = 0 ; j < 6 ; j++ ) {
			chan->lastV[j] = ears[j];
		}
	}

	// XENON: from here on Venom's; the volumes go to the channel's voice
	if ( chan->triggered ) {
		chan->Start();
		chan->triggered = false;
	}

	XAUDIOCHANNELVOLUMEENTRY entries[6] = {
		{ 0, ears[0] },
		{ 1, ears[1] },
		{ 2, ears[2] },
		{ 3, ears[3] },
		{ 4, ears[4] },
		{ 5, ears[5] }
	};
	XAUDIOCHANNELVOLUME channelVolume = { 6, entries };
	XAUDIOVOICEOUTPUTVOLUMEENTRY outputEntry = { 0, &channelVolume };
	XAUDIOVOICEOUTPUTVOLUME outputVolume = { 1, &outputEntry };

	Sys_EnterCriticalSection( CRITICAL_SECTION_ONE );
	if ( chan->sourceVoice ) {
		chan->sourceVoice->SetVoiceOutputVolume( &outputVolume );
		chan->sourceVoice->SetVolume( 1.0f );
	} else if ( chan->stream ) {
		chan->stream->GetSourceVoice()->SetVoiceOutputVolume( &outputVolume );
		chan->stream->GetSourceVoice()->SetVolume( 1.0f );
	}

	for ( j = 0 ; j < 6 ; j++ ) {
		chan->lastV[j] = ears[j];
	}
	Sys_LeaveCriticalSection( CRITICAL_SECTION_ONE );

	soundSystemLocal.soundStats.activeSounds++;
}

/*
===============
vxSoundWorld::FindAmplitude

  this is called from the main thread

  if listenerPosition is NULL, this is being used for shader parameters,
  like flashing lights and glows based on sound level.  Otherwise, it is being used for
  the screen-shake on a player.

  XENON: the amplitude is the peak level XAudio last measured on the voice, not one worked out
  from the samples.
===============
*/
float vxSoundWorld::FindAmplitude( vxSoundEmitter *sound, const int localTime, const idVec3 *listenerPosition,
									   const s_channelType channel, bool shakesOnly, bool voiceOnly ) {
	int		i;
	soundShaderParms_t *parms;
	float	volume;
	float	dlen;
	float	amplitude = 0.0f;

	if ( !sound->playing ) {
		return 0;
	}

	if ( listenerPosition ) {
		// this doesn't do the portal spatialization
		idVec3 dist = sound->origin - *listenerPosition;
		dlen = dist.Length();
		dlen *= DOOM_TO_METERS;
	} else {
		dlen = 1;
	}

	for ( i = 0; i < SOUND_MAX_CHANNELS ; i++ ) {
		vxSoundChannel	*chan = &sound->channels[ i ];

		if ( !chan->triggerState ) {
			continue;
		}

		if ( channel != SCHANNEL_ANY && chan->triggerChannel != channel) {
			continue;
		}

		parms = &chan->parms;

		if ( voiceOnly && !( parms->soundShaderFlags & SSF_VOICEAMPLITUDE ) ) {
			continue;
		}

		float shakes = parms->shakes;

		// check for screen shakes
		if ( shakesOnly && shakes <= 0.0f ) {
			continue;
		}

		//
		// calculate volume
		//
		if ( !listenerPosition ) {
			// just look at the raw wav data for light shader evaluation
			volume = 1.0;
		} else {
			volume = parms->volume;
			volume = soundSystemLocal.dB2Scale( volume );
			if ( shakesOnly ) {
				volume *= shakes;
			}

			if ( listenerPosition && !( parms->soundShaderFlags & SSF_GLOBAL )  ) {
				// check for overrides
				float maxd = parms->maxDistance;
				float mind = parms->minDistance;

				if ( dlen >= maxd ) {
					volume = 0.0f;
				} else if ( dlen > mind ) {
					float frac = idMath::ClampFloat( 0, 1, 1.0f - ((dlen - mind) / (maxd - mind)));
					if ( vxSoundSystem::s_quadraticFalloff.GetBool() ) {
						frac *= frac;
					}
					volume *= frac;
				}
			}
		}

		if ( volume <= 0 ) {
			continue;
		}

		//
		// fetch the sound from the cache
		// this doesn't handle stereo samples correctly...
		//
		if ( !listenerPosition && chan->parms.soundShaderFlags & SSF_NO_FLICKER ) {
			// the NO_FLICKER option is to allow a light to still play a sound, but
			// not have it effect the intensity
			amplitude = ( amplitude + 1.0f ) * 0.5f;
		} else {
			amplitude = ( chan->meterData.fPeakLevels[0] * volume + amplitude ) * 0.5f;
		}
	}
	return amplitude;
}

/*
=================
vxSoundWorld::FadeSoundClasses

fade all sounds in the world with a given shader soundClass
to is in Db (sigh), over is in seconds
=================
*/
void	vxSoundWorld::FadeSoundClasses( const int soundClass, const float to, const float over ) {
	if ( soundClass < 0 || soundClass >= SOUND_MAX_CLASSES ) {
		common->Error( "vxSoundWorld::FadeSoundClasses: bad soundClass %i", soundClass );
	}

	idSoundFade	*fade = &soundClassFade[ soundClass ];

	int	length44kHz = soundSystemLocal.MillisecondsToSamples( over * 1000 );

	// if it is already fading to this volume at this rate, don't change it
	if ( fade->fadeEndVolume == to &&
		fade->fadeEnd44kHz - fade->fadeStart44kHz == length44kHz ) {
		return;
	}

	int	start44kHz;

	if ( fpa[0] ) {
		// if we are recording an AVI demo, don't use hardware time
		start44kHz = lastAVI44kHz + MIXBUFFER_SAMPLES;
	} else {
		start44kHz = soundSystemLocal.GetHardwareTime() + MIXBUFFER_SAMPLES;
	}

	// fade it
	fade->fadeStartVolume = fade->FadeDbAt44kHz( start44kHz );
	fade->fadeStart44kHz = start44kHz;
	fade->fadeEnd44kHz = start44kHz + length44kHz;
	fade->fadeEndVolume = to;
}

/*
===================
vxSoundWorld::ClearAreaLocations
===================
*/
void vxSoundWorld::ClearAreaLocations() {
	areaLocations.Clear();
}

/*
=================
vxSoundWorld::SetSlowmo
=================
*/
void vxSoundWorld::SetSlowmo( bool active ) {
	slowmoActive = active;
}

/*
=================
vxSoundWorld::SetSlowmoSpeed
=================
*/
void vxSoundWorld::SetSlowmoSpeed( float speed ) {
	slowmoSpeed = speed;
}

/*
=================
vxSoundWorld::SetEnviroSuit
=================
*/
void vxSoundWorld::SetEnviroSuit( bool active ) {
	enviroSuitActive = active;
}

/*
=================
vxSoundWorld::SetSpiritWalkEffect
=================
*/
void vxSoundWorld::SetSpiritWalkEffect( bool active ) {
	spiritWalkActive = active;
}

/*
=================
vxSoundWorld::SetVoiceDucker
=================
*/
void vxSoundWorld::SetVoiceDucker( bool active ) {
	float to, over;

	if ( active && vxSoundSystem::s_voiceDucking.GetBool() ) {
		over = vxSoundSystem::s_voiceDuckFadeTimeOut.GetFloat();
		to = vxSoundSystem::s_voiceDuckVolume.GetFloat();
	} else {
		over = vxSoundSystem::s_voiceDuckFadeTimeIn.GetFloat();
		to = 0.0f;
	}
	FadeSoundClasses( 0, to, over );
	FadeSoundClasses( 2, to, over );
}
