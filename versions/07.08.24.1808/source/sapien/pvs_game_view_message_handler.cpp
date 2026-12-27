/* ---------- headers */

#include "stdafx.h"

#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "game/players.h"
#include "input/input_xbox.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_windows.h"
#include "sapien/game_view_message.h"
#include "sapien/structure_cluster_renderer.h"
#include "scenario/scenario.h"
#include "structures/leaf_map.h"
#include "structures/structure_bsp_definitions.h"

#include <algorithm>
#include <boost/scoped_ptr.hpp>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\pvs_game_view_message_handler.cpp"

enum
{
	PVS_DEBUG_NODE_TAG = 'pvs!',
	LEAF_DEBUG_NODE_TAG = 'leaf',
	SPHERE_TREE_TEST_NODE_TAG = 'spht'
};

enum
{
	k_maximum_sphere_count = 2048,

	/* the spheres have a radius as fourth component, by which the tree splits, too */
	k_radius_component_index = 3,
	k_sphere_component_count
};

/* ---------- private code */

static long editor_leaf_index_from_ray(real_point3d const *origin, real_vector3d const *vector)
{
	long leaf_index = NONE;
	unsigned long flags = FLAG(_collision_test_structure_bit) | FLAG(_collision_test_front_facing_surfaces_bit);
	collision_result result;

	if (collision_test_vector(flags, origin, vector, NONE, NONE, &result))
	{
		leaf_index = result.location.leaf_index;
	}

	return leaf_index;
}

static short editor_cluster_index_from_ray(real_point3d const *origin, real_vector3d const *vector)
{
	return scenario_cluster_index_from_leaf_index(editor_leaf_index_from_ray(origin, vector));
}

/* ---------- classes */

/* Shows a property of the clusters by the color of those that have it. */
class c_cluster_property_game_view_handler_base : public self_registered_game_view_message_handler
{
protected:
	virtual void cleanup_handler()
	{
		reset_all_cluster_colors();
	}

	virtual void process_post(game_view_message const &message)
	{
		switch (message.type)
		{
		case _game_view_message_render:
			render(message);
			break;
		}
	}

	virtual void get_clusters(bit_vector *active_clusters) = 0;

	void render(game_view_message const &message)
	{
		long cluster_count = global_structure_bsp_get()->clusters.count;
		array_template<real_rgb_color> cluster_colors;
		array_template<real> cluster_intensities;

		cluster_colors.resize(cluster_count);
		cluster_intensities.resize(cluster_count);
		std::fill(cluster_intensities.begin(), cluster_intensities.end(), 0.5f);

		bit_vector rendered_clusters(cluster_count);

		get_clusters(&rendered_clusters);

		for (long index = 0; index < cluster_count; index++)
		{
			editor_get_palette_color(0, cluster_colors.get_element(index));

			if (rendered_clusters.get_flag(index))
			{
				real_rgb_color overlay_color;
				real_rgb_color output_color;

				scale_vector3d((real_vector3d const *)cluster_colors.get_element(index), cluster_intensities.element(index), (real_vector3d *)&overlay_color);

				output_color.red = 0.2f;
				output_color.green = 0.2f;
				output_color.blue = 0.2f;

				output_color.red = (1.0f - output_color.red) * overlay_color.red + output_color.red;
				output_color.green = (1.0f - output_color.green) * overlay_color.green + output_color.green;
				output_color.blue = (1.0f - output_color.blue) * overlay_color.blue + output_color.blue;

				set_cluster_color(index, output_color);
			}
			else
			{
				reset_cluster_color(index);
			}
		}

		render_cluster_data(rendered_clusters, cluster_colors, cluster_intensities, true);
	}
};

/* Shows which clusters are potentially visible from the one that the space bar chooses. */
class c_pvs_debug_game_view_message_handler : public c_cluster_property_game_view_handler_base
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		selected_cluster_index = NONE;

		return global_editor_facade->get_current_node_tag() == PVS_DEBUG_NODE_TAG;
	}

	virtual void process_post(game_view_message const &message)
	{
		switch (message.type)
		{
		case _game_view_message_key_down:
			if (message.key == VK_SPACE)
			{
				selected_cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&message.ray_origin));
			}
			break;

		case _game_view_message_right_button_down:
			selected_cluster_index = NONE;
			break;

		default:
			c_cluster_property_game_view_handler_base::process_post(message);
			break;
		}
	}

	virtual void get_clusters(bit_vector *active_clusters)
	{
		match_assert(THIS_FILE, 83, active_clusters);

		if (selected_cluster_index != NONE)
		{
			active_clusters->set_bits_direct(structure_bsp_get_cluster_pvs(global_structure_bsp_get(), (short)selected_cluster_index), global_structure_bsp_get()->clusters.count);
		}
		else
		{
			active_clusters->clear();
		}
	}

	long selected_cluster_index;
};

/* Draws the leaf that is chosen, or the one under the mouse. */
class c_leaf_debug_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		m_leaf_index = NONE;

		return global_editor_facade->get_current_node_tag() == LEAF_DEBUG_NODE_TAG;
	}

	virtual void cleanup_handler()
	{
	}

	virtual void process_post(game_view_message const &message)
	{
		switch (message.type)
		{
		case _game_view_message_left_button_down:
			m_leaf_index = editor_leaf_index_from_ray(&message.ray_origin, &message.ray_vector);
			break;

		case _game_view_message_render:
			render(message);
			break;

		case _game_view_message_key_down:
			if (message.key == VK_SPACE)
			{
				m_leaf_index = scenario_leaf_index_from_point(&message.ray_origin);
			}
			break;

		case _game_view_message_right_button_down:
			m_leaf_index = NONE;
			break;
		}
	}

	void render(game_view_message const &message)
	{
		long leaf_index = m_leaf_index;

		if (leaf_index == NONE)
		{
			leaf_index = editor_leaf_index_from_ray(&message.ray_origin, &message.ray_vector);
		}

		structure_bsp const *structure_bsp = global_structure_bsp_get();

		if (IN_RANGE(leaf_index, 0, structure_bsp->leaf_map.leaves.count - 1))
		{
			render_debug_leaf(&structure_bsp->leaf_map, leaf_index, true, true, false, false);
		}
	}

	long m_leaf_index;
};

/* A part of an array that lies in another class. The names of the members are those of the assertions. */
template<typename t_type, long k_maximum_count>
class c_static_sub_array
{
public:
	c_static_sub_array(c_static_array<t_type, k_maximum_count> &parent_array, long first_index, long one_past_last_index) :
		m_parent_array(parent_array),
		m_first_index(first_index),
		m_one_past_last_index(one_past_last_index)
	{
		match_assert(THIS_FILE, 526, m_parent_array.valid(m_first_index));
		match_assert(THIS_FILE, 527, m_one_past_last_index>=m_first_index);
		match_assert(THIS_FILE, 528, m_one_past_last_index==m_first_index || m_parent_array.valid(to_absolute_index(m_one_past_last_index-1)));
	}

	c_static_sub_array(c_static_sub_array const &parent, long first_index, long one_past_last_index) :
		m_parent_array(parent.m_parent_array),
		m_first_index(parent.to_absolute_index(first_index)),
		m_one_past_last_index(parent.to_absolute_index(one_past_last_index))
	{
		match_assert(THIS_FILE, 539, m_parent_array.valid(m_first_index));
		match_assert(THIS_FILE, 540, m_one_past_last_index>=m_first_index);
		match_assert(THIS_FILE, 541, m_one_past_last_index==m_first_index || m_parent_array.valid(to_absolute_index(m_one_past_last_index-1)));
	}

	t_type *begin() const
	{
		match_assert(THIS_FILE, 546, m_parent_array.valid(m_first_index));

		return m_parent_array.get_elements() + m_first_index;
	}

	t_type *end() const
	{
		match_assert(THIS_FILE, 552, m_one_past_last_index>=m_first_index);
		match_assert(THIS_FILE, 553, m_one_past_last_index==m_first_index || m_parent_array.valid(to_absolute_index(m_one_past_last_index-1)));

		return m_parent_array.get_elements() + m_one_past_last_index;
	}

	long count() const
	{
		return m_one_past_last_index - m_first_index;
	}

	t_type &operator[](long index) const
	{
		return m_parent_array[to_absolute_index(index)];
	}

private:
	long to_absolute_index(long index) const
	{
		return m_first_index + index;
	}

	c_static_array<t_type, k_maximum_count> &m_parent_array;
	long m_first_index;
	long m_one_past_last_index;
};

/* A tree of the bounding spheres of objects, to find those that a line hits. Only the test below uses it. */
class c_sphere_tree
{
public:
	c_sphere_tree(short const *cluster_indices, short cluster_count)
	{
		long *object_indices = new long[k_maximum_sphere_count];

		match_assert(THIS_FILE, 172, object_indices);

		c_static_array<long, k_maximum_sphere_count> sphere_indices;

		m_sphere_count = objects_in_clusters_by_indices(0, cluster_count, cluster_indices, k_maximum_sphere_count, object_indices);

		m_bounds.n[0].lower = REAL_MAX;
		m_bounds.n[0].upper = -REAL_MAX;
		m_bounds.n[1].lower = REAL_MAX;
		m_bounds.n[1].upper = -REAL_MAX;
		m_bounds.n[2].lower = REAL_MAX;
		m_bounds.n[2].upper = -REAL_MAX;
		m_bounds.n[3].lower = REAL_MAX;
		m_bounds.n[3].upper = -REAL_MAX;

		for (long index = 0; index < m_sphere_count; index++)
		{
			long object_index = object_indices[index];
			s_sphere *sphere = &m_spheres[index];

			object_get_bounding_sphere(object_index, &sphere->center, &sphere->radius);
			sphere_indices[index] = index;

			m_bounds.n[0].lower = MIN(m_bounds.n[0].lower, sphere->center.x);
			m_bounds.n[0].upper = MAX(m_bounds.n[0].upper, sphere->center.x);
			m_bounds.n[1].lower = MIN(m_bounds.n[1].lower, sphere->center.y);
			m_bounds.n[1].upper = MAX(m_bounds.n[1].upper, sphere->center.y);
			m_bounds.n[2].lower = MIN(m_bounds.n[2].lower, sphere->center.z);
			m_bounds.n[2].upper = MAX(m_bounds.n[2].upper, sphere->center.z);
			m_bounds.n[3].lower = MIN(m_bounds.n[3].lower, sphere->radius);
			m_bounds.n[3].upper = MAX(m_bounds.n[3].upper, sphere->radius);
		}

		build_node(c_static_sub_array<long, k_maximum_sphere_count>(sphere_indices, 0, m_sphere_count), 0, &m_bounds);
	}

	/* Compares the tree's answer for a line with that of every sphere. */
	void test_line(real_point3d const *start, real_point3d const *end, bool *out_bad_path) const
	{
		match_assert(THIS_FILE, 220, out_bad_path);

		c_static_flags<k_maximum_sphere_count> flags(k_maximum_sphere_count, 0);

		intersect_node(&flags, start, end, 0, &m_bounds);

		for (long index = 0; index < m_sphere_count; index++)
		{
			s_sphere const *sphere = &m_spheres[index];
			real_vector3d direction;

			vector_from_points3d(start, end, &direction);

			bool hit = fast_vector_intersects_sphere(start, &direction, &sphere->center, sphere->radius);

			if (hit != flags.test(index))
			{
				*out_bad_path = true;
			}
		}
	}

private:
	struct s_component_bounds
	{
		real lower;
		real upper;
	};

	struct s_bounds
	{
		s_component_bounds n[k_sphere_component_count];
	};

	struct s_sphere
	{
		union
		{
			real n[k_sphere_component_count];
			struct
			{
				real_point3d center;
				real radius;
			};
		};
	};

	/* the left child is the next node; NONE as component: a leaf */
	struct s_node
	{
		long sphere_index;
		long right_child_index;
		long component_index;
	};

	struct s_sphere_compare
	{
		s_sphere_compare(c_sphere_tree const *tree, long component_index) :
			m_tree(tree),
			m_component_index(component_index)
		{
		}

		bool operator()(long a, long b) const
		{
			return m_tree->m_spheres[a].n[m_component_index] < m_tree->m_spheres[b].n[m_component_index];
		}

		c_sphere_tree const *m_tree;
		long m_component_index;
	};

	friend struct s_sphere_compare;

	void intersect_node(c_static_flags<k_maximum_sphere_count> *flags, real_point3d const *start, real_point3d const *end, long node_index, s_bounds const *bounds) const
	{
		s_node const *node = &m_sphere_tree[node_index];
		s_sphere const *sphere = &m_spheres[node->sphere_index];

		if (node->component_index == NONE)
		{
			real_vector3d direction;

			vector_from_points3d(start, end, &direction);

			bool hit = fast_vector_intersects_sphere(start, &direction, &sphere->center, sphere->radius);

			flags->set(node->sphere_index, hit);
		}
		else
		{
			long const k_component_index = node->component_index;
			real value = sphere->n[k_component_index];

			if (k_component_index != k_radius_component_index)
			{
				real above_bound = value - bounds->n[k_radius_component_index].upper;
				bool start_above = start->n[node->component_index] >= above_bound;
				bool end_above = end->n[node->component_index] >= above_bound;

				if (start_above || end_above)
				{
					s_bounds right_bounds = *bounds;
					real_point3d clipped_start;
					real_point3d clipped_end;

					right_bounds.n[node->component_index].lower = value;
					clipped_start = *start;
					clipped_end = *end;

					if (start_above != end_above && !realcmp(start->n[k_component_index], end->n[k_component_index]))
					{
						if (!start_above)
						{
							real clip_t = (end->n[k_component_index] - above_bound) / (end->n[k_component_index] - start->n[k_component_index]);

							match_assert(THIS_FILE, 351, IN_RANGE(clip_t, 0.0f, 1.0f));
							points_interpolate(end, start, clip_t, &clipped_start);
							match_assert(THIS_FILE, 353, realcmp(clipped_start.n[k_component_index], above_bound));
						}
						else if (!end_above)
						{
							real clip_t = (start->n[k_component_index] - above_bound) / (start->n[k_component_index] - end->n[k_component_index]);

							match_assert(THIS_FILE, 359, IN_RANGE(clip_t, 0.0f, 1.0f));
							points_interpolate(start, end, clip_t, &clipped_end);
							match_assert(THIS_FILE, 361, realcmp(clipped_end.n[k_component_index], above_bound));
						}
					}

					intersect_node(flags, &clipped_start, &clipped_end, right_child_index(node_index), &right_bounds);
				}

				real below_bound = value + bounds->n[k_radius_component_index].upper;
				bool start_below = start->n[node->component_index] < below_bound;
				bool end_below = end->n[node->component_index] < below_bound;

				if (start_below || end_below)
				{
					s_bounds left_bounds = *bounds;
					real_point3d clipped_start;
					real_point3d clipped_end;

					left_bounds.n[node->component_index].upper = value;
					clipped_start = *start;
					clipped_end = *end;

					if (start_below != end_below && !realcmp(start->n[k_component_index], end->n[k_component_index]))
					{
						if (!end_below)
						{
							real clip_t = (below_bound - start->n[k_component_index]) / (end->n[k_component_index] - start->n[k_component_index]);

							match_assert(THIS_FILE, 406, IN_RANGE(clip_t, 0.0f, 1.0f));
							points_interpolate(start, end, clip_t, &clipped_end);
							match_assert(THIS_FILE, 408, realcmp(clipped_end.n[k_component_index], below_bound));
						}
						else if (!start_below)
						{
							real clip_t = (below_bound - end->n[k_component_index]) / (start->n[k_component_index] - end->n[k_component_index]);

							match_assert(THIS_FILE, 415, IN_RANGE(clip_t, 0.0f, 1.0f));
							points_interpolate(end, start, clip_t, &clipped_start);
							match_assert(THIS_FILE, 417, realcmp(clipped_start.n[k_component_index], below_bound));
						}
					}

					intersect_node(flags, &clipped_start, &clipped_end, left_child_index(node_index), &left_bounds);
				}
			}
			else
			{
				bool intersects = line_can_intersect_bounds(start, end, bounds);

				if (intersects)
				{
					intersect_node(flags, start, end, left_child_index(node_index), bounds);
				}

				s_bounds inner_bounds = *bounds;

				inner_bounds.n[k_radius_component_index].upper = value;
				if (intersects || line_can_intersect_bounds(start, end, &inner_bounds))
				{
					intersect_node(flags, start, end, right_child_index(node_index), &inner_bounds);
				}
			}
		}
	}

	/* false only when both ends lie outside of the same side */
	static bool line_can_intersect_bounds(real_point3d const *start, real_point3d const *end, s_bounds const *bounds)
	{
		long start_outcode =
			((start->x < bounds->n[0].lower - bounds->n[3].upper ? 1 : 0) << 0) |
			((start->x > bounds->n[0].upper + bounds->n[3].upper ? 1 : 0) << 1) |
			((start->y < bounds->n[1].lower - bounds->n[3].upper ? 1 : 0) << 2) |
			((start->y > bounds->n[1].upper + bounds->n[3].upper ? 1 : 0) << 3) |
			((start->z < bounds->n[2].lower - bounds->n[3].upper ? 1 : 0) << 4) |
			((start->z > bounds->n[2].upper + bounds->n[3].upper ? 1 : 0) << 5);
		long end_outcode =
			((end->x < bounds->n[0].lower - bounds->n[3].upper ? 1 : 0) << 0) |
			((end->x > bounds->n[0].upper + bounds->n[3].upper ? 1 : 0) << 1) |
			((end->y < bounds->n[1].lower - bounds->n[3].upper ? 1 : 0) << 2) |
			((end->y > bounds->n[1].upper + bounds->n[3].upper ? 1 : 0) << 3) |
			((end->z < bounds->n[2].lower - bounds->n[3].upper ? 1 : 0) << 4) |
			((end->z > bounds->n[2].upper + bounds->n[3].upper ? 1 : 0) << 5);

		if (!start_outcode || !end_outcode)
		{
			return true;
		}

		if (start_outcode & end_outcode)
		{
			return false;
		}

		return true;
	}

	long left_child_index(long node_index) const
	{
		return node_index + 1;
	}

	long right_child_index(long node_index) const
	{
		return m_sphere_tree[node_index].right_child_index;
	}

	/* returns the index of the next free node */
	long build_node(c_static_sub_array<long, k_maximum_sphere_count> const &sphere_indices, long node_index, s_bounds const *bounds)
	{
		match_assert(THIS_FILE, 602, sphere_indices.count()>1);

		long next_node_index = node_index + 1;
		long component_index = longest_component_index(bounds);
		long middle_index = (sphere_indices.count() - 1) / 2;

		std::nth_element(sphere_indices.begin(), sphere_indices.begin() + middle_index, sphere_indices.end(), s_sphere_compare(this, component_index));
		m_sphere_tree[node_index].sphere_index = sphere_indices[middle_index];
		m_sphere_tree[node_index].component_index = component_index;

		long left_node_index = left_child_index(node_index);

		match_assert(THIS_FILE, 618, left_node_index==next_node_index);

		/* the bounds are those of the sphere middle_index, not sphere_indices[middle_index]: a bug of the original */
		if (middle_index > 0)
		{
			s_bounds new_bounds = *bounds;

			new_bounds.n[component_index].upper = m_spheres[middle_index].n[component_index];
			next_node_index = build_node(c_static_sub_array<long, k_maximum_sphere_count>(sphere_indices, 0, middle_index + 1), left_node_index, &new_bounds);
		}
		else
		{
			m_sphere_tree[left_node_index].sphere_index = sphere_indices[0];
			m_sphere_tree[left_node_index].component_index = NONE;
			next_node_index++;
		}

		m_sphere_tree[node_index].right_child_index = next_node_index;

		long right_node_index = next_node_index;

		if (sphere_indices.count() - (middle_index + 1) > 1)
		{
			s_bounds new_bounds = *bounds;

			new_bounds.n[component_index].lower = m_spheres[middle_index].n[component_index];
			next_node_index = build_node(c_static_sub_array<long, k_maximum_sphere_count>(sphere_indices, middle_index + 1, sphere_indices.count()), right_node_index, &new_bounds);
		}
		else
		{
			m_sphere_tree[right_node_index].sphere_index = sphere_indices[middle_index + 1];
			m_sphere_tree[right_node_index].component_index = NONE;
			next_node_index++;
		}

		if (m_sphere_tree[right_child_index(node_index)].component_index == NONE && m_sphere_tree[left_child_index(node_index)].component_index == NONE)
		{
			match_assert(THIS_FILE, 662, m_sphere_tree[left_child_index(node_index)].sphere_index!=m_sphere_tree[right_child_index(node_index)].sphere_index);
		}

		return next_node_index;
	}

	static long longest_component_index(s_bounds const *bounds)
	{
		real distances[k_sphere_component_count];

		distances[0] = bounds->n[0].upper - bounds->n[0].lower;
		distances[1] = bounds->n[1].upper - bounds->n[1].lower;
		distances[2] = bounds->n[2].upper - bounds->n[2].lower;
		distances[3] = bounds->n[3].upper - bounds->n[3].lower;

		return std::max_element(distances, distances + NUMBEROF(distances)) - distances;
	}

	/* nothing uses it */
	long unknown0;

	s_bounds m_bounds;
	c_static_array<s_node, k_maximum_sphere_count> m_sphere_tree;
	c_static_array<s_sphere, k_maximum_sphere_count> m_spheres;
	long m_sphere_count;
};

/* Tests the tree of the objects in the cluster under the mouse with lines all over the picture. */
class c_sphere_tree_test_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		m_bad_path = false;

		return global_editor_facade->get_current_node_tag() == SPHERE_TREE_TEST_NODE_TAG;
	}

	virtual void cleanup_handler()
	{
	}

	virtual void process_post(game_view_message const &message)
	{
		switch (message.type)
		{
		case _game_view_message_left_button_down:
		{
			short cluster_index = editor_cluster_index_from_ray(&message.ray_origin, &message.ray_vector);

			if (cluster_index != NONE)
			{
				m_tree.reset(new c_sphere_tree(&cluster_index, 1));
			}
			break;
		}

		case _game_view_message_render:
			if (m_tree.get())
			{
				real_vector3d i;
				real_vector3d j;
				real_vector3d k;
				long const x_count = 40;
				long const y_count = 40;
				real const distance = 100.0f;
				real_rectangle2d bounds = render.projection.projection_bounds;

				set_real_vector3d(&i, (bounds.x1 - bounds.x0) * distance / x_count, 0.0f, 0.0f);
				set_real_vector3d(&j, 0.0f, (bounds.y1 - bounds.y0) * distance / y_count, 0.0f);
				set_real_vector3d(&k, distance * bounds.x0, distance * bounds.y0, -distance);
				matrix4x3_transform_vector(&render.projection.view_to_world, &i, &i);
				matrix4x3_transform_vector(&render.projection.view_to_world, &j, &j);
				matrix4x3_transform_vector(&render.projection.view_to_world, &k, &k);

				for (long y = 0; y <= y_count; y++)
				{
					for (long x = 0; x <= x_count; x++)
					{
						real_vector3d v;
						real_point3d end;
						real_point3d start;

						v.i = x * i.i + k.i + y * j.i;
						v.j = x * i.j + k.j + y * j.j;
						v.k = x * i.k + k.k + y * j.k;
						start = message.ray_origin;
						point_from_line3d(&start, &v, 1.0f, &end);

						m_bad_path = false;
						m_tree->test_line(&start, &end, &m_bad_path);
						if (m_bad_path)
						{
							m_start = start;
							m_end = end;
							return;
						}

						real size = FLOOR(distance3d(&start, &end), 1.0f);

						render_debug_point(true, &end, size * 0.05f, global_real_argb_red);
					}
				}
			}
			break;
		}
	}

	boost::scoped_ptr<c_sphere_tree> m_tree;

	/* the line for which the tree was wrong */
	bool m_bad_path;
	real_point3d m_start;
	real_point3d m_end;
};

/* ---------- globals */

static c_pvs_debug_game_view_message_handler global_pvs_debug_game_view_message_handler;
static c_leaf_debug_game_view_message_handler global_leaf_debug_game_view_message_handler;
static c_sphere_tree_test_game_view_message_handler global_sphere_tree_test_game_view_message_handler;
