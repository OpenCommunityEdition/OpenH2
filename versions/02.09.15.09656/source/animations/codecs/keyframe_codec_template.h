#ifndef __KEYFRAME_CODEC_TEMPLATE_H__
#define __KEYFRAME_CODEC_TEMPLATE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "animations/codecs/compression_tools.h"
#include "animations/codecs/quantized_data_types.h"

/* ---------- forward declarations */

class c_model_animation;
class c_model_animation_graph;

/* ---------- classes */

/* The nodes only have orientations for some frames, the keys. t_time is the type of a key's frame. */
template<typename t_time, typename t_rotation, typename t_translation, typename t_scale>
class c_keyframe_codec_template
{
public:
	static bool forward_keyfinder_compress_animation(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, void *buffer)
	{
		bool result = false;

		return result;
	}

	static bool reverse_keyfinder_compress_animation(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, void *buffer)
	{
		bool result = false;

		return result;
	}

	static void decompress_rotation()
	{
		long key_index;
		long key_count;
		t_time const *key_time;
		t_rotation const *key_payload;
		s_keyframe_codec_header const *local_header = (s_keyframe_codec_header const *)g_settings.data_header;

		find_keyframed_data<t_time, t_rotation>(local_header, sizeof(s_keyframe_codec_header), local_header->rotation_key_time_offset, local_header->rotation_key_payload_offset, g_workspace.rotation_node_index, g_settings.frame_index_a, &key_index, &key_count, &key_time, &key_payload);

		real_quaternion *output = &g_workspace.output->rotation;

		if (key_index + 1 < key_count)
		{
			long low_time = key_time[0];
			long high_time = key_time[1];
			real true_time = (real)g_settings.frame_index_a + g_settings.subframe_time;
			real t = true_time - (real)low_time;
			real v = (real)high_time - true_time;

			key_payload->interpolate(key_payload + 1, t, v, output);
		}
		else
		{
			key_payload->decompress(output);
		}
	}

	static void fast_decompress_rotation()
	{
		long key_index;
		long key_count;
		t_time const *key_time;
		t_rotation const *key_payload;
		s_keyframe_codec_header const *local_header = (s_keyframe_codec_header const *)g_settings.data_header;

		find_keyframed_data<t_time, t_rotation>(local_header, sizeof(s_keyframe_codec_header), local_header->rotation_key_time_offset, local_header->rotation_key_payload_offset, g_workspace.rotation_node_index, g_settings.frame_index_a, &key_index, &key_count, &key_time, &key_payload);

		if (g_settings.frame_index_a != key_time[0])
		{
			long low_time = key_time[0];
			long high_time = key_time[1];
			long t = g_settings.frame_index_a - low_time;
			long v = high_time - g_settings.frame_index_a;

			key_payload->interpolate(key_payload + 1, (real)t, (real)v, &g_workspace.output->rotation);
		}
		else
		{
			key_payload->decompress(&g_workspace.output->rotation);
		}
	}

	static void decompress_translation()
	{
		long key_index;
		long key_count;
		t_time const *key_time;
		t_translation const *key_payload;
		s_keyframe_codec_header const *local_header = (s_keyframe_codec_header const *)g_settings.data_header;

		find_keyframed_data<t_time, t_translation>(local_header, local_header->translation_offset, local_header->translation_key_time_offset, local_header->translation_key_payload_offset, g_workspace.translation_node_index, g_settings.frame_index_a, &key_index, &key_count, &key_time, &key_payload);

		real_point3d *output = &g_workspace.output->translation;

		key_payload->decompress(output);

		if (key_index + 1 < key_count)
		{
			long low_time = key_time[0];
			long high_time = key_time[1];
			long key_span = high_time - low_time;
			real time_delta = (real)g_settings.frame_index_a + g_settings.subframe_time - (real)low_time;
			real inv_range = approximate_reciprocal((real)key_span);
			real_point3d t1;

			key_payload[1].decompress(&t1);

			real t = time_delta * inv_range;

			fast_translation_interpolate(output, &t1, t, output);
		}
	}

	static void fast_decompress_translation()
	{
		long key_index;
		long key_count;
		t_time const *key_time;
		t_translation const *key_payload;
		s_keyframe_codec_header const *local_header = (s_keyframe_codec_header const *)g_settings.data_header;

		find_keyframed_data<t_time, t_translation>(local_header, local_header->translation_offset, local_header->translation_key_time_offset, local_header->translation_key_payload_offset, g_workspace.translation_node_index, g_settings.frame_index_a, &key_index, &key_count, &key_time, &key_payload);

		real_point3d *output = &g_workspace.output->translation;

		key_payload->decompress(output);

		if (key_index + 1 < key_count && g_settings.frame_index_a != key_time[0])
		{
			long low_time = key_time[0];
			long high_time = key_time[1];
			long key_span = high_time - low_time;
			real time_delta = (real)g_settings.frame_index_a - (real)low_time;
			real inv_range = approximate_reciprocal((real)key_span);
			real_point3d t1;

			key_payload[1].decompress(&t1);

			real t = time_delta * inv_range;

			fast_translation_interpolate(output, &t1, t, output);
		}
	}

	static void decompress_scale()
	{
		long key_index;
		long key_count;
		t_time const *key_time;
		t_scale const *key_payload;
		s_keyframe_codec_header const *local_header = (s_keyframe_codec_header const *)g_settings.data_header;

		find_keyframed_data<t_time, t_scale>(local_header, local_header->scale_offset, local_header->scale_key_time_offset, local_header->scale_key_payload_offset, g_workspace.scale_node_index, g_settings.frame_index_a, &key_index, &key_count, &key_time, &key_payload);

		real *output = &g_workspace.output->scale;

		key_payload->decompress(output);

		if (key_index + 1 < key_count)
		{
			long low_time = key_time[0];
			long high_time = key_time[1];
			long key_span = high_time - low_time;
			real time_delta = (real)g_settings.frame_index_a + g_settings.subframe_time - (real)low_time;
			real inv_range = approximate_reciprocal((real)key_span);
			real s1;

			key_payload[1].decompress(&s1);

			real t = time_delta * inv_range;

			fast_scale_interpolate(*output, s1, t, output);
		}
	}

	static void fast_decompress_scale()
	{
		long key_index;
		long key_count;
		t_time const *key_time;
		t_scale const *key_payload;
		s_keyframe_codec_header const *local_header = (s_keyframe_codec_header const *)g_settings.data_header;

		find_keyframed_data<t_time, t_scale>(local_header, local_header->scale_offset, local_header->scale_key_time_offset, local_header->scale_key_payload_offset, g_workspace.scale_node_index, g_settings.frame_index_a, &key_index, &key_count, &key_time, &key_payload);

		real *output = &g_workspace.output->scale;

		key_payload->decompress(output);

		if (key_index + 1 < key_count && g_settings.frame_index_a != key_time[0])
		{
			long low_time = key_time[0];
			long high_time = key_time[1];
			long key_span = high_time - low_time;
			real time_delta = (real)g_settings.frame_index_a - (real)low_time;
			real inv_range = approximate_reciprocal((real)key_span);
			real s1;

			key_payload[1].decompress(&s1);

			real t = time_delta * inv_range;

			fast_scale_interpolate(*output, s1, t, output);
		}
	}
};

#endif // __KEYFRAME_CODEC_TEMPLATE_H__
