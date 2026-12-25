#ifndef __COMPRESSION_TOOLS_H__
#define __COMPRESSION_TOOLS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "math/real_math.h"

#include <xmmintrin.h>

/* ---------- constants */

enum
{
	KEYFRAME_KEY_COUNT_BITS = 12
};

/* ---------- macros */

#define COMPRESSION_TOOLS_H "..\\..\\source\\animations\\codecs\\compression_tools.h"

/* ---------- types */

struct s_fullframe_codec_header :
	public s_animation_codec_header
{
	unsigned long rotation_stride;
	unsigned long translation_stride;
	unsigned long scale_stride;
};

/* Each node has a packed long: the number of its keys, and which one of all keys is its first. */
struct s_keyframe_codec_header :
	public s_animation_codec_header
{
	unsigned long rotation_key_time_offset;
	unsigned long translation_key_time_offset;
	unsigned long scale_key_time_offset;
	unsigned long rotation_key_payload_offset;
	unsigned long translation_key_payload_offset;
	unsigned long scale_key_payload_offset;
	long pad;
};

/* Gives data that is not compressed the interface of the quantized types. */
template<typename t_type>
class c_raw_data_wrapper
{
public:
	void decompress(t_type *real_data) const
	{
		csmemcpy(real_data, &base_class, sizeof(base_class));
	}

	t_type base_class;
};

/* ---------- inline code */

/* The last key that is not after the desired time. */
template<typename t_time>
__forceinline long find_key_index(t_time const *key_time, long total_keys, unsigned long desired_time)
{
	long low_key = 0;
	long high_key = total_keys;
	long test_key;

	while (high_key > low_key + 1)
	{
		test_key = (low_key + high_key) >> 1;

		if (key_time[test_key] <= desired_time)
		{
			low_key = test_key;
		}
		else
		{
			high_key = test_key;
		}
	}

	return low_key;
}

/* Finds the key at or before a frame: its index and time and payload, which those of the next key follow. */
template<typename t_time, typename t_payload>
__forceinline void find_keyframed_data(s_keyframe_codec_header const *local_header, long packed_data_offset, long time_offset, long payload_offset, long node_index, long frame_index, long *key_index, long *key_count, t_time const **key_time, t_payload const **key_payload)
{
	match_assert(COMPRESSION_TOOLS_H, 135, key_index);
	match_assert(COMPRESSION_TOOLS_H, 136, key_count);
	match_assert(COMPRESSION_TOOLS_H, 137, key_time);
	match_assert(COMPRESSION_TOOLS_H, 138, key_payload);

	unsigned long const *key_data = (unsigned long const *)((byte const *)local_header + packed_data_offset);

	*key_time = (t_time const *)((byte const *)local_header + time_offset);
	*key_payload = (t_payload const *)((byte const *)local_header + payload_offset);

	unsigned long packed_data = key_data[node_index];
	long key_offset = packed_data >> KEYFRAME_KEY_COUNT_BITS;

	*key_count = packed_data & MASK(KEYFRAME_KEY_COUNT_BITS);
	*key_time = *key_time + key_offset;
	*key_payload = *key_payload + key_offset;
	*key_index = find_key_index<t_time>(*key_time, *key_count, frame_index);
	*key_time = *key_time + *key_index;
	*key_payload = *key_payload + *key_index;

	_mm_prefetch((char const *)*key_payload, _MM_HINT_T0);
}

__forceinline void fast_short_arc_quaternion_interpolate_and_normalize(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result)
{
#ifdef DEBUG
	real dot_result = quaternions_dot(q0, q1);

	match_assert(COMPRESSION_TOOLS_H, 170, dot_result >= 0.0f);
#endif

	__asm
	{
		mov eax, q0
		mov ecx, q1
		movss xmm3, t
		movaps xmm1, [eax]
		movaps xmm2, [ecx]
		shufps xmm3, xmm3, 0x00
		subps xmm2, xmm1
		mulps xmm2, xmm3
		addps xmm2, xmm1

		movaps xmm0, xmm2
		mulps xmm0, xmm2
		movaps xmm7, xmm0
		shufps xmm7, xmm7, 0x4E
		addps xmm0, xmm7
		movaps xmm6, xmm0
		shufps xmm6, xmm6, 0x11
		addps xmm0, xmm6
		rsqrtps xmm0, xmm0
		mov edx, result
		mulps xmm2, xmm0
		movaps [edx], xmm2
	}
}

inline void fast_translation_interpolate(real_point3d const *p0, real_point3d const *p1, real t, real_point3d *result)
{
	result->x = (p1->x - p0->x) * t + p0->x;
	result->y = (p1->y - p0->y) * t + p0->y;
	result->z = (p1->z - p0->z) * t + p0->z;
}

inline void fast_scale_interpolate(real r0, real r1, real t, real *result)
{
	*result = (r1 - r0) * t + r0;
}

inline real approximate_reciprocal(real x)
{
	real result;

	__asm
	{
		rcpss xmm0, x
		movss result, xmm0
	}

	return result;
}

__forceinline void fast_quaternion_interpolate_and_normalize(real_quaternion const *q0, real_quaternion *q1, real t, real_quaternion *result)
{
	static __declspec(align(16)) int CONST_0x80000000_XMM[4] = { 0x80000000, 0x00000000, 0x00000000, 0x00000000 };

	__asm
	{
		mov eax, q0
		mov ebx, q1

		movaps xmm0, [eax]
		movaps xmm7, xmm0
		movaps xmm2, [ebx]
		mulps xmm0, xmm2
		movhlps xmm1, xmm0
		addps xmm0, xmm1
		movaps xmm1, xmm0
		shufps xmm1, xmm1, 0x55
		addss xmm0, xmm1

		movss xmm3, t
		shufps xmm3, xmm3, 0x00
		andps xmm0, CONST_0x80000000_XMM
		shufps xmm0, xmm0, 0x00
		xorps xmm2, xmm0
		subps xmm2, xmm7
		mulps xmm2, xmm3
		addps xmm2, xmm7

		movaps xmm0, xmm2
		mulps xmm0, xmm2
		movhlps xmm7, xmm0
		addps xmm0, xmm7
		movaps xmm7, xmm0
		shufps xmm7, xmm7, 0x55
		addss xmm0, xmm7
		rsqrtss xmm0, xmm0
		shufps xmm0, xmm0, 0x00
		mulps xmm2, xmm0

		mov eax, result
		movaps [eax], xmm2
	}
}

__forceinline void fast_quaternion_multiply(real_quaternion const *q0, real_quaternion const *q1, real_quaternion *result)
{
	match_assert(COMPRESSION_TOOLS_H, 342, q0);
	match_assert(COMPRESSION_TOOLS_H, 343, q1);
	match_assert(COMPRESSION_TOOLS_H, 344, result);

	__declspec(align(16)) unsigned long sign_mask[4] = { 0, 0, 0, 0x80000000 };

	__asm
	{
		mov eax, q0
		movaps xmm0, [eax]
		mov eax, q1
		movaps xmm1, [eax]

		movaps xmm3, xmm0
		movaps xmm7, xmm1
		shufps xmm0, xmm0, 0x24
		shufps xmm3, xmm3, 0xFF
		shufps xmm7, xmm7, 0x3F
		mulps xmm3, xmm1
		mulps xmm7, xmm0
		shufps xmm0, xmm0, 0x49
		movaps xmm6, xmm1
		xorps xmm7, sign_mask
		shufps xmm6, xmm6, 0x52
		addps xmm3, xmm7
		mulps xmm6, xmm0
		shufps xmm0, xmm0, 0x49
		xorps xmm6, sign_mask
		shufps xmm1, xmm1, 0x89
		addps xmm3, xmm6
		mulps xmm0, xmm1
		mov eax, result
		subps xmm3, xmm0
		movaps [eax], xmm3
	}
}

#endif // __COMPRESSION_TOOLS_H__
