// Copyright (C) 2004 Id Software, Inc.
//

#include "../precompiled.h"
#pragma hdrstop


const float	idMath::PI				= 3.14159265358979323846f;
const float	idMath::TWO_PI			= 2.0f * PI;
const float	idMath::HALF_PI			= 0.5f * PI;
const float	idMath::ONEFOURTH_PI	= 0.25f * PI;
const float idMath::E				= 2.71828182845904523536f;
const float idMath::SQRT_TWO		= 1.41421356237309504880f;
const float idMath::SQRT_THREE		= 1.73205080756887729352f;
const float	idMath::SQRT_1OVER2		= 0.70710678118654752440f;
const float	idMath::SQRT_1OVER3		= 0.57735026918962576450f;
const float	idMath::M_DEG2RAD		= PI / 180.0f;
const float	idMath::M_RAD2DEG		= 180.0f / PI;
const float	idMath::M_SEC2MS		= 1000.0f;
const float	idMath::M_MS2SEC		= 0.001f;
const float	idMath::INFINITY		= 1e30f;
const float idMath::FLT_EPSILON		= 1.192092896e-07f;

bool		idMath::initialized		= false;
dword		idMath::iSqrt[SQRT_TABLE_SIZE];		// inverse square root lookup table

/*
===============
idMath::Init
===============
*/
void idMath::Init( void ) {
    union _flint fi, fo;

    for ( int i = 0; i < SQRT_TABLE_SIZE; i++ ) {
        fi.i	 = ((EXP_BIAS-1) << EXP_POS) | (i << LOOKUP_POS);
        fo.f	 = (float)( 1.0 / sqrt( fi.f ) );
        iSqrt[i] = ((dword)(((fo.i + (1<<(SEED_POS-2))) >> SEED_POS) & 0xFF))<<SEED_POS;
    }
    
	iSqrt[SQRT_TABLE_SIZE / 2] = ((dword)(0xFF))<<(SEED_POS); 

	initialized = true;
}

/*
================
idMath::FloatToBits
================
*/
int idMath::FloatToBits( float f, int exponentBits, int mantissaBits ) {
	int i, sign, exponent, mantissa, value;

	assert( exponentBits >= 2 && exponentBits <= 8 );
	assert( mantissaBits >= 2 && mantissaBits <= 23 );

	int maxBits = ( ( ( 1 << ( exponentBits - 1 ) ) - 1 ) << mantissaBits ) | ( ( 1 << mantissaBits ) - 1 );
	int minBits = ( ( ( 1 <<   exponentBits       ) - 2 ) << mantissaBits ) | 1;

	float max = BitsToFloat( maxBits, exponentBits, mantissaBits );
	float min = BitsToFloat( minBits, exponentBits, mantissaBits );

	if ( f >= 0.0f ) {
		if ( f >= max ) {
			return maxBits;
		} else if ( f <= min ) {
			return minBits;
		}
	} else {
		if ( f <= -max ) {
			return ( maxBits | ( 1 << ( exponentBits + mantissaBits ) ) );
		} else if ( f >= -min ) {
			return ( minBits | ( 1 << ( exponentBits + mantissaBits ) ) );
		}
	}

	exponentBits--;
	i = *reinterpret_cast<int *>(&f);
	sign = ( i >> IEEE_FLT_SIGN_BIT ) & 1;
	exponent = ( ( i >> IEEE_FLT_MANTISSA_BITS ) & ( ( 1 << IEEE_FLT_EXPONENT_BITS ) - 1 ) ) - IEEE_FLT_EXPONENT_BIAS;
	mantissa = i & ( ( 1 << IEEE_FLT_MANTISSA_BITS ) - 1 );
	value = sign << ( 1 + exponentBits + mantissaBits );
	value |= ( ( INTSIGNBITSET( exponent ) << exponentBits ) | ( abs( exponent ) & ( ( 1 << exponentBits ) - 1 ) ) ) << mantissaBits;
	value |= mantissa >> ( IEEE_FLT_MANTISSA_BITS - mantissaBits );
	return value;
}

/*
================
idMath::BitsToFloat
================
*/
float idMath::BitsToFloat( int i, int exponentBits, int mantissaBits ) {
	static int exponentSign[2] = { 1, -1 };
	int sign, exponent, mantissa, value;

	assert( exponentBits >= 2 && exponentBits <= 8 );
	assert( mantissaBits >= 2 && mantissaBits <= 23 );

	exponentBits--;
	sign = i >> ( 1 + exponentBits + mantissaBits );
	exponent = ( ( i >> mantissaBits ) & ( ( 1 << exponentBits ) - 1 ) ) * exponentSign[( i >> ( exponentBits + mantissaBits ) ) & 1];
	mantissa = ( i & ( ( 1 << mantissaBits ) - 1 ) ) << ( IEEE_FLT_MANTISSA_BITS - mantissaBits );
	value = sign << IEEE_FLT_SIGN_BIT | ( exponent + IEEE_FLT_EXPONENT_BIAS ) << IEEE_FLT_MANTISSA_BITS | mantissa;
	return *reinterpret_cast<float *>(&value);
}

#ifdef _XENON
/*
===============================================================================

	XENON: Venom's sine and cosine (names UNVERIFIED). Retail calls these two out of line for
	idMath::Sin, Cos, SinCos and the 16 bit versions instead of the CRT's sin and cos; they are
	compiled with the program (the linker keeps the callers' registers live across the calls).
	Cody-Waite reduction by pi and an odd polynomial in double precision.

===============================================================================
*/

static struct {
	double	halfPi;
	double	invPi;
	double	maxArg;			// above this the reduction loses all precision
	unsigned __int64 nan;
	float	zero;
	float	one;
	float	minusOne;
	float	half;
	double	piHi;
	double	piLo;
	double	c[8];			// sin r / r in r^2: -1/3! ... 1/17!
} vxTrig = {
	1.5707963267948966,
	0.3183098861837907,
	220000000.0,
	0x7FF8000000000000ULL,
	0.0f, 1.0f, -1.0f, 0.5f,
	3.1415926534682512,
	1.2154201012607932e-10,
	{ -0.16666666666666666, 0.008333333333333165, -0.0001984126984120184, 2.7557319210152756e-06,
	  -2.5052106798274583e-08, 1.605893649037159e-10, -7.642917806891047e-13, 2.7204790957888847e-15 }
};

double vxSin( double x ) {
	double a = __fabs( x );
	double t = a * vxTrig.invPi;
	double sign = __fsel( x, vxTrig.one, vxTrig.minusOne );
	double n = __fcfid( __fctid( t ) );
	double r = a - n * vxTrig.piHi;
	double q = __fctidz( n );
	r = r - n * vxTrig.piLo;
	double r2 = r * r;
	double p = ( ( ( ( ( ( ( r2 * vxTrig.c[7] + vxTrig.c[6] ) * r2 + vxTrig.c[5] ) * r2 + vxTrig.c[4] ) * r2 + vxTrig.c[3] ) * r2
				+ vxTrig.c[2] ) * r2 + vxTrig.c[1] ) * r2 + vxTrig.c[0] ) * r2 + vxTrig.one;
	p = p * r;
	if ( *(__int64 *)&q & 1 ) {
		p = -p;
	}
	p = __fsel( a - vxTrig.maxArg, *(const double *)&vxTrig.nan, p * sign );
	if ( *(__int64 *)&a == 0 ) {
		return x;
	}
	return p;
}

double vxCos( double x ) {
	double a = __fabs( x );
	double n = __fcfid( __fctid( a * vxTrig.invPi ) );
	__int64 q;
	*(double *)&q = __fctidz( n );
	n = n - vxTrig.half;
	double r = a - n * vxTrig.piHi;
	r = r - n * vxTrig.piLo;
	double r2 = r * r;
	double p = ( ( ( ( ( ( ( r2 * vxTrig.c[7] + vxTrig.c[6] ) * r2 + vxTrig.c[5] ) * r2 + vxTrig.c[4] ) * r2 + vxTrig.c[3] ) * r2
				+ vxTrig.c[2] ) * r2 + vxTrig.c[1] ) * r2 + vxTrig.c[0] ) * r2 + vxTrig.one;
	p = p * r;
	if ( q & 1 ) {
		p = -p;
	}
	p = __fsel( a - vxTrig.maxArg, *(const double *)&vxTrig.nan, p );
	if ( *(__int64 *)&a == 0 ) {
		return 1.0;
	}
	return p;
}
#endif
