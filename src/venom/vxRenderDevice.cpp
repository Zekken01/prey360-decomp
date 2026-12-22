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
#include <xmedia.h>
#include "../renderer/tr_local.h"

// the bits of a float, for exact compares. Name UNVERIFIED
static ID_INLINE int FloatBits( float f ) {
	return *(int *)&f;
}

vxRenderSettings	renderSettings;		// 0x83C23E88
idStr				xenonDrivePath( "d:\\" );	// 0x829C0CA0
vxRenderDevice		renderDevice;		// 0x83C24080

// XENON: Venom's renderer cvars. Their uses are not found yet
idCVar ven_fastDrawElements( "ven_fastDrawElements", "1", CVAR_RENDERER | CVAR_BOOL, "", idCmdSystem::ArgCompletion_Boolean );
idCVar ven_imageDimensionMask( "ven_imageDimensionMask", "0", CVAR_RENDERER | CVAR_INTEGER, "" );
idCVar ven_currentImage( "ven_currentImage", "", CVAR_RENDERER, "" );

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
	rect.left = x;
	rect.right = x + w;
	rect.bottom = dev->height - y;
	rect.top = dev->height - y - h;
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
vxRenderDevice::UnbindTexture
================
*/
void vxRenderDevice::UnbindTexture( int unit ) {
	if ( renderDevice.device ) {
		if ( backEndCache.boundTextures[unit] ) {
			renderDevice.device->SetTexture( unit, NULL );
		}
		backEndCache.boundImages[unit] = NULL;
		backEndCache.boundTextures[unit] = NULL;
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
		renderDevice.textureMemory += image->d3dMemory;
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

/*
================
vxRenderDevice::CreateShadowVertexStream

XENON: creates a vertex buffer of 16-byte shadow vertexes. Name UNVERIFIED (0x82747738).
================
*/
bool vxRenderDevice::CreateShadowVertexStream( vxVertexStream_t *stream ) {
	vxRenderDevice *dev = &renderDevice;
	if ( dev->device && stream ) {
		int bytes = stream->numVertexes * sizeof( shadowCache_t );
		stream->stride = sizeof( shadowCache_t );
		dev->device->CreateVertexBuffer( bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &stream->buffer, NULL );
		if ( stream->buffer ) {
			dev->numVertexStreams++;
			dev->vertexStreamMemory += bytes;
			stream->bytes = bytes;
			stream->loaded = true;
			return true;
		}
	}
	return false;
}

/*
================
vxRenderDevice::CreateVertexStream

XENON: creates the vertex buffer for a model's geometry. Name UNVERIFIED (0x827477D0).
================
*/
bool vxRenderDevice::CreateVertexStream( vxVertexStream_t *stream ) {
	vxRenderDevice *dev = &renderDevice;
	if ( dev->device && stream ) {
		int bytes = stream->numVertexes * sizeof( idDrawVert );
		stream->stride = sizeof( idDrawVert );
		dev->device->CreateVertexBuffer( bytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &stream->buffer, NULL );
		if ( stream->buffer ) {
			dev->numVertexStreams++;
			dev->vertexStreamMemory += bytes;
			stream->bytes = bytes;
			stream->loaded = true;
			return true;
		}
	}
	return false;
}

/*
================
vxRenderDevice::CreateIndexStream

XENON: creates the index buffer for a model's geometry, 16-bit unless there are more than 65536
indexes. Name UNVERIFIED (0x82747618).
================
*/
bool vxRenderDevice::CreateIndexStream( vxIndexStream_t *stream ) {
	vxRenderDevice *dev = &renderDevice;
	if ( dev->device && stream ) {
		stream->indexSize = ( stream->numIndexes > 0x10000 ) ? 4 : 2;
		D3DFORMAT format = ( stream->indexSize == 2 ) ? D3DFMT_INDEX16 : D3DFMT_INDEX32;
		int bytes = stream->numIndexes * stream->indexSize;
		dev->device->CreateIndexBuffer( bytes, D3DUSAGE_WRITEONLY, format, D3DPOOL_DEFAULT, &stream->buffer, NULL );
		if ( stream->buffer ) {
			dev->numIndexStreams++;
			dev->indexStreamMemory += bytes;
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
vxRenderDevice::CopyToDynamicBuffers

XENON: copies a surface's vertexes and indexes into the current dynamic rings and points its
geometry at them. Returns false when either ring is full. Name UNVERIFIED (0x82748020).
================
*/
bool vxRenderDevice::CopyToDynamicBuffers( srfTriangles_t *tri ) {
	bool ok = true;
	vxRenderDevice *dev = &renderDevice;

	if ( dev->vertexLocked ) {
		if ( dev->vertexBuffers[dev->vertexCurrent].used + tri->numVerts < dev->vertexCapacity ) {
			tri->xenonGeometry.vertexes.firstVertex = dev->vertexBuffers[dev->vertexCurrent].used;
			tri->xenonGeometry.vertexes.buffer = dev->vertexBuffers[dev->vertexCurrent].buffer;
			tri->xenonGeometry.vertexes.numVertexes = tri->numVerts;
			tri->xenonGeometry.vertexes.stride = dev->vertexBuffers[dev->vertexCurrent].stride;
			memcpy( dev->vertexMapped, tri->verts, tri->numVerts * sizeof( idDrawVert ) );
			dev->vertexMapped = (byte *)dev->vertexMapped + tri->numVerts * sizeof( idDrawVert );
			dev->vertexBuffers[dev->vertexCurrent].used += tri->numVerts;
		} else {
			ok = false;
			tri->xenonGeometry.vertexes.buffer = NULL;
		}
	}

	if ( dev->indexLocked ) {
		if ( dev->indexBuffers[dev->indexCurrent].used + tri->numIndexes < dev->indexCapacity ) {
			tri->xenonGeometry.indexes.indexSize = sizeof( glIndex_t );
			tri->xenonGeometry.indexes.numIndexes = tri->numIndexes;
			tri->xenonGeometry.indexes.buffer = dev->indexBuffers[dev->indexCurrent].buffer;
			tri->xenonGeometry.indexes.primitiveCount = tri->numIndexes / 3;
			tri->xenonGeometry.indexes.baseVertexIndex = tri->xenonGeometry.vertexes.firstVertex;
			tri->xenonGeometry.indexes.startIndex = dev->indexBuffers[dev->indexCurrent].used;
			memcpy( dev->indexMapped, tri->indexes, tri->numIndexes * sizeof( glIndex_t ) );
			dev->indexBuffers[dev->indexCurrent].used += tri->numIndexes;
			dev->indexMapped = (byte *)dev->indexMapped + tri->numIndexes * sizeof( glIndex_t );
		} else {
			tri->xenonGeometry.indexes.buffer = NULL;
			return false;
		}
	}

	return ok;
}

/*
================
vxRenderDevice::CreateBatchIndexBuffers

XENON: creates the ring of 32-bit index buffers the light batches are copied into. Name UNVERIFIED
(0x82747868).
================
*/
void vxRenderDevice::CreateBatchIndexBuffers( int numIndexes, int count ) {
	vxRenderDevice *dev = &renderDevice;
	dev->batchIndexCapacity = numIndexes;
	if ( !dev->device ) {
		return;
	}
	int bytes = numIndexes * sizeof( glIndex_t );
	dev->batchIndexCount = 0;
	if ( bytes <= 0 || count <= 0 ) {
		return;
	}
	for ( int i = 0 ; i < count ; i++ ) {
		if ( SUCCEEDED( dev->device->CreateIndexBuffer( bytes, D3DUSAGE_WRITEONLY, D3DFMT_INDEX32, D3DPOOL_DEFAULT, &dev->batchIndexBuffers[i].buffer, NULL ) ) ) {
			dev->numIndexStreams++;
			dev->indexStreamMemory += bytes;
			dev->batchIndexBuffers[i].indexSize = sizeof( glIndex_t );
			dev->batchIndexBuffers[i].used = 0;
			dev->batchIndexBufferSize = bytes;
			dev->batchIndexBuffers[i].bytes = bytes;
			dev->batchIndexCount++;
		} else {
			common->FatalError( "Unable to Create LightTri Buffers!\n" );
		}
	}
}

/*
================
vxRenderDevice::RemoveBatch

XENON: takes a batch off the queue, moving the last one into its place. Name UNVERIFIED (0x82747950).
================
*/
void vxRenderDevice::RemoveBatch( vxIndexBatch_t *batch ) {
	vxRenderDevice *dev = &renderDevice;
	unsigned int i;
	for ( i = 0 ; i < dev->numBatches ; i++ ) {
		if ( batch == dev->batches[i] ) {
			break;
		}
	}
	if ( i < dev->numBatches ) {
		dev->numBatches--;
		dev->batches[i] = dev->batches[dev->numBatches];
	}
}

/*
================
vxRenderDevice::AddBatch

XENON: queues a batch, growing the queue by doubling (32 to start). Name UNVERIFIED (0x827479B8).
================
*/
void vxRenderDevice::AddBatch( vxIndexBatch_t *batch ) {
	vxRenderDevice *dev = &renderDevice;
	if ( dev->numBatches >= dev->maxBatches ) {
		dev->maxBatches = dev->maxBatches ? dev->maxBatches * 2 : 32;
		dev->batches = (vxIndexBatch_t **)realloc( dev->batches, dev->maxBatches * sizeof( vxIndexBatch_t * ) );
	}
	dev->batches[dev->numBatches] = batch;
	dev->numBatches++;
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
	vxRenderDevice *dev = &renderDevice;
	int used = dev->shadowBuffers[dev->shadowCurrent].used;
	int full = ( used + numVerts ) * dev->shadowBuffers[dev->shadowCurrent].stride >= dev->shadowBuffers[dev->shadowCurrent].bytes;
	if ( dev->shadowLocked ) {
		if ( !full ) {
			stream->firstVertex = used;
			*mapped = dev->shadowMapped;
			stream->numVertexes = numVerts;
			stream->buffer = dev->shadowBuffers[dev->shadowCurrent].buffer;
			stream->stride = dev->shadowBuffers[dev->shadowCurrent].stride;
			dev->shadowMapped = (byte *)dev->shadowMapped + numVerts * sizeof( shadowCache_t );
			dev->shadowBuffers[dev->shadowCurrent].used += numVerts;
			return;
		}
	}
	if ( full ) {
		dev->shadowUsedTotal += numVerts;
	}
	*mapped = NULL;
	stream->buffer = NULL;
}

void vxRenderDevice::AllocIndexes( int numIndexes, vxIndexStream_t *stream, void **mapped ) {
	vxRenderDevice *dev = &renderDevice;
	int used = dev->indexBuffers[dev->indexCurrent].used;
	int full = ( used + numIndexes ) * (int)sizeof( glIndex_t ) >= dev->indexBuffers[dev->indexCurrent].bytes;
	if ( dev->indexLocked ) {
		if ( !full ) {
			*mapped = dev->indexMapped;
			stream->indexSize = sizeof( glIndex_t );
			stream->numIndexes = numIndexes;
			stream->buffer = dev->indexBuffers[dev->indexCurrent].buffer;
			stream->primitiveCount = numIndexes / 3;
			stream->startIndex = dev->indexBuffers[dev->indexCurrent].used;
			dev->indexBuffers[dev->indexCurrent].used += numIndexes;
			dev->indexMapped = (byte *)dev->indexMapped + numIndexes * sizeof( glIndex_t );
			return;
		}
	}
	if ( full ) {
		dev->indexUsedTotal += numIndexes;
	}
	*mapped = NULL;
	stream->buffer = NULL;
}

void vxRenderDevice::AllocVertexes( int numVerts, vxVertexStream_t *stream, void **mapped ) {
	vxRenderDevice *dev = &renderDevice;
	int used = dev->vertexBuffers[dev->vertexCurrent].used;
	int full = ( used + numVerts ) * dev->vertexBuffers[dev->vertexCurrent].stride >= dev->vertexBuffers[dev->vertexCurrent].bytes;
	if ( dev->vertexLocked ) {
		if ( !full ) {
			stream->firstVertex = used;
			*mapped = dev->vertexMapped;
			stream->numVertexes = numVerts;
			stream->buffer = dev->vertexBuffers[dev->vertexCurrent].buffer;
			stream->stride = dev->vertexBuffers[dev->vertexCurrent].stride;
			dev->vertexMapped = (byte *)dev->vertexMapped + numVerts * sizeof( idDrawVert );
			dev->vertexBuffers[dev->vertexCurrent].used += numVerts;
			return;
		}
	}
	if ( full ) {
		dev->vertexUsedTotal += numVerts;
	}
	*mapped = NULL;
	stream->buffer = NULL;
}

/*
================
vxRenderDevice::CreateDynamicBuffers

XENON: creates the dynamic vertex, index and shadow vertex rings. The index and shadow rings get
the same number of buffers. Name UNVERIFIED (0x82747D70).
================
*/
void vxRenderDevice::CreateDynamicBuffers( int numVerts, int numVertexBuffers, int numIndexes, int numBuffers, int numShadowVerts ) {
	vxRenderDevice *dev = &renderDevice;
	int vertexBytes = numVerts * sizeof( idDrawVert );
	int indexBytes = numIndexes * sizeof( glIndex_t );
	int shadowBytes = numShadowVerts * sizeof( shadowCache_t );
	int i;

	dev->vertexRingSize = numVerts;
	dev->indexRingSize = numIndexes;
	dev->shadowRingSize = numShadowVerts;
	dev->vertexCount = dev->indexCount = dev->shadowCount = 0;
	dev->vertexCurrent = dev->indexCurrent = dev->shadowCurrent = dev->batchIndexCurrent = 0;
	memset( dev->vertexBuffers, 0, sizeof( dev->vertexBuffers ) );
	memset( dev->indexBuffers, 0, sizeof( dev->indexBuffers ) );
	memset( dev->shadowBuffers, 0, sizeof( dev->shadowBuffers ) );
	memset( dev->batchIndexBuffers, 0, sizeof( dev->batchIndexBuffers ) );

	for ( i = 0 ; i < numVertexBuffers ; i++ ) {
		if ( SUCCEEDED( dev->device->CreateVertexBuffer( vertexBytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &dev->vertexBuffers[i].buffer, NULL ) ) ) {
			dev->numVertexStreams++;
			dev->vertexStreamMemory += vertexBytes;
			dev->vertexMapped = NULL;
			dev->vertexBuffers[i].unknown04 = 0;
			dev->vertexBuffers[i].used = 0;
			dev->vertexBufferSize = vertexBytes;
			dev->vertexCapacity = numVerts;
			dev->vertexBuffers[i].bytes = vertexBytes;
			dev->vertexBuffers[i].stride = sizeof( idDrawVert );
			dev->vertexCount++;
		} else {
			common->FatalError( "Unable to Create Dynamic Vertex Buffers, Check Memory Status\n" );
		}
	}

	for ( i = 0 ; i < numBuffers ; i++ ) {
		if ( SUCCEEDED( dev->device->CreateIndexBuffer( indexBytes, D3DUSAGE_WRITEONLY, D3DFMT_INDEX32, D3DPOOL_DEFAULT, &dev->indexBuffers[i].buffer, NULL ) ) ) {
			dev->numIndexStreams++;
			dev->indexStreamMemory += indexBytes;
			dev->indexBuffers[i].indexSize = sizeof( glIndex_t );
			dev->indexBuffers[i].used = 0;
			dev->indexBufferSize = indexBytes;
			dev->indexCapacity = numIndexes;
			dev->indexBuffers[i].bytes = indexBytes;
			dev->indexCount++;
		} else {
			common->FatalError( "Unable to Create Dynamic Index Buffers, Check Memory Status\n" );
		}
	}

	for ( i = 0 ; i < numBuffers ; i++ ) {
		if ( SUCCEEDED( dev->device->CreateVertexBuffer( shadowBytes, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &dev->shadowBuffers[i].buffer, NULL ) ) ) {
			dev->numVertexStreams++;
			dev->vertexStreamMemory += shadowBytes;
			dev->shadowMapped = NULL;
			dev->shadowBuffers[i].unknown04 = 0;
			dev->shadowBuffers[i].used = 0;
			dev->shadowBufferSize = shadowBytes;
			dev->shadowCapacity = numShadowVerts;
			dev->shadowBuffers[i].bytes = shadowBytes;
			dev->shadowBuffers[i].stride = sizeof( shadowCache_t );
			dev->shadowCount++;
		} else {
			common->FatalError( "Unable to Create Dynamic Shadow Buffers, Check Memory Status\n" );
		}
	}
}

/*
================
vxRenderDevice::SetViewport

XENON: keeps the viewport size; the origin is not used. (0x827482C8)
================
*/
void vxRenderDevice::SetViewport( int x, int y, int w, int h ) {
	renderDevice.viewportWidth = w;
	renderDevice.viewportHeight = h;
}

/*
================
vxRenderDevice::DepthRangeNormal / DepthRangeModel / DepthRangeWeapon

XENON: the depth ranges qglDepthRange set for the depth hacks. (0x827482E0, 0x82748310, 0x82748340)
================
*/
void vxRenderDevice::DepthRangeNormal( void ) {
	renderDevice.viewport.MinZ = 0.0f;
	renderDevice.viewport.MaxZ = 1.0f;
	renderDevice.device->SetViewport( &renderDevice.viewport );
}

void vxRenderDevice::DepthRangeModel( void ) {
	renderDevice.viewport.MinZ = 0.0f;
	renderDevice.viewport.MaxZ = 1.0f;
	renderDevice.device->SetViewport( &renderDevice.viewport );
}

void vxRenderDevice::DepthRangeWeapon( void ) {
	renderDevice.viewport.MinZ = 0.0f;
	renderDevice.viewport.MaxZ = 0.5f;
	renderDevice.device->SetViewport( &renderDevice.viewport );
}

/*
================
vxRenderDevice::DrawGeometry

XENON: draws a surface's prebuilt geometry as a triangle list. Name UNVERIFIED (0x82748470).
================
*/
void vxRenderDevice::DrawGeometry( srfTriangles_t *tri ) {
	if ( !tri->xenonGeometry.vertexes.buffer || !tri->xenonGeometry.indexes.buffer ) {
		return;
	}
	vxRenderDevice *dev = &renderDevice;
	if ( dev->currentVertexBuffer != tri->xenonGeometry.vertexes.buffer ) {
		dev->device->SetStreamSource( 0, tri->xenonGeometry.vertexes.buffer, 0, tri->xenonGeometry.vertexes.stride );
		dev->currentVertexBuffer = tri->xenonGeometry.vertexes.buffer;
	}
	if ( dev->currentIndexBuffer != tri->xenonGeometry.indexes.buffer ) {
		dev->device->SetIndices( tri->xenonGeometry.indexes.buffer );
		dev->currentIndexBuffer = tri->xenonGeometry.indexes.buffer;
	}
	dev->device->DrawIndexedPrimitive( D3DPT_TRIANGLELIST, tri->xenonGeometry.indexes.baseVertexIndex, 0, 0,
										tri->xenonGeometry.indexes.startIndex, tri->xenonGeometry.indexes.primitiveCount );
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
vxRenderDevice::InFeedingTowerB

XENON: true while the map being loaded is game/feedingtowerb. Name UNVERIFIED (0x82748A08).
================
*/
bool vxRenderDevice::InFeedingTowerB( void ) {
	return ( renderSettings.mapName.Find( "game/feedingtowerb", false ) != -1 ) ? true : false;
}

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

// the video being played. Names UNVERIFIED
float				videoTime;				// 0x82A3AC70: seconds
DWORD					videoTicks;				// 0x82A3AC74
DWORD				videoStartTime;			// 0x82A3AC78
bool					videoMuted;				// 0x82A3AC7C
IXAudioSourceVoice *	videoVoice;				// 0x82A3AC80
float				videoSkipTime;			// 0x82E81E0C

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
	if ( status.Status == XMEDIA_PLAYER_STOPPED ) {
		return true;
	}
	renderDevice.device->Clear( 0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 1 );
	player->RenderNextFrame( 0, NULL );
	renderDevice.device->Present( NULL, NULL, NULL, NULL );
	videoTicks = GetTickCount() - videoStartTime;
	videoTime = videoTicks * 0.001f;
	return false;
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
	if ( player ) {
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
	}
	if ( renderDevice.presentDisabled ) {
		renderDevice.ReleaseThreadOwnership( 0 );
	}
}

/*
================
vxRenderDevice::ReleaseQuadBuffer
================
*/
void vxRenderDevice::ReleaseQuadBuffer( void ) {
	if ( renderDevice.quadBuffer ) {
		renderDevice.quadBuffer->Release();
		renderDevice.quadBuffer = NULL;
	}
}

/*
================
vxRenderDevice::CreateQuadBuffer

A quad over the whole back buffer, half a pixel up and left, as a triangle fan.
================
*/
void vxRenderDevice::CreateQuadBuffer( void ) {
	idDrawVert *v;

	renderDevice.device->CreateVertexBuffer( 4 * sizeof( idDrawVert ), D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &renderDevice.quadBuffer, NULL );
	renderDevice.numVertexStreams++;
	renderDevice.vertexStreamMemory += 4 * sizeof( idDrawVert );
	renderDevice.quadBuffer->Lock( 0, 0, (void **)&v, 0 );
	v[0].xyz.Set( -0.5f, -0.5f, 0.0f );
	v[0].st.Set( 0.0f, 0.0f );
	*(int *)v[0].color = -1;
	v[1].xyz.Set( renderDevice.width - 0.5f, -0.5f, 0.0f );
	v[1].st.Set( 1.0f, 0.0f );
	*(int *)v[1].color = -1;
	v[2].xyz.Set( renderDevice.width - 0.5f, renderDevice.height - 0.5f, 0.0f );
	v[2].st.Set( 1.0f, 1.0f );
	*(int *)v[2].color = -1;
	v[3].xyz.Set( -0.5f, renderDevice.height - 0.5f, 0.0f );
	v[3].st.Set( 0.0f, 1.0f );
	*(int *)v[3].color = -1;
	renderDevice.quadBuffer->Unlock();
}

/*
================
vxRenderDevice::CreateRenderTargets
================
*/
void vxRenderDevice::CreateRenderTargets( void ) {
	if ( FAILED( renderDevice.device->CreateTexture( renderDevice.width, renderDevice.height, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &renderDevice.unknownTexture5D4, NULL ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreateTexture failed" );
	}
	renderDevice.unknownTexture5D8 = renderDevice.unknownTexture5D4;
	if ( FAILED( renderDevice.device->CreateRenderTarget( 256, 256, D3DFMT_X8R8G8B8, renderDevice.unknown5E8 ? D3DMULTISAMPLE_2_SAMPLES : D3DMULTISAMPLE_NONE, 0, FALSE, &renderDevice.unknownSurface5E0, NULL ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreateRenderTarget failed" );
	}
	if ( FAILED( renderDevice.device->CreateTexture( 256, 256, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &renderDevice.unknownTexture5DC, NULL ) ) ) {
		common->Warning( "--- Venom --- m_pD3DDevice->CreateTexture failed" );
	}
}

/*
================
vxRenderDevice::IsCompressedFormat
================
*/
BOOL vxRenderDevice::IsCompressedFormat( int format ) {
	return format >= D3DFMT_DXT1 || ( format >= D3DFMT_LIN_DXT1 && format <= D3DFMT_LIN_DXT4 );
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
	XMStoreFloat4x4A( (XMFLOAT4X4A *)constants, XMLoadFloat4x4( (const XMFLOAT4X4 *)m ) );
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

void vxRenderDevice::SetTextureEnabled( BOOL enable ) {
	textureEnabled = enable;
	SetBoolConstant( 13, enable );
}

void vxRenderDevice::SetUnknown34( BOOL enable ) {
	unknown34 = enable;
	SetBoolConstant( 12, enable );
}

void vxRenderDevice::EnableVertexColor( BOOL enable ) {
	vertexColorEnabled = enable;
	SetBoolConstant( 0, enable );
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
vxRenderDevice::SetStencilOp / SetStencilOpSeparate
================
*/
void vxRenderDevice::SetStencilOp( D3DSTENCILOP fail, D3DSTENCILOP zfail, D3DSTENCILOP pass ) {
	renderDevice.SetRenderState( D3DRS_STENCILFAIL, fail );
	renderDevice.SetRenderState( D3DRS_STENCILZFAIL, zfail );
	renderDevice.SetRenderState( D3DRS_STENCILPASS, pass );
}

void vxRenderDevice::SetStencilOpSeparate( D3DSTENCILOP fail, D3DSTENCILOP zfail, D3DSTENCILOP pass, D3DSTENCILOP backFail, D3DSTENCILOP backZFail, D3DSTENCILOP backPass ) {
	renderDevice.SetRenderState( D3DRS_STENCILFAIL, fail );
	renderDevice.SetRenderState( D3DRS_STENCILZFAIL, zfail );
	renderDevice.SetRenderState( D3DRS_STENCILPASS, pass );
	renderDevice.SetRenderState( D3DRS_CCW_STENCILFAIL, backFail );
	renderDevice.SetRenderState( D3DRS_CCW_STENCILZFAIL, backZFail );
	renderDevice.SetRenderState( D3DRS_CCW_STENCILPASS, backPass );
}

/*
================
vxRenderDevice::EnablePolygonOffset
================
*/
void vxRenderDevice::EnablePolygonOffset( BOOL enable ) {
	renderDevice.polygonOffsetEnabled = enable;
	if ( enable ) {
		renderDevice.SetRenderState( D3DRS_DEPTHBIAS, FloatBits( renderDevice.depthBias ) );
		renderDevice.SetRenderState( D3DRS_SLOPESCALEDEPTHBIAS, FloatBits( renderDevice.slopeScaleDepthBias ) );
	} else {
		renderDevice.SetRenderState( D3DRS_DEPTHBIAS, FloatBits( 0.0f ) );
		renderDevice.SetRenderState( D3DRS_SLOPESCALEDEPTHBIAS, FloatBits( 0.0f ) );
	}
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
vxRenderDevice::DrawQuad

The quad buffer in back buffer coordinates.
================
*/
void vxRenderDevice::DrawQuad( void ) {
	D3DXMATRIX m;

	XMemSet( &m, 0, sizeof( m ) );
	m._33 = 1.0f;
	m._44 = 1.0f;
	m._24 = 1.0f;
	m._14 = -1.0f;
	m._11 = 2.0f / renderDevice.width;
	m._22 = -2.0f / renderDevice.height;
	renderDevice.SetWorldViewProjection( (const float *)&m );
	renderDevice.currentVertexBuffer = renderDevice.quadBuffer;
	renderDevice.ApplyRenderStates();
	renderDevice.device->SetStreamSource( 0, renderDevice.quadBuffer, 0, sizeof( idDrawVert ) );
	renderDevice.device->DrawPrimitive( D3DPT_TRIANGLEFAN, 0, 2 );
}

/*
================
vxRenderDevice::StopLoadingScreen

Waits for the loading-screen thread and takes the device back.
================
*/
void vxRenderDevice::StopLoadingScreen( void ) {
	loadingThreadActive = false;
	while ( renderDevice.unknown42 ) {
		Sleep( 5 );
	}
	renderDevice.AcquireThreadOwnership( 0 );
	renderDevice.CreateDynamicBuffers( 20000, 2, 40000, 2, 10000 );
	renderDevice.CreateBatchIndexBuffers( 60000, 2 );
}

/*
================
vxRenderDevice::StartLoadingThread
================
*/
void vxRenderDevice::StartLoadingThread( void *param ) {
	HANDLE thread = CreateThread( NULL, 0, LoadingScreenThread, param, CREATE_SUSPENDED, NULL );
	XSetThreadProcessor( thread, 0 );
	renderDevice.FreeDynamicBuffers();
	renderDevice.ReleaseThreadOwnership( 0 );
	ResumeThread( thread );
}

/*
================
vxRenderDevice::SetViewOrigin
================
*/
void vxRenderDevice::SetViewOrigin( const idVec3 &origin ) {
	renderDevice.viewOrigin[0] = origin[0];
	renderDevice.viewOrigin[1] = origin[1];
	renderDevice.viewOrigin[2] = origin[2];
	renderDevice.viewOrigin[3] = 0.0f;
	renderDevice.device->SetVertexShaderConstantF( 59, renderDevice.viewOrigin, 1 );
}

/*
================
vxRenderDevice::ResetTexCoord
================
*/
void vxRenderDevice::ResetTexCoord( void ) {
	vxRenderDevice *dev = &renderDevice;
	dev->texCoords[backEnd.glState.currenttmu][0] = 0.0f;
	dev->texCoords[backEnd.glState.currenttmu][1] = 0.0f;
	dev->texCoords[backEnd.glState.currenttmu][2] = 0.0f;
	dev->texCoords[backEnd.glState.currenttmu][3] = 1.0f;
	dev->device->SetVertexShaderConstantF( 53 + backEnd.glState.currenttmu, dev->texCoords[backEnd.glState.currenttmu], 1 );
}
