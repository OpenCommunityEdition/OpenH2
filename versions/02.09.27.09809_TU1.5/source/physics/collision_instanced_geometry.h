#ifndef __COLLISION_INSTANCED_GEOMETRY_H__
#define __COLLISION_INSTANCED_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct collision_result;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

bool collision_instanced_geometry_cluster_test_vector(long cluster_index, unsigned long flags, unsigned long bsp_flags, real_point3d const *point, real_vector3d const *vector, collision_result *collision);

#endif // __COLLISION_INSTANCED_GEOMETRY_H__
