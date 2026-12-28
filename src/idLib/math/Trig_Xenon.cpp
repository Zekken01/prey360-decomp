
// XENON: sine and cosine in vector-unit style, without branches. A file of its own: in retail its code and constants stand
// between Simd_Xenon.cpp and Vector.cpp. File name UNKNOWN

#include "../precompiled.h"
#pragma hdrstop

/*
===============================================================================

	XENON: Venom's sine and cosine (names UNVERIFIED). Retail calls these two out of line for
	idMath::Sin, Cos, SinCos and the 16 bit versions instead of the CRT's sin and cos; they are
	compiled with the program (the linker keeps the callers' registers live across the calls).
	Cody-Waite reduction by pi and an odd polynomial in double precision.

===============================================================================
*/

// 0x82997000, one cache line. It stands among the objects whose constructors the linker folds into their data
class __declspec( align( 128 ) ) vxTrig_t {
public:
	unsigned __int64 halfPi;	// not used. INFERRED: kept as its bits, like nan. Written as a double it would be a constant of the program that
								// two xmedia objects share, and retail has the library's copy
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

	vxTrig_t( void ) {
		halfPi = 0x3FF921FB54442D18ULL;	// 1.5707963267948966
		invPi = 0.3183098861837907;
		maxArg = 220000000.0;
		nan = 0xFFF8000000000000ULL;
		zero = 0.0f;
		one = 1.0f;
		minusOne = -1.0f;
		half = 0.5f;
		piHi = 3.1415926534682512;
		piLo = 1.2154201012607932e-10;
		c[0] = -0.16666666666666666;
		c[1] = 0.008333333333333165;
		c[2] = -0.0001984126984120184;
		c[3] = 2.7557319210152756e-06;
		c[4] = -2.5052106798274583e-08;
		c[5] = 1.605893649037159e-10;
		c[6] = -7.642917806891047e-13;
		c[7] = 2.7204790957888847e-15;
	}
};

static vxTrig_t	vxTrig;

double vxSin( double x ) {
	double a = __fabs( x );
	double sign = __fsel( x, vxTrig.one, vxTrig.minusOne );
	double n = __frnd( a * vxTrig.invPi );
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
	double n = __frnd( a * vxTrig.invPi );
	__int64 q = (__int64)n;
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
