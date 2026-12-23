#ifndef __VXRENDERDEVICE_H__
#define __VXRENDERDEVICE_H__

/*
===============================================================================

	Venom's Direct3D 9 back end. Retail has no class name for it; vxRenderDevice follows
	Venom's vx sound classes and is UNVERIFIED, as are the member names.

	One global instance (retail 0x83C24080). It holds the D3D device (at 8), the compiled
	vertex and pixel shaders (arrays at 0xF74 and 0xC54) and the loading-screen thread
	state. GLimp_Init and GLimp_Shutdown start and stop it; GLimp_SwapBuffers presents.

===============================================================================
*/

extern bool				startupScreensActive;				// 0x8298C595: the start up screens stay until the game is loaded. Name UNVERIFIED
extern bool				loadingThreadActive;				// 0x82E81DE6: the loading-screen thread owns the device
extern bool				deviceThreadOwnership;				// 0x82E81DE5: other threads may take the device. UNVERIFIED name
extern CRITICAL_SECTION	deviceOwnershipLock;				// 0x82A3AC84. UNVERIFIED name

/*
	A second Venom object (0x83C23E88, 0x1F8 bytes, static constructor 0x8213EEB8, idStr members
	from 0xA4). Class and member names UNVERIFIED.
*/
class vxRenderSettings {
public:
	int					fillMode;							// 0x00: D3DFILL_WIREFRAME makes Clear use dark grey
	int					unknown04;							// UNKNOWN
	int					unknown08;							// UNKNOWN
	int					unknown0C;							// UNKNOWN
	int					unknown10;							// UNKNOWN
	int					unknown14;							// UNKNOWN
	int					unknown18;							// UNKNOWN
	int					unknown1C;							// UNKNOWN
	int					unknown20;							// UNKNOWN
	int					unknown24;							// UNKNOWN
	int					unknown28;							// UNKNOWN
	int					unknown2C;							// UNKNOWN
	int					unmanagedStates;					// 0x30: "Engine Managed" is its opposite. Name UNVERIFIED
	int					stencilTesting;						// 0x34: "Stencil Testing"
	int					unknown38;							// UNKNOWN
	int					unknown3C;							// UNKNOWN
	int					useScissor;							// 0x40: SetScissor does nothing while 0
	int					unknown44;							// UNKNOWN
	int					unknown48;							// UNKNOWN
	int					unknown4C;							// UNKNOWN
	int					unknown50;							// UNKNOWN
	int					unknown54;							// UNKNOWN
	int					unknown58;							// UNKNOWN
	int					useGuiBuffers;						// 0x5C: gui surfaces go straight into the dynamic rings. Name UNVERIFIED
	int					useIndexBatches;					// 0x60: FlushIndexBatches drops the batches while 0. Name UNVERIFIED
	int					unknown64;							// UNKNOWN
	int					unknown68;							// UNKNOWN
	int					unknown6C;							// UNKNOWN
	int					unknown70;							// UNKNOWN
	int					dumpTextures;						// 0x74: UploadTexture also writes a DDS file. Name UNVERIFIED
	int					unknown78;							// UNKNOWN
	int					unknown7C;							// UNKNOWN
	int					unknown80;							// UNKNOWN
	int					unknown84;							// UNKNOWN
	int					numViewLights;						// 0x88: tr.pc.c_viewLights of the last frame. Name UNVERIFIED
	int					unknown8C;							// UNKNOWN
	int					unknown90;							// UNKNOWN
	int					unknown94;							// UNKNOWN
	int					unknown98;							// UNKNOWN
	int					unknown9C;							// UNKNOWN
	int					unknownA0;							// UNKNOWN
	idStr				unknownStrA4;						// 0xA4: UNKNOWN
	idStr				unknownStrC4;						// 0xC4: UNKNOWN
	idStr				unknownStrE4;						// 0xE4: UNKNOWN
	idStr				exePath;							// 0x104: main stores the path of default.xex. Name UNVERIFIED
	int					unknown124;							// UNKNOWN
	int					unknown128;							// UNKNOWN
	idVec4				unknown12C;							// UNKNOWN
	int					overrideClearColor;					// 0x13C
	D3DCOLOR			clearColor;							// 0x140
	idStr				unknownStr144;						// 0x144: UNKNOWN
	idStr				unknownStr164;						// 0x164: UNKNOWN
	idStr				mapName;							// 0x184: "game/FrontEnd" until ExecuteMapChange, tested for "game/feedingtowerb"
	idStr				unknownStr1A4;						// 0x1A4: UNKNOWN
	int					unknown1C4;							// UNKNOWN
	int					unknown1C8;							// UNKNOWN
	idStr				description;						// 0x1CC: "Render States:..."
	bool				multisample;						// 0x1EC: name UNVERIFIED
	int					frameCountdown;						// 0x1F0: counted down to 0 by BeginFrame. Name UNVERIFIED
	int					unknown1F4;							// UNKNOWN
};

extern vxRenderSettings	renderSettings;						// 0x83C23E88
extern idStr			xenonDrivePath;						// 0x829C0CA0: "d:\\", default for the file system paths. Name UNVERIFIED

extern idCVar			ven_fastDrawElements;
extern idCVar			ven_imageDimensionMask;
extern idCVar			ven_currentImage;

// Venom's back end bookkeeping at 0x82A3B3C0. Struct and member names UNVERIFIED.
typedef struct {
	int					a, r, g, b;							// 0x00: the color mask last set
	class idImage *		boundImages[8];						// 0x10: per texture unit
	D3DBaseTexture *	boundTextures[8];					// 0x30: per texture unit
	D3DVertexShader *	vertexShader;						// 0x50: bound vertex shader
	D3DPixelShader *	pixelShader;						// 0x54: bound pixel shader
	D3DVertexDeclaration *vertexDecl;						// 0x58: bound vertex declaration
	float				slopeScaleDepthBias;				// 0x5C
	float				depthBias;							// 0x60
	int					unknown64;							// UNKNOWN
	int					unknown68;							// UNKNOWN
	int					unknown6C;							// UNKNOWN
	int					unknown70;							// UNKNOWN
	float				unknown74;							// UNKNOWN
	float				unknown78;							// UNKNOWN
	int					unknown7C[2];						// UNKNOWN
	float				brightness;							// 0x84: what the gamma ramp was made for
	float				gamma;								// 0x88
} vxBackEndCache_t;

extern vxBackEndCache_t	backEndCache;						// 0x82A3B3C0

const int MAX_XENON_SHADERS = 200;

// XENON: one buffer of a dynamic vertex ring (24 bytes)
typedef struct {
	D3DVertexBuffer *	buffer;
	int					unknown04;							// UNKNOWN
	int					used;								// 0x08: vertices written this frame
	int					bytes;								// 0x0C: size of the buffer
	int					unknown10;							// UNKNOWN
	int					stride;								// 0x14: bytes per vertex
} vxDynamicBuffer_t;

// XENON: the vertex ring itself is 8-byte aligned (retail clears it with 8-byte stores); the shadow
// ring is not
typedef __declspec( align( 8 ) ) vxDynamicBuffer_t vxAlignedDynamicBuffer_t;

// XENON: one buffer of a dynamic index ring (36 bytes)
typedef struct {
	D3DIndexBuffer *	buffer;
	int					unknown04[3];						// UNKNOWN
	int					used;								// 0x10: indexes written this frame
	int					unknown14;							// UNKNOWN
	int					indexSize;							// 0x18: bytes per index
	int					bytes;								// 0x1C
	bool				loaded;								// 0x20: UNVERIFIED
} vxDynamicIndexBuffer_t;


#include <xmedia.h>

// light surfaces whose indexes are uploaded at the end of the frame. Names UNVERIFIED
class vxBatchList {
public:
						vxBatchList( void ) { num = 0; max = 2048; list = (srfTriangles_t **)malloc( max * sizeof( srfTriangles_t * ) ); }

	unsigned int		max;								// 0x00: allocated size of list
	unsigned int		num;								// 0x04
	srfTriangles_t **	list;								// 0x08
};

class vxRenderDevice {
public:
						vxRenderDevice( void ) : unknown00( 0 ) {}	// 0x8274B4A8

						// everything outside the class goes through these: the linker only finds out that every
						// call is on the one device when no caller touches a member directly. Names UNVERIFIED
	int					GetUnknown00( void ) const { return unknown00; }
	D3DDevice *			GetDevice( void ) const { return device; }
	bool				GetUnknown40( void ) const { return unknown40; }
	bool				GetPresentDisabled( void ) const { return presentDisabled; }
	void				SetPresentDisabled( bool value ) { presentDisabled = value; }
	bool				GetUnknown42( void ) const { return unknown42; }
	void				SetUnknown42( bool value ) { unknown42 = value; }
	bool				GetUnknown43( void ) const { return unknown43; }
	void				SetUnknown43( bool value ) { unknown43 = value; }
	bool				GetLoadingScreenActive( void ) const { return loadingScreenActive; }
	void				SetLoadingScreenActive( bool value ) { loadingScreenActive = value; }
	bool				GetShadersDisabled( void ) const { return shadersDisabled; }
	int					GetWidth( void ) const { return width; }
	int					GetHeight( void ) const { return height; }
	void				SetFrameNumber( int value ) { frameNumber = value; }
	void				SetMaterial( const idMaterial *value ) { material = value; }
	void				SetNumBatches( unsigned int value ) { batches.num = value; }
	void				SetUnknown5D0( bool value ) { unknown5D0 = value; }
	D3DTexture *		GetUnknownTexture5D4( void ) const { return unknownTexture5D4; }
	D3DTexture *		GetUnknownTexture5D8( void ) const { return unknownTexture5D8; }
	D3DTexture *		GetResolveTexture( void ) const { return resolveTexture; }
	bool				GetUnknown5E8( void ) const { return unknown5E8; }
	void				SetAlphaTestEnable( int value ) { alphaTestEnable = value; }
	void				SetCullMode( D3DCULL value ) { cullMode = value; }
	void				SetStencilTestEnable( int value ) { stencilTestEnable = value; }
	void				SetTwoSidedStencilEnable( int value ) { twoSidedStencilEnable = value; }
	int					GetVertexShaderIndex( void ) const { return vertexShaderIndex; }
	void				SetVertexShaderIndex( int value );
	int					GetPixelShaderIndex( void ) const { return pixelShaderIndex; }
	void				SetPixelShaderIndex( int value );
	void				SetMaterialVertexShader( int value );
	void				SetMaterialPixelShader( int value );
	D3DVertexShader * &	GetVertexShader( int index ) { return vertexShaders[index]; }
	D3DPixelShader * &	GetPixelShader( int index ) { return pixelShaders[index]; }
	idVec4 &			GetVertexConstant( int index ) { return vertexConstants[index]; }
	idVec4 &			GetPixelConstant( int index ) { return pixelConstants[index]; }
	D3DVertexShader *	GetVideoVertexShader( void ) const { return videoVertexShader; }
	D3DPixelShader *	GetVideoPixelShader( void ) const { return videoPixelShader; }
	class vxVideoTexture *	GetVideoTexture( void ) const { return videoTexture; }

	bool				IsPresentBlocked( void ) const { return ( presentDisabled || loadingThreadActive ) ? true : false; }

						// XENON: frees a model's vertex stream (inlined everywhere). Name UNVERIFIED
	void				ReleaseVertexStream( vxVertexStream_t *stream ) {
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
	bool				CreateVertexStream( vxVertexStream_t *stream );
	bool				CreateShadowVertexStream( vxVertexStream_t *stream );
	void				CreateBatchIndexBuffers( int numIndexes, int count );
	void				RemoveBatch( srfTriangles_t *tri );
	void				AddBatch( srfTriangles_t *tri );
	void				AllocShadowVertexes( int numVerts, vxVertexStream_t *stream, void **mapped );
	void				AllocIndexes( int numIndexes, vxIndexStream_t *stream, void **mapped );
	void				AllocVertexes( int numVerts, vxVertexStream_t *stream, void **mapped );
	void				CreateDynamicBuffers( int numVerts, int numVertexBuffers, int numIndexes, int numIndexBuffers, int numShadowVerts, int numShadowBuffers );
	void				DrawGeometry( const srfTriangles_t *tri, D3DPRIMITIVETYPE type );
	void				FreeDynamicBuffers( void );
	void				ResolveTo( int target );
	static bool			InFeedingTowerB( void );
	bool				CreateIndexStream( vxIndexStream_t *stream );
	bool				ReleaseIndexStream( vxIndexStream_t *stream );
	bool				CopyToDynamicBuffers( srfTriangles_t *tri );

						// sets a render state unless the cached value already matches
	void				SetRenderState( D3DRENDERSTATETYPE state, DWORD value ) {
							if ( value != renderStates[state] ) {
								renderStates[state] = value;
								device->SetRenderState( state, value );
							}
						}
						// sets a vertex shader bool constant unless the cached value already matches
	void				SetBoolConstant( int index, BOOL value ) {
							if ( value != boolConstants[index] ) {
								boolConstants[index] = value;
								device->SetVertexShaderConstantB( index, &boolConstants[index], 1 );
							}
						}
	void				SetViewport( int x, int y, int w, int h );	// only the size is kept
						// resolves the frame into resolveTexture
	ID_INLINE void		ResolveFrame( void ) { device->Resolve( 0, NULL, resolveTexture, NULL, 0, 0, NULL, 0.0f, 0, NULL ); }
						// qglDepthRange
						// depth ranges for the depth hacks. Names UNVERIFIED
	void				DepthRangeNormal( void );		// 0 to 1, RB_LeaveDepthHack
	void				DepthRangeModel( void );		// 0 to 1, RB_EnterModelDepthHack
	void				DepthRangeWeapon( void );		// 0 to 0.5, RB_EnterWeaponDepthHack
						// vertex colors come from the color array (bool constant 0)
	void				EnableVertexColor( BOOL enable );	// 0x82748F88

	void				Init( void );						// 0x82750728: creates the device, compiles the shaders
	void				Shutdown( void );					// 0x8274B2A8
	void				PlayVideo( const char *path, int unused, float skipTime, bool muted );	// 0x8274E928: parameter names UNVERIFIED
						// names of everything down to SetTexCoord UNVERIFIED
	bool				FileExists( const char *path );		// 0x827466C0
	bool				StartPressed( void );				// 0x82746780
	IXMediaXmvPlayer *	OpenVideo( const char *path );		// 0x82748B58
	bool				DrawVideoFrame( IXMediaXmvPlayer *player );	// 0x82748A78
	void				CloseVideo( IXMediaXmvPlayer *player );	// 0x8274BAF0
	void				ReleaseQuadBuffer( void );			// 0x827467F0
	void				CreateQuadBuffer( void );			// 0x82748C68
	void				CreateRenderTargets( void );		// 0x82746DF8
	static BOOL			IsCompressedFormat( int format );	// 0x827470F8
	void				SetWorldViewProjection( const float *m );	// 0x82746850
	void				SetFixedPixelShader( void );		// 0x827491F0
	void				SetTextureEnabled( BOOL enable );	// 0x82748F28
	void				SetUnknown34( BOOL enable );		// 0x82748F58
	void				SetUnknown3C( BOOL enable );		// 0x82748EF8
	void				SetStencilOp( D3DSTENCILOP fail, D3DSTENCILOP zfail, D3DSTENCILOP pass );	// 0x8274ABC8
	void				SetStencilOpSeparate( D3DSTENCILOP fail, D3DSTENCILOP zfail, D3DSTENCILOP pass, D3DSTENCILOP backFail, D3DSTENCILOP backZFail, D3DSTENCILOP backPass );	// 0x8274AAE8
	void				EnablePolygonOffset( BOOL enable );	// 0x8274AD78
	void				ApplyRenderStates( void );			// 0x8274B078
	void				DrawQuad( void );					// 0x8274BA00
	void				StopLoadingScreen( void );			// 0x8274AF58
	void				StartLoadingThread( void *param );	// 0x8274AFF8
	static DWORD WINAPI	LoadingScreenThread( void *param );	// 0x82751BE0
	void				SetViewOrigin( const idVec3 &origin );	// 0x8274BC10
	void				SetTexCoord( float s, float t, float r, float q );	// 0x8274BD20. UNVERIFIED name
	void				ApplyTransforms( void );			// 0x82748FB8
	void				SetSamplerState( int sampler, DWORD value, D3DSAMPLERSTATETYPE state );	// 0x8274A690
	void				ApplyGamma( float unused );					// 0x8274B120
	void				SetTexGenPlane( int coord, const float *plane );	// 0x8274BDF8
	void				DrawFullScreenQuad( void );			// 0x8274BF00
	void				DrawRotatedQuad( float width, float height, float x, float y, float angle, bool centered, DWORD color );	// 0x8274BFF8
	void				LoadFixedPixelShaders( void );		// 0x8274C6B8
	void				LoadFixedVertexShaders( void );		// 0x8274CCB0
	idStr				FormatName( D3DFORMAT format );		// 0x8274D1C0
	int					BitsForFormat( D3DFORMAT format );	// 0x8274D6D0
	void				UploadCubeTexture( idImage *image, unsigned int level, byte **data );	// 0x8274D828
	void				UploadTexture( idImage *image, unsigned int level, byte *data );	// 0x8274F580
	void				WriteTGA( idStr name, int width, int height, int bytesPerPixel, int pitch, const byte *data );	// 0x82749560: UNVERIFIED name
	void				DumpTexture( idStr path, idImage *image );	// 0x8274F498
	void				BeginShadowPass( float *unknown );			// 0x8274DA28
	void				StartVideoTexture( const char *first, const char *second );			// 0x8274E330
	void				StopVideoTexture( void );			// 0x8274E288
	void				SelectVideoTexture( int index );	// 0x82748A58
	void				CreateDevice( void );				// 0x8274EEB8
	void				DrawBlurred( int pass );	// 0x8274E780
	void				LegalScreen( void );				// 0x8274F7B0
	static DWORD WINAPI	StartupScreenThread( void *param );	// 0x8274FC78
	static DWORD WINAPI	MapLoadingScreenThread( void *param );	// 0x82752278
	void				StartMapLoadingScreen( void );		// 0x82752A50
	bool				LoadBufferSizes( const idStr &path );	// 0x8274DD18
	void				LoadMapBuffers( void );				// 0x82750440
	int					ClearPrecacheLists( const idStr &map );	// 0x8274ECF8. Name UNVERIFIED
	bool				ReadLine( const idStr &text, int &offset, idStr &line );	// 0x8274ED70
	bool				PrecacheMap( const idStr &map );	// 0x827513F8
	D3DFORMAT			FormatForInternalFormat( unsigned int internalFormat, idStr name );	// 0x82749880
	static int			MipLevels( const idImage *image, int width, int height );	// 0x82749B30
	bool				DumpCubeTexture( idImage *image );	// 0x82749838
	void				SetScreenStates( void );			// inlined in the loading screens
						// keeps a vertex shader constant until the caller sends them together. Name UNVERIFIED
	void				SetVertexConstant( int index, const float *data ) { for ( int i = 0; i < 4; i++ ) { vertexConstants[index][i] = data[i]; } }
	void				SetPixelShaderConstant( int index, const float *data, int count );	// 0x8274C2B0: UNVERIFIED name
						// these upload what SetVertexConstant and GetPixelConstant have collected. Names UNVERIFIED
	void				SendPixelConstants( void );							// 0x8274C290: the first three
	void				SendVertexConstants( int index, int count );		// 0x8274C318
	void				SetVertexShaderConstant( int index, const float *data, int count );	// 0x8274C358
	bool				PurgeLegalImage( void );							// 0x8274DB30
						// binds an image's texture to the first unit
	void				BindTexture( class idImage *image );	// inlined
	void				Present( void );					// 0x8274EB78
	void				StartLoadingScreen( class idSessionLocal *session );	// 0x827511C0: loads the legal and loading images for sys_lang, starts the loading-screen thread
	void				Clear( DWORD flags, D3DCOLOR color, float z, DWORD stencil );	// 0x8274AA50: UNVERIFIED name
	void				SetBuffer( int buffer );			// 0x8274DB90: RB_SetBuffer's D3D side. UNVERIFIED name
	void				SetColorMask( bool r, bool g, bool b, bool a );	// 0x8274AED0: UNVERIFIED name
	void				SetAlphaFunc( D3DCMPFUNC func, float ref );	// 0x8274ACD8: alpha test function and reference. UNVERIFIED name
	void				SetColor( float r, float g, float b, float a );	// 0x8274DA90: the current vertex color (qglColor4f). UNVERIFIED name
	static void			BindVertexShader( int index );		// the two inlined forms. Names UNVERIFIED
	static void			BindPixelShader( int index );
	static void			SetVertexShader( int index );		// 0x82746950: UNVERIFIED names for these six
	static void			SetPixelShader( int index );		// 0x82746900
	void				SetDefaultVertexShader( void );			// 0x82746AA0
	void				SetDefaultPixelShader( void );			// 0x82746A30
	void				FreeVertexShaders( void );			// 0x827469E8
	void				FreePixelShaders( void );			// 0x827469A0
	void				SetFixedVertexShader( void );		// 0x82746B10: UNVERIFIED names for these five
	void				SetVertexDecl( void );				// 0x82746FB8
	void				FreeVertexDecls( void );			// 0x82747010
	void				FreeFixedVertexShaders( void );		// 0x82746C40
	void				FreeFixedPixelShaders( void );		// 0x82746B98
	D3DPixelShader *	LoadPixelShader( int index, const char *path );		// 0x8274C388: UNVERIFIED names for these two
	D3DVertexShader *	LoadVertexShader( int index, const char *path );	// 0x8274C520
	void				CreateTexture( int width, int height, int levels, idImage *image, D3DFORMAT format, BOOL flag );	// 0x82747400: UNVERIFIED names for these three
	void				CreateCubeTexture( int size, int levels, idImage *image, D3DFORMAT format, BOOL flag );	// 0x82747210
	void				ResetStreams( void );				// 0x82747538
	void				LockDynamicBuffers( void );			// 0x8274A2D8: maps the current vertex, shadow and index buffers. UNVERIFIED name
	void				UnlockDynamicBuffers( void );		// 0x8274A0B0: unmaps them and records how much each frame used. UNVERIFIED name
	void				FlushIndexBatches( void );			// 0x82749D58: copies the queued index batches into the batch ring. UNVERIFIED name
	void				SetSamplerStates( int unit, idImage *image );	// 0x8274A400: filter and repeat for a bound image. UNVERIFIED name
	void				ReleaseTexture( idImage *image );	// 0x82747328: UNVERIFIED names for these three
	void				ReleaseTexture4( idImage *image );	// 0x82747138
	void				UnbindTexture( int unit );			// 0x8274A988: UNVERIFIED name
	void				UnbindTextures( void );				// 0x8274A9E8
	void				CreateResolveTexture( void );		// 0x82746D18: UNVERIFIED names for these five
	void				FreeUnknownTextures( void );		// 0x82746D98
	void				IdentityMatrix( float *m );			// 0x82746F18
	void				SetPositionDecl( void );			// 0x82746F50
	void				CreateVertexDecls( void );			// 0x82747070
	void				SetProjectionMatrix( const float *m );	// 0x8274D130: UNVERIFIED name
	void				SetOrtho( float left, float right, float bottom, float top, float zNear, float zFar );	// 0x8274EB08: qglOrtho as the projection. UNVERIFIED name
	void				SetModelViewMatrix( const float *m );
	void				SetTextureMatrix( const float *m );	// 0x82749348: transposed into c40-c43. UNVERIFIED name	// 0x82749420: VMX transpose into vertex shader constants. UNVERIFIED name
	void				EnableTexCoordArray( BOOL enable );	// 0x82748DC8: qglEnable/DisableClientState( GL_TEXTURE_COORD_ARRAY ) for the current unit. UNVERIFIED name
	void				EnableTexGen( int coord );			// 0x82748E88: qglEnable( GL_TEXTURE_GEN_S + coord ) for the current unit. UNVERIFIED name
	void				DisableTexGen( int coord );			// 0x82748E18. UNVERIFIED name
	void				SetTexCoord( float s, float t );	// 0x8274BC78: qglTexCoord2f for the current unit (vertex shader constant c53 + unit). UNVERIFIED name
	void				SetPolygonOffset( float factor, float units );	// 0x8274AE30: qglPolygonOffset; retail ignores factor. UNVERIFIED name
	void				SetStencilFunc( D3DCMPFUNC func, DWORD ref, DWORD mask );	// 0x8274AC48: qglStencilFunc. UNVERIFIED name
	void				SetScissor( int x, int y, int w, int h );	// 0x82748210: GL-style rectangle (origin bottom left). UNVERIFIED name
	bool				AcquireThreadOwnership( int owner );	// 0x827483F8: lets this thread use the device while the loading screen runs. UNVERIFIED name
	bool				ReleaseThreadOwnership( int owner );	// 0x82748370. UNVERIFIED name

	int					unknown00;							// UNKNOWN, PurgeImage unbinds the textures when set
	int					unknown04;							// UNKNOWN
	D3DDevice *			device;								// 0x08
	void *				currentVertexBuffer;				// 0x0C: UNVERIFIED, cleared with the stream source
	void *				currentIndexBuffer;					// 0x10: UNVERIFIED, cleared with the indices
	int					unknown14;							// 0x14: CreateDevice's focus window
	int					unknown18;							// UNKNOWN
	int					unknown1C;							// UNKNOWN
	int					vertexColorEnabled;					// 0x20
	float				vertexColor[4];						// 0x24: SetColor's color, vertex shader constant c52
	int					unknown34;							// 0x34: UNKNOWN, vertex shader bool constant 12
	int					textureEnabled;						// 0x38: bool constant 13
	int					unknown3C;							// 0x3C: UNKNOWN, bool constant 14
	bool				unknown40;							// 0x40: UNKNOWN, RB_SetBuffer clears instead of setting the buffer while set
	bool				presentDisabled;					// 0x41: GLimp_SwapBuffers does nothing while set
	bool				unknown42;							// 0x42: cleared by the loading-screen thread when it stops
	bool				unknown43;							// UNKNOWN
	bool				loadingScreenActive;				// 0x44: main waits until it is clear. Name UNVERIFIED
	bool				shadersDisabled;					// 0x45: the shader loaders do nothing while set. Name UNVERIFIED
	bool				threadOwned;						// 0x46: another thread holds the device
	byte				unknown47;
	DWORD				ownerThreadId;						// 0x48
	DWORD				ownerId;							// 0x4C
	bool				unknown50;							// 0x50: UNKNOWN
	byte				unknown51[3];
	int					width;								// 0x54: back buffer size
	int					height;								// 0x58
	int					aspectRatio;						// 0x5C: r_aspectRatio from the video mode
	float				scaleX;								// 0x60: back buffer size over 640x480
	float				scaleY;								// 0x64
	int					numTextures49;						// 0x68: texture totals, by the image's flags. UNVERIFIED
	int					numTextures4A;						// 0x6C
	int					numTexturesNot4A;					// 0x70
	int					numTextures;						// 0x74
	int					textureMemory;						// 0x78
	int					textureMemory49;					// 0x7C
	int					unknown80;							// UNKNOWN
	idStr				unknownStr84;						// 0x84: UNKNOWN
	int					vertexStreamMemory;					// 0xA4: bytes held by model vertex streams. UNVERIFIED
	int					numVertexStreams;					// 0xA8
	int					indexStreamMemory;					// 0xAC
	int					numIndexStreams;					// 0xB0
	int					frameNumber;						// 0xB4: tr.frameCount + 1, set by BeginFrame
	const idMaterial *	material;							// 0xB8: the material being drawn. Name UNVERIFIED
	vxBatchList			batches;							// 0xBC: index batches queued this frame, cleared by BeginFrame
	vxAlignedDynamicBuffer_t vertexBuffers[3];					// 0xC8: dynamic vertex ring (64-byte vertices)
	vxDynamicIndexBuffer_t indexBuffers[3];					// 0x110: dynamic index ring
	vxDynamicIndexBuffer_t batchIndexBuffers[3];			// 0x17C: index ring the batches are copied into
	int					unknown1E8;							// UNKNOWN
	vxDynamicBuffer_t	shadowBuffers[3];					// 0x1EC: dynamic shadow vertex ring (16-byte vertices)
	int					vertexRingSize;						// 0x234: vertexes per ring buffer, as created
	bool				vertexPeakReached;					// 0x238: set when a frame used more than any before
	byte				pad239[3];
	int					indexRingSize;						// 0x23C
	bool				indexPeakReached;					// 0x240
	byte				pad241[3];
	int					shadowRingSize;						// 0x244
	bool				shadowPeakReached;					// 0x248
	byte				pad249[3];
	int					batchIndexCapacity;					// 0x24C: indexes per batch index buffer
	bool				batchIndexPeakReached;				// 0x250
	bool				dynamicResizing;					// 0x251
	byte				pad252[2];
	int					vertexBufferSize;					// 0x254: bytes per vertex ring buffer
	int					vertexCapacity;						// 0x258: vertices per ring buffer
	void *				vertexMapped;						// 0x25C: locked pointer into the current vertex buffer
	int					vertexPeak;							// 0x260: most vertices used in a frame
	int					vertexUsedTotal;					// 0x264
	float				vertexPercent;						// 0x268: percent of the buffer the last frame used
	int					vertexLocked;						// 0x26C
	int					vertexCurrent;						// 0x270: ring index
	int					vertexCount;						// 0x274: buffers in the ring
	int					indexBufferSize;					// 0x278
	int					indexCapacity;						// 0x27C: indexes per ring buffer
	void *				indexMapped;						// 0x280
	int					indexPeak;							// 0x284
	int					indexUsedTotal;						// 0x288
	float				indexPercent;						// 0x28C
	int					indexLocked;						// 0x290
	int					indexCurrent;						// 0x294
	int					indexCount;							// 0x298
	int					shadowBufferSize;					// 0x29C
	int					shadowCapacity;						// 0x2A0: shadow vertexes per ring buffer
	void *				shadowMapped;						// 0x2A4
	int					shadowPeak;							// 0x2A8
	int					shadowUsedTotal;					// 0x2AC
	float				shadowPercent;						// 0x2B0
	int					shadowLocked;						// 0x2B4
	int					shadowCurrent;						// 0x2B8
	int					shadowCount;						// 0x2BC
	int					batchIndexBufferSize;				// 0x2C0
	void *				batchIndexMapped;					// 0x2C4
	int					batchIndexPeak;						// 0x2C8
	int					batchIndexUsedTotal;				// 0x2CC: indexes of batches that did not fit
	float				batchIndexPercent;					// 0x2D0
	int					batchIndexLocked;					// 0x2D4
	int					batchIndexCurrent;					// 0x2D8
	int					batchIndexCount;					// 0x2DC
	DWORD				samplerStates[8][11];				// 0x2E0: last states set per sampler: min, mag, mip filter, address u/v/w, border, lod bias, max anisotropy
	D3DXMACRO			vertexShaderDefines[17];			// 0x440: given to D3DXAssembleShader for vertex shaders; filled by 0x82750728
	D3DXMACRO			pixelShaderDefines[32];				// 0x4C8: for pixel shaders, ends with a NULL pair
	D3DVertexDeclaration *vertexDecl;						// 0x5C8: idDrawVert's declaration
	D3DVertexDeclaration *unknownDecl5CC;					// 0x5CC: UNKNOWN, a second declaration
	bool				unknown5D0;							// 0x5D0: UNKNOWN, set before each frame PacifierUpdate runs
	byte				unknown5D1[0x5D4 - 0x5D1];			// UNKNOWN
	D3DTexture *		unknownTexture5D4;					// 0x5D4: UNKNOWN
	D3DTexture *		unknownTexture5D8;					// 0x5D8: UNKNOWN, a resolve target
	D3DTexture *		unknownTexture5DC;					// 0x5DC: UNKNOWN
	D3DSurface *		unknownSurface5E0;					// 0x5E0: UNKNOWN, a 256x256 render target
	D3DTexture *		resolveTexture;						// 0x5E4: RB_CopyRender resolves the frame into it
	bool				unknown5E8;							// 0x5E8: UNVERIFIED, multisampled render targets
	byte				unknown5E9[3];
	D3DVIEWPORT9		viewport;							// 0x5EC: depth range for the depth hacks
	D3DVertexShader *	unknownVertexShader604;				// 0x604: UNKNOWN, bound with no second texture
	D3DVertexShader *	unknownVertexShader608;				// 0x608: UNKNOWN, bound with a second texture
	D3DPixelShader *	unknownPixelShader60C;				// 0x60C: UNKNOWN
	D3DPixelShader *	unknownPixelShader610;				// 0x610: UNKNOWN
	D3DPixelShader *	unknownPixelShader614;				// 0x614: UNKNOWN
	D3DVertexShader *	defaultVertexShader;				// 0x618: UNVERIFIED, bound when no program is
	D3DPixelShader *	defaultPixelShader;					// 0x61C: UNVERIFIED
	D3DVertexBuffer *	quadBuffer;							// 0x620: a quad over the whole back buffer
	int					projectionChanged;					// 0x624
	int					polygonOffsetEnabled;				// 0x628
	float				depthBias;							// 0x62C: SetPolygonOffset's units scaled to D3D
	float				slopeScaleDepthBias;				// 0x630
	DWORD				renderStates[D3DRS_MAX];			// 0x634: last value set, indexed by the D3DRS_ value
	int					alphaTestEnable;					// 0xC34: GL_State's alpha test; SetAlphaFunc applies it
	D3DCULL				cullMode;							// 0xC38: GL_Cull writes it, the draw code applies it
	int					stencilTestEnable;					// 0xC3C: UNVERIFIED, cleared where Doom 3 disables GL_STENCIL_TEST
	int					twoSidedStencilEnable;				// 0xC40: UNVERIFIED
	byte				unknownC44[0xC48 - 0xC44];			// UNKNOWN
	int					numShaders;							// 0xC48: counted by the shader loaders
	int					vertexShaderIndex;					// 0xC4C: the stage's vertex program, -1 for the default
	int					pixelShaderIndex;					// 0xC50: the stage's fragment program, -1 for the default
	D3DVertexShader *	vertexShaders[MAX_XENON_SHADERS];	// 0xC54: indexed by the material's vertex program
	D3DPixelShader *	pixelShaders[MAX_XENON_SHADERS];	// 0xF74: indexed by the material's fragment program
	idStr				shaderNames[MAX_XENON_SHADERS];		// 0x1294: the file each program index was loaded from
	byte				unknown2B94[0x2BE0 - 0x2B94];		// UNKNOWN
	float				projectionMatrix[16];				// 0x2BE0: the last projection, with z flipped
	float				modelViewMatrix[16];				// 0x2C20: with z flipped
	float				viewOrigin[4];						// 0x2C60: vertex shader constant c59
	int					viewportWidth;						// 0x2C70: RB_SetGL2D sets it to the back buffer size
	int					viewportHeight;						// 0x2C74
	int					unknown2C78[2];						// UNKNOWN
	idVec4				vertexConstants[256];   			// 0x2C80
	idVec4				pixelConstants[32];					// 0x3C80
	BOOL				boolConstants[16];					// 0x3E80: vertex shader bool constants last set (texgen indexes past 16)
	BOOL				texGenDirty;						// 0x3EC0
	BOOL				texGenEnabled[2][4];				// 0x3EC4: per unit, S T R Q
	float				texGenPlanes[2][4][4];				// 0x3EE4: vertex shader constants from c44
	BOOL				unknown3F64[4];						// 0x3F64: UNKNOWN, cleared with texGenEnabled
	BOOL				texCoordArrayEnabled[3];			// 0x3F74: per unit
	float				texCoords[2][4];					// 0x3F80: SetTexCoord's values per unit
	int					unknown3FA0;						// UNKNOWN
	int					pixelCountFrames;					// 0x3FA4: Present shows and clears these two. UNVERIFIED
	__int64				pixelCount;							// 0x3FA8
	D3DVertexShader *	videoVertexShader;					// 0x3FB0
	D3DPixelShader *	videoPixelShader;					// 0x3FB4
	class vxVideoTexture *videoTexture;						// 0x3FB8
	D3DPixelShader *	unknownPixelShader3FBC;				// 0x3FBC: UNKNOWN
};

// the two in-game videos, played into one texture. Names UNVERIFIED
class vxVideoTexture {
public:
						vxVideoTexture( const char *first, const char *second );	// 0x8274B7E0
						~vxVideoTexture( void );			// 0x8274B708
	void				Draw( int unused );					// 0x8274E3B0

	idStr				name;								// 0x00: only the first one's
	int					current;							// 0x20
	void *				files[2];							// 0x24
	IXMediaXmvPlayer *	players[2];							// 0x2C
	XMEDIA_VIDEO_DESCRIPTOR descriptors[2];					// 0x34
	D3DTexture *		texture;							// 0x54: the finished frame, 128x128
	D3DSurface *		renderTarget;						// 0x58
	D3DTexture *		yTexture;							// 0x5C
	D3DTexture *		uTexture;							// 0x60
	D3DTexture *		vTexture;							// 0x64
	bool				stopped;							// 0x68
};

extern vxRenderDevice	renderDevice;

/*
================
vxRenderDevice::BindVertexShader / BindPixelShader

Bind one of the material programs' shaders, skipping the call if it is bound already. SetVertexShader and
SetPixelShader are the same as functions.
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

/*
================
vxRenderDevice::SetVertexShaderIndex / SetPixelShaderIndex

Select one of the material programs, -1 for the fixed function replacements, and bind its shader. For a program
named by a material see SetMaterialVertexShader.
================
*/
ID_INLINE void vxRenderDevice::SetVertexShaderIndex( int value ) {
	vertexShaderIndex = value;
	if ( vertexShaderIndex > 0 ) {
		BindVertexShader( vertexShaderIndex );
	}
}

ID_INLINE void vxRenderDevice::SetPixelShaderIndex( int value ) {
	pixelShaderIndex = value;
	if ( pixelShaderIndex > 0 ) {
		BindPixelShader( pixelShaderIndex );
	}
}

/*
================
vxRenderDevice::SetMaterialVertexShader / SetMaterialPixelShader

The same for a program named by a material: retail calls the binding functions there. Names UNVERIFIED
================
*/
ID_INLINE void vxRenderDevice::SetMaterialVertexShader( int value ) {
	vertexShaderIndex = value;
	if ( vertexShaderIndex > 0 ) {
		SetVertexShader( vertexShaderIndex );
	}
}

ID_INLINE void vxRenderDevice::SetMaterialPixelShader( int value ) {
	pixelShaderIndex = value;
	if ( pixelShaderIndex > 0 ) {
		SetPixelShader( pixelShaderIndex );
	}
}

extern const float		vxIdentityMatrix[16];					// 0x8298F340: resets the texture matrix. UNVERIFIED name						// 0x83C24080
extern bool				backEndCommandsRun;					// 0x82E81DE4: set once the back end has run its glow commands. UNVERIFIED name

// Venom's timings, in milliseconds. Struct and member names UNVERIFIED.
struct vxFrameStats_t {
	int					unknown00;							// 0x00: set by an unidentified function (0x8274F2D0)
	int					backEnd;							// 0x04
	int					frontEnd;							// 0x08
	int					gameFrame;							// 0x0C: as of the last draw
	int					gameTic;							// 0x10: the last one
	int					interactions;						// 0x14: GenerateAllInteractions
	int					purge;								// 0x18: model purge at level end
	int					unknown1C;							// 0x1C
};

extern vxFrameStats_t	xenonFrameStats;					// 0x82A3B3A0

#endif /* !__VXRENDERDEVICE_H__ */
