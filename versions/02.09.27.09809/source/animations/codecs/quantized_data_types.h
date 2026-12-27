#ifndef __QUANTIZED_DATA_TYPES_H__
#define __QUANTIZED_DATA_TYPES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/codecs/compression_tools.h"
#include "math/real_math.h"

/* ---------- macros */

#define QUANTIZED_DATA_TYPES_H "..\\..\\source\\animations\\codecs\\quantized_data_types.h"

/* ---------- code */

#ifndef _XBOX
inline long quantize_real(real value, long maximum_value)
{
	if (value < -1.0f)
	{
		value = -1.0f;
	}
	else if (value > 1.0f)
	{
		value = 1.0f;
	}

	long quantized_value = (long)(maximum_value * value);

	if (quantized_value < -maximum_value)
	{
		quantized_value = -maximum_value;
	}
	else if (quantized_value > maximum_value)
	{
		quantized_value = maximum_value;
	}

	return quantized_value;
}
#endif

/* ---------- classes */

/* A quaternion with 16 bits for each component; it is normalized when it is decompressed. */
class c_quantized_quaternion_8byte
{
public:
#ifdef _XBOX
	__forceinline void decompress(real_quaternion *real_data) const
	{
		__asm
		{
			mov ecx, this
			mov eax, real_data
			movq mm3, [ecx]
			punpcklwd mm1, mm3
			punpckhwd mm2, mm3
			psrad mm1, 16
			psrad mm2, 16
			cvtpi2ps xmm1, mm1
			cvtpi2ps xmm2, mm2
			emms
			movlhps xmm1, xmm2
			movaps xmm0, xmm1
			mulps xmm0, xmm1
			movaps xmm3, xmm0
			shufps xmm3, xmm3, 0x4E
			addps xmm0, xmm3
			movaps xmm4, xmm0
			shufps xmm4, xmm4, 0x11
			addps xmm0, xmm4
			rsqrtps xmm0, xmm0
			mulps xmm1, xmm0
			movaps [eax], xmm1
		}
	}
#else
	__forceinline void compress(real_quaternion const *real_data)
	{
		i = (short)quantize_real(real_data->v.i, SHORT_MAX);
		j = (short)quantize_real(real_data->v.j, SHORT_MAX);
		k = (short)quantize_real(real_data->v.k, SHORT_MAX);
		w = (short)quantize_real(real_data->w, SHORT_MAX);
	}

	__forceinline void decompress(real_quaternion *real_data) const
	{
		real_data->v.i = (i * (1.0f / SHORT_MAX));
		real_data->v.j = (j * (1.0f / SHORT_MAX));
		real_data->v.k = (k * (1.0f / SHORT_MAX));
		real_data->w = (w * (1.0f / SHORT_MAX));
	}
#endif

#ifdef _XBOX
	/* The weights need no scale, because the result is normalized. */
	__forceinline void interpolate(c_quantized_quaternion_8byte const *next_quaternion, real t, real v, real_quaternion *real_data) const
	{
		match_assert(QUANTIZED_DATA_TYPES_H, 161, next_quaternion);

		__asm
		{
			mov ecx, this
			mov edx, next_quaternion
			mov eax, real_data
			movq mm3, [ecx]
			punpcklwd mm1, mm3
			punpckhwd mm2, mm3
			psrad mm1, 16
			psrad mm2, 16
			cvtpi2ps xmm1, mm1
			cvtpi2ps xmm2, mm2
			movq mm3, [edx]
			punpcklwd mm1, mm3
			punpckhwd mm2, mm3
			psrad mm1, 16
			psrad mm2, 16
			movss xmm5, v
			movss xmm6, t
			shufps xmm5, xmm5, 0x00
			shufps xmm6, xmm6, 0x00
			cvtpi2ps xmm3, mm1
			cvtpi2ps xmm4, mm2
			movlhps xmm1, xmm2
			movlhps xmm3, xmm4
			mulps xmm1, xmm5
			mulps xmm3, xmm6
			addps xmm1, xmm3
			emms
			movaps xmm0, xmm1
			mulps xmm0, xmm1
			movaps xmm3, xmm0
			shufps xmm3, xmm3, 0x4E
			addps xmm0, xmm3
			movaps xmm4, xmm0
			shufps xmm4, xmm4, 0x11
			addps xmm0, xmm4
			rsqrtps xmm0, xmm0
			mov eax, real_data
			mulps xmm1, xmm0
			movaps [eax], xmm1
		}
	}
#else
	__forceinline void interpolate(c_quantized_quaternion_8byte const *next_quaternion, real t, real v, real_quaternion *real_data) const
	{
		match_assert(QUANTIZED_DATA_TYPES_H, 161, next_quaternion);

		real_quaternion temp;

		t *= approximate_reciprocal(t + v);
		decompress(real_data);
		next_quaternion->decompress(&temp);
		fast_short_arc_quaternion_interpolate_and_normalize(real_data, &temp, t, real_data);
	}
#endif

	short i;
	short j;
	short k;
	short w;
};

class c_quantized_orientation
{
public:
#ifndef _XBOX
	__forceinline void compress(real_orientation const *real_data)
	{
		rotation.compress(&real_data->rotation);
		translation = real_data->translation;
		scale = real_data->scale;
	}
#endif

	__forceinline void decompress(real_orientation *real_data) const
	{
		rotation.decompress(&real_data->rotation);
		real_data->translation = translation;
		real_data->scale = scale;
	}

	c_quantized_quaternion_8byte rotation;
	real_point3d translation;
	real scale;
};

#endif // __QUANTIZED_DATA_TYPES_H__
