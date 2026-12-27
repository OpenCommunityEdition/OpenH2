#ifndef __FULLFRAME_CODEC_TEMPLATE_H__
#define __FULLFRAME_CODEC_TEMPLATE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "animations/codecs/compression_tools.h"
#include "animations/codecs/quantized_data_types.h"

/* ---------- constants */

#define FULLFRAME_CODEC_TEMPLATE_H "..\\..\\source\\animations\\codecs\\fullframe_codec_template.h"

/* ---------- forward declarations */

class c_model_animation;
class c_model_animation_graph;

/* ---------- classes */

/* Every node that moves has an orientation for every frame, in quantized form. */
template<typename t_rotation, typename t_translation, typename t_scale>
class c_fullframe_codec_template
{
public:
	static bool compress_animation(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, void *buffer)
	{
		bool result = false;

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
	static __forceinline t_rotation const *get_node_rotation_list(s_animation_codec_header const *header, long node)
	{
		match_assert(FULLFRAME_CODEC_TEMPLATE_H, 44, node<header->total_rotated_nodes);

		s_fullframe_codec_header const *local_header = (s_fullframe_codec_header const *)header;

		return (t_rotation const *)((byte const *)(local_header + 1) + node * local_header->rotation_stride);
	}

	static __forceinline t_translation const *get_node_translation_list(s_animation_codec_header const *header, long node)
	{
		match_assert(FULLFRAME_CODEC_TEMPLATE_H, 54, node<header->total_translated_nodes);

		s_fullframe_codec_header const *local_header = (s_fullframe_codec_header const *)header;

		return (t_translation const *)((byte const *)local_header + local_header->translation_offset + node * local_header->translation_stride);
	}

	static __forceinline t_scale const *get_node_scale_list(s_animation_codec_header const *header, long node)
	{
		match_assert(FULLFRAME_CODEC_TEMPLATE_H, 64, node<header->total_scaled_nodes);

		s_fullframe_codec_header const *local_header = (s_fullframe_codec_header const *)header;

		return (t_scale const *)((byte const *)local_header + local_header->scale_offset + node * local_header->scale_stride);
	}
};

/* ---------- inline code */

template<>
inline void c_fullframe_codec_template<c_raw_data_wrapper<real_quaternion>, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> >::decompress_rotation()
{
	real_quaternion const *rotation_list = (real_quaternion const *)get_node_rotation_list(g_settings.data_header, g_workspace.rotation_node_index);

	fast_short_arc_quaternion_interpolate_and_normalize(&rotation_list[g_settings.frame_index_a], &rotation_list[g_settings.frame_index_b], g_settings.subframe_time, &g_workspace.output->rotation);
}

#endif // __FULLFRAME_CODEC_TEMPLATE_H__
