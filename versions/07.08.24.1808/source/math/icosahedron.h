#ifndef __ICOSAHEDRON_H__
#define __ICOSAHEDRON_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_icosahedron_vertex_count = 12,
	k_icosahedron_face_count = 20,
	k_vertices_per_icosahedron_face = 3,
	k_neighbors_per_icosahedron_vertex = 5,

	k_octant_count = 8,
	k_faces_per_octant = 4
};

static real const k_icosahedron_outer_radius = k_golden_ratio;

/* ---------- prototypes */

long icosahedron_face_intersection(real_vector3d const *vector3d, real *out_dot_product);

/* ---------- globals */

extern real_point3d g_icosahedron_vertices[k_icosahedron_vertex_count];
extern long g_icosahedron_face_vertices[k_icosahedron_face_count][k_vertices_per_icosahedron_face];
extern long g_icosahedron_vertex_connectivity[k_icosahedron_vertex_count][k_neighbors_per_icosahedron_vertex];
extern real_plane3d g_icosahedron_faces[k_icosahedron_face_count];
extern real_matrix4x3 g_icosahedron_face_transforms[k_icosahedron_face_count];
extern long g_icosahedron_octant_faces[k_octant_count][k_faces_per_octant];

#endif // __ICOSAHEDRON_H__
