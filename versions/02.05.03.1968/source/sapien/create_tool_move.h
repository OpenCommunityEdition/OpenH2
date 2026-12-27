#ifndef __CREATE_TOOL_MOVE_H__
#define __CREATE_TOOL_MOVE_H__
#pragma once

/* ---------- headers */

#include "math/real_math_types.h"

/* ---------- types */

struct collision_result;

/* ---------- prototypes */

void correct_object_position(collision_result const *result, real_point3d *position);
void initialize_structure_markers(void);
void render_structure_markers(void);

#endif // __CREATE_TOOL_MOVE_H__
