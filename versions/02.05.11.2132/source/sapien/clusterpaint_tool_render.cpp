/* ---------- headers */

#include "stdafx.h"
#include "math/color_math.h"
#include "physics/collision_bsp_definitions.h"
#include "rasterizer/rasterizer_debug.h"
#include "render/old_render_debug.h"
#include "render/render_debug.h"
#include "sapien/bit_vector.h"
#include "sapien/cluster_palette_index_helper.h"
#include "sapien/clusterpaint_tool_handler.h"
#include "sapien/editor.h"
#include "sapien/game_view_interface.h"
#include "structures/structure_bsp_definitions.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE "clusterpaint_tool_render.cpp"

/* ---------- prototypes */

static void render_debug_polygon(real_point3d *points, long point_count, real_argb_color *color);

/* ---------- classes */

/* Draws the portals around all clusters that have the same palette index as the first one and are connected with it. */
class portal_renderer
{
public:
	portal_renderer() :
		visited_clusters(0)
	{
	}

	void render_portals_recursive(short previous_cluster_index, short cluster_index)
	{
		match_assert(THIS_FILE, 35, index_helper);

		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		tag_block_wrapper<short> portal_indices(&cluster->portal_indices);
		long portal_count = portal_indices.size();
		long palette_index = index_helper->get_index(cluster);

		for (long i = 0; i < portal_count; i++)
		{
			if (portal_indices[i] != previous_cluster_index)
			{
				cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_indices[i], cluster_portal);
				long front = cluster_index == portal->cluster_indices[0];
				short other_cluster_index = portal->cluster_indices[front];
				structure_cluster *other_cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, other_cluster_index, structure_cluster);
				long other_palette_index = index_helper->get_index(other_cluster);

				if (palette_index == other_palette_index && palette_index != NONE)
				{
					if (!visited_clusters[other_cluster_index])
					{
						visited_clusters.set_flag(other_cluster_index, true);
						render_portals_recursive(portal_indices[i], other_cluster_index);
					}
				}
				else
				{
					if (global_game_view->sphere_visible(portal->centroid, portal->bounding_radius))
					{
						real_vector3d view_vector;

						vector_from_points3d(&editor_render_camera.position, TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d), &view_vector);

						real facing = dot_product3d(&view_vector, &TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d)->n);

						if (!front)
						{
							facing = -facing;
						}

						if (facing >= 0.0f)
						{
							real_argb_color color;
							short color_index = other_palette_index + 1;
							real shade = (fabs(dot_product3d(&editor_render_camera.forward, &TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d)->n)) + 1.0) * 0.5;

							editor_get_palette_color(color_index, &color.rgb);
							color.rgb.red *= shade;
							color.rgb.green *= shade;
							color.rgb.blue *= shade;

							if (clusterpaint_options.render_planes)
							{
								color.alpha = PIN(clusterpaint_options.portal_transparency * 0.1f, 0.0f, 1.0f);
								render_debug_polygon(TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d), portal->vertices.count, &color);
							}
							else
							{
								color.alpha = 1.0f;
								OLD_render_debug_polygon_edges(TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d), (short)portal->vertices.count, &color);
							}
						}
					}
				}

				{
					static std::vector<real_point3d> points;
					real_argb_color color;

					points.resize(portal->vertices.count);
					csmemcpy(&points[0], TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d), portal->vertices.count * sizeof(real_point3d));

					for (long point_index = 0; point_index < portal->vertices.count; point_index++)
					{
						points_interpolate(&portal->centroid, &points[point_index], 0.9f, &points[point_index]);
					}

					editor_get_palette_color((short)(palette_index + 1), &color.rgb);
					color.alpha = 1.0f;
					OLD_render_debug_polygon_edges(&points[0], (short)portal->vertices.count, &color);
				}
			}
		}
	}

	bit_vector visited_clusters;
	cluster_palette_index_helper *index_helper;
	structure_bsp *structure;
};

/* ---------- code */

void cluster_palette_index_helper::render(structure_bsp *structure, long cluster_index)
{
	static portal_renderer renderer;

	renderer.visited_clusters.resize(structure->clusters.count);
	renderer.visited_clusters.clear();
	renderer.structure = structure;
	renderer.index_helper = this;
	renderer.render_portals_recursive(NONE, (short)cluster_index);

	if (clusterpaint_options.render_unpainted_clusters)
	{
		for (short i = 0; i < structure->clusters.count; i++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, i, structure_cluster);

			if (get_index(cluster) == NONE)
			{
				for (short j = 0; j < cluster->portal_indices.count; j++)
				{
					short portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, j, short);
					cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);

					if (clusterpaint_options.render_planes)
					{
						render_debug_polygon(TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d), portal->vertices.count, global_real_argb_red);
					}
				}
			}
		}
	}
}

inline void clamp_rgb_color(real_rgb_color *color)
{
	color->red = PIN(color->red, 0.0f, 1.0f);
	color->green = PIN(color->green, 0.0f, 1.0f);
	color->blue = PIN(color->blue, 0.0f, 1.0f);
}

static void render_debug_polygon(real_point3d *points, long point_count, real_argb_color *color)
{
	real_argb_color clamped_color = *color;

	clamp_rgb_color(&clamped_color.rgb);

	if (clamped_color.alpha < 0.0f)
	{
		clamped_color.alpha = 0.0f;
	}
	else if (clamped_color.alpha > 1.0f)
	{
		clamped_color.alpha = 1.0f;
	}

	for (long i = 1; i < point_count - 1; i++)
	{
		rasterizer_debug_triangle(&points[0], &points[i], &points[i + 1], &clamped_color);
	}
}
