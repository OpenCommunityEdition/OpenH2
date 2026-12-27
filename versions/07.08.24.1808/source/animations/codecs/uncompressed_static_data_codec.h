#ifndef __UNCOMPRESSED_STATIC_DATA_CODEC_H__
#define __UNCOMPRESSED_STATIC_DATA_CODEC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "animations/codecs/compression_tools.h"
#include "animations/codecs/quantized_data_types.h"

/* ---------- constants */

#define UNCOMPRESSED_STATIC_DATA_CODEC_H "e:\\h2v\\main\\source\\animations\\codecs\\uncompressed_static_data_codec.h"

/* ---------- classes */

/* Every node has one orientation, whatever the frame is. */
class c_uncompressed_static_data_codec
{
public:
	__forceinline static void decompress_rotation()
	{
		c_quantized_quaternion_8byte const *rotation = get_node_rotation_list(g_settings.data_header, g_workspace.rotation_node_index);

		rotation->decompress(&g_workspace.output->rotation);
	}

	static void fast_decompress_rotation()
	{
		c_quantized_quaternion_8byte const *rotation = get_node_rotation_list(g_settings.data_header, g_workspace.rotation_node_index);

		rotation->decompress(&g_workspace.output->rotation);
	}

	__forceinline static void decompress_translation()
	{
		g_workspace.output->translation = *get_node_translation_list(g_settings.data_header, g_workspace.translation_node_index);
	}

	static void fast_decompress_translation()
	{
		g_workspace.output->translation = *get_node_translation_list(g_settings.data_header, g_workspace.translation_node_index);
	}

	__forceinline static void decompress_scale()
	{
		g_workspace.output->scale = *get_node_scale_list(g_settings.data_header, g_workspace.scale_node_index);
	}

	static void fast_decompress_scale()
	{
		g_workspace.output->scale = *get_node_scale_list(g_settings.data_header, g_workspace.scale_node_index);
	}

private:
	__forceinline static c_quantized_quaternion_8byte const *get_node_rotation_list(s_animation_codec_header const *header, long node)
	{
		match_assert(UNCOMPRESSED_STATIC_DATA_CODEC_H, 42, node<header->total_rotated_nodes);

		return (c_quantized_quaternion_8byte const *)((s_fullframe_codec_header const *)header + 1) + node;
	}

	__forceinline static real_point3d const *get_node_translation_list(s_animation_codec_header const *header, long node)
	{
		match_assert(UNCOMPRESSED_STATIC_DATA_CODEC_H, 50, node<header->total_translated_nodes);

		return (real_point3d const *)((byte const *)header + header->translation_offset) + node;
	}

	__forceinline static real const *get_node_scale_list(s_animation_codec_header const *header, long node)
	{
		match_assert(UNCOMPRESSED_STATIC_DATA_CODEC_H, 58, node<header->total_scaled_nodes);

		return (real const *)((byte const *)header + header->scale_offset) + node;
	}
};

#endif // __UNCOMPRESSED_STATIC_DATA_CODEC_H__
