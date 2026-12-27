/* ---------- headers */

#include "cseries/cseries.h"
#include "math/icosahedron.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\math\\icosahedron.cpp"

static real const k_one = 1.0f;
static real const k_zero = 0.0f;

/* ---------- globals */

real_point3d g_icosahedron_vertices[k_icosahedron_vertex_count] =
{
	{ k_zero, k_golden_ratio, k_one },
	{ k_zero, k_golden_ratio, -k_one },
	{ k_zero, -k_golden_ratio, k_one },
	{ k_zero, -k_golden_ratio, -k_one },
	{ k_one, k_zero, k_golden_ratio },
	{ k_one, k_zero, -k_golden_ratio },
	{ -k_one, k_zero, k_golden_ratio },
	{ -k_one, k_zero, -k_golden_ratio },
	{ k_golden_ratio, k_one, k_zero },
	{ k_golden_ratio, -k_one, k_zero },
	{ -k_golden_ratio, k_one, k_zero },
	{ -k_golden_ratio, -k_one, k_zero }
};

real_plane3d g_icosahedron_faces[k_icosahedron_face_count] =
{
	{ { 0.356822f, 0.934172f, 0.0f }, 1.511523f },
	{ { -0.356822f, 0.934172f, 0.0f }, 1.511523f },
	{ { 0.0f, 0.356822f, 0.934172f }, 1.511523f },
	{ { 0.577350f, 0.577350f, 0.577350f }, 1.511523f },
	{ { -0.577350f, 0.577350f, 0.577350f }, 1.511523f },
	{ { 0.0f, 0.356822f, -0.934172f }, 1.511523f },
	{ { 0.577350f, 0.577350f, -0.577350f }, 1.511523f },
	{ { -0.577350f, 0.577350f, -0.577350f }, 1.511523f },
	{ { 0.356822f, -0.934172f, 0.0f }, 1.511523f },
	{ { -0.356822f, -0.934172f, 0.0f }, 1.511523f },
	{ { 0.0f, -0.356822f, 0.934172f }, 1.511523f },
	{ { 0.577350f, -0.577350f, 0.577350f }, 1.511523f },
	{ { -0.577350f, -0.577350f, 0.577350f }, 1.511523f },
	{ { 0.0f, -0.356822f, -0.934172f }, 1.511523f },
	{ { 0.577350f, -0.577350f, -0.577350f }, 1.511523f },
	{ { -0.577350f, -0.577350f, -0.577350f }, 1.511523f },
	{ { 0.934172f, 0.0f, 0.356822f }, 1.511523f },
	{ { 0.934172f, 0.0f, -0.356822f }, 1.511523f },
	{ { -0.934172f, 0.0f, 0.356822f }, 1.511523f },
	{ { -0.934172f, 0.0f, -0.356822f }, 1.511523f }
};

real_matrix4x3 g_icosahedron_face_transforms[k_icosahedron_face_count] =
{
	{
		1.0f,
		{ {
			{ 0.0f, 0.0f, 1.0f },
			{ 0.934172f, -0.356822f, 0.0f },
			{ 0.356822f, 0.934172f, 0.0f },
			{ 0.0f, 1.618034f, -1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.0f, 0.0f, -1.0f },
			{ -0.934172f, -0.356822f, 0.0f },
			{ -0.356822f, 0.934172f, 0.0f },
			{ 0.0f, 1.618034f, 1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ -0.5f, 0.809017f, -0.309017f },
			{ -0.866025f, -0.467086f, 0.178411f },
			{ 0.0f, 0.356822f, 0.934172f },
			{ 1.0f, 0.0f, 1.618034f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.5f, -0.809017f, 0.309017f },
			{ 0.645497f, 0.110264f, -0.755761f },
			{ 0.577350f, 0.577350f, 0.577350f },
			{ 0.0f, 1.618034f, 1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.5f, 0.809017f, -0.309017f },
			{ -0.645497f, 0.110264f, -0.755761f },
			{ -0.577350f, 0.577350f, 0.577350f },
			{ -1.0f, 0.0f, 1.618034f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.5f, -0.809017f, -0.309017f },
			{ -0.866025f, -0.467086f, -0.178411f },
			{ 0.0f, 0.356822f, -0.934172f },
			{ 0.0f, 1.618034f, -1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ -0.5f, 0.809017f, 0.309017f },
			{ 0.645497f, 0.110264f, 0.755761f },
			{ 0.577350f, 0.577350f, -0.577350f },
			{ 1.0f, 0.0f, -1.618034f }
		} }
	},
	{
		1.0f,
		{ {
			{ -0.5f, -0.809017f, -0.309017f },
			{ -0.645497f, 0.110264f, 0.755761f },
			{ -0.577350f, 0.577350f, -0.577350f },
			{ 0.0f, 1.618034f, -1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.0f, 0.0f, -1.0f },
			{ 0.934172f, 0.356822f, 0.0f },
			{ 0.356822f, -0.934172f, 0.0f },
			{ 0.0f, -1.618034f, 1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.0f, 0.0f, 1.0f },
			{ -0.934172f, 0.356822f, 0.0f },
			{ -0.356822f, -0.934172f, 0.0f },
			{ 0.0f, -1.618034f, -1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.5f, 0.809017f, 0.309017f },
			{ -0.866025f, 0.467086f, 0.178411f },
			{ 0.0f, -0.356822f, 0.934172f },
			{ 0.0f, -1.618034f, 1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ -0.5f, -0.809017f, -0.309017f },
			{ 0.645497f, -0.110264f, -0.755761f },
			{ 0.577350f, -0.577350f, 0.577350f },
			{ 1.0f, 0.0f, 1.618034f }
		} }
	},
	{
		1.0f,
		{ {
			{ -0.5f, 0.809017f, 0.309017f },
			{ -0.645497f, -0.110264f, -0.755761f },
			{ -0.577350f, -0.577350f, 0.577350f },
			{ 0.0f, -1.618034f, 1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ -0.5f, -0.809017f, 0.309017f },
			{ -0.866025f, 0.467086f, -0.178411f },
			{ 0.0f, -0.356822f, -0.934172f },
			{ 1.0f, 0.0f, -1.618034f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.5f, 0.809017f, -0.309017f },
			{ 0.645497f, -0.110264f, 0.755761f },
			{ 0.577350f, -0.577350f, -0.577350f },
			{ 0.0f, -1.618034f, -1.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.5f, -0.809017f, 0.309017f },
			{ -0.645497f, -0.110264f, 0.755761f },
			{ -0.577350f, -0.577350f, -0.577350f },
			{ -1.0f, 0.0f, -1.618034f }
		} }
	},
	{
		1.0f,
		{ {
			{ -0.309017f, -0.5f, 0.809017f },
			{ 0.178411f, -0.866025f, -0.467086f },
			{ 0.934172f, 0.0f, 0.356822f },
			{ 1.618034f, 1.0f, 0.0f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.309017f, 0.5f, 0.809017f },
			{ 0.178411f, -0.866025f, 0.467086f },
			{ 0.934172f, 0.0f, -0.356822f },
			{ 1.0f, 0.0f, -1.618034f }
		} }
	},
	{
		1.0f,
		{ {
			{ -0.309017f, 0.5f, -0.809017f },
			{ -0.178411f, -0.866025f, -0.467086f },
			{ -0.934172f, 0.0f, 0.356822f },
			{ -1.0f, 0.0f, 1.618034f }
		} }
	},
	{
		1.0f,
		{ {
			{ 0.309017f, -0.5f, -0.809017f },
			{ -0.178411f, -0.866025f, 0.467086f },
			{ -0.934172f, 0.0f, -0.356822f },
			{ -1.618034f, 1.0f, 0.0f }
		} }
	}
};

long g_icosahedron_vertex_connectivity[k_icosahedron_vertex_count][k_neighbors_per_icosahedron_vertex] =
{
	{ 1, 4, 6, 8, 10 },
	{ 0, 5, 7, 8, 10 },
	{ 3, 4, 6, 9, 11 },
	{ 2, 5, 7, 9, 11 },
	{ 0, 2, 6, 8, 9 },
	{ 1, 3, 7, 8, 9 },
	{ 0, 2, 4, 10, 11 },
	{ 1, 3, 5, 10, 11 },
	{ 0, 1, 4, 5, 9 },
	{ 2, 3, 4, 5, 8 },
	{ 0, 1, 6, 7, 11 },
	{ 2, 3, 6, 7, 10 }
};

long g_icosahedron_face_vertices[k_icosahedron_face_count][k_vertices_per_icosahedron_face] =
{
	{ 0, 1, 8 },
	{ 0, 1, 10 },
	{ 0, 4, 6 },
	{ 0, 4, 8 },
	{ 0, 6, 10 },
	{ 1, 5, 7 },
	{ 1, 5, 8 },
	{ 1, 7, 10 },
	{ 2, 3, 9 },
	{ 2, 3, 11 },
	{ 2, 4, 6 },
	{ 2, 4, 9 },
	{ 2, 6, 11 },
	{ 3, 5, 7 },
	{ 3, 5, 9 },
	{ 3, 7, 11 },
	{ 4, 8, 9 },
	{ 5, 8, 9 },
	{ 6, 10, 11 },
	{ 7, 10, 11 }
};

long g_icosahedron_octant_faces[k_octant_count][k_faces_per_octant] =
{
	{ 0, 2, 3, 16 },
	{ 1, 2, 4, 18 },
	{ 8, 10, 11, 16 },
	{ 9, 10, 12, 18 },
	{ 0, 5, 6, 17 },
	{ 1, 5, 7, 19 },
	{ 8, 13, 14, 17 },
	{ 9, 13, 15, 19 }
};

/* ---------- public code */

long icosahedron_face_intersection(real_vector3d const *vector3d, real *out_dot_product)
{
	long octant = (vector3d->i > 0.0 ? 0 : FLAG(0)) | (vector3d->j > 0.0 ? 0 : FLAG(1)) | (vector3d->k > 0.0 ? 0 : FLAG(2));
	real best_dot_product = -1.0f;
	long best_face_index = NONE;

	match_assert_valid_real_normal3d(THIS_FILE, 143, vector3d);
	match_assert(THIS_FILE, 144, out_dot_product);

	for (long i = 0; i < k_faces_per_octant; i++)
	{
		long face_index = g_icosahedron_octant_faces[octant][i];

		match_assert(THIS_FILE, 151, face_index>=0 && face_index<NUMBEROF(g_icosahedron_faces));

		real dot_product = dot_product3d(vector3d, &g_icosahedron_faces[face_index].n);

		if (dot_product > best_dot_product)
		{
			best_dot_product = dot_product;
			best_face_index = face_index;
		}
	}

	match_assert(THIS_FILE, 163, best_face_index!=NONE);
	match_assert(THIS_FILE, 164, best_dot_product>_real_epsilon);

	*out_dot_product = best_dot_product;

	return best_face_index;
}
