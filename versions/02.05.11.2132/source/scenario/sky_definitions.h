#ifndef __SKY_DEFINITIONS_H__
#define __SKY_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_SHADER_FUNCTIONS_PER_SKY = 8,
	MAXIMUM_ANIMATIONS_PER_SKY = 8,
	MAXIMUM_LENS_FLARES_PER_SKY = 8,
	MAXIMUM_LIGHTS_PER_SKY = MAXIMUM_LENS_FLARES_PER_SKY,
	MAXIMUM_CUBEMAPS_PER_SKY = 1
};

/* sky.flags */
enum
{
	_sky_fixed_in_worldspace_bit = 0,
	_sky_depreciated_bit,
	_sky_casts_light_from_below_bit,
	_sky_disabled_in_lightmaps_bit,
	NUMBER_OF_SKY_FLAGS
};

/* sky_radiosity_light.flags */
enum
{
	_sky_radiosity_light_affects_exteriors_bit = 0,
	_sky_radiosity_light_affects_interiors_bit,
	_sky_radiosity_light_direct_illumination_in_lightmaps_bit,
	_sky_radiosity_light_indirect_illumination_in_lightmaps_bit,
	NUMBER_OF_SKY_RADIOSITY_LIGHT_FLAGS
};

/* ---------- macros */

#define sky_definition_get(index) ((sky *)tag_get(SKY_DEFINITION_TAG, index))

/* ---------- types */

struct sky_atmospheric_fog
{
	real_rgb_color color;
	real unused[2];
	real maximum_density;
	real z_near;
	real z_far;
};

struct sky_shader_function
{
	word pad;
	short runtime_global_function_index;
	char global_function_name[32];
};

struct sky_animation
{
	short animation_index;
	word pad;
	real period;
	long unused[7];
};

struct sky_radiosity_light
{
	unsigned long flags;
	real_rgb_color color;
	real power;
	real test_distance;
	long unused;
	real_euler_angles2d direction;
	real diameter;
};

struct sky_cube_map
{
	tag_reference bitmap_group;
};

struct sky_light
{
	tag_reference lens_flare;
	char lens_flare_marker_name[32];
	long unused[7];
	sky_radiosity_light radiosity;
};

struct sky
{
	tag_reference model;
	tag_reference animation_graph;
	unsigned long flags;
	real model_scale;
	real movement_scale;
	tag_block cube_maps;                          /* sky_cube_map */
	real_rgb_color radiosity_indoor_ambient_color;
	real radiosity_indoor_ambient_power;
	real_rgb_color radiosity_outdoor_ambient_color;
	real radiosity_outdoor_ambient_power;
	sky_atmospheric_fog outdoor_fog;
	sky_atmospheric_fog indoor_fog;
	tag_reference indoor_fog_plane;               /* fog_definition */
	long unused2[1];
	tag_block shader_functions;                   /* sky_shader_function */
	tag_block animations;                         /* sky_animation */
	tag_block lights;                             /* sky_light */
};

#endif // __SKY_DEFINITIONS_H__
