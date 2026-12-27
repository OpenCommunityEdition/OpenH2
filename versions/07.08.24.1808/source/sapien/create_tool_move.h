#ifndef __CREATE_TOOL_MOVE_H__
#define __CREATE_TOOL_MOVE_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- types */

struct s_editor_collision_result;

/* ---------- prototypes */

void correct_object_position(s_editor_collision_result const *result, real_point3d *position, real surface_offset);
bool get_surface_normal(real_point3d const *position, real_vector3d *out_normal);
void initialize_structure_markers(void);
void render_structure_markers(void);

#endif // __CREATE_TOOL_MOVE_H__
