// Copyright (C) 2004 Id Software, Inc.
//

#include "../precompiled.h"
#pragma hdrstop
#ifdef _XENON
#include <xboxmath.h>
#endif

idBounds bounds_zero( vec3_zero, vec3_zero );

float idBounds::GetMaxExtent( void ) const {
	float max = 0.0f;
	for (int i=0; i<3; i++) {
		float dist = idMath::Fabs(b[1][i] - b[0][i]);
		if (dist > max) {
			max = dist;
		}
	}
	return max;
}

/*
============
idBounds::GetRadius
============
*/
#ifndef _XENON
float idBounds::GetRadius( void ) const {
	int		i;
	float	total, b0, b1;

	total = 0.0f;
	for ( i = 0; i < 3; i++ ) {
		b0 = (float)idMath::Fabs( b[0][i] );
		b1 = (float)idMath::Fabs( b[1][i] );
		if ( b0 > b1 ) {
			total += b0 * b0;
		} else {
			total += b1 * b1;
		}
	}
	return idMath::Sqrt( total );
}
#endif

/*
============
idBounds::GetRadius
============
*/
float idBounds::GetRadius( const idVec3 &center ) const {
	int		i;
	float	total, b0, b1;

	total = 0.0f;
	for ( i = 0; i < 3; i++ ) {
		b0 = (float)idMath::Fabs( center[i] - b[0][i] );
		b1 = (float)idMath::Fabs( b[1][i] - center[i] );
		if ( b0 > b1 ) {
			total += b0 * b0;
		} else {
			total += b1 * b1;
		}
	}
	return idMath::Sqrt( total );
}

#ifndef _XENON	// XENON: vector versions in the header
/*
================
idBounds::PlaneDistance
================
*/
float idBounds::PlaneDistance( const idPlane &plane ) const {
	idVec3 center;
	float d1, d2;

	center = ( b[0] + b[1] ) * 0.5f;

	d1 = plane.Distance( center );
	d2 = idMath::Fabs( ( b[1][0] - center[0] ) * plane.Normal()[0] ) +
			idMath::Fabs( ( b[1][1] - center[1] ) * plane.Normal()[1] ) +
				idMath::Fabs( ( b[1][2] - center[2] ) * plane.Normal()[2] );

	if ( d1 - d2 > 0.0f ) {
		return d1 - d2;
	}
	if ( d1 + d2 < 0.0f ) {
		return d1 + d2;
	}
	return 0.0f;
}

/*
================
idBounds::PlaneSide
================
*/
int idBounds::PlaneSide( const idPlane &plane, const float epsilon ) const {
	idVec3 center;
	float d1, d2;

	center = ( b[0] + b[1] ) * 0.5f;

	d1 = plane.Distance( center );
	d2 = idMath::Fabs( ( b[1][0] - center[0] ) * plane.Normal()[0] ) +
			idMath::Fabs( ( b[1][1] - center[1] ) * plane.Normal()[1] ) +
				idMath::Fabs( ( b[1][2] - center[2] ) * plane.Normal()[2] );

	if ( d1 - d2 > epsilon ) {
		return PLANESIDE_FRONT;
	}
	if ( d1 + d2 < -epsilon ) {
		return PLANESIDE_BACK;
	}
	return PLANESIDE_CROSS;
}
#endif

/*
============
idBounds::LineIntersection

  Returns true if the line intersects the bounds between the start and end point.
============
*/
bool idBounds::LineIntersection( const idVec3 &start, const idVec3 &end ) const {
    float ld[3];
	idVec3 center = ( b[0] + b[1] ) * 0.5f;
	idVec3 extents = b[1] - center;
    idVec3 lineDir = 0.5f * ( end - start );
    idVec3 lineCenter = start + lineDir;
    idVec3 dir = lineCenter - center;

    ld[0] = idMath::Fabs( lineDir[0] );
	if ( idMath::Fabs( dir[0] ) > extents[0] + ld[0] ) {
        return false;
	}

    ld[1] = idMath::Fabs( lineDir[1] );
	if ( idMath::Fabs( dir[1] ) > extents[1] + ld[1] ) {
        return false;
	}

    ld[2] = idMath::Fabs( lineDir[2] );
	if ( idMath::Fabs( dir[2] ) > extents[2] + ld[2] ) {
        return false;
	}

    idVec3 cross = lineDir.Cross( dir );

	if ( idMath::Fabs( cross[0] ) > extents[1] * ld[2] + extents[2] * ld[1] ) {
        return false;
	}

	if ( idMath::Fabs( cross[1] ) > extents[0] * ld[2] + extents[2] * ld[0] ) {
        return false;
	}

	if ( idMath::Fabs( cross[2] ) > extents[0] * ld[1] + extents[1] * ld[0] ) {
        return false;
	}

    return true;
}

/*
============
idBounds::RayIntersection

  Returns true if the ray intersects the bounds.
  The ray can intersect the bounds in both directions from the start point.
  If start is inside the bounds it is considered an intersection with scale = 0
============
*/
bool idBounds::RayIntersection( const idVec3 &start, const idVec3 &dir, float &scale ) const {
	int i, ax0, ax1, ax2, side, inside;
	float f;
	idVec3 hit;

	ax0 = -1;
	inside = 0;
	for ( i = 0; i < 3; i++ ) {
		if ( start[i] < b[0][i] ) {
			side = 0;
		}
		else if ( start[i] > b[1][i] ) {
			side = 1;
		}
		else {
			inside++;
			continue;
		}
		if ( dir[i] == 0.0f ) {
			continue;
		}
		f = ( start[i] - b[side][i] );
		if ( ax0 < 0 || idMath::Fabs( f ) > idMath::Fabs( scale * dir[i] ) ) {
			scale = - ( f / dir[i] );
			ax0 = i;
		}
	}

	if ( ax0 < 0 ) {
		scale = 0.0f;
		// return true if the start point is inside the bounds
		return ( inside == 3 );
	}

	ax1 = (ax0+1)%3;
	ax2 = (ax0+2)%3;
	hit[ax1] = start[ax1] + scale * dir[ax1];
	hit[ax2] = start[ax2] + scale * dir[ax2];

	return ( hit[ax1] >= b[0][ax1] && hit[ax1] <= b[1][ax1] &&
				hit[ax2] >= b[0][ax2] && hit[ax2] <= b[1][ax2] );
}

/*
============
idBounds::FromTransformedBounds
============
*/
void idBounds::FromTransformedBounds( const idBounds &bounds, const idVec3 &origin, const idMat3 &axis ) {
	int i;
	idVec3 center, extents, rotatedExtents;

	center = (bounds[0] + bounds[1]) * 0.5f;
	extents = bounds[1] - center;

	for ( i = 0; i < 3; i++ ) {
		rotatedExtents[i] = idMath::Fabs( extents[0] * axis[0][i] ) +
							idMath::Fabs( extents[1] * axis[1][i] ) +
							idMath::Fabs( extents[2] * axis[2][i] );
	}

	center = origin + center * axis;
	b[0] = center - rotatedExtents;
	b[1] = center + rotatedExtents;
}

/*
============
idBounds::FromPoints

  Most tight bounds for a point set.
============
*/
void idBounds::FromPoints( const idVec3 *points, const int numPoints ) {
	SIMDProcessor->MinMax( b[0], b[1], points, numPoints );
}

/*
============
idBounds::FromPointTranslation

  Most tight bounds for the translational movement of the given point.
============
*/
void idBounds::FromPointTranslation( const idVec3 &point, const idVec3 &translation ) {
	int i;

	for ( i = 0; i < 3; i++ ) {
		if ( translation[i] < 0.0f ) {
			b[0][i] = point[i] + translation[i];
			b[1][i] = point[i];
		}
		else {
			b[0][i] = point[i];
			b[1][i] = point[i] + translation[i];
		}
	}
}

/*
============
idBounds::FromBoundsTranslation

  Most tight bounds for the translational movement of the given bounds.
============
*/
void idBounds::FromBoundsTranslation( const idBounds &bounds, const idVec3 &origin, const idMat3 &axis, const idVec3 &translation ) {
	int i;

	if ( axis.IsRotated() ) {
		FromTransformedBounds( bounds, origin, axis );
	}
	else {
		b[0] = bounds[0] + origin;
		b[1] = bounds[1] + origin;
	}
	for ( i = 0; i < 3; i++ ) {
		if ( translation[i] < 0.0f ) {
			b[0][i] += translation[i];
		}
		else {
			b[1][i] += translation[i];
		}
	}
}

/*
================
BoundsForPointRotation

  only for rotations < 180 degrees
================
*/
#ifdef _XENON
// XENON: vector version
idBounds BoundsForPointRotation( const idVec3 &start, const idRotation &rotation ) {
	idBounds bounds;
	idVec3 end;

	XMVECTOR vStart = XMLoadFloat3( (const XMFLOAT3 *)&start );
	XMVECTOR vOne;
	vOne.v[0] = 1.0f;
	vOne.v[1] = 1.0f;
	vOne.v[2] = 1.0f;
	vOne.v[3] = 1.0f;
	XMVECTOR vHalf;
	vHalf.v[0] = 0.5f;
	vHalf.v[1] = 0.5f;
	vHalf.v[2] = 0.5f;
	vHalf.v[3] = 0.5f;
	end = start * rotation;
	XMVECTOR vOrigin = __lvrx( (void *)&rotation.GetOrigin(), 12 );
	vOrigin = __vsldoi( vOrigin, vOrigin, 4 );
	vOrigin = __vor( __lvlx( (void *)&rotation.GetOrigin(), 0 ), vOrigin );
	XMVECTOR vEnd = __lvrx( (void *)&end, 12 );
	vEnd = __vsldoi( vEnd, vEnd, 4 );
	vEnd = __vor( __lvlx( (void *)&end, 0 ), vEnd );
	XMVECTOR vAxis = __lvrx( (void *)&rotation.GetVec(), 12 );
	vAxis = __vsldoi( vAxis, vAxis, 4 );
	vAxis = __vor( __lvlx( (void *)&rotation.GetVec(), 0 ), vAxis );
	XMVECTOR toStart = __vsubfp( vStart, vOrigin );
	XMVECTOR factor = __vnmsubfp( vAxis, vAxis, vOne );
	XMVECTOR sum = __vaddfp( vStart, vEnd );
	XMVECTOR axisZXY = __vpermwi( vAxis, 0x87 );
	XMVECTOR vMin = __vminfp( vStart, vEnd );
	XMVECTOR vMax = __vmaxfp( vStart, vEnd );
	XMVECTOR along = XMVector3Dot( vAxis, toStart );
	XMVECTOR center = __vmaddfp( vAxis, along, vOrigin );
	XMVECTOR dir1 = __vsubfp( vStart, center );
	XMVECTOR dir2 = __vsubfp( vEnd, center );
	XMVECTOR axisYZX = __vpermwi( vAxis, 0x63 );
	XMVECTOR d1yzx = __vpermwi( dir1, 0x63 );
	XMVECTOR d2yzx = __vpermwi( dir2, 0x63 );
	XMVECTOR d1zxy = __vpermwi( dir1, 0x87 );
	XMVECTOR d2zxy = __vpermwi( dir2, 0x87 );
	XMVECTOR lengthSqr = XMVector3Dot( dir1, dir1 );
	XMVECTOR p1 = __vmulfp( d1yzx, axisZXY );
	XMVECTOR p2 = __vmulfp( d2yzx, axisZXY );
	XMVECTOR radiusSqr = __vmulfp( lengthSqr, factor );
	XMVECTOR cross1 = __vnmsubfp( d1zxy, axisYZX, p1 );
	XMVECTOR invRadius = __vrsqrtefp( radiusSqr );
	XMVECTOR high = __vmaddfp( invRadius, radiusSqr, center );
	XMVECTOR cross2 = __vnmsubfp( d2zxy, axisYZX, p2 );
	XMVECTOR vZero = __vspltisw( 0 );
	XMVECTOR middle = __vmulfp( vHalf, sum );
	XMVECTOR low = __vnmsubfp( invRadius, radiusSqr, center );
	XMVECTOR pos1 = __vcmpgtfp( cross1, vZero );
	XMVECTOR neg2 = __vcmpgtfp( vZero, cross2 );
	XMVECTOR greater = __vcmpgtfp( vStart, vEnd );
	XMVECTOR above = __vcmpgtfp( middle, center );
	XMVECTOR neg1 = __vcmpgtfp( vZero, cross1 );
	XMVECTOR pos2 = __vcmpgtfp( cross2, vZero );
	XMVECTOR upper = __vsel( vMax, high, above );
	XMVECTOR down = __vand( pos1, neg2 );
	XMVECTOR up = __vand( neg1, pos2 );
	XMVECTOR change = __vor( down, up );
	XMVECTOR mins0 = __vsel( vStart, vEnd, greater );
	XMVECTOR lower = __vsel( low, vMin, above );
	XMVECTOR mins = __vsel( mins0, lower, change );
	XMVECTOR maxs0 = __vsel( vEnd, vStart, greater );
	XMVECTOR maxs = __vsel( maxs0, upper, change );
	XMVECTOR maxY = __vspltw( maxs, 1 );
	XMVECTOR maxZ = __vspltw( maxs, 2 );
	__stvewx( __vspltw( mins, 0 ), &bounds, 0 );
	__stvewx( __vspltw( mins, 1 ), &bounds, 4 );
	__stvewx( __vspltw( mins, 2 ), &bounds, 8 );
	__stvewx( __vspltw( maxs, 0 ), &bounds, 12 );
	__stvewx( maxY, &bounds, 16 );
	__stvewx( maxZ, &bounds, 20 );
	return bounds;
}
#else
idBounds BoundsForPointRotation( const idVec3 &start, const idRotation &rotation ) {
	int i;
	float radiusSqr;
	idVec3 v1, v2;
	idVec3 origin, axis, end;
	idBounds bounds;

	end = start * rotation;
	axis = rotation.GetVec();
	origin = rotation.GetOrigin() + axis * ( axis * ( start - rotation.GetOrigin() ) );
	radiusSqr = ( start - origin ).LengthSqr();
	v1 = ( start - origin ).Cross( axis );
	v2 = ( end - origin ).Cross( axis );

	for ( i = 0; i < 3; i++ ) {
		// if the derivative changes sign along this axis during the rotation from start to end
		if ( ( v1[i] > 0.0f && v2[i] < 0.0f ) || ( v1[i] < 0.0f && v2[i] > 0.0f ) ) {
			if ( ( 0.5f * (start[i] + end[i]) - origin[i] ) > 0.0f ) {
				bounds[0][i] = Min( start[i], end[i] );
				bounds[1][i] = origin[i] + idMath::Sqrt( radiusSqr * ( 1.0f - axis[i] * axis[i] ) );
			}
			else {
				bounds[0][i] = origin[i] - idMath::Sqrt( radiusSqr * ( 1.0f - axis[i] * axis[i] ) );
				bounds[1][i] = Max( start[i], end[i] );
			}
		}
		else if ( start[i] > end[i] ) {
			bounds[0][i] = end[i];
			bounds[1][i] = start[i];
		}
		else {
			bounds[0][i] = start[i];
			bounds[1][i] = end[i];
		}
	}

	return bounds;
}
#endif

/*
============
idBounds::FromPointRotation

  Most tight bounds for the rotational movement of the given point.
============
*/
void idBounds::FromPointRotation( const idVec3 &point, const idRotation &rotation ) {
	float radius;

	if ( idMath::Fabs( rotation.GetAngle() ) < 180.0f ) {
		(*this) = BoundsForPointRotation( point, rotation );
	}
	else {

		radius = ( point - rotation.GetOrigin() ).Length();

		// FIXME: these bounds are usually way larger
		b[0].Set( -radius, -radius, -radius );
		b[1].Set( radius, radius, radius );
	}
}

/*
============
idBounds::FromBoundsRotation

  Most tight bounds for the rotational movement of the given bounds.
============
*/
void idBounds::FromBoundsRotation( const idBounds &bounds, const idVec3 &origin, const idMat3 &axis, const idRotation &rotation ) {
	int i;
	float radius;
	idVec3 point;
	idBounds rBounds;

	if ( idMath::Fabs( rotation.GetAngle() ) < 180.0f ) {

		(*this) = BoundsForPointRotation( bounds[0] * axis + origin, rotation );
		for ( i = 1; i < 8; i++ ) {
			point[0] = bounds[(i^(i>>1))&1][0];
			point[1] = bounds[(i>>1)&1][1];
			point[2] = bounds[(i>>2)&1][2];
			(*this) += BoundsForPointRotation( point * axis + origin, rotation );
		}
	}
	else {

		point = (bounds[1] - bounds[0]) * 0.5f;
		radius = (bounds[1] - point).Length() + (point - rotation.GetOrigin()).Length();

		// FIXME: these bounds are usually way larger
		b[0].Set( -radius, -radius, -radius );
		b[1].Set( radius, radius, radius );
	}
}

/*
============
idBounds::ToPoints
============
*/
void idBounds::ToPoints( idVec3 points[8] ) const {
	for ( int i = 0; i < 8; i++ ) {
		points[i][0] = b[(i^(i>>1))&1][0];
		points[i][1] = b[(i>>1)&1][1];
		points[i][2] = b[(i>>2)&1][2];
	}
}
