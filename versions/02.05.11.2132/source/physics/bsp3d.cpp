/* ---------- headers */

#include "cseries/cseries.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\bsp3d.cpp"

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

static long small_bsp3d_clip_polygon_to_leaves_recursive(bsp3d const *bsp, long node_index, long on_node_designator, real_point3d const *vertices, short vertex_count, real epsilon, void (*handler)(real_point3d const *, short, long, long, void *), void *user_data);
static long large_bsp3d_clip_polygon_to_leaves_recursive(bsp3d const *bsp, long node_index, long on_node_designator, real_point3d const *vertices, short vertex_count, real epsilon, void (*handler)(real_point3d const *, short, long, long, void *), void *user_data);

/* ---------- public code */

long small_bsp3d_test_point(bsp3d const *bsp, long node_index, real_point3d const *point)
{
	do
	{
		small_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, node_index & k_small_bsp3d_child_index_mask, small_bsp3d_node);
		real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);

		node_index = node->child_indices[plane3d_distance_to_point(plane, point) >= 0.0f];
	}
	while (!(node_index & k_small_bsp3d_leaf_flag));

	return (node_index != NONE) ? (node_index & k_small_bsp3d_child_index_mask) : NONE;
}

long large_bsp3d_test_point(bsp3d const *bsp, long node_index, real_point3d const *point)
{
	do
	{
		large_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, node_index, large_bsp3d_node);
		real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);

		node_index = node->child_indices[plane3d_distance_to_point(plane, point) >= 0.0f];
	}
	while (!(node_index & k_large_bsp3d_leaf_flag));

	return (node_index != NONE) ? (node_index & k_large_bsp3d_child_index_mask) : NONE;
}

long small_bsp3d_clip_line_to_leaves(bsp3d const *bsp, long node_index, real_point3d const *p0, real_point3d const *p1, void (*handler)(real_point3d const *, real_point3d const *, long, void *), void *user_data)
{
	long intersected_leaf_count = 0;
	small_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, node_index, small_bsp3d_node);
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);
	real p0_d = plane3d_distance_to_point(plane, p0);
	real p1_d = plane3d_distance_to_point(plane, p1);
	bool p0_flags[2];
	bool p1_flags[2];
	real_point3d intersection;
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
		match_assert(THIS_FILE, 86, t>0.f && t<1.f);
		point_from_line3d(p0, &p0p1, t, &intersection);
	}

	for (child_index = 0; child_index < 2; child_index++)
	{
		if (p0_flags[child_index] || p1_flags[child_index] ||
			!p0_flags[!child_index] && !p1_flags[!child_index])
		{
			real_point3d const *c0 = p0_flags[!child_index] ? &intersection : p0;
			real_point3d const *c1 = p1_flags[!child_index] ? &intersection : p1;

			if (node->child_indices[child_index] & k_small_bsp3d_leaf_flag)
			{
				if (node->child_indices[child_index] != NONE)
				{
					if (handler)
					{
						handler(c0, c1, node->child_indices[child_index] & k_small_bsp3d_child_index_mask, user_data);
					}

					intersected_leaf_count++;
				}
			}
			else
			{
				intersected_leaf_count += small_bsp3d_clip_line_to_leaves(bsp, node->child_indices[child_index], c0, c1, handler, user_data);
			}
		}
	}

	return intersected_leaf_count;
}

long large_bsp3d_clip_line_to_leaves(bsp3d const *bsp, long node_index, real_point3d const *p0, real_point3d const *p1, void (*handler)(real_point3d const *, real_point3d const *, long, void *), void *user_data)
{
	long intersected_leaf_count = 0;
	large_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, node_index, large_bsp3d_node);
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);
	real p0_d = plane3d_distance_to_point(plane, p0);
	real p1_d = plane3d_distance_to_point(plane, p1);
	bool p0_flags[2];
	bool p1_flags[2];
	real_point3d intersection;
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
		match_assert(THIS_FILE, 157, t>0.f && t<1.f);
		point_from_line3d(p0, &p0p1, t, &intersection);
	}

	for (child_index = 0; child_index < 2; child_index++)
	{
		if (p0_flags[child_index] || p1_flags[child_index] ||
			!p0_flags[!child_index] && !p1_flags[!child_index])
		{
			real_point3d const *c0 = p0_flags[!child_index] ? &intersection : p0;
			real_point3d const *c1 = p1_flags[!child_index] ? &intersection : p1;

			if (node->child_indices[child_index] & k_large_bsp3d_leaf_flag)
			{
				if (node->child_indices[child_index] != NONE)
				{
					if (handler)
					{
						handler(c0, c1, node->child_indices[child_index] & k_large_bsp3d_child_index_mask, user_data);
					}

					intersected_leaf_count++;
				}
			}
			else
			{
				intersected_leaf_count += large_bsp3d_clip_line_to_leaves(bsp, node->child_indices[child_index], c0, c1, handler, user_data);
			}
		}
	}

	return intersected_leaf_count;
}

long small_bsp3d_clip_polygon_to_leaves(bsp3d const *bsp, long root_node_index, real_point3d const *vertices, short vertex_count, real epsilon, void (*handler)(real_point3d const *, short, long, long, void *), void *user_data)
{
	return small_bsp3d_clip_polygon_to_leaves_recursive(bsp, root_node_index, NONE, vertices, vertex_count, epsilon, handler, user_data);
}

static long small_bsp3d_clip_polygon_to_leaves_recursive(bsp3d const *bsp, long node_index, long on_node_designator, real_point3d const *vertices, short vertex_count, real epsilon, void (*handler)(real_point3d const *, short, long, long, void *), void *user_data)
{
	long intersected_leaf_count = 0;
	small_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, node_index, small_bsp3d_node);
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);
	real_point3d clipped_polygon_storage[2][MAXIMUM_VERTICES_PER_CLIPPED_POLYGON];
	real_point3d const *clipped_polygons[2];
	short clipped_counts[2];
	short vertex_index;
	short child_index;

	match_assert(THIS_FILE, 233, vertex_count>=k_vertices_per_triangle_count);
	match_assert(THIS_FILE, 235, vertex_count<MAXIMUM_VERTICES_PER_CLIPPED_POLYGON);

	for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		if (!_realcmp(plane3d_distance_to_point(plane, &vertices[vertex_index]), 0.0f, epsilon))
		{
			break;
		}
	}

	if (vertex_index == vertex_count)
	{
		real_vector3d p0p1;
		real_vector3d p0p2;
		real_vector3d n;
		bool facing;

		vector_from_points3d(vertices, &vertices[1], &p0p1);
		vector_from_points3d(vertices, &vertices[2], &p0p2);
		cross_product3d(&p0p2, &p0p1, &n);

		facing = dot_product3d(&n, &plane->n) > 0.0f;

		clipped_polygons[facing] = vertices;
		clipped_counts[facing] = vertex_count;
		clipped_counts[!facing] = 0;

		on_node_designator = (node_index & LONG_MAX) | (facing ? LONG_MIN : 0);
	}
	else
	{
		real_plane3d back_plane;

		plane3d_negate(plane, &back_plane);

		clipped_counts[0] = convex_polygon3d_clip_to_plane(vertex_count, vertices, &back_plane, NUMBEROF(clipped_polygon_storage[0]), clipped_polygon_storage[0], NULL, epsilon, false);
		clipped_counts[1] = convex_polygon3d_clip_to_plane(vertex_count, vertices, plane, NUMBEROF(clipped_polygon_storage[1]), clipped_polygon_storage[1], NULL, epsilon, false);

		match_assert(THIS_FILE, 269, clipped_counts[0]!=NONE && clipped_counts[1]!=NONE);

		clipped_polygons[0] = clipped_polygon_storage[0];
		clipped_polygons[1] = clipped_polygon_storage[1];
	}

	for (child_index = 0; child_index < 2; child_index++)
	{
		if (clipped_counts[child_index])
		{
			if (node->child_indices[child_index] & k_small_bsp3d_leaf_flag)
			{
				if (node->child_indices[child_index] != NONE)
				{
					if (handler)
					{
						handler(clipped_polygons[child_index], clipped_counts[child_index], node->child_indices[child_index] & k_small_bsp3d_child_index_mask, on_node_designator, user_data);
					}

					intersected_leaf_count++;
				}
			}
			else
			{
				intersected_leaf_count += small_bsp3d_clip_polygon_to_leaves_recursive(bsp, node->child_indices[child_index], on_node_designator, clipped_polygons[child_index], clipped_counts[child_index], epsilon, handler, user_data);
			}
		}
	}

	return intersected_leaf_count;
}

long large_bsp3d_clip_polygon_to_leaves(bsp3d const *bsp, long root_node_index, real_point3d const *vertices, short vertex_count, real epsilon, void (*handler)(real_point3d const *, short, long, long, void *), void *user_data)
{
	return large_bsp3d_clip_polygon_to_leaves_recursive(bsp, root_node_index, NONE, vertices, vertex_count, epsilon, handler, user_data);
}

static long large_bsp3d_clip_polygon_to_leaves_recursive(bsp3d const *bsp, long node_index, long on_node_designator, real_point3d const *vertices, short vertex_count, real epsilon, void (*handler)(real_point3d const *, short, long, long, void *), void *user_data)
{
	long intersected_leaf_count = 0;
	large_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, node_index, large_bsp3d_node);
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);
	real_point3d clipped_polygon_storage[2][MAXIMUM_VERTICES_PER_CLIPPED_POLYGON];
	real_point3d const *clipped_polygons[2];
	short clipped_counts[2];
	short vertex_index;
	short child_index;

	match_assert(THIS_FILE, 338, vertex_count>=k_vertices_per_triangle_count);
	match_assert(THIS_FILE, 340, vertex_count<MAXIMUM_VERTICES_PER_CLIPPED_POLYGON);

	for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		if (!_realcmp(plane3d_distance_to_point(plane, &vertices[vertex_index]), 0.0f, epsilon))
		{
			break;
		}
	}

	if (vertex_index == vertex_count)
	{
		real_vector3d p0p1;
		real_vector3d p0p2;
		real_vector3d n;
		bool facing;

		vector_from_points3d(vertices, &vertices[1], &p0p1);
		vector_from_points3d(vertices, &vertices[2], &p0p2);
		cross_product3d(&p0p2, &p0p1, &n);

		facing = dot_product3d(&n, &plane->n) > 0.0f;

		clipped_polygons[facing] = vertices;
		clipped_counts[facing] = vertex_count;
		clipped_counts[!facing] = 0;

		on_node_designator = (node_index & LONG_MAX) | (facing ? LONG_MIN : 0);
	}
	else
	{
		real_plane3d back_plane;

		plane3d_negate(plane, &back_plane);

		clipped_counts[0] = convex_polygon3d_clip_to_plane(vertex_count, vertices, &back_plane, NUMBEROF(clipped_polygon_storage[0]), clipped_polygon_storage[0], NULL, epsilon, false);
		clipped_counts[1] = convex_polygon3d_clip_to_plane(vertex_count, vertices, plane, NUMBEROF(clipped_polygon_storage[1]), clipped_polygon_storage[1], NULL, epsilon, false);

		match_assert(THIS_FILE, 374, clipped_counts[0]!=NONE && clipped_counts[1]!=NONE);

		clipped_polygons[0] = clipped_polygon_storage[0];
		clipped_polygons[1] = clipped_polygon_storage[1];
	}

	for (child_index = 0; child_index < 2; child_index++)
	{
		if (clipped_counts[child_index])
		{
			if (node->child_indices[child_index] & k_large_bsp3d_leaf_flag)
			{
				if (node->child_indices[child_index] != NONE)
				{
					if (handler)
					{
						handler(clipped_polygons[child_index], clipped_counts[child_index], node->child_indices[child_index] & k_large_bsp3d_child_index_mask, on_node_designator, user_data);
					}

					intersected_leaf_count++;
				}
			}
			else
			{
				intersected_leaf_count += large_bsp3d_clip_polygon_to_leaves_recursive(bsp, node->child_indices[child_index], on_node_designator, clipped_polygons[child_index], clipped_counts[child_index], epsilon, handler, user_data);
			}
		}
	}

	return intersected_leaf_count;
}
