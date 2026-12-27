#ifndef __CREATE_TOOL_CURSOR_H__
#define __CREATE_TOOL_CURSOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum e_editor_collision_flag
{
	_editor_collision_back_facing_surfaces_bit = 0
};

/* ---------- structures */

struct collision_result;

/* ---------- prototypes */

bool editor_collision_test_vector(real_point3d const *point, real_vector3d const *vector, unsigned long flags, collision_result *collision);
void editor_get_inverse_transform_point(real_point2d const *cursor_pos, real_point3d *world_pos, real_vector3d *world_vec);
real editor_get_world_size(real_point3d const &position, real minimum_size, real size);
bool editor_get_cursor_world_point(real_point2d const *cursor_pos, real_point3d *world_pos);
bool editor_get_cursor_world_point_from_lparam(long lparam, real_point3d *world_pos);

#endif // __CREATE_TOOL_CURSOR_H__
