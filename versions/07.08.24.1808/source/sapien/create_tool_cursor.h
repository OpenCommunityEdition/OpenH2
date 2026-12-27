#ifndef __CREATE_TOOL_CURSOR_H__
#define __CREATE_TOOL_CURSOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum e_editor_collision_flag
{
	_editor_collision_back_facing_surfaces_bit = 0,
	_editor_collision_ignore_objects_bit,
	_editor_collision_ignore_collision_planes_bit,
	_editor_collision_test_return_objects_bit
};

enum e_editor_collision_type
{
	_editor_collision_structure = 0,
	_editor_collision_object,
	_editor_collision_other
};

/* ---------- structures */

struct s_editor_collision_result
{
	long type;
	real_point3d point;
	real_plane3d plane;
	long object_index;
	location location;
};

/* ---------- prototypes */

bool editor_collision_test_vector(real_point3d const *point, real_vector3d const *vector, unsigned long flags, long ignored_object_index, s_editor_collision_result *result);
void editor_get_inverse_transform_point(real_point2d const *cursor_pos, real_point3d *world_pos, real_vector3d *world_vec);
void editor_get_inverse_transform_cursor(real_point3d *world_pos, real_vector3d *world_vec);
void editor_get_inverse_transform_point_from_lparam(long lparam, real_point3d *world_pos, real_vector3d *world_vec);
real editor_get_world_size(real_point3d const &position, real minimum_size, real size);
bool editor_get_cursor_world_point(real_point2d const *cursor_pos, real_point3d *world_pos);
bool editor_get_cursor_world_point_from_lparam(long lparam, real_point3d *world_pos);

#endif // __CREATE_TOOL_CURSOR_H__
