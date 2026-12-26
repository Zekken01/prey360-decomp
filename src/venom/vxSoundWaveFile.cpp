/*
===============================================================================

	Venom's idWaveFile: id's snd_wavefile.cpp reading XMA files instead of ogg.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxSound.h"

//-----------------------------------------------------------------------------
// Name: idWaveFile::idWaveFile()
// Desc: Constructs the class.  Call Open() to open a wave file for reading.  
//       Then call Read() as needed.  Calling the destructor or Close() 
//       will close the file.  
//-----------------------------------------------------------------------------
idWaveFile::idWaveFile( void ) {
	memset( &mpwfx, 0, sizeof( waveformatextensible_t ) );
	mhmmio		= NULL;
	mdwSize		= 0;
	mseekBase	= 0;
	mbIsReadingFromMemory = false;
	mpbData		= NULL;
	ogg			= NULL;
	isOgg		= false;
	isXma		= false;
}

//-----------------------------------------------------------------------------
// Name: idWaveFile::~idWaveFile()
// Desc: Destructs the class
//-----------------------------------------------------------------------------
idWaveFile::~idWaveFile( void ) {
	Close();

	if ( mbIsReadingFromMemory && mpbData ) {
		Mem_Free( mpbData );
	}

	memset( &mpwfx, 0, sizeof( waveformatextensible_t ) );
}

//-----------------------------------------------------------------------------
// Name: idWaveFile::Open()
// Desc: Opens a wave file for reading
//-----------------------------------------------------------------------------
int idWaveFile::Open( const char* strFileName, waveformatex_t* pwfx ) {

	mbIsReadingFromMemory = false;

	mpbData     = NULL;
	mpbDataCur  = mpbData;

	if( strFileName == NULL ) {
		return -1;
	}

	idStr name = strFileName;

	name.SetFileExtension( ".xma" );
	if ( fileSystem->ReadFile( name, NULL, NULL ) != -1 ) {
		return OpenXMA( name, pwfx );
	}

	memset( &mpwfx, 0, sizeof( waveformatextensible_t ) );

	mhmmio = fileSystem->OpenFileRead( strFileName );
	if ( !mhmmio ) {
		// XENON: the ogg fallback for builds still looks for the file, but nothing opens it
		if ( com_makingBuild.GetBool() ) {
			name.SetFileExtension( ".ogg" );
			fileSystem->ReadFile( name, NULL, NULL );
		}
		mdwSize = 0;
		return -1;
	}
	if ( mhmmio->Length() <= 0 ) {
		mhmmio = NULL;
		return -1;
	}
	if ( ReadMMIO() != 0 ) {
		// ReadMMIO will fail if its an not a wave file
		Close();
		return -1;
	}

	mfileTime = mhmmio->Timestamp();

	if ( ResetFile() != 0 ) {
		Close();
		return -1;
	}

	// After the reset, the size of the wav file is mck.cksize so store it now
	mdwSize = mck.cksize / sizeof( short );
	mMemSize = mck.cksize;

	if ( mck.cksize != 0xffffffff ) {
		if ( pwfx ) {
			memcpy( pwfx, (waveformatex_t *)&mpwfx, sizeof(waveformatex_t));
		}
		return 0;
	}
	return -1;
}

//-----------------------------------------------------------------------------
// Name: idWaveFile::OpenXMA()
// Desc: XENON: opens an XMA file, a RIFF file with an XMAWAVEFORMAT 'fmt ' chunk.
//       A .sdat file next to it holds its exact length.
//-----------------------------------------------------------------------------
int idWaveFile::OpenXMA( const char* strFileName, waveformatex_t* pwfx ) {
	memset( &mpwfx, 0, sizeof( waveformatextensible_t ) );

	mhmmio = fileSystem->OpenFileRead( strFileName );
	if ( !mhmmio ) {
		mdwSize = 0;
		return -1;
	}
	if ( mhmmio->Length() <= 0 ) {
		mhmmio = NULL;
		return -1;
	}
	if ( ReadMMIOXMA() != 0 ) {
		Close();
		return -1;
	}

	mfileTime = mhmmio->Timestamp();

	if ( ResetFile() != 0 ) {
		Close();
		return -1;
	}

	// estimate the length from the bit rate
	mdwSize = (float)mck.cksize / (float)xmaFormat.XmaStreams[0].PsuedoBytesPerSec
				* (float)xmaFormat.XmaStreams[0].SampleRate * (float)mpwfx.Format.nChannels;

	idStr name = strFileName;
	name.SetFileExtension( ".sdat" );
	idFile *f = fileSystem->OpenFileRead( name );
	if ( f ) {
		int numSamples;
		f->ReadInt( numSamples );
		fileSystem->CloseFile( f );
		mdwSize = mpwfx.Format.nChannels * numSamples;
	}

	mMemSize = mck.cksize;

	if ( mck.cksize != 0xffffffff ) {
		if ( pwfx ) {
			memcpy( pwfx, (waveformatex_t *)&mpwfx, sizeof(waveformatex_t));
		}
		return 0;
	}
	return -1;
}

//-----------------------------------------------------------------------------
// Name: idWaveFile::ReadMMIOXMA()
// Desc: XENON: ReadMMIO() for an XMA file. Also loads the seek table.
//-----------------------------------------------------------------------------
ID_INLINE void SwapLong( int &value ) {
	value = LittleLong( value );
}

int idWaveFile::ReadMMIOXMA( void ) {
	mminfo_t		ckIn;           // chunk info. for general use.

	memset( &mpwfx, 0, sizeof( waveformatextensible_t ) );

	mhmmio->Read( &mckRiff, 12 );
	mckRiff.ckid = LittleLong( mckRiff.ckid );
	mckRiff.cksize = LittleLong( mckRiff.cksize );
	mckRiff.fccType = LittleLong( mckRiff.fccType );
	mckRiff.dwDataOffset = 12;

	// Check to make sure this is a valid wave file
	if( (mckRiff.ckid != fourcc_riff) || (mckRiff.fccType != mmioFOURCC('W', 'A', 'V', 'E') ) ) {
		return -1;
	}

	// Search the input file for for the 'fmt ' chunk.
	ckIn.dwDataOffset = 12;
	do {
		if (8 != mhmmio->Read( &ckIn, 8 ) ) {
			return -1;
		}
		ckIn.ckid = LittleLong( ckIn.ckid );
		ckIn.cksize = LittleLong( ckIn.cksize );
		ckIn.dwDataOffset += ckIn.cksize-8;
	} while (ckIn.ckid != mmioFOURCC('f', 'm', 't', ' '));

	if( ckIn.cksize < sizeof( XMAWAVEFORMAT ) ) {
		return -1;
	}
	if( mhmmio->Read( &xmaFormat, sizeof( XMAWAVEFORMAT ) ) != sizeof( XMAWAVEFORMAT ) ) {
		return -1;
	}

	xmaFormat.FormatTag = LittleShort( xmaFormat.FormatTag );
	xmaFormat.BitsPerSample = LittleShort( xmaFormat.BitsPerSample );
	xmaFormat.EncodeOptions = LittleShort( xmaFormat.EncodeOptions );
	xmaFormat.LargestSkip = LittleShort( xmaFormat.LargestSkip );
	xmaFormat.NumStreams = LittleShort( xmaFormat.NumStreams );
	xmaFormat.XmaStreams[0].PsuedoBytesPerSec = LittleLong( xmaFormat.XmaStreams[0].PsuedoBytesPerSec );
	xmaFormat.XmaStreams[0].SampleRate = LittleLong( xmaFormat.XmaStreams[0].SampleRate );
	xmaFormat.XmaStreams[0].LoopStart = LittleLong( xmaFormat.XmaStreams[0].LoopStart );
	xmaFormat.XmaStreams[0].LoopEnd = LittleLong( xmaFormat.XmaStreams[0].LoopEnd );
	xmaFormat.XmaStreams[0].ChannelMask = LittleShort( xmaFormat.XmaStreams[0].ChannelMask );

	isXma = true;
	mpwfx.Format.nAvgBytesPerSec = xmaFormat.XmaStreams[0].PsuedoBytesPerSec;
	mpwfx.Format.wFormatTag = WAVE_FORMAT_TAG_XMA;
	mpwfx.Format.cbSize = 0;
	mpwfx.Format.wBitsPerSample = xmaFormat.BitsPerSample;
	mpwfx.Format.nChannels = xmaFormat.XmaStreams[0].Channels;
	mpwfx.Format.nSamplesPerSec = xmaFormat.XmaStreams[0].SampleRate;
	mpwfx.Samples.wReserved = 0;
	mpwfx.dwChannelMask = xmaFormat.XmaStreams[0].ChannelMask;

	// find the seek table
	int bytesRead;
	ckIn.ckid = 0;
	do {
		byte ioin;
		bytesRead = mhmmio->Read( &ioin, 1 );
		if ( !bytesRead ) {
			break;
		}
		ckIn.ckid = (ckIn.ckid>>8) | (ioin<<24);
	} while (ckIn.ckid != mmioFOURCC('s', 'e', 'e', 'k'));

	if ( bytesRead ) {
		mhmmio->Read( &ckIn.cksize, 4 );
		ckIn.cksize = LittleLong( ckIn.cksize );
		mpwfx.Format.seekTable = (int *)Mem_Alloc( ckIn.cksize );
		mhmmio->Read( mpwfx.Format.seekTable, ckIn.cksize );
		SwapLong( mpwfx.Format.seekTable[0] );
		int &numEntries = mpwfx.Format.seekTable[1];
		SwapLong( numEntries );
		int offset = 8;
		for ( int i = 0; i < numEntries; i++ ) {
			SwapLong( *(int *)( (byte *)mpwfx.Format.seekTable + offset ) );
			offset += 4;
		}
	} else {
		mpwfx.Format.seekTable = NULL;
	}
	return 0;
}

//-----------------------------------------------------------------------------
// Name: idWaveFile::ReadMMIO()
// Desc: Support function for reading from a multimedia I/O stream.
//       mhmmio must be valid before calling.  This function uses it to
//       update mckRiff, and mpwfx. 
//-----------------------------------------------------------------------------
int idWaveFile::ReadMMIO( void ) {
	mminfo_t		ckIn;           // chunk info. for general use.
	pcmwaveformat_t pcmWaveFormat;  // Temp PCM structure to load in.       

	memset( &mpwfx, 0, sizeof( waveformatextensible_t ) );

	mhmmio->Read( &mckRiff, 12 );
	assert( !isOgg );
	mckRiff.ckid = LittleLong( mckRiff.ckid );
	mckRiff.cksize = LittleLong( mckRiff.cksize );
	mckRiff.fccType = LittleLong( mckRiff.fccType );
	mckRiff.dwDataOffset = 12;

	// Check to make sure this is a valid wave file
	if( (mckRiff.ckid != fourcc_riff) || (mckRiff.fccType != mmioFOURCC('W', 'A', 'V', 'E') ) ) {
		return -1;
	}

	// Search the input file for for the 'fmt ' chunk.
	ckIn.dwDataOffset = 12;
	do {
		if (8 != mhmmio->Read( &ckIn, 8 ) ) {
			return -1;
		}
		assert( !isOgg );
		ckIn.ckid = LittleLong( ckIn.ckid );
		ckIn.cksize = LittleLong( ckIn.cksize );
		ckIn.dwDataOffset += ckIn.cksize-8;
	} while (ckIn.ckid != mmioFOURCC('f', 'm', 't', ' '));

	// Expect the 'fmt' chunk to be at least as large as <PCMWAVEFORMAT>;
	// if there are extra parameters at the end, we'll ignore them
	if( ckIn.cksize < sizeof(pcmwaveformat_t) ) {
		return -1;
	}

	// Read the 'fmt ' chunk into <pcmWaveFormat>.
	if( mhmmio->Read( &pcmWaveFormat, sizeof(pcmWaveFormat) ) != sizeof(pcmWaveFormat) ) {
		return -1;
	}
	assert( !isOgg );
	pcmWaveFormat.wf.wFormatTag = LittleShort( pcmWaveFormat.wf.wFormatTag );
	pcmWaveFormat.wf.nChannels = LittleShort( pcmWaveFormat.wf.nChannels );
	pcmWaveFormat.wf.nSamplesPerSec = LittleLong( pcmWaveFormat.wf.nSamplesPerSec );
	pcmWaveFormat.wf.nAvgBytesPerSec = LittleLong( pcmWaveFormat.wf.nAvgBytesPerSec );
	pcmWaveFormat.wf.nBlockAlign = LittleShort( pcmWaveFormat.wf.nBlockAlign );
	pcmWaveFormat.wBitsPerSample = LittleShort( pcmWaveFormat.wBitsPerSample );

	// Copy the bytes from the pcm structure to the waveformatex_t structure
	memcpy( &mpwfx, &pcmWaveFormat, sizeof(pcmWaveFormat) );

	// Allocate the waveformatex_t, but if its not pcm format, read the next
	// word, and thats how many extra bytes to allocate.
	if( pcmWaveFormat.wf.wFormatTag == WAVE_FORMAT_TAG_PCM ) {
		mpwfx.Format.cbSize = 0;
	} else {
		return -1;	// we don't handle these (32 bit wavefiles, etc)
	}

	return 0;
}

//-----------------------------------------------------------------------------
// Name: idWaveFile::ResetFile()
// Desc: Resets the internal mck pointer so reading starts from the 
//       beginning of the file again 
//-----------------------------------------------------------------------------
int idWaveFile::ResetFile( void ) {
	if( mbIsReadingFromMemory ) {
		mpbDataCur = mpbData;
	} else  {
		if( mhmmio == NULL ) {
			return -1;
		}

		// Seek to the data
		if( -1 == mhmmio->Seek( mckRiff.dwDataOffset + sizeof(fourcc), FS_SEEK_SET ) ) {
			return -1;
		}

		// Search the input file for for the 'fmt ' chunk.
		mck.ckid = 0;
		do {
			byte ioin;
			if ( !mhmmio->Read( &ioin, 1 ) ) {
				return -1;
			}
			mck.ckid = (mck.ckid>>8) | (ioin<<24);
		} while (mck.ckid != mmioFOURCC('d', 'a', 't', 'a'));
		
		mhmmio->Read( &mck.cksize, 4 );
		assert( !isOgg );
		mck.cksize = LittleLong( mck.cksize );
		mseekBase = mhmmio->Tell();
	}
	
	return 0;
}

//-----------------------------------------------------------------------------
// Name: idWaveFile::Read()
// Desc: Reads section of data from a wave file into pBuffer and returns 
//       how much read in pdwSizeRead, reading not more than dwSizeToRead.
//       This uses mck to determine where to start reading from.  So 
//       subsequent calls will be continue where the last left off unless 
//       Reset() is called.
//-----------------------------------------------------------------------------
int idWaveFile::Read( byte* pBuffer, int dwSizeToRead, int *pdwSizeRead ) {

	if ( mbIsReadingFromMemory ) {

		if( mpbDataCur == NULL ) {
			return -1;
		}
		if( (byte*)(mpbDataCur + dwSizeToRead) > (byte*)(mpbData + mulDataSize) ) {
			dwSizeToRead = mulDataSize - (int)(mpbDataCur - mpbData);
		}
 		SIMDProcessor->Memcpy( pBuffer, mpbDataCur, dwSizeToRead );
		mpbDataCur += dwSizeToRead;

		if ( pdwSizeRead != NULL ) {
			*pdwSizeRead = dwSizeToRead;
		}

		return dwSizeToRead;

	} else {

		if( mhmmio == NULL ) {
			return -1;
		}
		if( pBuffer == NULL ) {
			return -1;
		}
		
		dwSizeToRead = mhmmio->Read( pBuffer, dwSizeToRead );
		// XMA data is already big endian
		if ( !isXma ) {
			LittleRevBytes( pBuffer, 2, dwSizeToRead / 2 );
		}

		if ( pdwSizeRead != NULL ) {
			*pdwSizeRead = dwSizeToRead;
		}

		return dwSizeToRead;
	}
}

//-----------------------------------------------------------------------------
// Name: idWaveFile::Close()
// Desc: Closes the wave file 
//-----------------------------------------------------------------------------
int idWaveFile::Close( void ) {
	if( mhmmio != NULL ) {
		fileSystem->CloseFile( mhmmio );
		mhmmio = NULL;
	}
	return 0;
}

