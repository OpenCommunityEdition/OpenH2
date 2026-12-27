#ifndef __COMPRESSION_TOOLS_H__
#define __COMPRESSION_TOOLS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "math/real_math.h"
#include "memory/array.h"

/* only the code of the console needs it; with its aligned type in sight, cl passes no parameter in ebx, which the game does */
#if defined(_XBOX) || defined(TAG_BUILD)
#include <xmmintrin.h>
#endif

/* ---------- constants */

enum
{
	KEYFRAME_KEY_COUNT_BITS = 12,
#ifdef TAG_BUILD
	MAXIMUM_FRAMES_BETWEEN_KEYS = 60
#endif
};

/* ---------- macros */

#define COMPRESSION_TOOLS_H "e:\\h2v\\main\\source\\animations\\codecs\\compression_tools.h"

/* ---------- forward declarations */

class c_model_animation;
class c_model_animation_graph;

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
#ifdef TAG_BUILD
	c_raw_data_wrapper()
	{
	}

	void compress(t_type const *real_data)
	{
		csmemcpy(&base_class, real_data, sizeof(base_class));
	}
#endif

	void decompress(t_type *real_data) const
	{
		csmemcpy(real_data, &base_class, sizeof(base_class));
	}

#ifndef _XBOX
	/* only for quaternions */
	void interpolate(c_raw_data_wrapper<t_type> const *next_quaternion, real t, real v, real_quaternion *real_data) const;
#endif

	t_type base_class;
};

#ifdef TAG_BUILD
/* the orientations of all nodes, for each frame */
struct s_compression_frame_set
{
	real_orientation **frames;
};

struct s_compression_workspace
{
	s_compression_frame_set local; /* as they are after decompression, as far as the nodes are compressed already */
	s_compression_frame_set world;
	s_compression_frame_set reference_local;
	s_compression_frame_set reference_world;
	real_orientation *node_orientations; /* for each frame, of the node that is compressed */
	real *tolerances; /* for each frame; squared distances */
};
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
void compute_world_orientations(c_model_animation_graph const *graph, long node_index, real_orientation const *local, real_orientation *world);
void make_rotations_continuous(c_model_animation_graph const *graph, c_model_animation const *animation, long node_index, s_compression_frame_set *compression_frame_set);
s_compression_workspace *new_compression_workspace(c_model_animation_graph const *graph, c_model_animation const *animation);
void delete_compression_workspace(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace);
real compute_node_error_squared(c_model_animation_graph const *graph, long node_index, real_orientation const *orientation, real_orientation const *reference);
real compute_chain_error_squared(c_model_animation_graph const *graph, long node_index, real_orientation const *world, real_orientation const *reference);
bool interpolated_frames_within_tolerance(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, long key_time_a, long key_time_b, unsigned long correction_flags);
real compute_average_point_motion(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace const *workspace, long node_index, real_point3d const *test_point);
real compute_average_node_motion(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace const *workspace, long node_index);
void prepare_node_for_compression(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, real tolerance_scale, unsigned long correction_flags);
#endif

/* ---------- inline code */

/* only the console loads the memory ahead */
inline void sse_prefetch(void const *address)
{
#ifdef _XBOX
	_mm_prefetch((char const *)address, _MM_HINT_T0);
#endif
}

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

	sse_prefetch(*key_payload);
}

#ifdef _XBOX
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
#else
__forceinline void fast_short_arc_quaternion_interpolate_and_normalize(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result)
{
	real dot_result = quaternions_dot(q0, q1);

	match_assert(COMPRESSION_TOOLS_H, 170, dot_result >= 0.0f);

	result->v.i = ((q1->v.i - q0->v.i) * t + q0->v.i);
	result->v.j = ((q1->v.j - q0->v.j) * t + q0->v.j);
	result->v.k = ((q1->v.k - q0->v.k) * t + q0->v.k);
	result->w = ((q1->w - q0->w) * t + q0->w);

	real magnitude_squared = result->v.i * result->v.i + result->v.j * result->v.j + result->v.k * result->v.k + result->w * result->w;

	match_assert(COMPRESSION_TOOLS_H, 182, magnitude_squared>= 0.0f);

	real one_over_magnitude = approximate_reciprocal_square_root(magnitude_squared);

	result->v.i = result->v.i * one_over_magnitude;
	result->v.j = result->v.j * one_over_magnitude;
	result->v.k = result->v.k * one_over_magnitude;
	result->w = result->w * one_over_magnitude;
}
#endif

inline void fast_translation_interpolate(real_point3d const *p0, real_point3d const *p1, real t, real_point3d *result)
{
	result->x = ((p1->x - p0->x) * t) + p0->x;
	result->y = ((p1->y - p0->y) * t) + p0->y;
	result->z = ((p1->z - p0->z) * t) + p0->z;
}

inline void fast_scale_interpolate(real r0, real r1, real t, real *result)
{
	*result = (r1 - r0) * t + r0;
}

#ifdef _XBOX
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
#endif

#ifdef _XBOX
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
#else
__forceinline void fast_quaternion_interpolate_and_normalize(real_quaternion const *q0, real_quaternion *q1, real t, real_quaternion *result)
{
	real dot_result = q0->v.i * q1->v.i + q0->v.j * q1->v.j + q0->v.k * q1->v.k + q0->w * q1->w;

	if (dot_result < 0.0f)
	{
		q1->v.i = -q1->v.i;
		q1->v.j = -q1->v.j;
		q1->v.k = -q1->v.k;
		q1->w = -q1->w;
	}

	fast_short_arc_quaternion_interpolate_and_normalize(q0, q1, t, result);
}
#endif

#ifdef _XBOX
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
#else
__forceinline void fast_quaternion_multiply(real_quaternion const *q0, real_quaternion const *q1, real_quaternion *result)
{
	real_quaternion temp;

	match_assert(COMPRESSION_TOOLS_H, 342, q0);
	match_assert(COMPRESSION_TOOLS_H, 343, q1);
	match_assert(COMPRESSION_TOOLS_H, 344, result);

	temp.v.i = q0->w * q1->v.i + q0->v.i * q1->w + q0->v.j * q1->v.k - q0->v.k * q1->v.j;
	temp.v.j = q0->w * q1->v.j + q0->v.j * q1->w + q0->v.k * q1->v.i - q0->v.i * q1->v.k;
	temp.v.k = q0->w * q1->v.k + q0->v.k * q1->w + q0->v.i * q1->v.j - q0->v.j * q1->v.i;
	temp.w = q0->w * q1->w - q0->v.i * q1->v.i - q0->v.j * q1->v.j - q0->v.k * q1->v.k;

	*result = temp;
}
#endif

#ifndef _XBOX
__forceinline void fast_quaternion_normalize(real_quaternion *q)
{
	real magnitude_squared = quaternions_dot(q, q);

	match_assert(COMPRESSION_TOOLS_H, 496, magnitude_squared >= 0.0f);

	real one_over_magnitude = approximate_reciprocal_square_root(magnitude_squared);

	q->v.i = q->v.i * one_over_magnitude;
	q->v.j = q->v.j * one_over_magnitude;
	q->v.k = q->v.k * one_over_magnitude;
	q->w = q->w * one_over_magnitude;
}

template<>
__forceinline void c_raw_data_wrapper<real_quaternion>::interpolate(c_raw_data_wrapper<real_quaternion> const *next_quaternion, real t, real v, real_quaternion *real_data) const
{
	match_assert(COMPRESSION_TOOLS_H, 551, real_data);

	*real_data = base_class;

	real_quaternion temp = next_quaternion->base_class;

	real_data->v.i = (real_data->v.i * v) + (temp.v.i * t);
	real_data->v.j = (real_data->v.j * v) + (temp.v.j * t);
	real_data->v.k = (real_data->v.k * v) + (temp.v.k * t);
	real_data->w = (real_data->w * v) + (temp.w * t);
	fast_quaternion_normalize(real_data);
}
#endif

#ifdef TAG_BUILD
template<typename t_payload>
void add_key(word key_time, t_payload const *new_key, array_template<word> *key_times, array_template<t_payload> *key_payloads)
{
	match_assert(COMPRESSION_TOOLS_H, 674, new_key);
	match_assert(COMPRESSION_TOOLS_H, 675, key_payloads);
	match_assert(COMPRESSION_TOOLS_H, 676, key_times);

	key_times->add_element(&key_time);
	key_payloads->add_element(new_key);
}

/* These three make a key of a frame, and put into the workspace what the decompression gives between the last key and this one. */
template<typename t_rotation>
bool compress_rotation_key(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, long key_time_a, long key_time_b, t_rotation const *last_key, t_rotation *new_key)
{
	match_assert(COMPRESSION_TOOLS_H, 697, graph);
	match_assert(COMPRESSION_TOOLS_H, 698, animation);
	match_assert(COMPRESSION_TOOLS_H, 699, last_key);
	match_assert(COMPRESSION_TOOLS_H, 700, new_key);

	bool result = false;
	real_quaternion key_a;
	real_quaternion key_b;

	last_key->decompress(&key_a);
	key_b = workspace->node_orientations[key_time_b].rotation;

	real dot_result = quaternions_dot(&key_a, &key_b);

	if (dot_result < 0.0f)
	{
		key_b.v.i = -key_b.v.i;
		key_b.v.j = -key_b.v.j;
		key_b.v.k = -key_b.v.k;
		key_b.w = -key_b.w;
	}

	new_key->compress(&key_b);
	new_key->decompress(&key_b);
	dot_result = quaternions_dot(&key_a, &key_b);
	workspace->local.frames[key_time_b][node_index].rotation = key_b;

	long key_span = key_time_b - key_time_a;
	real inverse_range = approximate_reciprocal((real)key_span);

	for (long frame_index = key_time_a + 1; frame_index < key_time_b; frame_index++)
	{
		real time_delta = (real)frame_index - key_time_a;
		real t = time_delta * inverse_range;
		real_quaternion interpolated_rotation;

		quaternions_interpolate(&key_a, &key_b, t, &interpolated_rotation);
		fast_quaternion_normalize(&interpolated_rotation);
		workspace->local.frames[frame_index][node_index].rotation = interpolated_rotation;
	}

	result = true;

	return result;
}

template<typename t_translation>
bool compress_translation_key(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, long key_time_a, long key_time_b, t_translation const *last_key, t_translation *new_key)
{
	real_point3d key_a;
	real_point3d key_b;

	last_key->decompress(&key_a);
	key_b = workspace->node_orientations[key_time_b].translation;
	new_key->compress(&key_b);
	new_key->decompress(&key_b);
	workspace->local.frames[key_time_b][node_index].translation = key_b;

	long key_span = key_time_b - key_time_a;
	real inverse_range = approximate_reciprocal((real)key_span);

	for (long frame_index = key_time_a + 1; frame_index < key_time_b; frame_index++)
	{
		real time_delta = (real)frame_index - key_time_a;
		real t = time_delta * inverse_range;

		fast_translation_interpolate(&key_a, &key_b, t, &workspace->local.frames[frame_index][node_index].translation);
	}

	return true;
}

template<typename t_scale>
bool compress_scale_key(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, long key_time_a, long key_time_b, t_scale const *last_key, t_scale *new_key)
{
	real key_a;
	real key_b;

	last_key->decompress(&key_a);
	key_b = workspace->node_orientations[key_time_b].scale;
	new_key->compress(&key_b);
	new_key->decompress(&key_b);
	workspace->local.frames[key_time_b][node_index].scale = key_b;

	long key_span = key_time_b - key_time_a;
	real inverse_range = approximate_reciprocal((real)key_span);

	for (long frame_index = key_time_a + 1; frame_index < key_time_b; frame_index++)
	{
		real time_delta = (real)frame_index - key_time_a;
		real t = time_delta * inverse_range;

		fast_scale_interpolate(key_a, key_b, t, &workspace->local.frames[frame_index][node_index].scale);
	}

	return true;
}

/* These three find the keys of a node: each key is as far from the last one as the tolerance of the frames between them allows. */
template<typename t_rotation>
void find_rotation_keys(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, real tolerance_scale, unsigned long correction_flags, array_template<word> *key_times, array_template<t_rotation> *key_payloads)
{
	match_assert(COMPRESSION_TOOLS_H, 837, graph);
	match_assert(COMPRESSION_TOOLS_H, 838, animation);
	match_assert(COMPRESSION_TOOLS_H, 839, workspace);
	match_assert(COMPRESSION_TOOLS_H, 840, key_times);
	match_assert(COMPRESSION_TOOLS_H, 841, key_payloads);

	prepare_node_for_compression(graph, animation, workspace, node_index, tolerance_scale, correction_flags);

	t_rotation current_key;

	current_key.compress(&workspace->node_orientations[0].rotation);
	add_key(0, &current_key, key_times, key_payloads);

	word last_frame = animation->frame_count - 1;
	word key_time_a = 0;
	word key_time_b = MIN(key_time_a + MAXIMUM_FRAMES_BETWEEN_KEYS, last_frame);
	long last_keyframe = 0;

	while (key_time_a < last_frame)
	{
		match_assert(COMPRESSION_TOOLS_H, 858, key_time_b>key_time_a);

		bool success = false;
		t_rotation next_key;

		if (compress_rotation_key(graph, animation, workspace, node_index, key_time_a, key_time_b, &current_key, &next_key))
		{
			success = interpolated_frames_within_tolerance(graph, animation, workspace, node_index, key_time_a, key_time_b, correction_flags);
		}

		if (success || key_time_b == key_time_a + 1)
		{
			add_key(key_time_b, &next_key, key_times, key_payloads);
			current_key = next_key;
			last_keyframe = key_time_b;
			key_time_a = key_time_b;
			key_time_b = MIN(key_time_a + MAXIMUM_FRAMES_BETWEEN_KEYS, last_frame);
		}
		else
		{
			key_time_b--;
		}
	}

	match_assert(COMPRESSION_TOOLS_H, 898, last_keyframe==last_frame);
}

template<typename t_translation>
void find_translation_keys(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, real tolerance_scale, unsigned long correction_flags, array_template<word> *key_times, array_template<t_translation> *key_payloads)
{
	match_assert(COMPRESSION_TOOLS_H, 913, graph);
	match_assert(COMPRESSION_TOOLS_H, 914, animation);
	match_assert(COMPRESSION_TOOLS_H, 915, workspace);
	match_assert(COMPRESSION_TOOLS_H, 916, key_times);
	match_assert(COMPRESSION_TOOLS_H, 917, key_payloads);

	prepare_node_for_compression(graph, animation, workspace, node_index, tolerance_scale, correction_flags);

	t_translation current_key;

	current_key.compress(&workspace->node_orientations[0].translation);
	add_key(0, &current_key, key_times, key_payloads);

	word last_frame = animation->frame_count - 1;
	word key_time_a = 0;
	word key_time_b = MIN(key_time_a + MAXIMUM_FRAMES_BETWEEN_KEYS, last_frame);
	long last_keyframe = 0;

	while (key_time_a < last_frame)
	{
		match_assert(COMPRESSION_TOOLS_H, 934, key_time_b>key_time_a);

		bool success = false;
		t_translation next_key;

		if (compress_translation_key(graph, animation, workspace, node_index, key_time_a, key_time_b, &current_key, &next_key))
		{
			success = interpolated_frames_within_tolerance(graph, animation, workspace, node_index, key_time_a, key_time_b, correction_flags);
		}

		if (success || key_time_b == key_time_a + 1)
		{
			add_key(key_time_b, &next_key, key_times, key_payloads);
			current_key = next_key;
			last_keyframe = key_time_b;
			key_time_a = key_time_b;
			key_time_b = MIN(key_time_a + MAXIMUM_FRAMES_BETWEEN_KEYS, last_frame);
		}
		else
		{
			key_time_b--;
		}
	}

	match_assert(COMPRESSION_TOOLS_H, 974, last_keyframe==last_frame);
}

template<typename t_scale>
void find_scale_keys(c_model_animation_graph const *graph, c_model_animation const *animation, s_compression_workspace *workspace, long node_index, real tolerance_scale, unsigned long correction_flags, array_template<word> *key_times, array_template<t_scale> *key_payloads)
{
	match_assert(COMPRESSION_TOOLS_H, 988, graph);
	match_assert(COMPRESSION_TOOLS_H, 989, animation);
	match_assert(COMPRESSION_TOOLS_H, 990, workspace);
	match_assert(COMPRESSION_TOOLS_H, 991, key_times);
	match_assert(COMPRESSION_TOOLS_H, 992, key_payloads);

	prepare_node_for_compression(graph, animation, workspace, node_index, tolerance_scale, correction_flags);

	t_scale current_key;

	current_key.compress(&workspace->node_orientations[0].scale);
	add_key(0, &current_key, key_times, key_payloads);

	word last_frame = animation->frame_count - 1;
	word key_time_a = 0;
	word key_time_b = MIN(key_time_a + MAXIMUM_FRAMES_BETWEEN_KEYS, last_frame);
	long last_keyframe = 0;

	while (key_time_a < last_frame)
	{
		match_assert(COMPRESSION_TOOLS_H, 1009, key_time_b>key_time_a);

		bool success = false;
		t_scale next_key;

		if (compress_scale_key(graph, animation, workspace, node_index, key_time_a, key_time_b, &current_key, &next_key))
		{
			success = interpolated_frames_within_tolerance(graph, animation, workspace, node_index, key_time_a, key_time_b, correction_flags);
		}

		if (success || key_time_b == key_time_a + 1)
		{
			add_key(key_time_b, &next_key, key_times, key_payloads);
			current_key = next_key;
			last_keyframe = key_time_b;
			key_time_a = key_time_b;
			key_time_b = MIN(key_time_a + MAXIMUM_FRAMES_BETWEEN_KEYS, last_frame);
		}
		else
		{
			key_time_b--;
		}
	}

	match_assert(COMPRESSION_TOOLS_H, 1049, last_keyframe==last_frame);
}

#endif

#endif // __COMPRESSION_TOOLS_H__
