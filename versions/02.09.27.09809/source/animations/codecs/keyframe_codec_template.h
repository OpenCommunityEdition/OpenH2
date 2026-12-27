#ifndef __KEYFRAME_CODEC_TEMPLATE_H__
#define __KEYFRAME_CODEC_TEMPLATE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/codecs/animation_codecs.h"
#include "animations/codecs/compression_tools.h"
#include "animations/codecs/quantized_data_types.h"
#include "memory/array.h"
#include "tag_files/string_ids.h"

#include <string.h>

/* ---------- macros */

#ifdef TAG_BUILD
#define KEYFRAME_CODEC_TEMPLATE_H "..\\..\\source\\animations\\codecs\\keyframe_codec_template.h"
#endif

/* ---------- forward declarations */

class c_model_animation;
class c_model_animation_graph;

/* ---------- classes */

/* The nodes only have orientations for some frames, the keys. t_time is the type of a key's frame. */
template<typename t_time, typename t_rotation, typename t_translation, typename t_scale>
class c_keyframe_codec_template
{
public:
	static bool forward_keyfinder_compress_animation(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, animation_codec_buffer *compressed_data)
	{
		bool result = false;

#ifdef TAG_BUILD
		if (sizeof(t_time) == sizeof(byte) && animation->frame_count > UNSIGNED_CHAR_MAX)
		{
			return false;
		}

		if (sizeof(t_time) == sizeof(word) && animation->frame_count <= UNSIGNED_CHAR_MAX)
		{
			return false;
		}

		if (animation->frame_count < 2)
		{
			return false;
		}

		c_animation_data animation_data;

		animation->get_local_animation_data(&animation_data);

		if (animation_data.contains_uncompressed_data())
		{
			s_animation_codec_header const *uncompressed_header = (s_animation_codec_header const *)animation_data.get_uncompressed_data();
			array_template<unsigned long> rotation_key_data;
			array_template<word> rotation_key_times;
			array_template<t_rotation> rotation_key_payloads;
			array_template<unsigned long> translation_key_data;
			array_template<word> translation_key_times;
			array_template<t_translation> translation_key_payloads;
			array_template<unsigned long> scale_key_data;
			array_template<word> scale_key_times;
			array_template<t_scale> scale_key_payloads;
			array_template<t_time> packed_rotation_key_times;
			array_template<t_time> packed_translation_key_times;
			array_template<t_time> packed_scale_key_times;

			rotation_key_data.resize(0);
			translation_key_data.resize(0);
			scale_key_data.resize(0);
			rotation_key_times.resize(0);
			rotation_key_payloads.resize(0);
			translation_key_times.resize(0);
			translation_key_payloads.resize(0);
			scale_key_times.resize(0);
			scale_key_payloads.resize(0);
			packed_rotation_key_times.resize(0);
			packed_translation_key_times.resize(0);
			packed_scale_key_times.resize(0);

			s_compression_workspace *workspace = new_compression_workspace(graph, animation);
			long rotation_index = 0;
			long translation_index = 0;
			long scale_index = 0;
			long index;

			rotation_key_data.resize(uncompressed_header->total_rotated_nodes);
			translation_key_data.resize(uncompressed_header->total_translated_nodes);
			scale_key_data.resize(uncompressed_header->total_scaled_nodes);

			real tolerance_scale = 0.85f;

			if (animation->frame_info_type == 0)
			{
				tolerance_scale = 0.75f;

				char const *animation_name = string_id_get_string_const(animation->name);
				char const *idle_name = string_id_get_string_const(_string_id_idle);

				if (strstr(animation_name, idle_name))
				{
					tolerance_scale = 0.5f;
				}
			}

			for (long node_index = 0; node_index < graph->get_node_count(); node_index++)
			{
				if (animation_data.node_contains_animated_scale_data((short)node_index))
				{
					long first_key_index = scale_key_times.count;

					find_scale_keys(graph, animation, workspace, node_index, tolerance_scale, FLAG(_orientation_component_scale), &scale_key_times, &scale_key_payloads);
					long key_count = scale_key_times.count - first_key_index;
					long key_count_and_first_key_index = key_count | (first_key_index << KEYFRAME_KEY_COUNT_BITS);

					scale_key_data.element(scale_index++) = key_count_and_first_key_index;
				}

				if (animation_data.node_contains_animated_rotation_data((short)node_index))
				{
					long first_key_index = rotation_key_times.count;

					find_rotation_keys(graph, animation, workspace, node_index, tolerance_scale, FLAG(_orientation_component_rotation), &rotation_key_times, &rotation_key_payloads);
					long key_count = rotation_key_times.count - first_key_index;
					long key_count_and_first_key_index = key_count | (first_key_index << KEYFRAME_KEY_COUNT_BITS);

					rotation_key_data.element(rotation_index++) = key_count_and_first_key_index;
				}

				if (animation_data.node_contains_animated_translation_data((short)node_index))
				{
					long first_key_index = translation_key_times.count;

					find_translation_keys(graph, animation, workspace, node_index, tolerance_scale, FLAG(_orientation_component_translation), &translation_key_times, &translation_key_payloads);
					long key_count = translation_key_times.count - first_key_index;
					long key_count_and_first_key_index = key_count | (first_key_index << KEYFRAME_KEY_COUNT_BITS);

					translation_key_data.element(translation_index++) = key_count_and_first_key_index;
				}
			}

			delete_compression_workspace(graph, animation, workspace);

			packed_rotation_key_times.resize(rotation_key_times.count);

			for (index = 0; index < rotation_key_times.count; index++)
			{
				packed_rotation_key_times.element(index) = (t_time)rotation_key_times.element(index);
			}

			packed_translation_key_times.resize(translation_key_times.count);

			for (index = 0; index < translation_key_times.count; index++)
			{
				packed_translation_key_times.element(index) = (t_time)translation_key_times.element(index);
			}

			packed_scale_key_times.resize(scale_key_times.count);

			for (index = 0; index < scale_key_times.count; index++)
			{
				packed_scale_key_times.element(index) = (t_time)scale_key_times.element(index);
			}

			s_keyframe_codec_header header;

			compressed_data->resize(sizeof(header));
			csmemset(&header, 0, sizeof(header));
			csmemcpy(&header, uncompressed_header, sizeof(s_animation_codec_header));

			compressed_data->append(rotation_key_data.get_elements(), rotation_key_data.get_size_in_bytes());
			header.translation_offset = compressed_data->count;
			compressed_data->append(translation_key_data.get_elements(), translation_key_data.get_size_in_bytes());
			header.scale_offset = compressed_data->count;
			compressed_data->append(scale_key_data.get_elements(), scale_key_data.get_size_in_bytes());
			header.rotation_key_time_offset = compressed_data->count;
			compressed_data->append(packed_rotation_key_times.get_elements(), packed_rotation_key_times.get_size_in_bytes());
			header.translation_key_time_offset = compressed_data->count;
			compressed_data->append(packed_translation_key_times.get_elements(), packed_translation_key_times.get_size_in_bytes());
			header.scale_key_time_offset = compressed_data->count;
			compressed_data->append(packed_scale_key_times.get_elements(), packed_scale_key_times.get_size_in_bytes());

			unsigned long padding_count = ((compressed_data->count + 7) & ~7) - compressed_data->count;
			byte alignment_padding[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };

			match_assert(KEYFRAME_CODEC_TEMPLATE_H, 487, padding_count>=0 && padding_count<=7);
			compressed_data->append(alignment_padding, padding_count);
			header.rotation_key_payload_offset = compressed_data->count;
			compressed_data->append(rotation_key_payloads.get_elements(), rotation_key_payloads.get_size_in_bytes());

			padding_count = ((compressed_data->count + 3) & ~3) - compressed_data->count;
			match_assert(KEYFRAME_CODEC_TEMPLATE_H, 496, padding_count>=0 && padding_count<=3);
			compressed_data->append(alignment_padding, padding_count);
			header.translation_key_payload_offset = compressed_data->count;
			compressed_data->append(translation_key_payloads.get_elements(), translation_key_payloads.get_size_in_bytes());

			padding_count = ((compressed_data->count + 3) & ~3) - compressed_data->count;
			match_assert(KEYFRAME_CODEC_TEMPLATE_H, 505, padding_count>=0 && padding_count<=3);
			compressed_data->append(alignment_padding, padding_count);
			header.scale_key_payload_offset = compressed_data->count;
			compressed_data->append(scale_key_payloads.get_elements(), scale_key_payloads.get_size_in_bytes());
			csmemcpy(compressed_data->get_elements(), &header, sizeof(header));

			result = true;
		}
#endif

		return result;
	}

	static bool reverse_keyfinder_compress_animation(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, animation_codec_buffer *compressed_data)
	{
		bool result = false;

#ifdef TAG_BUILD
		if (sizeof(t_time) == sizeof(byte) && animation->frame_count > UNSIGNED_CHAR_MAX)
		{
			return false;
		}

		if (sizeof(t_time) == sizeof(word) && animation->frame_count <= UNSIGNED_CHAR_MAX)
		{
			return false;
		}

		if (animation->frame_count < 2)
		{
			return false;
		}

		c_animation_data animation_data;

		animation->get_local_animation_data(&animation_data);

		if (animation_data.contains_uncompressed_data())
		{
			s_animation_codec_header const *uncompressed_header = (s_animation_codec_header const *)animation_data.get_uncompressed_data();
			array_template<unsigned long> rotation_key_data;
			array_template<word> rotation_key_times;
			array_template<t_rotation> rotation_key_payloads;
			array_template<unsigned long> translation_key_data;
			array_template<word> translation_key_times;
			array_template<t_translation> translation_key_payloads;
			array_template<unsigned long> scale_key_data;
			array_template<word> scale_key_times;
			array_template<t_scale> scale_key_payloads;
			array_template<t_time> packed_rotation_key_times;
			array_template<t_time> packed_translation_key_times;
			array_template<t_time> packed_scale_key_times;

			rotation_key_data.resize(0);
			translation_key_data.resize(0);
			scale_key_data.resize(0);
			rotation_key_times.resize(0);
			rotation_key_payloads.resize(0);
			translation_key_times.resize(0);
			translation_key_payloads.resize(0);
			scale_key_times.resize(0);
			scale_key_payloads.resize(0);
			packed_rotation_key_times.resize(0);
			packed_translation_key_times.resize(0);
			packed_scale_key_times.resize(0);

			s_compression_workspace *workspace = new_compression_workspace(graph, animation);
			long rotation_index = uncompressed_header->total_rotated_nodes - 1;
			long translation_index = uncompressed_header->total_translated_nodes - 1;
			long scale_index = uncompressed_header->total_scaled_nodes - 1;
			long index;

			rotation_key_data.resize(uncompressed_header->total_rotated_nodes);
			translation_key_data.resize(uncompressed_header->total_translated_nodes);
			scale_key_data.resize(uncompressed_header->total_scaled_nodes);

			real tolerance_scale = 0.85f;

			if (animation->frame_info_type == 0)
			{
				tolerance_scale = 0.75f;

				char const *animation_name = string_id_get_string_const(animation->name);
				char const *idle_name = string_id_get_string_const(_string_id_idle);

				if (strstr(animation_name, idle_name))
				{
					tolerance_scale = 0.5f;
				}
			}

			for (long node_index = graph->get_node_count() - 1; node_index >= 0; node_index--)
			{
				if (animation_data.node_contains_animated_scale_data((short)node_index))
				{
					long first_key_index = scale_key_times.count;

					find_scale_keys(graph, animation, workspace, node_index, tolerance_scale, 0, &scale_key_times, &scale_key_payloads);
					long key_count = scale_key_times.count - first_key_index;
					long key_count_and_first_key_index = key_count | (first_key_index << KEYFRAME_KEY_COUNT_BITS);

					scale_key_data.element(scale_index--) = key_count_and_first_key_index;
				}

				if (animation_data.node_contains_animated_rotation_data((short)node_index))
				{
					long first_key_index = rotation_key_times.count;

					find_rotation_keys(graph, animation, workspace, node_index, tolerance_scale, 0, &rotation_key_times, &rotation_key_payloads);
					long key_count = rotation_key_times.count - first_key_index;
					long key_count_and_first_key_index = key_count | (first_key_index << KEYFRAME_KEY_COUNT_BITS);

					rotation_key_data.element(rotation_index--) = key_count_and_first_key_index;
				}

				if (animation_data.node_contains_animated_translation_data((short)node_index))
				{
					long first_key_index = translation_key_times.count;

					find_translation_keys(graph, animation, workspace, node_index, tolerance_scale, 0, &translation_key_times, &translation_key_payloads);
					long key_count = translation_key_times.count - first_key_index;
					long key_count_and_first_key_index = key_count | (first_key_index << KEYFRAME_KEY_COUNT_BITS);

					translation_key_data.element(translation_index--) = key_count_and_first_key_index;
				}
			}

			delete_compression_workspace(graph, animation, workspace);

			packed_rotation_key_times.resize(rotation_key_times.count);

			for (index = 0; index < rotation_key_times.count; index++)
			{
				packed_rotation_key_times.element(index) = (t_time)rotation_key_times.element(index);
			}

			packed_translation_key_times.resize(translation_key_times.count);

			for (index = 0; index < translation_key_times.count; index++)
			{
				packed_translation_key_times.element(index) = (t_time)translation_key_times.element(index);
			}

			packed_scale_key_times.resize(scale_key_times.count);

			for (index = 0; index < scale_key_times.count; index++)
			{
				packed_scale_key_times.element(index) = (t_time)scale_key_times.element(index);
			}

			s_keyframe_codec_header header;

			compressed_data->resize(sizeof(header));
			csmemset(&header, 0, sizeof(header));
			csmemcpy(&header, uncompressed_header, sizeof(s_animation_codec_header));

			compressed_data->append(rotation_key_data.get_elements(), rotation_key_data.get_size_in_bytes());
			header.translation_offset = compressed_data->count;
			compressed_data->append(translation_key_data.get_elements(), translation_key_data.get_size_in_bytes());
			header.scale_offset = compressed_data->count;
			compressed_data->append(scale_key_data.get_elements(), scale_key_data.get_size_in_bytes());
			header.rotation_key_time_offset = compressed_data->count;
			compressed_data->append(packed_rotation_key_times.get_elements(), packed_rotation_key_times.get_size_in_bytes());
			header.translation_key_time_offset = compressed_data->count;
			compressed_data->append(packed_translation_key_times.get_elements(), packed_translation_key_times.get_size_in_bytes());
			header.scale_key_time_offset = compressed_data->count;
			compressed_data->append(packed_scale_key_times.get_elements(), packed_scale_key_times.get_size_in_bytes());

			unsigned long padding_count = ((compressed_data->count + 7) & ~7) - compressed_data->count;
			byte alignment_padding[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };

			match_assert(KEYFRAME_CODEC_TEMPLATE_H, 721, padding_count>=0 && padding_count<=7);
			compressed_data->append(alignment_padding, padding_count);
			header.rotation_key_payload_offset = compressed_data->count;
			compressed_data->append(rotation_key_payloads.get_elements(), rotation_key_payloads.get_size_in_bytes());

			padding_count = ((compressed_data->count + 3) & ~3) - compressed_data->count;
			match_assert(KEYFRAME_CODEC_TEMPLATE_H, 730, padding_count>=0 && padding_count<=3);
			compressed_data->append(alignment_padding, padding_count);
			header.translation_key_payload_offset = compressed_data->count;
			compressed_data->append(translation_key_payloads.get_elements(), translation_key_payloads.get_size_in_bytes());

			padding_count = ((compressed_data->count + 3) & ~3) - compressed_data->count;
			match_assert(KEYFRAME_CODEC_TEMPLATE_H, 739, padding_count>=0 && padding_count<=3);
			compressed_data->append(alignment_padding, padding_count);
			header.scale_key_payload_offset = compressed_data->count;
			compressed_data->append(scale_key_payloads.get_elements(), scale_key_payloads.get_size_in_bytes());
			csmemcpy(compressed_data->get_elements(), &header, sizeof(header));

			result = true;
		}
#endif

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
