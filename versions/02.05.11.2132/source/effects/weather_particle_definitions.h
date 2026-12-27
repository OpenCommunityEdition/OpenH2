#ifndef __WEATHER_PARTICLE_DEFINITIONS_H__
#define __WEATHER_PARTICLE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define WEATHER_PARTICLE_SYSTEM_DEFINITION_TAG 'rain'

enum
{
	MAXIMUM_NUMBER_OF_WEATHER_PARTICLE_TYPES = 8
};

/* weather_particle_system_definition.flags */
enum
{
	NUMBER_OF_WEATHER_PARTICLE_SYSTEM_FLAGS = 0
};

/* weather_particle_type_definition.flags */
enum
{
	_weather_particle_type_interpolate_hsv_bit = 0,
	_weather_particle_type_interpolate_long_hue_path_bit,
	_weather_particle_type_random_rotation_bit,
	NUMBER_OF_WEATHER_PARTICLE_TYPE_FLAGS
};

enum
{
	_weather_particle_direction_source_velocity = 0,
	_weather_particle_direction_source_acceleration,
	NUMBER_OF_WEATHER_PARTICLE_DIRECTION_SOURCE_TYPES
};

/* ---------- macros */

#define weather_particle_system_definition_get(index) ((weather_particle_system_definition *)tag_get(WEATHER_PARTICLE_SYSTEM_DEFINITION_TAG, index))

/* ---------- types */

struct weather_particle_type_definition
{
	char name[32];
	unsigned long flags;
	real distance_fadein_start;
	real distance_fadein_end;
	real distance_fadeout_start;
	real distance_fadeout_end;
	real height_fadein_start;
	real height_fadein_end;
	real height_fadeout_start;
	real height_fadeout_end;
	long unused[24];
	real particle_count_lower_bound;
	real particle_count_upper_bound;
	tag_reference physics;                        /* point_physics_definition */
	long unused2[4];
	real acceleration_lower_bound;
	real acceleration_upper_bound;
	real acceleration_turning_rate;
	real acceleration_magnitude_rate;
	long unused3[8];
	real radius_lower_bound;
	real radius_upper_bound;
	real animation_rate_lower_bound;
	real animation_rate_upper_bound;
	real rotation_rate_lower_bound;
	real rotation_rate_upper_bound;
	long unused4[8];
	real_argb_color color_lower_bound;
	real_argb_color color_upper_bound;
	real runtime_oo_width;
	long unused5[15];
	tag_reference bitmap;                         /* bitmap_group */
	short direction_render_type;
	short direction_source;
	shader_effect shader;
};

struct weather_particle_system_definition
{
	unsigned long flags;
	long unused[8];
	tag_block particle_types;                     /* weather_particle_type_definition */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_weather_particle_system_reference;
#endif

#endif // __WEATHER_PARTICLE_DEFINITIONS_H__
