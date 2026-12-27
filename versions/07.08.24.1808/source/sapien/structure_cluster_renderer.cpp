/* ---------- headers */

#include "stdafx.h"
#include "structure_cluster_renderer.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "sapien/editor.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include <algorithm>
#include <iterator>
#include <numeric>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\structure_cluster_renderer.cpp"

enum
{
	k_maximum_rendered_clusters = 512,
	k_maximum_rendered_portals = 512
};

/* ---------- classes */

/* An iterator whose elements are the numbers or pointers themselves. The names are ours. */
template<typename t_type>
class counting_iterator : public std::iterator<std::forward_iterator_tag, t_type>
{
public:
	counting_iterator(t_type value) :
		m_value(value)
	{
	}

	t_type const &operator*() const
	{
		return m_value;
	}

	counting_iterator<t_type> &operator++()
	{
		++m_value;

		return *this;
	}

	bool operator!=(counting_iterator<t_type> const &other) const
	{
		return m_value != other.m_value;
	}

private:
	t_type m_value;
};

template<typename t_type>
inline counting_iterator<t_type> make_counting_iterator(t_type const &value)
{
	return counting_iterator<t_type>(value);
}

inline real_vector3d *accumulate_vector3d(real_vector3d *sum, real_vector3d const *vector)
{
	return add_vectors3d(sum, vector, sum);
}

/* Draws a portal between two clusters and the lines where it touches the structure. */
class c_structure_portal_renderer
{
public:
	c_structure_portal_renderer()
	{
	}

	~c_structure_portal_renderer()
	{
	}

	void initialize(structure_bsp *structure, cluster_portal *portal)
	{
		long point_count = portal->vertices.count;

		bsp3d_clip_polygon_to_leaves(
			&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 26, structure)->collision_bsp, 0, struct collision_bsp)->bsp3d,
			0,
			TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 28, portal)->vertices, 0, real_point3d),
			(short)point_count,
			1.0f / 4096.0f,
			portal_render_proc,
			this);
	}

	void render_portal(cluster_portal *portal, real_rgb_color const &color, real alpha, bool render_solid)
	{
		real_point3d const *points = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 92, portal)->vertices, 0, real_point3d);
		long point_count = portal->vertices.count;
		real_argb_color edge_color;
		long edge_count;
		long edge_index;

		edge_color.rgb = color;
		edge_color.alpha = alpha;
		edge_count = m_edge_points.size() / 2;

		for (edge_index = 0; edge_index < edge_count; edge_index++)
		{
			render_debug_line(true, m_edge_points.get_element(2 * edge_index), m_edge_points.get_element(2 * edge_index + 1), &edge_color);
		}

		render_debug_polygon_edges(points, (short)point_count, &edge_color);

		if (render_solid)
		{
			real_argb_color solid_color = edge_color;

			solid_color.alpha *= 0.125f;
			render_debug_polygon(points, (short)point_count, &solid_color);
		}
	}

	static void portal_render_proc(real_point3d const *points, short point_count, long node_index, long leaf_index, void *user_data)
	{
		array_template<real_point3d> *edge_points = (array_template<real_point3d> *)user_data;
		real_point3d centroid = *global_origin3d;

		std::accumulate(make_counting_iterator((real_vector3d const *)points), make_counting_iterator((real_vector3d const *)(points + point_count)), (real_vector3d *)&centroid, accumulate_vector3d);
		scale_vector3d((real_vector3d const *)&centroid, 1.0f / point_count, (real_vector3d *)&centroid);

		for (long point_index = 0; point_index < point_count; point_index++)
		{
			real_point3d const *point0 = &points[point_index];
			real_point3d const *point1 = &points[(point_index + 1) % point_count];
			real_point3d edge_center;

			points_interpolate(point0, point1, 0.5f, &edge_center);
			points_interpolate(&centroid, &edge_center, 1.0f + 1.0f / 4096.0f, &edge_center);

			collision_result result;

			if (collision_test_sphere(0, point0, 1.0f / 2048.0f, NONE, NONE) && collision_test_sphere(0, point1, 1.0f / 2048.0f, NONE, NONE))
			{
				if (collision_test_line(_collision_test_structure_geometry_flags, &centroid, &edge_center, NONE, NONE, &result))
				{
					edge_points->new_element() = *point0;
					edge_points->new_element() = *point1;
				}
			}
		}
	}

private:
	array_template<real_point3d> m_edge_points;
	array_template<real_point3d> m_unused_points;
};

static c_structure_portal_renderer portal_renderers[k_maximum_rendered_portals];

/* Draws the portals of a cluster. */
class c_structure_cluster_renderer
{
public:
	void initialize(structure_cluster const *cluster)
	{
		rectangle3d_center(&cluster->bounds, &m_center);
	}

	void render_cluster_portals(structure_bsp *structure, collision_bsp *collision_bsp, structure_cluster *cluster, bit_vector const &clusters, real_rgb_color const &color, real alpha, bool render_all_portals)
	{
		for (long index = 0; index < cluster->portal_indices.count; index++)
		{
			short portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 148, cluster)->portal_indices, index, short);
			cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 149, structure)->cluster_portals, portal_index, cluster_portal);

			if (render_all_portals || clusters.get_flag(portal->cluster_indices[0]) != clusters.get_flag(portal->cluster_indices[1]))
			{
				real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 154, structure)->collision_bsp, 0, struct collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d);
				real camera_distance = plane3d_distance_to_point(plane, &editor_render_camera.position);
				real center_distance = plane3d_distance_to_point(plane, &m_center);

				portal_renderers[portal_index].render_portal(portal, color, alpha, !render_all_portals && SGN(camera_distance) == SGN(center_distance));
			}
		}
	}

	real_point3d m_center;
};

/* ---------- globals */

static c_structure_cluster_renderer cluster_renderers[k_maximum_rendered_clusters];
static bool warned_about_cluster_index;
static array_template<real_rgb_color> cluster_colors;

/* ---------- public code */

void set_cluster_color(long cluster_index, real_rgb_color const &color)
{
	match_line_base(175);
	if (IN_RANGE(cluster_index, 0, (long)cluster_colors.size() - 1))
	{
		cluster_colors.element(cluster_index) = color;
	}
	else if (!warned_about_cluster_index)
	{
		match_vwarn(THIS_FILE, __LINE__Var + 9, false, NULL);
		warned_about_cluster_index = true;
	}
}

void reset_cluster_color(long cluster_index)
{
	if (IN_RANGE(cluster_index, 0, (long)cluster_colors.size() - 1))
	{
		cluster_colors.element(cluster_index) = *global_real_rgb_grey;
	}
}

void editor_get_cluster_color(structure_cluster const *cluster, real_rgb_color *color)
{
	match_line_base(223);
	structure_bsp *structure = global_structure_bsp_get();
	long cluster_index = cluster - TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 2, structure)->clusters, 0, structure_cluster);

	if (IN_RANGE(cluster_index, 0, (long)cluster_colors.size() - 1))
	{
		*color = cluster_colors.element(cluster_index);
	}
}

void render_cluster_data(bit_vector const &clusters, array_template<real_rgb_color> const &colors, array_template<real> const &alphas, bool render_all_portals)
{
	match_line_base(267);
	structure_bsp *structure = global_structure_bsp_get();
	collision_bsp *collision_bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 2, structure)->collision_bsp, 0, struct collision_bsp);

	for (long cluster_index = clusters.first_set_flag(); cluster_index != NONE; cluster_index = clusters.next_set_flag(cluster_index))
	{
		if (clusters.get_flag(cluster_index))
		{
			cluster_renderers[cluster_index].render_cluster_portals(
				structure,
				collision_bsp,
				TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 11, structure)->clusters, cluster_index, structure_cluster),
				clusters,
				colors.element(cluster_index),
				MIN(alphas.element(cluster_index) * 2.0f, 1.0f),
				render_all_portals);
		}
	}
}

void reset_all_cluster_colors(void)
{
	if (global_structure_bsp_index_get() != NONE)
	{
		structure_bsp const *structure_bsp = global_structure_bsp_get();

		cluster_colors.resize(structure_bsp->clusters.count);
		std::fill(cluster_colors.begin(), cluster_colors.end(), *global_real_rgb_grey);
	}
	else
	{
		cluster_colors.resize(0);
	}

	warned_about_cluster_index = false;
}

void reset_cluster_render_data(void)
{
	match_line_base(238);
	structure_bsp *structure = global_structure_bsp_get();
	long cluster_count = structure->clusters.count;

	for (long cluster_index = 0; cluster_index < cluster_count; ++cluster_index)
	{
		cluster_renderers[cluster_index].initialize(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 8, structure)->clusters, cluster_index, structure_cluster));
	}

	long portal_count = structure->cluster_portals.count;

	for (long portal_index = 0; portal_index < portal_count; ++portal_index)
	{
		portal_renderers[portal_index].initialize(structure, TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 17, structure)->cluster_portals, portal_index, cluster_portal));
	}

	reset_all_cluster_colors();
}
