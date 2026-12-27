#ifndef HK_MATH2_MATH_H
#define HK_MATH2_MATH_H
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_referenced_object.h"

#include <hkbase/hkBase.h>
#include <hkbase/config/hkConfigSimd.h>

/* This header takes the place of the SDK's hkMath.h, whose include guard it has. SDK 2.3.0 tests for a length of 0 in
   lengthInverse3, lengthInverse4, normalizeWithLength3 and normalizeWithLength4, Bungie's copy does not. The SDK's
   lengthInverse and normalize functions get other names here, ours are below. Nothing uses normalizeWithLength. */

typedef float hkReal;

#if HK_CONFIG_SIMD == HK_CONFIG_SIMD_ENABLED
#include <hkmath2/impl/hkSseMathTypes.inl>
#else
#include <hkmath2/impl/hkFpuMathTypes.inl>
#endif

/* ---------- constants */

enum hkCanonicalAxis
{
	HK_AXIS_X = 0,
	HK_AXIS_Y,
	HK_AXIS_Z
};

/* ---------- structures */

union hkIntUnion64
{
	hkInt64 i64;
	hkUint64 u64;
	hkInt32 i32[2];
	hkUint32 u32[2];
	hkInt16 i16[4];
	hkUint16 u16[4];
	hkInt8 i8[8];
	hkUint8 u8[8];
};

/* ---------- classes */

class hkVector4;
class hkQuaternion;
class hkMatrix3;
class hkRotation;
class hkTransform;

#define lengthInverse3() lengthInverse3() const; hkSimdReal sdk_lengthInverse3()
#define lengthInverse4() lengthInverse4() const; hkSimdReal sdk_lengthInverse4()
#define normalize3() normalize3(); void sdk_normalize3()
#define normalize4() normalize4(); void sdk_normalize4()
#include <hkmath2/linear/hkVector4.h>
#undef lengthInverse3
#undef lengthInverse4
#undef normalize3
#undef normalize4

#include <hkmath2/linear/hkQuaternion.h>
#include <hkmath2/linear/hkMatrix3.h>
#include <hkmath2/linear/hkRotation.h>
#include <hkmath2/linear/hkTransform.h>

/* ---------- inline code */

#if HK_CONFIG_SIMD == HK_CONFIG_SIMD_ENABLED

#define lengthInverse3 sdk_lengthInverse3
#define lengthInverse4 sdk_lengthInverse4
#define normalize3 sdk_normalize3
#define normalize4 sdk_normalize4
/* the tests take 20 lines before the asserts, whose line numbers are those of Bungie's copy */
#define assertMessage(message, id, description, file, line) assertMessage(message, id, description, file, (line) - 20)
#include <hkmath2/linear/impl/hkSseVector4.inl>
#undef lengthInverse3
#undef lengthInverse4
#undef normalize3
#undef normalize4
#undef assertMessage

/* one step of Newton's method makes the estimate of 1/sqrt(x) precise */
inline hkSimdReal hkVector4::lengthInverse3() const
{
	hkQuadReal const half = _mm_set_ss(0.5f);
	hkQuadReal const three = _mm_set_ss(3.0f);
	hkQuadReal length_squared = dot3(*this).getQuad();
	hkQuadReal estimate = _mm_rsqrt_ss(length_squared);

	return _mm_mul_ss(_mm_mul_ss(half, estimate), _mm_sub_ss(three, _mm_mul_ss(_mm_mul_ss(length_squared, estimate), estimate)));
}

inline hkSimdReal hkVector4::lengthInverse4() const
{
	hkQuadReal const half = _mm_set_ss(0.5f);
	hkQuadReal const three = _mm_set_ss(3.0f);
	hkQuadReal length_squared = dot4(*this).getQuad();
	hkQuadReal estimate = _mm_rsqrt_ss(length_squared);

	return _mm_mul_ss(_mm_mul_ss(half, estimate), _mm_sub_ss(three, _mm_mul_ss(_mm_mul_ss(length_squared, estimate), estimate)));
}

inline void hkVector4::normalize3()
{
	hkQuadReal length_inverse = lengthInverse3().broadcast();

	m_quad = _mm_mul_ps(length_inverse, m_quad);
}

inline void hkVector4::normalize4()
{
	hkQuadReal length_inverse = lengthInverse4().broadcast();

	m_quad = _mm_mul_ps(length_inverse, m_quad);
}

#else
#include <hkmath2/linear/impl/hkFpuVector4.inl>
#endif

#include <hkmath2/linear/impl/hkFpuMatrix3.inl>
#include <hkmath2/linear/impl/hkFpuRotation.inl>
#include <hkmath2/linear/impl/hkFpuQuaternion.inl>
#include <hkmath2/linear/hkVector4.inl>
/* cl 14 passes one parameter less in registers to every static function of a file as soon as an inline function in it has an aligned
   local of another inline function, as hkTransform::isApproximatelyEqual has those of hkVector4::equals3. It does not when these
   functions come from a precompiled header, as they must have in halo2.exe. Without one, the comparison does without the locals here
   (nothing calls it), except in the two files that show the effect in halo2.exe. */
#if !defined(TAG_BUILD) && !defined(TRANSFORM_COMPARISON_WITH_LOCALS)
#define equals3(v, epsilon) \
	operator()(0) - (v)(0) <= epsilon && (v)(0) - m_translation(0) <= epsilon && \
	m_translation(1) - (v)(1) <= epsilon && (v)(1) - m_translation(1) <= epsilon && \
	m_translation(2) - (v)(2) <= epsilon && (v)(2) - m_translation(2) <= epsilon
#include <hkmath2/linear/hkTransform.inl>
#undef equals3
#else
#include <hkmath2/linear/hkTransform.inl>
#endif

#endif // HK_MATH2_MATH_H
