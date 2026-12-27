#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "animations/codecs/compression_tools.h"
#include "animations/codecs/uncompressed_animated_data_codec.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\codecs\\uncompressed_animated_data_codec.cpp"

/* ---------- private code */

static inline real_quaternion const *get_node_rotation_list(s_animation_codec_header const *header, long node)
{
	match_assert(THIS_FILE, 17, node<header->total_rotated_nodes);

	s_fullframe_codec_header const *local_header = (s_fullframe_codec_header const *)header;

	return (real_quaternion const *)((byte const *)(local_header + 1) + node * local_header->rotation_stride);
}

static inline real_point3d const *get_node_translation_list(s_animation_codec_header const *header, long node)
{
	match_assert(THIS_FILE, 26, node<header->total_translated_nodes);

	s_fullframe_codec_header const *local_header = (s_fullframe_codec_header const *)header;

	return (real_point3d const *)((byte const *)local_header + local_header->translation_offset + node * local_header->translation_stride);
}

static inline real const *get_node_scale_list(s_animation_codec_header const *header, long node)
{
	match_assert(THIS_FILE, 35, node<header->total_scaled_nodes);

	s_fullframe_codec_header const *local_header = (s_fullframe_codec_header const *)header;

	return (real const *)((byte const *)local_header + local_header->scale_offset + node * local_header->scale_stride);
}

/* ---------- public code */

void c_uncompressed_animated_data_codec::decompress_rotation()
{
	real_quaternion const *rotation_list = get_node_rotation_list(g_settings.data_header, g_workspace.rotation_node_index);

	g_workspace.output->rotation = rotation_list[g_settings.frame_index_a];
}

void c_uncompressed_animated_data_codec::fast_decompress_rotation()
{
	real_quaternion const *rotation_list = get_node_rotation_list(g_settings.data_header, g_workspace.rotation_node_index);

	g_workspace.output->rotation = rotation_list[g_settings.frame_index_a];
}

void c_uncompressed_animated_data_codec::decompress_translation()
{
	real_point3d const *translation_list = get_node_translation_list(g_settings.data_header, g_workspace.translation_node_index);

	g_workspace.output->translation = translation_list[g_settings.frame_index_a];
}

void c_uncompressed_animated_data_codec::fast_decompress_translation()
{
	real_point3d const *translation_list = get_node_translation_list(g_settings.data_header, g_workspace.translation_node_index);

	g_workspace.output->translation = translation_list[g_settings.frame_index_a];
}

void c_uncompressed_animated_data_codec::decompress_scale()
{
	real const *scale_list = get_node_scale_list(g_settings.data_header, g_workspace.scale_node_index);

	g_workspace.output->scale = scale_list[g_settings.frame_index_a];
}

void c_uncompressed_animated_data_codec::fast_decompress_scale()
{
	real const *scale_list = get_node_scale_list(g_settings.data_header, g_workspace.scale_node_index);

	g_workspace.output->scale = scale_list[g_settings.frame_index_a];
}
