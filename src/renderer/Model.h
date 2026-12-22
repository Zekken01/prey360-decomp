// Copyright (C) 2004 Id Software, Inc.
//

#ifndef __MODEL_H__
#define __MODEL_H__

/*
===============================================================================

	Render Model

===============================================================================
*/

// shared between the renderer, game, and Maya export DLL
#define MD5_VERSION_STRING		"MD5Version"
#define MD5_MESH_EXT			"md5mesh"
#define MD5_ANIM_EXT			"md5anim"
#define MD5_CAMERA_EXT			"md5camera"
#define MD5_VERSION				10

// using shorts for triangle indexes can save a significant amount of traffic, but
// to support the large models that renderBump loads, they need to be 32 bits
#if 1

#define GL_INDEX_TYPE		GL_UNSIGNED_INT
typedef int glIndex_t;

#else

#define GL_INDEX_TYPE		GL_UNSIGNED_SHORT
typedef short glIndex_t;

#endif

typedef struct {
	// NOTE: making this a glIndex is dubious, as there can be 2x the faces as verts
	glIndex_t					p1, p2;					// planes defining the edge
	glIndex_t					v1, v2;					// verts defining the edge
} silEdge_t;

// this is used for calculating unsmoothed normals and tangents for deformed models
typedef struct dominantTri_s {
	glIndex_t					v2, v3;
	float						normalizationScale[3];
} dominantTri_t;

typedef struct lightingCache_s {
	idVec3						localLightVector;		// this is the statically computed vector to the light
														// in texture space for cards without vertex programs
} lightingCache_t;

typedef struct shadowCache_s {
	idVec4						xyz;					// we use homogenous coordinate tricks
} shadowCache_t;

const int SHADOW_CAP_INFINITE	= 64;

// our only drawing geometry type
#ifdef _XENON
// XENON: Venom's D3D geometry for a surface or a whole model. Created by vxRenderDevice::
// CreateVertexStream and CreateIndexStream, released by ReleaseVertexStream and ReleaseIndexStream,
// or pointed into the dynamic rings by CopyToDynamicBuffers. An index batch carries the same block at 0x2C.
// Struct and member names UNVERIFIED.
typedef struct {
	struct D3DVertexBuffer *	buffer;					// 0x00
	int							firstVertex;			// 0x04: -1 when released
	int							numVertexes;			// 0x08: -1 when released
	int							bytes;					// 0x0C: memory counted against the device
	bool						loaded;					// 0x10
	int							stride;					// 0x14: bytes per vertex (sizeof( idDrawVert ))
} vxVertexStream_t;

typedef struct {
	struct D3DIndexBuffer *		buffer;					// 0x00
	int							baseVertexIndex;		// 0x04
	int							unknown08;				// 0x08: UNKNOWN, -1 when released
	int							startIndex;				// 0x0C
	int							numIndexes;				// 0x10
	int							primitiveCount;			// 0x14
	int							indexSize;				// 0x18: bytes per index, 2 or 4
	int							bytes;					// 0x1C: memory counted against the device
	bool						loaded;					// 0x20
} vxIndexStream_t;

typedef struct {
	vxVertexStream_t			vertexes;				// 0x00
	vxIndexStream_t				indexes;				// 0x18
} vxGeometry_t;
#endif

typedef struct srfTriangles_s {
	idBounds					bounds;					// for culling

	int							ambientViewCount;		// if == tr.viewCount, it is visible this view

	bool						generateNormals;		// create normals from geometry, instead of using explicit ones
	bool						tangentsCalculated;		// set when the vertex tangents have been calculated
	bool						facePlanesCalculated;	// set when the face planes have been calculated
	bool						perfectHull;			// true if there aren't any dangling edges
	bool						deformedSurface;		// if true, indexes, silIndexes, mirrorVerts, and silEdges are
														// pointers into the original surface, and should not be freed

	int							numVerts;				// number of vertices
	idDrawVert *				verts;					// vertices, allocated with special allocator
#ifdef _XENON
	// XENON: retail has 0x40 more bytes before numIndexes (numIndexes at 0x6C). Venom D3D data. UNKNOWN.
	vxGeometry_t				xenonGeometry;			// 0x2C
	int							bufferUsage;			// 1 for static geometry, D3DUSAGE_DYNAMIC (0x200) for liquids. Name UNVERIFIED
#endif

	int							numIndexes;				// for shadows, this has both front and rear end caps and silhouette planes
	glIndex_t *					indexes;				// indexes, allocated with special allocator

	glIndex_t *					silIndexes;				// indexes changed to be the first vertex with same XYZ, ignoring normal and texcoords

	int							numMirroredVerts;		// this many verts at the end of the vert list are tangent mirrors
	int *						mirroredVerts;			// tri->mirroredVerts[0] is the mirror of tri->numVerts - tri->numMirroredVerts + 0

	int							numDupVerts;			// number of duplicate vertexes
	int *						dupVerts;				// pairs of the number of the first vertex and the number of the duplicate vertex

	int							numSilEdges;			// number of silhouette edges
	silEdge_t *					silEdges;				// silhouette edges

	idPlane *					facePlanes;				// [numIndexes/3] plane equations

	dominantTri_t *				dominantTris;			// [numVerts] for deformed surface fast tangent calculation

	int							numShadowIndexesNoFrontCaps;	// shadow volumes with front caps omitted
	int							numShadowIndexesNoCaps;			// shadow volumes with the front and rear caps omitted

	int							shadowCapPlaneBits;		// bits 0-5 are set when that plane of the interacting light has triangles
														// projected on it, which means that if the view is on the outside of that
														// plane, we need to draw the rear caps of the shadow volume
														// turboShadows will have SHADOW_CAP_INFINITE

	shadowCache_t *				shadowVertexes;			// these will be copied to shadowCache when it is going to be drawn.
														// these are NULL when vertex programs are available

	struct srfTriangles_s *		ambientSurface;			// for light interactions, point back at the original surface that generated
														// the interaction, which we will get the ambientCache from

	struct srfTriangles_s *		nextDeferredFree;		// chain of tris to free next frame

	// data in vertex object space, not directly readable by the CPU
	struct vertCache_s *		indexCache;				// int
	struct vertCache_s *		ambientCache;			// idDrawVert
	struct vertCache_s *		lightingCache;			// lightingCache_t
	struct vertCache_s *		shadowCache;			// shadowCache_t
} srfTriangles_t;

typedef idList<srfTriangles_t *> idTriList;

typedef struct modelSurface_s {
	int							id;
	const idMaterial *			shader;
	srfTriangles_t *			geometry;
} modelSurface_t;

typedef enum {
	DM_STATIC,		// never creates a dynamic model
	DM_CACHED,		// once created, stays constant until the entity is updated (animating characters)
	DM_CONTINUOUS	// must be recreated for every single view (time dependent things like particles)
} dynamicModel_t;

typedef enum {
	INVALID_JOINT				= -1
} jointHandle_t;

#if NEW_MESH_TRANSFORM
struct jointWeight_t {
	float					weight;					// joint weight
	int						jointMatOffset;			// offset in bytes to the joint matrix
	int						nextVertexOffset;		// offset in bytes to the first weight for the next vertex
};

// offsets for SIMD code
#define BASEVECTOR_SIZE								(4*4)		// sizeof( idVec4 )
#define JOINTWEIGHT_SIZE							(3*4)		// sizeof( jointWeight_t )
#define JOINTWEIGHT_WEIGHT_OFFSET					(0*4)		// offsetof( jointWeight_t, weight )
#define JOINTWEIGHT_JOINTMATOFFSET_OFFSET			(1*4)		// offsetof( jointWeight_t, jointMatOffset )
#define JOINTWEIGHT_NEXTVERTEXOFFSET_OFFSET			(2*4)		// offsetof( jointWeight_t, nextVertexOffset )

assert_sizeof( idVec4,								BASEVECTOR_SIZE );
assert_sizeof( jointWeight_t,						JOINTWEIGHT_SIZE );
assert_offsetof( jointWeight_t, weight,				JOINTWEIGHT_WEIGHT_OFFSET );
assert_offsetof( jointWeight_t, jointMatOffset,		JOINTWEIGHT_JOINTMATOFFSET_OFFSET );
assert_offsetof( jointWeight_t, nextVertexOffset,	JOINTWEIGHT_NEXTVERTEXOFFSET_OFFSET );
#endif

class idMD5Joint {
public:
								idMD5Joint() { parent = NULL; }
	idStr						name;
	const idMD5Joint *			parent;
};


// the init methods may be called again on an already created model when
// a reloadModels is issued

class idRenderModel {
public:
#ifdef _XENON
	// XENON: three Venom slots come first in the retail vtable, then the destructor (slot 3);
	// InitFromFile is slot 4, Name slot 18. Names and signatures unknown; the first one checks
	// glConfig.isInitialized and walks the surfaces, and the model manager calls it for every model.
	virtual void				VenomRenderModel1( void ) = 0;
	virtual void				VenomRenderModel2( void ) = 0;
	virtual void				VenomRenderModel3( void ) = 0;
#endif
	virtual						~idRenderModel() {};

	// Loads static models only, dynamic models must be loaded by the modelManager
	virtual void				InitFromFile( const char *fileName ) = 0;

	// renderBump uses this to load the very high poly count models, skipping the
	// shadow and tangent generation, along with some surface cleanup to make it load faster
	virtual void				PartialInitFromFile( const char *fileName ) = 0;

	// this is used for dynamically created surfaces, which are assumed to not be reloadable.
	// It can be called again to clear out the surfaces of a dynamic model for regeneration.
	virtual void				InitEmpty( const char *name ) = 0;

	// dynamic model instantiations will be created with this
	// the geometry data will be owned by the model, and freed when it is freed
	// the geoemtry should be raw triangles, with no extra processing
	virtual void				AddSurface( modelSurface_t surface ) = 0;

	// cleans all the geometry and performs cross-surface processing
	// like shadow hulls
	// Creates the duplicated back side geometry for two sided, alpha tested, lit materials
	// This does not need to be called if none of the surfaces added with AddSurface require
	// light interaction, and all the triangles are already well formed.
	virtual void				FinishSurfaces() = 0;

	// frees all the data, but leaves the class around for dangling references,
	// which can regenerate the data with LoadModel()
	virtual void				PurgeModel() = 0;

	// resets any model information that needs to be reset on a same level load etc.. 
	// currently only implemented for liquids
	virtual void				Reset() = 0;

	// used for initial loads, reloadModel, and reloading the data of purged models
	// Upon exit, the model will absolutely be valid, but possibly as a default model
	virtual void				LoadModel() = 0;

#ifdef HUMANHEAD		//HUMANHEAD mdc: added to support purging of ppm modelfiles (for use in reloadModels)
	virtual void				PurgePrecompressed()	{}
#endif

	// internal use
	virtual bool				IsLoaded() = 0;
	virtual void				SetLevelLoadReferenced( bool referenced ) = 0;
	virtual bool				IsLevelLoadReferenced() = 0;

	// models that are already loaded at level start time
	// will still touch their data to make sure they
	// are kept loaded
	virtual void				TouchData() = 0;

	// dump any ambient caches on the model surfaces
	virtual void				FreeVertexCache() = 0;

	// returns the name of the model
	virtual const char	*		Name() const = 0;

	// prints a detailed report on the model for printModel
	virtual void				Print() const = 0;

	// prints a single line report for listModels
	virtual void				List() const = 0;

	// reports the amount of memory (roughly) consumed by the model
	virtual int					Memory() const = 0;

	// for reloadModels
	virtual unsigned int		Timestamp() const = 0;

	// returns the number of surfaces
	virtual int					NumSurfaces() const = 0;

	// NumBaseSurfaces will not count any overlays added to dynamic models
	virtual int					NumBaseSurfaces() const = 0;

	// get a pointer to a surface
	virtual const modelSurface_t *Surface( int surfaceNum ) const = 0;

	// Allocates surface triangles.
	// Allocates memory for srfTriangles_t::verts and srfTriangles_t::indexes
	// The allocated memory is not initialized.
	// srfTriangles_t::numVerts and srfTriangles_t::numIndexes are set to zero.
	virtual srfTriangles_t *	AllocSurfaceTriangles( int numVerts, int numIndexes ) const = 0;

	// Frees surfaces triangles.
	virtual void				FreeSurfaceTriangles( srfTriangles_t *tris ) const = 0;

	// created at load time by stitching together all surfaces and sharing
	// the maximum number of edges.  This may be incorrect if a skin file
	// remaps surfaces between shadow casting and non-shadow casting, or
	// if some surfaces are noSelfShadow and others aren't
	virtual srfTriangles_t	*	ShadowHull() const = 0;

	// models of the form "_area*" may have a prelight shadow model associated with it
	virtual bool				IsStaticWorldModel() const = 0;

	// models parsed from inside map files or dynamically created cannot be reloaded by
	// reloadmodels
	virtual bool				IsReloadable() const = 0;

	// md3, md5, particles, etc
	virtual dynamicModel_t		IsDynamicModel() const = 0;

	// if the load failed for any reason, this will return true
	virtual bool				IsDefaultModel() const = 0;

	// dynamic models should return a fast, conservative approximation
	// static models should usually return the exact value
	virtual idBounds			Bounds( const struct renderEntity_s *ent = NULL ) const = 0;

	// returns value != 0.0f if the model requires the depth hack
	virtual float				DepthHack() const = 0;

	// HUMANHEAD pdm: Game access to liquid models
	virtual void				IntersectBounds( const idBounds &bounds, float displacement ) = 0;
	// HUMANHEAD END

#if _HH_RENDERDEMO_HACKS //HUMANHEAD rww
	virtual bool					IsGameUpdatedModel(void) = 0;
	virtual void					SetGameUpdatedModel(bool gum) = 0;
	virtual idList<modelSurface_t>	&GetSurfaces(void) = 0;
	virtual void					SetBounds(idBounds &newBounds) = 0;
#endif //HUMANHEAD END

	// returns a static model based on the definition and view
	// currently, this will be regenerated for every view, even though
	// some models, like character meshes, could be used for multiple (mirror)
	// views in a frame, or may stay static for multiple frames (corpses)
	// The renderer will delete the returned dynamic model the next view
	// This isn't const, because it may need to reload a purged model if it
	// wasn't precached correctly.
	virtual idRenderModel *		InstantiateDynamicModel( const struct renderEntity_s *ent, const struct viewDef_s *view, idRenderModel *cachedModel ) = 0;

	// Returns the number of joints or 0 if the model is not an MD5
	virtual int					NumJoints( void ) const = 0;

	// Returns the MD5 joints or NULL if the model is not an MD5
	virtual const idMD5Joint *	GetJoints( void ) const = 0;

	// Returns the handle for the joint with the given name.
	virtual jointHandle_t		GetJointHandle( const char *name ) const = 0;

	// Returns the name for the joint with the given handle.
	virtual const char *		GetJointName( jointHandle_t handle ) const = 0;

	// Returns the default animation pose or NULL if the model is not an MD5.
	virtual const idJointQuat *	GetDefaultPose( void ) const = 0;

	// Returns number of the joint nearest to the given triangle.
	virtual int					NearestJoint( int surfaceNum, int a, int c, int b ) const = 0;

#ifndef _XENON	// XENON: no demo slots (retail vtable ends at NearestJoint, 43 slots)
	// Writing to and reading from a demo file.
#ifndef _XENON	// XENON: no render demos
	virtual void				ReadFromDemoFile( class idDemoFile *f ) = 0;
#endif
#ifndef _XENON	// XENON: no render demos
	virtual void				WriteToDemoFile( class idDemoFile *f ) = 0;
#endif
#endif

#ifdef _XENON
	// XENON: Venom's geometry fields are in this class (retail idTypeInfoTools has 0x58 for its size)
	idRenderModel() {
		xenonIndexOffset = 0;
		xenonVertexOffset = 0;
		xenonUnknown48 = false;
		xenonUnknown54 = false;
		// Venom's bug: the first memset was meant for the vertexes
		memset( &xenonGeometry.indexes, 0, sizeof( xenonGeometry.vertexes ) );
		memset( &xenonGeometry.indexes, 0, sizeof( xenonGeometry.indexes ) );
		xenonGeometry.vertexes.buffer = NULL;
		xenonGeometry.indexes.buffer = NULL;
		xenonState = 0;
	}

	vxGeometry_t				xenonGeometry;			// 0x04: geometry for the whole model
	int							xenonIndexOffset;		// 0x40: indexes placed so far while building
	int							xenonVertexOffset;		// 0x44: vertexes placed so far while building
	bool						xenonUnknown48;			// 0x48: set once the geometry is built, cleared on release
	byte						xenonPad49[3];
	int							xenonState;				// 0x4C: 1, then 2 once copied into the dynamic buffers
	int							xenonUnknown50;		// 0x50: kind of model, copied to the bufferUsage of its surfaces. 4 static, 0x10 md3, 0x20 md5, 0x40 beam,
														// 0x80 hh beam, 0x200 liquid, 0x1000 sprite, 0x4000 particles. 0x100, 0x800 and 0x40000 UNKNOWN
	bool						xenonUnknown54;		// 0x54: set on every model by the model manager (slot 27)
	byte						xenonPad55[3];
#endif
};

#endif /* !__MODEL_H__ */
