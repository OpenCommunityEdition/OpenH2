#ifndef __ORIENTED_BOUNDING_BOX_HELPERS_H__
#define __ORIENTED_BOUNDING_BOX_HELPERS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_number_of_bounding_box_faces = 6
};

/* ---------- prototypes */

/* oriented_bounding_box_helpers.cpp */

bool vector_intersects_bounding_box_face(real_point3d const *point, real_vector3d const *vector, real_matrix4x3 const *matrix, real_rectangle3d const *bounds, long face_index, real_point3d *out_hit_point);
void render_bounding_box_faces(real_matrix4x3 const *matrix, real_rectangle3d const *bounds, long active_face_index, bool selected, bool highlight_active_face);

#endif // __ORIENTED_BOUNDING_BOX_HELPERS_H__
