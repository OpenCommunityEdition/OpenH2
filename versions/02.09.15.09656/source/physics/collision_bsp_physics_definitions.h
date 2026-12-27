#ifndef __COLLISION_BSP_PHYSICS_DEFINITIONS_H__
#define __COLLISION_BSP_PHYSICS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_shapes.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/tag_groups.h"

#include <hkcollide2/shape/convexwelder/hkConvexWelderShape.h>

/* ---------- forward declarations */

struct collision_bsp;

/* ---------- classes */

class c_convex_welder_shape :
	public hkConvexWelderShape
{
public:
	c_convex_welder_shape(bool finish, hkBvTreeShape const *bv_tree_shape);
};

/* ---------- types */

struct s_collision_bsp_physics_definition
{
	c_collision_geometry_shape collision_geometry_shape;
	c_convex_welder_shape convex_welder_shape;
	c_mopp_bv_tree_shape mopp_bv_tree_shape;
	tag_data mopp_code_data;
};

/* ---------- prototypes */

void collision_bsp_physics_fixup(s_collision_bsp_physics_definition *collision_bsp_physics_definition, collision_bsp const *bsp);

#endif // __COLLISION_BSP_PHYSICS_DEFINITIONS_H__
