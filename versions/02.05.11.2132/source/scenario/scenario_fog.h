#ifndef __SCENARIO_FOG_H__
#define __SCENARIO_FOG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_render_fog_runtime_screen_use_sky_interpolator_bit = 0
};

/* render_fog.planar_mode */
enum
{
	_render_fog_planar_mode_none = 0,
	_render_fog_planar_mode_surface,
	_render_fog_planar_mode_immersed
};

enum
{
	_fog_definition_is_water_bit = 0,
	_fog_definition_atmosphere_dominant_bit,
	_fog_definition_screen_effect_only_bit,
	NUMBER_OF_FOG_DEFINITION_FLAGS
};

enum
{
	_render_planar_fog_mode_off = 0,
	_render_planar_fog_mode_on,
	_render_planar_fog_mode_fully_fogged
};

/* ---------- forward declarations */

struct fog_screen;

/* ---------- types */

struct render_fog
{
	word fog_definition_flags;
	word runtime_flags;
	real_rgb_color atmospheric_color;
	real atmospheric_maximum_density;
	real atmospheric_minimum_distance;
	real atmospheric_maximum_distance;
	long planar_mode;
	real_plane3d plane;
	real_rgb_color planar_color;
	real planar_maximum_density;
	real planar_maximum_distance;
	real planar_maximum_depth;
	real_vector3d planar_eye_offset;
	fog_screen const *screen;
	real screen_external_intensity;
};

#endif // __SCENARIO_FOG_H__
