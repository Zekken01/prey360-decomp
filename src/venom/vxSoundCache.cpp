/*
===============================================================================

	Venom's vxSoundCache: id's idSoundCache (snd_cache.cpp) holding XMA files in physical memory,
	where XAudio reads them. Samples found under base/Stream are wave banks that play from the disc.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

// <vector> can not be read with idlib's macros
#undef strcmp
#undef strncmp
#include <vector>

#include "vxSound.h"
#include <CWavebankStream.h>

// 0xAB0D000D
#define SAMPLE_XALLOC_ATTRIBUTES	MAKE_XALLOC_ATTRIBUTES( 13, FALSE, FALSE, FALSE, 13, XALLOC_PHYSICAL_ALIGNMENT_2K, \
															XALLOC_MEMPROTECT_READWRITE, FALSE, XALLOC_MEMTYPE_PHYSICAL )

/*
===================
vxSoundCache::vxSoundCache()
===================
*/
vxSoundCache::vxSoundCache() {
	listCache.AssureSize( 1024, NULL );
	listCache.SetGranularity( 256 );
	insideLevelLoad = false;
}

/*
===================
vxSoundCache::~vxSoundCache()
===================
*/
vxSoundCache::~vxSoundCache() {
	listCache.DeleteContents( true );
}

/*
===================
vxSoundCache::GetObject

returns a single cached object pointer
===================
*/
const idSoundSample *vxSoundCache::GetObject( const int index ) const {
	if ( index < 0 || index > listCache.Num() ) {
		return NULL;
	}
	return listCache[index];
}

/*
===================
vxSoundCache::FindSound

Adds a sound object to the cache and returns a handle for it.
===================
*/
idSoundSample *vxSoundCache::FindSound( const idStr &filename, bool loadOnDemandOnly, bool stream, bool permanent ) {
	idStr fname;

	fname = filename;
	fname.BackSlashesToSlashes();
	fname.ToLower();

	declManager->MediaPrint( "%s\n", fname.c_str() );

	// check to see if object is already in cache
	for( int i = 0; i < listCache.Num(); i++ ) {
		idSoundSample *def = listCache[i];
		if ( def && def->name == fname ) {
			def->levelLoadReferenced = true;
			if ( def->purged && !loadOnDemandOnly ) {
				def->Load();
				def->permanent = permanent;
			}
			return def;
		}
	}

	// create a new entry
	idSoundSample *def = new idSoundSample;

	int shandle = listCache.FindNull();
	if ( shandle != -1 ) {
		listCache[shandle] = def;
	} else {
		shandle = listCache.Append( def );
	}

	def->streaming = stream;
	def->name = fname;
	def->levelLoadReferenced = true;
	def->onDemand = loadOnDemandOnly;
	def->purged = true;
	def->permanent = permanent;

	if ( !loadOnDemandOnly ) {
		// this may make it a default sound if it can't be loaded
		def->Load();
	}

	return def;
}

/*
===================
vxSoundCache::ReloadSounds

Completely nukes the current cache
===================
*/
void vxSoundCache::ReloadSounds( bool force ) {
	int i;

	for( i = 0; i < listCache.Num(); i++ ) {
		idSoundSample *def = listCache[i];
		if ( def ) {
			def->Reload( force );
		}
	}
}

/*
====================
vxSoundCache::BeginLevelLoad

Mark all file based images as currently unused,
but don't free anything.  Calls to ImageFromFile() will
either mark the image as used, or create a new image without
loading the actual data.
====================
*/
void vxSoundCache::BeginLevelLoad() {
	insideLevelLoad = true;

	for ( int i = 0 ; i < listCache.Num() ; i++ ) {
		idSoundSample *sample = listCache[ i ];
		if ( !sample ) {
			continue;
		}

		sample->PurgeSoundSample();
		sample->levelLoadReferenced = false;
	}
}

/*
====================
vxSoundCache::EndLevelLoad

Free all samples marked as unused
====================
*/
void vxSoundCache::EndLevelLoad( const char *mapString ) {	// HUMANHEAD: argument unused
	int	useCount, purgeCount;
	common->Printf( "----- vxSoundCache::EndLevelLoad -----\n" );

	insideLevelLoad = false;

	// purge the ones we don't need
	useCount = 0;
	purgeCount = 0;
	for ( int i = 0 ; i < listCache.Num() ; i++ ) {
		idSoundSample	*sample = listCache[ i ];
		if ( !sample ) {
			continue;
		}
		if ( sample->purged ) {
			continue;
		}
		if ( !sample->levelLoadReferenced || sample->defaultSound ) {
			purgeCount += sample->objectMemSize;
			sample->PurgeSoundSample();
		} else {
			useCount += sample->objectMemSize;
		}
	}

	common->Printf( "%5ik referenced\n", useCount / 1024 );
	common->Printf( "%5ik purged\n", purgeCount / 1024 );
	common->Printf( "----------------------------------------\n" );
}

/*
===================
vxSoundCache::PrintMemInfo
===================
*/
void vxSoundCache::PrintMemInfo( MemInfo_t *mi ) {
}

/*
==========================================================================

idSoundSample

==========================================================================
*/

/*
===================
idSoundSample::idSoundSample
===================
*/
idSoundSample::idSoundSample() {
	memset( &objectInfo, 0, sizeof(waveformatex_t) );
	objectSize = 0;
	objectMemSize = 0;
	nonCacheData = NULL;
	amplitudeData = NULL;
	defaultSound = false;
	onDemand = false;
	purged = false;
	levelLoadReferenced = false;
	stream = NULL;
	permanent = false;
}

/*
===================
idSoundSample::~idSoundSample
===================
*/
idSoundSample::~idSoundSample() {
	PurgeSoundSample();
}

/*
===================
idSoundSample::LengthIn44kHzSamples
===================
*/
int idSoundSample::LengthIn44kHzSamples( void ) const {
	// objectSize is samples
	if ( objectInfo.nSamplesPerSec == 11025 ) {
		return objectSize << 2;
	} else if ( objectInfo.nSamplesPerSec == 22050 ) {
		return objectSize << 1;
	} else {
		return objectSize << 0;
	}
}

/*
===================
idSoundSample::MakeDefault

XENON: silence, where id's plays a tone
===================
*/
void idSoundSample::MakeDefault( void ) {
	int		i;

	defaultSound = true;

	memset( &objectInfo, 0, sizeof( objectInfo ) );

	objectInfo.nChannels = 1;
	objectInfo.wBitsPerSample = 16;
	objectInfo.nSamplesPerSec = 44100;

	objectSize = MIXBUFFER_SAMPLES * 2;
	objectMemSize = objectSize * sizeof( short );

	nonCacheData = (byte *)XMemAlloc( objectMemSize, SAMPLE_XALLOC_ATTRIBUTES );

	short *ncd = (short *)nonCacheData;

	for ( i = 0; i < MIXBUFFER_SAMPLES; i ++ ) {
		ncd[i*2+0] = 0;
		ncd[i*2+1] = 0;
	}
}

/*
===================
idSoundSample::GetNewTimeStamp
===================
*/
ID_TIME_T idSoundSample::GetNewTimeStamp( void ) const {
	ID_TIME_T timestamp;

	idStr xmaName = name;
	xmaName.SetFileExtension( ".xma" );
	fileSystem->ReadFile( xmaName, NULL, &timestamp );
	return timestamp;
}

/*
===================
idSoundSample::Load

Loads based on name, possibly doing a MakeDefault if necessary
===================
*/
void idSoundSample::Load( void ) {
	defaultSound = false;
	purged = false;

	if ( streaming ) {
		idStr path = "D:\\base\\Stream\\";
		path += name;

		stream = new CWavebankStream;
		stream->Open( path );

		XAUDIOSOURCEFORMAT format;
		DWORD duration;
		stream->GetFormat( 0, &format );
		objectInfo.nChannels = format.NumStreams;		// XENON: the stream count, as in retail
		objectInfo.nSamplesPerSec = format.Stream[0].SampleRate;
		stream->GetDuration( 0, &duration );
		objectSize = format.NumStreams * duration;
		return;
	}

	timestamp = GetNewTimeStamp();

	if ( timestamp == FILE_NOT_FOUND_TIMESTAMP ) {
		common->Warning( "Couldn't load sound '%s' using default", name.c_str() );
		MakeDefault();
		return;
	}

	// load it
	idWaveFile	fh;
	waveformatex_t info;

	if ( fh.Open( name, &info ) == -1 ) {
		common->Warning( "Couldn't load sound '%s' using default", name.c_str() );
		MakeDefault();
		return;
	}

	if ( info.nChannels != 1 && info.nChannels != 2 ) {
		common->Warning( "idSoundSample: %s has %i channels, using default", name.c_str(), info.nChannels );
		fh.Close();
		MakeDefault();
		return;
	}

	if ( info.wBitsPerSample != 16 ) {
		common->Warning( "idSoundSample: %s is %dbits, expected 16bits using default", name.c_str(), info.wBitsPerSample );
		fh.Close();
		MakeDefault();
		return;
	}

	if ( info.nSamplesPerSec != 44100 && info.nSamplesPerSec != 22050 && info.nSamplesPerSec != 11025 ) {
		common->Warning( "vxSoundCache: %s is %dHz, expected 11025, 22050 or 44100 Hz. Using default", name.c_str(), info.nSamplesPerSec );
		fh.Close();
		MakeDefault();
		return;
	}

	objectInfo = info;
	objectSize = fh.GetOutputSize();
	objectMemSize = fh.GetMemorySize();
	memcpy( &xmaFormat, &fh.xmaFormat, sizeof( xmaFormat ) );

	nonCacheData = (byte *)XMemAlloc( objectMemSize, SAMPLE_XALLOC_ATTRIBUTES );
	fh.Read( nonCacheData, objectMemSize, NULL );

	fh.Close();
}

/*
===================
idSoundSample::PurgeSoundSample
===================
*/
void idSoundSample::PurgeSoundSample() {
	if ( permanent ) {
		return;
	}

	purged = true;

	if ( objectInfo.seekTable ) {
		Mem_Free( objectInfo.seekTable );
		objectInfo.seekTable = NULL;
	}

	if ( amplitudeData ) {
		amplitudeData = NULL;
	}

	if ( nonCacheData ) {
		XMemFree( nonCacheData, SAMPLE_XALLOC_ATTRIBUTES );
		nonCacheData = NULL;
	}

	if ( stream ) {
		delete stream;
		stream = NULL;
	}
}

/*
===================
idSoundSample::Reload
===================
*/
void idSoundSample::Reload( bool force ) {
	if ( !force && !streaming ) {
		ID_TIME_T newTimestamp;

		// check the timestamp
		newTimestamp = GetNewTimeStamp();

		if ( newTimestamp == FILE_NOT_FOUND_TIMESTAMP ) {
			if ( !defaultSound ) {
				common->Warning( "Couldn't load sound '%s' using default", name.c_str() );
				MakeDefault();
			}
			return;
		}

		if ( newTimestamp == timestamp ) {
			return;	// don't need to reload it
		}
	}

	common->Printf( "reloading %s\n", name.c_str() );
	PurgeSoundSample();
	Load();
}
