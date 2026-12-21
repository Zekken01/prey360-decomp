/*
===============================================================================

	Venom's Direct3D device object: small state functions. See vxRenderDevice.h.
	Function and member names are UNVERIFIED. Retail addresses the global renderDevice rather
	than `this` in most of these. Where it reloads values after stores (EnableTexGen, SetTexCoord)
	the code looks like `this` folded to the global by the linker, which our link does not do.

===============================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "vxRenderDevice.h"
#include <xboxmath.h>
#include "../renderer/tr_local.h"

// the bits of a float, for exact compares. Name UNVERIFIED
static ID_INLINE int FloatBits( float f ) {
	return *(int *)&f;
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
	rect.top = renderDevice.height - y - h;
	rect.right = x + w;
	rect.bottom = renderDevice.height - y;
	if ( rect.left < 0 ) {
		rect.left = 0;
	}
	if ( rect.right > renderDevice.width ) {
		rect.right = renderDevice.width;
	}
	if ( rect.top < 0 ) {
		rect.top = 0;
	}
	if ( rect.bottom > renderDevice.height ) {
		rect.bottom = renderDevice.height;
	}
	renderDevice.device->SetScissorRect( &rect );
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
		ownerId = owner;
		ownerThreadId = threadId;
		threadOwned = true;
		device->AcquireThreadOwnership();
	}
	return true;
}

/*
================
vxRenderDevice::Clear
================
*/
void vxRenderDevice::Clear( DWORD flags, D3DCOLOR color, float z, DWORD stencil ) {
	// z is not used: retail always clears depth to 1
	if ( renderSettings.fillMode == D3DFILL_WIREFRAME ) {
		renderDevice.device->Clear( 0, NULL, flags, D3DCOLOR_ARGB( 255, 64, 64, 64 ), 1.0f, stencil );
	} else if ( renderSettings.overrideClearColor ) {
		renderDevice.device->Clear( 0, NULL, flags, renderSettings.clearColor, 1.0f, stencil );
	} else {
		renderDevice.device->Clear( 0, NULL, flags, color, 1.0f, stencil );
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
	renderDevice.SetRenderState( D3DRS_ALPHAFUNC, func );
	renderDevice.SetRenderState( D3DRS_ALPHAREF, alphaRef );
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
vxRenderDevice::SetColor

The colors are compared bit for bit.
================
*/
void vxRenderDevice::SetColor( float r, float g, float b, float a ) {
	if ( FloatBits( r ) == *(int *)&renderDevice.vertexColor[0] && FloatBits( g ) == *(int *)&renderDevice.vertexColor[1] &&
		 FloatBits( b ) == *(int *)&renderDevice.vertexColor[2] && FloatBits( a ) == *(int *)&renderDevice.vertexColor[3] ) {
		return;
	}
	renderDevice.vertexColor[0] = r;
	renderDevice.vertexColor[1] = g;
	renderDevice.vertexColor[2] = b;
	renderDevice.vertexColor[3] = a;
	renderDevice.device->SetVertexShaderConstantF( 52, renderDevice.vertexColor, 1 );
}

/*
================
vxRenderDevice::SetStencilFunc

Retail sets the mask to 255 whatever is passed (every caller passes 255).
================
*/
void vxRenderDevice::SetStencilFunc( D3DCMPFUNC func, DWORD ref, DWORD mask ) {
	renderDevice.SetRenderState( D3DRS_STENCILFUNC, func );
	renderDevice.SetRenderState( D3DRS_STENCILREF, ref );
	renderDevice.SetRenderState( D3DRS_STENCILMASK, 255 );
}

/*
================
vxRenderDevice::EnableTexCoordArray
================
*/
void vxRenderDevice::EnableTexCoordArray( bool enable ) {
	texCoordArrayEnabled[backEnd.glState.currenttmu] = enable;
	SetBoolConstant( backEnd.glState.currenttmu + 1, enable );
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
vxRenderDevice::SetPolygonOffset
================
*/
void vxRenderDevice::SetPolygonOffset( float factor, float units ) {
	renderDevice.depthBias = units * ( 1.0f / 16777216.0f );
	backEndCache.depthBias = renderDevice.depthBias;
	backEndCache.slopeScaleDepthBias = renderDevice.slopeScaleDepthBias;
	if ( renderDevice.polygonOffsetEnabled ) {
		renderDevice.SetRenderState( D3DRS_DEPTHBIAS, FloatBits( renderDevice.depthBias ) );
		renderDevice.SetRenderState( D3DRS_SLOPESCALEDEPTHBIAS, FloatBits( renderDevice.slopeScaleDepthBias ) );
	}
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
vxRenderDevice::SetProjectionMatrix

Keeps a copy with the z row flipped, and uploads the transpose of the original to
vertex shader constants c36-c39.
================
*/
void vxRenderDevice::SetProjectionMatrix( const float *m ) {
	D3DXMATRIX transposed;

	renderDevice.projectionChanged = 1;
	memcpy( renderDevice.projectionMatrix, m, sizeof( renderDevice.projectionMatrix ) );
	renderDevice.projectionMatrix[10] *= -1.0f;
	renderDevice.projectionMatrix[11] *= -1.0f;
	D3DXMatrixTranspose( &transposed, (const D3DXMATRIX *)m );
	renderDevice.device->SetVertexShaderConstantF( 36, (const float *)&transposed, 4 );
}

const float vxIdentityMatrix[16] = {
	1, 0, 0, 0,
	0, 1, 0, 0,
	0, 0, 1, 0,
	0, 0, 0, 1
};

/*
================
vxRenderDevice::SetTextureMatrix

qglMatrixMode( GL_TEXTURE ) + qglLoadMatrixf: the transpose goes straight into the
write-combined constants c40-c43.
================
*/
void vxRenderDevice::SetTextureMatrix( const float *m ) {
	XMMATRIX transposed = XMMatrixTranspose( XMLoadFloat4x4( (const XMFLOAT4X4 *)m ) );
	D3DVECTOR4 *constants;

	renderDevice.device->GpuBeginVertexShaderConstantF4( 40, &constants, 4 );
	XMStoreFloat4x4A( (XMFLOAT4X4A *)constants, transposed );
}
