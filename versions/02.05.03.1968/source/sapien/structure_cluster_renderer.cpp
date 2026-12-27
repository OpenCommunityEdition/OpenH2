/* ---------- headers */

#include "stdafx.h"
#include "structure_cluster_renderer.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collisions.h"
#include "render/old_render_debug.h"
#include "render/render_debug.h"
#include "sapien/editor.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include <algorithm>

/* ---------- constants */

enum
{
	k_maximum_rendered_clusters = 512,
	k_maximum_rendered_portals = 512
};

/* ---------- classes */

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

	void render_portal(cluster_portal *portal, real_rgb_color const &color, real alpha, bool render_solid)
	{
		real_point3d const *points = TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d);
		long point_count = portal->vertices.count;
		real_argb_color edge_color;
		long edge_count;
		long edge_index;

		edge_color.rgb = color;
		edge_color.alpha = alpha;
		edge_count = m_edge_points.size() / 2;

		for (edge_index = 0; edge_index < edge_count; edge_index++)
		{
			render_debug_line(m_edge_points.get_element(2 * edge_index), m_edge_points.get_element(2 * edge_index + 1), &edge_color);
		}

		OLD_render_debug_polygon_edges(points, (short)point_count, &edge_color);

		if (render_solid)
		{
			real_argb_color solid_color = edge_color;

			solid_color.alpha *= 0.125f;
			OLD_render_debug_polygon(points, (short)point_count, &solid_color);
		}
	}

	static void portal_render_proc(real_point3d const *points, short point_count, long node_index, long leaf_index, void *user_data)
	{
		real_point3d centroid = *global_origin3d;
		real_point3d const *end = points + point_count;
		real_point3d const *point = points;
		long point_index;

		while (point != end)
		{
			centroid.x += point->x;
			centroid.y += point->y;
			centroid.z += point->z;
			++point;
		}

		scale_vector3d((real_vector3d const *)&centroid, 1.0f / point_count, (real_vector3d *)&centroid);

		for (point_index = 0; point_index < point_count; point_index++)
		{
			real_point3d const *point0 = &points[point_index];
			real_point3d const *point1 = &points[(point_index + 1) % point_count];
			real_point3d edge_center;

			points_interpolate(point0, point1, 0.5f, &edge_center);
			points_interpolate(&centroid, &edge_center, 1.0f + 1.0f / 4096.0f, &edge_center);

			if (collision_test_sphere(point0, 1.0f / 2048.0f, NONE) && collision_test_sphere(point1, 1.0f / 2048.0f, NONE))
			{
				collision_result result;

				if (collision_test_line(_collision_test_structure_geometry_flags, &centroid, &edge_center, NONE, &result))
				{
					((array_template<real_point3d> *)user_data)->new_element() = *point0;
					((array_template<real_point3d> *)user_data)->new_element() = *point1;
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
	void render_cluster_portals(structure_bsp *structure, collision_bsp *collision_bsp, structure_cluster *cluster, bit_vector const &clusters, real_rgb_color const &color, real alpha, bool render_all_portals)
	{
		long index;

		for (index = 0; index < cluster->portal_indices.count; index++)
		{
			long portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, index, short);
			cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);

			if (render_all_portals || clusters.get_flag(portal->cluster_indices[0]) != clusters.get_flag(portal->cluster_indices[1]))
			{
				real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d);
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
	if (IN_RANGE(cluster_index, 0, cluster_colors.size() - 1))
	{
		cluster_colors.element(cluster_index) = color;
	}
	else if (!warned_about_cluster_index)
	{
		match_vwarn("structure_cluster_renderer.cpp", 183, false, NULL);
		warned_about_cluster_index = true;
	}
}

void reset_cluster_color(long cluster_index)
{
	if (IN_RANGE(cluster_index, 0, cluster_colors.size() - 1))
	{
		cluster_colors.element(cluster_index) = *global_real_rgb_grey;
	}
}

void editor_get_cluster_color(structure_cluster const *cluster, real_rgb_color *color)
{
	structure_bsp const *structure = global_structure_bsp_get();
	long cluster_index = cluster - TAG_BLOCK_GET_ELEMENT(&structure->clusters, 0, structure_cluster);

	if (IN_RANGE(cluster_index, 0, cluster_colors.size() - 1))
	{
		*color = cluster_colors.element(cluster_index);
	}
	else
	{
		*color = *global_real_rgb_grey;
	}
}

void render_cluster_data(bit_vector const &clusters, array_template<real_rgb_color> const &colors, array_template<real> const &alphas, bool render_all_portals)
{
	structure_bsp *structure = global_structure_bsp_get();
	collision_bsp *collision_bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp);
	long cluster_index;

	for (cluster_index = clusters.first_set_flag(); cluster_index != NONE; cluster_index = clusters.next_set_flag(cluster_index))
	{
		if (clusters.get_flag(cluster_index))
		{
			real alpha = MIN(2.0f * alphas.element(cluster_index), 1.0f);

			cluster_renderers[cluster_index].render_cluster_portals(
				structure,
				collision_bsp,
				TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster),
				clusters,
				colors.element(cluster_index),
				alpha,
				render_all_portals);
		}
	}
}

void reset_all_cluster_colors(void)
{
	if (global_structure_bsp_index_get() != NONE)
	{
		structure_bsp const *structure_bsp = global_structure_bsp_get();

		cluster_colors.resize_fill(structure_bsp->clusters.count, 0);
		std::fill(cluster_colors.begin(), cluster_colors.end(), *global_real_rgb_grey);
	}
	else
	{
		cluster_colors.resize_fill(0, 0);
	}

	warned_about_cluster_index = false;
}

void reset_cluster_render_data(void)
{
	structure_bsp *structure = global_structure_bsp_get();
	long cluster_count = structure->clusters.count;
	long portal_count;
	long cluster_index;
	long portal_index;

	for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
	{
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		real_rectangle3d const *bounds = &cluster->bounds;
		real_point3d *center = &cluster_renderers[cluster_index].m_center;

		center->x = (bounds->x0 + bounds->x1) * 0.5f;
		center->y = (bounds->y0 + bounds->y1) * 0.5f;
		center->z = (bounds->z0 + bounds->z1) * 0.5f;
	}

	portal_count = structure->cluster_portals.count;

	for (portal_index = 0; portal_index < portal_count; portal_index++)
	{
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
		real_point3d const *points = TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d);
		long point_count = portal->vertices.count;

		small_bsp3d_clip_polygon_to_leaves(
			&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp)->bsp3d,
			0,
			TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d),
			(short)point_count,
			1.0f / 4096.0f,
			c_structure_portal_renderer::portal_render_proc,
			&portal_renderers[portal_index]);
	}

	reset_all_cluster_colors();
}
