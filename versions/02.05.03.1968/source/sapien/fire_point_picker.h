#ifndef __FIRE_POINT_PICKER_H__
#define __FIRE_POINT_PICKER_H__
#pragma once

/* ---------- headers */

#include "sapien/generic_scenario_object_pickers.h"

/* ---------- types */

class scenario_object_collection;
struct firing_position_definition;

class fire_point_picker : public generic_scenario_object_picker_container
{
public:
	fire_point_picker(scenario_object_collection &collection);

	virtual void get_render_sphere(long index, real_point3d *position, real *radius) const;
	virtual void render_object(long index, const real_point3d &camera_position, long selected_type, bool selected, bool highlighted) const;
};

/* ---------- globals */

extern bool render_marker_info;

/* ---------- prototypes */

void fire_position_get_base_color(firing_position_definition *firing_position, real_rgb_color *color);

#endif // __FIRE_POINT_PICKER_H__
