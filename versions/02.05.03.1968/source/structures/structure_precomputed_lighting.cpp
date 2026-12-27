/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/data.h"
#include "objects/lights.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_precomputed_lighting.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer_lights.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\structures\\structure_precomputed_lighting.cpp"

#ifdef TAG_BUILD

/* ---------- prototypes */

static void precomputed_lighting_visibility_copy_projections_to_block(long projection_count, visibility_projection *projections, structure_precomputed_lighting_visiblity *lighting_visibility);
static void precomputed_lighting_visibility_copy_region_to_block(visibility_region *region, structure_precomputed_lighting_visiblity *lighting_visibility);

#endif

/* ---------- public code */

void precomputed_lighting_initialize(void)
{
}

void precomputed_lighting_dispose(void)
{
}

void precomputed_lighting_initialize_for_new_map(void)
{
}

void precomputed_lighting_dispose_from_old_map(void)
{
}

void precomputed_lighting_initialize_for_new_structure_bsp(void)
{
#ifdef TAG_BUILD
	{
		long precomputed_light_count = 0;
		structure_bsp *structure_bsp = global_structure_bsp_get();
		s_data_array *light_array = lights_get_data_array();
		long light_index;

		tag_block_resize(&structure_bsp->precomputed_lighting, 0);
		lights_update();

		for (light_index = data_next_index(light_array, NONE); light_index != NONE; light_index = data_next_index(light_array, light_index))
		{
			point_light *light = (point_light *)datum_get(light_array, light_index);
			light_definition *definition = (light_definition *)tag_get(LIGHT_DEFINITION_TAG, light->definition_index);
			light_geometry geometry;
			bool visible = light_build_render_geometry(light_index, &geometry, false);

			visible &= rasterizer_light_visible(light_index, &light->state, definition, &geometry);

			if (visible)
			{
				visibility_projection projections[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
				visibility_cluster clusters[MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION];
				long cluster_remap_table[MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION];
				visibility_volume volumes[MAXIMUM_VOLUMES_PER_VISIBILITY_REGION];
				visibility_region region;
				long initial_cluster_index;
				long parent_object_index;
				object_datum *object;

				region.clusters = clusters;
				region.cluster_remap_table = cluster_remap_table;
				region.volumes = volumes;

				initial_cluster_index = light->location.cluster_index;
				parent_object_index = object_get_ultimate_parent(light->object_index);
				object = (object_datum *)object_try_and_get_and_verify_type(parent_object_index, NONE);

				if (!object || light_is_static_light(object->object.type))
				{
					structure_precomputed_light *precomputed_light;
					long projection_count;

					tag_block_resize(&structure_bsp->precomputed_lighting, precomputed_light_count + 1);
					precomputed_light = TAG_BLOCK_GET_ELEMENT(&structure_bsp->precomputed_lighting, precomputed_light_count, structure_precomputed_light);

					if (object)
					{
						precomputed_light->light_type = _precomputed_light_type_attached_to_object;
						precomputed_light->scenario_datum_index = object->object.scenario_datum_index;
						precomputed_light->attachment_index = (byte)light->object_attachment_index;
						precomputed_light->object_type = (byte)object->object.type;
					}
					else
					{
						precomputed_light->light_type = _precomputed_light_type_free_standing;
						precomputed_light->scenario_datum_index = light->scenario_light_index;
					}

					light_build_visibility_projections(&light->state, &geometry, projections, &projection_count);
					match_assert(THIS_FILE, 130, projection_count>0 && projection_count<=MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

					visibility_build_region_from_projections(projection_count, projections, initial_cluster_index, false, false, &region);
					precomputed_lighting_visibility_copy_projections_to_block(projection_count, projections, &precomputed_light->visibility);
					precomputed_lighting_visibility_copy_region_to_block(&region, &precomputed_light->visibility);
					precomputed_light_count++;
				}
			}
		}
	}
#endif

	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		long precomputed_lighting_index;

		for (precomputed_lighting_index = 0; precomputed_lighting_index < structure_bsp->precomputed_lighting.count; precomputed_lighting_index++)
		{
			structure_precomputed_light const *precomputed_light = TAG_BLOCK_GET_ELEMENT(&structure_bsp->precomputed_lighting, precomputed_lighting_index, structure_precomputed_light);

			if (precomputed_light->light_type == _precomputed_light_type_free_standing)
			{
				bool found = false;
				s_data_array *light_array = lights_get_data_array();

				for (long light_index = data_next_index(light_array, NONE); light_index != NONE; light_index = data_next_index(light_array, light_index))
				{
					point_light *light = (point_light *)datum_get(light_array, light_index);

					if (light->scenario_light_index == precomputed_light->scenario_datum_index)
					{
						light->precomputed_structure_visibility_block_index = precomputed_lighting_index;
						match_assert(THIS_FILE, 171, !found);
						found = true;
						break;
					}
				}
			}
			else
			{
				bool found = false;
				short absolute_index;
				object_header_datum *object_header;

				for (absolute_index = 0, object_header = (object_header_datum *)object_header_data->data; absolute_index < object_header_data->count; absolute_index++, object_header++)
				{
					if (object_header->identifier)
					{
						long object_index = absolute_index | (object_header->identifier << 16);
						object_datum *object = object_get(object_index);

						if (object->object.type == precomputed_light->object_type && object->object.scenario_datum_index == precomputed_light->scenario_datum_index && object->object.attachment_indices[precomputed_light->attachment_index] != NONE)
						{
							point_light *light = (point_light *)datum_get(light_data, object->object.attachment_indices[precomputed_light->attachment_index]);

							light->precomputed_structure_visibility_block_index = precomputed_lighting_index;
							match_assert(THIS_FILE, 200, !found);
							found = true;
							break;
						}
					}
				}
			}
		}
	}
}

void precomputed_lighting_dispose_from_old_structure_bsp(void)
{
}

#ifdef TAG_BUILD

/* ---------- private code */

static void precomputed_lighting_visibility_copy_projections_to_block(long projection_count, visibility_projection *projections, structure_precomputed_lighting_visiblity *lighting_visibility)
{
	long projections_size;

	match_assert(THIS_FILE, 227, projections);
	match_assert(THIS_FILE, 228, lighting_visibility);

	projections_size = projection_count * sizeof(visibility_projection);
	lighting_visibility->projection_count = (short)projection_count;
	tag_data_resize(&lighting_visibility->projections, projections_size);
	csmemcpy(lighting_visibility->projections.address, projections, projections_size);
}

static void precomputed_lighting_visibility_copy_region_to_block(visibility_region *region, structure_precomputed_lighting_visiblity *lighting_visibility)
{
	long clusters_size;
	long cluster_remap_table_size;
	long volumes_size;

	match_assert(THIS_FILE, 243, region);
	match_assert(THIS_FILE, 244, lighting_visibility);

	clusters_size = region->cluster_count * sizeof(visibility_cluster);
	lighting_visibility->cluster_count = region->cluster_count;
	tag_data_resize(&lighting_visibility->clusters, clusters_size);
	csmemcpy(lighting_visibility->clusters.address, region->clusters, clusters_size);

	cluster_remap_table_size = region->cluster_count * sizeof(long);
	tag_data_resize(&lighting_visibility->cluster_remap_table, cluster_remap_table_size);
	csmemcpy(lighting_visibility->cluster_remap_table.address, region->cluster_remap_table, cluster_remap_table_size);

	volumes_size = region->volume_count * sizeof(visibility_volume);
	lighting_visibility->volume_count = region->volume_count;
	tag_data_resize(&lighting_visibility->volumes, volumes_size);
	csmemcpy(lighting_visibility->volumes.address, region->volumes, volumes_size);
}

#endif
