/* ---------- headers */

#include "stdafx.h"

#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/game_view_message.h"
#include "scenario/scenario.h"

#include <algorithm>
#include <boost/scoped_ptr.hpp>

/* ---------- constants */

#define SPHERE_TREE_TEST_DISTANCE 100.0f

enum
{
	SPHERE_TREE_TEST_NODE_TAG = 'spht',
	SPHERE_TREE_TEST_DIVISIONS = 40,

	MAXIMUM_SPHERES_PER_TREE = 2048
};

enum
{
	_sphere_tree_axis_x = 0,
	_sphere_tree_axis_y,
	_sphere_tree_axis_z,
	_sphere_tree_axis_radius,

	NUMBER_OF_SPHERE_TREE_AXES
};

/* ---------- types */

union s_tree_sphere
{
	real n[NUMBER_OF_SPHERE_TREE_AXES];
	struct
	{
		real center[3];
		real radius;
	};
};

/* The smallest and the largest value on each axis. */
union s_sphere_tree_bounds
{
	real n[2 * NUMBER_OF_SPHERE_TREE_AXES];
	struct
	{
		real x0, x1;
		real y0, y1;
		real z0, z1;
		real minimum_radius, maximum_radius;
	};
};

/* The first child, with the smaller values, follows its parent. */
struct s_sphere_tree_node
{
	long sphere_index;
	long second_child_index;
	long axis;
};

typedef c_static_array<long, MAXIMUM_SPHERES_PER_TREE> c_sphere_index_array;
typedef c_static_flags<MAXIMUM_SPHERES_PER_TREE> c_sphere_flags;

struct s_sphere_index_range
{
	c_sphere_index_array *m_parent_array;
	long m_first_index;
	long m_one_past_last_index;
};

/* ---------- prototypes/LEAF_DEBUG_GAME_VIEW_MESSAGE_HANDLER.CPP */

long leaf_index_from_ray(real_point3d const *point, real_vector3d const *vector);

/* ---------- prototypes */

inline bool line_intersects_sphere_tree_bounds(real_point3d const *start, real_point3d const *end, s_sphere_tree_bounds const *bounds);
inline long sphere_tree_bounds_get_longest_axis(s_sphere_tree_bounds const &bounds);

/* ---------- classes */

/* The bounding spheres of the objects in some clusters, divided by position and radius. */
class c_sphere_tree
{
public:
	c_sphere_tree(short const *cluster_indices, short cluster_count)
	{
		c_sphere_index_array sphere_indices;
		long object_indices[MAXIMUM_SPHERES_PER_TREE];
		s_sphere_index_range range;
		long sphere_index;

		m_sphere_count = objects_in_clusters_by_indices(0, cluster_count, cluster_indices, MAXIMUM_SPHERES_PER_TREE, object_indices);
		m_bounds.x0 = REAL_MAX;
		m_bounds.x1 = -REAL_MAX;
		m_bounds.y0 = REAL_MAX;
		m_bounds.y1 = -REAL_MAX;
		m_bounds.z0 = REAL_MAX;
		m_bounds.z1 = -REAL_MAX;
		m_bounds.minimum_radius = REAL_MAX;
		m_bounds.maximum_radius = -REAL_MAX;

		for (sphere_index = 0; sphere_index < m_sphere_count; sphere_index++)
		{
			long object_index = object_indices[sphere_index];
			s_tree_sphere &sphere = m_spheres[sphere_index];
			object_datum const *object = object_get(object_index);

			*(real_point3d *)sphere.center = object->object.bounding_sphere_center;
			sphere.radius = object->object.bounding_sphere_radius;
			sphere_indices[sphere_index] = sphere_index;
			m_bounds.x0 = MIN(m_bounds.x0, sphere.n[_sphere_tree_axis_x]);
			m_bounds.x1 = MAX(m_bounds.x1, sphere.n[_sphere_tree_axis_x]);
			m_bounds.y0 = MIN(m_bounds.y0, sphere.n[_sphere_tree_axis_y]);
			m_bounds.y1 = MAX(m_bounds.y1, sphere.n[_sphere_tree_axis_y]);
			m_bounds.z0 = MIN(m_bounds.z0, sphere.n[_sphere_tree_axis_z]);
			m_bounds.z1 = MAX(m_bounds.z1, sphere.n[_sphere_tree_axis_z]);
			m_bounds.minimum_radius = MIN(m_bounds.minimum_radius, sphere.radius);
			m_bounds.maximum_radius = MAX(m_bounds.maximum_radius, sphere.radius);
		}

		range.m_parent_array = &sphere_indices;
		range.m_first_index = 0;
		range.m_one_past_last_index = m_sphere_count;
		build(range, 0, m_bounds);
	}

	void test_line(real_point3d const *start, real_point3d const *end, bool *out_bad_path) const
	{
		c_sphere_flags flags;
		long sphere_index;

		flags.fill(MAXIMUM_SPHERES_PER_TREE, 0);
		intersect_line(&flags, start, end, 0, &m_bounds);

		for (sphere_index = 0; sphere_index < m_sphere_count; sphere_index++)
		{
			s_tree_sphere const &sphere = m_spheres[sphere_index];
			real_vector3d direction;

			direction.i = end->x - start->x;
			direction.j = end->y - start->y;
			direction.k = end->z - start->z;

			bool intersects = fast_vector_intersects_sphere(start, &direction, (real_point3d const *)sphere.center, sphere.radius);

			if (intersects != flags.test(sphere_index))
			{
				*out_bad_path = true;
			}
		}
	}

private:
	class c_sphere_compare
	{
	public:
		c_sphere_compare(c_sphere_tree const *tree, long axis) :
			m_tree(tree),
			m_axis(axis)
		{
		}

		bool operator()(long a, long b) const
		{
			return m_tree->m_spheres[a].n[m_axis] < m_tree->m_spheres[b].n[m_axis];
		}

	private:
		c_sphere_tree const *m_tree;
		long m_axis;
	};

	friend class c_sphere_compare;

	long right_child_index(long node_index) const
	{
		return m_sphere_tree[node_index].second_child_index;
	}

	/* Returns the index of the next free node. */
	long build(s_sphere_index_range const &sphere_indices, long node_index, s_sphere_tree_bounds const &bounds)
	{
		long left_node_index = node_index + 1;
		long next_node_index = node_index + 1;
		long axis = sphere_tree_bounds_get_longest_axis(bounds);
		long middle = (sphere_indices.m_one_past_last_index - sphere_indices.m_first_index - 1) / 2;
		long *elements = sphere_indices.m_parent_array->get_elements();

		std::nth_element(elements + sphere_indices.m_first_index, elements + sphere_indices.m_first_index + middle, elements + sphere_indices.m_one_past_last_index, c_sphere_compare(this, axis));
		m_sphere_tree[node_index].sphere_index = (*sphere_indices.m_parent_array)[sphere_indices.m_first_index + middle];
		m_sphere_tree[node_index].axis = axis;

		if (middle > 0)
		{
			s_sphere_index_range child_range;
			s_sphere_tree_bounds new_bounds = bounds;

			/* the original takes the sphere with the number of the middle here, not the one that lies in the middle */
			new_bounds.n[2 * axis + 1] = m_spheres[middle].n[axis];
			child_range.m_parent_array = sphere_indices.m_parent_array;
			child_range.m_first_index = sphere_indices.m_first_index;
			child_range.m_one_past_last_index = sphere_indices.m_first_index + middle + 1;
			next_node_index = build(child_range, left_node_index, new_bounds);
		}
		else
		{
			m_sphere_tree[left_node_index].sphere_index = (*sphere_indices.m_parent_array)[sphere_indices.m_first_index];
			m_sphere_tree[left_node_index].axis = NONE;
			next_node_index++;
		}

		m_sphere_tree[node_index].second_child_index = next_node_index;

		if (sphere_indices.m_one_past_last_index - sphere_indices.m_first_index - middle - 1 > 1)
		{
			s_sphere_index_range child_range;
			s_sphere_tree_bounds new_bounds = bounds;

			new_bounds.n[2 * axis] = m_spheres[middle].n[axis];
			child_range.m_parent_array = sphere_indices.m_parent_array;
			child_range.m_first_index = sphere_indices.m_first_index + middle + 1;
			child_range.m_one_past_last_index = sphere_indices.m_one_past_last_index;
			next_node_index = build(child_range, next_node_index, new_bounds);
		}
		else
		{
			m_sphere_tree[next_node_index].sphere_index = (*sphere_indices.m_parent_array)[sphere_indices.m_first_index + middle + 1];
			m_sphere_tree[next_node_index].axis = NONE;
			next_node_index++;
		}

		/* nothing uses the result */
		bool children_are_leaves = m_sphere_tree[right_child_index(node_index)].axis == NONE && m_sphere_tree[left_node_index].axis == NONE;

		return next_node_index;
	}

	void intersect_line(c_sphere_flags *flags, real_point3d const *start, real_point3d const *end, long node_index, s_sphere_tree_bounds const *bounds) const
	{
		s_sphere_tree_node const &node = m_sphere_tree[node_index];
		s_tree_sphere const &sphere = m_spheres[node.sphere_index];

		if (node.axis == NONE)
		{
			real_vector3d direction;

			vector_from_points3d(start, end, &direction);

			bool intersects = fast_vector_intersects_sphere(start, &direction, (real_point3d const *)sphere.center, sphere.radius);

			flags->set(node.sphere_index, intersects);
		}
		else
		{
			long k_component_index = node.axis;
			real split = sphere.n[k_component_index];
			s_sphere_tree_bounds child_bounds;

			if (k_component_index != _sphere_tree_axis_radius)
			{
				{
					real above_bound = split - bounds->maximum_radius;
					bool start_inside = start->n[node.axis] >= above_bound;
					bool end_inside = end->n[node.axis] >= above_bound;

					if (start_inside || end_inside)
					{
						real_point3d clipped_start;
						real_point3d clipped_end;

						child_bounds = *bounds;
						child_bounds.n[2 * node.axis] = split;
						clipped_start = *start;
						clipped_end = *end;

						if (start_inside != end_inside && !realcmp(start->n[k_component_index], end->n[k_component_index]))
						{
							if (!start_inside)
							{
								points_interpolate(end, start, (end->n[k_component_index] - above_bound) / (end->n[k_component_index] - start->n[k_component_index]), &clipped_start);
							}
							else if (!end_inside)
							{
								points_interpolate(start, end, (start->n[k_component_index] - above_bound) / (start->n[k_component_index] - end->n[k_component_index]), &clipped_end);
							}
						}

						intersect_line(flags, &clipped_start, &clipped_end, right_child_index(node_index), &child_bounds);
					}
				}

				{
					real below_bound = split + bounds->maximum_radius;
					bool start_inside = start->n[node.axis] < below_bound;
					bool end_inside = end->n[node.axis] < below_bound;

					if (start_inside || end_inside)
					{
						real_point3d clipped_start;
						real_point3d clipped_end;

						child_bounds = *bounds;
						child_bounds.n[2 * node.axis + 1] = split;
						clipped_start = *start;
						clipped_end = *end;

						if (start_inside != end_inside && !realcmp(start->n[k_component_index], end->n[k_component_index]))
						{
							if (!end_inside)
							{
								points_interpolate(start, end, (below_bound - start->n[k_component_index]) / (end->n[k_component_index] - start->n[k_component_index]), &clipped_end);
							}
							else if (!start_inside)
							{
								points_interpolate(end, start, (below_bound - end->n[k_component_index]) / (start->n[k_component_index] - end->n[k_component_index]), &clipped_start);
							}
						}

						intersect_line(flags, &clipped_start, &clipped_end, node_index + 1, &child_bounds);
					}
				}
			}
			else
			{
				bool intersects = line_intersects_sphere_tree_bounds(start, end, bounds);

				if (intersects)
				{
					intersect_line(flags, start, end, node_index + 1, bounds);
				}

				child_bounds = *bounds;
				child_bounds.maximum_radius = split;

				if (intersects || line_intersects_sphere_tree_bounds(start, end, &child_bounds))
				{
					intersect_line(flags, start, end, right_child_index(node_index), &child_bounds);
				}
			}
		}
	}

	long m_unknown0;
	s_sphere_tree_bounds m_bounds;
	c_static_array<s_sphere_tree_node, MAXIMUM_SPHERES_PER_TREE> m_sphere_tree;
	c_static_array<s_tree_sphere, MAXIMUM_SPHERES_PER_TREE> m_spheres;
	long m_sphere_count;
};

/* Compares lines through the tree of the selected cluster with a test of every sphere. */
class c_sphere_tree_test_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		m_failed = false;

		return global_editor_facade->get_current_node_tag() == SPHERE_TREE_TEST_NODE_TAG;
	}

	virtual void process_post(game_view_message const &message)
	{
		switch (message.type)
		{
		case _game_view_message_left_button_down:
			{
				short cluster_index = (short)scenario_cluster_index_from_leaf_index(leaf_index_from_ray(&message.ray_origin, &message.ray_vector));

				if (cluster_index != NONE)
				{
					m_tree.reset(new c_sphere_tree(&cluster_index, 1));
				}
			}
			break;

		case _game_view_message_render:
			if (m_tree.get())
			{
				real_rectangle2d const bounds = render.projection.projection_bounds;
				real_vector3d i;
				real_vector3d j;
				real_vector3d k;
				long row;
				long column;

				set_real_vector3d(&i, (bounds.x1 - bounds.x0) * (SPHERE_TREE_TEST_DISTANCE / SPHERE_TREE_TEST_DIVISIONS), 0.0f, 0.0f);
				set_real_vector3d(&j, 0.0f, (bounds.y1 - bounds.y0) * (SPHERE_TREE_TEST_DISTANCE / SPHERE_TREE_TEST_DIVISIONS), 0.0f);
				set_real_vector3d(&k, bounds.x0 * SPHERE_TREE_TEST_DISTANCE, bounds.y0 * SPHERE_TREE_TEST_DISTANCE, -SPHERE_TREE_TEST_DISTANCE);
				matrix4x3_transform_vector(&render.projection.view_to_world, &i, &i);
				matrix4x3_transform_vector(&render.projection.view_to_world, &j, &j);
				matrix4x3_transform_vector(&render.projection.view_to_world, &k, &k);

				for (row = 0; row <= SPHERE_TREE_TEST_DIVISIONS; row++)
				{
					for (column = 0; column <= SPHERE_TREE_TEST_DIVISIONS; column++)
					{
						real_point3d start = message.ray_origin;
						real_point3d end;

						real_vector3d v;

						v.i = i.i * column + j.i * row + k.i;
						v.j = i.j * column + j.j * row + k.j;
						v.k = i.k * column + j.k * row + k.k;
						end.x = start.x + v.i;
						end.y = start.y + v.j;
						end.z = start.z + v.k;
						m_failed = false;
						m_tree->test_line(&start, &end, &m_failed);

						if (m_failed)
						{
							m_failed_start = start;
							m_failed_end = end;
							return;
						}

						render_debug_point(true, &end, MAX(1.0f, (real)sqrt((double)distance_squared3d(&start, &end))) * 0.05f, global_real_argb_red);
					}
				}
			}
			break;
		}
	}

	virtual void cleanup_handler()
	{
	}

	boost::scoped_ptr<c_sphere_tree> m_tree;
	bool m_failed;
	real_point3d m_failed_start;
	real_point3d m_failed_end;
};

/* ---------- globals */

static c_sphere_tree_test_game_view_message_handler global_sphere_tree_test_game_view_message_handler;

/* ---------- code */

/* Both ends may still be outside, on different sides. */
inline bool line_intersects_sphere_tree_bounds(real_point3d const *start, real_point3d const *end, s_sphere_tree_bounds const *bounds)
{
	long start_flags = ((start->x < bounds->x0 - bounds->maximum_radius) << 0) | ((start->x > bounds->x1 + bounds->maximum_radius) << 1) | ((start->y < bounds->y0 - bounds->maximum_radius) << 2) | ((start->y > bounds->y1 + bounds->maximum_radius) << 3) | ((start->z < bounds->z0 - bounds->maximum_radius) << 4) | ((start->z > bounds->z1 + bounds->maximum_radius) << 5);
	long end_flags = ((end->x < bounds->x0 - bounds->maximum_radius) << 0) | ((end->x > bounds->x1 + bounds->maximum_radius) << 1) | ((end->y < bounds->y0 - bounds->maximum_radius) << 2) | ((end->y > bounds->y1 + bounds->maximum_radius) << 3) | ((end->z < bounds->z0 - bounds->maximum_radius) << 4) | ((end->z > bounds->z1 + bounds->maximum_radius) << 5);

	if (start_flags && end_flags)
	{
		return (start_flags & end_flags) ? false : true;
	}

	return true;
}

inline long sphere_tree_bounds_get_longest_axis(s_sphere_tree_bounds const &bounds)
{
	real distances[NUMBER_OF_SPHERE_TREE_AXES];

	distances[_sphere_tree_axis_x] = bounds.x1 - bounds.x0;
	distances[_sphere_tree_axis_y] = bounds.y1 - bounds.y0;
	distances[_sphere_tree_axis_z] = bounds.z1 - bounds.z0;
	distances[_sphere_tree_axis_radius] = bounds.maximum_radius - bounds.minimum_radius;

	return std::max_element(distances, distances + NUMBER_OF_SPHERE_TREE_AXES) - distances;
}
