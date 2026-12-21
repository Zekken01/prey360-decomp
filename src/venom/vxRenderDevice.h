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
						// vertex colors come from the color array (bool constant 0)
	void				EnableVertexColor( bool enable ) { vertexColorEnabled = enable; SetBoolConstant( 0, enable ); }
						// texture coordinates of a unit come from texgen (bool constant unit + 1)
	void				EnableTexGen( int unit, bool enable ) { texGenEnabled[unit] = enable; SetBoolConstant( unit + 1, enable ); }

	void				Init( void );						// 0x82750728: creates the device, compiles the shaders
	void				Shutdown( void );					// 0x8274B2A8
	void				Present( void );					// 0x8274EB78
	void				StartLoadingScreen( class idSessionLocal *session );	// 0x827511C0: loads the legal and loading images for sys_lang, starts the loading-screen thread
	void				Clear( DWORD flags, D3DCOLOR color, float z, DWORD stencil );	// 0x8274AA50: UNVERIFIED name
	void				SetBuffer( int buffer );			// 0x8274DB90: RB_SetBuffer's D3D side. UNVERIFIED name
	void				SetColorMask( bool r, bool g, bool b, bool a );	// 0x8274AED0: UNVERIFIED name
	void				SetAlphaFunc( D3DCMPFUNC func, float ref );	// 0x8274ACD8: alpha test function and reference. UNVERIFIED name
	void				SetColor( float r, float g, float b, float a );	// 0x8274DA90: the current vertex color (qglColor4f). UNVERIFIED name
	void				SetScissor( int x, int y, int w, int h );	// 0x82748210: UNVERIFIED name

	byte				unknown00[8];						// UNKNOWN
	D3DDevice *			device;								// 0x08
	byte				unknown0C[0x20 - 0x0C];				// UNKNOWN
	int					vertexColorEnabled;					// 0x20
	byte				unknown24[0x40 - 0x24];				// UNKNOWN
	bool				unknown40;							// 0x40: UNKNOWN, RB_SetBuffer clears instead of setting the buffer while set
	bool				presentDisabled;					// 0x41: GLimp_SwapBuffers does nothing while set
	bool				unknown42;							// 0x42: cleared by the loading-screen thread when it stops
	byte				unknown43[0x54 - 0x43];				// UNKNOWN
	int					width;								// 0x54: back buffer size
	int					height;								// 0x58
	byte				unknown5C[0x5D0 - 0x5C];			// UNKNOWN
	bool				unknown5D0;							// 0x5D0: UNKNOWN, set before each frame PacifierUpdate runs
	byte				unknown5D1[0x5E4 - 0x5D1];			// UNKNOWN
	D3DTexture *		resolveTexture;						// 0x5E4: RB_CopyRender resolves the frame into it
	byte				unknown5E8[0x634 - 0x5E8];			// UNKNOWN
	DWORD				renderStates[D3DRS_MAX];			// 0x634: last value set, indexed by the D3DRS_ value
	int					alphaTestEnable;					// 0xC34: GL_State's alpha test; SetAlphaFunc applies it
	D3DCULL				cullMode;							// 0xC38: GL_Cull writes it, the draw code applies it
	int					stencilTestEnable;					// 0xC3C: UNVERIFIED, cleared where Doom 3 disables GL_STENCIL_TEST
	byte				unknownC40[0x2C70 - 0xC40];			// UNKNOWN
	int					viewportWidth;						// 0x2C70: RB_SetGL2D sets it to the back buffer size
	int					viewportHeight;						// 0x2C74
	byte				unknown2C78[0x3E80 - 0x2C78];		// UNKNOWN
	BOOL				boolConstants[16];					// 0x3E80: vertex shader bool constants last set
	byte				unknown3EC0[0x3F74 - 0x3EC0];		// UNKNOWN
	int					texGenEnabled[8];					// 0x3F74: per texture unit
};

extern vxRenderDevice	renderDevice;						// 0x83C24080
extern bool				backEndCommandsRun;					// 0x82E81DE4: set once the back end has run its glow commands. UNVERIFIED name
extern int				xenonFrameStats[2];					// 0x82A3B3A0: [1] gets the back end time each frame. UNKNOWN

#endif /* !__VXRENDERDEVICE_H__ */
