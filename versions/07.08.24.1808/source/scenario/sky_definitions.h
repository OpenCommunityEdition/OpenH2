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
#ifdef TAG_BUILD
	_sky_fixed_in_worldspace_bit = 0,
#endif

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

#ifdef TAG_BUILD
struct s_sky_cubemap
{
	tag_reference bitmap;
	real power_scale;
};
#endif

struct s_sky_definition
{
	tag_reference render_model;
	tag_reference animation_graph;
	unsigned long flags;
	real render_model_scale;
	real movement_scale;
	tag_block cubemaps;                           /* s_sky_cubemap */
	real_rgb_color indoor_ambient_color;
	byte pad2[4];
	real_rgb_color outdoor_ambient_color;
	byte pad3[4];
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
	tag_block animations;                         /* s_sky_animation */
	byte pad4[12];
	real_rgb_color clear_color;
};

struct s_sky_radiosity_light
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

#ifdef TAG_BUILD
struct s_sky_animation
{
	short animation_index;
	word pad;
	real period;
	byte unused[28];
};
#endif

#endif // __SKY_DEFINITIONS_H__
