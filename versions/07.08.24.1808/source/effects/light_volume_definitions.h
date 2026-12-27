#ifndef __LIGHT_VOLUME_DEFINITIONS_H__
#define __LIGHT_VOLUME_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* s_light_volume.flags */
enum
{
	_light_volume_force_linear_radius_function_bit = 0,
	_light_volume_force_linear_offsets_bit,
	_light_volume_force_differential_evaluation_bit,
	_light_volume_fuzzy_bit,
	_light_volume_not_scaled_by_event_duration_bit,
	_light_volume_scaled_by_marker_bit
};

/* s_light_volume.runtime_flags */
enum
{
	_light_volume_runtime_exponential_radius_bit = 0,
	_light_volume_runtime_linear_offsets_bit
};

enum
{
	k_light_volume_offset_function_count = 2
};

/* ---------- types */

struct s_light_volume_aspect
{
	c_function_definition along_axis;
	c_function_definition away_from_axis;
	real parallel_scale;
	real parallel_threshold_angle;
	real parallel_exponent;
};

struct s_light_volume_runtime_offset
{
	real parallel;
	real perpendicular;
};

/* What the iterations for one row of the runtime offsets came to */
struct s_light_volume_runtime_offset_results
{
	byte unknown0[0x8];
	long iterations;
	byte unknownC[0x4];
	real maximum_delta;
	real maximum_error;
};

struct s_light_volume
{
	unsigned long flags;
	tag_reference bitmap;
	long sprite_count;
	c_function_definition offset_function;
	c_function_definition radius_function;
	c_function_definition brightness_function;
	c_function_definition color_function;
	c_function_definition facing_function;

	/* s_light_volume_aspect */
	tag_block aspect;

	real radius_fraction_minimum;
	real x_step_exponent;
	long x_buffer_length;
	long x_buffer_spacing;
	long x_buffer_min_iterations;
	long x_buffer_max_iterations;
	real x_delta_maximum_error;
	unsigned long runtime_flags;

	/* s_light_volume_runtime_offset */
	tag_block runtime_offsets;

	/* one for each row of the runtime offsets */
	s_light_volume_runtime_offset_results runtime_offset_results[k_light_volume_offset_function_count];
};

struct s_light_volume_definition
{
	real falloff_distance_from_camera;
	real cutoff_distance_from_camera;

	/* s_light_volume */
	tag_block volumes;
};

#endif // __LIGHT_VOLUME_DEFINITIONS_H__
