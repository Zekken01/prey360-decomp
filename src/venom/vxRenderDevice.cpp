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
#include "../framework/Session_local.h"
#include "../game/anim/Anim.h"

extern idAnimManager	animationLib;

// the bits of a float, for exact compares. Name UNVERIFIED
static ID_INLINE int FloatBits( float f ) {
	return *(int *)&f;
}

extern idCVar		r_aspectRatio;

bool				startupScreensActive = true;	// 0x8298C595
vxRenderSettings	renderSettings;		// 0x83C23E88

ID_INLINE void vxRenderDevice::BindTexture( idImage *image ) {
	device->SetTexture( 0, image->texture );
	backEndCache.boundTextures[0] = image->texture;
}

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
	XMMATRIX transposed = XMMatrixTranspose( XMMATRIX( m ) );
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
	RELEASE_D3D( renderDevice.videoVertexShader );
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
	v[0].xyz = idVec3( -0.5f, -0.5f, 0.0f );
	*(int *)v[0].color = -1;
	v[0].st[0] = 0.0f;
	v[0].st[1] = 0.0f;
	v[1].xyz = idVec3( renderDevice.width - 0.5f, -0.5f, 0.0f );
	*(int *)v[1].color = -1;
	v[1].st[0] = 1.0f;
	v[1].st[1] = 0.0f;
	v[2].xyz = idVec3( renderDevice.width - 0.5f, renderDevice.height - 0.5f, 0.0f );
	*(int *)v[2].color = -1;
	v[2].st[0] = 1.0f;
	v[2].st[1] = 1.0f;
	v[3].xyz = idVec3( -0.5f, renderDevice.height - 0.5f, 0.0f );
	*(int *)v[3].color = -1;
	v[3].st[0] = 0.0f;
	v[3].st[1] = 1.0f;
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
	XMStoreFloat4x4A( (XMFLOAT4X4A *)constants, XMMATRIX( m ) );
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
	}
	if ( texGenDirty ) {
		BOOL enable = texGenEnabled[0][0] || texGenEnabled[0][1] || texGenEnabled[0][2] || texGenEnabled[0][3] ||
						texGenEnabled[1][0] || texGenEnabled[1][1] || texGenEnabled[1][2] || texGenEnabled[1][3];
		SetBoolConstant( 3, enable );
		texGenDirty = 0;
	}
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

	renderDevice.projectionChanged = 1;
	XMemCpy( renderDevice.modelViewMatrix, m, sizeof( renderDevice.modelViewMatrix ) );
	renderDevice.modelViewMatrix[2] *= -1.0f;
	renderDevice.modelViewMatrix[6] *= -1.0f;
	renderDevice.modelViewMatrix[10] *= -1.0f;
	renderDevice.modelViewMatrix[14] *= -1.0f;
	XMMATRIX transposed = XMMatrixTranspose( XMMATRIX( m ) );
	renderDevice.device->GpuBeginVertexShaderConstantF4( 32, &constants, 4 );
	XMStoreFloat4x4A( (XMFLOAT4X4A *)constants, transposed );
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
vxRenderDevice::ApplyGamma

R_SetColorMappings with the D3D gamma ramp, when r_brightness or r_gamma changed.
================
*/
static D3DGAMMARAMP gammaRamp;		// 0x82A3ACA0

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
			inf = 0xffff * (float)pow( j / 255.0f, 1.0f / gamma ) + 0.5f;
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
vxRenderDevice::SetTexGenPlane
================
*/
void vxRenderDevice::SetTexGenPlane( int coord, const float *plane ) {
	vxRenderDevice *dev = &renderDevice;
	dev->texGenPlanes[backEnd.glState.currenttmu][coord][0] = plane[0];
	dev->texGenPlanes[backEnd.glState.currenttmu][coord][1] = plane[1];
	dev->texGenPlanes[backEnd.glState.currenttmu][coord][2] = plane[2];
	dev->texGenPlanes[backEnd.glState.currenttmu][coord][3] = plane[3];
	dev->device->SetVertexShaderConstantF( 44 + backEnd.glState.currenttmu * 4 + coord, dev->texGenPlanes[backEnd.glState.currenttmu][coord], 1 );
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
	m[7] = 1.0f;
	m[3] = -1.0f;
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
		float wc = w * 0.5f * c;
		float ws = w * -0.5f * s;
		float hs = h * 0.5f * s;
		float hc = h * 0.5f * c;
		v[0].xyz.Set( x - wc - ws, y - hs - hc, 0.0f );
		v[1].xyz.Set( x + wc - ws, y + hs - hc, 0.0f );
		v[2].xyz.Set( x + wc + ws, y + hs + hc, 0.0f );
		v[3].xyz.Set( x - wc + ws, y - hs + hc, 0.0f );
	} else {
		double s = vxSin( angle );
		double c = vxCos( angle );
		float wc = w * c;
		float ws = -w * s;
		float hs = h * s;
		float hc = h * c;
		v[0].xyz.Set( x, y, 0.0f );
		v[1].xyz.Set( x + wc, y + hs, 0.0f );
		v[2].xyz.Set( x + wc + ws, y + hs + hc, 0.0f );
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
		hr = renderDevice.device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &renderDevice.unknownPixelShader60C );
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
		hr = renderDevice.device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &renderDevice.unknownPixelShader610 );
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
		hr = renderDevice.device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &renderDevice.unknownPixelShader614 );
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
		hr = renderDevice.device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &renderDevice.defaultPixelShader );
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
		hr = renderDevice.device->CreatePixelShader( (const DWORD *)shader->GetBufferPointer(), &renderDevice.videoPixelShader );
		if ( FAILED( hr ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreatePixelShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
	if ( FAILED( hr ) ) {
		common->Warning( "--- Venom --- failed to Create Test Texture" );
	}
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
		if ( FAILED( renderDevice.device->CreateVertexShader( (const DWORD *)shader->GetBufferPointer(), &renderDevice.unknownVertexShader604 ) ) ) {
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
		if ( FAILED( renderDevice.device->CreateVertexShader( (const DWORD *)shader->GetBufferPointer(), &renderDevice.unknownVertexShader608 ) ) ) {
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
		if ( FAILED( renderDevice.device->CreateVertexShader( (const DWORD *)shader->GetBufferPointer(), &renderDevice.defaultVertexShader ) ) ) {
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
		if ( FAILED( renderDevice.device->CreateVertexShader( (const DWORD *)shader->GetBufferPointer(), &renderDevice.videoVertexShader ) ) ) {
			common->Warning( "--- Venom --- m_pD3DDevice->CreateVertexShader failed" );
		}
		Mem_Free( buffer );
		shader->Release();
	}
}

/*
================
vxRenderDevice::FormatName
================
*/
idStr vxRenderDevice::FormatName( D3DFORMAT format ) {
	switch ( format ) {
		case D3DFMT_A8R8G8B8:
			return "D3DFMT_A8R8G8B8";
		case D3DFMT_LIN_A8R8G8B8:
			return "D3DFMT_LIN_A8R8G8B8";
		case D3DFMT_LIN_DXT1:
			return "D3DFMT_LIN_DXT1";
		case D3DFMT_LIN_DXT5:
			return "D3DFMT_LIN_DXT5";
		case D3DFMT_LIN_DXT3:
			return "D3DFMT_LIN_DXT3";
		case D3DFMT_DXT1:
			return "D3DFMT_DXT1";
		case D3DFMT_DXT5:
			return "D3DFMT_DXT5";
		case D3DFMT_DXT3:
			return "D3DFMT_DXT3";
		case D3DFMT_LIN_X8R8G8B8:
			return "D3DFMT_LIN_X8R8G8B8";
		default:
			return "UNKOWN FORMAT";
		case D3DFMT_X8R8G8B8:
			return "D3DFMT_X8R8G8B8";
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
			common->Warning( "--- Venom --- Unknown D3D Format Pixel Size : %s", renderDevice.FormatName( format ).c_str() );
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
vxRenderDevice::UploadCubeTexture

The first level comes as RGBA and is changed to ARGB in place, unless that was done already.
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
		( (D3DCubeTexture *)image->texture4 )->LockRect( (D3DCUBEMAP_FACES)face, level, &rect, NULL, 0 );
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
vxRenderDevice::DumpTexture
================
*/
void vxRenderDevice::DumpTexture( idStr path, idImage *image ) {
	if ( renderSettings.dumpTextures && image ) {
		idStr name;
		char fileName[256];
		image->imgName.ExtractFileName( name );
		sprintf( fileName, "%s%s.dds", path.c_str(), name.c_str() );
		D3DXSaveTextureToFile( fileName, D3DXIFF_DDS, image->texture, NULL );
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
	int bits = renderDevice.BitsForFormat( desc.Format );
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
	int destPitch = rect.Pitch;
	if ( level == 0 && !image->unknown4A ) {
		byte *p = data;
		int numPixels = w * h;
		for ( int i = 0; i < numPixels; i++ ) {
			byte swapped[4];
			swapped[3] = p[2];
			swapped[2] = p[1];
			swapped[0] = p[3];
			swapped[1] = p[0];
			*(int *)p = *(int *)swapped;
			p += 4;
		}
	}
	if ( pitch == destPitch ) {
		memcpy( dest, data, bytes );
		image->unknown48 = 0;
	} else {
		for ( int i = 0; i < h; i++ ) {
			memcpy( dest, data, pitch );
			dest += destPitch;
			data += pitch;
		}
		image->unknown48 = 1;
	}
	( (D3DTexture *)image->texture )->UnlockRect( level );
	DumpTexture( "D:\\TextureDump\\", image );
}

/*
================
vxRenderDevice::BeginShadowPass

Positions only, and no pixel shader.
================
*/
void vxRenderDevice::BeginShadowPass( void ) {
	renderDevice.SetPositionDecl();
	renderDevice.pixelShaderIndex = -1;
	backEndCache.pixelShader = NULL;
	renderDevice.device->SetPixelShader( NULL );
	renderDevice.ApplyTransforms();
	renderDevice.ApplyRenderStates();
}

/*
===============================================================================

	vxVideoTexture: the game keeps two small films in memory and shows one of them on a texture.
	Names UNVERIFIED.

===============================================================================
*/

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
vxVideoTexture::Draw

Decodes the next frame and draws it into the texture.
================
*/
void vxVideoTexture::Draw( int unused ) {
	if ( stopped ) {
		return;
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
	if ( FAILED( players[current]->GetNextFrame( &frame ) ) ) {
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
}

/*
================
vxRenderDevice::StartVideoTexture / StopVideoTexture / SelectVideoTexture

The texture takes the place of the cinematic image.
================
*/
void vxRenderDevice::StartVideoTexture( const char *first, const char *second ) {
	renderDevice.videoTexture = new vxVideoTexture( first, second );
	renderDevice.videoTexture->stopped = true;
	globalImages->cinematicImage->externalTexture = true;
	globalImages->cinematicImage->texture = renderDevice.videoTexture->texture;
}

void vxRenderDevice::StopVideoTexture( void ) {
	if ( renderDevice.videoTexture ) {
		delete renderDevice.videoTexture;
		renderDevice.videoTexture = NULL;
		backEndCache.vertexShader = NULL;
		globalImages->cinematicImage->texture = NULL;
		backEndCache.pixelShader = NULL;
		renderDevice.SetFixedVertexShader();
		renderDevice.SetFixedPixelShader();
		backEndCache.vertexDecl = NULL;
		renderDevice.SetVertexDecl();
	}
}

void vxRenderDevice::SelectVideoTexture( int index ) {
	renderDevice.videoTexture->current = index;
	renderDevice.videoTexture->stopped = false;
}

/*
================
vxRenderDevice::DrawBlurred

Copies the bound texture into the 256x256 target and binds the result; draw also shows it.
================
*/
void vxRenderDevice::DrawBlurred( int unused, bool draw ) {
	D3DSurface *backBuffer;

	renderDevice.SetRenderState( D3DRS_ALPHABLENDENABLE, FALSE );
	renderDevice.samplerStates[0][3] = D3DTADDRESS_CLAMP;
	renderDevice.device->SetSamplerState( 0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP );
	renderDevice.samplerStates[0][4] = D3DTADDRESS_CLAMP;
	renderDevice.device->SetSamplerState( 0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP );
	renderDevice.SetFixedVertexShader();
	renderDevice.SetFixedPixelShader();
	renderDevice.SetVertexDecl();
	renderDevice.ApplyTransforms();
	renderDevice.ApplyRenderStates();
	renderDevice.device->GetRenderTarget( 0, &backBuffer );
	renderDevice.device->SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, FALSE );
	renderDevice.device->SetRenderTarget( 0, renderDevice.unknownSurface5E0 );
	renderDevice.DrawQuad();
	renderDevice.device->Resolve( 0, NULL, renderDevice.unknownTexture5DC, NULL, 0, 0, NULL, 0.0f, 0, NULL );
	renderDevice.device->SetRenderTarget( 0, backBuffer );
	backBuffer->Release();
	renderDevice.device->SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, renderSettings.multisample );
	renderDevice.device->SetTexture( 0, renderDevice.unknownTexture5DC );
	backEndCache.boundTextures[0] = renderDevice.unknownTexture5DC;
	if ( draw == true ) {
		renderDevice.DrawFullScreenQuad();
	}
	renderDevice.SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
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
			return D3DFMT_X8R8G8B8;
		case GL_RGB8:
			common->Warning( "--- Venom --- Texture \"dds\\%s\" Needs Converting from R8G8B8 to X8R8G8B8 for Xenon", name.c_str() );
			return D3DFMT_X8R8G8B8;
		case GL_RGBA8:
			return D3DFMT_A8R8G8B8;
		case GL_RGBA4:
			return D3DFMT_X8R8G8B8;
		case GL_ALPHA8:
			return D3DFMT_A8;
		case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
		case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
			return D3DFMT_DXT1;
		case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
			return D3DFMT_DXT3;
		case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
			return D3DFMT_DXT5;
		default:
			return D3DFMT_UNKNOWN;
	}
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
	renderDevice.SetProjectionMatrix( (const float *)&m );
}

/*
================
vxRenderDevice::SetBuffer

Starts a frame: clears it and loads the constants every shader uses.
================
*/
D3DCOLOR			xenonClearColor;		// 0x840FAA6C. UNVERIFIED name
static idStr		pixelCountText;			// 0x829B87D0
static char			pixelCountBuffer[256];	// 0x82A3B2A0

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

						// c60-c63, CONSTANTS_BASE
static const float vertexShaderConstants[4][4] = {	// 0x82091938
	{ 0.0f, 0.5f, 0.0f, 1.0f },
	{ 1.0f, 0.0f, 0.0f, 1.0f },
	{ 1.0f, 0.02f, 0.0f, 0.0f },
	{ 2.0f, 0.02f, 0.75f, 0.0f },
};

void vxRenderDevice::SetBuffer( int buffer ) {
	D3DCOLOR color;

	unknown40 = true;
	if ( renderSettings.fillMode == D3DFILL_WIREFRAME ) {
		color = D3DCOLOR_ARGB( 255, 64, 64, 64 );
	} else if ( renderSettings.overrideClearColor ) {
		color = renderSettings.clearColor;
	} else {
		color = 0;
	}
	xenonClearColor = color;
	device->Clear( 0, NULL, D3DCLEAR_TARGET, color, 1.0f, 0 );
	ApplyGamma( 1.0f );

	device->GpuOwnPixelShaderConstantF( 12, 20 );
	device->GpuDisownPixelShaderConstantF( 12, 20 );
	memcpy( &device->m_Constants.PixelShaderF[15], pixelShaderConstants, sizeof( pixelShaderConstants ) );
	device->GpuOwnVertexShaderConstantF( 28, 4 );
	device->GpuOwnVertexShaderConstantF( 32, 4 );
	device->GpuOwnVertexShaderConstantF( 40, 4 );
	device->GpuDisownPixelShaderConstantF( 0, 16 );
	SetTextureMatrix( vxIdentityMatrix );
	device->SetVertexShaderConstantF( 60, vertexShaderConstants[0], 4 );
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
		ResolveFrame();
	}
	unknown40 = false;
	device->GpuDisownVertexShaderConstantF( 40, 4 );
	device->GpuDisownVertexShaderConstantF( 32, 4 );
	device->GpuDisownVertexShaderConstantF( 28, 4 );
	device->GpuDisownPixelShaderConstantF( 12, 20 );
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
vxRenderDevice::Shutdown
================
*/
void vxRenderDevice::Shutdown( void ) {
	renderDevice.device->SetVertexShader( NULL );
	renderDevice.device->SetPixelShader( NULL );
	renderDevice.device->SetStreamSource( 0, NULL, 0, 0 );
	renderDevice.device->SetIndices( NULL );
	renderDevice.device->SetTexture( 0, NULL );
	renderDevice.device->SetTexture( 1, NULL );
	renderDevice.device->SetTexture( 2, NULL );
	renderDevice.device->SetTexture( 3, NULL );
	renderDevice.device->SetTexture( 4, NULL );
	renderDevice.device->SetTexture( 5, NULL );
	renderDevice.device->SetTexture( 6, NULL );
	renderDevice.device->SetTexture( 7, NULL );
	renderDevice.device->SetVertexDeclaration( NULL );
	renderDevice.ReleaseQuadBuffer();
	renderDevice.ReleaseVertexStream( (vxVertexStream_t *)&renderDevice.vertexBuffers[0] );
	renderDevice.ReleaseVertexStream( (vxVertexStream_t *)&renderDevice.vertexBuffers[1] );
	renderDevice.ReleaseIndexStream( (vxIndexStream_t *)&renderDevice.indexBuffers[0] );
	renderDevice.ReleaseIndexStream( (vxIndexStream_t *)&renderDevice.indexBuffers[1] );
	renderDevice.ReleaseIndexStream( (vxIndexStream_t *)&renderDevice.batchIndexBuffers[0] );
	renderDevice.ReleaseIndexStream( (vxIndexStream_t *)&renderDevice.batchIndexBuffers[1] );
	renderDevice.ReleaseVertexStream( (vxVertexStream_t *)&renderDevice.shadowBuffers[0] );
	renderDevice.ReleaseVertexStream( (vxVertexStream_t *)&renderDevice.shadowBuffers[1] );
	renderDevice.FreeVertexShaders();
	renderDevice.FreePixelShaders();
	renderDevice.FreeFixedPixelShaders();
	renderDevice.FreeFixedVertexShaders();
	if ( renderDevice.resolveTexture ) {
		renderDevice.resolveTexture->Release();
	}
	renderDevice.resolveTexture = NULL;
	renderDevice.FreeUnknownTextures();
	renderDevice.FreeVertexDecls();
	if ( renderDevice.device ) {
		renderDevice.device->Release();
	}
	renderDevice.device = NULL;
	renderDevice.unknown04 = 0;
	renderDevice.unknown00 = 0;
	common->Printf( "----------------------------\nEngine Exit Memory Settings:\n----------------------------\nVertex Buffer Mem : %i\nIndex Buffer Mem : %i\nTexture Memory : %i",
		renderDevice.vertexStreamMemory, renderDevice.indexStreamMemory, renderDevice.textureMemory );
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

What all the screens draw with; the two loading screens also reset the color mask and programs.
================
*/
ID_INLINE void vxRenderDevice::SetScreenStates( bool loading ) {
	SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MINFILTER );
	SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MAGFILTER );
	SetSamplerState( 0, D3DTEXF_LINEAR, D3DSAMP_MIPFILTER );
	SetRenderState( D3DRS_ZENABLE, FALSE );
	SetRenderState( D3DRS_SRCBLEND, D3DBLEND_SRCALPHA );
	SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA );
	SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
	cullMode = D3DCULL_NONE;
	SetRenderState( D3DRS_FILLMODE, D3DFILL_SOLID );
	if ( loading ) {
		SetColorMask( true, true, true, true );
	}
	EnableTexCoordArray( TRUE );
	EnableVertexColor( TRUE );
	SetUnknown34( FALSE );
	SetTextureEnabled( FALSE );
	SetUnknown3C( FALSE );
	if ( loading ) {
		backEndCache.vertexShader = NULL;
		backEndCache.pixelShader = NULL;
	}
	SetFixedVertexShader();
	SetFixedPixelShader();
	SetVertexDecl();
	ApplyTransforms();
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
	int fadeOutStart = 0;
	idImage *legal = globalImages->legalImage;
	idImage *black = globalImages->blackImage;
	int start = Sys_Milliseconds();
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
		renderDevice.SetScreenStates( false );
		if ( legal && legal->texture ) {
			renderDevice.BindTexture( legal );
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
				renderDevice.BindTexture( black );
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
vxRenderDevice::StartupScreenThread

The legal screen, the company films, then a turning logo until the game is loaded.
================
*/
DWORD WINAPI vxRenderDevice::StartupScreenThread( void *param ) {
	bool fade;
	float angle1, angle2;
	float x, y, w, h, textY, textW, textH;

	SetThreadPriority( GetCurrentThread(), 5 );
	fade = true;
	renderDevice.loadingScreenActive = true;
	angle1 = 0.0f;
	angle2 = 0.0f;
	renderDevice.LegalScreen();
	renderDevice.PlayVideo( "Base\\Video\\2KG.wmv", 1, 1.0f, false );
	renderDevice.PlayVideo( "Base\\Video\\3DRealms.wmv", 1, 1.0f, false );
	renderDevice.PlayVideo( "Base\\Video\\HHLogo.wmv", 1, 1.0f, false );
	renderDevice.PlayVideo( "Base\\Video\\VenomLogo.wmv", 1, 1.0f, false );

	if ( r_aspectRatio.GetBool() ) {
		x = renderDevice.width * 0.5f;
		w = renderDevice.width * 0.85f * 0.5625f;
		h = renderDevice.height * 0.85f;
		textW = renderDevice.width * 0.41666f * 0.5625f;
		textH = renderDevice.height * 0.065f;
		textY = renderDevice.height * 0.6641f;
		y = renderDevice.height * 0.5f;
	} else {
		x = renderDevice.width * 0.5f;
		w = renderDevice.width * 0.85f * 0.75f;
		h = renderDevice.height * 0.01f * 85.0f;
		textW = renderDevice.width * 0.41666f * 0.75f;
		textH = renderDevice.height * 0.065f;
		textY = renderDevice.height * 0.6641f;
		y = renderDevice.height * 0.5f;
	}
	idImage *bird = globalImages->startupBirdImage;
	idImage *spinner = globalImages->startupSpinnerImage;
	idImage *mask = globalImages->loadMaskImage;
	idImage *text = globalImages->loadingTextImage;
	int start = Sys_Milliseconds();

	while ( startupScreensActive && renderDevice.IsPresentBlocked() ) {
		renderDevice.AcquireThreadOwnership( 68305 );
		renderDevice.SetBuffer( 0 );
		renderDevice.SetScreenStates( false );
		if ( spinner ) {
			renderDevice.BindTexture( spinner );
		}
		renderDevice.DrawRotatedQuad( w, h, x, y, angle1, true, 0xFFFFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle1 + 0.8f, true, 0xFFFFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle2, true, 0x44FFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle2 + 0.8f, true, 0x44FFFFFF );
		if ( bird ) {
			renderDevice.BindTexture( bird );
		}
		renderDevice.DrawRotatedQuad( w, h, x, y, 0.0f, true, 0xFFFFFFFF );
		if ( text ) {
			renderDevice.BindTexture( text );
		}
		renderDevice.DrawRotatedQuad( textW, textH, x, textY, 0.0f, true, 0xFFFFFFFF );
		if ( fade ) {
			float fraction = ( Sys_Milliseconds() - start ) * ( 1.0f / 3000.0f );
			if ( fraction > 1.0f ) {
				fraction = 1.0f;
			}
			if ( mask && mask->texture ) {
				renderDevice.BindTexture( mask );
				byte alpha = 255 - (byte)( fraction * 255.0f );
				renderDevice.DrawRotatedQuad( renderDevice.width, renderDevice.height, 0.0f, 0.0f, 0.0f, false, ( alpha << 24 ) | 0x00FFFFFF );
			}
			if ( Sys_Milliseconds() - start >= 3000 ) {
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
vxRenderDevice::StartLoadingScreen

Shows the start up screens while the game loads.
================
*/
void vxRenderDevice::StartLoadingScreen( idSessionLocal *session ) {
	switch ( session->localiseLanguage ) {
		case 0:
			if ( ( XGetGameRegion() & 0xFF00 ) != XC_GAME_REGION( EUROPE, 0 ) ) {
				globalImages->legalImage = globalImages->ImageFromFile( "guis/assets/Loading/Legal/English_US/English_US.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			} else {
				globalImages->legalImage = globalImages->ImageFromFile( "guis/assets/Loading/Legal/English_UK/English_UK.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
			}
			globalImages->loadingTextImage = globalImages->ImageFromFile( "guis/assets/Loading/Loading/English_loadingtext.tga", TF_LINEAR, false, TR_CLAMP, TD_DEFAULT );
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
	XSetThreadProcessor( thread, 0 );
	renderDevice.ReleaseThreadOwnership( 0 );
	ResumeThread( thread );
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
	SetThreadPriority( GetCurrentThread(), 5 );
	fade = true;
	angle1 = 0.0f;
	angle2 = 1.0f;
	float percentX = renderDevice.width * 0.01f;
	float percentY = renderDevice.height * 0.01f;
	h = percentY * 46.875f;
	if ( r_aspectRatio.GetBool() ) {
		w = percentX * 46.875f * 0.5625f;
		x = percentX * 38.828125f;
		y = percentY * 52.0833f;
	} else {
		w = percentX * 46.875f * 0.75f;
		x = percentX * 35.449211f;
		y = percentY * 52.0833f;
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
		renderDevice.SetScreenStates( true );
		renderDevice.DrawFullScreenQuad();
		if ( spinner ) {
			renderDevice.BindTexture( spinner );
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
				renderDevice.BindTexture( mask );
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
vxRenderDevice::MapLoadingScreenThread

The turning logo again, without the films.
================
*/
DWORD WINAPI vxRenderDevice::MapLoadingScreenThread( void *param ) {
	bool fade;
	float angle1, angle2;
	float x, y, w, h, textY, textW, textH;

	renderDevice.unknown42 = true;
	SetThreadPriority( GetCurrentThread(), 5 );
	fade = true;
	angle1 = 0.0f;
	angle2 = 0.0f;
	if ( r_aspectRatio.GetBool() ) {
		x = renderDevice.width * 0.5f;
		w = renderDevice.width * 0.85f * 0.5625f;
		h = renderDevice.height * 0.85f;
		textW = renderDevice.width * 0.41666f * 0.5625f;
		textH = renderDevice.height * 0.065f;
		textY = renderDevice.height * 0.6641f;
		y = renderDevice.height * 0.5f;
	} else {
		x = renderDevice.width * 0.5f;
		w = renderDevice.width * 0.85f * 0.75f;
		h = renderDevice.height * 0.01f * 85.0f;
		textW = renderDevice.width * 0.41666f * 0.75f;
		textH = renderDevice.height * 0.065f;
		textY = renderDevice.height * 0.6641f;
		y = renderDevice.height * 0.5f;
	}
	idImage *bird = globalImages->startupBirdImage;
	idImage *spinner = globalImages->startupSpinnerImage;
	idImage *mask = globalImages->loadMaskImage;
	idImage *text = globalImages->loadingTextImage;
	int start = Sys_Milliseconds();

	while ( loadingThreadActive ) {
		renderDevice.AcquireThreadOwnership( 68307 );
		renderDevice.SetBuffer( 0 );
		renderDevice.SetScreenStates( true );
		if ( spinner ) {
			renderDevice.BindTexture( spinner );
		}
		renderDevice.DrawRotatedQuad( w, h, x, y, angle1, true, 0xFFFFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle1 + 0.8f, true, 0xFFFFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle2, true, 0x44FFFFFF );
		renderDevice.DrawRotatedQuad( w, h, x, y, angle2 + 0.8f, true, 0x44FFFFFF );
		if ( bird ) {
			renderDevice.BindTexture( bird );
		}
		renderDevice.DrawRotatedQuad( w, h, x, y, 0.0f, true, 0xFFFFFFFF );
		if ( text ) {
			renderDevice.BindTexture( text );
		}
		renderDevice.DrawRotatedQuad( textW, textH, x, textY, 0.0f, true, 0xFFFFFFFF );
		if ( fade ) {
			float fraction = ( Sys_Milliseconds() - start ) * ( 1.0f / 333.0f );
			if ( fraction > 1.0f ) {
				fraction = 1.0f;
			}
			if ( mask && mask->texture ) {
				renderDevice.BindTexture( mask );
				byte alpha = 255 - (byte)( fraction * 255.0f );
				renderDevice.DrawRotatedQuad( renderDevice.width, renderDevice.height, 0.0f, 0.0f, 0.0f, false, ( alpha << 24 ) | 0x00FFFFFF );
			}
			if ( Sys_Milliseconds() - start >= 333 ) {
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
vxRenderDevice::StartMapLoadingScreen
================
*/
void vxRenderDevice::StartMapLoadingScreen( void ) {
	loadingThreadActive = true;
	HANDLE thread = CreateThread( NULL, 0, MapLoadingScreenThread, NULL, CREATE_SUSPENDED, NULL );
	XSetThreadProcessor( thread, 0 );
	renderDevice.FreeDynamicBuffers();
	renderDevice.ReleaseThreadOwnership( 0 );
	ResumeThread( thread );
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
static ID_INLINE void ParseQuotedInt( const char *&p, int *value ) {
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
	char id[16];

	renderDevice.vertexPeak = 0;
	renderDevice.indexPeak = 0;
	renderDevice.shadowPeak = 0;
	renderDevice.batchIndexPeak = 0;
	if ( fileSystem->ReadFile( path.c_str(), &buffer, NULL ) != -1 ) {
		const char *p = (const char *)buffer;
		memcpy( id, p, 12 );
		id[12] = '\0';
		if ( idStr::Cmp( id, "VENBUFFER1.2" ) == 0 ) {
			p += 12;
			ParseQuotedInt( p, &numVertexBuffers );
			ParseQuotedInt( p, &renderDevice.vertexRingSize );
			ParseQuotedInt( p, &numIndexBuffers );
			ParseQuotedInt( p, &renderDevice.indexRingSize );
			ParseQuotedInt( p, &numShadowBuffers );
			ParseQuotedInt( p, &renderDevice.shadowRingSize );
			ParseQuotedInt( p, &numBatchBuffers );
			ParseQuotedInt( p, &renderDevice.batchIndexCapacity );
			while ( *p != '"' ) {
				p++;
			}
			if ( *p != '\n' ) {
				renderDevice.dynamicResizing = false;
			}
		}
		fileSystem->FreeFile( buffer );

		renderDevice.AcquireThreadOwnership( 0 );
		renderDevice.ResetStreams();
		renderDevice.FreeDynamicBuffers();
		idStr resizing = renderDevice.dynamicResizing ? "true" : "false";
		common->Printf( "------------------------------\nCreating Dynamic Buffers\n\nVerts            : %i x %i\nIndices          : %i x %i\nShadowVerts      : %i x %i\nLightTri Indices : %i x %i\nDynamic Resizing : %s\n------------------------------\n",
			numVertexBuffers, renderDevice.vertexRingSize, numIndexBuffers, renderDevice.indexRingSize,
			numShadowBuffers, renderDevice.shadowRingSize, numBatchBuffers, renderDevice.batchIndexCapacity, resizing.c_str() );
		renderDevice.CreateDynamicBuffers( renderDevice.vertexRingSize, numVertexBuffers, renderDevice.indexRingSize, numIndexBuffers, renderDevice.shadowRingSize );
		renderDevice.CreateBatchIndexBuffers( renderDevice.batchIndexCapacity, numBatchBuffers );
		renderDevice.vertexPeakReached = false;
		renderDevice.indexPeakReached = false;
		renderDevice.shadowPeakReached = false;
		renderDevice.batchIndexPeakReached = false;
		return true;
	}
	return false;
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
	if ( renderDevice.LoadBufferSizes( path ) ) {
		return;
	}
	renderDevice.LoadBufferSizes( defaultPath );
}

/*
================
vxRenderDevice::ReadLine

The next line of text without its line end; false at the end.
================
*/
bool vxRenderDevice::ReadLine( const idStr &text, int &offset, idStr &line ) {
	int length = 0;

	line.Empty();
	if ( text.Length() >= offset ) {
		while ( text[offset] == '\n' || text[offset] == '\r' ) {
			offset++;
		}
		while ( text[offset] != '\n' && offset < text.Length() ) {
			line += text[offset++];
			length++;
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
vxRenderDevice::ClearPrecacheLists

The names of what a map needs are collected again while it loads.
================
*/
int vxRenderDevice::ClearPrecacheLists( void ) {
	globalImages->ClearPrecacheList();
	renderModelManager->ClearPrecacheList();
	collisionModelManager->VenomClearNames();
	uiManager->VenomClearNames();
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
		renderDevice.ReadLine( text, offset, line );
		if ( line.Find( "VNMCACHE1." ) != -1 ) {
			int version;
			if ( line.Find( "VNMCACHE1.0" ) != -1 ) {
				version = 1;
			}
			if ( line.Find( "VNMCACHE1.1" ) != -1 ) {
				version = 2;
			}
			if ( renderDevice.ReadLine( text, offset, line ) && line.Find( ":Begin", false ) != -1 ) {
				while ( renderDevice.ReadLine( text, offset, line ) && line.Find( ":End", false ) == -1 ) {
					globalImages->AddToPrecacheList( line );
					idImage *image = globalImages->ImageFromFile( line.c_str(), TF_DEFAULT, false, TR_REPEAT, TD_DEFAULT );
					if ( image ) {
						image->Reload( true, false );
						image->levelLoadReferenced = true;
					}
				}
			}
			if ( renderDevice.ReadLine( text, offset, line ) && line.Find( ":Begin", false ) != -1 ) {
				while ( renderDevice.ReadLine( text, offset, line ) && line.Find( ":End", false ) == -1 ) {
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
			if ( renderDevice.ReadLine( text, offset, line ) && line.Find( ":Begin", false ) != -1 ) {
				while ( renderDevice.ReadLine( text, offset, line ) && line.Find( ":End", false ) == -1 ) {
					collisionModelManager->VenomAddName( line );
					collisionModelManager->LoadModel( line.c_str(), false );
				}
			}
			if ( version > 1 && renderDevice.ReadLine( text, offset, line ) && line.Find( ":Begin", false ) != -1 ) {
				while ( renderDevice.ReadLine( text, offset, line ) && line.Find( ":End", false ) == -1 ) {
					uiManager->VenomAddName( line );
					uiManager->VenomFindGui( line );
				}
			}
		}
	}
	return true;
}

/*
===============================================================================

	Start up

===============================================================================
*/

/*
================
vxRenderDevice::CreateDevice
================
*/
void vxRenderDevice::CreateDevice( void ) {
	renderDevice.unknown00 = 1;
	renderDevice.depthBias = 0.0f;
	renderDevice.slopeScaleDepthBias = 0.0f;
	renderDevice.unknown04 = 0;
	renderDevice.device = NULL;
	renderDevice.vertexDecl = NULL;
	renderDevice.unknownDecl5CC = NULL;
	renderDevice.unknown18 = 13;
	renderDevice.unknown1C = 0;
	renderDevice.frameNumber = 0;
	renderDevice.vertexColorEnabled = 1;
	renderDevice.unknown34 = 0;
	renderDevice.textureEnabled = 0;
	renderDevice.unknown3C = 0;
	renderDevice.unknown5D0 = false;
	renderDevice.unknownTexture5D4 = NULL;
	renderDevice.unknownTexture5DC = NULL;
	renderDevice.unknownSurface5E0 = NULL;
	renderDevice.unknownTexture5D8 = NULL;
	renderDevice.resolveTexture = NULL;
	renderDevice.unknown40 = false;
	renderDevice.unknownVertexShader604 = NULL;
	renderDevice.unknownVertexShader608 = NULL;
	renderDevice.unknownPixelShader60C = NULL;
	renderDevice.unknownPixelShader610 = NULL;
	renderDevice.unknownPixelShader614 = NULL;
	renderDevice.videoVertexShader = NULL;
	renderDevice.videoPixelShader = NULL;
	renderDevice.unknownPixelShader3FBC = NULL;
	renderDevice.numShaders = 0;
	renderDevice.vertexShaderIndex = -1;
	renderDevice.pixelShaderIndex = -1;
	renderDevice.unknown50 = false;
	renderDevice.width = 0;
	renderDevice.height = 0;
	renderDevice.numTextures = 0;
	renderDevice.numTexturesNot4A = 0;
	renderDevice.numTextures4A = 0;
	renderDevice.unknown80 = 0;
	renderDevice.numTextures49 = 0;
	renderDevice.textureMemory = 0;
	renderDevice.textureMemory49 = 0;
	renderDevice.polygonOffsetEnabled = 0;
	renderDevice.projectionChanged = 1;
	renderDevice.vertexStreamMemory = 0;
	renderDevice.numVertexStreams = 0;
	renderDevice.indexStreamMemory = 0;
	renderDevice.numIndexStreams = 0;
	renderDevice.quadBuffer = NULL;
	renderDevice.viewportWidth = 640;
	renderDevice.viewportHeight = 480;
	renderDevice.pixelCountFrames = 0;
	renderDevice.pixelCount = 0;
	renderDevice.shadersDisabled = false;
	renderDevice.unknown43 = 1;
	renderDevice.loadingScreenActive = false;
	memset( renderDevice.vertexBuffers, 0, sizeof( renderDevice.vertexBuffers ) );
	memset( renderDevice.indexBuffers, 0, sizeof( renderDevice.indexBuffers ) );
	memset( renderDevice.shadowBuffers, 0, sizeof( renderDevice.shadowBuffers ) );
	memset( renderDevice.batchIndexBuffers, 0, sizeof( renderDevice.batchIndexBuffers ) );
	renderDevice.vertexCurrent = 0;
	renderDevice.vertexCount = 0;
	renderDevice.indexCurrent = 0;
	renderDevice.indexCount = 0;
	renderDevice.shadowCurrent = 0;
	renderDevice.shadowCount = 0;
	renderDevice.batchIndexCurrent = 0;
	renderDevice.batchIndexCount = 0;
	renderDevice.batchIndexPercent = 0.0f;
	renderDevice.vertexPercent = 0.0f;
	renderDevice.indexPercent = 0.0f;
	renderDevice.shadowPercent = 0.0f;
	renderDevice.dynamicResizing = true;
	renderDevice.vertexPeakReached = false;
	renderDevice.indexPeakReached = false;
	renderDevice.shadowPeakReached = false;
	renderDevice.batchIndexPeakReached = false;
	renderDevice.batchIndexLocked = 0;
	renderDevice.batchIndexBufferSize = 0;
	renderDevice.vertexLocked = 0;
	renderDevice.vertexBufferSize = 0;
	renderDevice.vertexMapped = NULL;
	renderDevice.vertexCapacity = 0;
	renderDevice.indexLocked = 0;
	renderDevice.indexBufferSize = 0;
	renderDevice.indexMapped = NULL;
	renderDevice.indexCapacity = 0;
	renderDevice.shadowLocked = 0;
	renderDevice.shadowBufferSize = 0;
	renderDevice.shadowCapacity = 0;
	renderDevice.shadowMapped = NULL;
	renderDevice.unknownB8 = 0;
	renderDevice.videoTexture = NULL;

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
	renderSettings.unknown5C = 1;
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
	renderDevice.unknownStr84 = "";
	renderDevice.vertexColor[2] = 0.0f;
	renderDevice.vertexColor[1] = 0.0f;
	renderDevice.vertexColor[0] = 0.0f;
	renderDevice.vertexColor[3] = 1.0f;
	xenonFrameStats[0] = 0;
	sprintf( renderSettings.description, "Render States:\nEngine Managed : %i\nStencil Testing : %i", !renderSettings.unmanagedStates, renderSettings.stencilTesting );
	renderSettings.unknown38 = 1;
	renderSettings.fillMode = D3DFILL_SOLID;
	renderDevice.unknown04 = 1;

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
	renderDevice.aspectRatio = r_aspectRatio.GetInteger();

	D3DPRESENT_PARAMETERS parms;
	memset( &parms, 0, sizeof( parms ) );
	parms.BackBufferWidth = glConfig.vidWidth;
	parms.BackBufferHeight = glConfig.vidHeight;
	parms.BackBufferFormat = D3DFMT_X8R8G8B8;
	parms.BackBufferCount = 1;
	renderDevice.unknown5E8 = false;
	if ( glConfig.vidWidth <= 848 ) {
		parms.MultiSampleType = D3DMULTISAMPLE_2_SAMPLES;
		renderDevice.unknown5E8 = true;
	} else {
		parms.MultiSampleType = D3DMULTISAMPLE_NONE;
	}
	parms.MultiSampleQuality = 0;
	parms.SwapEffect = D3DSWAPEFFECT_DISCARD;
	parms.hDeviceWindow = NULL;
	parms.EnableAutoDepthStencil = TRUE;
	parms.AutoDepthStencilFormat = D3DFMT_D24S8;
	parms.PresentationInterval = D3DPRESENT_INTERVAL_TWO;
	if ( Direct3D_CreateDevice( 0, D3DDEVTYPE_HAL, (void *)renderDevice.unknown14, 0, &parms, &renderDevice.device ) != D3D_OK || !renderDevice.device ) {
		common->Warning( "--- Venom --- D3DCreateDevice() failed" );
	}
	renderDevice.width = parms.BackBufferWidth;
	renderDevice.height = parms.BackBufferHeight;
	renderDevice.viewportWidth = parms.BackBufferWidth;
	renderDevice.viewportHeight = parms.BackBufferHeight;
	InitializeCriticalSection( &deviceOwnershipLock );
	deviceThreadOwnership = true;
	renderDevice.ownerThreadId = 0;
	renderDevice.threadOwned = false;
	renderDevice.AcquireThreadOwnership( 0 );
}

/*
================
vxRenderDevice::Init
================
*/
void vxRenderDevice::Init( void ) {
	int i;

	glConfig.vidWidth = renderDevice.width;
	glConfig.vidHeight = renderDevice.height;
	r_aspectRatio.SetInteger( renderDevice.aspectRatio );

	for ( i = 0; i < D3DRS_MAX; i++ ) {
		renderDevice.renderStates[i] = 0;
	}
	for ( i = 0; i < sizeof( allRenderStates ) / sizeof( allRenderStates[0] ); i++ ) {
		renderDevice.device->GetRenderState( allRenderStates[i], &renderDevice.renderStates[allRenderStates[i]] );
	}
	renderDevice.alphaTestEnable = renderDevice.renderStates[D3DRS_ALPHATESTENABLE];
	renderDevice.cullMode = (D3DCULL)renderDevice.renderStates[D3DRS_CULLMODE];
	renderDevice.stencilTestEnable = renderDevice.renderStates[D3DRS_STENCILENABLE];
	renderDevice.twoSidedStencilEnable = renderDevice.renderStates[D3DRS_TWOSIDEDSTENCILMODE];
	renderDevice.device->SetRenderState( D3DRS_PRESENTIMMEDIATETHRESHOLD, 100 );

	for ( i = 0; i < 8; i++ ) {
		backEndCache.boundTextures[i] = (D3DBaseTexture *)-1;
	}
	backEndCache.vertexShader = (D3DVertexShader *)-1;
	backEndCache.pixelShader = (D3DPixelShader *)-1;
	backEndCache.vertexDecl = (D3DVertexDeclaration *)-1;
	renderDevice.ResetStreams();

	memset( renderDevice.vertexConstants, 0, sizeof( renderDevice.vertexConstants ) );
	renderDevice.device->SetVertexShaderConstantF( 0, renderDevice.vertexConstants[0], 256 );
	memset( renderDevice.boolConstants, 0, sizeof( renderDevice.boolConstants ) );
	renderDevice.device->SetVertexShaderConstantB( 0, renderDevice.boolConstants, 16 );
	renderDevice.texGenDirty = TRUE;
	memset( renderDevice.pixelConstants, 0, sizeof( renderDevice.pixelConstants ) );
	renderDevice.device->SetPixelShaderConstantF( 0, renderDevice.pixelConstants[0], 32 );

	renderDevice.vertexShaderDefines[0].Name = "PROGRAM_ENV_BASE";
	renderDevice.vertexShaderDefines[0].Definition = "0";
	renderDevice.vertexShaderDefines[1].Name = "PROGRAM_LOCAL_BASE";
	renderDevice.vertexShaderDefines[1].Definition = "18";
	renderDevice.vertexShaderDefines[2].Name = "STATE_BASE";
	renderDevice.vertexShaderDefines[2].Definition = "28";
	renderDevice.vertexShaderDefines[3].Name = "CONSTANTS_BASE";
	renderDevice.vertexShaderDefines[3].Definition = "60";
	renderDevice.vertexShaderDefines[4].Name = "STATE_BASE_MVP";
	renderDevice.vertexShaderDefines[4].Definition = "STATE_BASE + 0";
	renderDevice.vertexShaderDefines[5].Name = "STATE_BASE_MV";
	renderDevice.vertexShaderDefines[5].Definition = "STATE_BASE + 4";
	renderDevice.vertexShaderDefines[6].Name = "STATE_BASE_P";
	renderDevice.vertexShaderDefines[6].Definition = "STATE_BASE + 8";
	renderDevice.vertexShaderDefines[7].Name = "RESULT_COLOR";
	renderDevice.vertexShaderDefines[7].Definition = "oD0";
	renderDevice.vertexShaderDefines[8].Name = "RESULT_COLOR_PRIMARY";
	renderDevice.vertexShaderDefines[8].Definition = "oD0";
	renderDevice.vertexShaderDefines[9].Name = "RESULT_COLOR_SECONDARY";
	renderDevice.vertexShaderDefines[9].Definition = "oD1";
	renderDevice.vertexShaderDefines[10].Name = "VERTEX_POSITION";
	renderDevice.vertexShaderDefines[10].Definition = "v0";
	renderDevice.vertexShaderDefines[11].Name = "VERTEX_TANGENT";
	renderDevice.vertexShaderDefines[11].Definition = "v2";
	renderDevice.vertexShaderDefines[12].Name = "VERTEX_BINORMAL";
	renderDevice.vertexShaderDefines[12].Definition = "v3";
	renderDevice.vertexShaderDefines[13].Name = "VERTEX_NORMAL";
	renderDevice.vertexShaderDefines[13].Definition = "v4";
	renderDevice.vertexShaderDefines[14].Name = "VERTEX_COLOR";
	renderDevice.vertexShaderDefines[14].Definition = "v1";
	renderDevice.vertexShaderDefines[15].Name = "VERTEX_TEXCOORD";
	renderDevice.vertexShaderDefines[15].Definition = "v5";
	renderDevice.vertexShaderDefines[16].Name = NULL;
	renderDevice.vertexShaderDefines[16].Definition = NULL;
	renderDevice.pixelShaderDefines[0].Name = "PROGRAM_ENV_BASE";
	renderDevice.pixelShaderDefines[0].Definition = "0";
	renderDevice.pixelShaderDefines[1].Name = "PROGRAM_LOCAL_BASE";
	renderDevice.pixelShaderDefines[1].Definition = "8";
	renderDevice.pixelShaderDefines[2].Name = "CONSTANTS_BASE_PLUS_0";
	renderDevice.pixelShaderDefines[2].Definition = "c15";
	renderDevice.pixelShaderDefines[3].Name = "CONSTANTS_BASE_PLUS_1";
	renderDevice.pixelShaderDefines[3].Definition = "c16";
	renderDevice.pixelShaderDefines[4].Name = "CONSTANTS_BASE_PLUS_2";
	renderDevice.pixelShaderDefines[4].Definition = "c17";
	renderDevice.pixelShaderDefines[5].Name = "CONSTANTS_BASE_PLUS_3";
	renderDevice.pixelShaderDefines[5].Definition = "c18";
	renderDevice.pixelShaderDefines[6].Name = "CONSTANTS_BASE_PLUS_4";
	renderDevice.pixelShaderDefines[6].Definition = "c19";
	renderDevice.pixelShaderDefines[7].Name = "CONSTANTS_BASE_PLUS_5";
	renderDevice.pixelShaderDefines[7].Definition = "c20";
	renderDevice.pixelShaderDefines[8].Name = "CONSTANTS_BASE_PLUS_6";
	renderDevice.pixelShaderDefines[8].Definition = "c21";
	renderDevice.pixelShaderDefines[9].Name = "CONSTANTS_BASE_PLUS_7";
	renderDevice.pixelShaderDefines[9].Definition = "c22";
	renderDevice.pixelShaderDefines[10].Name = "CONSTANTS_BASE_PLUS_8";
	renderDevice.pixelShaderDefines[10].Definition = "c23";
	renderDevice.pixelShaderDefines[11].Name = "CONSTANTS_BASE_PLUS_9";
	renderDevice.pixelShaderDefines[11].Definition = "c24";
	renderDevice.pixelShaderDefines[12].Name = "CONSTANTS_BASE_PLUS_10";
	renderDevice.pixelShaderDefines[12].Definition = "c25";
	renderDevice.pixelShaderDefines[13].Name = "CONSTANTS_BASE_PLUS_11";
	renderDevice.pixelShaderDefines[13].Definition = "c26";
	renderDevice.pixelShaderDefines[14].Name = "CONSTANTS_BASE_PLUS_12";
	renderDevice.pixelShaderDefines[14].Definition = "c27";
	renderDevice.pixelShaderDefines[15].Name = "CONSTANTS_BASE_PLUS_13";
	renderDevice.pixelShaderDefines[15].Definition = "c28";
	renderDevice.pixelShaderDefines[16].Name = "CONSTANTS_BASE_PLUS_14";
	renderDevice.pixelShaderDefines[16].Definition = "c29";
	renderDevice.pixelShaderDefines[17].Name = "CONSTANTS_BASE_PLUS_15";
	renderDevice.pixelShaderDefines[17].Definition = "c30";
	renderDevice.pixelShaderDefines[18].Name = "CONSTANTS_BASE_PLUS_16";
	renderDevice.pixelShaderDefines[18].Definition = "c31";
	renderDevice.pixelShaderDefines[19].Name = "PROGRAM_ENV_BASE_PLUS_0";
	renderDevice.pixelShaderDefines[19].Definition = "c0";
	renderDevice.pixelShaderDefines[20].Name = "PROGRAM_ENV_BASE_PLUS_1";
	renderDevice.pixelShaderDefines[20].Definition = "c1";
	renderDevice.pixelShaderDefines[21].Name = "PROGRAM_ENV_BASE_PLUS_2";
	renderDevice.pixelShaderDefines[21].Definition = "c2";
	renderDevice.pixelShaderDefines[22].Name = "PROGRAM_LOCAL_BASE_PLUS_0";
	renderDevice.pixelShaderDefines[22].Definition = "c8";
	renderDevice.pixelShaderDefines[23].Name = "PROGRAM_LOCAL_BASE_PLUS_1";
	renderDevice.pixelShaderDefines[23].Definition = "c9";
	renderDevice.pixelShaderDefines[24].Name = "PROGRAM_LOCAL_BASE_PLUS_2";
	renderDevice.pixelShaderDefines[24].Definition = "c10";
	renderDevice.pixelShaderDefines[25].Name = "PROGRAM_LOCAL_BASE_PLUS_3";
	renderDevice.pixelShaderDefines[25].Definition = "c11";
	renderDevice.pixelShaderDefines[26].Name = "PROGRAM_LOCAL_BASE_PLUS_4";
	renderDevice.pixelShaderDefines[26].Definition = "c12";
	renderDevice.pixelShaderDefines[27].Name = "PROGRAM_LOCAL_BASE_PLUS_5";
	renderDevice.pixelShaderDefines[27].Definition = "c13";
	renderDevice.pixelShaderDefines[28].Name = "PROGRAM_LOCAL_BASE_PLUS_6";
	renderDevice.pixelShaderDefines[28].Definition = "c14";
	renderDevice.pixelShaderDefines[29].Name = "FRAGMENT_COLOR";
	renderDevice.pixelShaderDefines[29].Definition = "v0";
	renderDevice.pixelShaderDefines[30].Name = "UNUSED";
	renderDevice.pixelShaderDefines[30].Definition = "0";
	renderDevice.pixelShaderDefines[31].Name = NULL;
	renderDevice.pixelShaderDefines[31].Definition = NULL;

	renderDevice.CreateVertexDecls();
	renderDevice.CreateRenderTargets();
	renderDevice.CreateResolveTexture();
	renderDevice.LoadFixedVertexShaders();
	renderDevice.LoadFixedPixelShaders();
	for ( i = 0; i < MAX_XENON_SHADERS; i++ ) {
		renderDevice.vertexShaders[i] = NULL;
		renderDevice.pixelShaders[i] = NULL;
	}

	renderDevice.viewport.X = 0;
	renderDevice.viewport.Y = 0;
	renderDevice.viewport.Width = renderDevice.width;
	renderDevice.viewport.Height = renderDevice.height;
	renderDevice.viewport.MinZ = 0.0f;
	renderDevice.viewport.MaxZ = 1.0f;
	renderDevice.scaleX = renderDevice.width * ( 1.0f / 640.0f );
	renderDevice.scaleY = renderDevice.height * ( 1.0f / 480.0f );

	renderDevice.IdentityMatrix( renderDevice.projectionMatrix );
	renderDevice.SetProjectionMatrix( renderDevice.projectionMatrix );
	renderDevice.IdentityMatrix( renderDevice.modelViewMatrix );
	renderDevice.IdentityMatrix( renderDevice.texGenPlanes[0][0] );
	renderDevice.IdentityMatrix( renderDevice.texGenPlanes[1][0] );
	renderDevice.texGenPlanes[0][3][2] = 0.0f;
	renderDevice.texGenPlanes[0][2][3] = 0.0f;
	renderDevice.texGenPlanes[1][3][2] = 0.0f;
	renderDevice.texGenPlanes[1][2][3] = 0.0f;

	for ( i = 0; i < 8; i++ ) {
		renderDevice.samplerStates[i][0] = D3DTEXF_LINEAR;
		renderDevice.samplerStates[i][1] = D3DTEXF_LINEAR;
		renderDevice.samplerStates[i][2] = D3DTEXF_LINEAR;
		renderDevice.samplerStates[i][3] = 1;
		renderDevice.samplerStates[i][4] = 1;
		renderDevice.samplerStates[i][5] = 1;
		renderDevice.samplerStates[i][6] = (DWORD)-1;
		renderDevice.samplerStates[i][7] = (DWORD)-1;
		renderDevice.samplerStates[i][8] = (DWORD)-1;
		renderDevice.samplerStates[i][9] = 0;
		renderDevice.samplerStates[i][10] = 13;
	}
	renderDevice.SetFixedVertexShader();
	renderDevice.SetFixedPixelShader();
	for ( i = 0; i < 4; i++ ) {
		renderDevice.texGenEnabled[0][i] = FALSE;
		renderDevice.texGenEnabled[1][i] = FALSE;
		renderDevice.unknown3F64[i] = 0;
	}

	int currenttmu = backEnd.glState.currenttmu;
	for ( i = 0; i < 2; i++ ) {
		backEnd.glState.currenttmu = i;
		renderDevice.EnableTexCoordArray( TRUE );
		renderDevice.ResetTexCoord();
	}
	backEnd.glState.currenttmu = currenttmu;
	renderDevice.SetUnknown34( FALSE );
	renderDevice.SetTextureEnabled( FALSE );
	renderDevice.SetUnknown3C( FALSE );
	renderDevice.SetViewOrigin( idVec3( 0.0f, 0.0f, 0.0f ) );

	renderDevice.vertexRingSize = 60000;
	renderDevice.indexRingSize = 60000;
	renderDevice.shadowRingSize = 60000;
	renderDevice.batchIndexCapacity = 90000;
	renderDevice.vertexPeak = 0;
	renderDevice.vertexUsedTotal = 0;
	renderDevice.indexPeak = 0;
	renderDevice.indexUsedTotal = 0;
	renderDevice.shadowPeak = 0;
	renderDevice.shadowUsedTotal = 0;
	renderDevice.batchIndexPeak = 0;
	renderDevice.batchIndexUsedTotal = 0;
	renderDevice.LoadMapBuffers();
	renderDevice.CreateQuadBuffer();

	renderSettings.overrideClearColor = 1;
	renderSettings.clearColor = 0;
	renderDevice.SetBuffer( 0 );
	renderDevice.Present();
	renderSettings.overrideClearColor = 0;
}
