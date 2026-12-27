#ifndef __LENS_FLARE_DEFINITIONS_H__
#define __LENS_FLARE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_lens_flare_flags
{
	_lens_flare_sun_bit = 0,
	_lens_flare_no_occlusion_test_bit,
	_lens_flare_only_render_in_first_person_bit,
	_lens_flare_only_render_in_third_person_bit,
	_lens_flare_fade_in_more_quickly_bit,
	_lens_flare_fade_out_more_quickly_bit,
	_lens_flare_scale_by_marker_bit,
	k_lens_flare_flag_count
};

enum e_lens_flare_runtime_flags
{
	_lens_flare_runtime_uses_function_input_bit = 0
};

enum e_lens_flare_occlusion_offset_direction
{
	_lens_flare_occlusion_offset_toward_viewer = 0,
	_lens_flare_occlusion_offset_marker_forward,
	_lens_flare_occlusion_offset_none,
	k_lens_flare_occlusion_offset_count
};

enum e_lens_flare_occlusion_inner_radius_scale
{
	_lens_flare_occlusion_inner_radius_scale_none = 0,
	_lens_flare_occlusion_inner_radius_scale_half,
	_lens_flare_occlusion_inner_radius_scale_quarter,
	_lens_flare_occlusion_inner_radius_scale_eighth,
	_lens_flare_occlusion_inner_radius_scale_sixteenth,
	_lens_flare_occlusion_inner_radius_scale_thirty_second,
	_lens_flare_occlusion_inner_radius_scale_sixty_fourth,
	k_lens_flare_occlusion_inner_radius_scale_count
};

enum e_lens_flare_corona_rotation_function
{
	_lens_flare_corona_rotation_function_none = 0,
	_lens_flare_corona_rotation_function_eye_in_light_space,
	_lens_flare_corona_rotation_function_light_in_eye_space,
	_lens_flare_corona_rotation_function_eye_to_light_in_light_space,
	_lens_flare_corona_rotation_function_eye_to_light_in_eye_space,
	k_lens_flare_corona_rotation_function_count
};

enum e_lens_flare_animation_flags
{
	_lens_flare_animation_synchronized_bit = 0,
	k_lens_flare_animation_flag_count
};

enum e_lens_flare_reflection_flags
{
	_lens_flare_reflection_rotate_from_center_of_screen_bit = 0,
	_lens_flare_reflection_radius_scaled_by_distance_bit,
	_lens_flare_reflection_radius_scaled_by_occlusion_bit,
	_lens_flare_reflection_occluded_by_solid_objects_bit,
	_lens_flare_reflection_ignore_external_color_bit,
	_lens_flare_reflection_not_affected_by_inner_occlusion_bit,
	k_lens_flare_reflection_flag_count
};

/* ---------- types */

struct s_lens_flare_reflection
{
	word flags;
	word pad;
	short bitmap_index;
	word bitmap_pad;
	real offset;
	real rotation_offset;
	real radius_lower_bounds;
	real radius_upper_bounds;
	real brightness_lower_bounds;
	real brightness_upper_bounds;
	real modulation_factor;
	real_rgb_color tint_color;
};

struct s_lens_flare_definition
{
	real falloff_angle;
	real cutoff_angle;
	real runtime_cosine_falloff_angle;
	real runtime_cosine_cutoff_angle;
	real occlusion_radius;
	short occlusion_offset_direction;
	short occlusion_inner_radius_scale_enum;
	real near_fade_distance;
	real far_fade_distance;
	tag_reference bitmap;
	word flags;
	word runtime_flags;
	short corona_rotation_function;
	word corona_rotation_pad;
	real corona_rotation_function_scale;
	real_vector2d corona_radius_scale;
	short effect_falloff_function;
	word effect_pad;

	/* s_lens_flare_reflection */
	tag_block reflections;

	word animation_flags;
	word animation_pad;

	/* c_function_definition, one at most */
	tag_block time_brightness_animation;
	tag_block time_color_animation;
	tag_block time_rotation_animation;
};

#endif // __LENS_FLARE_DEFINITIONS_H__
