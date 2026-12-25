#ifndef __SCENARIO_LIGHTS_H__
#define __SCENARIO_LIGHTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/devices.h"
#include "objects/object_scenario_definitions.h"

/* ---------- constants */

/* s_scenario_light_datum.flags */
enum
{
	_scenario_light_custom_geometry_bit = 0,
	_scenario_light_unused_bit,
	_scenario_light_cinematic_only_bit,
	NUMBER_OF_SCENARIO_LIGHT_FLAGS
};

enum
{
	_scenario_light_lightmap_type_default = 0,
	_scenario_light_lightmap_type_dynamic,
	_scenario_light_lightmap_type_mixed,
	_scenario_light_lightmap_type_static,
	k_number_of_scenario_light_lightmap_types
};

/* ---------- types */

struct s_scenario_light_datum
{
	short type;
	word flags;
	word lightmap_type;
	word lightmap_flags;
	real lightmap_half_life;
	real lightmap_light_scale;
	real_point3d target_point;
	real width;
	real height_scale;
	real field_of_view;
	real falloff_distance;
	real cutoff_distance;
};

struct s_scenario_light
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_device_datum device;
	s_scenario_light_datum light;
};

#endif // __SCENARIO_LIGHTS_H__
