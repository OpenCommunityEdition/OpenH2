/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/bsp2d.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "render/old_render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

#ifdef _XBOX
#include <xmmintrin.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\collision_bsp.cpp"

#define BSP3D_TEST_PILL_EPSILON (1.0f / 4096.0f)
#define BSP2D_TEST_PILL_EPSILON (1.0f / 8192.0f)

enum
{
	_contents_unknown = 0,
	_contents_empty,
	_contents_semi_empty,
	_contents_solid
};

/* ---------- types */

struct test_sphere_data
{
	collision_bsp const *bsp;
	short breakable_surface_count;
	byte const *breakable_surface_flags;
	real_point3d const *center;
	real radius;
	collision_bsp_test_sphere_result *result;
	long stack_depth;
	long plane_stack[MAXIMUM_BSP3D_DEPTH];
	short projection_axis;
	bool projection_sign;
	real_point2d center2d;
};

struct test_vector_data
{
	unsigned long flags;
	collision_bsp const *bsp;
	short breakable_surface_count;
	byte const *breakable_surface_flags;
	real_point3d const *point;
	real_vector3d const *vector;
	collision_bsp_test_vector_result *result;
	long last_leaf_index;
	byte last_contents;
	long last_plane_index;
};

struct test_pill_data
{
	collision_bsp const *bsp;
	real_point3d const *point;
	real_vector3d const *vector;
	real radius;
	collision_bsp_test_pill_result *result;
	long stack_depth;
	long plane_stack[MAXIMUM_BSP3D_DEPTH];
	short projection_axis;
	bool projection_sign;
	real_point2d p2d;
	real_vector2d v2d;
};

struct test_pill_new_data
{
	collision_bsp const *bsp;
	short breakable_surface_count;
	byte const *breakable_surface_flags;
	real_point3d const *point;
	real_vector3d const *vector;
	real radius;
	real *t;
	real_vector3d *normal;
	long last_leaf_index;
	byte last_contents;
	long last_plane_designator;
};

/* ---------- prototypes */

static void bsp3d_test_sphere_recursive(test_sphere_data *data, long child_index);
inline void prefetch_node(collision_bsp const *bsp, long index);
static void bsp2d_test_sphere_recursive(test_sphere_data *data, long child_index);
static void collision_surface_test_sphere(test_sphere_data *data, long surface_index);
static void add_feature(long *count, long *indices, long index);
static bool collision_bsp_test_vector_recursive(test_vector_data *data, long child_index, real t0, real t1);
static long collision_leaf_test_vector(collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *point, real_vector3d const *vector, long leaf_index, long plane_index, real t, bool test_surface_flag);
static bool collision_surface_test_point(collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, long surface_index, short projection_axis, bool projection_sign, real_point2d const *point);
static bool bsp3d_test_pill_recursive(test_pill_data *data, long child_index);
static bool bsp2d_test_pill_recursive(test_pill_data *data, long child_index);
static bool collision_surface_test_pill(test_pill_data *data, long surface_index);
static bool pill_test_vector(real_point3d const *base, real_vector3d const *height, real width, real_point3d const *point, real_vector3d const *vector, real *t_reference, real *u_reference);
static bool sphere_test_vector(real_point3d const *center, real radius, real_point3d const *point, real_vector3d const *vector, real *t_reference);
static bool collision_bsp_test_pill_new_recursive(test_pill_new_data *data, long child_index, real t0, real t1);

/* ---------- globals */

static __int64 sphere_start_time;
static __int64 vector_start_time;

/* ---------- code */

real collision_edge_length(collision_bsp const *bsp, long edge_index)
{
	small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
	real_point3d const *point0 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[0], small_collision_vertex)->point;
	real_point3d const *point1 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[1], small_collision_vertex)->point;

	return distance3d(point0, point1);
}

short collision_surface_edge_count(collision_bsp const *bsp, long surface_index)
{
	short count = 0;
	long first_edge_index = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface)->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;

		count += 1;
		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != first_edge_index);

	return count;
}

real collision_surface_perimeter(collision_bsp const *bsp, long surface_index)
{
	real perimeter = 0.0f;
	long first_edge_index = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface)->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		real_point3d const *point0 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex)->point;
		real_point3d const *point1 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!edge_reversed], small_collision_vertex)->point;

		perimeter += distance3d(point0, point1);
		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != first_edge_index);

	return perimeter;
}

real collision_surface_area(collision_bsp const *bsp, long surface_index)
{
	real_plane3d plane;
	real area = 0.0f;
	small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface);
	small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, surface->first_edge_index, small_collision_edge);
	bool edge_reversed = edge->surface_indices[1] == surface_index;
	real_point3d const *point0 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex)->point;

	small_bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &plane);

	edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge->edge_indices[edge_reversed], small_collision_edge);
	edge_reversed = edge->surface_indices[1] == surface_index;

	while (edge->edge_indices[edge_reversed] != surface->first_edge_index)
	{
		real_point3d const *point1 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex)->point;
		real_point3d const *point2 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!edge_reversed], small_collision_vertex)->point;
		real_vector3d v0;
		real_vector3d v1;

		vector_from_points3d(point0, point1, &v0);
		vector_from_points3d(point0, point2, &v1);

		area += triple_product3d(&v0, &v1, &plane.n) * 0.5f;

		edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge->edge_indices[edge_reversed], small_collision_edge);
		edge_reversed = edge->surface_indices[1] == surface_index;
	}

	return MAX(area, 0.0f);
}

short collision_surface_polygon(collision_bsp const *bsp, long surface_index, real_point3d *points)
{
	short point_count = 0;
	long first_edge_index = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface)->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		small_collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex);

		match_assert(THIS_FILE, 230, point_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);

		points[point_count] = vertex->point;
		point_count++;
		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != first_edge_index);

	return point_count;
}

real_point3d *collision_surface_project_point2d(collision_bsp const *bsp, long surface_index, short projection_axis, bool projection_sign, real_point2d const *p2d, real_point3d *p3d)
{
	small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface);
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->bsp3d.planes, surface->plane_designator & k_bsp3d_plane_designator_index_mask, real_plane3d);

	project_point2d(p2d, plane, projection_axis, projection_sign, p3d);

	return p3d;
}

bool collision_surface_test_point2d(collision_bsp const *bsp, long surface_index, short projection_axis, bool projection_sign, real_point2d const *point)
{
	long first_edge_index = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface)->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		real_point3d const *p0 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex)->point;
		real_point3d const *p1 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!edge_reversed], small_collision_vertex)->point;
		real_point2d q0;
		real_point2d q1;
		real_vector2d x0;
		real_vector2d x1;

		project_point3d(p0, projection_axis, projection_sign, &q0);
		project_point3d(p1, projection_axis, projection_sign, &q1);
		vector_from_points2d(&q0, point, &x0);
		vector_from_points2d(&q1, point, &x1);

		if (cross_product2d(&x0, &x1) > 0.0f)
		{
			return false;
		}

		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != first_edge_index);

	return true;
}

bool collision_surface_find_closest_point2d(collision_bsp const *bsp, long surface_index, short projection_axis, bool projection_sign, real_point2d const *point, real_point2d *result)
{
	bool beyond_last_edge;
	bool before_last_edge;
	bool before_first_edge;
	bool beyond_first_edge;
	long first_edge_index = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface)->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		real_point3d const *p0 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex)->point;
		real_point3d const *p1 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!edge_reversed], small_collision_vertex)->point;
		bool before_this_edge = false;
		bool beyond_this_edge = false;
		real_point2d q0;
		real_point2d q1;
		real_vector2d v;
		real_vector2d w;

		project_point3d(p0, projection_axis, projection_sign, &q0);
		project_point3d(p1, projection_axis, projection_sign, &q1);
		vector_from_points2d(&q0, point, &v);
		vector_from_points2d(&q0, &q1, &w);

		if (cross_product2d(&v, &w) > 0.0f)
		{
			real vw = dot_product2d(&v, &w);

			if (vw < 0.0f)
			{
				before_this_edge = true;
			}
			else
			{
				real ww = magnitude_squared2d(&w);

				if (vw > ww)
				{
					beyond_this_edge = true;
				}
				else
				{
					real t = vw / ww;

					point_from_line2d(&q0, &w, t, result);
					return false;
				}
			}
		}

		if (edge_index != first_edge_index)
		{
			if (beyond_last_edge && (before_this_edge || !beyond_this_edge) ||
				before_this_edge && (beyond_last_edge || !before_last_edge))
			{
				*result = q0;
				return false;
			}
		}
		else
		{
			before_first_edge = before_this_edge;
			beyond_first_edge = beyond_this_edge;
		}

		before_last_edge = before_this_edge;
		beyond_last_edge = beyond_this_edge;
		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != first_edge_index);

	if (beyond_last_edge && (before_first_edge || !beyond_first_edge) ||
		before_first_edge && (beyond_last_edge || !before_last_edge))
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		real_point3d const *p = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex)->point;

		project_point3d(p, projection_axis, projection_sign, result);
		return false;
	}
	else
	{
		*result = *point;
		return true;
	}
}

bool collision_surface_test_line2d(collision_bsp const *bsp, long surface_index, short projection_axis, bool projection_sign, real_point2d const *point, real_vector2d const *vector, collision_surface_test_line2d_result *result)
{
	long first_edge_index = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface)->first_edge_index;
	long edge_index = first_edge_index;

	result->enter_t = REAL_MIN;
	result->enter_edge_index = NONE;
	result->enter_surface_index = NONE;
	result->exit_t = REAL_MAX;
	result->exit_edge_index = NONE;
	result->exit_surface_index = NONE;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		real_point2d const *q0 = (real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[0], small_collision_vertex)->point;
		real_point2d const *q1 = (real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[1], small_collision_vertex)->point;
		real_vector2d w;
		real_vector2d x;
		real vw;
		real wx;

		vector_from_points2d(q0, q1, &w);
		vector_from_points2d(q0, point, &x);

		vw = cross_product2d(vector, &w);
		wx = cross_product2d(&w, &x);

		if (vw != 0.0f)
		{
			real t = wx / vw;

			if ((vw < 0.0f) != edge_reversed)
			{
				if (result->enter_t < t)
				{
					result->enter_t = t;
					result->enter_edge_index = edge_index;
					result->enter_surface_index = edge->surface_indices[!edge_reversed];
				}
			}
			else
			{
				if (result->exit_t > t)
				{
					result->exit_t = t;
					result->exit_edge_index = edge_index;
					result->exit_surface_index = edge->surface_indices[!edge_reversed];
				}
			}
		}
		else
		{
			if ((wx < 0.0f) != edge_reversed)
			{
				result->enter_t = REAL_MAX;
				result->enter_edge_index = edge_index;
				result->enter_surface_index = edge->surface_indices[!edge_reversed];
				result->exit_t = REAL_MIN;
				result->exit_edge_index = edge_index;
				result->exit_surface_index = edge->surface_indices[!edge_reversed];
			}
		}

		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != first_edge_index);

	return result->enter_t > result->exit_t;
}

bool collision_bsp_test_sphere(collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *center, real radius, collision_bsp_test_sphere_result *result)
{
	test_sphere_data data;
	short collision_function = bsp == global_collision_bsp ? _collision_function_structure_bsp_sphere : _collision_function_object_bsp_sphere;

	collision_log_usage(collision_function);
	collision_log_start_time(&sphere_start_time);

	data.bsp = bsp;
	data.breakable_surface_count = breakable_surface_count;
	data.breakable_surface_flags = breakable_surface_flags;

	data.center = center;
	data.radius = radius;

	data.result = result;
	data.stack_depth = 0;

	result->leaf_count = 0;
	result->surface_count = 0;
	result->edge_count = 0;
	result->vertex_count = 0;

	bsp3d_test_sphere_recursive(&data, 0);

	collision_log_end_time(collision_function, sphere_start_time);

	return result->surface_count > 0 || result->edge_count > 0 || result->surface_count > 0;
}

static void bsp3d_test_sphere_recursive(test_sphere_data *data, long child_index)
{
	collision_bsp const *bsp = data->bsp;

	if (!(child_index & k_small_bsp3d_leaf_flag))
	{
		small_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->bsp3d.nodes, (short)(child_index & k_small_bsp3d_child_index_mask), small_bsp3d_node);
		long back_index = node->child_indices[false];
		long front_index = node->child_indices[true];

		prefetch_node(bsp, back_index);
		prefetch_node(bsp, front_index);

		real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->bsp3d.planes, node->plane_index, real_plane3d);
		real d = plane3d_distance_to_point(plane, data->center);
		bool below = d < data->radius;
		bool above = d > -data->radius;

		if (above && below)
		{
			match_assert(THIS_FILE, 554, data->stack_depth>=0 && data->stack_depth<MAXIMUM_BSP3D_DEPTH);

			data->plane_stack[data->stack_depth++] = (short)(node->plane_index & k_bsp3d_plane_designator_index_mask | k_bsp3d_plane_designator_back_flag);

			bsp3d_test_sphere_recursive(data, node->child_indices[0]);

			data->stack_depth--;

			match_assert(THIS_FILE, 564, data->stack_depth>=0 && data->stack_depth<MAXIMUM_BSP3D_DEPTH);

			data->plane_stack[data->stack_depth++] = (short)(node->plane_index & k_bsp3d_plane_designator_index_mask);

			bsp3d_test_sphere_recursive(data, node->child_indices[1]);

			data->stack_depth--;
		}
		else
		{
			bsp3d_test_sphere_recursive(data, node->child_indices[above]);
		}
	}
	else if (child_index != NONE)
	{
		long leaf_index = child_index & k_small_bsp3d_child_index_mask;
		small_collision_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&bsp->leaves, leaf_index, small_collision_leaf);
		long reference_index;

		if (data->result->leaf_count < MAXIMUM_COLLISION_LEAVES_PER_TEST)
		{
			data->result->leaf_indices[data->result->leaf_count++] = leaf_index;
		}

		for (reference_index = leaf->first_bsp2d_reference_index;
			reference_index < leaf->first_bsp2d_reference_index + leaf->bsp2d_reference_count;
			reference_index++)
		{
			small_bsp2d_reference const *reference = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp2d_references, reference_index, small_bsp2d_reference);
			short stack_index;

			for (stack_index = 0; stack_index < data->stack_depth; stack_index++)
			{
				if (data->plane_stack[stack_index] == reference->plane_designator)
				{
					real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.planes, reference->plane_designator & k_bsp3d_plane_designator_index_mask, real_plane3d);
					real d = plane3d_distance_to_point(plane, data->center);
					real_point3d center_projected_on_plane;

					point_from_line3d(data->center, &plane->n, -d, &center_projected_on_plane);

					data->projection_axis = projection_from_vector3d(&plane->n);
					data->projection_sign = projection_sign_from_vector3d(&plane->n, data->projection_axis) != ((reference->plane_designator & k_bsp3d_plane_designator_back_flag) != 0);

					project_point3d(&center_projected_on_plane, data->projection_axis, data->projection_sign, &data->center2d);

					bsp2d_test_sphere_recursive(data, reference->root_index);
					break;
				}
			}
		}
	}
}

/* Only the Xbox has something to prefetch with. */
#ifdef _XBOX
#define sse_prefetch_L1(address) _mm_prefetch((char const *)(address), _MM_HINT_NTA)
#else
inline void sse_prefetch_L1(void *address)
{
}
#endif

inline void prefetch_node(collision_bsp const *bsp, long index)
{
	if (!(index & k_small_bsp3d_leaf_flag))
	{
		small_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->bsp3d.nodes, (short)(index & k_small_bsp3d_child_index_mask), small_bsp3d_node);

		sse_prefetch_L1((void *)node);
	}
	else if (index != NONE)
	{
		long leaf_index = index & k_small_bsp3d_child_index_mask;
		small_collision_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&bsp->leaves, leaf_index, small_collision_leaf);

		sse_prefetch_L1((void *)leaf);
	}
}

static void bsp2d_test_sphere_recursive(test_sphere_data *data, long child_index)
{
	if (!(child_index & k_small_bsp2d_leaf_flag))
	{
		small_bsp2d_node const *node = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp2d.nodes, child_index & k_small_bsp2d_child_index_mask, small_bsp2d_node);
		real d = plane2d_distance_to_point(&node->plane, &data->center2d);
		bool below = d <= data->radius;
		bool above = d >= -data->radius;

		if (below)
		{
			bsp2d_test_sphere_recursive(data, node->child_indices[0]);
		}

		if (above)
		{
			bsp2d_test_sphere_recursive(data, node->child_indices[1]);
		}
	}
	else
	{
		collision_surface_test_sphere(data, child_index & k_small_bsp2d_child_index_mask);
	}
}

static void collision_surface_test_sphere(test_sphere_data *data, long surface_index)
{
	small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&data->bsp->surfaces, surface_index, small_collision_surface);

	if (!TEST_BIT(surface->flags, _collision_surface_breakable_bit) ||
		surface->breakable_surface_index < 0 || surface->breakable_surface_index >= data->breakable_surface_count ||
		BIT_VECTOR_TEST_FLAG((unsigned long const *)data->breakable_surface_flags, surface->breakable_surface_index))
	{
		bool vertex_or_edge_added = false;

#ifdef _XBOX
		{
			real distance_squared;
			long edge_index = surface->first_edge_index;
			real squared_radius = SQR(data->radius);
			real *distance_squared_pointer = &distance_squared;

			do
			{
				small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&data->bsp->edges, edge_index, small_collision_edge);
				bool edge_reversed = edge->surface_indices[1] == surface_index;
				long vertex_index = edge->vertex_indices[edge_reversed];
				real_point3d const *point = &TAG_BLOCK_GET_ELEMENT(&data->bsp->vertices, vertex_index, small_collision_vertex)->point;
				real_point3d const *a_point = point;
				real_point3d const *b_point = data->center;

				__asm
				{
					mov eax, distance_squared_pointer
					mov ecx, a_point
					movss xmm0, [ecx]
					movhps xmm0, [ecx + 04h]
					mov ecx, b_point
					movss xmm1, [ecx]
					movhps xmm1, [ecx + 04h]
					subps xmm0, xmm1
					mulps xmm0, xmm0
					movss xmm2, xmm0
					shufps xmm0, xmm0, 0Eh
					addss xmm2, xmm0
					shufps xmm0, xmm0, 39h
					addss xmm2, xmm0
					movss [eax], xmm2
				}

				if (distance_squared <= squared_radius)
				{
					add_feature(&data->result->vertex_count, data->result->vertex_indices, vertex_index);
					vertex_or_edge_added = true;
				}

				edge_index = edge->edge_indices[edge_reversed];
			}
			while (edge_index != surface->first_edge_index);
		}
#else
		{
			long edge_index = surface->first_edge_index;

			do
			{
				small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&data->bsp->edges, edge_index, small_collision_edge);
				bool edge_reversed = edge->surface_indices[1] == surface_index;
				long vertex_index = edge->vertex_indices[edge_reversed];
				real_point3d const *point = &TAG_BLOCK_GET_ELEMENT(&data->bsp->vertices, vertex_index, small_collision_vertex)->point;

				if (point_in_sphere(point, data->center, data->radius))
				{
					add_feature(&data->result->vertex_count, data->result->vertex_indices, vertex_index);
					vertex_or_edge_added = true;
				}

				edge_index = edge->edge_indices[edge_reversed];
			}
			while (edge_index != surface->first_edge_index);
		}
#endif

		{
			long edge_index = surface->first_edge_index;

			do
			{
				small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&data->bsp->edges, edge_index, small_collision_edge);
				bool edge_reversed = edge->surface_indices[1] == surface_index;
				real_point3d const *p0 = &TAG_BLOCK_GET_ELEMENT(&data->bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex)->point;
				real_point3d const *p1 = &TAG_BLOCK_GET_ELEMENT(&data->bsp->vertices, edge->vertex_indices[!edge_reversed], small_collision_vertex)->point;
				real_vector3d v;

				vector_from_points3d(p0, p1, &v);

				/* the parentheses around the radius change the code */
				if (fast_vector_intersects_sphere(p0, &v, data->center, (data->radius)))
				{
					add_feature(&data->result->edge_count, data->result->edge_indices, edge_index);
					vertex_or_edge_added = true;
				}

				edge_index = edge->edge_indices[edge_reversed];
			}
			while (edge_index != surface->first_edge_index);
		}

		{
			bool inside = true;

			if (!vertex_or_edge_added)
			{
				long edge_index = surface->first_edge_index;

				do
				{
					small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&data->bsp->edges, edge_index, small_collision_edge);
					bool edge_reversed = edge->surface_indices[1] == surface_index;
					real_point3d const *p0 = &TAG_BLOCK_GET_ELEMENT(&data->bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex)->point;
					real_point3d const *p1 = &TAG_BLOCK_GET_ELEMENT(&data->bsp->vertices, edge->vertex_indices[!edge_reversed], small_collision_vertex)->point;
					real_point2d q0;
					real_point2d q1;
					real_vector2d v0;
					real_vector2d v1;

					project_point3d(p0, data->projection_axis, data->projection_sign, &q0);
					project_point3d(p1, data->projection_axis, data->projection_sign, &q1);
					vector_from_points2d(&data->center2d, &q0, &v0);
					vector_from_points2d(&data->center2d, &q1, &v1);

					if (cross_product2d(&v0, &v1) < 0.0f)
					{
						inside = false;
						break;
					}

					edge_index = edge->edge_indices[edge_reversed];
				}
				while (edge_index != surface->first_edge_index);
			}

			if (vertex_or_edge_added || inside)
			{
				add_feature(&data->result->surface_count, data->result->surface_indices, surface_index);
			}
		}
	}
}

static void add_feature(long *count, long *indices, long index)
{
	short index_index;

	for (index_index = 0; index_index < *count; index_index++)
	{
		if (indices[index_index] == index)
		{
			return;
		}
	}

	if (*count < MAXIMUM_COLLISION_FEATURES_PER_TEST)
	{
		indices[*count] = index;
		(*count)++;
	}
}

bool collision_bsp_test_vector(unsigned long flags, collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *point, real_vector3d const *vector, real maximum_t, collision_bsp_test_vector_result *result)
{
	test_vector_data data;
	short collision_function = bsp == global_collision_bsp ? _collision_function_structure_bsp_vector : _collision_function_object_bsp_vector;
	bool collision;

	collision_log_usage(collision_function);
	collision_log_start_time(&vector_start_time);

	data.flags = flags;
	data.bsp = bsp;
	data.breakable_surface_count = breakable_surface_count;
	data.breakable_surface_flags = breakable_surface_flags;

	data.point = point;
	data.vector = vector;

	data.result = result;

	result->t = maximum_t < 0.0f ? 0.0f : maximum_t;

	result->leaf_count = 0;
	data.last_leaf_index = NONE;
	data.last_contents = _contents_unknown;
	data.last_plane_index = NONE;

	collision = collision_bsp_test_vector_recursive(
		&data,
		0,
		0.0f,
		PIN(maximum_t, 0.0f, 1.0f));

	collision_log_end_time(collision_function, vector_start_time);

	return collision;
}

static bool collision_bsp_test_vector_recursive(test_vector_data *data, long child_index, real t0, real t1)
{
	if (!(child_index & k_small_bsp3d_leaf_flag))
	{
		small_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.nodes, child_index & k_small_bsp3d_child_index_mask, small_bsp3d_node);
		real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.planes, node->plane_index, real_plane3d);
		real pn_d = plane3d_distance_to_point(plane, data->point);
		real vn = dot_product3d(data->vector, &plane->n);
		real d0 = pn_d + vn * t0;
		real d1 = pn_d + vn * t1;
		bool below = d0 < 0.0f || d1 < 0.0f;
		bool above = d0 >= 0.0f || d1 >= 0.0f;

		if (below && above)
		{
			bool node_reversed = vn > 0.0f;
			real t = -pn_d / vn;

			if (collision_bsp_test_vector_recursive(data, node->child_indices[!node_reversed], t0, t))
			{
				return true;
			}

			if (data->result->t <= t)
			{
				return false;
			}

			data->last_plane_index = node->plane_index;

			if (collision_bsp_test_vector_recursive(data, node->child_indices[node_reversed], t, t1))
			{
				return true;
			}
		}
		else if (collision_bsp_test_vector_recursive(data, node->child_indices[above], t0, t1))
		{
			return true;
		}
	}
	else
	{
		long leaf_index = NONE;
		byte contents = _contents_solid;
		long test_leaf_index = NONE;
		bool test_surface_flag = false;

		if (child_index != NONE)
		{
			leaf_index = child_index & k_small_bsp3d_child_index_mask;
			contents = TEST_BIT(TAG_BLOCK_GET_ELEMENT(&data->bsp->leaves, leaf_index, small_collision_leaf)->flags, _collision_leaf_contains_two_sided_bit) ? (byte)_contents_semi_empty : (byte)_contents_empty;
		}

		if (TEST_BIT(data->flags, _collision_bsp_test_front_facing_surfaces_bit) &&
			(data->last_contents == _contents_empty || data->last_contents == _contents_semi_empty) &&
			contents == _contents_solid)
		{
			test_leaf_index = data->last_leaf_index;
		}
		else if (TEST_BIT(data->flags, _collision_bsp_test_back_facing_surfaces_bit) &&
			data->last_contents == _contents_solid &&
			(contents == _contents_empty || contents == _contents_semi_empty))
		{
			test_leaf_index = leaf_index;
		}
		else if (!TEST_BIT(data->flags, _collision_bsp_test_ignore_two_sided_surfaces_bit) &&
			data->last_contents == _contents_semi_empty &&
			contents == _contents_semi_empty)
		{
			test_leaf_index = TEST_BIT(data->flags, _collision_bsp_test_front_facing_surfaces_bit) ? data->last_leaf_index : leaf_index;
			test_surface_flag = true;
		}

		if (test_leaf_index != NONE)
		{
			long surface_index = collision_leaf_test_vector(data->bsp, data->breakable_surface_count, data->breakable_surface_flags, data->point, data->vector, test_leaf_index, data->last_plane_index, t0, test_surface_flag);

			if (surface_index != NONE)
			{
				small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&data->bsp->surfaces, surface_index, small_collision_surface);

				if ((!TEST_BIT(surface->flags, _collision_surface_invisible_bit) || !TEST_BIT(data->flags, _collision_bsp_test_ignore_invisible_surfaces_bit)) &&
					(!TEST_BIT(surface->flags, _collision_surface_breakable_bit) || !TEST_BIT(data->flags, _collision_bsp_test_ignore_breakable_surfaces_bit)))
				{
					data->result->t = t0;
					data->result->plane = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.planes, data->last_plane_index, real_plane3d);
					data->result->surface_index = surface_index;
					data->result->plane_designator = surface->plane_designator;
					data->result->flags = surface->flags;
					data->result->breakable_surface_index = surface->breakable_surface_index;
					data->result->material_index = surface->material_index;

					return true;
				}
			}
		}

		if (leaf_index != NONE)
		{
			if (data->result->leaf_count < MAXIMUM_COLLISION_LEAVES_PER_TEST)
			{
				data->result->leaf_indices[data->result->leaf_count++] = leaf_index;
			}
			else
			{
				data->result->leaf_indices[MAXIMUM_COLLISION_LEAVES_PER_TEST - 1] = leaf_index;
			}
		}

		data->last_leaf_index = leaf_index;
		data->last_contents = contents;
	}

	return false;
}

static long collision_leaf_test_vector(collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *point, real_vector3d const *vector, long leaf_index, long plane_index, real t, bool test_surface_flag)
{
	small_collision_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&bsp->leaves, leaf_index, small_collision_leaf);
	long reference_index;

	for (reference_index = leaf->first_bsp2d_reference_index;
		reference_index < leaf->first_bsp2d_reference_index + leaf->bsp2d_reference_count;
		reference_index++)
	{
		small_bsp2d_reference const *reference = TAG_BLOCK_GET_ELEMENT(&bsp->bsp2d_references, reference_index, small_bsp2d_reference);

		if ((reference->plane_designator & k_bsp3d_plane_designator_index_mask) == plane_index)
		{
			real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->bsp3d.planes, plane_index, real_plane3d);
			short projection_axis = projection_from_vector3d(&plane->n);
			bool projection_sign = projection_sign_from_vector3d(&plane->n, projection_axis) != ((reference->plane_designator & k_bsp3d_plane_designator_back_flag) != 0);
			real_point3d p3d;
			real_point2d p2d;
			long surface_index;

			point_from_line3d(point, vector, t, &p3d);
			project_point3d(&p3d, projection_axis, projection_sign, &p2d);

			surface_index = small_bsp2d_test_point(&bsp->bsp2d, &p2d, reference->root_index);

			if (!test_surface_flag || collision_surface_test_point(bsp, breakable_surface_count, breakable_surface_flags, surface_index, projection_axis, projection_sign, &p2d))
			{
				return surface_index;
			}
		}
	}

	return NONE;
}

static bool collision_surface_test_point(collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, long surface_index, short projection_axis, bool projection_sign, real_point2d const *point)
{
	small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface);
	long edge_index;

	if (breakable_surface_flags &&
		TEST_BIT(surface->flags, _collision_surface_breakable_bit) &&
		surface->breakable_surface_index >= 0 && surface->breakable_surface_index < breakable_surface_count &&
		!BIT_VECTOR_TEST_FLAG((unsigned long const *)breakable_surface_flags, surface->breakable_surface_index))
	{
		return false;
	}

	edge_index = surface->first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		small_collision_vertex const *vertex0 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex);
		small_collision_vertex const *vertex1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!edge_reversed], small_collision_vertex);
		real_point2d p0;
		real_point2d p1;
		real_vector2d v;
		real_vector2d e;

		project_point3d(&vertex0->point, projection_axis, projection_sign, &p0);
		project_point3d(&vertex1->point, projection_axis, projection_sign, &p1);
		vector_from_points2d(&p0, point, &v);
		vector_from_points2d(&p0, &p1, &e);

		if (cross_product2d(&v, &e) > 0.0f)
		{
			return false;
		}

		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != surface->first_edge_index);

	return true;
}

bool collision_bsp_test_pill(collision_bsp const *bsp, real_point3d const *point, real_vector3d const *vector, real radius, real maximum_t, collision_bsp_test_pill_result *result)
{
	test_pill_data data;

	data.bsp = bsp;
	data.point = point;
	data.vector = vector;
	data.radius = radius;
	data.result = result;
	data.stack_depth = 0;

	result->t = FLOOR(maximum_t, 0.0f);
	result->leaf_count = 0;

	return bsp3d_test_pill_recursive(&data, 0);
}

static bool bsp3d_test_pill_recursive(test_pill_data *data, long child_index)
{
	bool hit = false;

	if (!(child_index & k_small_bsp3d_leaf_flag))
	{
		small_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.nodes, child_index & k_small_bsp3d_child_index_mask, small_bsp3d_node);
		real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.planes, node->plane_index, real_plane3d);
		real pn_d = plane3d_distance_to_point(plane, data->point);
		real vn = dot_product3d(data->vector, &plane->n);
		real d0 = pn_d;
		real d1 = pn_d + vn;
		bool below = d0 <= data->radius + BSP3D_TEST_PILL_EPSILON || d1 <= data->radius + BSP3D_TEST_PILL_EPSILON;
		bool above = d0 >= -data->radius - BSP3D_TEST_PILL_EPSILON || d1 >= -data->radius - BSP3D_TEST_PILL_EPSILON;

		if (below && above)
		{
			bool plane_negated = vn > 0.0f;

			match_assert(THIS_FILE, 1256, data->stack_depth>=0 && data->stack_depth<MAXIMUM_BSP3D_DEPTH);

			data->plane_stack[data->stack_depth++] = (short)(node->plane_index & k_bsp3d_plane_designator_index_mask | (plane_negated ? k_bsp3d_plane_designator_back_flag : 0));

			if (bsp3d_test_pill_recursive(data, node->child_indices[!plane_negated]))
			{
				hit = true;
			}

			data->stack_depth--;

			if (bsp3d_test_pill_recursive(data, node->child_indices[plane_negated]))
			{
				hit = true;
			}
		}
		else
		{
			if (bsp3d_test_pill_recursive(data, node->child_indices[above]))
			{
				hit = true;
			}
		}
	}
	else if (child_index != NONE)
	{
		long leaf_index = child_index & k_small_bsp3d_child_index_mask;

		{
			small_collision_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&data->bsp->leaves, leaf_index, small_collision_leaf);
			long reference_index;

			for (reference_index = leaf->first_bsp2d_reference_index;
				reference_index < leaf->first_bsp2d_reference_index + leaf->bsp2d_reference_count;
				reference_index++)
			{
				small_bsp2d_reference const *reference = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp2d_references, reference_index, small_bsp2d_reference);
				short stack_index;

				for (stack_index = 0; stack_index < data->stack_depth; stack_index++)
				{
					if (data->plane_stack[stack_index] == reference->plane_designator)
					{
						real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.planes, reference->plane_designator & k_bsp3d_plane_designator_index_mask, real_plane3d);
						real pn_d = plane3d_distance_to_point(plane, data->point);
						real vn = dot_product3d(data->vector, &plane->n);
						real t = 0.0f;

						if (vn != 0.0f)
						{
							real oovn = 1.0f / vn;

							t = -pn_d * oovn - fabs(oovn) * data->radius;
							t = PIN(t, 0.0f, 1.0f);
						}

						if (data->result->t > t)
						{
							real_point3d p3d;
							real_point2d p2d;
							long surface_index;

							data->projection_axis = projection_from_vector3d(&plane->n);
							data->projection_sign = projection_sign_from_vector3d(&plane->n, data->projection_axis) != ((reference->plane_designator & k_bsp3d_plane_designator_back_flag) != 0);

							point_from_line3d(data->point, data->vector, t, &p3d);
							point_from_line3d(&p3d, &plane->n, -plane3d_distance_to_point(plane, &p3d), &p3d);
							project_point3d(&p3d, data->projection_axis, data->projection_sign, &p2d);

							surface_index = small_bsp2d_test_point(&data->bsp->bsp2d, &p2d, reference->root_index);

							if (collision_surface_test_point(data->bsp, 0, NULL, surface_index, data->projection_axis, data->projection_sign, &p2d))
							{
								small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&data->bsp->surfaces, surface_index, small_collision_surface);

								data->result->t = t;

								if (reference->plane_designator & k_bsp3d_plane_designator_back_flag)
								{
									plane3d_negate(plane, &data->result->plane);
								}
								else
								{
									data->result->plane = *plane;
								}

								data->result->surface_index = surface_index;
								data->result->material_index = surface->material_index;

								hit = true;
							}

							{
								real_point3d p3d;

								point_from_line3d(data->point, &plane->n, (-pn_d), &p3d);
								project_point3d(&p3d, data->projection_axis, data->projection_sign, &data->p2d);
							}

							{
								real_vector3d v3d;

								point_from_line3d((real_point3d const *)data->vector, &plane->n, (-vn), (real_point3d *)&v3d);
								project_point3d((real_point3d const *)&v3d, data->projection_axis, data->projection_sign, (real_point2d *)&data->v2d);
							}

							if (bsp2d_test_pill_recursive(data, reference->root_index))
							{
								hit = true;
							}
						}

						break;
					}
				}
			}
		}

		if (data->result->leaf_count < MAXIMUM_COLLISION_LEAVES_PER_TEST)
		{
			data->result->leaf_indices[data->result->leaf_count++] = leaf_index;
		}
		else
		{
			data->result->leaf_indices[MAXIMUM_COLLISION_LEAVES_PER_TEST - 1] = leaf_index;
		}
	}

	return hit;
}

static bool bsp2d_test_pill_recursive(test_pill_data *data, long child_index)
{
	bool hit = false;

	if (!(child_index & k_small_bsp2d_leaf_flag))
	{
		small_bsp2d_node const *node = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp2d.nodes, child_index & k_small_bsp2d_child_index_mask, small_bsp2d_node);
		real pn_d = plane2d_distance_to_point(&node->plane, &data->p2d);
		real vn = dot_product2d(&data->v2d, &node->plane.n);
		real d0 = pn_d;
		real d1 = pn_d + vn;
		bool below = d0 <= data->radius + BSP2D_TEST_PILL_EPSILON || d1 <= data->radius + BSP2D_TEST_PILL_EPSILON;
		bool above = d0 >= -data->radius - BSP2D_TEST_PILL_EPSILON || d1 >= -data->radius - BSP2D_TEST_PILL_EPSILON;

		if (below && bsp2d_test_pill_recursive(data, node->child_indices[0]) ||
			above && bsp2d_test_pill_recursive(data, node->child_indices[1]))
		{
			hit = true;
		}
	}
	else
	{
		if (collision_surface_test_pill(data, child_index & k_small_bsp2d_child_index_mask))
		{
			hit = true;
		}
	}

	return hit;
}

static bool collision_surface_test_pill(test_pill_data *data, long surface_index)
{
	bool hit = false;
	small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&data->bsp->surfaces, surface_index, small_collision_surface);
	long edge_index = surface->first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&data->bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		real_point3d const *p0 = &TAG_BLOCK_GET_ELEMENT(&data->bsp->vertices, edge->vertex_indices[edge_reversed], small_collision_vertex)->point;
		real_point3d const *p1 = &TAG_BLOCK_GET_ELEMENT(&data->bsp->vertices, edge->vertex_indices[!edge_reversed], small_collision_vertex)->point;
		real_vector3d v;
		real t;
		real u;

		vector_from_points3d(p0, p1, &v);

		if (pill_test_vector(p0, &v, data->radius, data->point, data->vector, &t, &u) && data->result->t > t)
		{
			real_point3d p;
			real_point3d q;

			data->result->t = t;

			point_from_line3d(p0, &v, u, &p);
			point_from_line3d(data->point, data->vector, t, &q);
			vector_from_points3d(&p, &q, &data->result->plane.n);
			normalize3d(&data->result->plane.n);

			data->result->plane.d = REAL_MAX;
			data->result->surface_index = surface_index;
			data->result->material_index = surface->material_index;

			hit = true;
		}

		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != surface->first_edge_index);

	return hit;
}

static bool pill_test_vector(real_point3d const *base, real_vector3d const *height, real width, real_point3d const *point, real_vector3d const *vector, real *t_reference, real *u_reference)
{
	real hh;
	real hv;
	real vv;
	real a;
	real_vector3d x;

	vector_from_points3d(base, point, &x);

	hh = magnitude_squared3d(height);
	hv = dot_product3d(height, vector);
	vv = magnitude_squared3d(vector);
	a = hh * vv - hv * hv;

	if (a != 0.0f)
	{
		real hx = dot_product3d(height, &x);
		real vx = dot_product3d(vector, &x);
		real xx = magnitude_squared3d(&x);
		real ww = width * width;
		real b = hx * hv - hh * vx;
		real c = (xx - ww) * hh - hx * hx;
		real d = b * b - a * c;

		if (d >= 0.0f)
		{
			real r = square_root(d);
			real ooa = 1.0f / a;
			real t_in = -(b + r) * ooa;
			real t_out = -(b - r) * ooa;

			if (t_in <= 1.0f && t_out >= 0.0f)
			{
				real t = FLOOR(t_in, 0.0f);
				real u = hv * t + hx;

				if (u < 0.0f)
				{
					if (sphere_test_vector(base, width, point, vector, t_reference))
					{
						*u_reference = 0.0f;
						return true;
					}
				}
				else if (u > hh)
				{
					real_point3d center;

					center.x = base->x + height->i;
					center.y = base->y + height->j;
					center.z = base->z + height->k;

					if (sphere_test_vector(&center, width, point, vector, t_reference))
					{
						*u_reference = 1.0f;
						return true;
					}
				}
				else
				{
					*t_reference = t;
					*u_reference = u / hh;
					return true;
				}
			}
		}
	}

	return false;
}

static bool sphere_test_vector(real_point3d const *center, real radius, real_point3d const *point, real_vector3d const *vector, real *t_reference)
{
	real_vector3d x;
	real xx_rr;
	real xv;

	vector_from_points3d(point, center, &x);

	xx_rr = magnitude_squared3d(&x) - radius * radius;

	if (xx_rr <= 0.0f)
	{
		*t_reference = 0.0f;
		return true;
	}

	xv = dot_product3d(&x, vector);

	if (xv > 0.0f)
	{
		real vv = magnitude_squared3d(vector);
		real d = xv * xv - vv * xx_rr;

		if (d >= 0.0f)
		{
			real t = (xv - square_root(d)) / vv;

			if (t <= 1.0f)
			{
				*t_reference = t;
				return true;
			}
		}
	}

	return false;
}

bool collision_bsp_test_pill_new(collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *point, real_vector3d const *vector, real radius, real *t, real_vector3d *normal)
{
	test_pill_new_data data;

	data.bsp = bsp;
	data.breakable_surface_count = breakable_surface_count;
	data.breakable_surface_flags = breakable_surface_flags;

	data.point = point;
	data.vector = vector;
	data.radius = radius;

	data.t = t;
	data.normal = normal;

	data.last_leaf_index = NONE;
	data.last_contents = _contents_unknown;
	data.last_plane_designator = NONE;

	*t = FLT_MAX;

	return collision_bsp_test_pill_new_recursive(&data, 0, 0.0f, 1.0f);
}

static bool collision_bsp_test_pill_new_recursive(test_pill_new_data *data, long child_index, real t0, real t1)
{
	if (!(child_index & k_small_bsp3d_leaf_flag))
	{
		small_bsp3d_node *node = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.nodes, child_index & k_small_bsp3d_child_index_mask, small_bsp3d_node);
		real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.planes, node->plane_index, real_plane3d);
		real pn_d = plane3d_distance_to_point(plane, data->point);
		real vn = dot_product3d(data->vector, &plane->n);
		real d0 = t0 * vn + pn_d;
		real d1 = t1 * vn + pn_d;
		bool below = d0 < data->radius || d1 < data->radius;
		bool above = d0 > -data->radius || d1 > -data->radius;

		if (below && above)
		{
			bool hit = false;
			bool node_reversed = vn > 0.0f;
			real max_t;
			real min_t;

			if (vn != 0.0f)
			{
				real one_over_vn = 1.0f / vn;
				real t_below = -(pn_d + data->radius) * one_over_vn;
				real t_above = -(pn_d - data->radius) * one_over_vn;

				max_t = MAX(t_below, t_above);
				min_t = MIN(t_below, t_above);

				max_t = PIN(max_t, t0, t1);
				min_t = PIN(min_t, t0, t1);
			}
			else
			{
				max_t = t1;
				min_t = t0;
			}

			hit |= collision_bsp_test_pill_new_recursive(data, node->child_indices[!node_reversed], t0, max_t);

			if (hit)
			{
				if (min_t >= *data->t)
				{
					return true;
				}

				t1 = *data->t;
			}

			data->last_plane_designator = (short)(node->plane_index & k_bsp3d_plane_designator_index_mask | (node_reversed ? k_bsp3d_plane_designator_back_flag : 0));
			hit |= collision_bsp_test_pill_new_recursive(data, node->child_indices[node_reversed], min_t, t1);

			return hit;
		}

		return collision_bsp_test_pill_new_recursive(data, node->child_indices[above], t0, t1);
	}
	else
	{
		if (child_index == NONE && data->last_plane_designator != NONE)
		{
			real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&data->bsp->bsp3d.planes, data->last_plane_designator & k_bsp3d_plane_designator_index_mask, real_plane3d);

			*data->t = t0;
			if (data->last_plane_designator & k_bsp3d_plane_designator_back_flag)
			{
				negate_vector3d(&plane->n, data->normal);
			}
			else
			{
				*data->normal = plane->n;
			}

			return true;
		}

		return false;
	}
}

void render_debug_collision_vertex(collision_bsp const *bsp, long vertex_index, real_matrix4x3 const *matrix, real size, real_argb_color const *color)
{
	real_point3d transformed_point;
	real_point3d const *point = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, vertex_index, small_collision_vertex)->point;

	if (matrix)
	{
		point = matrix4x3_transform_point(matrix, point, &transformed_point);
	}

	OLD_render_debug_point(true, point, size, color);
}

void render_debug_collision_edge(collision_bsp const *bsp, long edge_index, real_matrix4x3 const *matrix, real_argb_color const *color)
{
	small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
	real_point3d const *point0 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[0], small_collision_vertex)->point;
	real_point3d const *point1 = &TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[1], small_collision_vertex)->point;
	real_point3d transformed_point0;
	real_point3d transformed_point1;

	if (matrix)
	{
		point0 = matrix4x3_transform_point(matrix, point0, &transformed_point0);
		point1 = matrix4x3_transform_point(matrix, point1, &transformed_point1);
	}

	OLD_render_debug_line(true, point0, point1, color);
}

void render_debug_collision_surface(collision_bsp const *bsp, long surface_index, real_matrix4x3 const *matrix, real_argb_color const *color)
{
	long first_edge_index = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface)->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;

		render_debug_collision_edge(bsp, edge_index, matrix, color);
		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != first_edge_index);
}

void render_debug_collision_bsp(collision_bsp const *bsp, real_matrix4x3 const *matrix)
{
	long edge_index;

	for (edge_index = 0; edge_index < bsp->edges.count; edge_index++)
	{
		render_debug_collision_edge(bsp, edge_index, matrix, global_real_argb_green);
	}
}
