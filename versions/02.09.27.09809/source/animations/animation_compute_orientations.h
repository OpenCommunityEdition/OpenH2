#ifndef __ANIMATION_COMPUTE_ORIENTATIONS_H__
#define __ANIMATION_COMPUTE_ORIENTATIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_id.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_blend_methods
{
	k_no_blend = 0,
	k_interpolate_blend,
	k_overlay_blend,
	k_weighted_overlay_blend,
	k_object_space_correction_blend,
	k_total_blend_methods
};

enum e_remap_settings
{
	k_no_remapping = 0,
	k_remap_nodes,
	k_remap_nodes_root_translation_and_scale_only,
	k_total_remap_settings
};

/* ---------- macros */

/* the SSE code of the Xbox wants its orientations on 16 bytes */
#ifdef _XBOX
#define ORIENTATION_ALIGN __declspec(align(16))
#else
#define ORIENTATION_ALIGN
#endif

/* ---------- forward declarations */

class c_animation_data;
class c_model_animation;
class c_model_animation_graph;
struct animation_aiming_screen_bounds;
struct s_animation_inheritence;

/* ---------- types */

typedef void (*codec_component_decompressor)();

/* the header in front of every block of animation data, compressed or not */
struct s_animation_codec_header
{
	byte compression_type;
	byte total_rotated_nodes;
	byte total_translated_nodes;
	byte total_scaled_nodes;
	real error_value;
	real compression_rate;
	unsigned long translation_offset;
	unsigned long scale_offset;
};

struct s_codec_component_decompressor_set
{
	codec_component_decompressor component[k_total_orientation_components];
};

/* what is decompressed: the arguments of the decompressors, which take none */
struct s_compute_node_orientation_settings
{
	long blend_method;
	long remap_setting;
	bool subframe_accurate;
	long total_source_nodes;
	long total_destination_nodes;
	long frame_index_a;
	long frame_index_b;
	real subframe_time;
	real blend_weight;
	c_model_animation const *animation;
	s_animation_inheritence const *node_remap_data;
	c_static_flags<k_max_nodes_per_animation> const *destination_node_mask;
	s_animation_codec_header const *data_header;
	s_codec_component_decompressor_set decompressors;
	unsigned long const *rotation_bit_flags;
	unsigned long const *translation_bit_flags;
	unsigned long const *scale_bit_flags;
	real_orientation *destination_orientation_list;
	bool dual_frame;
	long dual_frame_index_a;
	long dual_frame_index_b;
	real dual_subframe_time;
	real dual_blend_rate;
};

/* where the decompressors are: the index of the component's data, and the orientation to write */
struct s_compute_node_orientations_workspace
{
	long rotation_node_index;
	long translation_node_index;
	long scale_node_index;
	real_orientation *output;
};

/* ---------- prototypes */

c_static_flags<k_max_nodes_per_animation> const *combine_node_flag_masks(c_static_flags<k_max_nodes_per_animation> const *node_process_mask_0, c_static_flags<k_max_nodes_per_animation> const *node_process_mask_1);
void compute_node_orientations(c_model_animation_graph const *graph, c_animation_id animation_id, long total_nodes, real frame_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list, bool subframe_accurate);
void compute_node_orientations_from_blend_screen(c_model_animation_graph const *graph, c_animation_id animation_id, long total_nodes, real yaw, real pitch, animation_aiming_screen_bounds const *const blend_screen, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list);
void compute_node_orientations_at_fractional_time(c_model_animation_graph const *graph, c_animation_id animation_id, long total_nodes, real fractional_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list);
void compute_base_node_orientations_from_buffer(c_model_animation const *animation, c_animation_data const *animation_data, s_animation_codec_header const *data_header, unsigned long frame_index, unsigned long total_orientations, real_orientation *orientation_list);
void compute_default_node_orientations_from_buffer(c_model_animation const *animation, c_animation_data const *animation_data, s_animation_codec_header const *data_header, unsigned long frame_index, unsigned long total_orientations, real_orientation *orientation_list);

/* ---------- globals */

extern s_compute_node_orientation_settings g_settings;
extern s_compute_node_orientations_workspace g_workspace;

#endif // __ANIMATION_COMPUTE_ORIENTATIONS_H__
