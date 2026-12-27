#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\bsp3d.cpp"

#define BSP3D_PLANE_EPSILON (1.0f / 4096.0f)

enum
{
	MAXIMUM_VERTICES_PER_CLIPPED_POLYGON = 64
};

enum
{
	k_vertices_per_triangle_count = 3
};

/* ---------- prototypes */

long bsp3d_clip_polygon_to_leaves_recursive(bsp3d const *bsp, long node_index, long on_node_designator, real_point3d const *vertices, short vertex_count, real epsilon, void (*handler)(real_point3d const *, short, long, long, void *), void *user_data);

/* ---------- public code */

long bsp3d_test_point(
	bsp3d const *bsp,
	long node_index,
	real_point3d const *point)
{
	do
	{
		bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, node_index & k_bsp3d_child_index_mask, bsp3d_node);
		match_assert(THIS_FILE, 26, node);
		real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);

		node_index = node->get_child_index(plane3d_distance_to_point(plane, point) >= 0.0f);
	}
	while (!(node_index & k_bsp3d_leaf_flag));

	return (node_index != NONE) ? (node_index & k_bsp3d_child_index_mask) : NONE;
}

long bsp3d_clip_line_to_leaves(
	bsp3d const *bsp,
	long node_index,
	real_point3d const *p0,
	real_point3d const *p1,
	void (*handler)(real_point3d const *, real_point3d const *, long, void *),
	void *user_data)
{
	long intersected_leaf_count = 0;
	bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, node_index, bsp3d_node);
	match_assert(THIS_FILE, 48, node);
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);
	real_point3d intersection;
	real p0_d = plane3d_distance_to_point(plane, p0);
	real p1_d = plane3d_distance_to_point(plane, p1);
	bool p0_flags[2];
	bool p1_flags[2];
	short child_index;

	p0_flags[_bsp3d_plane_test_back] = p0_d < -BSP3D_PLANE_EPSILON;
	p0_flags[_bsp3d_plane_test_front] = p0_d > BSP3D_PLANE_EPSILON;
	p1_flags[_bsp3d_plane_test_back] = p1_d < -BSP3D_PLANE_EPSILON;
	p1_flags[_bsp3d_plane_test_front] = p1_d > BSP3D_PLANE_EPSILON;

	if (p0_flags[_bsp3d_plane_test_back] && p1_flags[_bsp3d_plane_test_front] ||
		p0_flags[_bsp3d_plane_test_front] && p1_flags[_bsp3d_plane_test_back])
	{
		real_vector3d p0p1;
		real t;

		vector_from_points3d(p0, p1, &p0p1);
		t = vector_intersect_plane3d(p0, &p0p1, plane);
		match_assert(THIS_FILE, 73, t>0.f && t<1.f);
		point_from_line3d(p0, &p0p1, t, &intersection);
	}

	for (child_index = 0; child_index < 2; child_index++)
	{
		if (p0_flags[child_index] || p1_flags[child_index] ||
			!p0_flags[!child_index] && !p1_flags[!child_index])
		{
			real_point3d const *c0 = p0_flags[!child_index] ? &intersection : p0;
			real_point3d const *c1 = p1_flags[!child_index] ? &intersection : p1;

			if (node->get_child_index(child_index != 0) & k_bsp3d_leaf_flag)
			{
				if (node->get_child_index(child_index != 0) != NONE)
				{
					if (handler)
					{
						handler(c0, c1, node->get_child_index(child_index != 0) & k_bsp3d_child_index_mask, user_data);
					}

					intersected_leaf_count++;
				}
			}
			else
			{
				intersected_leaf_count += bsp3d_clip_line_to_leaves(bsp, node->get_child_index(child_index != 0), c0, c1, handler, user_data);
			}
		}
	}

	return intersected_leaf_count;
}

long bsp3d_clip_polygon_to_leaves(
	bsp3d const *bsp,
	long root_node_index,
	real_point3d const *vertices,
	short vertex_count,
	real epsilon,
	void (*handler)(real_point3d const *, short, long, long, void *),
	void *user_data)
{
	return bsp3d_clip_polygon_to_leaves_recursive(bsp, root_node_index, NONE, vertices, vertex_count, epsilon, handler, user_data);
}

real_plane3d *bsp3d_get_plane_from_designator(
	bsp3d const *bsp,
	long plane_designator,
	real_plane3d *result)
{
	real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, plane_designator & k_bsp3d_plane_designator_index_mask, real_plane3d);

	if (plane_designator & k_bsp3d_plane_designator_back_flag)
	{
		plane3d_negate(plane, result);
	}
	else
	{
		match_assert(THIS_FILE, 241, plane);
		*result = *plane;
	}

	return result;
}

byte bsp3d_plane_test_point(
	real_plane3d const *plane,
	real_point3d const *point,
	real *d_reference)
{
	real d = plane3d_distance_to_point(plane, point);

	if (d_reference)
	{
		*d_reference = d;
	}

	if (d < -BSP3D_PLANE_EPSILON)
	{
		return _bsp3d_plane_test_back;
	}

	if (d > BSP3D_PLANE_EPSILON)
	{
		return _bsp3d_plane_test_front;
	}

	return _bsp3d_plane_test_on;
}

/* ---------- private code */
