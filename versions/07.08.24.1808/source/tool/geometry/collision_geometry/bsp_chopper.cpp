/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tool/geometry/collision_geometry/bsp_chopper.h"
#include "tool/geometry/collision_geometry/real_polygon.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\bsp_chopper.cpp"

/* ---------- code */

bsp_chopper::bsp_chopper(long node_count, large_bsp3d_node const *const nodes, long plane_count, real_plane3d const *const planes, real clip_epsilon, bool snap_to_plane)
{
	epsilon = clip_epsilon;
	this->snap_to_plane = snap_to_plane;
	current_depth = 0;

	match_assert_valid_real(THIS_FILE, 33, epsilon);

	set_arrays(node_count, nodes, plane_count, planes);
	csmemset(node_stack, NONE, sizeof(node_stack));
}

inline bsp_chopper::~bsp_chopper()
{
}

large_bsp3d_node const &bsp_chopper::get_node(long node_index) const
{
	match_assert(THIS_FILE, 46, node_index>=0 && node_index<node_count);

	return nodes[node_index];
}

real_plane3d const &bsp_chopper::get_plane(long plane_index) const
{
	match_assert(THIS_FILE, 54, plane_index>=0 && plane_index<plane_count);

	return planes[plane_index];
}

bsp_line_chopper::bsp_line_chopper(long node_count, large_bsp3d_node const *const nodes, long plane_count, real_plane3d const *const planes, real epsilon, bool snap_to_plane)
	: bsp_chopper(node_count, nodes, plane_count, planes, epsilon, snap_to_plane)
{
}

void bsp_line_chopper::chop(real_point3d const *point, real_vector3d const *vector)
{
	if (node_count > 0)
	{
		this->point = point;
		this->vector = vector;
		current_depth = 0;
		chop_recursive(0, 0.0f, 1.0f);
	}
}

void bsp_line_chopper::chop_recursive(long child_index, real t0, real t1)
{
	if (!LARGE_BSP3D_CHILD_INDEX_IS_LEAF(child_index))
	{
		long node_index = child_index;
		long plane_index;
		long child_indices[2];
		large_bsp3d_node const &node = get_node(node_index);

		plane_index = node.plane_index;
		child_indices[0] = node.child_indices[0];
		child_indices[1] = node.child_indices[1];

		real_plane3d const &plane = get_plane(plane_index);
		real distance = plane3d_distance_to_point(&plane, point);
		real slope = dot_product3d(vector, &plane.n);
		real distance0 = slope * t0 + distance;
		real distance1 = slope * t1 + distance;
		bool below = distance0 + epsilon < 0.0f || distance1 + epsilon < 0.0f;
		bool above = distance0 - epsilon >= 0.0f || distance1 - epsilon >= 0.0f;

		if (below && above)
		{
			bool upward = slope > 0.0f;
			real offset = snap_to_plane ? 0.0f : (upward ? -epsilon : epsilon);
			real first_t1 = slope != 0.0f ? -(distance - offset) / slope : t1;
			real second_t0 = slope != 0.0f ? -(distance + offset) / slope : t0;

			push_node(node_index, !upward);
			chop_recursive(child_indices[!upward], t0, PIN(first_t1, t0, t1));
			pop_node();

			push_node(node_index, upward);
			chop_recursive(child_indices[upward], PIN(second_t0, t0, t1), t1);
			pop_node();
		}
		else
		{
			push_node(node_index, above);
			chop_recursive(child_indices[above], t0, t1);
			pop_node();
		}
	}
	else
	{
		leaf_handler(LARGE_BSP3D_LEAF_INDEX_FROM_CHILD_INDEX(child_index), t0, t1);
	}
}

bsp_polygon_chopper::bsp_polygon_chopper(long node_count, large_bsp3d_node const *const nodes, long plane_count, real_plane3d const *const planes, real epsilon, bool snap_to_plane, bool scale_epsilon)
	: bsp_chopper(node_count, nodes, plane_count, planes, epsilon, snap_to_plane)
{
	this->scale_epsilon = scale_epsilon;
}

void bsp_polygon_chopper::chop(real_polygon3d const &polygon, long polygon_plane_designator)
{
	if (node_count > 0 && polygon.count > 0)
	{
		this->polygon_plane_designator = polygon_plane_designator;
		if (this->polygon_plane_designator != NONE)
		{
			polygon_plane = get_plane(LARGE_BSP3D_DESIGNATOR_INDEX(this->polygon_plane_designator));
			if (LARGE_BSP3D_DESIGNATOR_FLAG(this->polygon_plane_designator))
			{
				plane3d_negate(&polygon_plane, &polygon_plane);
			}
		}

		current_depth = 0;
		chop_recursive(0, polygon, NONE);
	}
}

bool bsp_polygon_chopper::chop_polygon(long plane_index, real_polygon3d const &polygon, real_polygon3d &below_polygon, real_polygon3d &above_polygon)
{
	bool polygon_on_plane = LARGE_BSP3D_DESIGNATOR_INDEX(polygon_plane_designator) == plane_index;

	if (polygon_on_plane)
	{
		if (LARGE_BSP3D_DESIGNATOR_FLAG(polygon_plane_designator))
		{
			below_polygon.resize(polygon.count);
			csmemcpy(below_polygon.get_elements(), polygon.get_elements(), polygon.count * polygon.element_size);
			match_assert(THIS_FILE, 267, above_polygon.count==0);
		}
		else
		{
			match_assert(THIS_FILE, 272, below_polygon.count==0);
			above_polygon.resize(polygon.count);
			csmemcpy(above_polygon.get_elements(), polygon.get_elements(), polygon.count * polygon.element_size);
		}
	}
	else
	{
		real_plane3d const &plane = get_plane(plane_index);
		real plane_epsilon;

		if (scale_epsilon)
		{
			match_assert(THIS_FILE, 287, polygon_plane_designator!=NONE);
			plane_epsilon = cross_product_magnitude3d(&polygon_plane.n, &plane.n) * epsilon;
		}
		else
		{
			plane_epsilon = epsilon;
		}

		polygon.clip(plane, false, plane_epsilon, snap_to_plane, below_polygon);
		polygon.clip(plane, true, plane_epsilon, snap_to_plane, above_polygon);
	}

	return polygon_on_plane;
}

bool bsp_polygon_chopper::node_handler(long node_index, real_polygon3d const &polygon)
{
	return false;
}

void bsp_polygon_chopper::chop_recursive(long child_index, real_polygon3d const &polygon, long on_node_index)
{
	if (!LARGE_BSP3D_CHILD_INDEX_IS_LEAF(child_index))
	{
		long node_index = child_index;
		real_polygon3d below_polygon;
		real_polygon3d above_polygon;
		long plane_index;
		long child_indices[2];
		bool done = false;
		large_bsp3d_node const &node = get_node(node_index);

		plane_index = node.plane_index;
		child_indices[0] = node.child_indices[0];
		child_indices[1] = node.child_indices[1];

		if (chop_polygon(plane_index, polygon, below_polygon, above_polygon))
		{
			on_node_index = node_index;
			done = node_handler(on_node_index, polygon);
		}

		if (!done)
		{
			if (below_polygon.count > 0)
			{
				push_node(node_index, false);
				chop_recursive(child_indices[0], below_polygon, on_node_index);
				pop_node();
			}
			if (above_polygon.count > 0)
			{
				push_node(node_index, true);
				chop_recursive(child_indices[1], above_polygon, on_node_index);
				pop_node();
			}
		}
	}
	else
	{
		long leaf_index = LARGE_BSP3D_LEAF_INDEX_FROM_CHILD_INDEX(child_index);

		leaf_handler(leaf_index, polygon, on_node_index);
	}
}

bsp_connection_builder::bsp_connection_builder(long node_count, large_bsp3d_node const *const nodes, long plane_count, real_plane3d const *const planes, real epsilon, bool snap_to_plane, bool scale_epsilon)
	: bsp_polygon_chopper(node_count, nodes, plane_count, planes, epsilon, snap_to_plane, scale_epsilon)
{
}

void bsp_connection_builder::build_connections(real_polygon3d const &polygon, long polygon_plane_designator)
{
	match_assert(THIS_FILE, 343, polygon_plane_designator!=NONE);

	chop(polygon, polygon_plane_designator);
}

bool bsp_connection_builder::node_handler(long node_index, real_polygon3d const &polygon)
{
	large_bsp3d_node const &node = get_node(node_index);

	build_connections_recursive(node.child_indices[0], polygon, NONE, node.child_indices[1]);

	return true;
}

/* First goes down the back child of the node of the polygon, and from each leaf there down the front child. */
void bsp_connection_builder::build_connections_recursive(long child_index, real_polygon3d const &polygon, long below_leaf_index, long above_child_index)
{
	if (!LARGE_BSP3D_CHILD_INDEX_IS_LEAF(child_index))
	{
		long node_index = child_index;
		real_polygon3d below_polygon;
		real_polygon3d above_polygon;
		long plane_index;
		long child_indices[2];
		bool polygon_on_plane;
		large_bsp3d_node const &node = get_node(node_index);

		plane_index = node.plane_index;
		child_indices[0] = node.child_indices[0];
		child_indices[1] = node.child_indices[1];
		polygon_on_plane = chop_polygon(plane_index, polygon, below_polygon, above_polygon);

		match_assert(THIS_FILE, 417, !polygon_on_plane);

		if (below_polygon.count > 0)
		{
			push_node(node_index, false);
			build_connections_recursive(child_indices[0], below_polygon, below_leaf_index, above_child_index);
			pop_node();
		}
		if (above_polygon.count > 0)
		{
			push_node(node_index, true);
			build_connections_recursive(child_indices[1], above_polygon, below_leaf_index, above_child_index);
			pop_node();
		}
	}
	else if (child_index != NONE)
	{
		long leaf_index = LARGE_BSP3D_DESIGNATOR_INDEX(child_index);

		if (below_leaf_index == NONE)
		{
			build_connections_recursive(above_child_index, polygon, leaf_index, NONE);
		}
		else
		{
			connection_handler(below_leaf_index, leaf_index, polygon);
		}
	}
}
