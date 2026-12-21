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
	byte				unknown04[0x40 - 0x04];				// UNKNOWN
	int					useScissor;							// 0x40: SetScissor does nothing while 0
	byte				unknown44[0x13C - 0x44];			// UNKNOWN
	int					overrideClearColor;					// 0x13C
	D3DCOLOR			clearColor;							// 0x140
	byte				unknown144[0x1F8 - 0x144];			// UNKNOWN
};

extern vxRenderSettings	renderSettings;						// 0x83C23E88

// Venom's back end bookkeeping at 0x82A3B3C0. Struct and member names UNVERIFIED.
typedef struct {
	int					a, r, g, b;							// 0x00: the color mask last set
	class idImage *		boundImages[8];						// 0x10: per texture unit
	D3DBaseTexture *	boundTextures[8];					// 0x30: per texture unit
	int					unknown50[3];						// 0x50: UNKNOWN
	float				slopeScaleDepthBias;				// 0x5C
	float				depthBias;							// 0x60
} vxBackEndCache_t;

extern vxBackEndCache_t	backEndCache;						// 0x82A3B3C0

class vxRenderDevice {
public:
	bool				IsPresentBlocked( void ) const { return ( presentDisabled || loadingThreadActive ) ? true : false; }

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
	void				SetViewportSize( int w, int h ) { viewportWidth = w; viewportHeight = h; }
						// resolves the frame into resolveTexture
	void				ResolveFrame( void ) { device->Resolve( 0, NULL, resolveTexture, NULL, 0, 0, NULL, 0.0f, 0, NULL ); }
						// qglDepthRange
	void				SetDepthRange( float minZ, float maxZ ) { viewport.MinZ = minZ; viewport.MaxZ = maxZ; device->SetViewport( &viewport ); }
						// vertex colors come from the color array (bool constant 0)
	void				EnableVertexColor( bool enable ) { vertexColorEnabled = enable; SetBoolConstant( 0, enable ); }

	void				Init( void );						// 0x82750728: creates the device, compiles the shaders
	void				Shutdown( void );					// 0x8274B2A8
	void				Present( void );					// 0x8274EB78
	void				StartLoadingScreen( class idSessionLocal *session );	// 0x827511C0: loads the legal and loading images for sys_lang, starts the loading-screen thread
	void				Clear( DWORD flags, D3DCOLOR color, float z, DWORD stencil );	// 0x8274AA50: UNVERIFIED name
	void				SetBuffer( int buffer );			// 0x8274DB90: RB_SetBuffer's D3D side. UNVERIFIED name
	void				SetColorMask( bool r, bool g, bool b, bool a );	// 0x8274AED0: UNVERIFIED name
	void				SetAlphaFunc( D3DCMPFUNC func, float ref );	// 0x8274ACD8: alpha test function and reference. UNVERIFIED name
	void				SetColor( float r, float g, float b, float a );	// 0x8274DA90: the current vertex color (qglColor4f). UNVERIFIED name
	void				SetProjectionMatrix( const float *m );	// 0x8274D130: UNVERIFIED name
	void				SetOrtho( float left, float right, float bottom, float top, float zNear, float zFar );	// 0x8274EB08: qglOrtho as the projection. UNVERIFIED name
	void				SetModelViewMatrix( const float *m );
	void				SetTextureMatrix( const float *m );	// 0x82749348: transposed into c40-c43. UNVERIFIED name	// 0x82749420: VMX transpose into vertex shader constants. UNVERIFIED name
	void				EnableTexCoordArray( bool enable );	// 0x82748DC8: qglEnable/DisableClientState( GL_TEXTURE_COORD_ARRAY ) for the current unit. UNVERIFIED name
	void				EnableTexGen( int coord );			// 0x82748E88: qglEnable( GL_TEXTURE_GEN_S + coord ) for the current unit. UNVERIFIED name
	void				DisableTexGen( int coord );			// 0x82748E18. UNVERIFIED name
	void				SetTexCoord( float s, float t );	// 0x8274BC78: qglTexCoord2f for the current unit (vertex shader constant c53 + unit). UNVERIFIED name
	void				SetPolygonOffset( float factor, float units );	// 0x8274AE30: qglPolygonOffset; retail ignores factor. UNVERIFIED name
	void				SetStencilFunc( D3DCMPFUNC func, DWORD ref, DWORD mask );	// 0x8274AC48: qglStencilFunc. UNVERIFIED name
	void				SetScissor( int x, int y, int w, int h );	// 0x82748210: GL-style rectangle (origin bottom left). UNVERIFIED name
	bool				AcquireThreadOwnership( int owner );	// 0x827483F8: lets this thread use the device while the loading screen runs. UNVERIFIED name
	bool				ReleaseThreadOwnership( int owner );	// 0x82748370. UNVERIFIED name

	byte				unknown00[8];						// UNKNOWN
	D3DDevice *			device;								// 0x08
	byte				unknown0C[0x20 - 0x0C];				// UNKNOWN
	int					vertexColorEnabled;					// 0x20
	float				vertexColor[4];						// 0x24: SetColor's color, vertex shader constant c52
	byte				unknown34[0x40 - 0x34];				// UNKNOWN
	bool				unknown40;							// 0x40: UNKNOWN, RB_SetBuffer clears instead of setting the buffer while set
	bool				presentDisabled;					// 0x41: GLimp_SwapBuffers does nothing while set
	bool				unknown42;							// 0x42: cleared by the loading-screen thread when it stops
	byte				unknown43[0x46 - 0x43];				// UNKNOWN
	bool				threadOwned;						// 0x46: another thread holds the device
	byte				unknown47;
	DWORD				ownerThreadId;						// 0x48
	DWORD				ownerId;							// 0x4C
	byte				unknown50[0x54 - 0x50];				// UNKNOWN
	int					width;								// 0x54: back buffer size
	int					height;								// 0x58
	byte				unknown5C[0x5D0 - 0x5C];			// UNKNOWN
	bool				unknown5D0;							// 0x5D0: UNKNOWN, set before each frame PacifierUpdate runs
	byte				unknown5D1[0x5E4 - 0x5D1];			// UNKNOWN
	D3DTexture *		resolveTexture;						// 0x5E4: RB_CopyRender resolves the frame into it
	int					unknown5E8;							// UNKNOWN
	D3DVIEWPORT9		viewport;							// 0x5EC: depth range for the depth hacks
	byte				unknown604[0x624 - 0x604];			// UNKNOWN
	int					projectionChanged;					// 0x624
	int					polygonOffsetEnabled;				// 0x628
	float				depthBias;							// 0x62C: SetPolygonOffset's units scaled to D3D
	float				slopeScaleDepthBias;				// 0x630
	DWORD				renderStates[D3DRS_MAX];			// 0x634: last value set, indexed by the D3DRS_ value
	int					alphaTestEnable;					// 0xC34: GL_State's alpha test; SetAlphaFunc applies it
	D3DCULL				cullMode;							// 0xC38: GL_Cull writes it, the draw code applies it
	int					stencilTestEnable;					// 0xC3C: UNVERIFIED, cleared where Doom 3 disables GL_STENCIL_TEST
	byte				unknownC40[0x2BE0 - 0xC40];			// UNKNOWN
	float				projectionMatrix[16];				// 0x2BE0: the last projection, with z flipped
	byte				unknown2C20[0x2C70 - 0x2C20];		// UNKNOWN
	int					viewportWidth;						// 0x2C70: RB_SetGL2D sets it to the back buffer size
	int					viewportHeight;						// 0x2C74
	byte				unknown2C78[0x3E80 - 0x2C78];		// UNKNOWN
	BOOL				boolConstants[16];					// 0x3E80: vertex shader bool constants last set (texgen indexes past 16)
	BOOL				texGenDirty;						// 0x3EC0
	BOOL				texGenEnabled[8][4];				// 0x3EC4: per unit, S T R Q
	byte				unknown3F44[0x3F74 - 0x3F44];		// UNKNOWN
	BOOL				texCoordArrayEnabled[3];			// 0x3F74: per unit (the array overlaps texCoords past unit 2)
	float				texCoords[8][4];					// 0x3F80: SetTexCoord's values per unit
};

extern vxRenderDevice	renderDevice;
extern const float		vxIdentityMatrix[16];					// 0x8298F340: resets the texture matrix. UNVERIFIED name						// 0x83C24080
extern bool				backEndCommandsRun;					// 0x82E81DE4: set once the back end has run its glow commands. UNVERIFIED name
extern int				xenonFrameStats[2];					// 0x82A3B3A0: [1] gets the back end time each frame. UNKNOWN

#endif /* !__VXRENDERDEVICE_H__ */
