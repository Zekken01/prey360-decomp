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

	void				Init( void );						// 0x82750728: creates the device, compiles the shaders
	void				Shutdown( void );					// 0x8274B2A8
	void				Present( void );					// 0x8274EB78
	void				StartLoadingScreen( class idSessionLocal *session );	// 0x827511C0: loads the legal and loading images for sys_lang, starts the loading-screen thread

	byte				unknown00[0x41];					// UNKNOWN
	bool				presentDisabled;					// 0x41: GLimp_SwapBuffers does nothing while set
	bool				unknown42;							// 0x42: cleared by the loading-screen thread when it stops
	byte				unknown43[0x5D0 - 0x43];			// UNKNOWN
	bool				unknown5D0;							// 0x5D0: UNKNOWN, set before each frame PacifierUpdate runs
};

extern vxRenderDevice	renderDevice;						// 0x83C24080

#endif /* !__VXRENDERDEVICE_H__ */
