/*
===============================================================================

	Venom's SIMD code for the Xbox 360: a copy of id's generic code (Simd_generic.cpp) with some
	functions replaced by hand-written assembly and some by vector intrinsics. The assembly is
	transcribed from the retail executable. That it was assembly is inferred: these functions do
	arithmetic in bdnz loops, which the compiler uses only for plain copies and fills in every
	function matched so far, and one of them runs off its end into the next function. File and
	class member names other than idSIMD_Xenon are guesses.

===============================================================================
*/

#include "../precompiled.h"
#pragma hdrstop

#include "Simd_Generic.h"
#include "Simd_Xenon.h"

#ifdef _XENON
#include <ppcintrinsics.h>

#include <vectorintrinsics.h>

#pragma warning( disable : 4725 4731 )

#define UNROLL1(Y) { int _IX; for (_IX=0;_IX<count;_IX++) {Y(_IX);} }

#define UNROLL2(Y) { int _IX, _NM = count&0xfffffffe; for (_IX=0;_IX<_NM;_IX+=2){Y(_IX+0);Y(_IX+1);} if (_IX < count) {Y(_IX);}}

#define UNROLL4(Y) { int _IX, _NM = count&0xfffffffc; for (_IX=0;_IX<_NM;_IX+=4){Y(_IX+0);Y(_IX+1);Y(_IX+2);Y(_IX+3);}for(;_IX<count;_IX++){Y(_IX);}}

#define UNROLL8(Y) { int _IX, _NM = count&0xfffffff8; for (_IX=0;_IX<_NM;_IX+=8){Y(_IX+0);Y(_IX+1);Y(_IX+2);Y(_IX+3);Y(_IX+4);Y(_IX+5);Y(_IX+6);Y(_IX+7);} _NM = count&0xfffffffe; for(;_IX<_NM;_IX+=2){Y(_IX); Y(_IX+1);} if (_IX < count) {Y(_IX);} }

#ifdef _DEBUG
#define NODEFAULT	default: assert( 0 )
#elif _WIN32
#define NODEFAULT	default: __assume( 0 )
#else
#define NODEFAULT
#endif

/*
============
idSIMD_Xenon::GetName
============
*/
const char * idSIMD_Xenon::GetName( void ) const {
	return "Altivec (Xenon)";
}

/*
============
idSIMD_Xenon::Add

  dst[i] = constant + src[i];
============
*/
void VPCALL idSIMD_Xenon::Add( float *dst, const float constant, const float *src, const int count ) {
#define OPER(X) dst[(X)] = src[(X)] + constant;
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Add

  dst[i] = src0[i] + src1[i];
============
*/
void VPCALL idSIMD_Xenon::Add( float *dst, const float *src0, const float *src1, const int count ) {
#define OPER(X) dst[(X)] = src0[(X)] + src1[(X)];
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Sub

  dst[i] = constant - src[i];
============
*/
void VPCALL idSIMD_Xenon::Sub( float *dst, const float constant, const float *src, const int count ) {
	double c = constant;
#define OPER(X) dst[(X)] = c - src[(X)];
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Sub

  dst[i] = src0[i] - src1[i];
============
*/
void VPCALL idSIMD_Xenon::Sub( float *dst, const float *src0, const float *src1, const int count ) {
#define OPER(X) dst[(X)] = src0[(X)] - src1[(X)];
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Mul

  dst[i] = constant * src[i];
============
*/
void VPCALL idSIMD_Xenon::Mul( float *dst, const float constant, const float *src0, const int count) {
	double c = constant;
#define OPER(X) (dst[(X)] = (c * src0[(X)]))
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Mul

  dst[i] = src0[i] * src1[i];
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::Mul( float *dst, const float *src0, const float *src1, const int count ) {
	__asm {
		rlwinm.	r11, r7, 30, 2, 31
		li	r8, 0
		beq	L2
		mtctr	r11
	L1:
		lvx128	vr2, r8, r5
		lvx128	vr3, r8, r6
		vmulfp128	vr1, vr2, vr3
		stvx128	vr1, r8, r4
		addi	r8, r8, 16
		bdnz	L1
	L2:
		andi.	r7, r7, 3
		beq	L4
		mtctr	r7
	L3:
		lfsx	fr2, r8, r5
		lfsx	fr3, r8, r6
		fmuls	fr1, fr2, fr3
		stfsx	fr1, r8, r4
		addi	r8, r8, 4
		bdnz	L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::Div

  dst[i] = constant / divisor[i];
============
*/
void VPCALL idSIMD_Xenon::Div( float *dst, const float constant, const float *divisor, const int count ) {
	double c = constant;
#define OPER(X) (dst[(X)] = (c / divisor[(X)]))
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Div

  dst[i] = src0[i] / src1[i];
============
*/
void VPCALL idSIMD_Xenon::Div( float *dst, const float *src0, const float *src1, const int count ) {
#define OPER(X) (dst[(X)] = src0[(X)] / src1[(X)])
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::MulAdd

  dst[i] += constant * src[i];
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::MulAdd( float *dst, const float constant, const float *src, const int count ) {
	__asm {
		cmpwi	cr6, r7, 0
		ble	cr6, L2
		li	r10, 0
		mtctr	r7
	L1:
		lfsx	fr2, r10, r6
		lfsx	fr3, r10, r4
		fmuls	fr2, fr2, fr1
		fadds	fr3, fr3, fr2
		stfsx	fr3, r10, r4
		addi	r10, r10, 4
		bdnz	L1
	L2:
		blr
	}
}

/*
============
idSIMD_Xenon::MulAdd

  dst[i] += src0[i] * src1[i];
============
*/
void VPCALL idSIMD_Xenon::MulAdd( float *dst, const float *src0, const float *src1, const int count ) {
#define OPER(X) (dst[(X)] += src0[(X)] * src1[(X)])
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::MulSub

  dst[i] -= constant * src[i];
============
*/
void VPCALL idSIMD_Xenon::MulSub( float *dst, const float constant, const float *src, const int count ) {
	double c = constant;
#define OPER(X) (dst[(X)] -= c * src[(X)])
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::MulSub

  dst[i] -= src0[i] * src1[i];
============
*/
void VPCALL idSIMD_Xenon::MulSub( float *dst, const float *src0, const float *src1, const int count ) {
#define OPER(X) (dst[(X)] -= src0[(X)] * src1[(X)])
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Dot

  dst[i] = constant * src[i];
============
*/
void VPCALL idSIMD_Xenon::Dot( float *dst, const idVec3 &constant, const idVec3 *src, const int count ) {
#define OPER(X) dst[(X)] = constant * src[(X)];
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Dot

  dst[i] = constant * src[i].Normal() + src[i][3];
============
*/
void VPCALL idSIMD_Xenon::Dot( float *dst, const idVec3 &constant, const idPlane *src, const int count ) {
	__vector4 vNormal;
	int i;

	vNormal.v[0] = constant.x;
	vNormal.v[1] = constant.y;
	vNormal.v[2] = constant.z;
	vNormal.v[3] = 0.0f;
	float *d = dst;
	const idPlane *s = src;

	if ( count > 8 ) {
		i = 0;
		int n = count - ( count % 8 );

		for ( ; i < n; i += 8 ) {
			__vector4 v0 = __lvx( s, 0 );
			__vector4 v1 = __lvx( s, 16 );
			__vector4 v2 = __lvx( s, 32 );
			__vector4 v3 = __lvx( s, 48 );
			__vector4 v4 = __lvx( s, 64 );
			__vector4 v5 = __lvx( s, 80 );
			__vector4 v6 = __lvx( s, 96 );
			__vector4 v7 = __lvx( s, 112 );
			__vector4 r0 = __vmsum3fp( vNormal, v0 );
			__vector4 r1 = __vmsum3fp( vNormal, v1 );
			__vector4 r2 = __vmsum3fp( vNormal, v2 );
			__vector4 r3 = __vmsum3fp( vNormal, v3 );
			__vector4 r4 = __vmsum3fp( vNormal, v4 );
			__vector4 r5 = __vmsum3fp( vNormal, v5 );
			__vector4 r6 = __vmsum3fp( vNormal, v6 );
			__vector4 r7 = __vmsum3fp( vNormal, v7 );
			v0 = __vspltw( v0, 3 );
			v1 = __vspltw( v1, 3 );
			v2 = __vspltw( v2, 3 );
			v3 = __vspltw( v3, 3 );
			v4 = __vspltw( v4, 3 );
			v5 = __vspltw( v5, 3 );
			v6 = __vspltw( v6, 3 );
			v7 = __vspltw( v7, 3 );
			v0 = __vaddfp( r0, v0 );
			v1 = __vaddfp( r1, v1 );
			v2 = __vaddfp( r2, v2 );
			v3 = __vaddfp( r3, v3 );
			v4 = __vaddfp( r4, v4 );
			v5 = __vaddfp( r5, v5 );
			v6 = __vaddfp( r6, v6 );
			v7 = __vaddfp( r7, v7 );
			__stvewx( v0, d, 0 );
			__stvewx( v1, d, 4 );
			__stvewx( v2, d, 8 );
			__stvewx( v3, d, 12 );
			__stvewx( v4, d, 16 );
			__stvewx( v5, d, 20 );
			__stvewx( v6, d, 24 );
			__stvewx( v7, d, 28 );
			d += 8;
			s += 8;
		}
		for ( i = n; i < count; i++ ) {
			__vector4 v0 = __lvx( &src[i], 0 );
			v0 = __vaddfp( __vmsum3fp( vNormal, v0 ), __vspltw( v0, 3 ) );
			__stvewx( v0, &dst[i], 0 );
		}
	} else {
		for ( i = 0; i < count; i++ ) {
			__vector4 v0 = __lvx( &src[i], 0 );
			v0 = __vaddfp( __vmsum3fp( vNormal, v0 ), __vspltw( v0, 3 ) );
			__stvewx( v0, &dst[i], 0 );
		}
	}
}

/*
============
idSIMD_Xenon::Dot

  dst[i] = constant * src[i].xyz;
============
*/
void VPCALL idSIMD_Xenon::Dot( float *dst, const idVec3 &constant, const idDrawVert *src, const int count ) {
#define OPER(X) dst[(X)] = constant * src[(X)].xyz;
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Dot

  dst[i] = constant.Normal() * src[i] + constant[3];
============
*/
void VPCALL idSIMD_Xenon::Dot( float *dst, const idPlane &constant, const idVec3 *src, const int count ) {
#define OPER(X) dst[(X)] = constant.Normal() * src[(X)] + constant[3];
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Dot

  dst[i] = constant.Normal() * src[i].Normal() + constant[3] * src[i][3];
============
*/
void VPCALL idSIMD_Xenon::Dot( float *dst, const idPlane &constant, const idPlane *src, const int count ) {
#define OPER(X) dst[(X)] = constant.Normal() * src[(X)].Normal() + constant[3] * src[(X)][3];
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Dot

  dst[i] = constant.Normal() * src[i].xyz + constant[3];
============
*/
void VPCALL idSIMD_Xenon::Dot( float *dst, const idPlane &constant, const idDrawVert *src, const int count ) {
	__vector4 vNormal;
	__vector4 vDist;
	int i;

	vNormal.v[0] = constant[0];
	vNormal.v[1] = constant[1];
	vNormal.v[2] = constant[2];
	vNormal.v[3] = 0.0f;
	vDist.v[0] = constant[3];
	vDist.v[1] = constant[3];
	vDist.v[2] = constant[3];
	vDist.v[3] = constant[3];

	if ( count > 8 ) {
		const byte *cache = (const byte *)src;
		for ( i = 0; i < 4; i++ ) {
			__dcbt( 0, cache );
			cache += 128;
		}


		for ( i = 0; i < count - 8; i += 8 ) {
			__dcbt( 0, &src[i+8] );
			__dcbt( 0, &src[i+10] );
			__dcbt( 0, &src[i+12] );
			__dcbt( 0, &src[i+14] );

			__vector4 v0 = __lvx( &src[i+0], 0 );
			__vector4 v1 = __lvx( &src[i+1], 0 );
			__vector4 v2 = __lvx( &src[i+2], 0 );
			__vector4 v3 = __lvx( &src[i+3], 0 );
			__vector4 v4 = __lvx( &src[i+4], 0 );
			__vector4 v5 = __lvx( &src[i+5], 0 );
			__vector4 v6 = __lvx( &src[i+6], 0 );
			__vector4 v7 = __lvx( &src[i+7], 0 );

			v0 = __vmsum3fp( vNormal, v0 );
			v1 = __vmsum3fp( vNormal, v1 );
			v2 = __vmsum3fp( vNormal, v2 );
			v3 = __vmsum3fp( vNormal, v3 );
			v4 = __vmsum3fp( vNormal, v4 );
			v5 = __vmsum3fp( vNormal, v5 );
			v6 = __vmsum3fp( vNormal, v6 );
			v7 = __vmsum3fp( vNormal, v7 );
			v0 = __vaddfp( v0, vDist );
			v1 = __vaddfp( v1, vDist );
			v2 = __vaddfp( v2, vDist );
			v3 = __vaddfp( v3, vDist );
			v4 = __vaddfp( v4, vDist );
			v5 = __vaddfp( v5, vDist );
			v6 = __vaddfp( v6, vDist );
			v7 = __vaddfp( v7, vDist );

			__stvewx( v0, &dst[i+0], 0 );
			__stvewx( v1, &dst[i+1], 0 );
			__stvewx( v2, &dst[i+2], 0 );
			__stvewx( v3, &dst[i+3], 0 );
			__stvewx( v4, &dst[i+4], 0 );
			__stvewx( v5, &dst[i+5], 0 );
			__stvewx( v6, &dst[i+6], 0 );
			__stvewx( v7, &dst[i+7], 0 );
		}

		// the last eight again
		for ( i = count - 8; i < count; i++ ) {
			__vector4 v0 = __lvx( &src[i], 0 );
			v0 = __vaddfp( __vmsum3fp( vNormal, v0 ), vDist );
			__stvewx( v0, &dst[i], 0 );
		}
	} else {
		for ( i = 0; i < count; i++ ) {
			__vector4 v0 = __lvx( &src[i], 0 );
			v0 = __vaddfp( __vmsum3fp( vNormal, v0 ), vDist );
			__stvewx( v0, &dst[i], 0 );
		}
	}
}

/*
============
idSIMD_Xenon::Dot

  dst[i] = src0[i] * src1[i];
============
*/
void VPCALL idSIMD_Xenon::Dot( float *dst, const idVec3 *src0, const idVec3 *src1, const int count ) {
#define OPER(X) dst[(X)] = src0[(X)] * src1[(X)];
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Dot

  dot = src1[0] * src2[0] + src1[1] * src2[1] + src1[2] * src2[2] + ...
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::Dot( float &dot, const float *src1, const float *src2, const int count ) {
	__asm {
		cmpwi	cr6, r7, 12
		vspltisw	vr2, 0
		li	r8, 0
		blt	cr6, L5
		andi.	r10, r5, 15
		andi.	r11, r6, 15
		or	r9, r10, r11
		cmpwi	cr6, r9, 0
		bne	cr6, L5
		rlwinm	r11, r7, 30, 2, 31
		mtctr	r11
	L1:
		lvx128	vr4, r8, r5
		lvx128	vr5, r8, r6
		addi	r8, r8, 16
		vmaddfp	vr2, vr4, vr5, vr2
		bdnz	L1
		vspltw	vr3, vr2, 1
		vspltw	vr4, vr2, 2
		vspltw	vr5, vr2, 3
		vaddfp	vr3, vr3, vr4
		vaddfp	vr2, vr2, vr5
		vaddfp	vr2, vr2, vr3
		andi.	r10, r7, 3
		beq	L4
		lvx128	vr4, r8, r5
		lvx128	vr5, r8, r6
		vmulfp128	vr6, vr4, vr5
		cmpwi	cr6, r10, 1
		beq	cr6, L3
		cmpwi	cr6, r10, 2
		beq	cr6, L2
		vspltw	vr3, vr6, 2
		vaddfp	vr2, vr2, vr3
	L2:
		vspltw	vr3, vr6, 1
		vaddfp	vr2, vr2, vr3
	L3:
		vaddfp	vr2, vr2, vr6
	L4:
		vspltw	vr2, vr2, 0
		stvewx128	vr2, r0, r4
		blr
	L5:
		cmpwi	cr6, r7, 0
		beq	cr6, L4
		fsub	fr1, fr1, fr1
		mtctr	r7
	L6:
		lfsx	fr2, r8, r5
		lfsx	fr3, r8, r6
		addi	r8, r8, 4
		fmadd	fr1, fr2, fr3, fr1
		bdnz	L6
		stfs	fr1, 0(r4)
		blr
	}
}

/*
============
idSIMD_Xenon::MinMax
============
*/
void VPCALL idSIMD_Xenon::MinMax( float &min, float &max, const float *src, const int count ) {
	min = idMath::INFINITY; max = -idMath::INFINITY;
#define OPER(X) if ( src[(X)] < min ) {min = src[(X)];} if ( src[(X)] > max ) {max = src[(X)];}
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::MinMax
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::MinMax( idVec3 &min, idVec3 &max, const idDrawVert *src, const int count ) {
	__asm {
		li	r11, 112
		lvx128	vr1, r11, r3
		vspltw128	vr2, vr1, 1
		vspltw128	vr1, vr1, 0
		cmpwi	cr6, r7, 0
		beq	cr6, L2
		mtctr	r7
	L1:
		lvx128	vr3, r0, r6
		addi	r6, r6, 64
		vmaxfp128	vr2, vr2, vr3
		vminfp128	vr1, vr1, vr3
		bdnz	L1
	L2:
		li	r8, 4
		li	r9, 8
		vspltw	vr3, vr1, 1
		vspltw	vr4, vr2, 1
		vspltw	vr5, vr1, 2
		vspltw	vr6, vr2, 2
		vspltw	vr1, vr1, 0
		vspltw	vr2, vr2, 0
		stvewx128	vr1, r0, r4
		stvewx128	vr2, r0, r5
		stvewx128	vr3, r8, r4
		stvewx128	vr4, r8, r5
		stvewx128	vr5, r9, r4
		stvewx128	vr6, r9, r5
		blr
	}
}

/*
============
idSIMD_Xenon::CmpGT

  dst[i] = src0[i] > constant;
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::CmpGT( byte *dst, const float *src0, const float constant, const int count ) {
	__asm {
		stfs	fr1, -16(r1)
		addi	r10, r1, -16
		rlwinm.	r11, r7, 30, 2, 31
		beq	L2
		mtctr	r11
		addi	r3, r3, 16
		lvewx128	vr4, r0, r3
		vspltisb	vr6, 1
		lvewx128	vr1, r0, r10
		vspltw128	vr1, vr1, 0
		vsubfp128	vr0, vr0, vr0
	L1:
		lvx128	vr2, r0, r5
		addi	r5, r5, 16
		vcmpgtfp128	vr3, vr2, vr1
		vperm128	vr5, vr3, vr0, vr4
		vand128	vr5, vr5, vr6
		vspltw128	vr5, vr5, 3
		stvewx128	vr5, r0, r4
		addi	r4, r4, 4
		bdnz	L1
	L2:
		andi.	r7, r7, 3
		beq	L5
		mtctr	r7
	L3:
		lfs	fr2, 0(r5)
		addi	r5, r5, 4
		li	r8, 0
		fcmpu	cr6, fr1, fr2
		bge	cr6, L4
		li	r8, 1
	L4:
		stb	r8, 0(r4)
		addi	r4, r4, 1
		bdnz	L3
	L5:
		blr
	}
}

/*
============
idSIMD_Xenon::CmpGT

  dst[i] |= ( src0[i] > constant ) << bitNum;
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::CmpGT( byte *dst, const byte bitNum, const float *src0, const float constant, const int count ) {
	__asm {
		stw	r5, -32(r1)
		stfs	fr1, -16(r1)
		addi	r10, r1, -16
		rlwinm.	r11, r8, 30, 2, 31
		li	r9, 1
		slw	r5, r9, r5
		beq	L2
		mtctr	r11
		addi	r3, r3, 16
		vspltisb	vr5, 1
		lvewx128	vr4, r0, r3
		lvewx128	vr1, r0, r10
		vspltw128	vr1, vr1, 0
		addi	r10, r10, -16
		lvewx128	vr6, r0, r10
		vrlw128	vr6, vr5, vr6
		vspltw128	vr6, vr6, 0
		vsubfp128	vr0, vr0, vr0
	L1:
		lvx128	vr2, r0, r6
		lvewx128	vr7, r0, r4
		addi	r6, r6, 16
		vcmpgtfp128	vr3, vr2, vr1
		vperm128	vr5, vr3, vr0, vr4
		vand128	vr5, vr5, vr6
		vor128	vr5, vr7, vr5
		stvewx128	vr5, r0, r4
		addi	r4, r4, 4
		bdnz	L1
	L2:
		andi.	r8, r8, 3
		beq	L5
		mtctr	r8
	L3:
		lfs	fr2, 0(r6)
		lbz	r11, 0(r4)
		addi	r6, r6, 4
		fcmpu	cr6, fr2, fr1
		bgt	cr6, L4
		addi	r4, r4, 1
		bdnz	L3
		blr
	L4:
		or	r11, r11, r5
		stb	r11, 0(r4)
		addi	r4, r4, 1
		bdnz	L3
	L5:
		blr
	}
}

/*
============
idSIMD_Xenon::CmpGE

  dst[i] = src0[i] >= constant;
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::CmpGE( byte *dst, const float *src0, const float constant, const int count ) {
	__asm {
		stfs	fr1, -16(r1)
		addi	r10, r1, -16
		rlwinm.	r11, r7, 30, 2, 31
		beq	L2
		mtctr	r11
		addi	r3, r3, 16
		lvewx128	vr4, r0, r3
		vspltisb	vr6, 1
		lvewx128	vr1, r0, r10
		vspltw128	vr1, vr1, 0
		vsubfp128	vr0, vr0, vr0
	L1:
		lvx128	vr2, r0, r5
		addi	r5, r5, 16
		vcmpgefp128	vr3, vr2, vr1
		vperm128	vr5, vr3, vr0, vr4
		vand128	vr5, vr5, vr6
		vspltw128	vr5, vr5, 3
		stvewx128	vr5, r0, r4
		addi	r4, r4, 4
		bdnz	L1
	L2:
		andi.	r7, r7, 3
		beq	L5
		mtctr	r7
	L3:
		lfs	fr2, 0(r5)
		addi	r5, r5, 4
		li	r8, 0
		fcmpu	cr6, fr2, fr1
		blt	cr6, L4
		li	r8, 1
	L4:
		stb	r8, 0(r4)
		addi	r4, r4, 1
		bdnz	L3
	L5:
		blr
	}
}

/*
============
idSIMD_Xenon::CmpGE

  dst[i] |= ( src0[i] >= constant ) << bitNum;
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::CmpGE( byte *dst, const byte bitNum, const float *src0, const float constant, const int count ) {
	__asm {
		stw	r5, -32(r1)
		stfs	fr1, -16(r1)
		addi	r10, r1, -16
		rlwinm.	r11, r8, 30, 2, 31
		li	r9, 1
		slw	r5, r9, r5
		beq	L2
		mtctr	r11
		addi	r3, r3, 16
		vspltisb	vr5, 1
		lvewx128	vr4, r0, r3
		lvewx128	vr1, r0, r10
		vspltw128	vr1, vr1, 0
		addi	r10, r10, -16
		lvewx128	vr6, r0, r10
		vrlw128	vr6, vr5, vr6
		vspltw128	vr6, vr6, 0
		vsubfp128	vr0, vr0, vr0
	L1:
		lvx128	vr2, r0, r6
		lvewx128	vr7, r0, r4
		addi	r6, r6, 16
		vcmpgefp128	vr3, vr2, vr1
		vperm128	vr5, vr3, vr0, vr4
		vand128	vr5, vr5, vr6
		vor128	vr5, vr7, vr5
		stvewx128	vr5, r0, r4
		addi	r4, r4, 4
		bdnz	L1
	L2:
		andi.	r8, r8, 3
		beq	L5
		mtctr	r8
	L3:
		lfs	fr2, 0(r6)
		lbz	r11, 0(r4)
		addi	r6, r6, 4
		fcmpu	cr6, fr2, fr1
		bge	cr6, L4
		addi	r4, r4, 1
		bdnz	L3
		blr
	L4:
		or	r11, r11, r5
		stb	r11, 0(r4)
		addi	r4, r4, 1
		bdnz	L3
	L5:
		blr
	}
}

/*
============
idSIMD_Xenon::CmpLT

  dst[i] = src0[i] < constant;
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::CmpLT( byte *dst, const float *src0, const float constant, const int count ) {
	__asm {
		stfs	fr1, -16(r1)
		addi	r10, r1, -16
		rlwinm.	r11, r7, 30, 2, 31
		beq	L2
		mtctr	r11
		addi	r3, r3, 16
		lvewx128	vr4, r0, r3
		vspltisb	vr6, 1
		lvewx128	vr1, r0, r10
		vspltw128	vr1, vr1, 0
		vsubfp128	vr0, vr0, vr0
	L1:
		lvx128	vr2, r0, r5
		addi	r5, r5, 16
		vcmpgtfp128	vr3, vr1, vr2
		vperm128	vr5, vr3, vr0, vr4
		vand128	vr5, vr5, vr6
		vspltw128	vr5, vr5, 3
		stvewx128	vr5, r0, r4
		addi	r4, r4, 4
		bdnz	L1
	L2:
		andi.	r7, r7, 3
		beq	L5
		mtctr	r7
	L3:
		lfs	fr2, 0(r5)
		addi	r5, r5, 4
		li	r8, 0
		fcmpu	cr6, fr2, fr1
		bge	cr6, L4
		li	r8, 1
	L4:
		stb	r8, 0(r4)
		addi	r4, r4, 1
		bdnz	L3
	L5:
		blr
	}
}

/*
============
idSIMD_Xenon::CmpLT

  dst[i] |= ( src0[i] < constant ) << bitNum;
============
*/
void VPCALL idSIMD_Xenon::CmpLT( byte *dst, const byte bitNum, const float *src0, const float constant, const int count ) {
#define OPER(X) dst[(X)] |= ( src0[(X)] < constant ) << bitNum;
	UNROLL4(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::CmpLE

  dst[i] = src0[i] <= constant;
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::CmpLE( byte *dst, const float *src0, const float constant, const int count ) {
	__asm {
		stfs	fr1, -16(r1)
		addi	r10, r1, -16
		rlwinm.	r11, r7, 30, 2, 31
		beq	L2
		mtctr	r11
		addi	r3, r3, 16
		lvewx128	vr4, r0, r3
		vspltisb	vr6, 1
		lvewx128	vr1, r0, r10
		vspltw128	vr1, vr1, 0
		vsubfp128	vr0, vr0, vr0
	L1:
		lvx128	vr2, r0, r5
		addi	r5, r5, 16
		vcmpgefp128	vr3, vr1, vr2
		vperm128	vr5, vr3, vr0, vr4
		vand128	vr5, vr5, vr6
		vspltw128	vr5, vr5, 3
		stvewx128	vr5, r0, r4
		addi	r4, r4, 4
		bdnz	L1
	L2:
		andi.	r7, r7, 3
		beq	L5
		mtctr	r7
	L3:
		lfs	fr2, 0(r5)
		addi	r5, r5, 4
		li	r8, 0
		fcmpu	cr6, fr1, fr2
		blt	cr6, L4
		li	r8, 1
	L4:
		stb	r8, 0(r4)
		addi	r4, r4, 1
		bdnz	L3
	L5:
		blr
	}
}

/*
============
idSIMD_Xenon::CmpLE

  dst[i] |= ( src0[i] <= constant ) << bitNum;
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::CmpLE( byte *dst, const byte bitNum, const float *src0, const float constant, const int count ) {
	__asm {
		stw	r5, -32(r1)
		stfs	fr1, -16(r1)
		addi	r10, r1, -16
		rlwinm.	r11, r8, 30, 2, 31
		li	r9, 1
		slw	r5, r9, r5
		beq	L2
		mtctr	r11
		addi	r3, r3, 16
		vspltisb	vr5, 1
		lvewx128	vr4, r0, r3
		lvewx128	vr1, r0, r10
		vspltw128	vr1, vr1, 0
		addi	r10, r10, -16
		lvewx128	vr6, r0, r10
		vrlw128	vr6, vr5, vr6
		vspltw128	vr6, vr6, 0
		vsubfp128	vr0, vr0, vr0
	L1:
		lvx128	vr2, r0, r6
		lvewx128	vr7, r0, r4
		addi	r6, r6, 16
		vcmpgefp128	vr3, vr1, vr2
		vperm128	vr5, vr3, vr0, vr4
		vand128	vr5, vr5, vr6
		vor128	vr5, vr7, vr5
		stvewx128	vr5, r0, r4
		addi	r4, r4, 4
		bdnz	L1
	L2:
		andi.	r8, r8, 3
		beq	L5
		mtctr	r8
	L3:
		lfs	fr2, 0(r6)
		lbz	r11, 0(r4)
		addi	r6, r6, 4
		fcmpu	cr6, fr1, fr2
		bge	cr6, L4
		addi	r4, r4, 1
		bdnz	L3
		blr
	L4:
		or	r11, r11, r5
		stb	r11, 0(r4)
		addi	r4, r4, 1
		bdnz	L3
	L5:
		blr
	}
}

/*
============
idSIMD_Xenon::MinMax
============
*/
void VPCALL idSIMD_Xenon::MinMax( idVec2 &min, idVec2 &max, const idVec2 *src, const int count ) {
	min[0] = min[1] = idMath::INFINITY; max[0] = max[1] = -idMath::INFINITY;
#define OPER(X) const idVec2 &v = src[(X)]; if ( v[0] < min[0] ) { min[0] = v[0]; } if ( v[0] > max[0] ) { max[0] = v[0]; } if ( v[1] < min[1] ) { min[1] = v[1]; } if ( v[1] > max[1] ) { max[1] = v[1]; }
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::MinMax
============
*/
void VPCALL idSIMD_Xenon::MinMax( idVec3 &min, idVec3 &max, const idVec3 *src, const int count ) {
	min[0] = min[1] = min[2] = idMath::INFINITY; max[0] = max[1] = max[2] = -idMath::INFINITY;
#define OPER(X) const idVec3 &v = src[(X)]; if ( v[0] < min[0] ) { min[0] = v[0]; } if ( v[0] > max[0] ) { max[0] = v[0]; } if ( v[1] < min[1] ) { min[1] = v[1]; } if ( v[1] > max[1] ) { max[1] = v[1]; } if ( v[2] < min[2] ) { min[2] = v[2]; } if ( v[2] > max[2] ) { max[2] = v[2]; }
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::Clamp
============
*/
void VPCALL idSIMD_Xenon::Clamp( float *dst, const float *src, const float min, const float max, const int count ) {
#define OPER(X) dst[(X)] = src[(X)] < min ? min : src[(X)] > max ? max : src[(X)];
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::ClampMin
============
*/
void VPCALL idSIMD_Xenon::ClampMin( float *dst, const float *src, const float min, const int count ) {
#define OPER(X) dst[(X)] = src[(X)] < min ? min : src[(X)];
	UNROLL1(OPER)
#undef OPER
}

/*
============
idSIMD_Xenon::ClampMax
============
*/
void VPCALL idSIMD_Xenon::ClampMax( float *dst, const float *src, const float max, const int count ) {
#define OPER(X) dst[(X)] = src[(X)] > max ? max : src[(X)];
	UNROLL1(OPER)
#undef OPER
}

/*
================
idSIMD_Xenon::Memcpy
================
*/
void VPCALL idSIMD_Xenon::Memcpy( void *dst, const void *src, const int count ) {
	XMemCpy( dst, src, count );
}

/*
================
idSIMD_Xenon::Memset
================
*/
void VPCALL idSIMD_Xenon::Memset( void *dst, const int val, const int count ) {
	XMemSet( dst, val, count );
}

//HUMANHEAD rww
//HUMANHEAD END

/*
============
idSIMD_Xenon::Zero16
============
*/
void VPCALL idSIMD_Xenon::Zero16( float *dst, const int count ) {
	XMemSet( dst, 0, count * sizeof( float ) );
}

/*
============
idSIMD_Xenon::Negate16
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::Negate16( float *dst, const int count ) {
	__asm {
		rlwinm	r8, r5, 2, 0, 29
		lis	r9, -0x8000
		add	r7, r4, r8
		rlwinm.	r11, r5, 30, 2, 31
		beq	L2
		mtctr	r11
		vspltisw	vr1, 1
		vspltisw	vr2, -1
		vrlw128	vr1, vr1, vr2
	L1:
		lvx128	vr2, r0, r4
		vxor128	vr3, vr2, vr1
		stvx128	vr3, r0, r4
		addi	r4, r4, 16
		bdnz	L1
	L2:
		andi.	r5, r5, 3
		beq	L4
		mtctr	r5
	L3:
		lwz	r5, 0(r4)
		addi	r4, r4, 4
		xor	r5, r5, r9
		stw	r5, -4(r4)
		bdnz	L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::Copy16
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::Copy16( float *dst, const float *src, const int count ) {
	__asm {
		li	r7, 0
		addi	r4, r4, -16
		rlwinm	r8, r6, 2, 0, 29
		rlwinm.	r11, r6, 30, 2, 31
		beq	L2
		mtctr	r11
	L1:
		lvx128	vr1, r7, r5
		addi	r7, r7, 16
		stvx128	vr1, r7, r4
		bdnz	L1
	L2:
		cmpw	cr6, r7, r8
		bge	cr6, L4
		addi	r4, r4, 12
	L3:
		lwzx	r11, r7, r5
		addi	r7, r7, 4
		stwx	r11, r7, r4
		cmpw	cr6, r7, r8
		blt	cr6, L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::Add16
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::Add16( float *dst, const float *src1, const float *src2, const int count ) {
	__asm {
		li	r9, 0
		addi	r4, r4, -16
		rlwinm	r8, r7, 2, 0, 29
		rlwinm.	r11, r7, 30, 2, 31
		beq	L2
		mtctr	r11
	L1:
		lvx128	vr1, r9, r5
		lvx128	vr2, r9, r6
		addi	r9, r9, 16
		vaddfp128	vr1, vr1, vr2
		stvx128	vr1, r9, r4
		bdnz	L1
	L2:
		cmpw	cr6, r9, r8
		bge	cr6, L4
		addi	r4, r4, 12
	L3:
		lfsx	fr11, r9, r5
		lfsx	fr10, r9, r6
		addi	r9, r9, 4
		fadds	fr11, fr11, fr10
		stfsx	fr11, r9, r4
		cmpw	cr6, r9, r8
		blt	cr6, L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::Sub16
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::Sub16( float *dst, const float *src1, const float *src2, const int count ) {
	__asm {
		li	r9, 0
		addi	r4, r4, -16
		rlwinm	r8, r7, 2, 0, 29
		rlwinm.	r11, r7, 30, 2, 31
		beq	L2
		mtctr	r11
	L1:
		lvx128	vr1, r9, r5
		lvx128	vr2, r9, r6
		addi	r9, r9, 16
		vsubfp128	vr1, vr1, vr2
		stvx128	vr1, r9, r4
		bdnz	L1
	L2:
		cmpw	cr6, r9, r8
		bge	cr6, L4
		addi	r4, r4, 12
	L3:
		lfsx	fr11, r9, r5
		lfsx	fr10, r9, r6
		addi	r9, r9, 4
		fsubs	fr11, fr11, fr10
		stfsx	fr11, r9, r4
		cmpw	cr6, r9, r8
		blt	cr6, L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::Mul16
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::Mul16( float *dst, const float *src1, const float constant, const int count ) {
	__asm {
		stfs	fr1, -16(r1)
		addi	r10, r1, -16
		li	r9, 0
		addi	r4, r4, -16
		rlwinm	r8, r7, 2, 0, 29
		rlwinm.	r11, r7, 30, 2, 31
		beq	L2
		mtctr	r11
		lvewx128	vr2, r0, r10
		vspltw128	vr2, vr2, 0
	L1:
		lvx128	vr1, r9, r5
		addi	r9, r9, 16
		vmulfp128	vr1, vr1, vr2
		stvx128	vr1, r9, r4
		bdnz	L1
	L2:
		cmpw	cr6, r9, r8
		bge	cr6, L4
		addi	r4, r4, 12
	L3:
		lfsx	fr2, r9, r5
		addi	r9, r9, 4
		fmuls	fr2, fr2, fr1
		stfsx	fr2, r9, r4
		cmpw	cr6, r9, r8
		blt	cr6, L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::AddAssign16
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::AddAssign16( float *dst, const float *src, const int count ) {
	__asm {
		rlwinm	r8, r6, 2, 0, 29
		add	r7, r4, r8
		rlwinm.	r11, r6, 30, 2, 31
		beq	L2
		mtctr	r11
	L1:
		lvx128	vr1, r0, r5
		lvx128	vr2, r0, r4
		addi	r5, r5, 16
		vaddfp128	vr2, vr2, vr1
		stvx128	vr2, r0, r4
		addi	r4, r4, 16
		bdnz	L1
	L2:
		cmpw	cr6, r4, r7
		bge	cr6, L4
	L3:
		lfsx	fr11, r0, r5
		lfsx	fr10, r0, r4
		addi	r5, r5, 4
		fadds	fr11, fr11, fr10
		stfsx	fr11, r0, r4
		addi	r4, r4, 4
		cmpw	cr6, r4, r7
		blt	cr6, L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::SubAssign16
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::SubAssign16( float *dst, const float *src, const int count ) {
	__asm {
		rlwinm	r8, r6, 2, 0, 29
		add	r7, r4, r8
		rlwinm.	r11, r6, 30, 2, 31
		beq	L2
		mtctr	r11
	L1:
		lvx128	vr1, r0, r5
		lvx128	vr2, r0, r4
		addi	r5, r5, 16
		vsubfp128	vr2, vr2, vr1
		stvx128	vr2, r0, r4
		addi	r4, r4, 16
		bdnz	L1
	L2:
		cmpw	cr6, r4, r7
		bge	cr6, L4
	L3:
		lfsx	fr11, r0, r5
		lfsx	fr10, r0, r4
		addi	r5, r5, 4
		fsubs	fr11, fr11, fr10
		stfsx	fr11, r0, r4
		addi	r4, r4, 4
		cmpw	cr6, r4, r7
		blt	cr6, L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::MulAssign16
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::MulAssign16( float *dst, const float constant, const int count ) {
	__asm {
		stfs	fr1, -16(r1)
		addi	r10, r1, -16
		rlwinm.	r11, r6, 30, 2, 31
		beq	L2
		mtctr	r11
		lvewx128	vr2, r0, r10
		vspltw128	vr2, vr2, 0
	L1:
		lvx128	vr1, r0, r4
		vmulfp128	vr1, vr2, vr1
		stvx128	vr1, r0, r4
		addi	r4, r4, 16
		bdnz	L1
	L2:
		andi.	r6, r6, 3
		beq	L4
	L3:
		lfs	fr2, 0(r4)
		addic.	r6, r6, -1
		fmuls	fr2, fr2, fr1
		addi	r4, r4, 4
		stfs	fr2, -4(r4)
		bne	L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::MatX_MultiplyVecX
============
*/
void VPCALL idSIMD_Xenon::MatX_MultiplyVecX( idVecX &dst, const idMatX &mat, const idVecX &vec ) {
	int i, j, numRows;
	const float *mPtr, *vPtr;
	float *dstPtr;

	assert( vec.GetSize() >= mat.GetNumColumns() );
	assert( dst.GetSize() >= mat.GetNumRows() );

	mPtr = mat.ToFloatPtr();
	vPtr = vec.ToFloatPtr();
	dstPtr = dst.ToFloatPtr();
	numRows = mat.GetNumRows();
	switch( mat.GetNumColumns() ) {
		case 1:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] = mPtr[0] * vPtr[0];
				mPtr++;
			}
			break;
		case 2:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] = mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1];
				mPtr += 2;
			}
			break;
		case 3:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] = mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2];
				mPtr += 3;
			}
			break;
		case 4:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] = mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2] +
							mPtr[3] * vPtr[3];
				mPtr += 4;
			}
			break;
		case 5:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] = mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2] +
							mPtr[3] * vPtr[3] + mPtr[4] * vPtr[4];
				mPtr += 5;
			}
			break;
		case 6:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] = mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2] +
							mPtr[3] * vPtr[3] + mPtr[4] * vPtr[4] + mPtr[5] * vPtr[5];
				mPtr += 6;
			}
			break;
		default:
			int numColumns = mat.GetNumColumns();
			for ( i = 0; i < numRows; i++ ) {
				float sum = mPtr[0] * vPtr[0];
				for ( j = 1; j < numColumns; j++ ) {
					sum += mPtr[j] * vPtr[j];
				}
				dstPtr[i] = sum;
				mPtr += numColumns;
			}
			break;
	}
}

/*
============
idSIMD_Xenon::MatX_MultiplyAddVecX
============
*/
void VPCALL idSIMD_Xenon::MatX_MultiplyAddVecX( idVecX &dst, const idMatX &mat, const idVecX &vec ) {
	int i, j, numRows;
	const float *mPtr, *vPtr;
	float *dstPtr;

	assert( vec.GetSize() >= mat.GetNumColumns() );
	assert( dst.GetSize() >= mat.GetNumRows() );

	mPtr = mat.ToFloatPtr();
	vPtr = vec.ToFloatPtr();
	dstPtr = dst.ToFloatPtr();
	numRows = mat.GetNumRows();
	switch( mat.GetNumColumns() ) {
		case 1:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] += mPtr[0] * vPtr[0];
				mPtr++;
			}
			break;
		case 2:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] += mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1];
				mPtr += 2;
			}
			break;
		case 3:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] += mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2];
				mPtr += 3;
			}
			break;
		case 4:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] += mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2] +
							mPtr[3] * vPtr[3];
				mPtr += 4;
			}
			break;
		case 5:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] += mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2] +
							mPtr[3] * vPtr[3] + mPtr[4] * vPtr[4];
				mPtr += 5;
			}
			break;
		case 6:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] += mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2] +
							mPtr[3] * vPtr[3] + mPtr[4] * vPtr[4] + mPtr[5] * vPtr[5];
				mPtr += 6;
			}
			break;
		default:
			int numColumns = mat.GetNumColumns();
			for ( i = 0; i < numRows; i++ ) {
				float sum = mPtr[0] * vPtr[0];
				for ( j = 1; j < numColumns; j++ ) {
					sum += mPtr[j] * vPtr[j];
				}
				dstPtr[i] += sum;
				mPtr += numColumns;
			}
			break;
	}
}

/*
============
idSIMD_Xenon::MatX_MultiplySubVecX
============
*/
void VPCALL idSIMD_Xenon::MatX_MultiplySubVecX( idVecX &dst, const idMatX &mat, const idVecX &vec ) {
	int i, j, numRows;
	const float *mPtr, *vPtr;
	float *dstPtr;

	assert( vec.GetSize() >= mat.GetNumColumns() );
	assert( dst.GetSize() >= mat.GetNumRows() );

	mPtr = mat.ToFloatPtr();
	vPtr = vec.ToFloatPtr();
	dstPtr = dst.ToFloatPtr();
	numRows = mat.GetNumRows();
	switch( mat.GetNumColumns() ) {
		case 1:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] -= mPtr[0] * vPtr[0];
				mPtr++;
			}
			break;
		case 2:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] -= mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1];
				mPtr += 2;
			}
			break;
		case 3:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] -= mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2];
				mPtr += 3;
			}
			break;
		case 4:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] -= mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2] +
							mPtr[3] * vPtr[3];
				mPtr += 4;
			}
			break;
		case 5:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] -= mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2] +
							mPtr[3] * vPtr[3] + mPtr[4] * vPtr[4];
				mPtr += 5;
			}
			break;
		case 6:
			for ( i = 0; i < numRows; i++ ) {
				dstPtr[i] -= mPtr[0] * vPtr[0] + mPtr[1] * vPtr[1] + mPtr[2] * vPtr[2] +
							mPtr[3] * vPtr[3] + mPtr[4] * vPtr[4] + mPtr[5] * vPtr[5];
				mPtr += 6;
			}
			break;
		default:
			int numColumns = mat.GetNumColumns();
			for ( i = 0; i < numRows; i++ ) {
				float sum = mPtr[0] * vPtr[0];
				for ( j = 1; j < numColumns; j++ ) {
					sum += mPtr[j] * vPtr[j];
				}
				dstPtr[i] -= sum;
				mPtr += numColumns;
			}
			break;
	}
}

/*
============
idSIMD_Xenon::MatX_TransposeMultiplyVecX
============
*/
void VPCALL idSIMD_Xenon::MatX_TransposeMultiplyVecX( idVecX &dst, const idMatX &mat, const idVecX &vec ) {
	int i, j, numColumns;
	const float *mPtr, *vPtr;
	float *dstPtr;

	assert( vec.GetSize() >= mat.GetNumRows() );
	assert( dst.GetSize() >= mat.GetNumColumns() );

	mPtr = mat.ToFloatPtr();
	vPtr = vec.ToFloatPtr();
	dstPtr = dst.ToFloatPtr();
	numColumns = mat.GetNumColumns();
	switch( mat.GetNumRows() ) {
		case 1:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] = *(mPtr) * vPtr[0];
				mPtr++;
			}
			break;
		case 2:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] = *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1];
				mPtr++;
			}
			break;
		case 3:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] = *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2];
				mPtr++;
			}
			break;
		case 4:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] = *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2] +
						*(mPtr+3*numColumns) * vPtr[3];
				mPtr++;
			}
			break;
		case 5:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] = *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2] +
						*(mPtr+3*numColumns) * vPtr[3] + *(mPtr+4*numColumns) * vPtr[4];
				mPtr++;
			}
			break;
		case 6:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] = *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2] +
						*(mPtr+3*numColumns) * vPtr[3] + *(mPtr+4*numColumns) * vPtr[4] + *(mPtr+5*numColumns) * vPtr[5];
				mPtr++;
			}
			break;
		default:
			int numRows = mat.GetNumRows();
			for ( i = 0; i < numColumns; i++ ) {
				mPtr = mat.ToFloatPtr() + i;
				float sum = mPtr[0] * vPtr[0];
				for ( j = 1; j < numRows; j++ ) {
					mPtr += numColumns;
					sum += mPtr[0] * vPtr[j];
				}
				dstPtr[i] = sum;
			}
			break;
	}
}

/*
============
idSIMD_Xenon::MatX_TransposeMultiplyAddVecX
============
*/
void VPCALL idSIMD_Xenon::MatX_TransposeMultiplyAddVecX( idVecX &dst, const idMatX &mat, const idVecX &vec ) {
	int i, j, numColumns;
	const float *mPtr, *vPtr;
	float *dstPtr;

	assert( vec.GetSize() >= mat.GetNumRows() );
	assert( dst.GetSize() >= mat.GetNumColumns() );

	mPtr = mat.ToFloatPtr();
	vPtr = vec.ToFloatPtr();
	dstPtr = dst.ToFloatPtr();
	numColumns = mat.GetNumColumns();
	switch( mat.GetNumRows() ) {
		case 1:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] += *(mPtr) * vPtr[0];
				mPtr++;
			}
			break;
		case 2:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] += *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1];
				mPtr++;
			}
			break;
		case 3:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] += *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2];
				mPtr++;
			}
			break;
		case 4:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] += *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2] +
						*(mPtr+3*numColumns) * vPtr[3];
				mPtr++;
			}
			break;
		case 5:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] += *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2] +
						*(mPtr+3*numColumns) * vPtr[3] + *(mPtr+4*numColumns) * vPtr[4];
				mPtr++;
			}
			break;
		case 6:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] += *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2] +
						*(mPtr+3*numColumns) * vPtr[3] + *(mPtr+4*numColumns) * vPtr[4] + *(mPtr+5*numColumns) * vPtr[5];
				mPtr++;
			}
			break;
		default:
			int numRows = mat.GetNumRows();
			for ( i = 0; i < numColumns; i++ ) {
				mPtr = mat.ToFloatPtr() + i;
				float sum = mPtr[0] * vPtr[0];
				for ( j = 1; j < numRows; j++ ) {
					mPtr += numColumns;
					sum += mPtr[0] * vPtr[j];
				}
				dstPtr[i] += sum;
			}
			break;
	}
}

/*
============
idSIMD_Xenon::MatX_TransposeMultiplySubVecX
============
*/
void VPCALL idSIMD_Xenon::MatX_TransposeMultiplySubVecX( idVecX &dst, const idMatX &mat, const idVecX &vec ) {
	int i, numColumns;
	const float *mPtr, *vPtr;
	float *dstPtr;

	assert( vec.GetSize() >= mat.GetNumRows() );
	assert( dst.GetSize() >= mat.GetNumColumns() );

	mPtr = mat.ToFloatPtr();
	vPtr = vec.ToFloatPtr();
	dstPtr = dst.ToFloatPtr();
	numColumns = mat.GetNumColumns();
	switch( mat.GetNumRows() ) {
		case 1:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] -= *(mPtr) * vPtr[0];
				mPtr++;
			}
			break;
		case 2:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] -= *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1];
				mPtr++;
			}
			break;
		case 3:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] -= *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2];
				mPtr++;
			}
			break;
		case 4:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] -= *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2] +
						*(mPtr+3*numColumns) * vPtr[3];
				mPtr++;
			}
			break;
		case 5:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] -= *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2] +
						*(mPtr+3*numColumns) * vPtr[3] + *(mPtr+4*numColumns) * vPtr[4];
				mPtr++;
			}
			break;
		case 6:
			for ( i = 0; i < numColumns; i++ ) {
				dstPtr[i] -= *(mPtr) * vPtr[0] + *(mPtr+numColumns) * vPtr[1] + *(mPtr+2*numColumns) * vPtr[2] +
						*(mPtr+3*numColumns) * vPtr[3] + *(mPtr+4*numColumns) * vPtr[4] + *(mPtr+5*numColumns) * vPtr[5];
				mPtr++;
			}
			break;
		default:
			int numRows = mat.GetNumRows();
			for ( i = 0; i < numColumns; i++ ) {
				mPtr = mat.ToFloatPtr() + i;
				float sum = mPtr[0] * vPtr[0];
				for ( int j = 1; j < numRows; j++ ) {
					mPtr += numColumns;
					sum += mPtr[0] * vPtr[j];
				}
				dstPtr[i] -= sum;
			}
			break;
	}
}

#define DERIVE_UNSMOOTHED_BITANGENT

void VPCALL idSIMD_Xenon::DeriveUnsmoothedTangents( idDrawVert *verts, const dominantTri_s *dominantTris, const int numVerts ) {
	int i;

	for ( i = 0; i < numVerts; i++ ) {
		idDrawVert *a, *b, *c;
		float d0, d1, d2, d3, d4;
		float d5, d6, d7, d8, d9;
		float s0, s1, s2;
		float n0, n1, n2;
		float t0, t1, t2;
		float t3, t4, t5;

		const dominantTri_s &dt = dominantTris[i];

		a = verts + i;
		b = verts + dt.v2;
		c = verts + dt.v3;

		d0 = b->xyz[0] - a->xyz[0];
		d1 = b->xyz[1] - a->xyz[1];
		d2 = b->xyz[2] - a->xyz[2];
		d3 = b->st[0] - a->st[0];
		d4 = b->st[1] - a->st[1];

		d5 = c->xyz[0] - a->xyz[0];
		d6 = c->xyz[1] - a->xyz[1];
		d7 = c->xyz[2] - a->xyz[2];
		d8 = c->st[0] - a->st[0];
		d9 = c->st[1] - a->st[1];

		s0 = dt.normalizationScale[0];
		s1 = dt.normalizationScale[1];
		s2 = dt.normalizationScale[2];

		n0 = s2 * ( d6 * d2 - d7 * d1 );
		n1 = s2 * ( d7 * d0 - d5 * d2 );
		n2 = s2 * ( d5 * d1 - d6 * d0 );

		t0 = s0 * ( d0 * d9 - d4 * d5 );
		t1 = s0 * ( d1 * d9 - d4 * d6 );
		t2 = s0 * ( d2 * d9 - d4 * d7 );

#ifndef DERIVE_UNSMOOTHED_BITANGENT
		t3 = s1 * ( d3 * d5 - d0 * d8 );
		t4 = s1 * ( d3 * d6 - d1 * d8 );
		t5 = s1 * ( d3 * d7 - d2 * d8 );
#else
		t3 = s1 * ( n2 * t1 - n1 * t2 );
		t4 = s1 * ( n0 * t2 - n2 * t0 );
		t5 = s1 * ( n1 * t0 - n0 * t1 );
#endif

		a->normal[0] = n0;
		a->normal[1] = n1;
		a->normal[2] = n2;

		a->tangents[0][0] = t0;
		a->tangents[0][1] = t1;
		a->tangents[0][2] = t2;

		a->tangents[1][0] = t3;
		a->tangents[1][1] = t4;
		a->tangents[1][2] = t5;
	}
}

// the parts of the tangent functions stand behind their users: the linker visits the inline functions of a file from the last one to the first, and
// in retail NormalizeTangents and DeriveTangents are only one round deep
ID_INLINE __vector4 VecRSqrt( __vector4 v, __vector4 zero );
ID_INLINE void VecStore3( __vector4 v, void *dst );
ID_INLINE void LoadDrawVert( const idDrawVert *v, __vector4 &xyz, __vector4 &st, __vector4 &normal, __vector4 &tangent0, __vector4 &tangent1 );
ID_INLINE void StoreDrawVert( idDrawVert *v, __vector4 normal, __vector4 tangent0, __vector4 tangent1 );

/*
============
NormalizeTangent
============
*/
ID_INLINE void NormalizeTangent( idDrawVert &vert ) {
	__vector4 zero = __vzero();
	const byte *v = (const byte *)&vert;
	__vector4 normal = __lvx( v + 16, 0 );
	normal = __vsldoi( normal, normal, 4 );
	__vector4 t0 = __lvx( v + 32, 0 );
	__vector4 t1 = __lvx( v + 48, 0 );
	t1 = __vsldoi( t0, t1, 12 );

	normal = __vmulfp( normal, VecRSqrt( __vmsum3fp( normal, normal ), zero ) );

	__vector4 d0 = __vmsum3fp( t0, normal );
	__vector4 d1 = __vmsum3fp( t1, normal );
	t0 = __vnmsubfp( d0, normal, t0 );
	t1 = __vnmsubfp( d1, normal, t1 );

	__vector4 l0 = __vmsum3fp( t0, t0 );
	__vector4 l1 = __vmsum3fp( t1, t1 );
	__vector4 r0 = VecRSqrt( l0, zero );
	__vector4 r1 = VecRSqrt( l1, zero );
	t0 = __vmulfp( t0, r0 );
	t1 = __vmulfp( t1, r1 );

	VecStore3( normal, &vert.normal );
	VecStore3( t0, &vert.tangents[0] );
	VecStore3( t1, &vert.tangents[1] );
}

/*
============
idSIMD_Xenon::NormalizeTangents

	Normalizes each vertex normal and projects and normalizes the
	tangent vectors onto the plane orthogonal to the vertex normal.
============
*/
void VPCALL idSIMD_Xenon::NormalizeTangents( idDrawVert *verts, const int numVerts ) {
	int i;

	if ( numVerts > 8 ) {
		const byte *cache = (const byte *)verts;
		for ( i = 0; i < 4; i++ ) {
			__dcbt( 0, cache );
			cache += 128;
		}
		for ( i = 0; i < numVerts - 8; i += 2 ) {
			__dcbt( 0, &verts[i+8] );
			NormalizeTangent( verts[i+0] );
			NormalizeTangent( verts[i+1] );
		}
		// the last eight again
		for ( i = numVerts - 8; i < numVerts; i++ ) {
			NormalizeTangent( verts[i] );
		}
	} else {
		for ( i = 0; i < numVerts; i += 2 ) {
			__dcbt( 0, &verts[i] );
		}
		for ( i = 0; i < numVerts; i++ ) {
			NormalizeTangent( verts[i] );
		}
	}
}

/*
============
idSIMD_Xenon::MatX_MultiplyMatX

	optimizes the following matrix multiplications:

	NxN * Nx6
	6xN * Nx6
	Nx6 * 6xN
	6x6 * 6xN

	with N in the range [1-6].
============
*/
void VPCALL idSIMD_Xenon::MatX_MultiplyMatX( idMatX &dst, const idMatX &m1, const idMatX &m2 ) {
	int i, j, k, l, n;
	float *dstPtr;
	const float *m1Ptr, *m2Ptr;
	double sum;

	assert( m1.GetNumColumns() == m2.GetNumRows() );

	dstPtr = dst.ToFloatPtr();
	m1Ptr = m1.ToFloatPtr();
	m2Ptr = m2.ToFloatPtr();
	k = m1.GetNumRows();
	l = m2.GetNumColumns();

	switch( m1.GetNumColumns() ) {
		case 1: {
			if ( l == 6 ) {
				for ( i = 0; i < k; i++ ) {		// Nx1 * 1x6
					*dstPtr++ = m1Ptr[i] * m2Ptr[0];
					*dstPtr++ = m1Ptr[i] * m2Ptr[1];
					*dstPtr++ = m1Ptr[i] * m2Ptr[2];
					*dstPtr++ = m1Ptr[i] * m2Ptr[3];
					*dstPtr++ = m1Ptr[i] * m2Ptr[4];
					*dstPtr++ = m1Ptr[i] * m2Ptr[5];
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0];
					m2Ptr++;
				}
				m1Ptr++;
			}
			break;
		}
		case 2: {
			if ( l == 6 ) {
				for ( i = 0; i < k; i++ ) {		// Nx2 * 2x6
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[6];
					*dstPtr++ = m1Ptr[0] * m2Ptr[1] + m1Ptr[1] * m2Ptr[7];
					*dstPtr++ = m1Ptr[0] * m2Ptr[2] + m1Ptr[1] * m2Ptr[8];
					*dstPtr++ = m1Ptr[0] * m2Ptr[3] + m1Ptr[1] * m2Ptr[9];
					*dstPtr++ = m1Ptr[0] * m2Ptr[4] + m1Ptr[1] * m2Ptr[10];
					*dstPtr++ = m1Ptr[0] * m2Ptr[5] + m1Ptr[1] * m2Ptr[11];
					m1Ptr += 2;
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[l];
					m2Ptr++;
				}
				m1Ptr += 2;
			}
			break;
		}
		case 3: {
			if ( l == 6 ) {
				for ( i = 0; i < k; i++ ) {		// Nx3 * 3x6
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[6] + m1Ptr[2] * m2Ptr[12];
					*dstPtr++ = m1Ptr[0] * m2Ptr[1] + m1Ptr[1] * m2Ptr[7] + m1Ptr[2] * m2Ptr[13];
					*dstPtr++ = m1Ptr[0] * m2Ptr[2] + m1Ptr[1] * m2Ptr[8] + m1Ptr[2] * m2Ptr[14];
					*dstPtr++ = m1Ptr[0] * m2Ptr[3] + m1Ptr[1] * m2Ptr[9] + m1Ptr[2] * m2Ptr[15];
					*dstPtr++ = m1Ptr[0] * m2Ptr[4] + m1Ptr[1] * m2Ptr[10] + m1Ptr[2] * m2Ptr[16];
					*dstPtr++ = m1Ptr[0] * m2Ptr[5] + m1Ptr[1] * m2Ptr[11] + m1Ptr[2] * m2Ptr[17];
					m1Ptr += 3;
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[l] + m1Ptr[2] * m2Ptr[2*l];
					m2Ptr++;
				}
				m1Ptr += 3;
			}
			break;
		}
		case 4: {
			if ( l == 6 ) {
				for ( i = 0; i < k; i++ ) {		// Nx4 * 4x6
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[6] + m1Ptr[2] * m2Ptr[12] + m1Ptr[3] * m2Ptr[18];
					*dstPtr++ = m1Ptr[0] * m2Ptr[1] + m1Ptr[1] * m2Ptr[7] + m1Ptr[2] * m2Ptr[13] + m1Ptr[3] * m2Ptr[19];
					*dstPtr++ = m1Ptr[0] * m2Ptr[2] + m1Ptr[1] * m2Ptr[8] + m1Ptr[2] * m2Ptr[14] + m1Ptr[3] * m2Ptr[20];
					*dstPtr++ = m1Ptr[0] * m2Ptr[3] + m1Ptr[1] * m2Ptr[9] + m1Ptr[2] * m2Ptr[15] + m1Ptr[3] * m2Ptr[21];
					*dstPtr++ = m1Ptr[0] * m2Ptr[4] + m1Ptr[1] * m2Ptr[10] + m1Ptr[2] * m2Ptr[16] + m1Ptr[3] * m2Ptr[22];
					*dstPtr++ = m1Ptr[0] * m2Ptr[5] + m1Ptr[1] * m2Ptr[11] + m1Ptr[2] * m2Ptr[17] + m1Ptr[3] * m2Ptr[23];
					m1Ptr += 4;
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[l] + m1Ptr[2] * m2Ptr[2*l] +
									 m1Ptr[3] * m2Ptr[3*l];
					m2Ptr++;
				}
				m1Ptr += 4;
			}
			break;
		}
		case 5: {
			if ( l == 6 ) {
				for ( i = 0; i < k; i++ ) {		// Nx5 * 5x6
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[6] + m1Ptr[2] * m2Ptr[12] + m1Ptr[3] * m2Ptr[18] + m1Ptr[4] * m2Ptr[24];
					*dstPtr++ = m1Ptr[0] * m2Ptr[1] + m1Ptr[1] * m2Ptr[7] + m1Ptr[2] * m2Ptr[13] + m1Ptr[3] * m2Ptr[19] + m1Ptr[4] * m2Ptr[25];
					*dstPtr++ = m1Ptr[0] * m2Ptr[2] + m1Ptr[1] * m2Ptr[8] + m1Ptr[2] * m2Ptr[14] + m1Ptr[3] * m2Ptr[20] + m1Ptr[4] * m2Ptr[26];
					*dstPtr++ = m1Ptr[0] * m2Ptr[3] + m1Ptr[1] * m2Ptr[9] + m1Ptr[2] * m2Ptr[15] + m1Ptr[3] * m2Ptr[21] + m1Ptr[4] * m2Ptr[27];
					*dstPtr++ = m1Ptr[0] * m2Ptr[4] + m1Ptr[1] * m2Ptr[10] + m1Ptr[2] * m2Ptr[16] + m1Ptr[3] * m2Ptr[22] + m1Ptr[4] * m2Ptr[28];
					*dstPtr++ = m1Ptr[0] * m2Ptr[5] + m1Ptr[1] * m2Ptr[11] + m1Ptr[2] * m2Ptr[17] + m1Ptr[3] * m2Ptr[23] + m1Ptr[4] * m2Ptr[29];
					m1Ptr += 5;
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[l] + m1Ptr[2] * m2Ptr[2*l] +
									 m1Ptr[3] * m2Ptr[3*l] + m1Ptr[4] * m2Ptr[4*l];
					m2Ptr++;
				}
				m1Ptr += 5;
			}
			break;
		}
		case 6: {
			switch( k ) {
				case 1: {
					if ( l == 1 ) {		// 1x6 * 6x1
						dstPtr[0] = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[1] + m1Ptr[2] * m2Ptr[2] +
									 m1Ptr[3] * m2Ptr[3] + m1Ptr[4] * m2Ptr[4] + m1Ptr[5] * m2Ptr[5];
						return;
					}
					break;
				}
				case 2: {
					if ( l == 2 ) {		// 2x6 * 6x2
						for ( i = 0; i < 2; i++ ) {
							for ( j = 0; j < 2; j++ ) {
								*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 2 + j ]
										+ m1Ptr[1] * m2Ptr[ 1 * 2 + j ]
										+ m1Ptr[2] * m2Ptr[ 2 * 2 + j ]
										+ m1Ptr[3] * m2Ptr[ 3 * 2 + j ]
										+ m1Ptr[4] * m2Ptr[ 4 * 2 + j ]
										+ m1Ptr[5] * m2Ptr[ 5 * 2 + j ];
								dstPtr++;
							}
							m1Ptr += 6;
						}
						return;
					}
					break;
				}
				case 3: {
					if ( l == 3 ) {		// 3x6 * 6x3
						for ( i = 0; i < 3; i++ ) {
							for ( j = 0; j < 3; j++ ) {
								*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 3 + j ]
										+ m1Ptr[1] * m2Ptr[ 1 * 3 + j ]
										+ m1Ptr[2] * m2Ptr[ 2 * 3 + j ]
										+ m1Ptr[3] * m2Ptr[ 3 * 3 + j ]
										+ m1Ptr[4] * m2Ptr[ 4 * 3 + j ]
										+ m1Ptr[5] * m2Ptr[ 5 * 3 + j ];
								dstPtr++;
							}
							m1Ptr += 6;
						}
						return;
					}
					break;
				}
				case 4: {
					if ( l == 4 ) {		// 4x6 * 6x4
						for ( i = 0; i < 4; i++ ) {
							for ( j = 0; j < 4; j++ ) {
								*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 4 + j ]
										+ m1Ptr[1] * m2Ptr[ 1 * 4 + j ]
										+ m1Ptr[2] * m2Ptr[ 2 * 4 + j ]
										+ m1Ptr[3] * m2Ptr[ 3 * 4 + j ]
										+ m1Ptr[4] * m2Ptr[ 4 * 4 + j ]
										+ m1Ptr[5] * m2Ptr[ 5 * 4 + j ];
								dstPtr++;
							}
							m1Ptr += 6;
						}
						return;
					}
				}
				case 5: {
					if ( l == 5 ) {		// 5x6 * 6x5
						for ( i = 0; i < 5; i++ ) {
							for ( j = 0; j < 5; j++ ) {
								*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 5 + j ]
										+ m1Ptr[1] * m2Ptr[ 1 * 5 + j ]
										+ m1Ptr[2] * m2Ptr[ 2 * 5 + j ]
										+ m1Ptr[3] * m2Ptr[ 3 * 5 + j ]
										+ m1Ptr[4] * m2Ptr[ 4 * 5 + j ]
										+ m1Ptr[5] * m2Ptr[ 5 * 5 + j ];
								dstPtr++;
							}
							m1Ptr += 6;
						}
						return;
					}
				}
				case 6: {
					switch( l ) {
						case 1: {		// 6x6 * 6x1
							for ( i = 0; i < 6; i++ ) {
								*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 1 ]
										+ m1Ptr[1] * m2Ptr[ 1 * 1 ]
										+ m1Ptr[2] * m2Ptr[ 2 * 1 ]
										+ m1Ptr[3] * m2Ptr[ 3 * 1 ]
										+ m1Ptr[4] * m2Ptr[ 4 * 1 ]
										+ m1Ptr[5] * m2Ptr[ 5 * 1 ];
								dstPtr++;
								m1Ptr += 6;
							}
							return;
						}
						case 2: {		// 6x6 * 6x2
							for ( i = 0; i < 6; i++ ) {
								for ( j = 0; j < 2; j++ ) {
									*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 2 + j ]
											+ m1Ptr[1] * m2Ptr[ 1 * 2 + j ]
											+ m1Ptr[2] * m2Ptr[ 2 * 2 + j ]
											+ m1Ptr[3] * m2Ptr[ 3 * 2 + j ]
											+ m1Ptr[4] * m2Ptr[ 4 * 2 + j ]
											+ m1Ptr[5] * m2Ptr[ 5 * 2 + j ];
									dstPtr++;
								}
								m1Ptr += 6;
							}
							return;
						}
						case 3: {		// 6x6 * 6x3
							for ( i = 0; i < 6; i++ ) {
								for ( j = 0; j < 3; j++ ) {
									*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 3 + j ]
											+ m1Ptr[1] * m2Ptr[ 1 * 3 + j ]
											+ m1Ptr[2] * m2Ptr[ 2 * 3 + j ]
											+ m1Ptr[3] * m2Ptr[ 3 * 3 + j ]
											+ m1Ptr[4] * m2Ptr[ 4 * 3 + j ]
											+ m1Ptr[5] * m2Ptr[ 5 * 3 + j ];
									dstPtr++;
								}
								m1Ptr += 6;
							}
							return;
						}
						case 4: {		// 6x6 * 6x4
							for ( i = 0; i < 6; i++ ) {
								for ( j = 0; j < 4; j++ ) {
									*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 4 + j ]
											+ m1Ptr[1] * m2Ptr[ 1 * 4 + j ]
											+ m1Ptr[2] * m2Ptr[ 2 * 4 + j ]
											+ m1Ptr[3] * m2Ptr[ 3 * 4 + j ]
											+ m1Ptr[4] * m2Ptr[ 4 * 4 + j ]
											+ m1Ptr[5] * m2Ptr[ 5 * 4 + j ];
									dstPtr++;
								}
								m1Ptr += 6;
							}
							return;
						}
						case 5: {		// 6x6 * 6x5
							for ( i = 0; i < 6; i++ ) {
								for ( j = 0; j < 5; j++ ) {
									*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 5 + j ]
											+ m1Ptr[1] * m2Ptr[ 1 * 5 + j ]
											+ m1Ptr[2] * m2Ptr[ 2 * 5 + j ]
											+ m1Ptr[3] * m2Ptr[ 3 * 5 + j ]
											+ m1Ptr[4] * m2Ptr[ 4 * 5 + j ]
											+ m1Ptr[5] * m2Ptr[ 5 * 5 + j ];
									dstPtr++;
								}
								m1Ptr += 6;
							}
							return;
						}
						case 6: {		// 6x6 * 6x6
							for ( i = 0; i < 6; i++ ) {
								for ( j = 0; j < 6; j++ ) {
									*dstPtr = m1Ptr[0] * m2Ptr[ 0 * 6 + j ]
											+ m1Ptr[1] * m2Ptr[ 1 * 6 + j ]
											+ m1Ptr[2] * m2Ptr[ 2 * 6 + j ]
											+ m1Ptr[3] * m2Ptr[ 3 * 6 + j ]
											+ m1Ptr[4] * m2Ptr[ 4 * 6 + j ]
											+ m1Ptr[5] * m2Ptr[ 5 * 6 + j ];
									dstPtr++;
								}
								m1Ptr += 6;
							}
							return;
						}
					}
				}
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[1] * m2Ptr[l] + m1Ptr[2] * m2Ptr[2*l] +
									 m1Ptr[3] * m2Ptr[3*l] + m1Ptr[4] * m2Ptr[4*l] + m1Ptr[5] * m2Ptr[5*l];
					m2Ptr++;
				}
				m1Ptr += 6;
			}
			break;
		}
		default: {
			for ( i = 0; i < k; i++ ) {
				for ( j = 0; j < l; j++ ) {
					m2Ptr = m2.ToFloatPtr() + j;
					sum = m1Ptr[0] * m2Ptr[0];
					for ( n = 1; n < m1.GetNumColumns(); n++ ) {
						m2Ptr += l;
						sum += m1Ptr[n] * m2Ptr[0];
					}
					*dstPtr++ = sum;
				}
				m1Ptr += m1.GetNumColumns();
			}
			break;
		}
	}
}

/*
============
idSIMD_Xenon::MatX_TransposeMultiplyMatX

	optimizes the following tranpose matrix multiplications:

	Nx6 * NxN
	6xN * 6x6

	with N in the range [1-6].
============
*/
void VPCALL idSIMD_Xenon::MatX_TransposeMultiplyMatX( idMatX &dst, const idMatX &m1, const idMatX &m2 ) {
	int i, j, k, l, n;
	float *dstPtr;
	const float *m1Ptr, *m2Ptr;
	double sum;

	assert( m1.GetNumRows() == m2.GetNumRows() );

	m1Ptr = m1.ToFloatPtr();
	m2Ptr = m2.ToFloatPtr();
	dstPtr = dst.ToFloatPtr();
	k = m1.GetNumColumns();
	l = m2.GetNumColumns();

	switch( m1.GetNumRows() ) {
		case 1:
			if ( k == 6 && l == 1 ) {			// 1x6 * 1x1
				for ( i = 0; i < 6; i++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0];
					m1Ptr++;
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0];
					m2Ptr++;
				}
				m1Ptr++;
			}
			break;
		case 2:
			if ( k == 6 && l == 2 ) {			// 2x6 * 2x2
				for ( i = 0; i < 6; i++ ) {
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*2+0] + m1Ptr[1*6] * m2Ptr[1*2+0];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*2+1] + m1Ptr[1*6] * m2Ptr[1*2+1];
					m1Ptr++;
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[k] * m2Ptr[l];
					m2Ptr++;
				}
				m1Ptr++;
			}
			break;
		case 3:
			if ( k == 6 && l == 3 ) {			// 3x6 * 3x3
				for ( i = 0; i < 6; i++ ) {
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*3+0] + m1Ptr[1*6] * m2Ptr[1*3+0] + m1Ptr[2*6] * m2Ptr[2*3+0];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*3+1] + m1Ptr[1*6] * m2Ptr[1*3+1] + m1Ptr[2*6] * m2Ptr[2*3+1];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*3+2] + m1Ptr[1*6] * m2Ptr[1*3+2] + m1Ptr[2*6] * m2Ptr[2*3+2];
					m1Ptr++;
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[k] * m2Ptr[l] + m1Ptr[2*k] * m2Ptr[2*l];
					m2Ptr++;
				}
				m1Ptr++;
			}
			break;
		case 4:
			if ( k == 6 && l == 4 ) {			// 4x6 * 4x4
				for ( i = 0; i < 6; i++ ) {
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*4+0] + m1Ptr[1*6] * m2Ptr[1*4+0] + m1Ptr[2*6] * m2Ptr[2*4+0] + m1Ptr[3*6] * m2Ptr[3*4+0];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*4+1] + m1Ptr[1*6] * m2Ptr[1*4+1] + m1Ptr[2*6] * m2Ptr[2*4+1] + m1Ptr[3*6] * m2Ptr[3*4+1];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*4+2] + m1Ptr[1*6] * m2Ptr[1*4+2] + m1Ptr[2*6] * m2Ptr[2*4+2] + m1Ptr[3*6] * m2Ptr[3*4+2];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*4+3] + m1Ptr[1*6] * m2Ptr[1*4+3] + m1Ptr[2*6] * m2Ptr[2*4+3] + m1Ptr[3*6] * m2Ptr[3*4+3];
					m1Ptr++;
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[k] * m2Ptr[l] + m1Ptr[2*k] * m2Ptr[2*l] +
									m1Ptr[3*k] * m2Ptr[3*l];
					m2Ptr++;
				}
				m1Ptr++;
			}
			break;
		case 5:
			if ( k == 6 && l == 5 ) {			// 5x6 * 5x5
				for ( i = 0; i < 6; i++ ) {
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*5+0] + m1Ptr[1*6] * m2Ptr[1*5+0] + m1Ptr[2*6] * m2Ptr[2*5+0] + m1Ptr[3*6] * m2Ptr[3*5+0] + m1Ptr[4*6] * m2Ptr[4*5+0];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*5+1] + m1Ptr[1*6] * m2Ptr[1*5+1] + m1Ptr[2*6] * m2Ptr[2*5+1] + m1Ptr[3*6] * m2Ptr[3*5+1] + m1Ptr[4*6] * m2Ptr[4*5+1];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*5+2] + m1Ptr[1*6] * m2Ptr[1*5+2] + m1Ptr[2*6] * m2Ptr[2*5+2] + m1Ptr[3*6] * m2Ptr[3*5+2] + m1Ptr[4*6] * m2Ptr[4*5+2];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*5+3] + m1Ptr[1*6] * m2Ptr[1*5+3] + m1Ptr[2*6] * m2Ptr[2*5+3] + m1Ptr[3*6] * m2Ptr[3*5+3] + m1Ptr[4*6] * m2Ptr[4*5+3];
					*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*5+4] + m1Ptr[1*6] * m2Ptr[1*5+4] + m1Ptr[2*6] * m2Ptr[2*5+4] + m1Ptr[3*6] * m2Ptr[3*5+4] + m1Ptr[4*6] * m2Ptr[4*5+4];
					m1Ptr++;
				}
				return;
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[k] * m2Ptr[l] + m1Ptr[2*k] * m2Ptr[2*l] +
									m1Ptr[3*k] * m2Ptr[3*l] + m1Ptr[4*k] * m2Ptr[4*l];
					m2Ptr++;
				}
				m1Ptr++;
			}
			break;
		case 6:
			if ( l == 6 ) {
				switch( k ) {
					case 1:						// 6x1 * 6x6
						m2Ptr = m2.ToFloatPtr();
						for ( j = 0; j < 6; j++ ) {
							*dstPtr++ = m1Ptr[0*1] * m2Ptr[0*6] +
										m1Ptr[1*1] * m2Ptr[1*6] +
										m1Ptr[2*1] * m2Ptr[2*6] +
										m1Ptr[3*1] * m2Ptr[3*6] +
										m1Ptr[4*1] * m2Ptr[4*6] +
										m1Ptr[5*1] * m2Ptr[5*6];
							m2Ptr++;
						}
						return;
					case 2:						// 6x2 * 6x6
						for ( i = 0; i < 2; i++ ) {
							m2Ptr = m2.ToFloatPtr();
							for ( j = 0; j < 6; j++ ) {
								*dstPtr++ = m1Ptr[0*2] * m2Ptr[0*6] +
											m1Ptr[1*2] * m2Ptr[1*6] +
											m1Ptr[2*2] * m2Ptr[2*6] +
											m1Ptr[3*2] * m2Ptr[3*6] +
											m1Ptr[4*2] * m2Ptr[4*6] +
											m1Ptr[5*2] * m2Ptr[5*6];
								m2Ptr++;
							}
							m1Ptr++;
						}
						return;
					case 3:						// 6x3 * 6x6
						for ( i = 0; i < 3; i++ ) {
							m2Ptr = m2.ToFloatPtr();
							for ( j = 0; j < 6; j++ ) {
								*dstPtr++ = m1Ptr[0*3] * m2Ptr[0*6] +
											m1Ptr[1*3] * m2Ptr[1*6] +
											m1Ptr[2*3] * m2Ptr[2*6] +
											m1Ptr[3*3] * m2Ptr[3*6] +
											m1Ptr[4*3] * m2Ptr[4*6] +
											m1Ptr[5*3] * m2Ptr[5*6];
								m2Ptr++;
							}
							m1Ptr++;
						}
						return;
					case 4:						// 6x4 * 6x6
						for ( i = 0; i < 4; i++ ) {
							m2Ptr = m2.ToFloatPtr();
							for ( j = 0; j < 6; j++ ) {
								*dstPtr++ = m1Ptr[0*4] * m2Ptr[0*6] +
											m1Ptr[1*4] * m2Ptr[1*6] +
											m1Ptr[2*4] * m2Ptr[2*6] +
											m1Ptr[3*4] * m2Ptr[3*6] +
											m1Ptr[4*4] * m2Ptr[4*6] +
											m1Ptr[5*4] * m2Ptr[5*6];
								m2Ptr++;
							}
							m1Ptr++;
						}
						return;
					case 5:						// 6x5 * 6x6
						for ( i = 0; i < 5; i++ ) {
							m2Ptr = m2.ToFloatPtr();
							for ( j = 0; j < 6; j++ ) {
								*dstPtr++ = m1Ptr[0*5] * m2Ptr[0*6] +
											m1Ptr[1*5] * m2Ptr[1*6] +
											m1Ptr[2*5] * m2Ptr[2*6] +
											m1Ptr[3*5] * m2Ptr[3*6] +
											m1Ptr[4*5] * m2Ptr[4*6] +
											m1Ptr[5*5] * m2Ptr[5*6];
								m2Ptr++;
							}
							m1Ptr++;
						}
						return;
					case 6:						// 6x6 * 6x6
						for ( i = 0; i < 6; i++ ) {
							m2Ptr = m2.ToFloatPtr();
							for ( j = 0; j < 6; j++ ) {
								*dstPtr++ = m1Ptr[0*6] * m2Ptr[0*6] +
											m1Ptr[1*6] * m2Ptr[1*6] +
											m1Ptr[2*6] * m2Ptr[2*6] +
											m1Ptr[3*6] * m2Ptr[3*6] +
											m1Ptr[4*6] * m2Ptr[4*6] +
											m1Ptr[5*6] * m2Ptr[5*6];
								m2Ptr++;
							}
							m1Ptr++;
						}
						return;
				}
			}
			for ( i = 0; i < k; i++ ) {
				m2Ptr = m2.ToFloatPtr();
				for ( j = 0; j < l; j++ ) {
					*dstPtr++ = m1Ptr[0] * m2Ptr[0] + m1Ptr[k] * m2Ptr[l] + m1Ptr[2*k] * m2Ptr[2*l] +
									m1Ptr[3*k] * m2Ptr[3*l] + m1Ptr[4*k] * m2Ptr[4*l] + m1Ptr[5*k] * m2Ptr[5*l];
					m2Ptr++;
				}
				m1Ptr++;
			}
			break;
		default:
			for ( i = 0; i < k; i++ ) {
				for ( j = 0; j < l; j++ ) {
					m1Ptr = m1.ToFloatPtr() + i;
					m2Ptr = m2.ToFloatPtr() + j;
					sum = m1Ptr[0] * m2Ptr[0];
					for ( n = 1; n < m1.GetNumRows(); n++ ) {
						m1Ptr += k;
						m2Ptr += l;
						sum += m1Ptr[0] * m2Ptr[0];
					}
					*dstPtr++ = sum;
				}
			}
		break;
	}
}

/*
============
idSIMD_Xenon::MatX_LowerTriangularSolve

  solves x in Lx = b for the n * n sub-matrix of L
  if skip > 0 the first skip elements of x are assumed to be valid already
  L has to be a lower triangular matrix with (implicit) ones on the diagonal
  x == b is allowed
============
*/
void VPCALL idSIMD_Xenon::MatX_LowerTriangularSolve( const idMatX &L, float *x, const float *b, const int n, int skip ) {
#if 1

	int nc;
	const float *lptr;

	if ( skip >= n ) {
		return;
	}

	lptr = L.ToFloatPtr();
	nc = L.GetNumColumns();

	// unrolled cases for n < 8
	if ( n < 8 ) {
		#define NSKIP( n, s )	((n<<3)|(s&7))
		switch( NSKIP( n, skip ) ) {
			case NSKIP( 1, 0 ): x[0] = b[0];
				return;
			case NSKIP( 2, 0 ): x[0] = b[0];
			case NSKIP( 2, 1 ): x[1] = b[1] - lptr[1*nc+0] * x[0];
				return;
			case NSKIP( 3, 0 ): x[0] = b[0];
			case NSKIP( 3, 1 ): x[1] = b[1] - lptr[1*nc+0] * x[0];
			case NSKIP( 3, 2 ): x[2] = b[2] - lptr[2*nc+0] * x[0] - lptr[2*nc+1] * x[1];
				return;
			case NSKIP( 4, 0 ): x[0] = b[0];
			case NSKIP( 4, 1 ): x[1] = b[1] - lptr[1*nc+0] * x[0];
			case NSKIP( 4, 2 ): x[2] = b[2] - lptr[2*nc+0] * x[0] - lptr[2*nc+1] * x[1];
			case NSKIP( 4, 3 ): x[3] = b[3] - lptr[3*nc+0] * x[0] - lptr[3*nc+1] * x[1] - lptr[3*nc+2] * x[2];
				return;
			case NSKIP( 5, 0 ): x[0] = b[0];
			case NSKIP( 5, 1 ): x[1] = b[1] - lptr[1*nc+0] * x[0];
			case NSKIP( 5, 2 ): x[2] = b[2] - lptr[2*nc+0] * x[0] - lptr[2*nc+1] * x[1];
			case NSKIP( 5, 3 ): x[3] = b[3] - lptr[3*nc+0] * x[0] - lptr[3*nc+1] * x[1] - lptr[3*nc+2] * x[2];
			case NSKIP( 5, 4 ): x[4] = b[4] - lptr[4*nc+0] * x[0] - lptr[4*nc+1] * x[1] - lptr[4*nc+2] * x[2] - lptr[4*nc+3] * x[3];
				return;
			case NSKIP( 6, 0 ): x[0] = b[0];
			case NSKIP( 6, 1 ): x[1] = b[1] - lptr[1*nc+0] * x[0];
			case NSKIP( 6, 2 ): x[2] = b[2] - lptr[2*nc+0] * x[0] - lptr[2*nc+1] * x[1];
			case NSKIP( 6, 3 ): x[3] = b[3] - lptr[3*nc+0] * x[0] - lptr[3*nc+1] * x[1] - lptr[3*nc+2] * x[2];
			case NSKIP( 6, 4 ): x[4] = b[4] - lptr[4*nc+0] * x[0] - lptr[4*nc+1] * x[1] - lptr[4*nc+2] * x[2] - lptr[4*nc+3] * x[3];
			case NSKIP( 6, 5 ): x[5] = b[5] - lptr[5*nc+0] * x[0] - lptr[5*nc+1] * x[1] - lptr[5*nc+2] * x[2] - lptr[5*nc+3] * x[3] - lptr[5*nc+4] * x[4];
				return;
			case NSKIP( 7, 0 ): x[0] = b[0];
			case NSKIP( 7, 1 ): x[1] = b[1] - lptr[1*nc+0] * x[0];
			case NSKIP( 7, 2 ): x[2] = b[2] - lptr[2*nc+0] * x[0] - lptr[2*nc+1] * x[1];
			case NSKIP( 7, 3 ): x[3] = b[3] - lptr[3*nc+0] * x[0] - lptr[3*nc+1] * x[1] - lptr[3*nc+2] * x[2];
			case NSKIP( 7, 4 ): x[4] = b[4] - lptr[4*nc+0] * x[0] - lptr[4*nc+1] * x[1] - lptr[4*nc+2] * x[2] - lptr[4*nc+3] * x[3];
			case NSKIP( 7, 5 ): x[5] = b[5] - lptr[5*nc+0] * x[0] - lptr[5*nc+1] * x[1] - lptr[5*nc+2] * x[2] - lptr[5*nc+3] * x[3] - lptr[5*nc+4] * x[4];
			case NSKIP( 7, 6 ): x[6] = b[6] - lptr[6*nc+0] * x[0] - lptr[6*nc+1] * x[1] - lptr[6*nc+2] * x[2] - lptr[6*nc+3] * x[3] - lptr[6*nc+4] * x[4] - lptr[6*nc+5] * x[5];
				return;
		}
		return;
	}

	// process first 4 rows
	switch( skip ) {
		case 0: x[0] = b[0];
		case 1: x[1] = b[1] - lptr[1*nc+0] * x[0];
		case 2: x[2] = b[2] - lptr[2*nc+0] * x[0] - lptr[2*nc+1] * x[1];
		case 3: x[3] = b[3] - lptr[3*nc+0] * x[0] - lptr[3*nc+1] * x[1] - lptr[3*nc+2] * x[2];
				skip = 4;
	}

	lptr = L[skip];

	int i, j;
	register double s0, s1, s2, s3;

	for ( i = skip; i < n; i++ ) {
		s0 = lptr[0] * x[0];
		s1 = lptr[1] * x[1];
		s2 = lptr[2] * x[2];
		s3 = lptr[3] * x[3];
		for ( j = 4; j < i-7; j += 8 ) {
			s0 += lptr[j+0] * x[j+0];
			s1 += lptr[j+1] * x[j+1];
			s2 += lptr[j+2] * x[j+2];
			s3 += lptr[j+3] * x[j+3];
			s0 += lptr[j+4] * x[j+4];
			s1 += lptr[j+5] * x[j+5];
			s2 += lptr[j+6] * x[j+6];
			s3 += lptr[j+7] * x[j+7];
		}
		switch( i - j ) {
			NODEFAULT;
			case 7: s0 += lptr[j+6] * x[j+6];
			case 6: s1 += lptr[j+5] * x[j+5];
			case 5: s2 += lptr[j+4] * x[j+4];
			case 4: s3 += lptr[j+3] * x[j+3];
			case 3: s0 += lptr[j+2] * x[j+2];
			case 2: s1 += lptr[j+1] * x[j+1];
			case 1: s2 += lptr[j+0] * x[j+0];
			case 0: break;
		}
		double sum;
		sum = s3;
		sum += s2;
		sum += s1;
		sum += s0;
		sum -= b[i];
		x[i] = -sum;
		lptr += nc;
	}

#else

	int i, j;
	const float *lptr;
	double sum;

	for ( i = skip; i < n; i++ ) {
		sum = b[i];
		lptr = L[i];
		for ( j = 0; j < i; j++ ) {
			sum -= lptr[j] * x[j];
		}
		x[i] = sum;
	}

#endif
}

/*
============
idSIMD_Xenon::MatX_LowerTriangularSolveTranspose

  solves x in L'x = b for the n * n sub-matrix of L
  L has to be a lower triangular matrix with (implicit) ones on the diagonal
  x == b is allowed
============
*/
void VPCALL idSIMD_Xenon::MatX_LowerTriangularSolveTranspose( const idMatX &L, float *x, const float *b, const int n ) {
#if 1

	int nc;
	const float *lptr;

	lptr = L.ToFloatPtr();
	nc = L.GetNumColumns();

	// unrolled cases for n < 8
	if ( n < 8 ) {
		switch( n ) {
			case 0:
				return;
			case 1:
				x[0] = b[0];
				return;
			case 2:
				x[1] = b[1];
				x[0] = b[0] - lptr[1*nc+0] * x[1];
				return;
			case 3:
				x[2] = b[2];
				x[1] = b[1] - lptr[2*nc+1] * x[2];
				x[0] = b[0] - lptr[2*nc+0] * x[2] - lptr[1*nc+0] * x[1];
				return;
			case 4:
				x[3] = b[3];
				x[2] = b[2] - lptr[3*nc+2] * x[3];
				x[1] = b[1] - lptr[3*nc+1] * x[3] - lptr[2*nc+1] * x[2];
				x[0] = b[0] - lptr[3*nc+0] * x[3] - lptr[2*nc+0] * x[2] - lptr[1*nc+0] * x[1];
				return;
			case 5:
				x[4] = b[4];
				x[3] = b[3] - lptr[4*nc+3] * x[4];
				x[2] = b[2] - lptr[4*nc+2] * x[4] - lptr[3*nc+2] * x[3];
				x[1] = b[1] - lptr[4*nc+1] * x[4] - lptr[3*nc+1] * x[3] - lptr[2*nc+1] * x[2];
				x[0] = b[0] - lptr[4*nc+0] * x[4] - lptr[3*nc+0] * x[3] - lptr[2*nc+0] * x[2] - lptr[1*nc+0] * x[1];
				return;
			case 6:
				x[5] = b[5];
				x[4] = b[4] - lptr[5*nc+4] * x[5];
				x[3] = b[3] - lptr[5*nc+3] * x[5] - lptr[4*nc+3] * x[4];
				x[2] = b[2] - lptr[5*nc+2] * x[5] - lptr[4*nc+2] * x[4] - lptr[3*nc+2] * x[3];
				x[1] = b[1] - lptr[5*nc+1] * x[5] - lptr[4*nc+1] * x[4] - lptr[3*nc+1] * x[3] - lptr[2*nc+1] * x[2];
				x[0] = b[0] - lptr[5*nc+0] * x[5] - lptr[4*nc+0] * x[4] - lptr[3*nc+0] * x[3] - lptr[2*nc+0] * x[2] - lptr[1*nc+0] * x[1];
				return;
			case 7:
				x[6] = b[6];
				x[5] = b[5] - lptr[6*nc+5] * x[6];
				x[4] = b[4] - lptr[6*nc+4] * x[6] - lptr[5*nc+4] * x[5];
				x[3] = b[3] - lptr[6*nc+3] * x[6] - lptr[5*nc+3] * x[5] - lptr[4*nc+3] * x[4];
				x[2] = b[2] - lptr[6*nc+2] * x[6] - lptr[5*nc+2] * x[5] - lptr[4*nc+2] * x[4] - lptr[3*nc+2] * x[3];
				x[1] = b[1] - lptr[6*nc+1] * x[6] - lptr[5*nc+1] * x[5] - lptr[4*nc+1] * x[4] - lptr[3*nc+1] * x[3] - lptr[2*nc+1] * x[2];
				x[0] = b[0] - lptr[6*nc+0] * x[6] - lptr[5*nc+0] * x[5] - lptr[4*nc+0] * x[4] - lptr[3*nc+0] * x[3] - lptr[2*nc+0] * x[2] - lptr[1*nc+0] * x[1];
				return;
		}
		return;
	}

	int i, j;
	register double s0, s1, s2, s3;
	float *xptr;

	lptr = L.ToFloatPtr() + n * nc + n - 4;
	xptr = x + n;

	// process 4 rows at a time
	for ( i = n; i >= 4; i -= 4 ) {
		s0 = b[i-4];
		s1 = b[i-3];
		s2 = b[i-2];
		s3 = b[i-1];
		// process 4x4 blocks
		for ( j = 0; j < n-i; j += 4 ) {
			s0 -= lptr[(j+0)*nc+0] * xptr[j+0];
			s1 -= lptr[(j+0)*nc+1] * xptr[j+0];
			s2 -= lptr[(j+0)*nc+2] * xptr[j+0];
			s3 -= lptr[(j+0)*nc+3] * xptr[j+0];
			s0 -= lptr[(j+1)*nc+0] * xptr[j+1];
			s1 -= lptr[(j+1)*nc+1] * xptr[j+1];
			s2 -= lptr[(j+1)*nc+2] * xptr[j+1];
			s3 -= lptr[(j+1)*nc+3] * xptr[j+1];
			s0 -= lptr[(j+2)*nc+0] * xptr[j+2];
			s1 -= lptr[(j+2)*nc+1] * xptr[j+2];
			s2 -= lptr[(j+2)*nc+2] * xptr[j+2];
			s3 -= lptr[(j+2)*nc+3] * xptr[j+2];
			s0 -= lptr[(j+3)*nc+0] * xptr[j+3];
			s1 -= lptr[(j+3)*nc+1] * xptr[j+3];
			s2 -= lptr[(j+3)*nc+2] * xptr[j+3];
			s3 -= lptr[(j+3)*nc+3] * xptr[j+3];
		}
		// process left over of the 4 rows
		s0 -= lptr[0-1*nc] * s3;
		s1 -= lptr[1-1*nc] * s3;
		s2 -= lptr[2-1*nc] * s3;
		s0 -= lptr[0-2*nc] * s2;
		s1 -= lptr[1-2*nc] * s2;
		s0 -= lptr[0-3*nc] * s1;
		// store result
		xptr[-4] = s0;
		xptr[-3] = s1;
		xptr[-2] = s2;
		xptr[-1] = s3;
		// update pointers for next four rows
		lptr -= 4 + 4 * nc;
		xptr -= 4;
	}
	// process left over rows
	for ( i--; i >= 0; i-- ) {
		s0 = b[i];
		lptr = L[0] + i;
		for ( j = i + 1; j < n; j++ ) {
			s0 -= lptr[j*nc] * x[j];
		}
		x[i] = s0;
	}

#else

	int i, j, nc;
	const float *ptr;
	double sum;

	nc = L.GetNumColumns();
	for ( i = n - 1; i >= 0; i-- ) {
		sum = b[i];
		ptr = L[0] + i;
		for ( j = i + 1; j < n; j++ ) {
			sum -= ptr[j*nc] * x[j];
		}
		x[i] = sum;
	}

#endif
}

/*
============
idSIMD_Xenon::MatX_LDLTFactor

  in-place factorization LDL' of the n * n sub-matrix of mat
  the reciprocal of the diagonal elements are stored in invDiag
============
*/
bool VPCALL idSIMD_Xenon::MatX_LDLTFactor( idMatX &mat, idVecX &invDiag, const int n ) {
#if 1

	int i, j, k, nc;
	float *v, *diag, *mptr;
	double s0, s1, s2, s3, sum, d;

	v = (float *) _alloca16( n * sizeof( float ) );
	diag = (float *) _alloca16( n * sizeof( float ) );

	nc = mat.GetNumColumns();

	if ( n <= 0 ) {
		return true;
	}

	mptr = mat[0];

	sum = mptr[0];

	if ( sum == 0.0f ) {
		return false;
	}

	diag[0] = sum;
	invDiag[0] = d = 1.0f / sum;

	if ( n <= 1 ) {
		return true;
	}

	mptr = mat[0];
	for ( j = 1; j < n; j++ ) {
		mptr[j*nc+0] = ( mptr[j*nc+0] ) * d;
	}

	mptr = mat[1];

	v[0] = diag[0] * mptr[0]; s0 = v[0] * mptr[0];
	sum = mptr[1] - s0;

	if ( sum == 0.0f ) {
		return false;
	}

	mat[1][1] = sum;
	diag[1] = sum;
	invDiag[1] = d = 1.0f / sum;

	if ( n <= 2 ) {
		return true;
	}

	mptr = mat[0];
	for ( j = 2; j < n; j++ ) {
		mptr[j*nc+1] = ( mptr[j*nc+1] - v[0] * mptr[j*nc+0] ) * d;
	}

	mptr = mat[2];

	v[0] = diag[0] * mptr[0]; s0 = v[0] * mptr[0];
	v[1] = diag[1] * mptr[1]; s1 = v[1] * mptr[1];
	sum = mptr[2] - s0 - s1;

	if ( sum == 0.0f ) {
		return false;
	}

	mat[2][2] = sum;
	diag[2] = sum;
	invDiag[2] = d = 1.0f / sum;

	if ( n <= 3 ) {
		return true;
	}

	mptr = mat[0];
	for ( j = 3; j < n; j++ ) {
		mptr[j*nc+2] = ( mptr[j*nc+2] - v[0] * mptr[j*nc+0] - v[1] * mptr[j*nc+1] ) * d;
	}

	mptr = mat[3];

	v[0] = diag[0] * mptr[0]; s0 = v[0] * mptr[0];
	v[1] = diag[1] * mptr[1]; s1 = v[1] * mptr[1];
	v[2] = diag[2] * mptr[2]; s2 = v[2] * mptr[2];
	sum = mptr[3] - s0 - s1 - s2;

	if ( sum == 0.0f ) {
		return false;
	}

	mat[3][3] = sum;
	diag[3] = sum;
	invDiag[3] = d = 1.0f / sum;

	if ( n <= 4 ) {
		return true;
	}

	mptr = mat[0];
	for ( j = 4; j < n; j++ ) {
		mptr[j*nc+3] = ( mptr[j*nc+3] - v[0] * mptr[j*nc+0] - v[1] * mptr[j*nc+1] - v[2] * mptr[j*nc+2] ) * d;
	}

	for ( i = 4; i < n; i++ ) {

		mptr = mat[i];

		v[0] = diag[0] * mptr[0]; s0 = v[0] * mptr[0];
		v[1] = diag[1] * mptr[1]; s1 = v[1] * mptr[1];
		v[2] = diag[2] * mptr[2]; s2 = v[2] * mptr[2];
		v[3] = diag[3] * mptr[3]; s3 = v[3] * mptr[3];
		for ( k = 4; k < i-3; k += 4 ) {
			v[k+0] = diag[k+0] * mptr[k+0]; s0 += v[k+0] * mptr[k+0];
			v[k+1] = diag[k+1] * mptr[k+1]; s1 += v[k+1] * mptr[k+1];
			v[k+2] = diag[k+2] * mptr[k+2]; s2 += v[k+2] * mptr[k+2];
			v[k+3] = diag[k+3] * mptr[k+3]; s3 += v[k+3] * mptr[k+3];
		}
		switch( i - k ) {
			NODEFAULT;
			case 3: v[k+2] = diag[k+2] * mptr[k+2]; s0 += v[k+2] * mptr[k+2];
			case 2: v[k+1] = diag[k+1] * mptr[k+1]; s1 += v[k+1] * mptr[k+1];
			case 1: v[k+0] = diag[k+0] * mptr[k+0]; s2 += v[k+0] * mptr[k+0];
			case 0: break;
		}
		sum = s3;
		sum += s2;
		sum += s1;
		sum += s0;
		sum = mptr[i] - sum;

		if ( sum == 0.0f ) {
			return false;
		}

		mat[i][i] = sum;
		diag[i] = sum;
		invDiag[i] = d = 1.0f / sum;

		if ( i + 1 >= n ) {
			return true;
		}

		mptr = mat[i+1];
		for ( j = i+1; j < n; j++ ) {
			s0 = mptr[0] * v[0];
			s1 = mptr[1] * v[1];
			s2 = mptr[2] * v[2];
			s3 = mptr[3] * v[3];
			for ( k = 4; k < i-7; k += 8 ) {
				s0 += mptr[k+0] * v[k+0];
				s1 += mptr[k+1] * v[k+1];
				s2 += mptr[k+2] * v[k+2];
				s3 += mptr[k+3] * v[k+3];
				s0 += mptr[k+4] * v[k+4];
				s1 += mptr[k+5] * v[k+5];
				s2 += mptr[k+6] * v[k+6];
				s3 += mptr[k+7] * v[k+7];
			}
			switch( i - k ) {
				NODEFAULT;
				case 7: s0 += mptr[k+6] * v[k+6];
				case 6: s1 += mptr[k+5] * v[k+5];
				case 5: s2 += mptr[k+4] * v[k+4];
				case 4: s3 += mptr[k+3] * v[k+3];
				case 3: s0 += mptr[k+2] * v[k+2];
				case 2: s1 += mptr[k+1] * v[k+1];
				case 1: s2 += mptr[k+0] * v[k+0];
				case 0: break;
			}
			sum = s3;
			sum += s2;
			sum += s1;
			sum += s0;
			mptr[i] = ( mptr[i] - sum ) * d;
			mptr += nc;
		}
	}

	return true;

#else

	int i, j, k, nc;
	float *v, *ptr, *diagPtr;
	double d, sum;

	v = (float *) _alloca16( n * sizeof( float ) );
	nc = mat.GetNumColumns();

	for ( i = 0; i < n; i++ ) {

		ptr = mat[i];
		diagPtr = mat[0];
		sum = ptr[i];
		for ( j = 0; j < i; j++ ) {
			d = ptr[j];
		    v[j] = diagPtr[0] * d;
		    sum -= v[j] * d;
			diagPtr += nc + 1;
		}

		if ( sum == 0.0f ) {
			return false;
		}

		diagPtr[0] = sum;
		invDiag[i] = d = 1.0f / sum;

		if ( i + 1 >= n ) {
			continue;
		}

		ptr = mat[i+1];
		for ( j = i + 1; j < n; j++ ) {
			sum = ptr[i];
			for ( k = 0; k < i; k++ ) {
				sum -= ptr[k] * v[k];
			}
			ptr[i] = sum * d;
			ptr += nc;
		}
	}

	return true;

#endif
}

/*
============
idSIMD_Xenon::BlendJoints
============
*/
void VPCALL idSIMD_Xenon::BlendJoints( idJointQuat *joints, const idJointQuat *blendJoints, const float lerp, const int *index, const int numJoints ) {
	int i;
	if ( lerp <= 0.0f ) {
		return;
	}
	if ( lerp >= 1.0f ) {
		for ( i = 0; i < numJoints; i++ ) {
			int j = index[i];
			joints[j].t = blendJoints[j].t;
			joints[j].q = blendJoints[j].q;
		}
		return;
	}
	for ( i = 0; i < numJoints; i++ ) {
		int j = index[i];
		const idVec3 &jt = joints[j].t;
		const idVec3 &jb = blendJoints[j].t;
		idVec3 t( jt.x, jt.y, jt.z );
		idVec3 bt( jb.x, jb.y, jb.z );
		t += lerp * ( bt - t );
		joints[j].t.x = t.x;
		joints[j].t.y = t.y;
		joints[j].t.z = t.z;
		idQuat &jq = joints[j].q;
		const idQuat &bq = blendJoints[j].q;
		float omega, cosom, sinom, scale0, scale1;
		idQuat from( jq.x, jq.y, jq.z, jq.w );
		idQuat to( bq.x, bq.y, bq.z, bq.w );
		idQuat temp;
		if ( from == to ) {
			jq = to;
			continue;
		}
		cosom = from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w;
		if ( cosom < 0.0f ) {
			temp = -to;
			cosom = -cosom;
		} else {
			temp = to;
		}
		if ( ( 1.0f - cosom ) > 1e-6f ) {
			scale0 = 1.0f - cosom * cosom;
			sinom = idMath::InvSqrt( scale0 );
			omega = idMath::ATan16( scale0 * sinom, cosom );
			scale0 = idMath::Sin16( ( 1.0f - lerp ) * omega ) * sinom;
			scale1 = idMath::Sin16( lerp * omega ) * sinom;
		} else {
			scale0 = 1.0f - lerp;
			scale1 = lerp;
		}
		joints[j].q = ( scale0 * from ) + ( scale1 * temp );
	}
}

/*
============
idSIMD_Xenon::TransformVerts
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::TransformVerts( idDrawVert *verts, const int numVerts, const idJointMat *joints, const idVec4 *weights, const int *index, int numWeights ) {
	__asm {
		cmpwi	cr6, r5, 0
		blt	cr6, L4
		mtctr	r5
		li	r9, 4
		li	r10, 8
		li	r11, 16
		li	r5, 32
	L1:
		lvx128	vr8, r0, r7
		lwz	r3, 0(r8)
		add	r3, r3, r6
		lvx128	vr1, r0, r3
		lvx128	vr2, r11, r3
		lvx128	vr3, r5, r3
		lwz	r3, 4(r8)
		vmsum4fp128	vr4, vr8, vr1
		vmsum4fp128	vr5, vr8, vr2
		vmsum4fp128	vr6, vr8, vr3
		cmpwi	cr6, r3, 0
		addi	r7, r7, 16
		addi	r8, r8, 8
		bne	cr6, L3
	L2:
		lvx128	vr8, r0, r7
		lwz	r3, 0(r8)
		add	r3, r3, r6
		lvx128	vr1, r0, r3
		lvx128	vr2, r11, r3
		lvx128	vr3, r5, r3
		lwz	r3, 4(r8)
		vmsum4fp128	vr9, vr8, vr1
		vmsum4fp128	vr10, vr8, vr2
		vmsum4fp128	vr11, vr8, vr3
		vaddfp128	vr4, vr9, vr4
		vaddfp128	vr5, vr10, vr5
		vaddfp128	vr6, vr11, vr6
		cmpwi	cr6, r3, 0
		addi	r7, r7, 16
		addi	r8, r8, 8
		beq	cr6, L2
	L3:
		stvewx128	vr4, r0, r4
		stvewx128	vr5, r9, r4
		stvewx128	vr6, r10, r4
		addi	r4, r4, 64
		bdnz	L1
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::ConvertJointQuatsToJointMats
============
*/
void VPCALL idSIMD_Xenon::ConvertJointQuatsToJointMats( idJointMat *jointMats, const idJointQuat *jointQuats, const int numJoints ) {
	for ( int i = 0; i < numJoints; i++ ) {
		float *m = jointMats[i].ToFloatPtr();
		float x2, y2, z2;
		x2 = jointQuats[i].q.x * 2.0f;
		y2 = jointQuats[i].q.y * 2.0f;
		z2 = jointQuats[i].q.z * 2.0f;
		float xx = jointQuats[i].q.x * x2;
		float yy = jointQuats[i].q.y * y2;
		float zz = jointQuats[i].q.z * z2;
		float xy = jointQuats[i].q.x * y2;
		float xz = jointQuats[i].q.x * z2;
		float yz = jointQuats[i].q.y * z2;
		float wx = jointQuats[i].q.w * x2;
		float wy = jointQuats[i].q.w * y2;
		float wz = jointQuats[i].q.w * z2;
		m[0] = 1.0f - ( yy + zz );
		m[1] = xy + wz;
		m[2] = xz - wy;
		m[3] = jointQuats[i].t.x;
		m[4] = xy - wz;
		m[5] = 1.0f - ( xx + zz );
		m[6] = yz + wx;
		m[7] = jointQuats[i].t.y;
		m[8] = xz + wy;
		m[9] = yz - wx;
		m[10] = 1.0f - ( xx + yy );
		m[11] = jointQuats[i].t.z;
	}
}

/*
============
idSIMD_Xenon::ConvertJointMatsToJointQuats
============
*/
void VPCALL idSIMD_Xenon::ConvertJointMatsToJointQuats( idJointQuat *jointQuats, const idJointMat *jointMats, const int numJoints ) {
	int i;

	for ( i = 0; i < numJoints; i++ ) {
		jointQuats[i] = jointMats[i].ToJointQuat();
	}
}

/*
============
idSIMD_Xenon::TransformJoints
============
*/
void VPCALL idSIMD_Xenon::TransformJoints( idJointMat *jointMats, const int *parents, const int firstJoint, const int lastJoint ) {
	__declspec( align( 16 ) ) dword mask[4];

	mask[0] = 0;
	mask[1] = 0;
	mask[2] = 0;
	mask[3] = 0xffffffff;

	for ( int i = firstJoint; i <= lastJoint; i++ ) {
		const float *parent = jointMats[parents[i]].ToFloatPtr();
		float *joint = jointMats[i].ToFloatPtr();

		__vector4 j0 = __lvx( joint, 0 );
		__vector4 j1 = __lvx( joint + 4, 0 );
		__vector4 j2 = __lvx( joint + 8, 0 );
		__vector4 p0 = __lvx( parent, 0 );
		__vector4 p1 = __lvx( parent + 4, 0 );
		__vector4 p2 = __lvx( parent + 8, 0 );

		__vector4 r0 = __vmaddfp( j0, __vspltw( p0, 0 ), __vand( p0, __lvx( mask, 0 ) ) );
		__vector4 r1 = __vmaddfp( j0, __vspltw( p1, 0 ), __vand( p1, __lvx( mask, 0 ) ) );
		__vector4 r2 = __vmaddfp( j0, __vspltw( p2, 0 ), __vand( p2, __lvx( mask, 0 ) ) );
		r0 = __vmaddfp( j1, __vspltw( p0, 1 ), r0 );
		r1 = __vmaddfp( j1, __vspltw( p1, 1 ), r1 );
		r2 = __vmaddfp( j1, __vspltw( p2, 1 ), r2 );
		r0 = __vmaddfp( j2, __vspltw( p0, 2 ), r0 );
		r1 = __vmaddfp( j2, __vspltw( p1, 2 ), r1 );
		r2 = __vmaddfp( j2, __vspltw( p2, 2 ), r2 );

		__stvx( r0, joint, 0 );
		__stvx( r1, joint + 4, 0 );
		__stvx( r2, joint + 8, 0 );
	}
}

/*
============
idSIMD_Xenon::UntransformJoints
============
*/
void VPCALL idSIMD_Xenon::UntransformJoints( idJointMat *jointMats, const int *parents, const int firstJoint, const int lastJoint ) {
	int i;

	for( i = lastJoint; i >= firstJoint; i-- ) {
		assert( parents[i] < i );
		jointMats[i] /= jointMats[parents[i]];
	}
}

#if NEW_MESH_TRANSFORM
/*
============
idSIMD_Xenon::MultiplyJoints
============
*/
void VPCALL idSIMD_Xenon::MultiplyJoints( idJointMat * result, const idJointMat * joints1, const idJointMat * joints2, const int numJoints ) {
	int i;

	for ( i = 0; i < numJoints; i++ ) {
		idJointMat::Multiply( result[i], joints1[i], joints2[i] );
	}
}
#endif

#if NEW_MESH_TRANSFORM
/*
============
idBounds_AddPoint
============
*/
ID_INLINE void idBounds_AddPoint( idBounds &b, const idVec3 &v ) {
	float p = ( b[0].x + v.x ) * 0.5f;
	b[0].x = p - fabs( b[0].x - p );
	float q = ( b[0].y + v.y ) * 0.5f;
	b[0].y = q - fabs( b[0].y - q );
	float r = ( b[0].z + v.z ) * 0.5f;
	b[0].z = r - fabs( b[0].z - r );
	float s = ( b[1].x + v.x ) * 0.5f;
	b[1].x = s + fabs( b[1].x - s );
	float t = ( b[1].y + v.y ) * 0.5f;
	b[1].y = t + fabs( b[1].y - t );
	float u = ( b[1].z + v.z ) * 0.5f;
	b[1].z = u + fabs( b[1].z - u );
}
#endif

#if NEW_MESH_TRANSFORM
/*
============
idSIMD_Xenon::TransformVertsNew
============
*/
void VPCALL idSIMD_Xenon::TransformVertsNew( idDrawVert * verts, const int numVerts, idBounds &bounds, const idJointMat * joints, const idVec4 * base, const jointWeight_t * weights, int numWeights ) {
	int i, j;
	const byte * jointsPtr = (byte *)joints;

	bounds.Zero();
	for( j = 0, i = 0; i < numVerts; i++, j++ ) {
		idVec3 v;

		v = ( *(idJointMat *) ( jointsPtr + weights[j].jointMatOffset ) ) * base[j];
		while( weights[j].nextVertexOffset != JOINTWEIGHT_SIZE ) {
			j++;
			v += ( *(idJointMat *) ( jointsPtr + weights[j].jointMatOffset ) ) * base[j];
		}

		verts[i].xyz = v;

		idBounds_AddPoint( bounds, v );
	}
}
#endif

#if NEW_MESH_TRANSFORM
/*
============
idSIMD_Xenon::TransformVertsAndTangents
============
*/
void VPCALL idSIMD_Xenon::TransformVertsAndTangents( idDrawVert * verts, const int numVerts, idBounds &bounds, const idJointMat * joints, const idVec4 * base, const jointWeight_t * weights, const int numWeights ) {
	int i, j;
	const byte * jointsPtr = (byte *)joints;

	bounds.Zero();
	for( j = i = 0; i < numVerts; i++, j++ ) {
		idJointMat mat;

		idJointMat::Mul( mat, *(idJointMat *) ( jointsPtr + weights[j].jointMatOffset ), weights[j].weight );
		while( weights[j].nextVertexOffset != JOINTWEIGHT_SIZE ) {
			j++;
			idJointMat::Mad( mat, *(idJointMat *) ( jointsPtr + weights[j].jointMatOffset ), weights[j].weight );
		}

		verts[i].xyz = mat * base[i*4+0];
		verts[i].normal = mat * base[i*4+1];
		verts[i].tangents[0] = mat * base[i*4+2];
		verts[i].tangents[1] = mat * base[i*4+3];

		idBounds_AddPoint( bounds, verts[i].xyz );
	}
}
#endif

#if NEW_MESH_TRANSFORM
/*
============
idSIMD_Xenon::TransformVertsAndTangentsFast
============
*/
void VPCALL idSIMD_Xenon::TransformVertsAndTangentsFast( idDrawVert * verts, const int numVerts, idBounds &bounds, const idJointMat * joints, const idVec4 * base, const jointWeight_t * weights, const int numWeights ) {
	int i;
	const byte * jointsPtr = (byte *)joints;
	const byte * weightsPtr = (byte *)weights;

	bounds.Zero();
	for( i = 0; i < numVerts; i++ ) {
		const idJointMat &mat = *(idJointMat *) ( jointsPtr + ((jointWeight_t *)weightsPtr)->jointMatOffset );

		weightsPtr += ((jointWeight_t *)weightsPtr)->nextVertexOffset;

		verts[i].xyz = mat * base[i*4+0];
		verts[i].normal = mat * base[i*4+1];
		verts[i].tangents[0] = mat * base[i*4+2];
		verts[i].tangents[1] = mat * base[i*4+3];

		idBounds_AddPoint( bounds, verts[i].xyz );
	}
}
#endif

/*
============
idSIMD_Xenon::TracePointCull
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::TracePointCull( byte *cullBits, byte &totalOr, const float radius, const idPlane *planes, const idDrawVert *verts, const int numVerts ) {
	__asm {
		stfs	fr1, -16(r1)
		li	r10, 80
		li	r11, 96
		lvx128	vr1, r10, r3
		lvx128	vr7, r11, r3
		li	r3, 0
		cmpwi	cr6, r9, 0
		beq	cr6, L4
		mtctr	r9
		andi.	r11, r7, 15
		li	r11, 16
		li	r6, 32
		li	r10, 48
		beq	L1
		lvlx128	vr32, r0, r7
		lvlx128	vr33, r11, r7
		lvlx128	vr34, r6, r7
		lvlx128	vr35, r10, r7
		addi	r7, r7, 16
		lvrx128	vr38, r0, r7
		lvrx128	vr39, r11, r7
		lvrx128	vr40, r6, r7
		lvrx128	vr41, r10, r7
		vor128	vr32, vr32, vr38
		vor128	vr33, vr33, vr39
		vor128	vr34, vr34, vr40
		vor128	vr35, vr35, vr41
		b	L2
	L1:
		lvx128	vr32, r0, r7
		lvx128	vr33, r11, r7
		lvx128	vr34, r6, r7
		lvx128	vr35, r10, r7
	L2:
		li	r6, -16
		lvx128	vr9, r6, r1
	L3:
		lvx128	vr10, r0, r8
		vperm128	vr8, vr10, vr7, vr1
		li	r6, -48
		vmsum4fp128	vr10, vr32, vr8
		vmsum4fp128	vr11, vr33, vr8
		vmsum4fp128	vr12, vr34, vr8
		vmsum4fp128	vr13, vr35, vr8
		vaddfp128	vr3, vr10, vr9
		stvewx128	vr3, r6, r1
		addi	r6, r6, -16
		vaddfp128	vr4, vr11, vr9
		stvewx128	vr4, r6, r1
		addi	r6, r6, -16
		vaddfp128	vr5, vr12, vr9
		stvewx128	vr5, r6, r1
		addi	r6, r6, -16
		vaddfp128	vr6, vr13, vr9
		stvewx128	vr6, r6, r1
		addi	r6, r6, -16
		vsubfp128	vr3, vr10, vr9
		stvewx128	vr3, r6, r1
		addi	r6, r6, -16
		vsubfp128	vr4, vr11, vr9
		stvewx128	vr4, r6, r1
		addi	r6, r6, -16
		vsubfp128	vr5, vr12, vr9
		stvewx128	vr5, r6, r1
		addi	r6, r6, -16
		vsubfp128	vr6, vr13, vr9
		stvewx128	vr6, r6, r1
		addi	r8, r8, 64
		lwz	r6, -48(r1)
		rlwinm	r11, r6, 1, 31, 31
		lwz	r6, -64(r1)
		rlwinm	r6, r6, 2, 30, 30
		or	r11, r11, r6
		lwz	r6, -80(r1)
		rlwinm	r6, r6, 3, 29, 29
		or	r11, r11, r6
		lwz	r6, -96(r1)
		rlwinm	r6, r6, 4, 28, 28
		or	r11, r11, r6
		lwz	r6, -112(r1)
		rlwinm	r6, r6, 5, 27, 27
		or	r11, r11, r6
		lwz	r6, -128(r1)
		rlwinm	r6, r6, 6, 26, 26
		or	r11, r11, r6
		lwz	r6, -144(r1)
		rlwinm	r6, r6, 7, 25, 25
		or	r11, r11, r6
		lwz	r6, -160(r1)
		rlwinm	r6, r6, 8, 24, 24
		or	r11, r11, r6
		xori	r11, r11, 15
		stb	r11, 0(r4)
		or	r3, r3, r11
		addi	r4, r4, 1
		bdnz	L3
	L4:
		stb	r3, 0(r5)
		blr
	}
}

/*
============
idSIMD_Xenon::DecalPointCull
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::DecalPointCull( byte *cullBits, const idPlane *planes, const idDrawVert *verts, const int numVerts ) {
	__asm {
		cmpwi	cr6, r7, 0
		beq	cr6, L4
		mtctr	r7
		andi.	r11, r5, 15
		li	r7, 16
		li	r8, 32
		li	r9, 48
		li	r10, 64
		li	r11, 80
		beq	L1
		lvlx128	vr32, r0, r5
		lvlx128	vr33, r7, r5
		lvlx128	vr34, r8, r5
		lvlx128	vr35, r9, r5
		lvlx128	vr36, r10, r5
		lvlx128	vr37, r11, r5
		addi	r5, r5, 16
		lvrx128	vr38, r0, r5
		lvrx128	vr39, r7, r5
		lvrx128	vr40, r8, r5
		lvrx128	vr41, r9, r5
		lvrx128	vr42, r10, r5
		lvrx128	vr43, r11, r5
		vor128	vr32, vr32, vr38
		vor128	vr33, vr33, vr39
		vor128	vr34, vr34, vr40
		vor128	vr35, vr35, vr41
		vor128	vr36, vr36, vr42
		vor128	vr37, vr37, vr43
		b	L2
	L1:
		lvx128	vr32, r0, r5
		lvx128	vr33, r7, r5
		lvx128	vr34, r8, r5
		lvx128	vr35, r9, r5
		lvx128	vr36, r10, r5
		lvx128	vr37, r11, r5
	L2:
		li	r10, 80
		li	r11, 96
		lvx128	vr1, r10, r3
		lvx128	vr7, r11, r3
	L3:
		lvx128	vr10, r0, r6
		vperm128	vr6, vr10, vr7, vr1
		li	r9, -16
		vmsum4fp128	vr44, vr32, vr6
		vmsum4fp128	vr45, vr33, vr6
		vmsum4fp128	vr46, vr34, vr6
		vmsum4fp128	vr47, vr35, vr6
		vmsum4fp128	vr48, vr36, vr6
		vmsum4fp128	vr49, vr37, vr6
		stvewx128	vr44, r9, r1
		addi	r9, r9, -16
		stvewx128	vr45, r9, r1
		addi	r9, r9, -16
		stvewx128	vr46, r9, r1
		addi	r9, r9, -16
		stvewx128	vr47, r9, r1
		addi	r9, r9, -16
		stvewx128	vr48, r9, r1
		addi	r9, r9, -16
		stvewx128	vr49, r9, r1
		addi	r6, r6, 64
		lwz	r9, -16(r1)
		rlwinm	r11, r9, 1, 31, 31
		lwz	r9, -32(r1)
		rlwinm	r9, r9, 2, 30, 30
		or	r11, r11, r9
		lwz	r9, -48(r1)
		rlwinm	r9, r9, 3, 29, 29
		or	r11, r11, r9
		lwz	r9, -64(r1)
		rlwinm	r9, r9, 4, 28, 28
		or	r11, r11, r9
		lwz	r9, -80(r1)
		rlwinm	r9, r9, 5, 27, 27
		or	r11, r11, r9
		lwz	r9, -96(r1)
		rlwinm	r9, r9, 6, 26, 26
		or	r11, r11, r9
		xori	r11, r11, 63
		stb	r11, 0(r4)
		addi	r4, r4, 1
		bdnz	L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::OverlayPointCull
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::OverlayPointCull( byte *cullBits, idVec2 *texCoords, const idPlane *planes, const idDrawVert *verts, const int numVerts ) {
	__asm {
		cmpwi	cr6, r8, 0
		beq	cr6, L4
		li	r9, 16
		andi.	r11, r6, 15
		beq	L1
		lvlx128	vr32, r0, r6
		lvlx128	vr33, r9, r6
		addi	r6, r6, 16
		lvrx128	vr34, r0, r6
		lvrx128	vr35, r9, r6
		vor128	vr32, vr32, vr34
		vor128	vr33, vr33, vr35
		b	L2
	L1:
		lvx128	vr32, r0, r6
		lvx128	vr33, r9, r6
	L2:
		li	r10, 80
		li	r11, 96
		lvx128	vr1, r10, r3
		lvx128	vr7, r11, r3
		mtctr	r8
		li	r11, 4
		li	r3, -16
		li	r8, -32
	L3:
		lvx128	vr10, r0, r7
		vperm128	vr6, vr10, vr7, vr1
		vmsum4fp128	vr42, vr32, vr6
		vmsum4fp128	vr43, vr33, vr6
		stvewx128	vr42, r0, r5
		stvewx128	vr43, r11, r5
		vsubfp128	vr44, vr7, vr42
		vsubfp128	vr45, vr7, vr43
		stvewx128	vr44, r3, r1
		stvewx128	vr45, r8, r1
		addi	r5, r5, 8
		addi	r4, r4, 1
		addi	r7, r7, 64
		lwz	r9, -8(r5)
		rlwinm	r10, r9, 1, 31, 31
		lwz	r9, -4(r5)
		rlwinm	r9, r9, 2, 30, 30
		or	r10, r10, r9
		lwz	r9, -16(r1)
		rlwinm	r9, r9, 3, 29, 29
		or	r10, r10, r9
		lwz	r9, -32(r1)
		rlwinm	r9, r9, 4, 28, 28
		or	r10, r10, r9
		stb	r10, -1(r4)
		bdnz	L3
	L4:
		blr
	}
}

/*
============
idSIMD_Xenon::DeriveTriPlanes

	Derives a plane equation for each triangle.
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::DeriveTriPlanes( idPlane *planes, const idDrawVert *verts, const int numVerts, const int *indexes, const int numIndexes ) {
	__asm {
		cmpwi	cr6, r8, 0
		li	r10, 128
		li	r11, 144
		vsubfp128	vr0, vr0, vr0
		ble	cr6, L2
		lvx128	vr1, r10, r3
		lvx128	vr2, r11, r3
	L1:
		lwz	r9, 0(r7)
		lwz	r10, 4(r7)
		lwz	r11, 8(r7)
		addi	r7, r7, 12
		rlwinm	r9, r9, 6, 0, 25
		rlwinm	r10, r10, 6, 0, 25
		rlwinm	r11, r11, 6, 0, 25
		add	r9, r9, r5
		add	r10, r10, r5
		add	r11, r11, r5
		lvx128	vr3, r0, r9
		lvx128	vr33, r0, r10
		lvx128	vr34, r0, r11
		vsubfp128	vr5, vr33, vr3
		vsubfp128	vr6, vr34, vr3
		vperm128	vr32, vr6, vr6, vr1
		vperm128	vr33, vr5, vr5, vr2
		vperm128	vr34, vr6, vr6, vr2
		vperm128	vr35, vr5, vr5, vr1
		vmulfp128	vr5, vr32, vr33
		vmulfp128	vr6, vr34, vr35
		vsubfp128	vr5, vr5, vr6
		vmsum3fp128	vr6, vr5, vr5
		vrsqrtefp128	vr6, vr6
		addi	r8, r8, -3
		vspltw	vr6, vr6, 0
		vmulfp128	vr5, vr5, vr6
		vmsum3fp128	vr6, vr5, vr3
		stvx128	vr5, r0, r4
		vsubfp128	vr5, vr0, vr6
		cmpwi	cr6, r8, 0
		li	r9, 12
		stvewx128	vr5, r9, r4
		addi	r4, r4, 16
		bne	cr6, L1
	L2:
		blr
	}
}

/*
============
DeriveTangent

	Adds the triangle's normal and tangents to its three vertices and sets its plane.
============
*/
ID_INLINE void DeriveTangent( idPlane *plane, idDrawVert *a, idDrawVert *b, idDrawVert *c ) {
	__vector4 zero = __vzero();
	__declspec( align( 16 ) ) unsigned int signMask[4] = { 0x80000000, 0x80000000, 0x80000000, 0x80000000 };

	__vector4 aXyz, aSt, aNormal, aTangent0, aTangent1;
	LoadDrawVert( a, aXyz, aSt, aNormal, aTangent0, aTangent1 );
	__vector4 bXyz, bSt, bNormal, bTangent0, bTangent1;
	LoadDrawVert( b, bXyz, bSt, bNormal, bTangent0, bTangent1 );
	__vector4 cXyz, cSt, cNormal, cTangent0, cTangent1;
	LoadDrawVert( c, cXyz, cSt, cNormal, cTangent0, cTangent1 );

	__vector4 d0 = __vsubfp( bXyz, aXyz );
	__vector4 d1 = __vsubfp( cXyz, aXyz );
	__vector4 s0 = __vsubfp( bSt, aSt );
	__vector4 s1 = __vsubfp( cSt, aSt );

	__vector4 s0x = __vspltw( s0, 0 );
	__vector4 s0y = __vspltw( s0, 1 );
	__vector4 s1x = __vspltw( s1, 0 );
	__vector4 s1y = __vspltw( s1, 1 );

	// normal
	__vector4 n = __vmulfp( __vpermwi( d1, 0x63 ), __vpermwi( d0, 0x87 ) );
	n = __vnmsubfp( __vpermwi( d1, 0x87 ), __vpermwi( d0, 0x63 ), n );
	n = __vmulfp( n, VecRSqrt( __vmsum3fp( n, n ), zero ) );

	// area sign bit
	__vector4 area = __vnmsubfp( s0y, s1x, __vmulfp( s0x, s1y ) );
	__vector4 sign = __vand( area, __lvx( signMask, 0 ) );

	__vector4 dist = __vxor( __vmsum3fp( n, aXyz ), __lvx( signMask, 0 ) );
	XMStoreVector3( plane, n );
	__stvewx( dist, plane, 12 );

	// tangents
	__vector4 t0 = __vnmsubfp( s0y, d1, __vmulfp( d0, s1y ) );
	__vector4 t1 = __vnmsubfp( d0, s1x, __vmulfp( s0x, d1 ) );
	__vector4 l0 = __vmsum3fp( t0, t0 );
	__vector4 l1 = __vmsum3fp( t1, t1 );
	__vector4 r0 = VecRSqrt( l0, zero );
	__vector4 r1 = VecRSqrt( l1, zero );
	r0 = __vxor( r0, sign );
	r1 = __vxor( r1, sign );
	t0 = __vmulfp( t0, r0 );
	t1 = __vmulfp( t1, r1 );

	aNormal = __vaddfp( aNormal, n );
	aTangent0 = __vaddfp( aTangent0, t0 );
	aTangent1 = __vaddfp( aTangent1, t1 );
	bNormal = __vaddfp( bNormal, n );
	bTangent0 = __vaddfp( bTangent0, t0 );
	bTangent1 = __vaddfp( bTangent1, t1 );
	cNormal = __vaddfp( cNormal, n );
	cTangent0 = __vaddfp( cTangent0, t0 );
	cTangent1 = __vaddfp( cTangent1, t1 );

	StoreDrawVert( a, aNormal, aTangent0, aTangent1 );
	StoreDrawVert( b, bNormal, bTangent0, bTangent1 );
	StoreDrawVert( c, cNormal, cTangent0, cTangent1 );
}

/*
============
VecRSqrt

	Reciprocal square root estimate of each component, or zero when they are all zero.
============
*/
ID_INLINE __vector4 VecRSqrt( __vector4 v, __vector4 zero ) {
	__vector4 r;
	unsigned int cr;

	__vcmpeqfpR( v, zero, &cr );
	if ( cr & 0x80 ) {
		r = zero;
	} else {
		r = __vrsqrtefp( v );
	}
	return r;
}

/*
============
VecStore3
============
*/
ID_INLINE void VecStore3( __vector4 v, void *dst ) {
	__stvewx( __vspltw( v, 0 ), dst, 0 );
	__stvewx( __vspltw( v, 1 ), dst, 4 );
	__stvewx( __vspltw( v, 2 ), dst, 8 );
}

/*
============
LoadDrawVert

	A drawVert is 64 bytes and aligned: position and st, normal, and the two tangents.
	The names of these three functions are guesses. That a vertex is loaded as a whole and stored
	with all splats before the stores is what gives retail's code.
============
*/
ID_INLINE void LoadDrawVert( const idDrawVert *v, __vector4 &xyz, __vector4 &st, __vector4 &normal, __vector4 &tangent0, __vector4 &tangent1 ) {
	__vector4 v0 = __lvx( v, 0 );
	__vector4 v1 = __lvx( (byte *)v + 16, 0 );
	__vector4 v2 = __lvx( (byte *)v + 32, 0 );
	__vector4 v3 = __lvx( (byte *)v + 48, 0 );

	xyz = v0;
	st = __vsldoi( v0, v1, 12 );
	normal = __vsldoi( v1, v1, 4 );
	tangent0 = v2;
	tangent1 = __vsldoi( v2, v3, 12 );
}

/*
============
StoreDrawVert
============
*/
ID_INLINE void StoreDrawVert( idDrawVert *v, __vector4 normal, __vector4 tangent0, __vector4 tangent1 ) {
	__vector4 nx = __vspltw( normal, 0 );
	__vector4 ny = __vspltw( normal, 1 );
	__vector4 nz = __vspltw( normal, 2 );
	__vector4 t0x = __vspltw( tangent0, 0 );
	__vector4 t0y = __vspltw( tangent0, 1 );
	__vector4 t0z = __vspltw( tangent0, 2 );
	__vector4 t1x = __vspltw( tangent1, 0 );
	__vector4 t1y = __vspltw( tangent1, 1 );
	__vector4 t1z = __vspltw( tangent1, 2 );

	__stvewx( nx, &v->normal, 0 );
	__stvewx( ny, &v->normal, 4 );
	__stvewx( nz, &v->normal, 8 );
	__stvewx( t0x, &v->tangents[0], 0 );
	__stvewx( t0y, &v->tangents[0], 4 );
	__stvewx( t0z, &v->tangents[0], 8 );
	__stvewx( t1x, &v->tangents[1], 0 );
	__stvewx( t1y, &v->tangents[1], 4 );
	__stvewx( t1z, &v->tangents[1], 8 );
}

/*
============
idSIMD_Xenon::DeriveUnsmoothedTangents

	Derives the normal and orthogonal tangent vectors for the triangle vertices.
	For each vertex the normal and tangent vectors are derived from a single dominant triangle.
============
*/

/*
============
idSIMD_Xenon::CreateTextureSpaceLightVectors

	Calculates light vectors in texture space for the given triangle vertices.
	For each vertex the direction towards the light origin is projected onto texture space.
	The light vectors are only calculated for the vertices referenced by the indexes.
============
*/
void VPCALL idSIMD_Xenon::CreateTextureSpaceLightVectors( idVec3 *lightVectors, const idVec3 &lightOrigin, const idDrawVert *verts, const int numVerts, const int *indexes, const int numIndexes ) {

	bool *used = (bool *)_alloca16( numVerts * sizeof( used[0] ) );
	memset( used, 0, numVerts * sizeof( used[0] ) );

	for ( int i = numIndexes - 1; i >= 0; i-- ) {
		used[indexes[i]] = true;
	}

	for ( int i = 0; i < numVerts; i++ ) {
		if ( !used[i] ) {
			continue;
		}

		const idDrawVert *v = &verts[i];

		idVec3 lightDir = lightOrigin - v->xyz;

		lightVectors[i][0] = lightDir * v->tangents[0];
		lightVectors[i][1] = lightDir * v->tangents[1];
		lightVectors[i][2] = lightDir * v->normal;
	}
}

/*
============
idSIMD_Xenon::CreateSpecularTextureCoords

	Calculates specular texture coordinates for the given triangle vertices.
	For each vertex the normalized direction towards the light origin is added to the
	normalized direction towards the view origin and the result is projected onto texture space.
	The texture coordinates are only calculated for the vertices referenced by the indexes.
============
*/
void VPCALL idSIMD_Xenon::CreateSpecularTextureCoords( idVec4 *texCoords, const idVec3 &lightOrigin, const idVec3 &viewOrigin, const idDrawVert *verts, const int numVerts, const int *indexes, const int numIndexes ) {

	bool *used = (bool *)_alloca16( numVerts * sizeof( used[0] ) );
	memset( used, 0, numVerts * sizeof( used[0] ) );

	for ( int i = numIndexes - 1; i >= 0; i-- ) {
		used[indexes[i]] = true;
	}

	for ( int i = 0; i < numVerts; i++ ) {
		if ( !used[i] ) {
			continue;
		}

		const idDrawVert *v = &verts[i];

		idVec3 lightDir = lightOrigin - v->xyz;
		idVec3 viewDir = viewOrigin - v->xyz;

		float ilength;

		ilength = idMath::RSqrt( lightDir * lightDir );
		lightDir[0] *= ilength;
		lightDir[1] *= ilength;
		lightDir[2] *= ilength;

		ilength = idMath::RSqrt( viewDir * viewDir );
		viewDir[0] *= ilength;
		viewDir[1] *= ilength;
		viewDir[2] *= ilength;

		lightDir += viewDir;

		texCoords[i][0] = lightDir * v->tangents[0];
		texCoords[i][1] = lightDir * v->tangents[1];
		texCoords[i][2] = lightDir * v->normal;
		texCoords[i][3] = 1.0f;
	}
}

/*
============
idSIMD_Xenon::DeriveTangents

	Derives the normal and orthogonal tangent vectors for the triangle vertices.
	For each vertex the normal and tangent vectors are derived from all triangles
	using the vertex which results in smooth tangents across the mesh.
	In the process the triangle planes are calculated as well.
============
*/
void VPCALL idSIMD_Xenon::DeriveTangents( idPlane *planes, idDrawVert *verts, const int numVerts, const int *indexes, const int numIndexes ) {
	int i;
	__vector4 zero = __vzero();

	for ( i = 0; i < numVerts; i++ ) {
		__stvewx( zero, verts[i].normal.ToFloatPtr(), 0 );
		__stvewx( zero, verts[i].normal.ToFloatPtr(), 4 );
		__stvewx( zero, verts[i].normal.ToFloatPtr(), 8 );
		__stvewx( zero, verts[i].tangents[0].ToFloatPtr(), 0 );
		__stvewx( zero, verts[i].tangents[0].ToFloatPtr(), 4 );
		__stvewx( zero, verts[i].tangents[0].ToFloatPtr(), 8 );
		__stvewx( zero, verts[i].tangents[1].ToFloatPtr(), 0 );
		__stvewx( zero, verts[i].tangents[1].ToFloatPtr(), 4 );
		__stvewx( zero, verts[i].tangents[1].ToFloatPtr(), 8 );
	}

	if ( numIndexes > 9 ) {
		for ( i = 0; i < 9; i += 3 ) {
			int i0 = indexes[i+0];
			int i1 = indexes[i+1];
			int i2 = indexes[i+2];
			__dcbt( 0, &verts[i0] );
			__dcbt( 0, &verts[i1] );
			__dcbt( 0, &verts[i2] );
		}
		idPlane *plane = planes;
		for ( i = 0; i < numIndexes - 9; i += 3 ) {
			// the indexes, a cache line ahead
			if ( ( (unsigned int)&indexes[i+12] & 127 ) == 0 ) {
				__dcbt( 0, &indexes[i+12] );
			}
			if ( ( (unsigned int)&indexes[i+13] & 127 ) == 0 ) {
				__dcbt( 0, &indexes[i+13] );
			}
			if ( ( (unsigned int)&indexes[i+14] & 127 ) == 0 ) {
				__dcbt( 0, &indexes[i+14] );
			}
			__dcbt( 0, &verts[indexes[i+9]] );
			__dcbt( 0, &verts[indexes[i+10]] );
			__dcbt( 0, &verts[indexes[i+11]] );
			int i0 = indexes[i+0];
			int i1 = indexes[i+1];
			int i2 = indexes[i+2];
			DeriveTangent( plane, &verts[i0], &verts[i1], &verts[i2] );
			plane++;
		}
		for ( i = numIndexes - 9; i < numIndexes; i += 3 ) {
			int i0 = indexes[i+0];
			int i1 = indexes[i+1];
			int i2 = indexes[i+2];
			DeriveTangent( plane, &verts[i0], &verts[i1], &verts[i2] );
			plane++;
		}
	} else {
		for ( i = 0; i < numIndexes; i += 3 ) {
			int i0 = indexes[i+0];
			int i1 = indexes[i+1];
			int i2 = indexes[i+2];
			__dcbt( 0, &verts[i0] );
			__dcbt( 0, &verts[i1] );
			__dcbt( 0, &verts[i2] );
		}
		idPlane *plane = planes;
		for ( i = 0; i < numIndexes; i += 3 ) {
			int i0 = indexes[i+0];
			int i1 = indexes[i+1];
			int i2 = indexes[i+2];
			DeriveTangent( plane, &verts[i0], &verts[i1], &verts[i2] );
			plane++;
		}
	}
}

/*
============
idSIMD_Xenon::CreateShadowCache
============
*/
int VPCALL idSIMD_Xenon::CreateShadowCache( idVec4 *vertexCache, int *vertRemap, const idVec3 &lightOrigin, const idDrawVert *verts, const int numVerts ) {
	int outVerts = 0;

	for ( int i = 0; i < numVerts; i++ ) {
		if ( vertRemap[i] ) {
			continue;
		}
		const float *v = verts[i].xyz.ToFloatPtr();
		vertexCache[outVerts+0][0] = v[0];
		vertexCache[outVerts+0][1] = v[1];
		vertexCache[outVerts+0][2] = v[2];
		vertexCache[outVerts+0][3] = 1.0f;

		// R_SetupProjection() builds the projection matrix with a slight crunch
		// for depth, which keeps this w=0 division from rasterizing right at the
		// wrap around point and causing depth fighting with the rear caps
		vertexCache[outVerts+1][0] = v[0] - lightOrigin[0];
		vertexCache[outVerts+1][1] = v[1] - lightOrigin[1];
		vertexCache[outVerts+1][2] = v[2] - lightOrigin[2];
		vertexCache[outVerts+1][3] = 0.0f;
		vertRemap[i] = outVerts;
		outVerts += 2;
	}
	return outVerts;
}

/*
============
idSIMD_Xenon::MinMax
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::MinMax( idVec3 &min, idVec3 &max, const idDrawVert *src, const int *indexes, const int count ) {
	__asm {
		li	r11, 112
		lvx128	vr1, r11, r3
		vspltw128	vr2, vr1, 1
		vspltw128	vr1, vr1, 0
		cmpwi	cr6, r8, 0
		beq	cr6, L2
		mtctr	r8
	L1:
		lwz	r11, 0(r7)
		rlwinm	r10, r11, 6, 0, 25
		lvx128	vr3, r10, r6
		addi	r7, r7, 4
		vmaxfp128	vr2, vr2, vr3
		vminfp128	vr1, vr1, vr3
		bdnz	L1
	L2:
		li	r8, 4
		li	r9, 8
		vspltw	vr3, vr1, 1
		vspltw	vr4, vr2, 1
		vspltw	vr5, vr1, 2
		vspltw	vr6, vr2, 2
		vspltw	vr1, vr1, 0
		vspltw	vr2, vr2, 0
		stvewx128	vr1, r0, r4
		stvewx128	vr2, r0, r5
		stvewx128	vr3, r8, r4
		stvewx128	vr4, r8, r5
		stvewx128	vr5, r9, r4
		stvewx128	vr6, r9, r5
		blr
	}
}

/*
============
idSIMD_Xenon::CreateVertexProgramShadowCache
============
*/
__declspec( naked ) int VPCALL idSIMD_Xenon::CreateVertexProgramShadowCache( idVec4 *vertexCache, const idDrawVert *verts, const int numVerts ) {
	__asm {
		lis	r10, 0x3f80
		li	r9, 16
		li	r7, 0
		add	r3, r6, r6
		cmpwi	cr6, r6, 9
		blt	cr6, L2
		addi	r8, r6, -8
		mtctr	r8
	L1:
		lvx128	vr3, r0, r5
		addi	r5, r5, 64
		stvx128	vr3, r0, r4
		stvx128	vr3, r9, r4
		stw	r10, 12(r4)
		stw	r7, 28(r4)
		addi	r4, r4, 32
		bdnz	L1
		li	r6, 8
	L2:
		cmpwi	cr6, r6, 0
		beq	cr6, L4
		mtctr	r6
	L3:
		lvx128	vr3, r0, r5
		addi	r5, r5, 64
		stvx128	vr3, r0, r4
		stvx128	vr3, r9, r4
		stw	r10, 12(r4)
		stw	r7, 28(r4)
		addi	r4, r4, 32
		bdnz	L3
	L4:
		blr
	}
}

#if SIMD_SHADOW
/*
============
idSIMD_Xenon::ShadowVolume_CountFacing
============
*/
int VPCALL idSIMD_Xenon::ShadowVolume_CountFacing( const byte * facing, const int numFaces ) {
	int i, n;

	n = 0;
	for ( i = 0; i < numFaces; i++ ) {
		n += facing[i];
	}
	return n;
}
#endif

#if SIMD_SHADOW
/*
============
idSIMD_Xenon::ShadowVolume_CountFacingCull
============
*/
int VPCALL idSIMD_Xenon::ShadowVolume_CountFacingCull( byte * facing, const int numFaces, const int * indexes, const byte * cull ) {
	int i, n;

	n = 0;
	for ( i = 0; i < numFaces; i++ ) {
		if ( !facing[i] ) {
			int	i1 = indexes[0];
			int	i2 = indexes[1];
			int	i3 = indexes[2];
			if ( cull[i1] & cull[i2] & cull[i3] ) {
				facing[i] = 1;
				n++;
			}
		} else {
			n++;
		}
		indexes += 3;
	}
	return n;
}
#endif

#if SIMD_SHADOW
/*
============
idSIMD_Xenon::ShadowVolume_CreateSilTriangles
============
*/
int VPCALL idSIMD_Xenon::ShadowVolume_CreateSilTriangles( int * shadowIndexes, const byte * facing, const silEdge_s * silEdges, const int numSilEdges ) {
	int i;
	const silEdge_t * sil;
	int * si;

	si = shadowIndexes;
	for ( sil = ( silEdge_t * )silEdges, i = numSilEdges; i > 0; i--, sil++ ) {

		int f1 = facing[sil->p1];
		int f2 = facing[sil->p2];

		if ( !( f1 ^ f2 ) ) {
			continue;
		}

		int v1 = sil->v1 << 1;
		int v2 = sil->v2 << 1;

		// set the two triangle winding orders based on facing
		// without using a poorly-predictable branch

		si[0] = v1;
		si[1] = v2 ^ f1;
		si[2] = v2 ^ f2;
		si[3] = v1 ^ f2;
		si[4] = v1 ^ f1;
		si[5] = v2 ^ 1;

		si += 6;
	}
	return si - shadowIndexes;
}
#endif

#if SIMD_SHADOW
/*
============
idSIMD_Xenon::ShadowVolume_CreateCapTriangles
============
*/
int VPCALL idSIMD_Xenon::ShadowVolume_CreateCapTriangles( int * shadowIndexes, const byte * facing, const int * indexes, const int numIndexes ) {
	int i, j;
	int * si;

	si = shadowIndexes;
	for ( i = 0, j = 0; i < numIndexes; i += 3, j++ ) {
		if ( facing[j] ) {
			continue;
		}

		int i0 = indexes[i+0] << 1;
		si[2] = i0;
		si[3] = i0 ^ 1;
		int i1 = indexes[i+1] << 1;
		si[1] = i1;
		si[4] = i1 ^ 1;
		int i2 = indexes[i+2] << 1;
		si[0] = i2;
		si[5] = i2 ^ 1;

		si += 6;
	}
	return si - shadowIndexes;
}
#endif

/*
============
idSIMD_Xenon::UpSamplePCMTo44kHz

  Duplicate samples for 44kHz output.
============
*/
__declspec( naked ) void idSIMD_Xenon::UpSamplePCMTo44kHz( float *dest, const short *src, const int numSamples, const int kHz, const int numChannels ) {
	__asm {
		cmplwi	cr6, r6, 0
		mtctr	r6
		beq	cr6, L4
		cmplwi	cr6, r7, 0x5622
		li	r11, 0
		beq	cr6, L10
		cmplwi	cr6, r7, 0xac44
		beq	cr6, L20
		cmplwi	cr6, r7, 0x2b11
		bne	cr6, end
		cmpwi	cr6, r8, 1
		li	r11, 16
		li	r7, 32
		li	r10, 48
		beq	cr6, L5
		rlwinm.	r9, r6, 29, 3, 31
		beq	L2
		mtctr	r9
		li	r9, 160
		lvx128	vr4, r9, r3
		addi	r9, r9, 16
		lvx128	vr5, r9, r3
	L1:
		lvx128	vr1, r0, r5
		vupkhsh	vr2, vr1
		vupklsh	vr3, vr1
		addi	r5, r5, 16
		vcfsx	vr2, vr2, 0
		vcfsx	vr3, vr3, 0
		vperm128	vr32, vr2, vr2, vr4
		vperm128	vr33, vr2, vr2, vr5
		vperm128	vr34, vr3, vr3, vr4
		vperm128	vr35, vr3, vr3, vr5
		stvx128	vr32, r0, r4
		stvx128	vr32, r11, r4
		stvx128	vr33, r7, r4
		stvx128	vr33, r10, r4
		addi	r4, r4, 64
		stvx128	vr34, r0, r4
		stvx128	vr34, r11, r4
		stvx128	vr35, r7, r4
		stvx128	vr35, r10, r4
		addi	r4, r4, 64
		bdnz	L1
	L2:
		andi.	r6, r6, 7
		beq	L9
		addi	r4, r4, -32
		rlwinm.	r9, r6, 31, 1, 31
		andi.	r6, r6, 1
		add	r9, r9, r6
		mtctr	r9
	L3:
		lhz	r10, 0(r5)
		extsh	r10, r10
		std	r10, -8(r1)
		lhz	r10, 2(r5)
		extsh	r10, r10
		std	r10, -16(r1)
		addi	r4, r4, 32
		addi	r5, r5, 4
		lfd	fr2, -8(r1)
		fcfid	fr3, fr2
		lfd	fr4, -16(r1)
		fcfid	fr5, fr4
		stfs	fr3, 0(r4)
		stfs	fr5, 4(r4)
		stfs	fr3, 8(r4)
		stfs	fr5, 12(r4)
		stfs	fr3, 16(r4)
		stfs	fr5, 20(r4)
		stfs	fr3, 24(r4)
		stfs	fr5, 28(r4)
		bdnz	L3
	L4:
		blr
	L5:
		rlwinm.	r9, r6, 29, 3, 31
		beq	L7
		mtctr	r9
	L6:
		lvx128	vr1, r0, r5
		vupkhsh	vr2, vr1
		vupklsh	vr3, vr1
		addi	r5, r5, 16
		vcfsx	vr2, vr2, 0
		vcfsx	vr3, vr3, 0
		vspltw128	vr32, vr2, 0
		vspltw128	vr33, vr2, 1
		vspltw128	vr34, vr2, 2
		vspltw128	vr35, vr2, 3
		vspltw128	vr36, vr3, 0
		vspltw128	vr37, vr3, 1
		vspltw128	vr38, vr3, 2
		vspltw128	vr39, vr3, 3
		stvx128	vr32, r0, r4
		stvx128	vr33, r11, r4
		stvx128	vr34, r7, r4
		stvx128	vr35, r10, r4
		addi	r4, r4, 64
		stvx128	vr36, r0, r4
		stvx128	vr37, r11, r4
		stvx128	vr38, r7, r4
		stvx128	vr39, r10, r4
		addi	r4, r4, 64
		bdnz	L6
	L7:
		andi.	r6, r6, 7
		beq	L9
		mtctr	r6
		addi	r4, r4, -16
	L8:
		lhz	r10, 0(r5)
		extsh	r10, r10
		std	r10, -8(r1)
		addi	r4, r4, 16
		addi	r5, r5, 2
		lfd	fr2, -8(r1)
		fcfid	fr3, fr2
		stfs	fr3, 0(r4)
		stfs	fr3, 4(r4)
		stfs	fr3, 8(r4)
		stfs	fr3, 12(r4)
		bdnz	L8
	L9:
		blr
	L10:
		cmpwi	cr6, r8, 1
		beq	cr6, L15
		li	r11, 160
		lvx128	vr1, r11, r3
		addi	r11, r11, 16
		lvx128	vr2, r11, r3
		li	r10, 0
		li	r11, 16
		li	r7, 32
		li	r3, 48
		rlwinm.	r9, r6, 29, 3, 31
		beq	L12
		mtctr	r9
	L11:
		lvx128	vr3, r10, r5
		addi	r5, r5, 16
		vupkhsh	vr4, vr3
		vupklsh	vr5, vr3
		vcfsx	vr6, vr4, 0
		vcfsx	vr7, vr5, 0
		vperm128	vr32, vr6, vr6, vr1
		vperm128	vr33, vr6, vr6, vr2
		vperm128	vr34, vr7, vr7, vr1
		vperm128	vr35, vr7, vr7, vr2
		stvx128	vr32, r10, r4
		stvx128	vr33, r11, r4
		stvx128	vr34, r7, r4
		stvx128	vr35, r3, r4
		addi	r4, r4, 64
		bdnz	L11
	L12:
		andi.	r6, r6, 7
		beq	L14
		addi	r6, r6, 1
		rlwinm.	r9, r6, 31, 1, 31
		mtctr	r9
	L13:
		lhz	r10, 0(r5)
		extsh	r10, r10
		std	r10, -8(r1)
		lhz	r10, 2(r5)
		extsh	r10, r10
		std	r10, -16(r1)
		addi	r5, r5, 4
		lfd	fr2, -8(r1)
		fcfid	fr3, fr2
		lfd	fr4, -16(r1)
		fcfid	fr5, fr4
		stfs	fr3, 0(r4)
		stfs	fr5, 4(r4)
		stfs	fr3, 8(r4)
		stfs	fr5, 12(r4)
		addi	r4, r4, 16
		bdnz	L13
	L14:
		blr
	L15:
		li	r11, 192
		lvx128	vr1, r11, r3
		addi	r11, r11, 16
		lvx128	vr2, r11, r3
		li	r10, 0
		li	r11, 16
		li	r7, 32
		li	r3, 48
		rlwinm.	r9, r6, 29, 3, 31
		beq	L17
		mtctr	r9
	L16:
		lvx128	vr3, r10, r5
		addi	r5, r5, 16
		vupkhsh	vr4, vr3
		vupklsh	vr5, vr3
		vcfsx	vr6, vr4, 0
		vcfsx	vr7, vr5, 0
		vperm128	vr32, vr6, vr6, vr1
		vperm128	vr33, vr6, vr6, vr2
		vperm128	vr34, vr7, vr7, vr1
		vperm128	vr35, vr7, vr7, vr2
		stvx128	vr32, r10, r4
		stvx128	vr33, r11, r4
		stvx128	vr34, r7, r4
		stvx128	vr35, r3, r4
		addi	r4, r4, 64
		bdnz	L16
	L17:
		andi.	r6, r6, 7
		beq	L19
		mtctr	r6
	L18:
		lhz	r10, 0(r5)
		extsh	r10, r10
		std	r10, -8(r1)
		addi	r5, r5, 1
		lfd	fr2, -8(r1)
		fcfid	fr3, fr2
		stfs	fr3, 0(r4)
		stfs	fr3, 4(r4)
		addi	r4, r4, 8
		bdnz	L18
	L19:
		blr
	L20:
		li	r10, 0
		li	r11, 16
		rlwinm.	r9, r6, 29, 3, 31
		beq	L22
		mtctr	r9
	L21:
		lvx128	vr3, r10, r5
		addi	r5, r5, 16
		vupkhsh	vr4, vr3
		vupklsh	vr5, vr3
		vcfsx	vr6, vr4, 0
		vcfsx	vr7, vr5, 0
		stvx128	vr6, r10, r4
		stvx128	vr7, r11, r4
		addi	r4, r4, 32
		bdnz	L21
	L22:
		andi.	r6, r6, 7
		beq	L24
		mtctr	r6
	L23:
		lhz	r10, 0(r5)
		extsh	r10, r10
		std	r10, -8(r1)
		addi	r5, r5, 2
		lfd	fr2, -8(r1)
		fcfid	fr3, fr2
		stfs	fr3, 0(r4)
		addi	r4, r4, 4
		bdnz	L23
	L24:
		blr
	end:
	}
}

/*
============
idSIMD_Xenon::UpSampleOGGTo44kHz

  Duplicate samples for 44kHz output.
============
*/
void idSIMD_Xenon::UpSampleOGGTo44kHz( float *dest, const float * const *ogg, const int numSamples, const int kHz, const int numChannels ) {
	if ( kHz == 11025 ) {
		if ( numChannels == 1 ) {
			for ( int i = 0; i < numSamples; i++ ) {
				dest[i*4+0] = dest[i*4+1] = dest[i*4+2] = dest[i*4+3] = ogg[0][i] * 32768.0f;
			}
		} else {
			for ( int i = 0; i < numSamples >> 1; i++ ) {
				dest[i*8+0] = dest[i*8+2] = dest[i*8+4] = dest[i*8+6] = ogg[0][i] * 32768.0f;
				dest[i*8+1] = dest[i*8+3] = dest[i*8+5] = dest[i*8+7] = ogg[1][i] * 32768.0f;
			}
		}
	} else if ( kHz == 22050 ) {
		if ( numChannels == 1 ) {
			for ( int i = 0; i < numSamples; i++ ) {
				dest[i*2+0] = dest[i*2+1] = ogg[0][i] * 32768.0f;
			}
		} else {
			for ( int i = 0; i < numSamples >> 1; i++ ) {
				dest[i*4+0] = dest[i*4+2] = ogg[0][i] * 32768.0f;
				dest[i*4+1] = dest[i*4+3] = ogg[1][i] * 32768.0f;
			}
		}
	} else if ( kHz == 44100 ) {
		if ( numChannels == 1 ) {
			for ( int i = 0; i < numSamples; i++ ) {
				dest[i*1+0] = ogg[0][i] * 32768.0f;
			}
		} else {
			for ( int i = 0; i < numSamples >> 1; i++ ) {
				dest[i*2+0] = ogg[0][i] * 32768.0f;
				dest[i*2+1] = ogg[1][i] * 32768.0f;
			}
		}
	} else {
		assert( 0 );
	}
}

/*
============
idSIMD_Xenon::MixSoundTwoSpeakerMono
============
*/
void VPCALL idSIMD_Xenon::MixSoundTwoSpeakerMono( float *mixBuffer, const float *samples, const int numSamples, const float lastV[2], const float currentV[2] ) {
	float sL = lastV[0];
	float sR = lastV[1];
	float incL = ( currentV[0] - lastV[0] ) / MIXBUFFER_SAMPLES;
	float incR = ( currentV[1] - lastV[1] ) / MIXBUFFER_SAMPLES;

	assert( numSamples == MIXBUFFER_SAMPLES );

	for( int j = 0; j < MIXBUFFER_SAMPLES; j++ ) {
		mixBuffer[j*2+0] += samples[j] * sL;
		mixBuffer[j*2+1] += samples[j] * sR;
		sL += incL;
		sR += incR;
	}
}

/*
============
idSIMD_Xenon::MixSoundTwoSpeakerStereo
============
*/
void VPCALL idSIMD_Xenon::MixSoundTwoSpeakerStereo( float *mixBuffer, const float *samples, const int numSamples, const float lastV[2], const float currentV[2] ) {
	float sL = lastV[0];
	float sR = lastV[1];
	float incL = ( currentV[0] - lastV[0] ) / MIXBUFFER_SAMPLES;
	float incR = ( currentV[1] - lastV[1] ) / MIXBUFFER_SAMPLES;

	assert( numSamples == MIXBUFFER_SAMPLES );

	for( int j = 0; j < MIXBUFFER_SAMPLES; j++ ) {
		mixBuffer[j*2+0] += samples[j*2+0] * sL;
		mixBuffer[j*2+1] += samples[j*2+1] * sR;
		sL += incL;
		sR += incR;
	}
}

/*
============
idSIMD_Xenon::MixSoundSixSpeakerMono
============
*/
void VPCALL idSIMD_Xenon::MixSoundSixSpeakerMono( float *mixBuffer, const float *samples, const int numSamples, const float lastV[6], const float currentV[6] ) {
	float sL0 = lastV[0];
	float sL1 = lastV[1];
	float sL2 = lastV[2];
	float sL3 = lastV[3];
	float sL4 = lastV[4];
	float sL5 = lastV[5];

	float incL0 = ( currentV[0] - lastV[0] ) / MIXBUFFER_SAMPLES;
	float incL1 = ( currentV[1] - lastV[1] ) / MIXBUFFER_SAMPLES;
	float incL2 = ( currentV[2] - lastV[2] ) / MIXBUFFER_SAMPLES;
	float incL3 = ( currentV[3] - lastV[3] ) / MIXBUFFER_SAMPLES;
	float incL4 = ( currentV[4] - lastV[4] ) / MIXBUFFER_SAMPLES;
	float incL5 = ( currentV[5] - lastV[5] ) / MIXBUFFER_SAMPLES;

	assert( numSamples == MIXBUFFER_SAMPLES );

	for( int i = 0; i < MIXBUFFER_SAMPLES; i++ ) {
		mixBuffer[i*6+0] += samples[i] * sL0;
		mixBuffer[i*6+1] += samples[i] * sL1;
		mixBuffer[i*6+2] += samples[i] * sL2;
		mixBuffer[i*6+3] += samples[i] * sL3;
		mixBuffer[i*6+4] += samples[i] * sL4;
		mixBuffer[i*6+5] += samples[i] * sL5;
		sL0 += incL0;
		sL1 += incL1;
		sL2 += incL2;
		sL3 += incL3;
		sL4 += incL4;
		sL5 += incL5;
	}
}

/*
============
idSIMD_Xenon::MixSoundSixSpeakerStereo
============
*/
void VPCALL idSIMD_Xenon::MixSoundSixSpeakerStereo( float *mixBuffer, const float *samples, const int numSamples, const float lastV[6], const float currentV[6] ) {
	float sL0 = lastV[0];
	float sL1 = lastV[1];
	float sL2 = lastV[2];
	float sL3 = lastV[3];
	float sL4 = lastV[4];
	float sL5 = lastV[5];

	float incL0 = ( currentV[0] - lastV[0] ) / MIXBUFFER_SAMPLES;
	float incL1 = ( currentV[1] - lastV[1] ) / MIXBUFFER_SAMPLES;
	float incL2 = ( currentV[2] - lastV[2] ) / MIXBUFFER_SAMPLES;
	float incL3 = ( currentV[3] - lastV[3] ) / MIXBUFFER_SAMPLES;
	float incL4 = ( currentV[4] - lastV[4] ) / MIXBUFFER_SAMPLES;
	float incL5 = ( currentV[5] - lastV[5] ) / MIXBUFFER_SAMPLES;

	assert( numSamples == MIXBUFFER_SAMPLES );

	for( int i = 0; i < MIXBUFFER_SAMPLES; i++ ) {
		mixBuffer[i*6+0] += samples[i*2+0] * sL0;
		mixBuffer[i*6+1] += samples[i*2+1] * sL1;
		mixBuffer[i*6+2] += samples[i*2+0] * sL2;
		mixBuffer[i*6+3] += samples[i*2+0] * sL3;
		mixBuffer[i*6+4] += samples[i*2+0] * sL4;
		mixBuffer[i*6+5] += samples[i*2+1] * sL5;
		sL0 += incL0;
		sL1 += incL1;
		sL2 += incL2;
		sL3 += incL3;
		sL4 += incL4;
		sL5 += incL5;
	}
}

/*
============
idSIMD_Xenon::MixedSoundToSamples
============
*/
__declspec( naked ) void VPCALL idSIMD_Xenon::MixedSoundToSamples( short *samples, const float *mixBuffer, const int numSamples ) {
	__asm {
		li	r10, 0
		li	r8, 32
		lvewx128	vr1, r8, r3
		addi	r8, r8, 16
		lvewx128	vr4, r8, r3
		addi	r8, r8, 16
		lvewx128	vr5, r8, r3
		rlwinm.	r11, r6, 29, 3, 31
		beq	L2
		mtctr	r11
	L1:
		lvewx128	vr2, r10, r5
		addi	r10, r10, 16
		lvewx128	vr3, r10, r5
		vminfp	vr6, vr2, vr5
		vminfp	vr7, vr3, vr5
		vmaxfp	vr2, vr6, vr4
		vmaxfp	vr3, vr7, vr4
		vctsxs	vr6, vr2, 0
		vctsxs	vr7, vr3, 0
		addi	r10, r10, 16
		vperm128	vr8, vr7, vr6, vr1
		stvx128	vr8, r0, r4
		addi	r4, r4, 16
		bdnz	L1
	L2:
		andi.	r6, r6, 7
		beq	L4
		lvewx128	vr2, r10, r5
		addi	r10, r10, 16
		lvewx128	vr3, r10, r5
		vminfp	vr6, vr2, vr5
		vminfp	vr7, vr3, vr5
		vmaxfp	vr2, vr6, vr4
		vmaxfp	vr3, vr7, vr4
		vctsxs	vr6, vr2, 0
		vctsxs	vr7, vr3, 0
		addi	r10, r10, 16
		vperm128	vr8, vr7, vr6, vr1
		addi	r2, r1, -16
		stvx128	vr8, r0, r2
		mtctr	r6
	L3:
		lhz	r3, 0(r2)
		addi	r2, r2, 2
		sth	r3, 0(r4)
		addi	r4, r4, 2
		bdnz	L3
	L4:
		blr
	}
}
#endif /* _XENON */

