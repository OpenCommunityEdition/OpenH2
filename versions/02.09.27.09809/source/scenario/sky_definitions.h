#ifndef __SKY_DEFINITIONS_H__
#define __SKY_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "math/color_math.h"

/* ---------- constants */

enum e_sky_flags
{
	/* a cluster that only sees the sky does not get its fog */
	_sky_no_fog_when_only_visible_bit = 4,
	_sky_clear_color_bit
};

/* ---------- types */

struct s_sky_atmospheric_fog
{
	real_rgb_color color;
	real maximum_density;
	real start_distance;
	real opaque_distance;
};

struct s_sky_fog
{
	real_rgb_color color;
	real density;
};

struct s_sky_light_fog
{
	s_sky_atmospheric_fog fog;
	real inner_angle;
	real outer_angle;
	real atmospheric_fog_influence;
	real secondary_fog_influence;
	real sky_fog_influence;
};

struct s_sky_light
{
	real_vector3d direction_vector;
	real_euler_angles2d direction;
	tag_reference lens_flare;
	tag_block fog;
	tag_block opposite_fog;
	tag_block radiosity;
};

struct s_sky_definition
{
	tag_reference render_model;
	byte unknown8[8];
	unsigned long flags;
	real render_model_scale;
	real movement_scale;
	byte unknown1c[24];
	real_rgb_color outdoor_ambient_color;
	byte unknown40[4];
	real maximum_fog_distance;
	tag_block atmospheric_fog;
	tag_block secondary_fog;
	tag_block sky_fog;
	tag_block patchy_fog;
	real bloom_override_amount;
	real bloom_override_threshold;
	real bloom_override_brightness;
	real bloom_override_gamma_power;
	tag_block lights;
	real global_sky_rotation;
	tag_block shader_functions;
	byte unknown8c[20];
	real_rgb_color clear_color;
};

struct s_sky_light_radiosity
{
	unsigned long flags;
	real_rgb_color color;
	real power;
	real test_distance;
	byte unknown18[12];
	real diameter;
};

struct s_sky_shader_function
{
	byte unknown0[4];
	char global_function_name[32];
};

#endif // __SKY_DEFINITIONS_H__
