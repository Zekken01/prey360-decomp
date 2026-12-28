/*
===============================================================================

	Venom's Direct3D device object: small state functions. See vxRenderDevice.h.
	Function and member names are UNVERIFIED. Most of these address the global renderDevice in
	retail although they are written with `this`: the linker folds `this` to the global when
	every caller passes it as a plain address. A caller that also touches a member directly
	(renderDevice.width) does not, so code outside the class has to use the inline accessors.
	The loading screen threads and vxVideoTexture do touch the members, and what they call
	(ApplyTransforms, SetBuffer, Present...) keeps `this` in a register in retail.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxRenderDevice.h"
#include <xboxmath.h>
#include <xmedia.h>
#include "../renderer/tr_local.h"
#include "../framework/Session_local.h"
#include "../game/Game_local.h"	// XENON: retail's initialiser table has the game header's constants here
#include "../game/anim/Anim.h"
#include "vxLive.h"

/*
================
vxRenderDevice::BindVertexShader / BindPixelShader

Bind one of the material programs' shaders, skipping the call if it is bound already. SetVertexShader and
SetPixelShader do the same as functions. Retail has these inlined in draw_arb2.cpp and draw_common.cpp, but those
objects do not mention the D3D functions, and there is no copy of these two: so they are inline functions of this file.
================
*/
ID_INLINE void vxRenderDevice::BindVertexShader( int index ) {
	if ( backEndCache.vertexShader != renderDevice.vertexShaders[index] ) {
		renderDevice.device->SetVertexShader( renderDevice.vertexShaders[index] );
	}
	backEndCache.vertexShader = renderDevice.vertexShaders[index];
}

ID_INLINE void vxRenderDevice::BindPixelShader( int index ) {
	if ( backEndCache.pixelShader != renderDevice.pixelShaders[index] ) {
		renderDevice.device->SetPixelShader( renderDevice.pixelShaders[index] );
	}
	backEndCache.pixelShader = renderDevice.pixelShaders[index];
}


extern idAnimManager	animationLib;

extern idCVar		r_aspectRatio;

// XENON: the linker lays these out from the last to the first, so their order is retail's (0x82A3AC70 to 0x82A3B430)
vxBackEndCache_t	backEndCache;		// 0x82A3B3C0, right behind the timings
vxFrameStats_t	xenonFrameStats;	// Venom timings (see vxRenderDevice.h)
static char			pixelCountBuffer[256];	// 0x82A3B2A0
static D3DGAMMARAMP gammaRamp;		// 0x82A3ACA0
// the video being played. Names UNVERIFIED
CRITICAL_SECTION	deviceOwnershipLock;	// 0x82A3AC84: see AcquireThreadOwnership
IXAudioSourceVoice *	videoVoice;				// 0x82A3AC80
static bool			videoMuted;				// 0x82A3AC7C
DWORD				videoStartTime;			// 0x82A3AC78
DWORD					videoTicks;				// 0x82A3AC74
float				videoTime;				// 0x82A3AC70: seconds

bool				startupScreensActive = true;	// 0x8298C595
vxRenderSettings	renderSettings;		// 0x83C23E88


// XENON: Venom's renderer cvars. Their uses are not found yet
idCVar ven_fastDrawElements( "ven_fastDrawElements", "1", CVAR_RENDERER | CVAR_BOOL, "" );
idCVar ven_imageDimensionMask( "ven_imageDimensionMask", "0", CVAR_RENDERER | CVAR_INTEGER, "" );
idCVar ven_currentImage( "ven_currentImage", "", CVAR_RENDERER, "" );
idStr				xenonDrivePath( "d:\\" );	// 0x829C0CA0
vxRenderDevice		renderDevice;		// 0x83C24080

float vxUnused256[1] = { 256.0f };	// 0x8298F33C: nothing refers to it. Name UNKNOWN

float vxIdentityMatrix[16] = {
	1, 0, 0, 0,
	0, 1, 0, 0,
	0, 0, 1, 0,
	0, 0, 0, 1
};

#define RELEASE_D3D( x ) if ( x ) { x->Release(); } x = NULL;

/*
================
vxRenderDevice::CreateVertexDecls

idDrawVert, and a bare float4 position.
================
*/
static const D3DVERTEXELEMENT9 drawVertElements[] = {
	{ 0, 0x00, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
	{ 0, 0x0C, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
	{ 0, 0x14, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
	{ 0, 0x20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0 },
	{ 0, 0x2C, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0 },
	{ 0, 0x38, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
	{ 0, 0x3C, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 1 },
	D3DDECL_END()
};

static const D3DVERTEXELEMENT9 positionElements[] = {
	{ 0, 0x00, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
	D3DDECL_END()
};

// every render state. 0x8298F380
static D3DRENDERSTATETYPE allRenderStates[86] = {
	D3DRS_ZENABLE, D3DRS_ZFUNC, D3DRS_ZWRITEENABLE, D3DRS_FILLMODE,
	D3DRS_CULLMODE, D3DRS_ALPHABLENDENABLE, D3DRS_SEPARATEALPHABLENDENABLE, D3DRS_BLENDFACTOR,
	D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP, D3DRS_SRCBLENDALPHA,
	D3DRS_DESTBLENDALPHA, D3DRS_BLENDOPALPHA, D3DRS_ALPHATESTENABLE, D3DRS_ALPHAREF,
	D3DRS_ALPHAFUNC, D3DRS_STENCILENABLE, D3DRS_TWOSIDEDSTENCILMODE, D3DRS_STENCILFAIL,
	D3DRS_STENCILZFAIL, D3DRS_STENCILPASS, D3DRS_STENCILFUNC, D3DRS_STENCILREF,
	D3DRS_STENCILMASK, D3DRS_STENCILWRITEMASK, D3DRS_CCW_STENCILFAIL, D3DRS_CCW_STENCILZFAIL,
	D3DRS_CCW_STENCILPASS, D3DRS_CCW_STENCILFUNC, D3DRS_CCW_STENCILREF, D3DRS_CCW_STENCILMASK,
	D3DRS_CCW_STENCILWRITEMASK, D3DRS_CLIPPLANEENABLE, D3DRS_POINTSIZE, D3DRS_POINTSIZE_MIN,
	D3DRS_POINTSPRITEENABLE, D3DRS_POINTSIZE_MAX, D3DRS_MULTISAMPLEANTIALIAS, D3DRS_MULTISAMPLEMASK,
	D3DRS_SCISSORTESTENABLE, D3DRS_SLOPESCALEDEPTHBIAS, D3DRS_DEPTHBIAS, D3DRS_COLORWRITEENABLE,
	D3DRS_COLORWRITEENABLE1, D3DRS_COLORWRITEENABLE2, D3DRS_COLORWRITEENABLE3, D3DRS_TESSELLATIONMODE,
	D3DRS_MINTESSELLATIONLEVEL, D3DRS_MAXTESSELLATIONLEVEL, D3DRS_WRAP0, D3DRS_WRAP1,
	D3DRS_WRAP2, D3DRS_WRAP3, D3DRS_WRAP4, D3DRS_WRAP5,
	D3DRS_WRAP6, D3DRS_WRAP7, D3DRS_WRAP8, D3DRS_WRAP9,
	D3DRS_WRAP10, D3DRS_WRAP11, D3DRS_WRAP12, D3DRS_WRAP13,
	D3DRS_WRAP14, D3DRS_WRAP15, D3DRS_VIEWPORTENABLE, D3DRS_HIGHPRECISIONBLENDENABLE,
	D3DRS_HIGHPRECISIONBLENDENABLE1, D3DRS_HIGHPRECISIONBLENDENABLE2, D3DRS_HIGHPRECISIONBLENDENABLE3, D3DRS_HALFPIXELOFFSET,
	D3DRS_PRIMITIVERESETENABLE, D3DRS_PRIMITIVERESETINDEX, D3DRS_ALPHATOMASKENABLE, D3DRS_ALPHATOMASKOFFSETS,
	D3DRS_GUARDBAND_X, D3DRS_GUARDBAND_Y, D3DRS_DISCARDBAND_X, D3DRS_DISCARDBAND_Y,
	D3DRS_HISTENCILENABLE, D3DRS_HISTENCILWRITEENABLE, D3DRS_HISTENCILFUNC, D3DRS_HISTENCILREF,
	D3DRS_PRESENTINTERVAL, D3DRS_PRESENTIMMEDIATETHRESHOLD,
};

float				videoSkipTime = 0.0f;	// 0x82E81E0C

/*
================
vxRenderDevice::WriteTGA

Writes a 32-bit image as an uncompressed TGA file, top row first. Its only call never runs, see DumpTexture.
================
*/
typedef struct {
	byte			idLength;
	byte			colorMapType;
	byte			imageType;
	unsigned short	colorMapFirst;
	unsigned short	colorMapLength;
	byte			colorMapSize;
	unsigned short	xOrigin;
	unsigned short	yOrigin;
	unsigned short	width;
	unsigned short	height;
	byte			pixelSize;
	byte			attributes;
} vxTGAHeader_t;

/*
================
vxRenderDevice::SetBuffer

Starts a frame: clears it and loads the constants every shader uses.
================
*/
extern idStr		pixelCountText;			// Common.cpp

						// c15-c31, the CONSTANTS_BASE_PLUS_ defines
static const float pixelShaderConstants[17][4] = {	// 0x8205D3D0
	{ -1.0f, 2.0f, 0.5f, 8.0f },
	{ 0.6f, 0.4f, 1.0f, 0.01f },
	{ 0.25f, 0.75f, 1.75f, 22.0f },
	{ 1.4f, 0.02f, 0.9f, 0.125f },
	{ 0.02f, 0.1f, -0.17f, 0.2f },
	{ -4.0f, 1.5f, 12.0f, 0.005f },
	{ 0.09f, 0.65f, 1.9f, 0.0f },
	{ -0.326212f, -0.405805f, -0.840144f, -0.07358f },
	{ -0.695914f, 0.457137f, -0.203345f, 0.620716f },
	{ 0.96234f, -0.194983f, 0.473434f, -0.480026f },
	{ 0.519456f, 0.767022f, 0.185461f, -0.893124f },
	{ 0.507431f, 0.064425f, 0.89642f, 0.412458f },
	{ -0.32194f, -0.932615f, -0.791559f, -0.597705f },
	{ 0.3f, 0.5f, 0.1f, 0.003f },
	{ 0.5f, 0.8f, 1.3f, 0.0f },
	{ 0.15f, 0.15f, 0.17f, 0.0f },
	{ 0.2f, 0.95f, 0.0f, 0.0f },
};



// the bits of a float, for exact compares. Name UNVERIFIED
ID_INLINE int FloatBits( float f ) {
	return *(int *)&f;
}

/*
===============================================================================

	Dynamic buffer sizes and the precache lists, one file per map

===============================================================================
*/

/*
================
ParseQuotedInt

"value" anywhere on the line, then moves to the end of the line.
================
*/
ID_INLINE void ParseQuotedInt( const char *&p, int *value ) {
	while ( *p != '"' ) {
		p++;
	}
	if ( *p != '\n' ) {
		p++;
		sscanf( p, "%i", value );
	}
	while ( *p != '\n' ) {
		p++;
	}
}

/*
===============================================================================

	Start up and loading screens. They run on their own threads and take the device for each
	frame.

===============================================================================
*/

/*
================
vxRenderDevice::SetScreenStates

What the start-up screens draw with. The two loading threads have it written out, with the color mask and
the programs reset as well.
================
*/
ID_INLINE void vxRenderDevice::SetScreenStates( void ) {
	SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MINFILTER );
	SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MAGFILTER );
	SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MIPFILTER );
	SetRenderState( D3DRS_ZENABLE, FALSE );
	SetRenderState( D3DRS_SRCBLEND, D3DBLEND_SRCALPHA );
	SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA );
	SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
	cullMode = D3DCULL_NONE;
	SetRenderState( D3DRS_FILLMODE, D3DFILL_SOLID );
	EnableTexCoordArray( TRUE );
	EnableVertexColor( TRUE );
	SetUnknown34( FALSE );
	SetTextureEnabled( FALSE );
	SetUnknown3C( FALSE );
	SetFixedVertexShader();
	SetFixedPixelShader();
	SetVertexDecl();
	ApplyTransforms();
}


/*
================
vxRenderDevice::CreateDevice
================
*/
void vxRenderDevice::CreateDevice( void ) {
	unknown00 = 1;
	depthBias = 0.0f;
	slopeScaleDepthBias = 0.0f;
	d3d = NULL;
	device = NULL;
	vertexDecl = NULL;
	unknownDecl5CC = NULL;
	unknown18 = 13;
	unknown1C = 0;
	frameNumber = 0;
	vertexColorEnabled = 1;
	unknown34 = 0;
	textureEnabled = 0;
	unknown3C = 0;
	unknown5D0 = false;
	unknownTexture5D4 = NULL;
	unknownTexture5DC = NULL;
	unknownSurface5E0 = NULL;
	unknownTexture5D8 = NULL;
	resolveTexture = NULL;
	unknown40 = false;
	unknownVertexShader604 = NULL;
	unknownVertexShader608 = NULL;
	unknownPixelShader60C = NULL;
	unknownPixelShader610 = NULL;
	unknownPixelShader614 = NULL;
	videoVertexShader = NULL;
	videoPixelShader = NULL;
	unknownPixelShader3FBC = NULL;
	numShaders = 0;
	SetVertexShaderIndex( -1 );
	SetPixelShaderIndex( -1 );
	unknown50 = false;
	width = 0;
	height = 0;
	numTextures = 0;
	numTexturesNot4A = 0;
	numTextures4A = 0;
	unknown80 = 0;
	numTextures49 = 0;
	textureMemory = 0;
	textureMemory49 = 0;
	polygonOffsetEnabled = 0;
	projectionChanged = 1;
	vertexStreamMemory = 0;
	numVertexStreams = 0;
	indexStreamMemory = 0;
	numIndexStreams = 0;
	quadBuffer = NULL;
	viewportWidth = 640;
	viewportHeight = 480;
	pixelCountFrames = 0;
	pixelCount = 0;
	shadersDisabled = false;
	unknown43 = 1;
	loadingScreenActive = false;
	memset( vertexBuffers, 0, sizeof( vertexBuffers ) );
	memset( indexBuffers, 0, sizeof( indexBuffers ) );
	memset( shadowBuffers, 0, sizeof( shadowBuffers ) );
	memset( batchIndexBuffers, 0, sizeof( batchIndexBuffers ) );
	vertexCurrent = 0;
	vertexCount = 0;
	indexCurrent = 0;
	indexCount = 0;
	shadowCurrent = 0;
	shadowCount = 0;
	batchIndexCurrent = 0;
	batchIndexCount = 0;
	batchIndexPercent = 0.0f;
	vertexPercent = 0.0f;
	indexPercent = 0.0f;
	shadowPercent = 0.0f;
	dynamicResizing = true;
	vertexPeakReached = false;
	indexPeakReached = false;
	shadowPeakReached = false;
	batchIndexPeakReached = false;
	batchIndexLocked = 0;
	batchIndexBufferSize = 0;
	vertexLocked = 0;
	vertexBufferSize = 0;
	vertexMapped = NULL;
	vertexCapacity = 0;
	indexLocked = 0;
	indexBufferSize = 0;
	indexMapped = NULL;
	indexCapacity = 0;
	shadowLocked = 0;
	shadowBufferSize = 0;
	shadowCapacity = 0;
	shadowMapped = NULL;
	material = NULL;
	videoTexture = NULL;

	renderSettings.unknown0C = 1;
	renderSettings.unknown10 = 1;
	renderSettings.unknown14 = 1;
	renderSettings.unknown04 = 1;
	renderSettings.unknown18 = 1;
	renderSettings.unknown1C = 1;
	renderSettings.unknown28 = 0xFFFFFF;
	renderSettings.unknown2C = 6;
	renderSettings.unmanagedStates = 0;
	renderSettings.stencilTesting = 1;
	renderSettings.unknown3C = 0;
	renderSettings.useScissor = 1;
	renderSettings.unknown44 = 0;
	renderSettings.unknown48 = 1;
	renderSettings.unknown4C = 0;
	renderSettings.unknown50 = 0;
	renderSettings.unknown24 = 1;
	renderSettings.unknown94 = 1;
	renderSettings.unknown6C = 0;
	renderSettings.unknown70 = 0;
	renderSettings.unknown98 = 1;
	renderSettings.unknown54 = 0;
	renderSettings.unknown1C4 = 5;
	renderSettings.unknown1C8 = 0;
	renderSettings.unknownA0 = 0;
	backEndCache.unknown64 = 0;
	backEndCache.unknown68 = 0;
	backEndCache.unknown6C = 0;
	backEndCache.unknown78 = 0.0f;
	backEndCache.unknown74 = 0.0f;
	backEndCache.slopeScaleDepthBias = 0.0f;
	backEndCache.depthBias = 0.0f;
	backEndCache.brightness = 0.0f;
	backEndCache.unknown70 = 0;
	backEndCache.gamma = 0.0f;
	renderSettings.unknown58 = 0;
	renderSettings.useIndexBatches = 1;
	renderSettings.useGuiBuffers = 1;
	renderSettings.unknown68 = 0;
	renderSettings.unknown64 = 0;
	renderSettings.dumpTextures = 0;
	renderSettings.unknown84 = 1;
	renderSettings.unknown124 = 0;
	renderSettings.unknownStrE4 = "";
	renderSettings.unknown78 = 0;
	renderSettings.unknown7C = 0;
	renderSettings.unknown8C = 1;
	renderSettings.unknown90 = 0;
	renderSettings.unknown12C = idVec4( 1.0f, 1.0f, 1.0f, 0.8f );
	renderSettings.overrideClearColor = 0;
	renderSettings.clearColor = 0;
	renderSettings.unknown9C = 0;
	renderSettings.multisample = true;
	unknownStr84 = "";
	vertexColor[2] = 0.0f;
	vertexColor[1] = 0.0f;
	vertexColor[0] = 0.0f;
	vertexColor[3] = 1.0f;
	xenonFrameStats.unknown00 = 0;
	sprintf( renderSettings.description, "Render States:\nEngine Managed : %i\nStencil Testing : %i", !renderSettings.unmanagedStates, renderSettings.stencilTesting );
	renderSettings.unknown38 = 1;
	renderSettings.fillMode = D3DFILL_SOLID;
	d3d = Direct3DCreate9( D3D_SDK_VERSION );

	XVIDEO_MODE mode;
	XGetVideoMode( &mode );
	if ( mode.dwDisplayHeight > 768 ) {
		if ( mode.dwDisplayWidth >= 1280 ) {
			mode.fIsWideScreen = TRUE;
			glConfig.vidWidth = 1280;
			glConfig.vidHeight = 768;
		}
	} else {
		glConfig.vidWidth = mode.dwDisplayWidth;
		glConfig.vidHeight = mode.dwDisplayHeight;
	}
	r_aspectRatio.SetInteger( mode.fIsWideScreen );
	aspectRatio = r_aspectRatio.GetInteger();

	D3DPRESENT_PARAMETERS parms;
	memset( &parms, 0, sizeof( parms ) );
	parms.BackBufferWidth = glConfig.vidWidth;
	parms.BackBufferHeight = glConfig.vidHeight;
	parms.BackBufferFormat = D3DFMT_X8R8G8B8;
	parms.BackBufferCount = 1;
	unknown5E8 = false;
	if ( glConfig.vidWidth <= 848 ) {
		parms.MultiSampleType = D3DMULTISAMPLE_2_SAMPLES;
		unknown5E8 = true;
	} else {
		parms.MultiSampleType = D3DMULTISAMPLE_NONE;
	}
	parms.MultiSampleQuality = 0;
	parms.Windowed = FALSE;
	parms.SwapEffect = D3DSWAPEFFECT_DISCARD;
	parms.EnableAutoDepthStencil = TRUE;
	parms.AutoDepthStencilFormat = D3DFMT_D24S8;
	parms.PresentationInterval = D3DPRESENT_INTERVAL_TWO;
	if ( Direct3D_CreateDevice( 0, D3DDEVTYPE_HAL, (void *)unknown14, 0, &parms, &device ) != D3D_OK || !device ) {
		common->Warning( "--- Venom --- D3DCreateDevice() failed" );
	}
	width = parms.BackBufferWidth;
	height = parms.BackBufferHeight;
	viewportWidth = parms.BackBufferWidth;
	viewportHeight = parms.BackBufferHeight;
	InitializeCriticalSection( &deviceOwnershipLock );
	deviceThreadOwnership = true;
	ownerThreadId = 0;
	threadOwned = false;
	AcquireThreadOwnership( 0 );
}

/*
================
vxRenderDevice::Init
================
*/
void vxRenderDevice::Init( void ) {
	int i;

	glConfig.vidWidth = width;
	glConfig.vidHeight = height;
	r_aspectRatio.SetInteger( aspectRatio );

	for ( i = 0; i < D3DRS_MAX; i++ ) {
		renderStates[i] = 0;
	}
	for ( i = 0; i < sizeof( allRenderStates ) / sizeof( allRenderStates[0] ); i++ ) {
		device->GetRenderState( allRenderStates[i], &renderStates[allRenderStates[i]] );
	}
	alphaTestEnable = renderStates[D3DRS_ALPHATESTENABLE];
	cullMode = (D3DCULL)renderStates[D3DRS_CULLMODE];
	stencilTestEnable = renderStates[D3DRS_STENCILENABLE];
	twoSidedStencilEnable = renderStates[D3DRS_TWOSIDEDSTENCILMODE];
	device->SetRenderState( D3DRS_PRESENTIMMEDIATETHRESHOLD, 100 );

	for ( i = 0; i < 8; i++ ) {
		backEndCache.boundTextures[i] = (D3DBaseTexture *)-1;
	}
	backEndCache.vertexShader = (D3DVertexShader *)-1;
	backEndCache.pixelShader = (D3DPixelShader *)-1;
	backEndCache.vertexDecl = (D3DVertexDeclaration *)-1;
	ResetStreams();

	memset( vertexConstants, 0, sizeof( vertexConstants ) );
	device->SetVertexShaderConstantF( 0, vertexConstants[0].ToFloatPtr(), 256 );
	memset( boolConstants, 0, sizeof( boolConstants ) );
	device->SetVertexShaderConstantB( 0, boolConstants, 16 );
	texGenDirty = TRUE;
	memset( pixelConstants, 0, sizeof( pixelConstants ) );
	device->SetPixelShaderConstantF( 0, pixelConstants[0].ToFloatPtr(), 32 );

	vertexShaderDefines[0].Name = "PROGRAM_ENV_BASE";
	vertexShaderDefines[0].Definition = "0";
	vertexShaderDefines[1].Name = "PROGRAM_LOCAL_BASE";
	vertexShaderDefines[1].Definition = "18";
	vertexShaderDefines[2].Name = "STATE_BASE";
	vertexShaderDefines[2].Definition = "28";
	vertexShaderDefines[3].Name = "CONSTANTS_BASE";
	vertexShaderDefines[3].Definition = "60";
	vertexShaderDefines[4].Name = "STATE_BASE_MVP";
	vertexShaderDefines[4].Definition = "STATE_BASE + 0";
	vertexShaderDefines[5].Name = "STATE_BASE_MV";
	vertexShaderDefines[5].Definition = "STATE_BASE + 4";
	vertexShaderDefines[6].Name = "STATE_BASE_P";
	vertexShaderDefines[6].Definition = "STATE_BASE + 8";
	vertexShaderDefines[7].Name = "RESULT_COLOR";
	vertexShaderDefines[7].Definition = "oD0";
	vertexShaderDefines[8].Name = "RESULT_COLOR_PRIMARY";
	vertexShaderDefines[8].Definition = "oD0";
	vertexShaderDefines[9].Name = "RESULT_COLOR_SECONDARY";
	vertexShaderDefines[9].Definition = "oD1";
	vertexShaderDefines[10].Name = "VERTEX_POSITION";
	vertexShaderDefines[10].Definition = "v0";
	vertexShaderDefines[11].Name = "VERTEX_TANGENT";
	vertexShaderDefines[11].Definition = "v2";
	vertexShaderDefines[12].Name = "VERTEX_BINORMAL";
	vertexShaderDefines[12].Definition = "v3";
	vertexShaderDefines[13].Name = "VERTEX_NORMAL";
	vertexShaderDefines[13].Definition = "v4";
	vertexShaderDefines[14].Name = "VERTEX_COLOR";
	vertexShaderDefines[14].Definition = "v1";
	vertexShaderDefines[15].Name = "VERTEX_TEXCOORD";
	vertexShaderDefines[15].Definition = "v5";
	vertexShaderDefines[16].Name = NULL;
	vertexShaderDefines[16].Definition = NULL;
	pixelShaderDefines[0].Name = "PROGRAM_ENV_BASE";
	pixelShaderDefines[0].Definition = "0";
	pixelShaderDefines[1].Name = "PROGRAM_LOCAL_BASE";
	pixelShaderDefines[1].Definition = "8";
	pixelShaderDefines[2].Name = "CONSTANTS_BASE_PLUS_0";
	pixelShaderDefines[2].Definition = "c15";
	pixelShaderDefines[3].Name = "CONSTANTS_BASE_PLUS_1";
	pixelShaderDefines[3].Definition = "c16";
	pixelShaderDefines[4].Name = "CONSTANTS_BASE_PLUS_2";
	pixelShaderDefines[4].Definition = "c17";
	pixelShaderDefines[5].Name = "CONSTANTS_BASE_PLUS_3";
	pixelShaderDefines[5].Definition = "c18";
	pixelShaderDefines[6].Name = "CONSTANTS_BASE_PLUS_4";
	pixelShaderDefines[6].Definition = "c19";
	pixelShaderDefines[7].Name = "CONSTANTS_BASE_PLUS_5";
	pixelShaderDefines[7].Definition = "c20";
	pixelShaderDefines[8].Name = "CONSTANTS_BASE_PLUS_6";
	pixelShaderDefines[8].Definition = "c21";
	pixelShaderDefines[9].Name = "CONSTANTS_BASE_PLUS_7";
	pixelShaderDefines[9].Definition = "c22";
	pixelShaderDefines[10].Name = "CONSTANTS_BASE_PLUS_8";
	pixelShaderDefines[10].Definition = "c23";
	pixelShaderDefines[11].Name = "CONSTANTS_BASE_PLUS_9";
	pixelShaderDefines[11].Definition = "c24";
	pixelShaderDefines[12].Name = "CONSTANTS_BASE_PLUS_10";
	pixelShaderDefines[12].Definition = "c25";
	pixelShaderDefines[13].Name = "CONSTANTS_BASE_PLUS_11";
	pixelShaderDefines[13].Definition = "c26";
	pixelShaderDefines[14].Name = "CONSTANTS_BASE_PLUS_12";
	pixelShaderDefines[14].Definition = "c27";
	pixelShaderDefines[15].Name = "CONSTANTS_BASE_PLUS_13";
	pixelShaderDefines[15].Definition = "c28";
	pixelShaderDefines[16].Name = "CONSTANTS_BASE_PLUS_14";
	pixelShaderDefines[16].Definition = "c29";
	pixelShaderDefines[17].Name = "CONSTANTS_BASE_PLUS_15";
	pixelShaderDefines[17].Definition = "c30";
	pixelShaderDefines[18].Name = "CONSTANTS_BASE_PLUS_16";
	pixelShaderDefines[18].Definition = "c31";
	pixelShaderDefines[19].Name = "PROGRAM_ENV_BASE_PLUS_0";
	pixelShaderDefines[19].Definition = "c0";
	pixelShaderDefines[20].Name = "PROGRAM_ENV_BASE_PLUS_1";
	pixelShaderDefines[20].Definition = "c1";
	pixelShaderDefines[21].Name = "PROGRAM_ENV_BASE_PLUS_2";
	pixelShaderDefines[21].Definition = "c2";
	pixelShaderDefines[22].Name = "PROGRAM_LOCAL_BASE_PLUS_0";
	pixelShaderDefines[22].Definition = "c8";
	pixelShaderDefines[23].Name = "PROGRAM_LOCAL_BASE_PLUS_1";
	pixelShaderDefines[23].Definition = "c9";
	pixelShaderDefines[24].Name = "PROGRAM_LOCAL_BASE_PLUS_2";
	pixelShaderDefines[24].Definition = "c10";
	pixelShaderDefines[25].Name = "PROGRAM_LOCAL_BASE_PLUS_3";
	pixelShaderDefines[25].Definition = "c11";
	pixelShaderDefines[26].Name = "PROGRAM_LOCAL_BASE_PLUS_4";
	pixelShaderDefines[26].Definition = "c12";
	pixelShaderDefines[27].Name = "PROGRAM_LOCAL_BASE_PLUS_5";
	pixelShaderDefines[27].Definition = "c13";
	pixelShaderDefines[28].Name = "PROGRAM_LOCAL_BASE_PLUS_6";
	pixelShaderDefines[28].Definition = "c14";
	pixelShaderDefines[29].Name = "FRAGMENT_COLOR";
	pixelShaderDefines[29].Definition = "v0";
	pixelShaderDefines[30].Name = "UNUSED";
	pixelShaderDefines[30].Definition = "0";
	pixelShaderDefines[31].Name = NULL;
	pixelShaderDefines[31].Definition = NULL;

	CreateVertexDecls();
	CreateRenderTargets();
	CreateResolveTexture();
	LoadFixedVertexShaders();
	LoadFixedPixelShaders();
	for ( i = 0; i < MAX_XENON_SHADERS; i++ ) {
		vertexShaders[i] = NULL;
		pixelShaders[i] = NULL;
	}

	viewport.X = 0;
	viewport.Y = 0;
	viewport.Width = width;
	viewport.Height = height;
	viewport.MinZ = 0.0f;
	viewport.MaxZ = 1.0f;
	scaleX = width * ( 1.0f / 640.0f );
	scaleY = height * ( 1.0f / 480.0f );

	IdentityMatrix( projectionMatrix );
	SetProjectionMatrix( projectionMatrix );
	IdentityMatrix( modelViewMatrix );
	IdentityMatrix( texGenPlanes[0][0] );
	IdentityMatrix( texGenPlanes[1][0] );
	texGenPlanes[0][3][2] = 0.0f;
	texGenPlanes[0][2][3] = 0.0f;
	texGenPlanes[1][3][2] = 0.0f;
	texGenPlanes[1][2][3] = 0.0f;

	for ( i = 0; i < 8; i++ ) {
		samplerStates[i][6] = (DWORD)-1;
		samplerStates[i][1] = D3DTEXF_NONE;
		samplerStates[i][0] = D3DTEXF_NONE;
		samplerStates[i][2] = D3DTEXF_NONE;
		samplerStates[i][8] = (DWORD)-1;
		samplerStates[i][7] = (DWORD)-1;
		samplerStates[i][3] = 1;
		samplerStates[i][4] = 1;
		samplerStates[i][5] = 1;
		samplerStates[i][10] = 13;
		samplerStates[i][9] = 0;
	}
	SetFixedVertexShader();
	SetFixedPixelShader();
	for ( i = 0; i < 4; i++ ) {
		texGenEnabled[0][i] = FALSE;
		texGenEnabled[1][i] = FALSE;
		unknown3F64[i] = 0;
	}

	int currenttmu = backEnd.glState.currenttmu;
	for ( i = 0; i < 2; i++ ) {
		backEnd.glState.currenttmu = i;
		EnableTexCoordArray( TRUE );
		SetTexCoord( 0.0f, 0.0f, 0.0f, 1.0f );
	}
	backEnd.glState.currenttmu = currenttmu;
	SetUnknown34( FALSE );
	SetTextureEnabled( FALSE );
	SetUnknown3C( FALSE );
	SetViewOrigin( idVec3( 0.0f, 0.0f, 0.0f ) );

	vertexRingSize = 60000;
	indexRingSize = 60000;
	shadowRingSize = 60000;
	batchIndexCapacity = 90000;
	vertexPeak = 0;
	vertexUsedTotal = 0;
	indexPeak = 0;
	indexUsedTotal = 0;
	shadowPeak = 0;
	shadowUsedTotal = 0;
	batchIndexPeak = 0;
	batchIndexUsedTotal = 0;
	LoadMapBuffers();
	CreateQuadBuffer();

	renderSettings.overrideClearColor = 1;
	renderSettings.clearColor = 0;
	SetBuffer( 0 );
	Present();
	renderSettings.overrideClearColor = 0;
}

/*
================
vxRenderDevice::vxRenderDevice
================
*/
vxRenderDevice::vxRenderDevice( void ) : unknown00( 0 ) {
}


/*
================
vxRenderDevice::Shutdown
================
*/
void vxRenderDevice::Shutdown( void ) {
	device->SetVertexShader( NULL );
	device->SetPixelShader( NULL );
	device->SetStreamSource( 0, NULL, 0, 0 );
	device->SetIndices( NULL );
	device->SetTexture( 0, NULL );
	device->SetTexture( 1, NULL );
	device->SetTexture( 2, NULL );
	device->SetTexture( 3, NULL );
	device->SetTexture( 4, NULL );
	device->SetTexture( 5, NULL );
	device->SetTexture( 6, NULL );
	device->SetTexture( 7, NULL );
	device->SetVertexDeclaration( NULL );
	ReleaseQuadBuffer();
	ReleaseVertexStream( (vxVertexStream_t *)&vertexBuffers[0] );
	ReleaseVertexStream( (vxVertexStream_t *)&vertexBuffers[1] );
	ReleaseIndexStream( (vxIndexStream_t *)&indexBuffers[0] );
	ReleaseIndexStream( (vxIndexStream_t *)&indexBuffers[1] );
	ReleaseIndexStream( (vxIndexStream_t *)&batchIndexBuffers[0] );
	ReleaseIndexStream( (vxIndexStream_t *)&batchIndexBuffers[1] );
	ReleaseVertexStream( (vxVertexStream_t *)&shadowBuffers[0] );
	ReleaseVertexStream( (vxVertexStream_t *)&shadowBuffers[1] );
	FreeVertexShaders();
	FreePixelShaders();
	FreeFixedPixelShaders();
	FreeFixedVertexShaders();
	FreeResolveTexture();
	FreeUnknownTextures();
	FreeVertexDecls();
	if ( device ) {
		device->Release();
	}
	device = NULL;
	if ( d3d ) {
		d3d->Release();
	}
	d3d = NULL;
	unknown00 = 0;
	common->Printf( "----------------------------\nEngine Exit Memory Settings:\n----------------------------\nVertex Buffer Mem : %i\nIndex Buffer Mem : %i\nTexture Memory : %i",
		vertexStreamMemory, indexStreamMemory, textureMemory );
}

/*
================
vxRenderDevice::ApplyGamma

R_SetColorMappings with the D3D gamma ramp, when r_brightness or r_gamma changed.
================
*/
void vxRenderDevice::ApplyGamma( float unused ) {
	float brightness = r_brightness.GetFloat();
	float gamma = r_gamma.GetFloat();

	if ( brightness == backEndCache.brightness && gamma == backEndCache.gamma ) {
		return;
	}
	backEndCache.brightness = brightness;
	backEndCache.gamma = gamma;

	for ( int i = 0; i < 256; i++ ) {
		int inf;
		int j = i * brightness;
		if ( j > 255 ) {
			j = 255;
		}
		if ( gamma == 1.0f ) {
			inf = ( j << 8 ) | j;
		} else {
			inf = 0xffff * idMath::Pow( j / 255.0f, 1.0f / gamma ) + 0.5f;
		}
		if ( inf < 0 ) {
			inf = 0;
		} else if ( inf > 0xffff ) {
			inf = 0xffff;
		}
		gammaRamp.red[i] = inf;
		gammaRamp.green[i] = inf;
		gammaRamp.blue[i] = inf;
	}
	device->SetGammaRamp( 0, 0, &gammaRamp );
}

/*
================
vxRenderDevice::ApplyRenderStates

The states the draw code only notes down until something is drawn.
================
*/
void vxRenderDevice::ApplyRenderStates( void ) {
	if ( alphaTestEnable != renderStates[D3DRS_ALPHATESTENABLE] ) {
		device->SetRenderState( D3DRS_ALPHATESTENABLE, alphaTestEnable );
		renderStates[D3DRS_ALPHATESTENABLE] = alphaTestEnable;
	}
	if ( cullMode != renderStates[D3DRS_CULLMODE] ) {
		device->SetRenderState( D3DRS_CULLMODE, cullMode );
		renderStates[D3DRS_CULLMODE] = cullMode;
	}
	if ( stencilTestEnable != renderStates[D3DRS_STENCILENABLE] ) {
		device->SetRenderState( D3DRS_STENCILENABLE, stencilTestEnable );
		renderStates[D3DRS_STENCILENABLE] = stencilTestEnable;
	}
	if ( twoSidedStencilEnable != renderStates[D3DRS_TWOSIDEDSTENCILMODE] ) {
		device->SetRenderState( D3DRS_TWOSIDEDSTENCILMODE, stencilTestEnable );
		renderStates[D3DRS_TWOSIDEDSTENCILMODE] = stencilTestEnable;	// not twoSidedStencilEnable, as in retail
	}
}

/*
================
vxRenderDevice::LoadMapBuffers

The buffer sizes for the current map, or the default ones.
================
*/
void vxRenderDevice::LoadMapBuffers( void ) {
	idStr path;
	idStr fullPath;
	idStr defaultPath;
	idStr name = renderSettings.mapName;

	name.StripPath();
	name.StripFileExtension();
	name += ".cfg";
	sprintf( path, "buffers/%s", name.c_str() );
	sprintf( defaultPath, "buffers/Default.cfg" );
	sprintf( fullPath, "%sBase\\Buffers\\%s", fileSystem->VenomBasePath(), name.c_str() );
	if ( LoadBufferSizes( path ) ) {
		return;
	}
	LoadBufferSizes( defaultPath );
}

/*
================
vxRenderDevice::StartVideoTexture / StopVideoTexture / SelectVideoTexture

The texture takes the place of the cinematic image.
================
*/
void vxRenderDevice::StartVideoTexture( const char *first, const char *second ) {
	videoTexture = new vxVideoTexture( first, second );
	videoTexture->stopped = true;
	globalImages->cinematicImage->externalTexture = true;
	globalImages->cinematicImage->texture = videoTexture->texture;
}

void vxRenderDevice::StopVideoTexture( void ) {
	if ( videoTexture ) {
		delete videoTexture;
		videoTexture = NULL;
		backEndCache.vertexShader = NULL;
		globalImages->cinematicImage->texture = NULL;
		backEndCache.pixelShader = NULL;
		SetFixedVertexShader();
		SetFixedPixelShader();
		backEndCache.vertexDecl = NULL;
		SetVertexDecl();
	}
}

/*
================
vxRenderDevice::LoadBufferSizes
================
*/
bool vxRenderDevice::LoadBufferSizes( const idStr &path ) {
	void *buffer = NULL;
	int numVertexBuffers = 2;
	int numIndexBuffers = 2;
	int numShadowBuffers = 2;
	int numBatchBuffers = 2;
	char id[13];

	vertexPeak = 0;
	indexPeak = 0;
	shadowPeak = 0;
	batchIndexPeak = 0;
	if ( fileSystem->ReadFile( path.c_str(), &buffer, NULL ) != -1 ) {
		const char *p = (const char *)buffer;
		memcpy( id, p, 12 );
		id[12] = '\0';
		if ( idStr::Cmp( id, "VenBuffer1.2" ) == 0 ) {
			p += 12;
			ParseQuotedInt( p, &numVertexBuffers );
			ParseQuotedInt( p, &vertexRingSize );
			ParseQuotedInt( p, &numIndexBuffers );
			ParseQuotedInt( p, &indexRingSize );
			ParseQuotedInt( p, &numShadowBuffers );
			ParseQuotedInt( p, &shadowRingSize );
			ParseQuotedInt( p, &numBatchBuffers );
			ParseQuotedInt( p, &batchIndexCapacity );
			while ( *p != '"' ) {
				p++;
			}
			if ( *p != '\n' ) {
				dynamicResizing = false;
			}
		}
		fileSystem->FreeFile( buffer );

		AcquireThreadOwnership( 0 );
		ResetStreams();
		FreeDynamicBuffers();
		idStr resizing = dynamicResizing ? "true" : "false";
		common->Printf( "------------------------------\nCreating Dynamic Buffers\n\nVerts            : %i x %i\nIndices          : %i x %i\nShadowVerts      : %i x %i\nLightTri Indices : %i x %i\nDynamic Resizing : %s\n------------------------------\n",
			numVertexBuffers, vertexRingSize, numIndexBuffers, indexRingSize,
			numShadowBuffers, shadowRingSize, numBatchBuffers, batchIndexCapacity, resizing.c_str() );
		CreateDynamicBuffers( vertexRingSize, numVertexBuffers, indexRingSize, numIndexBuffers, shadowRingSize, numShadowBuffers );
		CreateBatchIndexBuffers( batchIndexCapacity, numBatchBuffers );
		vertexPeakReached = false;
		indexPeakReached = false;
		shadowPeakReached = false;
		batchIndexPeakReached = false;
		return true;
	}
	return false;
}

/*
================
vxRenderDevice::ReadLine

The next line of text without its line end; false at the end.
================
*/
bool vxRenderDevice::ReadLine( idStr &text, int &offset, idStr &line ) {
	int length = 0;

	line.Empty();
	if ( text.Length() >= offset ) {
		while ( text[offset] == '\n' || text[offset] == '\r' ) {
			offset++;
		}
		while ( text[offset] != '\n' && offset < text.Length() ) {
			line += text[offset];
			length++;
			offset++;
		}
		if ( length > 0 ) {
			line[length - 1] = '\0';
			offset++;
			return true;
		}
	}
	return false;
}

/*
================
vxRenderDevice::FreeDynamicBuffers

XENON: releases every dynamic ring buffer. The ring entries have the stream layouts, so the stream
release helpers free them. Name UNVERIFIED (0x827485A0).
================
*/
void vxRenderDevice::FreeDynamicBuffers( void ) {
	int i;

	ResetStreams();

	for ( i = 0 ; i < vertexCount ; i++ ) {
		if ( vertexBuffers[i].buffer ) {
			ReleaseVertexStream( (vxVertexStream_t *)&vertexBuffers[i] );
		}
	}
	for ( i = 0 ; i < indexCount ; i++ ) {
		if ( indexBuffers[i].buffer ) {
			ReleaseIndexStream( (vxIndexStream_t *)&indexBuffers[i] );
		}
	}
	for ( i = 0 ; i < shadowCount ; i++ ) {
		if ( shadowBuffers[i].buffer ) {
			ReleaseVertexStream( (vxVertexStream_t *)&shadowBuffers[i] );
		}
	}
	for ( i = 0 ; i < batchIndexCount ; i++ ) {
		if ( batchIndexBuffers[i].buffer ) {
			ReleaseIndexStream( (vxIndexStream_t *)&batchIndexBuffers[i] );
		}
	}
}

/*
================
vxRenderDevice::StartLoadingThread
================
*/
void vxRenderDevice::StartLoadingThread( void *param ) {
	HANDLE thread = CreateThread( NULL, 0, LoadingScreenThread, param, CREATE_SUSPENDED, NULL );
	SetThreadPriority( thread, THREAD_PRIORITY_NORMAL );
	FreeDynamicBuffers();
	ReleaseThreadOwnership( 0 );
	ResumeThread( thread );
}

/*
================
vxRenderDevice::StopLoadingScreen

Waits for the loading-screen thread and takes the device back.
================
*/
void vxRenderDevice::StopLoadingScreen( void ) {
	loadingThreadActive = false;
	while ( GetUnknown42() ) {
		Sleep( 5 );
	}
	AcquireThreadOwnership( 0 );
	CreateDynamicBuffers( 20000, 2, 40000, 2, 10000, 2 );
	CreateBatchIndexBuffers( 60000, 2 );
}

/*
================
vxRenderDevice::StartMapLoadingScreen
================
*/
void vxRenderDevice::StartMapLoadingScreen( void ) {
	loadingThreadActive = true;
	HANDLE thread = CreateThread( NULL, 0, MapLoadingScreenThread, NULL, CREATE_SUSPENDED, NULL );
	SetThreadPriority( thread, THREAD_PRIORITY_NORMAL );
	FreeDynamicBuffers();
	ReleaseThreadOwnership( 0 );
	ResumeThread( thread );
}

/*
================
vxRenderDevice::MapLoadingScreenThread

The turning logo again, without the films.
================
*/
DWORD WINAPI vxRenderDevice::MapLoadingScreenThread( void *param ) {
	bool fade;
	float angle1, angle2;
	float x, y, w, h, textX, textY, textW, textH;

	renderDevice.unknown42 = true;
	XSetThreadProcessor( GetCurrentThread(), 5 );
	fade = true;
	angle1 = 0.0f;
	angle2 = 0.0f;
	if ( r_aspectRatio.GetBool() ) {
		w = renderDevice.width * 0.85f;
		h = renderDevice.height * 0.85f;
		textW = renderDevice.width * 0.41666f;
		textH = renderDevice.height * 0.065f;
		textX = renderDevice.width * 0.5f;
		textY = renderDevice.height * ( 66.41f / 100.0f );
		w *= 0.5625f;
		textW *= 0.5625f;
	} else {
		w = renderDevice.width * 0.85f;
		h = renderDevice.height * 0.01f;
		textW = renderDevice.width * 0.41666f;
		textH = renderDevice.height * 0.065f;
		textX = renderDevice.width * 0.5f;
		textY = renderDevice.height * ( 66.41f / 100.0f );
		h *= 85.0f;
		w *= 0.75f;
		textW *= 0.75f;
	}
	x = renderDevice.width * 0.5f;
	y = renderDevice.height * 0.5f;
	idImage *bird = globalImages->startupBirdImage;
	idImage *spinner = globalImages->startupSpinnerImage;
	idImage *mask = globalImages->loadMaskImage;
	idImage *text = globalImages->loadingTextImage;
	int start = Sys_Milliseconds();

	while ( loadingThreadActive ) {
		renderDevice.AcquireThreadOwnership( 68307 );
		renderDevice.SetBuffer( 0 );
		renderDevice.SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MINFILTER );
		renderDevice.SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MAGFILTER );
		renderDevice.SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MIPFILTER );
		renderDevice.SetRenderState( D3DRS_ZENABLE, FALSE );
		renderDevice.SetRenderState( D3DRS_SRCBLEND, D3DBLEND_SRCALPHA );
		renderDevice.SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA );
		renderDevice.SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
		renderDevice.cullMode = D3DCULL_NONE;
		renderDevice.SetRenderState( D3DRS_FILLMODE, D3DFILL_SOLID );
		renderDevice.SetColorMask( true, true, true, true );
		renderDevice.EnableTexCoordArray( TRUE );
		renderDevice.EnableVertexColor( TRUE );
		renderDevice.SetUnknown34( FALSE );
		renderDevice.SetTextureEnabled( FALSE );
		renderDevice.SetUnknown3C( FALSE );
		renderDevice.SetFixedVertexShader();
		renderDevice.SetFixedPixelShader();
		renderDevice.SetVertexDecl();
		renderDevice.ApplyTransforms();
		if ( spinner ) {
			renderDevice.device->SetTexture( 0, spinner->texture );
			backEndCache.boundTextures[0] = spinner->texture;
		}
		renderDevice.DrawRotatedQuad( w, h, x, y, angle1, true, 0xFFFFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle1 + 0.8f, true, 0xFFFFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle2, true, 0x44FFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle2 + 0.8f, true, 0x44FFFFFF );
		if ( bird ) {
			renderDevice.device->SetTexture( 0, bird->texture );
			backEndCache.boundTextures[0] = bird->texture;
		}
		renderDevice.DrawRotatedQuad( w, h, x, y, 0.0f, true, 0xFFFFFFFF );
		if ( text ) {
			renderDevice.device->SetTexture( 0, text->texture );
			backEndCache.boundTextures[0] = text->texture;
		}
		renderDevice.DrawRotatedQuad( textW, textH, textX, textY, 0.0f, true, 0xFFFFFFFF );
		if ( fade ) {
			int elapsed = Sys_Milliseconds() - start;
			float fraction = elapsed * ( 1.0f / 333.0f );
			if ( fraction > 1.0f ) {
				fraction = 1.0f;
			}
			if ( mask && mask->texture ) {
				renderDevice.device->SetTexture( 0, mask->texture );
				backEndCache.boundTextures[0] = mask->texture;
				byte alpha = 255 - (byte)( fraction * 255.0f );
				renderDevice.DrawRotatedQuad( renderDevice.width, renderDevice.height, 0.0f, 0.0f, 0.0f, false, ( alpha << 24 ) | 0x00FFFFFF );
			}
			elapsed = Sys_Milliseconds() - start;
			if ( elapsed >= 333 ) {
				fade = false;
			}
		}
		angle1 += 0.015f;
		angle2 += 0.024f;
		renderDevice.Present();
		renderDevice.ReleaseThreadOwnership( 68307 );
		idAsyncNetwork::LoadingPacifier();
		Sleep( 5 );
	}
	renderDevice.unknown42 = false;
	ExitThread( 1 );
	return 0;
}

/*
================
vxRenderDevice::LoadingScreenThread

Two rings that turn over the last frame of the game.
================
*/
DWORD WINAPI vxRenderDevice::LoadingScreenThread( void *param ) {
	bool fade;
	float angle1, angle2;
	float x, y, w, h;

	startupScreensActive = false;
	XSetThreadProcessor( GetCurrentThread(), 5 );
	fade = true;
	angle1 = 0.0f;
	angle2 = 1.0f;
	float percentX = renderDevice.width * 0.01f;
	float percentY = renderDevice.height * 0.01f;
	if ( r_aspectRatio.GetBool() ) {
		h = percentY * 46.875f;
		w = percentX * 46.875f;
		x = percentX * 38.828125f;
		y = percentY * 52.0833f;
		w *= 0.5625f;
	} else {
		h = percentY * 46.875f;
		w = percentX * 46.875f;
		x = percentX * 35.449211f;
		y = percentY * 52.0833f;
		w *= 0.75f;
	}
	idImage *spinner = globalImages->loadingSpinnerImage;
	idImage *mask = globalImages->loadMaskImage;
	int start = Sys_Milliseconds();

	while ( renderDevice.IsPresentBlocked() ) {
		renderDevice.AcquireThreadOwnership( 68306 );
		renderDevice.SetBuffer( 0 );
		int time = Sys_Milliseconds();
		backEndCache.boundTextures[1] = NULL;
		renderDevice.device->SetTexture( 0, renderDevice.resolveTexture );
		backEndCache.boundTextures[0] = renderDevice.resolveTexture;
		renderDevice.SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MINFILTER );
		renderDevice.SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MAGFILTER );
		renderDevice.SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MIPFILTER );
		renderDevice.SetRenderState( D3DRS_ZENABLE, FALSE );
		renderDevice.SetRenderState( D3DRS_SRCBLEND, D3DBLEND_SRCALPHA );
		renderDevice.SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA );
		renderDevice.SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
		renderDevice.cullMode = D3DCULL_NONE;
		renderDevice.SetRenderState( D3DRS_FILLMODE, D3DFILL_SOLID );
		renderDevice.SetColorMask( true, true, true, true );
		renderDevice.EnableTexCoordArray( TRUE );
		renderDevice.EnableVertexColor( TRUE );
		renderDevice.SetUnknown34( FALSE );
		renderDevice.SetTextureEnabled( FALSE );
		renderDevice.SetUnknown3C( FALSE );
		backEndCache.vertexShader = NULL;
		backEndCache.pixelShader = NULL;
		renderDevice.SetFixedVertexShader();
		renderDevice.SetFixedPixelShader();
		renderDevice.SetVertexDecl();
		renderDevice.ApplyTransforms();
		renderDevice.DrawFullScreenQuad();
		if ( spinner ) {
			renderDevice.device->SetTexture( 0, spinner->texture );
			backEndCache.boundTextures[0] = spinner->texture;
		}
		renderDevice.DrawRotatedQuad( w, h, x, y, angle1, true, 0x33FFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle2, true, 0x44FFFFFF );
		if ( fade ) {
			int elapsed = time - start;
			float fraction = elapsed * 0.001f;
			if ( fraction > 1.0f ) {
				fraction = 1.0f;
			}
			if ( mask && mask->texture ) {
				renderDevice.device->SetTexture( 0, mask->texture );
				backEndCache.boundTextures[0] = mask->texture;
				byte alpha = 255 - (byte)( fraction * 255.0f );
				renderDevice.DrawRotatedQuad( renderDevice.width, renderDevice.height, 0.0f, 0.0f, 0.0f, false, ( alpha << 24 ) | 0x00FFFFFF );
			}
			if ( elapsed >= 1000 ) {
				fade = false;
			}
		}
		angle1 += 0.02f;
		angle2 += 0.015f;
		renderDevice.Present();
		renderDevice.ReleaseThreadOwnership( 68306 );
		idAsyncNetwork::LoadingPacifier();
		Sleep( 30 );
	}
	ExitThread( 1 );
	return 0;
}

/*
================
vxRenderDevice::PrecacheMap

Loads the images, models, collision models and GUIs listed in the map's .cac file.
================
*/
bool vxRenderDevice::PrecacheMap( const idStr &map ) {
	if ( !glConfig.isInitialized || map.Length() < 5 ) {
		return false;
	}

	idStr fileName;
	idStr path;
	idStr name;

	path = map;
	path = path.StripFileExtension();
	path = path.BackSlashesToSlashes();
	const char *slash = strrchr( path.c_str(), '/' );
	if ( slash ) {
		slash++;
	}
	name = slash;
	sprintf( path, "%s", fileSystem->VenomBasePath() );
	sprintf( path, "%sBase\\PreCache", path.c_str() );
	sprintf( fileName, "%s\\%s.cac", path.c_str(), name.c_str() );

	idStr line;
	idStr text;
	line.ReAllocate( 260, false );
	void *buffer = NULL;
	if ( fileSystem->ReadFile( fileName.c_str(), &buffer, NULL ) != -1 ) {
		text = (const char *)buffer;
		fileSystem->FreeFile( buffer );

		int offset = 0;
		ReadLine( text, offset, line );
		if ( line.Find( "VNMCACHE1." ) != -1 ) {
			int version;
			if ( line.Find( "VNMCACHE1.0" ) != -1 ) {
				version = 1;
			}
			if ( line.Find( "VNMCACHE1.1" ) != -1 ) {
				version = 2;
			}
			if ( ReadLine( text, offset, line ) && line.Find( ":Begin", false ) != -1 ) {
				while ( ReadLine( text, offset, line ) && line.Find( ":End", false ) == -1 ) {
					globalImages->AddToPrecacheList( line );
					idImage *image = globalImages->ImageFromFile( line.c_str(), TF_DEFAULT, false, TR_REPEAT, TD_DEFAULT );
					if ( image ) {
						image->Reload( true, false );
						image->levelLoadReferenced = true;
					}
				}
			}
			if ( ReadLine( text, offset, line ) && line.Find( ":Begin", false ) != -1 ) {
				while ( ReadLine( text, offset, line ) && line.Find( ":End", false ) == -1 ) {
					if ( line.Find( ".md5anim", false ) != -1 ) {
						renderModelManager->AddToPrecacheListStr( line );
						animationLib.GetAnim( line.c_str() );
					} else {
						renderModelManager->AddToPrecacheListStr( line );
						idRenderModel *model = renderModelManager->FindModelVenom( line.c_str() );
						if ( model ) {
							model->SetLevelLoadReferenced( true );
						}
					}
				}
			}
			if ( ReadLine( text, offset, line ) && line.Find( ":Begin", false ) != -1 ) {
				while ( ReadLine( text, offset, line ) && line.Find( ":End", false ) == -1 ) {
					collisionModelManager->VenomAddName( line );
					collisionModelManager->LoadModel( line.c_str(), false );
				}
			}
			if ( version > 1 && ReadLine( text, offset, line ) && line.Find( ":Begin", false ) != -1 ) {
				while ( ReadLine( text, offset, line ) && line.Find( ":End", false ) == -1 ) {
					uiManager->VenomAddName( line );
					uiManager->VenomFindGui( line );
				}
			}
		}
	}
	return true;
}

void vxRenderDevice::SetBuffer( int buffer ) {
	static D3DCOLOR xenonClearColor;	// 0x840FAA6C. UNVERIFIED name
						// c60-c63, CONSTANTS_BASE
	static const float vertexShaderConstants[4][4] = {	// 0x82091938
		{ 0.0f, 0.5f, 0.0f, 1.0f },
		{ 1.0f, 0.0f, 0.0f, 1.0f },
		{ 1.0f, 0.02f, 0.0f, 0.0f },
		{ 2.0f, 0.02f, 0.75f, 0.0f },
	};
	D3DVECTOR4 *constants;

	unknown40 = true;
	if ( renderSettings.fillMode == D3DFILL_WIREFRAME ) {
		xenonClearColor = D3DCOLOR_ARGB( 255, 64, 64, 64 );
	} else if ( renderSettings.overrideClearColor ) {
		xenonClearColor = renderSettings.clearColor;
	} else {
		xenonClearColor = 0;
	}
	device->Clear( 0, NULL, D3DCLEAR_TARGET, xenonClearColor, 1.0f, 1 );
	device->BeginScene();
	ApplyGamma( 1.0f );

	device->GpuOwnPixelShaderConstantF( 12, 20 );
	device->BeginPixelShaderConstantF1( 15, &constants, 17 );
	memcpy( constants, pixelShaderConstants, sizeof( pixelShaderConstants ) );
	device->EndPixelShaderConstantF1();
	device->GpuOwnVertexShaderConstantF( 28, 4 );
	device->GpuOwnVertexShaderConstantF( 32, 4 );
	device->GpuOwnVertexShaderConstantF( 40, 4 );
	device->GpuDisownPixelShaderConstantF( 0, 16 );
	SetTextureMatrix( vxIdentityMatrix );
	device->SetVertexShaderConstantF( 60, vertexShaderConstants[0], 4 );
}

/*
================
vxRenderDevice::ClearPrecacheLists

The names of what a map needs are collected again while it loads.
================
*/
int vxRenderDevice::ClearPrecacheLists( const idStr &map ) {
	globalImages->ClearPrecacheList();
	renderModelManager->ClearPrecacheList();
	collisionModelManager->VenomClearNames();
	uiManager->VenomClearNames();
	return 0;
}

/*
================
vxRenderDevice::Present
================
*/
void vxRenderDevice::Present( void ) {
	if ( !unknown40 ) {
		common->Warning( "--- Venom --- Didn't begin scene!!!" );
	}
	if ( videoTexture ) {
		videoTexture->Draw( 0 );
	}
	if ( unknown5D0 ) {
		ResolveTo( 2 );
	}
	unknown40 = false;
	device->GpuDisownVertexShaderConstantF( 40, 4 );
	device->GpuDisownVertexShaderConstantF( 32, 4 );
	device->GpuDisownVertexShaderConstantF( 28, 4 );
	device->GpuDisownPixelShaderConstantF( 12, 20 );
	device->EndScene();
	if ( !unknown5D0 ) {
		device->Present( NULL, NULL, NULL, NULL );
	} else {
		unknown5D0 = false;
	}

	if ( pixelCountFrames ) {
		__int64 pixels = pixelCount;
		pixels <<= 6;
		sprintf( pixelCountBuffer, "%d\n%I64d\n%I64d", pixelCountFrames, pixels, pixels / pixelCountFrames );
		pixelCountText = pixelCountBuffer;
	}
	pixelCount = 0;
	pixelCountFrames = 0;
}

/*
================
vxRenderDevice::StartLoadingScreen

Shows the start up screens while the game loads.
================
*/
void vxRenderDevice::StartLoadingScreen( idSessionLocal *session ) {
	switch ( session->localiseLanguage ) {
		case 0:
			switch ( XGetGameRegion() & 0xFF00 ) {
				case XC_GAME_REGION( EUROPE, 0 ):
					globalImages->legalImage = globalImages->ImageFromFile( "guis/assets/Loading/Legal/English_UK/English_UK.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
					globalImages->loadingTextImage = globalImages->ImageFromFile( "guis/assets/Loading/Loading/English_loadingtext.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
					break;
				default:
					globalImages->legalImage = globalImages->ImageFromFile( "guis/assets/Loading/Legal/English_US/English_US.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
					globalImages->loadingTextImage = globalImages->ImageFromFile( "guis/assets/Loading/Loading/English_loadingtext.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
					break;
			}
			break;
		case 1:
			globalImages->legalImage = globalImages->ImageFromFile( "guis/assets/Loading/Legal/French/French.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			globalImages->loadingTextImage = globalImages->ImageFromFile( "guis/assets/Loading/Loading/French_loadingtext.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			break;
		case 2:
			globalImages->legalImage = globalImages->ImageFromFile( "guis/assets/Loading/Legal/German/German.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			globalImages->loadingTextImage = globalImages->ImageFromFile( "guis/assets/Loading/Loading/German_loadingtext.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			break;
		case 3:
			globalImages->legalImage = globalImages->ImageFromFile( "guis/assets/Loading/Legal/Italian/Italian.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			globalImages->loadingTextImage = globalImages->ImageFromFile( "guis/assets/Loading/Loading/Italian_loadingtext.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			break;
		case 4:
			globalImages->legalImage = globalImages->ImageFromFile( "guis/assets/Loading/Legal/Spanish/Spanish.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			globalImages->loadingTextImage = globalImages->ImageFromFile( "guis/assets/Loading/Loading/Spanish_loadingtext.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			break;
	}
	HANDLE thread = CreateThread( NULL, 0, StartupScreenThread, session, CREATE_SUSPENDED, NULL );
	SetThreadPriority( thread, THREAD_PRIORITY_NORMAL );
	ReleaseThreadOwnership( 0 );
	ResumeThread( thread );
}

/*
================
vxRenderDevice::StartupScreenThread

The legal screen, the company films, then a turning logo until the game is loaded.
================
*/
DWORD WINAPI vxRenderDevice::StartupScreenThread( void *param ) {
	bool fade;
	float angle1, angle2;
	float x, y, w, h, textX, textY, textW, textH;

	XSetThreadProcessor( GetCurrentThread(), 5 );
	renderDevice.loadingScreenActive = true;
	fade = true;
	angle1 = 0.0f;
	angle2 = 0.0f;
	renderDevice.LegalScreen();
	renderDevice.PlayVideo( "Base\\Video\\2KG.wmv", 1, 1.0f, false );
	renderDevice.PlayVideo( "Base\\Video\\3DRealms.wmv", 1, 1.0f, false );
	renderDevice.PlayVideo( "Base\\Video\\HHLogo.wmv", 1, 1.0f, false );
	renderDevice.PlayVideo( "Base\\Video\\VenomLogo.wmv", 1, 1.0f, false );

	if ( r_aspectRatio.GetBool() ) {
		w = renderDevice.width * 0.85f;
		h = renderDevice.height * 0.85f;
		textW = renderDevice.width * 0.41666f;
		textH = renderDevice.height * 0.065f;
		textX = renderDevice.width * 0.5f;
		textY = renderDevice.height * ( 66.41f / 100.0f );
		w *= 0.5625f;
		textW *= 0.5625f;
	} else {
		w = renderDevice.width * 0.85f;
		h = renderDevice.height * 0.01f;
		textW = renderDevice.width * 0.41666f;
		textH = renderDevice.height * 0.065f;
		textX = renderDevice.width * 0.5f;
		textY = renderDevice.height * ( 66.41f / 100.0f );
		h *= 85.0f;
		w *= 0.75f;
		textW *= 0.75f;
	}
	x = renderDevice.width * 0.5f;
	y = renderDevice.height * 0.5f;
	idImage *bird = globalImages->startupBirdImage;
	idImage *spinner = globalImages->startupSpinnerImage;
	idImage *mask = globalImages->loadMaskImage;
	idImage *text = globalImages->loadingTextImage;
	int start = Sys_Milliseconds();

	while ( startupScreensActive && renderDevice.IsPresentBlocked() ) {
		renderDevice.AcquireThreadOwnership( 68305 );
		renderDevice.SetBuffer( 0 );
		renderDevice.SetScreenStates();
		if ( spinner ) {
			renderDevice.device->SetTexture( 0, spinner->texture );
			backEndCache.boundTextures[0] = spinner->texture;
		}
		renderDevice.DrawRotatedQuad( w, h, x, y, angle1, true, 0xFFFFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle1 + 0.8f, true, 0xFFFFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle2, true, 0x44FFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle2 + 0.8f, true, 0x44FFFFFF );
		if ( bird ) {
			renderDevice.device->SetTexture( 0, bird->texture );
			backEndCache.boundTextures[0] = bird->texture;
		}
		renderDevice.DrawRotatedQuad( w, h, x, y, 0.0f, true, 0xFFFFFFFF );
		if ( text ) {
			renderDevice.device->SetTexture( 0, text->texture );
			backEndCache.boundTextures[0] = text->texture;
		}
		renderDevice.DrawRotatedQuad( textW, textH, textX, textY, 0.0f, true, 0xFFFFFFFF );
		if ( fade ) {
			int elapsed = Sys_Milliseconds() - start;
			float fraction = elapsed * ( 1.0f / 3000.0f );
			if ( fraction > 1.0f ) {
				fraction = 1.0f;
			}
			if ( mask && mask->texture ) {
				renderDevice.device->SetTexture( 0, mask->texture );
				backEndCache.boundTextures[0] = mask->texture;
				byte alpha = 255 - (byte)( fraction * 255.0f );
				renderDevice.DrawRotatedQuad( renderDevice.width, renderDevice.height, 0.0f, 0.0f, 0.0f, false, ( alpha << 24 ) | 0x00FFFFFF );
			}
			elapsed = Sys_Milliseconds() - start;
			if ( elapsed >= 3000 ) {
				fade = false;
			}
		}
		angle1 += 0.015f;
		angle2 += 0.024f;
		renderDevice.Present();
		renderDevice.ReleaseThreadOwnership( 68305 );
		Sleep( 5 );
	}
	renderDevice.loadingScreenActive = false;
	ExitThread( 1 );
	return 0;
}

/*
================
vxRenderDevice::LegalScreen

Three seconds, with a short fade from and to black.
================
*/
void vxRenderDevice::LegalScreen( void ) {
	bool fadeIn = true;
	bool fadeOut = false;
	idImage *legal = globalImages->legalImage;
	idImage *black = globalImages->blackImage;
	int start = Sys_Milliseconds();
	int fadeOutStart = 0;
	float elapsed;

	do {
		renderDevice.AcquireThreadOwnership( 0 );
		renderDevice.SetBuffer( 0 );
		int now = Sys_Milliseconds();
		int time = now - start;
		elapsed = time;
		if ( elapsed > 2900.0f ) {
			fadeOut = true;
		}
		renderDevice.SetScreenStates();
		if ( legal && legal->texture ) {
			renderDevice.device->SetTexture( 0, legal->texture );
			backEndCache.boundTextures[0] = legal->texture;
			renderDevice.DrawFullScreenQuad();
		}
		if ( fadeIn || fadeOut ) {
			DWORD color;
			if ( fadeIn ) {
				float fraction = elapsed * 0.01f;
				if ( fraction > 1.0f ) {
					fraction = 1.0f;
				}
				byte alpha = 255 - (byte)( fraction * 255.0f );
				color = ( alpha << 24 ) | 0x00FFFFFF;
			} else {
				if ( fadeOutStart == 0 ) {
					fadeOutStart = now;
				}
				float fraction = ( now - fadeOutStart ) * 0.01f;
				if ( fraction > 1.0f ) {
					fraction = 1.0f;
				}
				color = ( ( (byte)( fraction * 255.0f ) ) << 24 ) | 0x00FFFFFF;
			}
			if ( black && black->texture ) {
				renderDevice.device->SetTexture( 0, black->texture );
				backEndCache.boundTextures[0] = black->texture;
				renderDevice.DrawRotatedQuad( renderDevice.width, renderDevice.height, 0.0f, 0.0f, 0.0f, false, color );
			}
			if ( time >= 100 ) {
				fadeIn = false;
			}
		}
		renderDevice.Present();
		renderDevice.ReleaseThreadOwnership( 0 );
	} while ( elapsed < 3000.0f );
}

/*
================
vxRenderDevice::PurgeLegalImage

The start-up screen's image is not needed any more; main has this inlined. Name UNVERIFIED
================
*/
bool vxRenderDevice::PurgeLegalImage( void ) {				// 0x8274DB30
	renderDevice.device->SetTexture( 0, NULL );
	backEndCache.boundTextures[0] = NULL;
	if ( globalImages->legalImage ) {
		globalImages->legalImage->PurgeImage();
	}
	return true;
}

/*
================
vxRenderDevice::SetColor

The colors are compared bit for bit.
================
*/
void vxRenderDevice::SetColor( float r, float g, float b, float a ) {
	if ( FloatBits( r ) == *(int *)&vertexColor[0] && FloatBits( g ) == *(int *)&vertexColor[1] &&
		 FloatBits( b ) == *(int *)&vertexColor[2] && FloatBits( a ) == *(int *)&vertexColor[3] ) {
		return;
	}
	vertexColor[0] = r;
	vertexColor[1] = g;
	vertexColor[2] = b;
	vertexColor[3] = a;
	device->SetVertexShaderConstantF( 52, vertexColor, 1 );
}

/*
================
vxRenderDevice::BeginShadowPass

Positions only, and no pixel shader.
================
*/
void vxRenderDevice::BeginShadowPass( float *unknown ) {
	SetPositionDecl();
	pixelShaderIndex = -1;
	backEndCache.pixelShader = NULL;
	device->SetPixelShader( NULL );
	ApplyTransforms();
	ApplyRenderStates();
}

/*
================
vxRenderDevice::SetColorMask
================
*/
void vxRenderDevice::SetColorMask( bool r, bool g, bool b, bool a ) {
	backEndCache.a = a;
	backEndCache.r = r;
	backEndCache.g = g;
	backEndCache.b = b;
	renderDevice.SetRenderState( D3DRS_COLORWRITEENABLE, ( r ? D3DCOLORWRITEENABLE_RED : 0 ) | ( g ? D3DCOLORWRITEENABLE_GREEN : 0 ) |
											( b ? D3DCOLORWRITEENABLE_BLUE : 0 ) | ( a ? D3DCOLORWRITEENABLE_ALPHA : 0 ) );
}

/*
================
vxRenderDevice::SetPolygonOffset
================
*/
void vxRenderDevice::SetPolygonOffset( float factor, float units ) {
	renderDevice.depthBias = units * ( 1.0f / 16777216.0f );
	backEndCache.depthBias = renderDevice.depthBias;
	backEndCache.slopeScaleDepthBias = renderDevice.slopeScaleDepthBias;
	do {	// with a plain if the linker inlines the start of this function in its callers, which retail does not have
		if ( !renderDevice.polygonOffsetEnabled ) {
			break;
		}
		renderDevice.SetRenderState( D3DRS_DEPTHBIAS, FloatBits( renderDevice.depthBias ) );
		renderDevice.SetRenderState( D3DRS_SLOPESCALEDEPTHBIAS, FloatBits( renderDevice.slopeScaleDepthBias ) );
	} while ( 0 );
}

/*
================
vxRenderDevice::EnablePolygonOffset
================
*/
void vxRenderDevice::EnablePolygonOffset( BOOL enable ) {
	polygonOffsetEnabled = enable;
	if ( enable ) {
		SetRenderState( D3DRS_DEPTHBIAS, FloatBits( depthBias ) );
		SetRenderState( D3DRS_SLOPESCALEDEPTHBIAS, FloatBits( slopeScaleDepthBias ) );
	} else {
		SetRenderState( D3DRS_DEPTHBIAS, FloatBits( 0.0f ) );
		SetRenderState( D3DRS_SLOPESCALEDEPTHBIAS, FloatBits( 0.0f ) );
	}
}

/*
================
vxRenderDevice::SetAlphaFunc
================
*/
void vxRenderDevice::SetAlphaFunc( D3DCMPFUNC func, float ref ) {
	int alphaRef = (int)( ref * 255.0f );
	if ( alphaRef < 0 ) {
		alphaRef = 0;
	} else if ( alphaRef > 255 ) {
		alphaRef = 255;
	}
	SetRenderState( D3DRS_ALPHAFUNC, func );
	SetRenderState( D3DRS_ALPHAREF, alphaRef );
}

/*
================
vxRenderDevice::SetStencilFunc

Retail sets the mask to 255 whatever is passed (every caller passes 255).
================
*/
void vxRenderDevice::SetStencilFunc( D3DCMPFUNC func, DWORD ref, DWORD mask ) {
	SetRenderState( D3DRS_STENCILFUNC, func );
	SetRenderState( D3DRS_STENCILREF, ref );
	SetRenderState( D3DRS_STENCILMASK, 255 );
}

/*
================
vxRenderDevice::SetStencilOp / SetStencilOpSeparate
================
*/
void vxRenderDevice::SetStencilOp( D3DSTENCILOP fail, D3DSTENCILOP zfail, D3DSTENCILOP pass ) {
	SetRenderState( D3DRS_STENCILFAIL, fail );
	SetRenderState( D3DRS_STENCILZFAIL, zfail );
	SetRenderState( D3DRS_STENCILPASS, pass );
}

void vxRenderDevice::SetStencilOpSeparate( D3DSTENCILOP fail, D3DSTENCILOP zfail, D3DSTENCILOP pass, D3DSTENCILOP backFail, D3DSTENCILOP backZFail, D3DSTENCILOP backPass ) {
	SetRenderState( D3DRS_STENCILFAIL, fail );
	SetRenderState( D3DRS_STENCILZFAIL, zfail );
	SetRenderState( D3DRS_STENCILPASS, pass );
	SetRenderState( D3DRS_CCW_STENCILFAIL, backFail );
	SetRenderState( D3DRS_CCW_STENCILZFAIL, backZFail );
	SetRenderState( D3DRS_CCW_STENCILPASS, backPass );
}

/*
================
vxRenderDevice::Clear
================
*/
void vxRenderDevice::Clear( DWORD flags, D3DCOLOR color, float z, DWORD stencil ) {
	// z is not used: retail always clears depth to 1
	if ( renderSettings.fillMode == D3DFILL_WIREFRAME ) {
		device->Clear( 0, NULL, flags, D3DCOLOR_ARGB( 255, 64, 64, 64 ), 1.0f, stencil );
	} else if ( renderSettings.overrideClearColor ) {
		device->Clear( 0, NULL, flags, renderSettings.clearColor, 1.0f, stencil );
	} else {
		device->Clear( 0, NULL, flags, color, 1.0f, stencil );
	}
}

/*
================
vxRenderDevice::UnbindTextures
================
*/
void vxRenderDevice::UnbindTextures( void ) {
	for ( int i = 0; i < 8; i++ ) {
		if ( backEndCache.boundTextures[i] ) {
			device->SetTexture( i, NULL );
		}
		backEndCache.boundImages[i] = NULL;
		backEndCache.boundTextures[i] = NULL;
	}
}

/*
================
vxRenderDevice::UnbindTexture
================
*/
void vxRenderDevice::UnbindTexture( int unit ) {
	if ( device ) {
		if ( backEndCache.boundTextures[unit] ) {
			device->SetTexture( unit, NULL );
		}
		backEndCache.boundImages[unit] = NULL;
		backEndCache.boundTextures[unit] = NULL;
	}
}

/*
================
vxRenderDevice::SetSamplerState
================
*/
void vxRenderDevice::SetSamplerState( int sampler, DWORD value, D3DSAMPLERSTATETYPE state ) {
	switch ( state ) {
		case D3DSAMP_MINFILTER:
			if ( samplerStates[sampler][0] != value ) {
				samplerStates[sampler][0] = value;
				device->SetSamplerState( sampler, D3DSAMP_MINFILTER, value );
			}
			break;
		case D3DSAMP_MAGFILTER:
			if ( samplerStates[sampler][1] != value ) {
				samplerStates[sampler][1] = value;
				device->SetSamplerState( sampler, D3DSAMP_MAGFILTER, value );
			}
			break;
		case D3DSAMP_MIPFILTER:
			if ( samplerStates[sampler][2] != value ) {
				samplerStates[sampler][2] = value;
				device->SetSamplerState( sampler, D3DSAMP_MIPFILTER, value );
			}
			break;
		case D3DSAMP_ADDRESSU:
			if ( samplerStates[sampler][3] != value ) {
				samplerStates[sampler][3] = value;
				device->SetSamplerState( sampler, D3DSAMP_ADDRESSU, value );
			}
			break;
		case D3DSAMP_ADDRESSV:
			if ( samplerStates[sampler][4] != value ) {
				samplerStates[sampler][4] = value;
				device->SetSamplerState( sampler, D3DSAMP_ADDRESSV, value );
			}
			break;
		case D3DSAMP_ADDRESSW:
			if ( samplerStates[sampler][5] != value ) {
				samplerStates[sampler][5] = value;
				device->SetSamplerState( sampler, D3DSAMP_ADDRESSW, value );
			}
			break;
		case D3DSAMP_BORDERCOLOR:
			if ( samplerStates[sampler][6] != value ) {
				samplerStates[sampler][6] = value;
				device->SetSamplerState( sampler, D3DSAMP_BORDERCOLOR, value );
			}
			break;
		case D3DSAMP_MIPMAPLODBIAS:
			if ( samplerStates[sampler][7] != value ) {
				samplerStates[sampler][7] = value;
				device->SetSamplerState( sampler, D3DSAMP_MIPMAPLODBIAS, value );
			}
			break;
		case D3DSAMP_MAXANISOTROPY:
			if ( samplerStates[sampler][8] != value ) {
				samplerStates[sampler][8] = value;
				device->SetSamplerState( sampler, D3DSAMP_MAXANISOTROPY, value );
			}
			break;
	}
}

/*
================
vxRenderDevice::SetSamplerStates

Applies a bound image's sampler states, skipping the ones the sampler already has.
================
*/
void vxRenderDevice::SetSamplerStates( int unit, idImage *image ) {
	if ( unit > 7 || !image ) {
		return;
	}
	if ( samplerStates[unit][0] != image->minFilter ) {
		samplerStates[unit][0] = image->minFilter;
		device->SetSamplerState( unit, D3DSAMP_MINFILTER, image->minFilter );
	}
	if ( samplerStates[unit][1] != image->magFilter ) {
		samplerStates[unit][1] = image->magFilter;
		device->SetSamplerState( unit, D3DSAMP_MAGFILTER, image->magFilter );
	}
	if ( samplerStates[unit][2] != image->mipFilter ) {
		samplerStates[unit][2] = image->mipFilter;
		device->SetSamplerState( unit, D3DSAMP_MIPFILTER, image->mipFilter );
	}
	if ( samplerStates[unit][3] != image->addressU ) {
		samplerStates[unit][3] = image->addressU;
		device->SetSamplerState( unit, D3DSAMP_ADDRESSU, image->addressU );
	}
	if ( samplerStates[unit][4] != image->addressV ) {
		samplerStates[unit][4] = image->addressV;
		device->SetSamplerState( unit, D3DSAMP_ADDRESSV, image->addressV );
	}
	if ( samplerStates[unit][5] != image->addressW ) {
		samplerStates[unit][5] = image->addressW;
		device->SetSamplerState( unit, D3DSAMP_ADDRESSW, image->addressW );
	}
	if ( samplerStates[unit][6] != image->borderColor ) {
		samplerStates[unit][6] = image->borderColor;
		device->SetSamplerState( unit, D3DSAMP_BORDERCOLOR, image->borderColor );
	}
	if ( samplerStates[unit][7] != image->mipMapLodBias ) {
		samplerStates[unit][7] = image->mipMapLodBias;
		device->SetSamplerState( unit, D3DSAMP_MIPMAPLODBIAS, image->mipMapLodBias );
	}
	if ( samplerStates[unit][8] != image->maxAnisotropy ) {
		samplerStates[unit][8] = image->maxAnisotropy;
		device->SetSamplerState( unit, D3DSAMP_MAXANISOTROPY, image->maxAnisotropy );
	}
}

/*
================
vxRenderDevice::ResolveTo

XENON: resolves the render target into one of the device's textures. Name UNVERIFIED (0x82748528).
================
*/
void vxRenderDevice::ResolveTo( int target ) {
	D3DTexture *texture;
	if ( target == 0 ) {
		texture = unknownTexture5D4;
	} else if ( target == 1 ) {
		texture = unknownTexture5D8;
	} else {
		texture = resolveTexture;
	}
	device->Resolve( 0, NULL, texture, NULL, 0, 0, NULL, 0.0f, 0, NULL );
}

/*
================
vxRenderDevice::DrawGeometry

XENON: draws a surface's prebuilt geometry as a triangle list. Name UNVERIFIED (0x82748470).
================
*/
void vxRenderDevice::DrawGeometry( const srfTriangles_t *tri, D3DPRIMITIVETYPE type ) {
	if ( !tri->xenonVertexes.buffer || !tri->xenonIndexes.buffer ) {
		return;
	}
	if ( currentVertexBuffer != tri->xenonVertexes.buffer ) {
		device->SetStreamSource( 0, tri->xenonVertexes.buffer, 0, tri->xenonVertexes.stride );
		currentVertexBuffer = tri->xenonVertexes.buffer;
	}
	if ( currentIndexBuffer != tri->xenonIndexes.buffer ) {
		device->SetIndices( tri->xenonIndexes.buffer );
		currentIndexBuffer = tri->xenonIndexes.buffer;
	}
	device->DrawIndexedPrimitive( type, tri->xenonIndexes.baseVertexIndex, 0, 0,
										tri->xenonIndexes.startIndex, tri->xenonIndexes.primitiveCount );
}

/*
================
vxRenderDevice::AcquireThreadOwnership
================
*/
bool vxRenderDevice::AcquireThreadOwnership( int owner ) {
	if ( !deviceThreadOwnership ) {
		return false;
	}
	DWORD threadId = GetCurrentThreadId();
	if ( threadId != ownerThreadId ) {
		EnterCriticalSection( &deviceOwnershipLock );
		threadOwned = true;
		ownerId = owner;
		ownerThreadId = threadId;
		device->AcquireThreadOwnership();
	}
	return true;
}

/*
================
vxRenderDevice::ReleaseThreadOwnership
================
*/
bool vxRenderDevice::ReleaseThreadOwnership( int owner ) {
	DWORD threadId = GetCurrentThreadId();
	if ( ownerId != owner ) {
		return false;
	}
	if ( threadId != ownerThreadId ) {
		return false;
	}
	ownerThreadId = 0;
	threadOwned = false;
	device->ReleaseThreadOwnership();
	Sleep( 0 );
	LeaveCriticalSection( &deviceOwnershipLock );
	return true;
}

/*
================
vxRenderDevice::DepthRangeNormal / DepthRangeModel / DepthRangeWeapon

XENON: the depth ranges qglDepthRange set for the depth hacks. (0x827482E0, 0x82748310, 0x82748340)
================
*/
void vxRenderDevice::DepthRangeNormal( void ) {
	viewport.MinZ = 0.0f;
	viewport.MaxZ = 1.0f;
	device->SetViewport( &viewport );
}

void vxRenderDevice::DepthRangeWeapon( void ) {
	viewport.MinZ = 0.0f;
	viewport.MaxZ = 0.5f;
	device->SetViewport( &viewport );
}

void vxRenderDevice::DepthRangeModel( void ) {
	viewport.MinZ = 0.0f;
	viewport.MaxZ = 1.0f;
	device->SetViewport( &viewport );
}

/*
================
vxRenderDevice::SetViewport

XENON: keeps the viewport size; the origin is not used. (0x827482C8)
================
*/
void vxRenderDevice::SetViewport( int x, int y, int w, int h ) {
	viewportWidth = w;
	viewportHeight = h;
}

/*
================
vxRenderDevice::SetScissor

Takes an OpenGL-style rectangle (origin at the bottom left), x == 32000 means none.
================
*/
void vxRenderDevice::SetScissor( int x, int y, int w, int h ) {
	if ( !renderSettings.useScissor ) {
		return;
	}
	if ( x == 32000 ) {
		return;
	}
	if ( w < 0 || h < 0 ) {
		return;
	}

	RECT rect;
	rect.left = x;
	rect.right = x + w;
	rect.bottom = height - y;
	rect.top = height - y - h;
	if ( rect.left < 0 ) {
		rect.left = 0;
	}
	if ( rect.right > width ) {
		rect.right = width;
	}
	if ( rect.top < 0 ) {
		rect.top = 0;
	}
	if ( rect.bottom > height ) {
		rect.bottom = height;
	}
	device->SetScissorRect( &rect );
}

/*
================
vxRenderDevice::CopyToDynamicBuffers

XENON: copies a surface's vertexes and indexes into the current dynamic rings and points its
geometry at them. Returns false when either ring is full. Name UNVERIFIED (0x82748020).
================
*/
bool vxRenderDevice::CopyToDynamicBuffers( srfTriangles_t *tri ) {
	bool ok = true;

	if ( vertexLocked ) {
		if ( vertexBuffers[vertexCurrent].used + tri->numVerts < vertexCapacity ) {
			tri->xenonVertexes.firstVertex = vertexBuffers[vertexCurrent].used;
			tri->xenonVertexes.buffer = vertexBuffers[vertexCurrent].buffer;
			tri->xenonVertexes.numVertexes = tri->numVerts;
			tri->xenonVertexes.stride = vertexBuffers[vertexCurrent].stride;
			memcpy( vertexMapped, tri->verts, tri->numVerts * sizeof( idDrawVert ) );
			vertexMapped = (byte *)vertexMapped + tri->numVerts * sizeof( idDrawVert );
			vertexBuffers[vertexCurrent].used += tri->numVerts;
		} else {
			ok = false;
			tri->xenonVertexes.buffer = NULL;
		}
	}

	if ( indexLocked ) {
		if ( indexBuffers[indexCurrent].used + tri->numIndexes < indexCapacity ) {
			tri->xenonIndexes.indexSize = sizeof( glIndex_t );
			tri->xenonIndexes.buffer = indexBuffers[indexCurrent].buffer;
			tri->xenonIndexes.numIndexes = tri->numIndexes;
			tri->xenonIndexes.startIndex = indexBuffers[indexCurrent].used;
			tri->xenonIndexes.primitiveCount = tri->numIndexes / 3;
			tri->xenonIndexes.baseVertexIndex = tri->xenonVertexes.firstVertex;
			memcpy( indexMapped, tri->indexes, tri->numIndexes * sizeof( glIndex_t ) );
			indexBuffers[indexCurrent].used += tri->numIndexes;
			indexMapped = (byte *)indexMapped + tri->numIndexes * sizeof( glIndex_t );
		} else {
			ok = false;
			tri->xenonIndexes.buffer = NULL;
		}
	}

	return ok;
}

/*
================
vxRenderDevice::CreateDynamicBuffers

XENON: creates the dynamic vertex, index and shadow vertex rings. The index and shadow rings get
the same number of buffers; numShadowBuffers is not used. Name UNVERIFIED (0x82747D70).
================
*/
void vxRenderDevice::CreateDynamicBuffers( int numVerts, int numVertexBuffers, int numIndexes, int numIndexBuffers, int numShadowVerts, int numShadowBuffers ) {
	int vertexBytes = numVerts * sizeof( idDrawVert );
	int indexBytes = numIndexes * sizeof( glIndex_t );
	int shadowBytes = numShadowVerts * sizeof( shadowCache_t );
	int i;

	vertexRingSize = numVerts;
	indexRingSize = numIndexes;
	shadowRingSize = numShadowVerts;
	vertexCount = indexCount = shadowCount = 0;
	vertexCurrent = indexCurrent = shadowCurrent = batchIndexCurrent = 0;
	memset( vertexBuffers, 0, sizeof( vertexBuffers ) );
	memset( indexBuffers, 0, sizeof( indexBuffers ) );
	memset( shadowBuffers, 0, sizeof( shadowBuffers ) );
	memset( batchIndexBuffers, 0, sizeof( batchIndexBuffers ) );

	for ( i = 0 ; i < numVertexBuffers ; i++ ) {
		if ( SUCCEEDED( device->CreateVertexBuffer( vertexBytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &vertexBuffers[i].buffer, NULL ) ) ) {
			numVertexStreams++;
			vertexStreamMemory += vertexBytes;
			vertexMapped = NULL;
			vertexBuffers[i].unknown04 = 0;
			vertexBuffers[i].used = 0;
			vertexBufferSize = vertexBytes;
			vertexCapacity = numVerts;
			vertexBuffers[i].bytes = vertexBytes;
			vertexBuffers[i].stride = sizeof( idDrawVert );
			vertexCount++;
		} else {
			common->FatalError( "Unable to Create Dynamic Vertex Buffers, Check Memory Status\n" );
		}
	}

	for ( i = 0 ; i < numIndexBuffers ; i++ ) {
		if ( SUCCEEDED( device->CreateIndexBuffer( indexBytes, D3DUSAGE_WRITEONLY, D3DFMT_INDEX32, D3DPOOL_DEFAULT, &indexBuffers[i].buffer, NULL ) ) ) {
			numIndexStreams++;
			indexStreamMemory += indexBytes;
			indexBuffers[i].indexSize = sizeof( glIndex_t );
			indexBuffers[i].used = 0;
			indexBufferSize = indexBytes;
			indexCapacity = numIndexes;
			indexBuffers[i].bytes = indexBytes;
			indexCount++;
		} else {
			common->FatalError( "Unable to Create Dynamic Index Buffers, Check Memory Status\n" );
		}
	}

	for ( i = 0 ; i < numIndexBuffers ; i++ ) {
		if ( SUCCEEDED( device->CreateVertexBuffer( shadowBytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &shadowBuffers[i].buffer, NULL ) ) ) {
			numVertexStreams++;
			vertexStreamMemory += shadowBytes;
			shadowMapped = NULL;
			shadowBuffers[i].unknown04 = 0;
			shadowBuffers[i].used = 0;
			shadowBufferSize = shadowBytes;
			shadowCapacity = numShadowVerts;
			shadowBuffers[i].bytes = shadowBytes;
			shadowBuffers[i].stride = sizeof( shadowCache_t );
			shadowCount++;
		} else {
			common->FatalError( "Unable to Create Dynamic Shadow Buffers, Check Memory Status\n" );
		}
	}
}

void vxRenderDevice::AllocVertexes( int numVerts, vxVertexStream_t *stream, void **mapped ) {
	int used = vertexBuffers[vertexCurrent].used;
	int full = ( used + numVerts ) * vertexBuffers[vertexCurrent].stride >= vertexBuffers[vertexCurrent].bytes;
	if ( vertexLocked ) {
		if ( !full ) {
			*mapped = vertexMapped;
			stream->firstVertex = used;
			stream->buffer = vertexBuffers[vertexCurrent].buffer;
			stream->numVertexes = numVerts;
			stream->stride = vertexBuffers[vertexCurrent].stride;
			vertexMapped = (byte *)vertexMapped + numVerts * sizeof( idDrawVert );
			vertexBuffers[vertexCurrent].used += numVerts;
			return;
		}
	}
	if ( full ) {
		vertexUsedTotal += numVerts;
	}
	*mapped = NULL;
	stream->buffer = NULL;
}

void vxRenderDevice::AllocIndexes( int numIndexes, vxIndexStream_t *stream, void **mapped ) {
	int used = indexBuffers[indexCurrent].used;
	int full = ( used + numIndexes ) * (int)sizeof( glIndex_t ) >= indexBuffers[indexCurrent].bytes;
	if ( indexLocked ) {
		if ( !full ) {
			*mapped = indexMapped;
			stream->indexSize = sizeof( glIndex_t );
			stream->buffer = indexBuffers[indexCurrent].buffer;
			stream->numIndexes = numIndexes;
			stream->startIndex = indexBuffers[indexCurrent].used;
			stream->primitiveCount = numIndexes / 3;
			indexBuffers[indexCurrent].used += numIndexes;
			indexMapped = (byte *)indexMapped + numIndexes * sizeof( glIndex_t );
			return;
		}
	}
	if ( full ) {
		indexUsedTotal += numIndexes;
	}
	*mapped = NULL;
	stream->buffer = NULL;
}

/*
================
vxRenderDevice::AllocShadowVertexes / AllocIndexes / AllocVertexes

XENON: hand out room in the current dynamic ring buffer: the stream is pointed at it and *mapped
gets the locked pointer to write to. When the ring is not locked or is full, both come back NULL
(a full ring adds the request to the used total). Names UNVERIFIED (0x82747A48, 0x82747B50,
0x82747C78).
================
*/
void vxRenderDevice::AllocShadowVertexes( int numVerts, vxVertexStream_t *stream, void **mapped ) {
	int used = shadowBuffers[shadowCurrent].used;
	int full = ( used + numVerts ) * shadowBuffers[shadowCurrent].stride >= shadowBuffers[shadowCurrent].bytes;
	if ( shadowLocked ) {
		if ( !full ) {
			*mapped = shadowMapped;
			stream->firstVertex = used;
			stream->buffer = shadowBuffers[shadowCurrent].buffer;
			stream->numVertexes = numVerts;
			stream->stride = shadowBuffers[shadowCurrent].stride;
			shadowMapped = (byte *)shadowMapped + numVerts * sizeof( shadowCache_t );
			int &total = shadowBuffers[shadowCurrent].used;
			total += numVerts;
			return;
		}
	}
	if ( full ) {
		shadowUsedTotal += numVerts;
	}
	*mapped = NULL;
	stream->buffer = NULL;
}

/*
================
vxRenderDevice::AddBatch

XENON: queues a batch, growing the queue by doubling (32 to start). Name UNVERIFIED (0x827479B8).
================
*/
void vxRenderDevice::AddBatch( srfTriangles_t *tri ) {
	if ( batches.num >= batches.max ) {
		batches.max = batches.max ? batches.max * 2 : 32;
		batches.list = (srfTriangles_t **)realloc( batches.list, batches.max * sizeof( srfTriangles_t * ) );
	}
	batches.list[batches.num] = tri;
	batches.num++;
}

/*
================
vxRenderDevice::RemoveBatch

XENON: takes a batch off the queue, moving the last one into its place. Name UNVERIFIED (0x82747950).
================
*/
void vxRenderDevice::RemoveBatch( srfTriangles_t *tri ) {
	unsigned int i;
	for ( i = 0 ; i < batches.num ; i++ ) {
		if ( tri == batches.list[i] ) {
			break;
		}
	}
	if ( i < batches.num ) {
		batches.num--;
		batches.list[i] = batches.list[batches.num];
	}
}

/*
================
vxRenderDevice::CreateBatchIndexBuffers

XENON: creates the ring of 32-bit index buffers the light batches are copied into. Name UNVERIFIED
(0x82747868).
================
*/
void vxRenderDevice::CreateBatchIndexBuffers( int numIndexes, int count ) {
	batchIndexCapacity = numIndexes;
	if ( !device ) {
		return;
	}
	int bytes = numIndexes * sizeof( glIndex_t );
	batchIndexCount = 0;
	if ( bytes <= 0 || count <= 0 ) {
		return;
	}
	for ( int i = 0 ; i < count ; i++ ) {
		if ( SUCCEEDED( device->CreateIndexBuffer( bytes, D3DUSAGE_WRITEONLY, D3DFMT_INDEX32, D3DPOOL_DEFAULT, &batchIndexBuffers[i].buffer, NULL ) ) ) {
			numIndexStreams++;
			indexStreamMemory += bytes;
			batchIndexBuffers[i].indexSize = sizeof( glIndex_t );
			batchIndexBuffers[i].used = 0;
			batchIndexBufferSize = bytes;
			batchIndexBuffers[i].bytes = bytes;
			batchIndexCount++;
		} else {
			common->FatalError( "Unable to Create LightTri Buffers!\n" );
		}
	}
}

/*
================
vxRenderDevice::LockDynamicBuffers
================
*/
void vxRenderDevice::LockDynamicBuffers( void ) {

	ResetStreams();

	vertexBuffers[vertexCurrent].buffer->Lock( 0, 0, &vertexMapped, 0 );
	vertexLocked = 1;
	vertexBuffers[vertexCurrent].used = 0;

	shadowBuffers[shadowCurrent].buffer->Lock( 0, 0, &shadowMapped, 0 );
	shadowLocked = 1;
	shadowBuffers[shadowCurrent].used = 0;

	indexBuffers[indexCurrent].buffer->Lock( 0, 0, &indexMapped, 0 );
	indexBuffers[indexCurrent].used = 0;
	indexLocked = 1;
}

/*
================
vxRenderDevice::UnlockDynamicBuffers
================
*/
void vxRenderDevice::UnlockDynamicBuffers( void ) {
	int total;

	vertexLocked = 0;
	shadowLocked = 0;
	indexLocked = 0;

	vertexBuffers[vertexCurrent].buffer->Unlock();
	vertexPercent = ( ( vertexBuffers[vertexCurrent].used * sizeof( idDrawVert ) ) * ( 100.0f / vertexBufferSize ) );
	total = vertexBuffers[vertexCurrent].used + vertexUsedTotal;
	if ( vertexPeak < total ) {
		vertexPeak = total;
		vertexPeakReached = true;
	}
	vertexUsedTotal = 0;

	shadowBuffers[shadowCurrent].buffer->Unlock();
	shadowPercent = ( shadowBuffers[shadowCurrent].used * sizeof( shadowCache_t ) ) * ( 100.0f / shadowBufferSize );
	total = shadowBuffers[shadowCurrent].used + shadowUsedTotal;
	if ( shadowPeak < total ) {
		shadowPeak = total;
		shadowPeakReached = true;
	}
	shadowUsedTotal = 0;

	indexBuffers[indexCurrent].buffer->Unlock();
	indexPercent = ( indexBuffers[indexCurrent].used * 4 ) * ( 100.0f / indexBufferSize );
	if ( indexPeak < indexBuffers[indexCurrent].used + indexUsedTotal ) {
		indexPeak = indexBuffers[indexCurrent].used + indexUsedTotal;
		indexPeakReached = true;
	}
	indexUsedTotal = 0;
}

/*
================
vxRenderDevice::FlushIndexBatches

Copies the indexes of the batches queued this frame into the batch index ring, then moves
every dynamic ring on to its next buffer.
================
*/
void vxRenderDevice::FlushIndexBatches( void ) {

	if ( !batchIndexBuffers[batchIndexCurrent].buffer ) {
		return;
	}
	if ( batchIndexLocked != 0 ) {
		return;
	}
	if ( !batches.num ) {
		return;
	}

	if ( currentIndexBuffer == batchIndexBuffers[batchIndexCurrent].buffer ) {
		device->SetIndices( NULL );
		currentIndexBuffer = NULL;
	}

	batchIndexBuffers[batchIndexCurrent].buffer->Lock( 0, 0, &batchIndexMapped, 0 );
	batchIndexBuffers[batchIndexCurrent].used = 0;

	int offset = 0;
	for ( int i = batches.num - 1; i >= 0; i-- ) {
		srfTriangles_t *tri = batches.list[i];
		if ( renderSettings.useIndexBatches ) {
			if ( tri->ambientSurface && tri->numIndexes * 4 + offset < batchIndexBufferSize ) {
				int num = tri->numIndexes;
				memcpy( batchIndexMapped, tri->indexes, num * 4 );
				tri->xenonIndexes.buffer = batchIndexBuffers[batchIndexCurrent].buffer;
				tri->xenonIndexes.indexSize = sizeof( glIndex_t );
				tri->xenonIndexes.unknown08 = 0;
				tri->xenonIndexes.numIndexes = num;
				tri->xenonIndexes.primitiveCount = num / 3;
				tri->xenonIndexes.startIndex = batchIndexBuffers[batchIndexCurrent].used;
				tri->xenonIndexes.baseVertexIndex = tri->ambientSurface->xenonIndexes.baseVertexIndex;
				memcpy( &tri->xenonVertexes, &tri->ambientSurface->xenonVertexes, sizeof( tri->xenonVertexes ) );
				tri->bufferUsage = 2;
				batchIndexBuffers[batchIndexCurrent].used += num;
				offset += num * 4;
				batchIndexMapped = (byte *)batchIndexMapped + num * 4;
			} else if ( tri->ambientSurface ) {
				batchIndexUsedTotal += tri->numIndexes;
			}
		} else {
			tri->xenonVertexes.buffer = NULL;
			tri->xenonIndexes.buffer = NULL;
		}
	}

	batchIndexPercent = ( batchIndexBuffers[batchIndexCurrent].used * 4 ) * ( 100.0f / batchIndexBufferSize );
	if ( batchIndexPeak < batchIndexBuffers[batchIndexCurrent].used + batchIndexUsedTotal ) {
		batchIndexPeak = batchIndexBuffers[batchIndexCurrent].used + batchIndexUsedTotal;
		batchIndexPeakReached = true;
	}
	batchIndexUsedTotal = 0;
	batchIndexBuffers[batchIndexCurrent].buffer->Unlock();

	if ( ++vertexCurrent >= vertexCount ) {
		vertexCurrent = 0;
	}
	if ( ++indexCurrent >= indexCount ) {
		indexCurrent = 0;
	}
	if ( ++shadowCurrent >= shadowCount ) {
		shadowCurrent = 0;
	}
	if ( ++batchIndexCurrent >= batchIndexCount ) {
		batchIndexCurrent = 0;
	}
}

/*
================
vxRenderDevice::CreateVertexStream

XENON: creates the vertex buffer for a model's geometry. Name UNVERIFIED (0x827477D0).
================
*/
bool vxRenderDevice::CreateVertexStream( vxVertexStream_t *stream ) {
	if ( device && stream ) {
		int bytes = stream->numVertexes * sizeof( idDrawVert );
		stream->stride = sizeof( idDrawVert );
		device->CreateVertexBuffer( bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &stream->buffer, NULL );
		if ( stream->buffer ) {
			numVertexStreams++;
			vertexStreamMemory += bytes;
			stream->bytes = bytes;
			stream->loaded = true;
			return true;
		}
	}
	return false;
}

/*
================
vxRenderDevice::CreateShadowVertexStream

XENON: creates a vertex buffer of 16-byte shadow vertexes. Name UNVERIFIED (0x82747738).
================
*/
bool vxRenderDevice::CreateShadowVertexStream( vxVertexStream_t *stream ) {
	if ( device && stream ) {
		int bytes = stream->numVertexes * sizeof( shadowCache_t );
		stream->stride = sizeof( shadowCache_t );
		device->CreateVertexBuffer( bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &stream->buffer, NULL );
		if ( stream->buffer ) {
			numVertexStreams++;
			vertexStreamMemory += bytes;
			stream->bytes = bytes;
			stream->loaded = true;
			return true;
		}
	}
	return false;
}

/*
================
vxRenderDevice::ReleaseVertexStream
================
*/
void vxRenderDevice::ReleaseVertexStream( vxVertexStream_t *stream ) {		// 0x827476D0
	if ( stream ) {
		if ( stream->buffer ) {
			stream->buffer->Release();
			stream->buffer = NULL;
			numVertexStreams--;
			vertexStreamMemory -= stream->bytes;
		}
		stream->firstVertex = -1;
		stream->numVertexes = -1;
		stream->loaded = false;
	}
}

/*
================
vxRenderDevice::CreateIndexStream

XENON: creates the index buffer for a model's geometry, 16-bit unless there are more than 65536
indexes. Name UNVERIFIED (0x82747618).
================
*/
bool vxRenderDevice::CreateIndexStream( vxIndexStream_t *stream ) {
	if ( device && stream ) {
		stream->indexSize = ( stream->numIndexes > 0x10000 ) ? 4 : 2;
		D3DFORMAT format = ( stream->indexSize == 2 ) ? D3DFMT_INDEX16 : D3DFMT_INDEX32;
		int bytes = stream->numIndexes * stream->indexSize;
		device->CreateIndexBuffer( bytes, D3DUSAGE_WRITEONLY, format, D3DPOOL_DEFAULT, &stream->buffer, NULL );
		if ( stream->buffer ) {
			numIndexStreams++;
			indexStreamMemory += bytes;
			stream->bytes = bytes;
			stream->loaded = true;
			return true;
		}
	}
	return false;
}

/*
================
vxRenderDevice::ReleaseIndexStream

XENON: frees a model's index stream. Name UNVERIFIED (0x82747590).
================
*/
bool vxRenderDevice::ReleaseIndexStream( vxIndexStream_t *stream ) {
	if ( stream ) {
		if ( stream->buffer ) {
			stream->buffer->Release();
			stream->buffer = NULL;
			numIndexStreams--;
			indexStreamMemory -= stream->bytes;
		}
		stream->loaded = false;
		stream->indexSize = -1;
		stream->unknown08 = -1;
		stream->numIndexes = -1;
		stream->primitiveCount = -1;
		stream->startIndex = -1;
		return true;
	}
	return false;
}

/*
================
vxRenderDevice::ResetStreams
================
*/
void vxRenderDevice::ResetStreams( void ) {
	currentVertexBuffer = NULL;
	currentIndexBuffer = NULL;
	device->SetStreamSource( 0, NULL, 0, 0 );
	device->SetIndices( NULL );
}

/*
================
vxRenderDevice::MipLevels

Interface images, sky boxes and very long textures have no mip maps.
================
*/
int vxRenderDevice::MipLevels( const idImage *image, int width, int height ) {
	if ( image->imgName.Find( "fonts/", false ) != -1 ||
			image->imgName.Find( "guis/assets/", false ) != -1 ||
			image->imgName.Find( "textures/interface/", false ) != -1 ||
			image->imgName.Find( "textures/sfx/lagometer", false ) != -1 ||
			image->imgName.Find( "textures/sfx/hurtview", false ) != -1 ||
			image->imgName.Find( "textures/sfx/spiritview_fx", false ) != -1 ||
			image->imgName.Find( "textures/sfx/deathview_mask", false ) != -1 ||
			image->imgName.Find( "bigchars", false ) != -1 ||
			image->imgName.Find( "env/", false ) != -1 ||
			( width / height > 4 && width > 64 ) ||
			( height / width > 4 && height > 64 ) ) {
		return 1;
	}

	int levels = 1;
	int w = width;
	int h = height;
	while ( w > 1 || h > 1 ) {
		w >>= 1;
		h >>= 1;
		levels++;
	}
	if ( image->imgName.Find( "textures/tech_trim/hexgrid", true ) != -1 && levels > 4 ) {
		return levels - 4;
	}
	return levels;
}

/*
================
vxRenderDevice::CreateTexture / CreateCubeTexture

Create an image's texture (any previous one is released first) and count it in the totals.
================
*/
void vxRenderDevice::CreateTexture( int width, int height, int levels, idImage *image, D3DFORMAT format, BOOL flag ) {
	if ( image->texture ) {
		ReleaseTexture( image );
	}
	if ( SUCCEEDED( device->CreateTexture( width, height, levels, 0, format, D3DPOOL_MANAGED, (D3DTexture **)&image->texture, NULL ) ) ) {
		image->d3dWidth = width;
		image->d3dMemory = 0;
		image->d3dHeight = height;
		image->d3dLevels = image->texture->GetLevelCount();
		textureMemory += image->d3dMemory;
		numTextures++;
		if ( image->unknown49 ) {
			numTextures49++;
			textureMemory49 += image->d3dMemory;
		} else if ( flag ) {
			numTexturesNot4A++;
		} else {
			numTextures4A++;
		}
	} else {
		common->Warning( "--- Venom --- Failed to Create Texture! - Check Available Memory with Shift & D...", "Error" );
	}
}

/*
================
vxRenderDevice::ReleaseTexture / ReleaseTexture4

Releases one of an image's two textures and takes it out of the totals.
================
*/
void vxRenderDevice::ReleaseTexture( idImage *image ) {
	if ( device && image && image->texture ) {
		image->texture->Release();
		image->texture = NULL;
		textureMemory -= image->d3dMemory;
		numTextures--;
		if ( image->unknown49 ) {
			numTextures49--;
			textureMemory49 -= image->d3dMemory;
		}
		if ( image->unknown4A ) {
			numTextures4A--;
		} else {
			numTexturesNot4A--;
		}
		image->d3dMemory = 0;
	}
}

void vxRenderDevice::CreateCubeTexture( int size, int levels, idImage *image, D3DFORMAT format, BOOL flag ) {
	if ( image->texture4 ) {
		ReleaseTexture4( image );
	}
	if ( SUCCEEDED( device->CreateCubeTexture( size, levels, 0, format, D3DPOOL_MANAGED, (D3DCubeTexture **)&image->texture4, NULL ) ) ) {
		image->d3dLevels = levels;
		image->d3dWidth = size;
		image->d3dHeight = size;
		image->d3dMemory = 0;
		numTextures++;
		if ( image->unknown49 ) {
			numTextures49++;
			textureMemory49 += image->d3dMemory;
		} else if ( flag ) {
			numTexturesNot4A++;
		} else {
			numTextures4A++;
		}
	} else {
		common->Warning( "--- Venom --- Failed to Create Cube Texture! - Check Available Memory with Shift & D..." );
	}
}

void vxRenderDevice::ReleaseTexture4( idImage *image ) {
	if ( device && image && image->texture4 ) {
		image->texture4->Release();
		image->texture4 = NULL;
		textureMemory -= image->d3dMemory;
		numTextures--;
		if ( image->unknown49 ) {
			numTextures49--;
			textureMemory49 -= image->d3dMemory;
		}
		if ( image->unknown4A ) {
			numTextures4A--;
		} else {
			numTexturesNot4A--;
		}
		image->d3dMemory = 0;
	}
}

/*
================
vxRenderDevice::UploadTexture
================
*/
void vxRenderDevice::UploadTexture( idImage *image, unsigned int level, byte *data ) {
	int w = image->d3dWidth >> level;
	if ( w == 0 ) {
		w = 1;
	}
	int h = image->d3dHeight >> level;
	if ( h == 0 ) {
		h = 1;
	}

	D3DSURFACE_DESC desc;
	( (D3DTexture *)image->texture )->GetLevelDesc( level, &desc );
	int bits = BitsForFormat( desc.Format );
	int pitch;
	switch ( desc.Format ) {
		case D3DFMT_DXT1:
		case D3DFMT_DXT3:
		case D3DFMT_DXT5:
		case D3DFMT_LIN_DXT1:
		case D3DFMT_LIN_DXT3:
		case D3DFMT_LIN_DXT5:
			pitch = bits * w * 4 / 8;
			if ( pitch < bits * 16 / 8 ) {
				pitch = bits * 16 / 8;
			}
			h /= 4;
			if ( h < 1 ) {
				h = 1;
			}
			break;
		default:
			pitch = bits * w / 8;
			break;
	}
	int bytes = pitch * h;

	D3DLOCKED_RECT rect;
	( (D3DTexture *)image->texture )->LockRect( level, &rect, NULL, 0 );
	byte *dest = (byte *)rect.pBits;
	byte *source = data;
	int destPitch = rect.Pitch;
	if ( level == 0 && !image->unknown4A ) {
		for ( int i = 0; i < h * w; i++ ) {
			byte swapped[4];
			swapped[3] = source[2];
			swapped[2] = source[1];
			swapped[0] = source[3];
			swapped[1] = source[0];
			*(int *)source = *(int *)swapped;
			source += 4;
		}
		source = data;
	}
	if ( pitch == destPitch ) {
		memcpy( dest, source, bytes );
		image->unknown48 = 0;
	} else {
		for ( int i = 0; i < h; i++ ) {
			memcpy( dest, source, pitch );
			dest += destPitch;
			source += pitch;
		}
		image->unknown48 = 1;
	}
	( (D3DTexture *)image->texture )->UnlockRect( level );
	DumpTexture( "D:\\TextureDump\\", image );
}

/*
================
vxRenderDevice::UploadCubeTexture

The first level comes as RGBA and is changed to ARGB in place, unless that was done already.

XENON: LockRect always returns S_OK on this platform, so nothing of the test is left in the code, but the
compiler only finds that out late and optimizes the function once more: retail has that trace (mullw.).
Which of the Direct3D calls was tested, and what a failure did, is a guess.
================
*/
void vxRenderDevice::UploadCubeTexture( idImage *image, unsigned int level, byte **data ) {
	int size = image->d3dWidth >> level;
	if ( size == 0 ) {
		size = 1;
	}

	D3DSURFACE_DESC desc;
	( (D3DCubeTexture *)image->texture4 )->GetLevelDesc( level, &desc );
	int bits = renderDevice.BitsForFormat( desc.Format );
	int pitch;
	int rows;
	switch ( desc.Format ) {
		case D3DFMT_DXT1:
		case D3DFMT_DXT3:
		case D3DFMT_DXT5:
		case D3DFMT_LIN_DXT1:
		case D3DFMT_LIN_DXT3:
		case D3DFMT_LIN_DXT5:
			pitch = bits * size * 4 / 8;
			if ( pitch < bits * 16 / 8 ) {
				pitch = bits * 16 / 8;
			}
			rows = size / 4;
			if ( rows < 1 ) {
				rows = 1;
			}
			break;
		default:
			pitch = bits * size / 8;
			rows = size;
			break;
	}
	int bytes = bits * size * size / 8;

	for ( int face = 0; face < 6; face++ ) {
		D3DLOCKED_RECT rect;
		if ( FAILED( ( (D3DCubeTexture *)image->texture4 )->LockRect( (D3DCUBEMAP_FACES)face, level, &rect, NULL, 0 ) ) ) {
			return;
		}
		byte *dest = (byte *)rect.pBits;
		int destPitch = rect.Pitch;
		byte *source = data[face];
		if ( level == 0 && !image->unknown4A ) {
			for ( int i = 0; i < size * size; i++ ) {
				byte swapped[4];
				swapped[3] = source[2];
				swapped[2] = source[1];
				swapped[1] = source[0];
				swapped[0] = source[3];
				*(int *)source = *(int *)swapped;
				source += 4;
			}
			source = data[face];
		}
		if ( pitch == destPitch ) {
			memcpy( dest, source, bytes );
			image->unknown48 = 0;
		} else {
			for ( int i = 0; i < rows; i++ ) {
				memcpy( dest, source, pitch );
				dest += destPitch;
				source += pitch;
			}
			image->unknown48 = 1;
		}
		( (D3DCubeTexture *)image->texture4 )->UnlockRect( (D3DCUBEMAP_FACES)face, level );
	}
}

/*
================
vxRenderDevice::BitsForFormat
================
*/
int vxRenderDevice::BitsForFormat( D3DFORMAT format ) {
	switch ( format ) {
		case D3DFMT_DXT1:
		case D3DFMT_LIN_DXT1:
			return 4;
		case D3DFMT_DXT3:
		case D3DFMT_DXT5:
		case D3DFMT_LIN_DXT3:
		case D3DFMT_LIN_DXT5:
			return 8;
		default:
			common->Warning( "--- Venom --- Unknown D3D Format Pixel Size : %s", FormatName( format ).c_str() );
			return 0;
		case D3DFMT_A8R8G8B8:
		case D3DFMT_X8R8G8B8:
		case D3DFMT_LIN_A8R8G8B8:
		case D3DFMT_LIN_X8R8G8B8:
			return 32;
	}
}

/*
================
vxRenderDevice::IsCompressedFormat

Its only call never runs, see DumpTexture. Name UNVERIFIED
================
*/
BOOL vxRenderDevice::IsCompressedFormat( int format ) {
	return format >= D3DFMT_DXT1 || ( format >= D3DFMT_LIN_DXT1 && format <= D3DFMT_LIN_DXT4 );
}

/*
================
vxRenderDevice::FormatForInternalFormat

The D3D format for an OpenGL internal format; name is only for the warnings.
================
*/
D3DFORMAT vxRenderDevice::FormatForInternalFormat( unsigned int internalFormat, idStr name ) {
	switch ( internalFormat ) {
		case GL_COLOR_INDEX8_EXT:
			common->Warning( "--- Venom --- Texture \"dds\\%s\" Needs Converting from P8 Format Unsupported on Xenon", name.c_str() );
			return D3DFMT_LIN_X8R8G8B8;
		case GL_RGBA8:
			return D3DFMT_LIN_A8R8G8B8;
		case GL_RGB8:
			common->Warning( "--- Venom --- Texture \"dds\\%s\" Needs Converting from R8G8B8 to X8R8G8B8 for Xenon", name.c_str() );
			return D3DFMT_LIN_X8R8G8B8;
		case GL_RGBA2:
			return D3DFMT_LIN_X8R8G8B8;
		case GL_ALPHA8:
			return D3DFMT_LIN_A8;
		case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
		case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
			return D3DFMT_LIN_DXT1;
		case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
			return D3DFMT_LIN_DXT3;
		case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
			return D3DFMT_LIN_DXT5;
		default:
			return D3DFMT_UNKNOWN;
	}
}

/*
================
vxRenderDevice::FormatName
================
*/
idStr vxRenderDevice::FormatName( D3DFORMAT format ) {
	switch ( format ) {
		case D3DFMT_LIN_DXT1:
			return "D3DFMT_LIN_DXT1";
		case D3DFMT_LIN_DXT3:
			return "D3DFMT_LIN_DXT3";
		case D3DFMT_LIN_DXT5:
			return "D3DFMT_LIN_DXT5";
		case D3DFMT_LIN_A8R8G8B8:
			return "D3DFMT_LIN_A8R8G8B8";
		case D3DFMT_LIN_X8R8G8B8:
			return "D3DFMT_LIN_X8R8G8B8";
		case D3DFMT_DXT1:
			return "D3DFMT_DXT1";
		case D3DFMT_DXT3:
			return "D3DFMT_DXT3";
		case D3DFMT_DXT5:
			return "D3DFMT_DXT5";
		case D3DFMT_A8R8G8B8:
			return "D3DFMT_A8R8G8B8";
		case D3DFMT_X8R8G8B8:
			return "D3DFMT_X8R8G8B8";
		default:
			return "UNKOWN FORMAT";
	}
}

/*
================
vxRenderDevice::DumpCubeTexture
================
*/
bool vxRenderDevice::DumpCubeTexture( idImage *image ) {
	common->Printf( "--- Venom Cube DDS Out Skipped --- image: %s\n", image->imgName.c_str() );
	return true;
}

void vxRenderDevice::WriteTGA( idStr name, int width, int height, int bytesPerPixel, int pitch, const byte *data ) {
	if ( data && width > 0 && height > 0 ) {
		HANDLE file = CreateFile( name.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( file != INVALID_HANDLE_VALUE ) {
			int rowBytes = width * bytesPerPixel;
			int size = rowBytes * height;
			int padding = pitch - rowBytes;
			byte *pixels = new byte[size];
			DWORD *out = (DWORD *)pixels;
			for ( int y = 0; y < height; y++ ) {
				for ( int x = 0; x < width; x++ ) {
					byte swapped[4];
					swapped[0] = data[3];
					swapped[1] = data[2];
					swapped[2] = data[1];
					swapped[3] = data[0];
					*out++ = *(DWORD *)swapped;
					data += 4;
				}
				if ( rowBytes != pitch ) {
					data += padding;
				}
			}

			DWORD written = 0;
			vxTGAHeader_t header;
			memset( &header, 0, sizeof( header ) );
			header.idLength = 0;
			header.colorMapSize = 0;
			header.colorMapType = 0;
			header.imageType = 2;
			header.attributes = 0x20;
			header.width = width;
			header.pixelSize = bytesPerPixel * 8;
			header.colorMapLength = 0;
			header.height = height;
			header.colorMapFirst = 0;
			header.width = SwapShort( header.width );
			header.height = SwapShort( header.height );
			WriteFile( file, &header.idLength, sizeof( header.idLength ), &written, NULL );
			WriteFile( file, &header.colorMapType, sizeof( header.colorMapType ), &written, NULL );
			WriteFile( file, &header.imageType, sizeof( header.imageType ), &written, NULL );
			WriteFile( file, &header.colorMapFirst, sizeof( header.colorMapFirst ), &written, NULL );
			WriteFile( file, &header.colorMapLength, sizeof( header.colorMapLength ), &written, NULL );
			WriteFile( file, &header.colorMapSize, sizeof( header.colorMapSize ), &written, NULL );
			WriteFile( file, &header.xOrigin, sizeof( header.xOrigin ), &written, NULL );
			WriteFile( file, &header.yOrigin, sizeof( header.yOrigin ), &written, NULL );
			WriteFile( file, &header.width, sizeof( header.width ), &written, NULL );
			WriteFile( file, &header.height, sizeof( header.height ), &written, NULL );
			WriteFile( file, &header.pixelSize, sizeof( header.pixelSize ), &written, NULL );
			WriteFile( file, &header.attributes, sizeof( header.attributes ), &written, NULL );
			WriteFile( file, pixels, size, &written, NULL );
			CloseHandle( file );
			delete[] pixels;
		}
	}
}

/*
================
vxRenderDevice::DumpTexture
================
*/
void vxRenderDevice::DumpTexture( idStr path, idImage *image ) {
	if ( !renderSettings.dumpTextures || !image ) {
		return;
	}
	idStr name;
	char fileName[256];
	image->imgName.ExtractFileName( name );
	sprintf( fileName, "%s%s.dds", path.c_str(), name.c_str() );
	D3DXSaveTextureToFile( fileName, D3DXIFF_DDS, image->texture, NULL );
	return;

	// XENON: INFERRED. Retail keeps WriteTGA and IsCompressedFormat, so something calls them without leaving code. WriteTGA takes what a locked
	// texture gives. DumpCubeTexture can not be the caller, it stands too early; UploadTexture could be as well. What it looked like is a guess
	D3DSURFACE_DESC desc;
	( (D3DTexture *)image->texture )->GetLevelDesc( 0, &desc );
	if ( !IsCompressedFormat( desc.Format ) ) {
		D3DLOCKED_RECT rect;
		( (D3DTexture *)image->texture )->LockRect( 0, &rect, NULL, 0 );
		WriteTGA( fileName, desc.Width, desc.Height, 4, rect.Pitch, (const byte *)rect.pBits );
		( (D3DTexture *)image->texture )->UnlockRect( 0 );
	}
}

void vxRenderDevice::CreateVertexDecls( void ) {
	if ( FAILED( device->CreateVertexDeclaration( drawVertElements, &vertexDecl ) ) ) {
		common->Warning( "--- Venom --- CreateVertexDeclaration failed\r\n" );
	}
	if ( FAILED( device->CreateVertexDeclaration( positionElements, &unknownDecl5CC ) ) ) {
		common->Warning( "--- Venom --- CreateVertexDeclaration failed\r\n" );
	}
}

/*
================
vxRenderDevice::FreeVertexDecls / FreeFixedVertexShaders / FreeFixedPixelShaders
================
*/
void vxRenderDevice::FreeVertexDecls( void ) {
	RELEASE_D3D( unknownDecl5CC );
	RELEASE_D3D( vertexDecl );
}

/*
================
vxRenderDevice::SetVertexDecl
================
*/
void vxRenderDevice::SetVertexDecl( void ) {
	if ( backEndCache.vertexDecl != vertexDecl ) {
		device->SetVertexDeclaration( vertexDecl );
	}
	backEndCache.vertexDecl = vertexDecl;
}

/*
================
vxRenderDevice::SetPositionDecl
================
*/
void vxRenderDevice::SetPositionDecl( void ) {
	if ( backEndCache.vertexDecl != unknownDecl5CC ) {
		device->SetVertexDeclaration( unknownDecl5CC );
	}
	backEndCache.vertexDecl = unknownDecl5CC;
}

/*
================
vxRenderDevice::IdentityMatrix
================
*/
void vxRenderDevice::IdentityMatrix( float *m ) {
	for ( int i = 0; i < 16; i++ ) {
		m[i] = 0;
	}
	m[0] = 1.0f;
	m[5] = 1.0f;
	m[10] = 1.0f;
	m[15] = 1.0f;
}

/*
================
vxRenderDevice::SetProjectionMatrix

Keeps a copy with the z row flipped, and uploads the transpose of the original to
vertex shader constants c36-c39.
================
*/
void vxRenderDevice::SetProjectionMatrix( const float *m ) {
	D3DXMATRIX transposed;

	projectionChanged = 1;
	XMemCpy( projectionMatrix, m, sizeof( projectionMatrix ) );
	projectionMatrix[10] *= -1.0f;
	projectionMatrix[11] *= -1.0f;
	D3DXMatrixTranspose( &transposed, (const D3DXMATRIX *)m );
	device->SetVertexShaderConstantF( 36, (const float *)&transposed, 4 );
}

/*
================
vxRenderDevice::SetModelViewMatrix

Keeps a copy with z flipped, and uploads the transpose of the original to vertex shader constants
c32-c35.
================
*/
void vxRenderDevice::SetModelViewMatrix( const float *m ) {
	D3DVECTOR4 *constants;

	projectionChanged = 1;
	XMemCpy( modelViewMatrix, m, sizeof( modelViewMatrix ) );
	modelViewMatrix[2] *= -1.0f;
	modelViewMatrix[6] *= -1.0f;
	modelViewMatrix[10] *= -1.0f;
	modelViewMatrix[14] *= -1.0f;
	XMMATRIX transposed = XMMatrixTranspose( XMMATRIX( m ) );
	device->GpuBeginVertexShaderConstantF4( 32, &constants, 4 );
	XMStoreFloat4x4A( (XMFLOAT4X4A *)constants, transposed );
	device->GpuEndVertexShaderConstantF4();
}

/*
================
vxRenderDevice::SetTextureMatrix

qglMatrixMode( GL_TEXTURE ) + qglLoadMatrixf: the transpose goes straight into the
write-combined constants c40-c43.
================
*/
void vxRenderDevice::SetTextureMatrix( const float *m ) {
	XMMATRIX transposed = XMMatrixTranspose( XMMATRIX( m ) );
	D3DVECTOR4 *constants;

	device->GpuBeginVertexShaderConstantF4( 40, &constants, 4 );
	XMStoreFloat4x4A( (XMFLOAT4X4A *)constants, transposed );
	device->GpuEndVertexShaderConstantF4();
}

/*
================
vxRenderDevice::SetOrtho

qglOrtho, but the depth range is always 0 to 1.
================
*/
void vxRenderDevice::SetOrtho( float left, float right, float bottom, float top, float zNear, float zFar ) {
	D3DXMATRIX m;

	XMemSet( &m, 0, sizeof( m ) );
	m._11 = 2.0f;
	m._22 = 2.0f;
	m._33 = -1.0f;
	m._14 = -1.0f;
	m._24 = 1.0f;
	m._34 = -0.0f;
	SetProjectionMatrix( (const float *)&m );
}

/*
================
vxRenderDevice::CreateRenderTargets
================
*/
void vxRenderDevice::CreateRenderTargets( void ) {
	if ( FAILED( device->CreateTexture( width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &unknownTexture5D4, NULL ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreateTexture failed" );
	}
	unknownTexture5D8 = unknownTexture5D4;
	if ( FAILED( device->CreateRenderTarget( 256, 256, D3DFMT_X8R8G8B8, unknown5E8 ? D3DMULTISAMPLE_2_SAMPLES : D3DMULTISAMPLE_NONE, 0, FALSE, &unknownSurface5E0, NULL ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreateRenderTarget failed" );
	}
	if ( FAILED( device->CreateTexture( 256, 256, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &unknownTexture5DC, NULL ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreateTexture failed" );
	}
}

/*
================
vxRenderDevice::FreeUnknownTextures
================
*/
void vxRenderDevice::FreeUnknownTextures( void ) {
	RELEASE_D3D( unknownTexture5DC );
	RELEASE_D3D( unknownTexture5D4 );
}

/*
================
vxRenderDevice::CreateResolveTexture
================
*/
void vxRenderDevice::CreateResolveTexture( void ) {
	if ( FAILED( device->CreateTexture( width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &resolveTexture, NULL ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreateTexture() render target failed" );
	}
}

/*
================
vxRenderDevice::FreeResolveTexture

Shutdown has it inlined, but retail also holds the function itself.
================
*/
void vxRenderDevice::FreeResolveTexture( void ) {
	RELEASE_D3D( resolveTexture );
}

void vxRenderDevice::LoadFixedVertexShaders( void ) {
	void *buffer;
	LPD3DXBUFFER shader;

	if ( fileSystem->ReadFile( "VenProgs/FFVertexShader.fxc", &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Shader failed" );
	} else {
		if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), NULL, NULL, 0, &shader, NULL ) != D3D_OK ) {
			common->Warning( "--- Venom --- D3DXAssembleShaderFromFile failed" );
		}
		if ( FAILED( device->CreateVertexShader( (const DWORD *)shader->GetBufferPointer(), &unknownVertexShader604 ) ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreateVertexShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
	if ( fileSystem->ReadFile( "VenProgs/FFVertexShader2.fxc", &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Shader failed" );
	} else {
		if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), NULL, NULL, 0, &shader, NULL ) != D3D_OK ) {
			common->Warning( "--- Venom --- D3DXAssembleShaderFromFile failed" );
		}
		if ( FAILED( device->CreateVertexShader( (const DWORD *)shader->GetBufferPointer(), &unknownVertexShader608 ) ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreateVertexShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
	if ( fileSystem->ReadFile( "VenProgs/xGlowImageVertexShader.fxc", &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Shader failed" );
	} else {
		if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), NULL, NULL, 0, &shader, NULL ) != D3D_OK ) {
			common->Warning( "--- Venom --- D3DXAssembleShaderFromFile failed" );
		}
		if ( FAILED( device->CreateVertexShader( (const DWORD *)shader->GetBufferPointer(), &defaultVertexShader ) ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreateVertexShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
	if ( fileSystem->ReadFile( "VenProgs/XMVVertexShader.fxc", &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Shader failed" );
	} else {
		if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), NULL, NULL, 0, &shader, NULL ) != D3D_OK ) {
			common->Warning( "--- Venom --- D3DXAssembleShaderFromFile failed" );
		}
		if ( FAILED( device->CreateVertexShader( (const DWORD *)shader->GetBufferPointer(), &videoVertexShader ) ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreateVertexShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
}

/*
================
vxRenderDevice::LoadFixedPixelShaders / LoadFixedVertexShaders

The shaders that replace the fixed function pipeline, the glow and the video ones.
================
*/
void vxRenderDevice::LoadFixedPixelShaders( void ) {
	void *buffer;
	LPD3DXBUFFER shader;
	HRESULT hr;

	if ( fileSystem->ReadFile( "VenProgs/FFPixelShader.fxc", &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Shader failed" );
	} else {
		if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), NULL, NULL, 0, &shader, NULL ) != D3D_OK ) {
			common->Warning( "--- Venom --- D3DXAssembleShaderFromFile failed" );
		}
		hr = device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &unknownPixelShader60C );
		if ( FAILED( hr ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreatePixelShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
	if ( fileSystem->ReadFile( "VenProgs/FFPixelShader2.fxc", &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Shader failed" );
	} else {
		if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), NULL, NULL, 0, &shader, NULL ) != D3D_OK ) {
			common->Warning( "--- Venom --- D3DXAssembleShaderFromFile failed" );
		}
		hr = device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &unknownPixelShader610 );
		if ( FAILED( hr ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreatePixelShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
	if ( fileSystem->ReadFile( "VenProgs/FFPixelShader3.fxc", &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Shader failed" );
	} else {
		if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), NULL, NULL, 0, &shader, NULL ) != D3D_OK ) {
			common->Warning( "--- Venom --- D3DXAssembleShaderFromFile failed" );
		}
		hr = device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &unknownPixelShader614 );
		if ( FAILED( hr ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreatePixelShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
	if ( fileSystem->ReadFile( "VenProgs/xGlowImagePixelShader.fxc", &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Shader failed" );
	} else {
		if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), NULL, NULL, 0, &shader, NULL ) != D3D_OK ) {
			common->Warning( "--- Venom --- D3DXAssembleShaderFromFile failed" );
		}
		hr = device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &defaultPixelShader );
		if ( FAILED( hr ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreatePixelShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
	if ( fileSystem->ReadFile( "VenProgs/XMVPixelShader.fxc", &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Shader failed" );
	} else {
		if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), NULL, NULL, 0, &shader, NULL ) != D3D_OK ) {
			common->Warning( "--- Venom --- D3DXAssembleShaderFromFile failed" );
		}
		hr = device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &videoPixelShader );
		if ( FAILED( hr ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreatePixelShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
	if ( hr != D3D_OK ) {
		common->Warning( "--- Venom --- failed to Create Test Texture" );
	}
}

void vxRenderDevice::FreeFixedVertexShaders( void ) {
	RELEASE_D3D( unknownVertexShader604 );
	RELEASE_D3D( unknownVertexShader608 );
	RELEASE_D3D( defaultVertexShader );
	RELEASE_D3D( videoVertexShader );
}

void vxRenderDevice::FreeFixedPixelShaders( void ) {
	RELEASE_D3D( unknownPixelShader3FBC );
	RELEASE_D3D( unknownPixelShader60C );
	RELEASE_D3D( unknownPixelShader610 );
	RELEASE_D3D( unknownPixelShader614 );
	RELEASE_D3D( defaultPixelShader );
}

/*
================
vxRenderDevice::SetFixedVertexShader

The fixed function replacement: one of two vertex shaders, by whether a second texture is bound.
================
*/
void vxRenderDevice::SetFixedVertexShader( void ) {
	idImage *second = backEndCache.boundImages[1];
	vertexShaderIndex = -1;
	if ( second ) {
		if ( backEndCache.vertexShader != unknownVertexShader608 ) {
			device->SetVertexShader( unknownVertexShader608 );
		}
		backEndCache.vertexShader = unknownVertexShader608;
	} else {
		if ( backEndCache.vertexShader != unknownVertexShader604 ) {
			device->SetVertexShader( unknownVertexShader604 );
		}
		backEndCache.vertexShader = unknownVertexShader604;
	}
}

/*
================
vxRenderDevice::SetFixedPixelShader

By whether a second texture is bound, and whether the first one is a real image (the names of the
generated ones start with an underscore).
================
*/
void vxRenderDevice::SetFixedPixelShader( void ) {
	pixelShaderIndex = -1;
	if ( backEndCache.boundImages[1] ) {
		SetTextureEnabled( 0 );
		if ( backEndCache.pixelShader != unknownPixelShader610 ) {
			device->SetPixelShader( unknownPixelShader610 );
		}
		backEndCache.pixelShader = unknownPixelShader610;
	} else if ( backEndCache.boundImages[0] && backEndCache.boundImages[0]->texture4 && backEndCache.boundImages[0]->imgName[0] != '_' ) {
		SetTextureEnabled( 1 );
		if ( backEndCache.pixelShader != unknownPixelShader614 ) {
			device->SetPixelShader( unknownPixelShader614 );
		}
		backEndCache.pixelShader = unknownPixelShader614;
	} else {
		SetTextureEnabled( 0 );
		if ( backEndCache.pixelShader != unknownPixelShader60C ) {
			device->SetPixelShader( unknownPixelShader60C );
		}
		backEndCache.pixelShader = unknownPixelShader60C;
	}
}

/*
================
vxRenderDevice::SetDefaultVertexShader / SetDefaultPixelShader
================
*/
void vxRenderDevice::SetDefaultVertexShader( void ) {
	vertexShaderIndex = -1;
	if ( backEndCache.vertexShader != defaultVertexShader ) {
		device->SetVertexShader( defaultVertexShader );
	}
	backEndCache.vertexShader = defaultVertexShader;
}

void vxRenderDevice::SetDefaultPixelShader( void ) {
	pixelShaderIndex = -1;
	if ( backEndCache.pixelShader != defaultPixelShader ) {
		device->SetPixelShader( defaultPixelShader );
	}
	backEndCache.pixelShader = defaultPixelShader;
}

D3DVertexShader *vxRenderDevice::LoadVertexShader( int index, const char *path ) {
	void *buffer;
	LPD3DXBUFFER shader;

	if ( shadersDisabled ) {
		return NULL;
	}
	buffer = NULL;
	shaderNames[index] = path;
	if ( fileSystem->ReadFile( path, &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Vertex Shader failed" );
		return NULL;
	}
	if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), vertexShaderDefines, NULL, 0, &shader, NULL ) != D3D_OK ) {
		common->Warning( "--- Venom --- D3DXAssembleShader failed" );
	}
	if ( FAILED( device->CreateVertexShader( (const DWORD *)shader->GetBufferPointer(), &vertexShaders[index] ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreateVertexShader failed" );
	}
	shader->Release();
	Mem_Free( buffer );
	numShaders++;
	return vertexShaders[index];
}

/*
================
vxRenderDevice::LoadPixelShader / LoadVertexShader

Assemble a shader source file and create the shader for a program index
================
*/
D3DPixelShader *vxRenderDevice::LoadPixelShader( int index, const char *path ) {
	void *buffer;
	LPD3DXBUFFER shader;

	if ( shadersDisabled ) {
		return NULL;
	}
	buffer = NULL;
	shaderNames[index] = path;
	if ( fileSystem->ReadFile( path, &buffer, NULL ) == -1 ) {
		common->Warning( "--- Venom --- Load Pixel Shader failed" );
		return NULL;
	}
	if ( D3DXAssembleShader( (const char *)buffer, strlen( (const char *)buffer ), pixelShaderDefines, NULL, 0, &shader, NULL ) != D3D_OK ) {
		common->Warning( "--- Venom --- D3DXAssembleShader failed" );
	}
	if ( FAILED( device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &pixelShaders[index] ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreatePixelShader failed" );
	}
	shader->Release();
	Mem_Free( buffer );
	numShaders++;
	return pixelShaders[index];
}

/*
================
vxRenderDevice::FreeVertexShaders / FreePixelShaders
================
*/
void vxRenderDevice::FreeVertexShaders( void ) {
	for ( int i = 0; i < MAX_XENON_SHADERS; i++ ) {
		if ( renderDevice.vertexShaders[i] ) {
			renderDevice.vertexShaders[i]->Release();
		}
		renderDevice.vertexShaders[i] = NULL;
	}
}

void vxRenderDevice::FreePixelShaders( void ) {
	for ( int i = 0; i < MAX_XENON_SHADERS; i++ ) {
		if ( renderDevice.pixelShaders[i] ) {
			renderDevice.pixelShaders[i]->Release();
		}
		renderDevice.pixelShaders[i] = NULL;
	}
}

void vxRenderDevice::SetVertexShader( int index ) {		// 0x82746950
	if ( backEndCache.vertexShader != renderDevice.vertexShaders[index] ) {
		renderDevice.device->SetVertexShader( renderDevice.vertexShaders[index] );
	}
	backEndCache.vertexShader = renderDevice.vertexShaders[index];
}

/*
================
vxRenderDevice::SetPixelShader / SetVertexShader

For the shaders a material names; see SetMaterialPixelShader.
================
*/
void vxRenderDevice::SetPixelShader( int index ) {		// 0x82746900
	if ( backEndCache.pixelShader != renderDevice.pixelShaders[index] ) {
		renderDevice.device->SetPixelShader( renderDevice.pixelShaders[index] );
	}
	backEndCache.pixelShader = renderDevice.pixelShaders[index];
}

// GetDevice and a name for the converted count give the operand order of RB_ARB2_CustomDrawInteraction, which has this inlined
// ten times. That the count has a second name is a guess; naming the index or the data instead gives other code
void vxRenderDevice::SetVertexShaderConstant( int index, const float *data, int count ) {	// 0x8274C358
	DWORD numVectors = count;

	renderDevice.GetDevice()->SetVertexShaderConstantF( index, data, numVectors );
}

void vxRenderDevice::SendVertexConstants( int index, int count ) {	// 0x8274C318
	renderDevice.device->SetVertexShaderConstantF( index, renderDevice.vertexConstants[index].ToFloatPtr(), count );
}

void vxRenderDevice::SetPixelShaderConstant( int index, const float *data, int count ) {	// 0x8274C2B0
	device->SetPixelShaderConstantF( index, data, count );
}

/*
================
vxRenderDevice::SendPixelConstants / SetPixelShaderConstant / SendVertexConstants / SetVertexShaderConstant

The Send functions upload what the caller has put into pixelConstants and vertexConstants; the callers have
them inlined. Names UNVERIFIED.
================
*/
void vxRenderDevice::SendPixelConstants( void ) {				// 0x8274C290
	renderDevice.device->SetPixelShaderConstantF( 0, renderDevice.pixelConstants[0].ToFloatPtr(), 3 );
}

/*
================
vxRenderDevice::SetWorldViewProjection

Vertex shader constants c28-c31.
================
*/
void vxRenderDevice::SetWorldViewProjection( const float *m ) {
	D3DVECTOR4 *constants;

	device->GpuBeginVertexShaderConstantF4( 28, &constants, 4 );
	XMStoreFloat4x4A( (XMFLOAT4X4A *)constants, XMMATRIX( m ) );
	device->GpuEndVertexShaderConstantF4();
}

/*
================
vxRenderDevice::ApplyTransforms

Vertex shader constants c28-c31 from the kept matrices, and whether any texture coordinate is
generated. Both only if something changed since the last draw.
================
*/
void vxRenderDevice::ApplyTransforms( void ) {
	if ( projectionChanged ) {
		projectionChanged = 0;
		XMMATRIX projection( projectionMatrix );
		XMMATRIX modelView( modelViewMatrix );
		XMMATRIX m = XMMatrixMultiplyTranspose( modelView, projection );
		D3DVECTOR4 *constants;
		device->GpuBeginVertexShaderConstantF4( 28, &constants, 4 );
		XMStoreFloat4x4A( (XMFLOAT4X4A *)constants, m );
		device->GpuEndVertexShaderConstantF4();
	}
	if ( texGenDirty ) {
		BOOL enable = texGenEnabled[0][0] || texGenEnabled[0][1] || texGenEnabled[0][2] || texGenEnabled[0][3] ||
						texGenEnabled[1][0] || texGenEnabled[1][1] || texGenEnabled[1][2] || texGenEnabled[1][3];
		SetBoolConstant( 3, enable );
		texGenDirty = 0;
	}
}

void vxRenderDevice::EnableVertexColor( BOOL enable ) {
	vertexColorEnabled = enable;
	SetBoolConstant( 0, enable );
}

void vxRenderDevice::SetUnknown34( BOOL enable ) {
	unknown34 = enable;
	SetBoolConstant( 12, enable );
}

void vxRenderDevice::SetTextureEnabled( BOOL enable ) {
	textureEnabled = enable;
	SetBoolConstant( 13, enable );
}

/*
================
vxRenderDevice::SetUnknown3C / SetTextureEnabled / SetUnknown34 / EnableVertexColor

Vertex shader bool constants 14, 13, 12 and 0.
================
*/
void vxRenderDevice::SetUnknown3C( BOOL enable ) {
	unknown3C = enable;
	SetBoolConstant( 14, enable );
}

/*
================
vxRenderDevice::EnableTexGen
================
*/
void vxRenderDevice::EnableTexGen( int coord ) {
	texGenDirty = TRUE;
	texGenEnabled[backEnd.glState.currenttmu][coord] = TRUE;
	SetBoolConstant( ( backEnd.glState.currenttmu + 1 ) * 4 + coord, TRUE );
}

/*
================
vxRenderDevice::DisableTexGen
================
*/
void vxRenderDevice::DisableTexGen( int coord ) {
	texGenDirty = TRUE;
	texGenEnabled[backEnd.glState.currenttmu][coord] = FALSE;
	SetBoolConstant( ( backEnd.glState.currenttmu + 1 ) * 4 + coord, FALSE );
}

/*
================
vxRenderDevice::EnableTexCoordArray
================
*/
void vxRenderDevice::EnableTexCoordArray( BOOL enable ) {
	texCoordArrayEnabled[backEnd.glState.currenttmu] = enable;
	SetBoolConstant( backEnd.glState.currenttmu + 1, enable );
}

/*
================
vxRenderDevice::DrawRotatedQuad

A quad in back buffer coordinates, turned around its center or its top left corner.
================
*/
void vxRenderDevice::DrawRotatedQuad( float w, float h, float x, float y, float angle, bool centered, DWORD color ) {
	static idDrawVert v[4];		// 0x840FA968
	D3DXMATRIX m;

	if ( centered ) {
		double s = vxSin( angle );
		double c = vxCos( angle );
		float hs = h * 0.5f * s;
		float wc = w * 0.5f * c;
		float hc = h * 0.5f * c;
		float ws = w * -0.5f * s;
		float top = y - hs;
		hs += y;				// the bottom
		float left = x - wc;
		float right = x + wc;
		v[0].xyz.y = top - hc;
		v[1].xyz.y = hs - hc;
		v[2].xyz.y = hs + hc;
		v[3].xyz.y = top + hc;
		v[0].xyz.x = left - ws;
		v[1].xyz.x = right - ws;
		v[2].xyz.x = right + ws;
		v[3].xyz.x = left + ws;
		v[0].xyz.z = 0.0f;
		v[1].xyz.z = 0.0f;
		v[2].xyz.z = 0.0f;
		v[3].xyz.z = 0.0f;
	} else {
		double s = vxSin( angle );
		double c = vxCos( angle );
		float wc = w * c;
		float ws = -w * s;
		float hs = h * s;
		float hc = h * c;
		float right = x + wc;
		float bottom = y + hs;
		v[0].xyz.Set( x, y, 0.0f );
		v[1].xyz.Set( right, bottom, 0.0f );
		v[2].xyz.Set( right + ws, bottom + hc, 0.0f );
		v[3].xyz.Set( x + ws, y + hc, 0.0f );
	}
	v[0].st[0] = 0.0f;
	v[0].st[1] = 0.0f;
	*(DWORD *)v[0].color = color;
	v[1].st[0] = 1.0f;
	v[1].st[1] = 0.0f;
	*(DWORD *)v[1].color = color;
	v[2].st[0] = 1.0f;
	v[2].st[1] = 1.0f;
	*(DWORD *)v[2].color = color;
	v[3].st[0] = 0.0f;
	v[3].st[1] = 1.0f;
	*(DWORD *)v[3].color = color;

	XMemSet( &m, 0, sizeof( m ) );
	m._33 = 1.0f;
	m._44 = 1.0f;
	m._24 = 1.0f;
	m._14 = -1.0f;
	m._11 = 2.0f / width;
	m._22 = -2.0f / height;
	SetWorldViewProjection( (const float *)&m );
	currentVertexBuffer = (void *)-1;
	ApplyRenderStates();
	device->DrawPrimitiveUP( D3DPT_TRIANGLEFAN, 2, v, sizeof( idDrawVert ) );
}

/*
================
vxRenderDevice::DrawFullScreenQuad
================
*/
void vxRenderDevice::DrawFullScreenQuad( void ) {
	float m[16];

	for ( int i = 0; i < 16; i++ ) {
		m[i] = 0;
	}
	m[10] = 1.0f;
	m[15] = 1.0f;
	m[3] = -1.0f;
	m[7] = 1.0f;
	m[0] = 2.0f / width;
	m[5] = -2.0f / height;
	SetWorldViewProjection( m );
	currentVertexBuffer = (void *)-1;
	ApplyRenderStates();
	device->SetStreamSource( 0, quadBuffer, 0, sizeof( idDrawVert ) );
	device->DrawPrimitive( D3DPT_TRIANGLEFAN, 0, 2 );
}

/*
================
vxRenderDevice::CreateQuadBuffer

A quad over the whole back buffer, half a pixel up and left, as a triangle fan.
================
*/
void vxRenderDevice::CreateQuadBuffer( void ) {
	idDrawVert *v;

	device->CreateVertexBuffer( 4 * sizeof( idDrawVert ), D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &quadBuffer, NULL );
	numVertexStreams++;
	vertexStreamMemory += 4 * sizeof( idDrawVert );
	quadBuffer->Lock( 0, 0, (void **)&v, 0 );
	v[0].xyz = idVec3( -0.5f, -0.5f, 0.0f );
	v[0].st[0] = 0.0f;
	*(DWORD *)v[0].color = 0xFFFFFFFF;
	v[0].st[1] = 0.0f;
	v[1].xyz = idVec3( width - 0.5f, -0.5f, 0.0f );
	v[1].st[0] = 1.0f;
	*(DWORD *)v[1].color = 0xFFFFFFFF;
	v[1].st[1] = 0.0f;
	v[2].xyz = idVec3( width - 0.5f, height - 0.5f, 0.0f );
	v[2].st[0] = 1.0f;
	*(DWORD *)v[2].color = 0xFFFFFFFF;
	v[2].st[1] = 1.0f;
	v[3].xyz = idVec3( -0.5f, height - 0.5f, 0.0f );
	v[3].st[0] = 0.0f;
	*(DWORD *)v[3].color = 0xFFFFFFFF;
	v[3].st[1] = 1.0f;
	quadBuffer->Unlock();
}

/*
================
vxRenderDevice::ReleaseQuadBuffer
================
*/
void vxRenderDevice::ReleaseQuadBuffer( void ) {
	if ( quadBuffer ) {
		quadBuffer->Release();
		quadBuffer = NULL;
	}
}

/*
================
vxRenderDevice::SetTexGenPlane
================
*/
void vxRenderDevice::SetTexGenPlane( int coord, const float *plane ) {
	texGenPlanes[backEnd.glState.currenttmu][coord][0] = plane[0];
	texGenPlanes[backEnd.glState.currenttmu][coord][1] = plane[1];
	texGenPlanes[backEnd.glState.currenttmu][coord][2] = plane[2];
	texGenPlanes[backEnd.glState.currenttmu][coord][3] = plane[3];
	device->SetVertexShaderConstantF( 44 + backEnd.glState.currenttmu * 4 + coord, texGenPlanes[backEnd.glState.currenttmu][coord], 1 );
}

/*
================
vxRenderDevice::SetTexCoord
================
*/
void vxRenderDevice::SetTexCoord( float s, float t, float r, float q ) {
	texCoords[backEnd.glState.currenttmu][0] = s;
	texCoords[backEnd.glState.currenttmu][1] = t;
	texCoords[backEnd.glState.currenttmu][2] = r;
	texCoords[backEnd.glState.currenttmu][3] = q;
	device->SetVertexShaderConstantF( 53 + backEnd.glState.currenttmu, texCoords[backEnd.glState.currenttmu], 1 );
}

/*
================
vxRenderDevice::SetTexCoord
================
*/
void vxRenderDevice::SetTexCoord( float s, float t ) {
	texCoords[backEnd.glState.currenttmu][0] = s;
	texCoords[backEnd.glState.currenttmu][1] = t;
	device->SetVertexShaderConstantF( 53 + backEnd.glState.currenttmu, texCoords[backEnd.glState.currenttmu], 1 );
}

/*
================
vxRenderDevice::SetViewOrigin
================
*/
void vxRenderDevice::SetViewOrigin( const idVec3 &origin ) {
	viewOrigin[0] = origin[0];
	viewOrigin[1] = origin[1];
	viewOrigin[2] = origin[2];
	viewOrigin[3] = 0.0f;
	device->SetVertexShaderConstantF( 59, viewOrigin, 1 );
}

/*
================
vxRenderDevice::StartPressed

A or START on any gamepad: skips a video.
================
*/
bool vxRenderDevice::StartPressed( void ) {
	XINPUT_STATE state;
	bool pressed = false;

	for ( int i = 0; i < 4; i++ ) {
		XInputGetState( i, &state );
		if ( ( state.Gamepad.wButtons & XINPUT_GAMEPAD_A ) || ( state.Gamepad.wButtons & XINPUT_GAMEPAD_START ) ) {
			pressed = true;
		}
	}
	return pressed;
}

/*
================
vxRenderDevice::FileExists

A path on the game disc.
================
*/
bool vxRenderDevice::FileExists( const char *path ) {
	char fullPath[512] = "D:\\";

	strcat( fullPath, path );
	HANDLE file = CreateFile( fullPath, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL );
	if ( file == INVALID_HANDLE_VALUE ) {
		return false;
	}
	CloseHandle( file );
	return true;
}

/*
================
vxRenderDevice::OpenVideo

Returns NULL if the file is not there. videoMuted silences it: the user's own music is playing.
================
*/
IXMediaXmvPlayer *vxRenderDevice::OpenVideo( const char *path ) {
	if ( !renderDevice.FileExists( path ) ) {
		return NULL;
	}

	char fullPath[512] = "D:\\";
	strcat( fullPath, path );

	IXMediaXmvPlayer *player = NULL;
	XMediaCreateXmvPlayerFromFile( renderDevice.device, fullPath, &player );
	player->GetSourceVoice( &videoVoice );
	if ( videoMuted ) {
		videoVoice->SetVolume( 0.0f );
	}

	XMEDIA_VIDEO_DESCRIPTOR desc;
	player->GetVideoDescriptor( &desc );
	videoStartTime = GetTickCount();
	return player;
}

/*
================
vxRenderDevice::DrawVideoFrame

Returns true once the video has finished.
================
*/
bool vxRenderDevice::DrawVideoFrame( IXMediaXmvPlayer *player ) {
	XMEDIA_PLAYBACK_STATUS status;

	player->GetStatus( &status );
	do {	// keeps the function whole, as in SetPolygonOffset
		if ( status.Status == XMEDIA_PLAYER_STOPPED ) {
			break;
		}
		renderDevice.device->Clear( 0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 1 );
		player->RenderNextFrame( 0, NULL );
		renderDevice.device->Present( NULL, NULL, NULL, NULL );
		videoTicks = GetTickCount() - videoStartTime;
		videoTime = videoTicks * 0.001f;
		return false;
	} while ( 0 );
	return true;
}

/*
================
vxRenderDevice::CloseVideo

The player changes the device's state behind the caches, so everything is set again.
================
*/
void vxRenderDevice::CloseVideo( IXMediaXmvPlayer *player ) {
	int i;

	player->Release();
	for ( i = 0; i < sizeof( allRenderStates ) / sizeof( allRenderStates[0] ); i++ ) {
		renderDevice.device->SetRenderState( allRenderStates[i], renderDevice.renderStates[allRenderStates[i]] );
	}
	for ( i = 0; i < 8; i++ ) {
		renderDevice.device->SetTexture( i, NULL );
		backEndCache.boundTextures[i] = NULL;
	}
	backEndCache.vertexShader = (D3DVertexShader *)-1;
	backEndCache.pixelShader = (D3DPixelShader *)-1;
	backEndCache.vertexDecl = (D3DVertexDeclaration *)-1;
	renderDevice.currentVertexBuffer = NULL;
	renderDevice.currentIndexBuffer = NULL;
	renderDevice.device->SetStreamSource( 0, NULL, 0, 0 );
	renderDevice.device->SetIndices( NULL );
	renderDevice.SetFixedVertexShader();
	renderDevice.SetFixedPixelShader();
	renderDevice.SetVertexDecl();
}

/*
================
vxRenderDevice::PlayVideo

Plays a video to its end, until a button is pressed (once it has run for skipTime seconds). The
guide can take over or give back the music meanwhile.
================
*/
void vxRenderDevice::PlayVideo( const char *path, int unused, float skipTime, bool muted ) {
	if ( renderDevice.presentDisabled ) {
		renderDevice.AcquireThreadOwnership( 0 );
	}
	videoMuted = muted;
	IXMediaXmvPlayer *player = renderDevice.OpenVideo( path );
	if ( !player ) {
		if ( renderDevice.presentDisabled ) {
			renderDevice.ReleaseThreadOwnership( 0 );
		}
		return;
	}
	videoSkipTime = skipTime;
	HANDLE listener = XNotifyCreateListener( XNOTIFY_XMP );
	while ( !renderDevice.DrawVideoFrame( player ) ) {
		if ( renderDevice.StartPressed() && videoTime > videoSkipTime ) {
			break;
		}
		DWORD id;
		ULONG_PTR param;
		while ( XNotifyGetNext( listener, 0, &id, &param ) ) {
			if ( id == XN_XMP_PLAYBACKCONTROLLERCHANGED ) {
				if ( param ) {
					videoVoice->SetVolume( 1.0f );
					cvarSystem->SetCVarFloat( "s_XMPVolumeMod", 1.0f );
				} else {
					videoVoice->SetVolume( 0.0f );
					cvarSystem->SetCVarFloat( "s_XMPVolumeMod", 0.0f );
				}
			}
		}
	}
	renderDevice.CloseVideo( player );
	CloseHandle( listener );
	if ( renderDevice.presentDisabled ) {
		renderDevice.ReleaseThreadOwnership( 0 );
	}
}

/*
================
vxRenderDevice::DrawQuad

The quad buffer in back buffer coordinates.
================
*/
void vxRenderDevice::DrawQuad( void ) {
	D3DXMATRIX m;

	XMemSet( &m, 0, sizeof( m ) );
	m._33 = 1.0f;
	m._44 = 1.0f;
	m._14 = -1.0f;
	m._24 = 1.0f;
	m._11 = 2.0f / width;
	m._22 = -2.0f / height;
	SetWorldViewProjection( (const float *)&m );
	currentVertexBuffer = quadBuffer;
	ApplyRenderStates();
	device->SetStreamSource( 0, quadBuffer, 0, sizeof( idDrawVert ) );
	device->DrawPrimitive( D3DPT_TRIANGLEFAN, 0, 2 );
}

void vxRenderDevice::SelectVideoTexture( int index ) {
	GetVideoTexture()->current = index;
	GetVideoTexture()->stopped = false;
}

/*
================
vxRenderDevice::InFeedingTowerB

XENON: true while the map being loaded is game/feedingtowerb. Name UNVERIFIED (0x82748A08).
================
*/
bool vxRenderDevice::InFeedingTowerB( void ) {
	return ( renderSettings.mapName.Find( "game/feedingtowerb", false ) != -1 ) ? true : false;
}


/*
================
vxVideoTexture::vxVideoTexture
================
*/
vxVideoTexture::vxVideoTexture( const char *first, const char *second ) {
	current = 0;
	texture = NULL;
	yTexture = NULL;
	uTexture = NULL;
	vTexture = NULL;
	stopped = false;
	renderDevice.AcquireThreadOwnership( 0 );
	for ( int i = 0; i < 2; i++ ) {
		files[i] = NULL;
		players[i] = NULL;
	}
	name = first;

	int length = fileSystem->ReadFile( first, &files[0], NULL );
	XMediaCreateXmvPlayerFromMemory( renderDevice.device, files[0], length, &players[0] );
	players[0]->GetVideoDescriptor( &descriptors[0] );

	length = fileSystem->ReadFile( second, &files[1], NULL );
	XMediaCreateXmvPlayerFromMemory( renderDevice.device, files[1], length, &players[1] );
	players[1]->GetVideoDescriptor( &descriptors[1] );

	renderDevice.device->CreateRenderTarget( 128, 128, D3DFMT_X8R8G8B8, renderDevice.unknown5E8 ? D3DMULTISAMPLE_2_SAMPLES : D3DMULTISAMPLE_NONE, 0, FALSE, &renderTarget, NULL );
	renderDevice.device->CreateTexture( 128, 128, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &texture, NULL );
	renderDevice.device->CreateTexture( descriptors[0].dwWidth, descriptors[0].dwHeight, 1, 0, D3DFMT_LIN_L8, D3DPOOL_DEFAULT, &yTexture, NULL );
	renderDevice.device->CreateTexture( descriptors[0].dwWidth / 2, descriptors[0].dwHeight / 2, 1, 0, D3DFMT_LIN_L8, D3DPOOL_DEFAULT, &uTexture, NULL );
	renderDevice.device->CreateTexture( descriptors[0].dwWidth / 2, descriptors[0].dwHeight / 2, 1, 0, D3DFMT_LIN_L8, D3DPOOL_DEFAULT, &vTexture, NULL );
}

/*
================
vxVideoTexture::~vxVideoTexture
================
*/
vxVideoTexture::~vxVideoTexture( void ) {
	for ( int i = 0; i < 2; i++ ) {
		if ( files[i] ) {
			Mem_Free( files[i] );
		}
		if ( players[i] ) {
			players[i]->Release();
		}
	}
	if ( renderTarget ) {
		renderTarget->Release();
	}
	if ( texture ) {
		texture->Release();
	}
	if ( yTexture ) {
		yTexture->Release();
	}
	if ( uTexture ) {
		uTexture->Release();
	}
	if ( vTexture ) {
		vTexture->Release();
	}
}

/*
================
vxRenderDevice::DrawBlurred

Copies the bound texture into the 256x256 target and binds the result; draw also shows it.
================
*/
void vxRenderDevice::DrawBlurred( int pass ) {
	D3DSurface *backBuffer;

	SetRenderState( D3DRS_ALPHABLENDENABLE, FALSE );
	samplerStates[0][3] = D3DTADDRESS_CLAMP;
	device->SetSamplerState( 0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP );
	samplerStates[0][4] = D3DTADDRESS_CLAMP;
	device->SetSamplerState( 0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP );
	SetFixedVertexShader();
	SetFixedPixelShader();
	SetVertexDecl();
	ApplyTransforms();
	ApplyRenderStates();
	device->GetRenderTarget( 0, &backBuffer );
	device->SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, FALSE );
	device->SetRenderTarget( 0, unknownSurface5E0 );
	DrawQuad();
	device->Resolve( 0, NULL, unknownTexture5DC, NULL, 0, 0, NULL, 0.0f, 0, NULL );
	device->SetRenderTarget( 0, backBuffer );
	backBuffer->Release();
	device->SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, renderSettings.multisample );
	device->SetTexture( 0, unknownTexture5DC );
	backEndCache.boundTextures[0] = unknownTexture5DC;
	if ( pass == 1 ) {
		DrawFullScreenQuad();
	}
	SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
}

/*
================
vxVideoTexture::Draw

Decodes the next frame and draws it into the texture.
================
*/
void vxVideoTexture::Draw( int unused ) {
	do {	// keeps the function whole, as in SetPolygonOffset
		if ( stopped ) {
			break;
		}

		D3DDevice *device = renderDevice.device;
		device->SetTexture( 0, NULL );
		backEndCache.boundTextures[0] = NULL;
		device->SetTexture( 1, NULL );
		backEndCache.boundTextures[1] = NULL;
		device->SetTexture( 2, NULL );
		backEndCache.boundTextures[2] = NULL;

		D3DLOCKED_RECT y;
		D3DLOCKED_RECT u;
		D3DLOCKED_RECT v;
		yTexture->LockRect( 0, &y, NULL, 0 );
		uTexture->LockRect( 0, &u, NULL, 0 );
		vTexture->LockRect( 0, &v, NULL, 0 );

		int ySize = descriptors[current].dwHeight * y.Pitch;
		int uvSize = ( descriptors[current].dwHeight / 2 ) * u.Pitch;
		XMEDIA_VIDEO_FRAME frame;
		ZeroMemory( &frame, sizeof( frame ) );
		frame.videoFormat = XMEDIA_VIDEO_FORMAT_I420;
		frame.dwFlags = 0;
		frame.lTimeToPresent = 0;
		frame.i420.pvYBuffer = y.pBits;
		frame.i420.pvUBuffer = u.pBits;
		frame.i420.pvVBuffer = v.pBits;
		frame.i420.dwYBufferSize = ySize;
		frame.i420.dwUBufferSize = uvSize;
		frame.i420.dwVBufferSize = uvSize;
		frame.i420.dwYPitch = y.Pitch;
		frame.i420.dwUPitch = u.Pitch;
		frame.i420.dwVPitch = v.Pitch;
		HRESULT hr = players[current]->GetNextFrame( &frame );
		if ( FAILED( hr ) ) {
			yTexture->UnlockRect( 0 );
			uTexture->UnlockRect( 0 );
			vTexture->UnlockRect( 0 );
			return;
		}
		yTexture->UnlockRect( 0 );
		uTexture->UnlockRect( 0 );
		vTexture->UnlockRect( 0 );

		device->SetTexture( 0, yTexture );
		backEndCache.boundTextures[0] = yTexture;
		device->SetTexture( 1, uTexture );
		backEndCache.boundTextures[1] = uTexture;
		device->SetTexture( 2, vTexture );
		backEndCache.boundTextures[2] = vTexture;
		renderDevice.SetRenderState( D3DRS_ZENABLE, FALSE );
		renderDevice.SetRenderState( D3DRS_ALPHABLENDENABLE, FALSE );
		renderDevice.cullMode = D3DCULL_NONE;
		renderDevice.SetRenderState( D3DRS_FILLMODE, D3DFILL_SOLID );
		for ( int i = 0; i < 2; i++ ) {
			renderDevice.SetSamplerState( i, D3DTADDRESS_CLAMP, D3DSAMP_ADDRESSU );
			renderDevice.SetSamplerState( i, D3DTADDRESS_CLAMP, D3DSAMP_ADDRESSV );
			renderDevice.SetSamplerState( i, D3DTEXF_LINEAR, D3DSAMP_MAGFILTER );
			renderDevice.SetSamplerState( i, D3DTEXF_LINEAR, D3DSAMP_MINFILTER );
		}
		renderDevice.SetVertexDecl();
		renderDevice.ApplyTransforms();
		device->SetVertexShader( renderDevice.videoVertexShader );
		backEndCache.vertexShader = renderDevice.videoVertexShader;
		device->SetPixelShader( renderDevice.videoPixelShader );
		backEndCache.pixelShader = renderDevice.videoPixelShader;

		D3DSurface *backBuffer;
		device->GetRenderTarget( 0, &backBuffer );
		device->SetRenderTarget( 0, renderTarget );
		renderDevice.SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, FALSE );
		renderDevice.DrawFullScreenQuad();
		renderDevice.device->Resolve( 0, NULL, texture, NULL, 0, 0, NULL, 0.0f, 0, NULL );
		device->SetRenderTarget( 0, backBuffer );
		backBuffer->Release();
		renderDevice.SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, renderSettings.multisample );
	} while ( 0 );
}

/*
===============================================================================

	vxVideoTexture: the game keeps two small films in memory and shows one of them on a texture.
	Names UNVERIFIED.

===============================================================================
*/

/*
===============================================================================

	Start up

===============================================================================
*/

// which thread may use the device (see AcquireThreadOwnership)

