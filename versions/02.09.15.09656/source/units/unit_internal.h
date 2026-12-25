#ifndef __UNIT_INTERNAL_H__
#define __UNIT_INTERNAL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"

/* ---------- types */

struct s_unit_player_melee_damage_target
{
	long object_index;
	long breakable_surface_index;
	long instanced_geometry_instance_index;
	long surface_index;
	c_global_material_type global_material_type;
	real scale;
	byte damage_reporting_info;
};

#endif // __UNIT_INTERNAL_H__
