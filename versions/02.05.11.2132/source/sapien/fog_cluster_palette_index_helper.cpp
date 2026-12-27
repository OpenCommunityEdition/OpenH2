/* ---------- headers */

#include "stdafx.h"
#include "sapien/fog_cluster_palette_index_helper.h"
#include "math/real_math.h"
#include "render/old_render_debug.h"
#include "sapien/clusterpaint_tool_handler.h"
#include "sapien/editor.h"
#include "sapien/utility_wrappers.h"
#include "toolbox/tag_helpers.h"

#include <vector>

/* ---------- prototypes */

dynamic_array_wrapper<short> &get_region_planes(long region_index);

/* ---------- globals */

static structure_bsp *region_planes_structure = NULL;
/* nothing uses this one, its name is a guess */
static dynamic_array_wrapper<dynamic_array_wrapper<short> > unused_region_planes;
static std::vector<dynamic_array_wrapper<short> > region_planes;

/* ---------- code */

dynamic_array_wrapper<short> &get_region_planes(long region_index)
{
	tag_block_wrapper<structure_fog_plane> planes(&global_structure_bsp_get()->fog_planes);

	if (region_planes_structure != global_structure_bsp_get())
	{
		region_planes_structure = global_structure_bsp_get();
		region_planes.resize(0);
		region_planes.resize(region_planes_structure->fog_regions.count);

		long plane_count = planes.size();

		for (long plane_index = 0; plane_index < plane_count; ++plane_index)
		{
			region_planes[planes[plane_index].region_index].push_back((short)plane_index);
		}
	}

	return region_planes[planes[region_index].region_index];
}

void fog_cluster_palette_index_helper::render(structure_bsp *structure, long cluster_index)
{
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

	if (cluster && cluster->fog_designator != NONE)
	{
		short region_index;
		bool behind_plane;

		if (cluster->fog_designator & FLAG(_cluster_fog_designator_plane_bit))
		{
			structure_fog_plane *plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit), structure_fog_plane);
			real_vector3d vector;

			vector_from_points3d(&editor_render_camera.position, TAG_BLOCK_GET_ELEMENT(&plane->vertices, 0, real_point3d), &vector);
			behind_plane = dot_product3d(&vector, &plane->plane.n) < 0.0f;
			region_index = plane->region_index;
		}
		else
		{
			behind_plane = true;
			region_index = cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit);
		}

		if (region_index != NONE)
		{
			structure_fog_region *region = TAG_BLOCK_GET_ELEMENT(&structure->fog_regions, region_index, structure_fog_region);
			dynamic_array_wrapper<short> &planes = get_region_planes(region_index);
			long plane_count = planes.size();

			for (long index = 0; index < plane_count; ++index)
			{
				structure_fog_plane *plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, planes[index], structure_fog_plane);
				real_vector3d vector;

				vector_from_points3d(&editor_render_camera.position, TAG_BLOCK_GET_ELEMENT(&plane->vertices, 0, real_point3d), &vector);

				if (behind_plane == (dot_product3d(&vector, &plane->plane.n) < 0.0f))
				{
					real scale = (fabs(dot_product3d(&editor_render_camera.forward, &plane->plane.n)) + 1.0) * 0.5;
					real_argb_color color;

					editor_get_palette_color(region->fog_palette_index + 1, &color.rgb);
					color.red *= scale;
					color.green *= scale;
					color.blue *= scale;
					color.red = PIN(color.red, 0.0f, 1.0f);
					color.green = PIN(color.green, 0.0f, 1.0f);
					color.blue = PIN(color.blue, 0.0f, 1.0f);

					if (clusterpaint_options.render_planes)
					{
						color.alpha = PIN(clusterpaint_options.portal_transparency * 0.1f, 0.0f, 1.0f);
						OLD_render_debug_polygon(TAG_BLOCK_GET_ELEMENT(&plane->vertices, 0, real_point3d), (word)plane->vertices.count, &color);
					}
					else
					{
						color.alpha = 1.0f;
						OLD_render_debug_polygon_edges(TAG_BLOCK_GET_ELEMENT(&plane->vertices, 0, real_point3d), (word)plane->vertices.count, &color);
					}
				}
			}
		}
	}
}
