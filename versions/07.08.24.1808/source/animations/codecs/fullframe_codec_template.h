#ifndef __FULLFRAME_CODEC_TEMPLATE_H__
#define __FULLFRAME_CODEC_TEMPLATE_H__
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

/* ---------- constants */

#define FULLFRAME_CODEC_TEMPLATE_H "e:\\h2v\\main\\source\\animations\\codecs\\fullframe_codec_template.h"

/* ---------- forward declarations */

class c_model_animation;
class c_model_animation_graph;

/* ---------- classes */

/* Every node that moves has an orientation for every frame, in quantized form. */
template<typename t_rotation, typename t_translation, typename t_scale>
class c_fullframe_codec_template
{
public:
	static bool compress_animation(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, animation_codec_buffer *compressed_data)
	{
		bool result = false;

#ifdef TAG_BUILD
		long component_index;
		long frame_index;
		long node_index;
		array_template<byte> *buffer = compressed_data;
		c_animation_data animation_data;

		animation->get_local_animation_data(&animation_data);

		if (animation_data.contains_uncompressed_data())
		{
			s_animation_codec_header const *uncompressed_header = (s_animation_codec_header const *)animation_data.get_uncompressed_data();

			buffer->resize(sizeof(s_fullframe_codec_header));

			long translation_offset = 0;
			long scale_offset = 0;
			real_quaternion previous_rotation;

			component_index = 0;

			for (node_index = 0; node_index < animation->node_count; node_index++)
			{
				if (animation_data.node_contains_animated_rotation_data((short)node_index))
				{
					for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
					{
						real_orientation orientation;
						t_rotation compressed_rotation;

						codec_system_decompress_rotation_component(uncompressed_header, component_index, frame_index, frame_index, 1.0f, 0.0f, &orientation);

						if (frame_index > 0)
						{
							real dot_result = quaternions_dot(&previous_rotation, &orientation.rotation);

							if (dot_result < 0.0f)
							{
								orientation.rotation.v.i = -orientation.rotation.v.i;
								orientation.rotation.v.j = -orientation.rotation.v.j;
								orientation.rotation.v.k = -orientation.rotation.v.k;
								orientation.rotation.w = -orientation.rotation.w;
							}
						}

						previous_rotation = orientation.rotation;
						compressed_rotation.compress(&orientation.rotation);

						real_quaternion new_rotation;

						compressed_rotation.decompress(&new_rotation);
						buffer->append(&compressed_rotation, sizeof(compressed_rotation));
					}

					component_index++;
				}
			}

			translation_offset = buffer->count;
			component_index = 0;

			for (node_index = 0; node_index < animation->node_count; node_index++)
			{
				if (animation_data.node_contains_animated_translation_data((short)node_index))
				{
					for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
					{
						real_orientation orientation;
						t_translation compressed_translation;

						codec_system_decompress_translation_component(uncompressed_header, component_index, frame_index, frame_index, 1.0f, 0.0f, &orientation);
						compressed_translation.compress(&orientation.translation);
						buffer->append(&compressed_translation, sizeof(compressed_translation));
					}

					component_index++;
				}
			}

			scale_offset = buffer->count;
			component_index = 0;

			for (node_index = 0; node_index < animation->node_count; node_index++)
			{
				if (animation_data.node_contains_animated_scale_data((short)node_index))
				{
					for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
					{
						real_orientation orientation;
						t_scale compressed_scale;

						codec_system_decompress_scale_component(uncompressed_header, component_index, frame_index, frame_index, 1.0f, 0.0f, &orientation);
						compressed_scale.compress(&orientation.scale);
						buffer->append(&compressed_scale, sizeof(compressed_scale));
					}

					component_index++;
				}
			}

			s_fullframe_codec_header *header = (s_fullframe_codec_header *)buffer->elements;

			csmemset(header, 0, sizeof(s_fullframe_codec_header));
			csmemcpy(header, uncompressed_header, sizeof(s_animation_codec_header));
			header->translation_offset = translation_offset;
			header->scale_offset = scale_offset;
			header->compression_type = codec_index;
			header->rotation_stride = animation->frame_count * sizeof(t_rotation);
			header->translation_stride = animation->frame_count * sizeof(t_translation);
			header->scale_stride = animation->frame_count * sizeof(t_scale);
			result = true;
		}
#endif

		return result;
	}

	static void decompress_rotation()
	{
		t_rotation const *rotation_list = get_node_rotation_list(g_settings.data_header, g_workspace.rotation_node_index);

		rotation_list[g_settings.frame_index_a].interpolate(&rotation_list[g_settings.frame_index_b], g_settings.subframe_time, 1.0f - g_settings.subframe_time, &g_workspace.output->rotation);
	}

	static void fast_decompress_rotation()
	{
		t_rotation const *rotation_list = get_node_rotation_list(g_settings.data_header, g_workspace.rotation_node_index);

		rotation_list[g_settings.frame_index_a].decompress(&g_workspace.output->rotation);
	}

	static void decompress_translation()
	{
		static real_point3d p1;
		static real_point3d p2;
		t_translation const *translation_list = get_node_translation_list(g_settings.data_header, g_workspace.translation_node_index);

		translation_list[g_settings.frame_index_a].decompress(&p1);
		translation_list[g_settings.frame_index_b].decompress(&p2);
		fast_translation_interpolate(&p1, &p2, g_settings.subframe_time, &g_workspace.output->translation);
	}

	static void fast_decompress_translation()
	{
		t_translation const *translation_list = get_node_translation_list(g_settings.data_header, g_workspace.translation_node_index);

		translation_list[g_settings.frame_index_a].decompress(&g_workspace.output->translation);
	}

	static void decompress_scale()
	{
		real s1;
		real s2;
		t_scale const *scale_list = get_node_scale_list(g_settings.data_header, g_workspace.scale_node_index);

		scale_list[g_settings.frame_index_a].decompress(&s1);
		scale_list[g_settings.frame_index_b].decompress(&s2);
		fast_scale_interpolate(s1, s2, g_settings.subframe_time, &g_workspace.output->scale);
	}

	static void fast_decompress_scale()
	{
		t_scale const *scale_list = get_node_scale_list(g_settings.data_header, g_workspace.scale_node_index);

		scale_list[g_settings.frame_index_a].decompress(&g_workspace.output->scale);
	}

private:
	__forceinline static t_rotation const *get_node_rotation_list(s_animation_codec_header const *header, long node)
	{
		match_assert(FULLFRAME_CODEC_TEMPLATE_H, 44, node<header->total_rotated_nodes);

		s_fullframe_codec_header const *local_header = (s_fullframe_codec_header const *)header;

		return (t_rotation const *)((byte const *)(local_header + 1) + node * local_header->rotation_stride);
	}

	__forceinline static t_translation const *get_node_translation_list(s_animation_codec_header const *header, long node)
	{
		match_assert(FULLFRAME_CODEC_TEMPLATE_H, 54, node<header->total_translated_nodes);

		s_fullframe_codec_header const *local_header = (s_fullframe_codec_header const *)header;

		return (t_translation const *)((byte const *)local_header + local_header->translation_offset + node * local_header->translation_stride);
	}

	__forceinline static t_scale const *get_node_scale_list(s_animation_codec_header const *header, long node)
	{
		match_assert(FULLFRAME_CODEC_TEMPLATE_H, 64, node<header->total_scaled_nodes);

		s_fullframe_codec_header const *local_header = (s_fullframe_codec_header const *)header;

		return (t_scale const *)((byte const *)local_header + local_header->scale_offset + node * local_header->scale_stride);
	}
};

/* ---------- inline code */

#ifdef _XBOX
template<>
inline void c_fullframe_codec_template<c_raw_data_wrapper<real_quaternion>, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> >::decompress_rotation()
{
	real_quaternion const *rotation_list = (real_quaternion const *)get_node_rotation_list(g_settings.data_header, g_workspace.rotation_node_index);

	fast_short_arc_quaternion_interpolate_and_normalize(&rotation_list[g_settings.frame_index_a], &rotation_list[g_settings.frame_index_b], g_settings.subframe_time, &g_workspace.output->rotation);
}
#endif

#endif // __FULLFRAME_CODEC_TEMPLATE_H__
