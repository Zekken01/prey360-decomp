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

	vxRenderDevice *dev = &renderDevice;
	RECT rect;
	int bottom = dev->height - y;
	rect.left = x;
	rect.top = bottom - h;
	rect.right = x + w;
	rect.bottom = bottom;
	if ( rect.left < 0 ) {
		rect.left = 0;
	}
	if ( rect.right > dev->width ) {
		rect.right = dev->width;
	}
	if ( rect.top < 0 ) {
		rect.top = 0;
	}
	if ( rect.bottom > dev->height ) {
		rect.bottom = dev->height;
	}
	dev->device->SetScissorRect( &rect );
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
void vxRenderDevice::EnableTexCoordArray( BOOL enable ) {
	texCoordArrayEnabled[backEnd.glState.currenttmu] = enable;
	SetBoolConstant( backEnd.glState.currenttmu + 1, enable );
}

/*
================
vxRenderDevice::DisableTexGen
================
*/
void vxRenderDevice::DisableTexGen( int coord ) {
	vxRenderDevice *dev = &renderDevice;
	dev->texGenDirty = TRUE;
	dev->texGenEnabled[backEnd.glState.currenttmu][coord] = FALSE;
	dev->SetBoolConstant( ( backEnd.glState.currenttmu + 1 ) * 4 + coord, FALSE );
}

/*
================
vxRenderDevice::EnableTexGen
================
*/
void vxRenderDevice::EnableTexGen( int coord ) {
	vxRenderDevice *dev = &renderDevice;
	dev->texGenDirty = TRUE;
	dev->texGenEnabled[backEnd.glState.currenttmu][coord] = TRUE;
	dev->SetBoolConstant( ( backEnd.glState.currenttmu + 1 ) * 4 + coord, TRUE );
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
	vxRenderDevice *dev = &renderDevice;
	dev->texCoords[backEnd.glState.currenttmu][0] = s;
	dev->texCoords[backEnd.glState.currenttmu][1] = t;
	dev->device->SetVertexShaderConstantF( 53 + backEnd.glState.currenttmu, dev->texCoords[backEnd.glState.currenttmu], 1 );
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

/*
================
vxRenderDevice::SetVertexShader / SetPixelShader

Bind one of the material programs' shaders, skipping the call if it is bound already.
================
*/
void vxRenderDevice::SetVertexShader( int index ) {
	if ( backEndCache.vertexShader != renderDevice.vertexShaders[index] ) {
		renderDevice.device->SetVertexShader( renderDevice.vertexShaders[index] );
	}
	backEndCache.vertexShader = renderDevice.vertexShaders[index];
}

void vxRenderDevice::SetPixelShader( int index ) {
	if ( backEndCache.pixelShader != renderDevice.pixelShaders[index] ) {
		renderDevice.device->SetPixelShader( renderDevice.pixelShaders[index] );
	}
	backEndCache.pixelShader = renderDevice.pixelShaders[index];
}

/*
================
vxRenderDevice::SetDefaultVertexShader / SetDefaultPixelShader
================
*/
void vxRenderDevice::SetDefaultVertexShader( void ) {
	renderDevice.vertexShaderIndex = -1;
	if ( backEndCache.vertexShader != renderDevice.defaultVertexShader ) {
		renderDevice.device->SetVertexShader( renderDevice.defaultVertexShader );
	}
	backEndCache.vertexShader = renderDevice.defaultVertexShader;
}

void vxRenderDevice::SetDefaultPixelShader( void ) {
	renderDevice.pixelShaderIndex = -1;
	if ( backEndCache.pixelShader != renderDevice.defaultPixelShader ) {
		renderDevice.device->SetPixelShader( renderDevice.defaultPixelShader );
	}
	backEndCache.pixelShader = renderDevice.defaultPixelShader;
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
vxRenderDevice::SetVertexDecl
================
*/
void vxRenderDevice::SetVertexDecl( void ) {
	if ( backEndCache.vertexDecl != vertexDecl ) {
		device->SetVertexDeclaration( vertexDecl );
	}
	backEndCache.vertexDecl = vertexDecl;
}

#define RELEASE_D3D( x ) if ( x ) { x->Release(); } x = NULL;

/*
================
vxRenderDevice::FreeVertexDecls / FreeFixedVertexShaders / FreeFixedPixelShaders
================
*/
void vxRenderDevice::FreeVertexDecls( void ) {
	RELEASE_D3D( renderDevice.unknownDecl5CC );
	RELEASE_D3D( renderDevice.vertexDecl );
}

void vxRenderDevice::FreeFixedVertexShaders( void ) {
	RELEASE_D3D( renderDevice.unknownVertexShader604 );
	RELEASE_D3D( renderDevice.unknownVertexShader608 );
	RELEASE_D3D( renderDevice.defaultVertexShader );
	RELEASE_D3D( renderDevice.unknownVertexShader3FB0 );
}

void vxRenderDevice::FreeFixedPixelShaders( void ) {
	RELEASE_D3D( renderDevice.unknownPixelShader3FBC );
	RELEASE_D3D( renderDevice.unknownPixelShader60C );
	RELEASE_D3D( renderDevice.unknownPixelShader610 );
	RELEASE_D3D( renderDevice.unknownPixelShader614 );
	RELEASE_D3D( renderDevice.defaultPixelShader );
}

/*
================
vxRenderDevice::CreateResolveTexture
================
*/
void vxRenderDevice::CreateResolveTexture( void ) {
	if ( FAILED( renderDevice.device->CreateTexture( renderDevice.width, renderDevice.height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &renderDevice.resolveTexture, NULL ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreateTexture() render target failed" );
	}
}

/*
================
vxRenderDevice::FreeUnknownTextures
================
*/
void vxRenderDevice::FreeUnknownTextures( void ) {
	RELEASE_D3D( renderDevice.unknownTexture5DC );
	RELEASE_D3D( renderDevice.unknownTexture5D4 );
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
vxRenderDevice::SetPositionDecl
================
*/
void vxRenderDevice::SetPositionDecl( void ) {
	if ( backEndCache.vertexDecl != renderDevice.unknownDecl5CC ) {
		renderDevice.device->SetVertexDeclaration( renderDevice.unknownDecl5CC );
	}
	backEndCache.vertexDecl = renderDevice.unknownDecl5CC;
}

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

void vxRenderDevice::CreateVertexDecls( void ) {
	if ( FAILED( renderDevice.device->CreateVertexDeclaration( drawVertElements, &renderDevice.vertexDecl ) ) ) {
		common->Warning( "--- Venom --- CreateVertexDeclaration failed\r\n" );
	}
	if ( FAILED( renderDevice.device->CreateVertexDeclaration( positionElements, &renderDevice.unknownDecl5CC ) ) ) {
		common->Warning( "--- Venom --- CreateVertexDeclaration failed\r\n" );
	}
}

/*
================
vxRenderDevice::ReleaseTexture / ReleaseTexture4

Releases one of an image's two textures and takes it out of the totals.
================
*/
void vxRenderDevice::ReleaseTexture( idImage *image ) {
	vxRenderDevice *dev = &renderDevice;
	if ( dev->device && image && image->texture ) {
		image->texture->Release();
		image->texture = NULL;
		dev->textureMemory -= image->d3dMemory;
		dev->numTextures--;
		if ( image->unknown49 ) {
			dev->numTextures49--;
			dev->textureMemory49 -= image->d3dMemory;
		}
		if ( image->unknown4A ) {
			dev->numTextures4A--;
		} else {
			dev->numTexturesNot4A--;
		}
		image->d3dMemory = 0;
	}
}

void vxRenderDevice::ReleaseTexture4( idImage *image ) {
	vxRenderDevice *dev = &renderDevice;
	if ( dev->device && image && image->texture4 ) {
		image->texture4->Release();
		image->texture4 = NULL;
		dev->textureMemory -= image->d3dMemory;
		dev->numTextures--;
		if ( image->unknown49 ) {
			dev->numTextures49--;
			dev->textureMemory49 -= image->d3dMemory;
		}
		if ( image->unknown4A ) {
			dev->numTextures4A--;
		} else {
			dev->numTexturesNot4A--;
		}
		image->d3dMemory = 0;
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
			renderDevice.device->SetTexture( i, NULL );
		}
		backEndCache.boundImages[i] = NULL;
		backEndCache.boundTextures[i] = NULL;
	}
}

/*
================
vxRenderDevice::CreateTexture / CreateCubeTexture

Create an image's texture (any previous one is released first) and count it in the totals.
================
*/
void vxRenderDevice::CreateTexture( int width, int height, int levels, idImage *image, D3DFORMAT format, BOOL flag ) {
	if ( image->texture ) {
		renderDevice.ReleaseTexture( image );
	}
	if ( SUCCEEDED( renderDevice.device->CreateTexture( width, height, levels, 0, format, D3DPOOL_MANAGED, (D3DTexture **)&image->texture, NULL ) ) ) {
		image->d3dWidth = width;
		image->d3dHeight = height;
		image->d3dMemory = 0;
		image->d3dLevels = image->texture->GetLevelCount();
		renderDevice.textureMemory = image->d3dMemory + renderDevice.textureMemory;
		renderDevice.numTextures++;
		if ( image->unknown49 ) {
			renderDevice.numTextures49++;
			renderDevice.textureMemory49 = image->d3dMemory + renderDevice.textureMemory49;
		} else if ( flag ) {
			renderDevice.numTexturesNot4A++;
		} else {
			renderDevice.numTextures4A++;
		}
	} else {
		common->Warning( "--- Venom --- Failed to Create Texture! - Check Available Memory with Shift & D...", "Error" );
	}
}

void vxRenderDevice::CreateCubeTexture( int size, int levels, idImage *image, D3DFORMAT format, BOOL flag ) {
	if ( image->texture4 ) {
		renderDevice.ReleaseTexture4( image );
	}
	if ( SUCCEEDED( renderDevice.device->CreateCubeTexture( size, levels, 0, format, D3DPOOL_MANAGED, (D3DCubeTexture **)&image->texture4, NULL ) ) ) {
		image->d3dLevels = levels;
		image->d3dWidth = size;
		image->d3dHeight = size;
		image->d3dMemory = 0;
		renderDevice.numTextures++;
		if ( image->unknown49 ) {
			renderDevice.numTextures49++;
			renderDevice.textureMemory49 += image->d3dMemory;
		} else if ( flag ) {
			renderDevice.numTexturesNot4A++;
		} else {
			renderDevice.numTextures4A++;
		}
	} else {
		common->Warning( "--- Venom --- Failed to Create Cube Texture! - Check Available Memory with Shift & D..." );
	}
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
vxRenderDevice::SetSamplerStates

Applies a bound image's sampler states, skipping the ones the sampler already has.
================
*/
void vxRenderDevice::SetSamplerStates( int unit, idImage *image ) {
	if ( unit > 7 || !image ) {
		return;
	}
	vxRenderDevice *dev = &renderDevice;
	if ( dev->samplerStates[unit][0] != image->minFilter ) {
		dev->samplerStates[unit][0] = image->minFilter;
		dev->device->SetSamplerState( unit, D3DSAMP_MINFILTER, image->minFilter );
	}
	if ( dev->samplerStates[unit][1] != image->magFilter ) {
		dev->samplerStates[unit][1] = image->magFilter;
		dev->device->SetSamplerState( unit, D3DSAMP_MAGFILTER, image->magFilter );
	}
	if ( dev->samplerStates[unit][2] != image->mipFilter ) {
		dev->samplerStates[unit][2] = image->mipFilter;
		dev->device->SetSamplerState( unit, D3DSAMP_MIPFILTER, image->mipFilter );
	}
	if ( dev->samplerStates[unit][3] != image->addressU ) {
		dev->samplerStates[unit][3] = image->addressU;
		dev->device->SetSamplerState( unit, D3DSAMP_ADDRESSU, image->addressU );
	}
	if ( dev->samplerStates[unit][4] != image->addressV ) {
		dev->samplerStates[unit][4] = image->addressV;
		dev->device->SetSamplerState( unit, D3DSAMP_ADDRESSV, image->addressV );
	}
	if ( dev->samplerStates[unit][5] != image->addressW ) {
		dev->samplerStates[unit][5] = image->addressW;
		dev->device->SetSamplerState( unit, D3DSAMP_ADDRESSW, image->addressW );
	}
	if ( dev->samplerStates[unit][6] != image->borderColor ) {
		dev->samplerStates[unit][6] = image->borderColor;
		dev->device->SetSamplerState( unit, D3DSAMP_BORDERCOLOR, image->borderColor );
	}
	if ( dev->samplerStates[unit][7] != image->mipMapLodBias ) {
		dev->samplerStates[unit][7] = image->mipMapLodBias;
		dev->device->SetSamplerState( unit, D3DSAMP_MIPMAPLODBIAS, image->mipMapLodBias );
	}
	if ( dev->samplerStates[unit][8] != image->maxAnisotropy ) {
		dev->samplerStates[unit][8] = image->maxAnisotropy;
		dev->device->SetSamplerState( unit, D3DSAMP_MAXANISOTROPY, image->maxAnisotropy );
	}
}

/*
================
vxRenderDevice::LockDynamicBuffers
================
*/
void vxRenderDevice::LockDynamicBuffers( void ) {
	vxRenderDevice *dev = &renderDevice;

	dev->ResetStreams();

	dev->vertexBuffers[dev->vertexCurrent].buffer->Lock( 0, 0, &dev->vertexMapped, 0 );
	dev->vertexLocked = 1;
	dev->vertexBuffers[dev->vertexCurrent].used = 0;

	dev->shadowBuffers[dev->shadowCurrent].buffer->Lock( 0, 0, &dev->shadowMapped, 0 );
	dev->shadowLocked = 1;
	dev->shadowBuffers[dev->shadowCurrent].used = 0;

	dev->indexBuffers[dev->indexCurrent].buffer->Lock( 0, 0, &dev->indexMapped, 0 );
	dev->indexBuffers[dev->indexCurrent].used = 0;
	dev->indexLocked = 1;
}

/*
================
vxRenderDevice::UnlockDynamicBuffers
================
*/
void vxRenderDevice::UnlockDynamicBuffers( void ) {
	vxRenderDevice *dev = &renderDevice;
	int total;

	dev->vertexLocked = 0;
	dev->shadowLocked = 0;
	dev->indexLocked = 0;

	dev->vertexBuffers[dev->vertexCurrent].buffer->Unlock();
	dev->vertexPercent = ( dev->vertexBuffers[dev->vertexCurrent].used * sizeof( idDrawVert ) ) * ( 100.0f / dev->vertexBufferSize );
	total = dev->vertexBuffers[dev->vertexCurrent].used + dev->vertexUsedTotal;
	if ( dev->vertexPeak < total ) {
		dev->vertexPeak = total;
		dev->vertexPeakReached = true;
	}
	dev->vertexUsedTotal = 0;

	dev->shadowBuffers[dev->shadowCurrent].buffer->Unlock();
	dev->shadowPercent = ( dev->shadowBuffers[dev->shadowCurrent].used * sizeof( shadowCache_t ) ) * ( 100.0f / dev->shadowBufferSize );
	total = dev->shadowBuffers[dev->shadowCurrent].used + dev->shadowUsedTotal;
	if ( dev->shadowPeak < total ) {
		dev->shadowPeak = total;
		dev->shadowPeakReached = true;
	}
	dev->shadowUsedTotal = 0;

	dev->indexBuffers[dev->indexCurrent].buffer->Unlock();
	dev->indexPercent = ( dev->indexBuffers[dev->indexCurrent].used * 4 ) * ( 100.0f / dev->indexBufferSize );
	if ( dev->indexPeak < dev->indexBuffers[dev->indexCurrent].used + dev->indexUsedTotal ) {
		dev->indexPeakReached = true;
		dev->indexPeak = dev->indexBuffers[dev->indexCurrent].used + dev->indexUsedTotal;
	}
	dev->indexUsedTotal = 0;
}

/*
================
vxRenderDevice::FlushIndexBatches

Copies the indexes of the batches queued this frame into the batch index ring, then moves
every dynamic ring on to its next buffer.
================
*/
void vxRenderDevice::FlushIndexBatches( void ) {
	vxRenderDevice *dev = &renderDevice;

	if ( !dev->batchIndexBuffers[dev->batchIndexCurrent].buffer ) {
		return;
	}
	if ( dev->batchIndexLocked != 0 ) {
		return;
	}
	if ( !dev->numBatches ) {
		return;
	}

	if ( dev->currentIndexBuffer == dev->batchIndexBuffers[dev->batchIndexCurrent].buffer ) {
		dev->device->SetIndices( NULL );
		dev->currentIndexBuffer = NULL;
	}

	dev->batchIndexBuffers[dev->batchIndexCurrent].buffer->Lock( 0, 0, &dev->batchIndexMapped, 0 );
	dev->batchIndexBuffers[dev->batchIndexCurrent].used = 0;

	int offset = 0;
	for ( int i = dev->numBatches - 1; i >= 0; i-- ) {
		vxIndexBatch_t *batch = dev->batches[i];
		if ( renderSettings.useIndexBatches ) {
			if ( batch->source ) {
				int num = batch->numSourceIndexes;
				if ( num * 4 + offset < dev->batchIndexBufferSize ) {
					memcpy( dev->batchIndexMapped, batch->sourceIndexes, num * 4 );
					vxIndexBatch_t *source = batch->source;
					batch->primitiveType = D3DPT_TRIANGLELIST;
					batch->baseVertexIndex = 0;
					batch->numIndexes = num;
					batch->indexBuffer = dev->batchIndexBuffers[dev->batchIndexCurrent].buffer;
					batch->primitiveCount = num / 3;
					batch->startIndex = dev->batchIndexBuffers[dev->batchIndexCurrent].used;
					batch->unknown48 = source->unknown48;
					batch->streams = source->streams;
					batch->state = 2;
					offset += num * 4;
					dev->batchIndexBuffers[dev->batchIndexCurrent].used += num;
					dev->batchIndexMapped = (byte *)dev->batchIndexMapped + num * 4;
				} else if ( batch->source ) {
					dev->batchIndexUsedTotal += batch->numSourceIndexes;
				}
			}
		} else {
			batch->streams.d[0] = 0;
			batch->indexBuffer = NULL;
		}
	}

	dev->batchIndexPercent = ( dev->batchIndexBuffers[dev->batchIndexCurrent].used * 4 ) * ( 100.0f / dev->batchIndexBufferSize );
	if ( dev->batchIndexPeak < dev->batchIndexBuffers[dev->batchIndexCurrent].used + dev->batchIndexUsedTotal ) {
		dev->batchIndexPeakReached = true;
		dev->batchIndexPeak = dev->batchIndexBuffers[dev->batchIndexCurrent].used + dev->batchIndexUsedTotal;
	}
	dev->batchIndexUsedTotal = 0;
	dev->batchIndexBuffers[dev->batchIndexCurrent].buffer->Unlock();

	if ( ++dev->vertexCurrent >= dev->vertexCount ) {
		dev->vertexCurrent = 0;
	}
	if ( ++dev->indexCurrent >= dev->indexCount ) {
		dev->indexCurrent = 0;
	}
	if ( ++dev->shadowCurrent >= dev->shadowCount ) {
		dev->shadowCurrent = 0;
	}
	if ( ++dev->batchIndexCurrent >= dev->batchIndexCount ) {
		dev->batchIndexCurrent = 0;
	}
}
