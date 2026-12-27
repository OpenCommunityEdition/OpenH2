#ifndef __CHOCOLATE_MOUNTAIN_H__
#define __CHOCOLATE_MOUNTAIN_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* s_lighting_variables.object_type_flags */
enum
{
	_global_lighting_variables_all_objects_bit = 0,
	_global_lighting_variables_first_object_type_bit
};

/* ---------- types */

struct s_primary_light
{
	real_rgb_color minimum_lightmap_color;
	real_rgb_color maximum_lightmap_color;
	real exclusion_angle_from_up;
	c_function_definition function;
};

struct s_secondary_light
{
	real_rgb_color minimum_lightmap_color;
	real_rgb_color maximum_lightmap_color;
	real_rgb_color minimum_diffuse_color;
	real_rgb_color maximum_diffuse_color;
	real z_axis_rotation;
	c_function_definition function;
};

struct s_ambient_light
{
	real_rgb_color minimum_lightmap_color;
	real_rgb_color maximum_lightmap_color;
	c_function_definition function;
};

struct s_lightmap_shadows
{
	c_function_definition function;
};

struct s_lighting_variables
{
	unsigned long object_type_flags;
	real lightmap_brightness_offset;
	s_primary_light primary_light;
	s_secondary_light secondary_light;
	s_ambient_light ambient_light;
	s_lightmap_shadows lightmap_shadows;
};

struct s_global_lighting_variables
{
	tag_block lighting_variables;                 /* s_lighting_variables */
};

#endif // __CHOCOLATE_MOUNTAIN_H__
