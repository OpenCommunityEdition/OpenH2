#ifndef __QUANTIZED_DATA_TYPES_H__
#define __QUANTIZED_DATA_TYPES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- macros */

#define QUANTIZED_DATA_TYPES_H "..\\..\\source\\animations\\codecs\\quantized_data_types.h"

/* ---------- classes */

/* A quaternion with 16 bits for each component; it is normalized when it is decompressed. */
class c_quantized_quaternion_8byte
{
public:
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

	short i;
	short j;
	short k;
	short w;
};

class c_quantized_orientation
{
public:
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
