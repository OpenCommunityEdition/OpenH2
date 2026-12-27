/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "decorators/decorators.h"
#include "game/game.h"
#include "geometry/geometry_definitions_new.h"
#include "math/integer_math.h"
#include "physics/collision_bsp_definitions.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render_visible_geometry.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_portal_activation.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\structures\\structure_bsp_definitions.cpp"

/* ---------- types */

typedef char t_structure_bsp_pvs_layout[
	offsetof(structure_bsp, clusters) == 0x9c &&
	offsetof(structure_bsp, cluster_portals) == 0x5c ? 1 : -1];

typedef char t_structure_cluster_layout[
	sizeof(structure_cluster) == 0xb0 &&
	offsetof(structure_cluster, portal_indices) == 0x8c &&
	offsetof(structure_cluster, flags) == 0x80 ? 1 : -1];

typedef char t_cluster_portal_layout[
	sizeof(cluster_portal) == 0x24 &&
	offsetof(cluster_portal, flags) == 0x18 ? 1 : -1];

/* ---------- public code */

void structure_bsp_compute_cluster_active_pvs(structure_bsp const *structure_bsp, short cluster_index, unsigned long *destination_pvs, short destination_size_in_bytes)
{
	structure_cluster const *starting_cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, structure_cluster);
	long pvs_size_in_elements = structure_bsp->clusters.count;
	long pvs_size_in_longs = BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count);
	long pvs_size_in_bytes = pvs_size_in_longs * sizeof(unsigned long);
	unsigned long *open_door_pvs = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index);

	match_assert(THIS_FILE, 3236, destination_size_in_bytes==pvs_size_in_bytes);

	if (TEST_BIT(starting_cluster->flags, _structure_cluster_pvs_affected_by_door_portal_bit))
	{
		bool expanding_pvs = false;
		unsigned long expanded_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
		unsigned long visited_portal_indices[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE)];

		csmemcpy(destination_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, cluster_index), pvs_size_in_bytes);
		csmemcpy(expanded_pvs, destination_pvs, pvs_size_in_bytes);
		csmemset(visited_portal_indices, 0, BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->cluster_portals.count) * sizeof(unsigned long));

		do
		{
			c_bit_vector_iterator iterator;
			long iterated_cluster_index;

			expanding_pvs = false;
			iterator.begin(destination_pvs, pvs_size_in_elements);

			while (iterator.next_index(&iterated_cluster_index))
			{
				structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, iterated_cluster_index, structure_cluster);

				for (long cluster_portal_index = 0; cluster_portal_index < cluster->portal_indices.count; cluster_portal_index++)
				{
					long structure_portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, cluster_portal_index, short);

					if (!BIT_VECTOR_TEST_FLAG(visited_portal_indices, structure_portal_index))
					{
						cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&structure_bsp->cluster_portals, structure_portal_index, cluster_portal);

						if (TEST_BIT(portal->flags, _cluster_portal_door_bit) && portal_activation_portal_is_active(structure_portal_index))
						{
							unsigned long local_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];

							csmemcpy(local_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, portal->cluster_indices[0]), pvs_size_in_bytes);
							bit_vector_or(pvs_size_in_elements, local_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, portal->cluster_indices[1]), local_pvs);
							bit_vector_and(pvs_size_in_elements, local_pvs, open_door_pvs, local_pvs);
							bit_vector_or(pvs_size_in_elements, local_pvs, expanded_pvs, expanded_pvs);
						}

						BIT_VECTOR_SET_FLAG(visited_portal_indices, structure_portal_index, true);
					}
				}
			}

			if (csmemcmp(expanded_pvs, destination_pvs, pvs_size_in_bytes) != 0)
			{
				csmemcpy(destination_pvs, expanded_pvs, pvs_size_in_bytes);
				expanding_pvs = true;
			}
		}
		while (expanding_pvs);
	}
	else
	{
		if (game_mode_get() != _game_mode_multiplayer
			&& (csmemcmp(open_door_pvs, structure_bsp_get_cluster_closed_door_pvs(structure_bsp, cluster_index), pvs_size_in_bytes) == 0) == false)
		{
			static bool x_warned = false;

			if (!x_warned)
			{
				error(_error_silent, "close door pvs not same as regular pvs");
				x_warned = true;
			}
		}

		csmemcpy(destination_pvs, open_door_pvs, pvs_size_in_bytes);
	}
}

unsigned long *structure_bsp_get_cluster_pvs(structure_bsp const *structure_bsp, short cluster_index)
{
	match_assert(THIS_FILE, 3326, cluster_index>=0 && cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 3327, (cluster_index+1)*BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count)<=structure_bsp->cluster_pvs_data.size);

	return (unsigned long *)structure_bsp->cluster_pvs_data.address + cluster_index * BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count);
}

/* The bit vectors for closed doors follow those for open doors, unless the structure has none. */
unsigned long *structure_bsp_get_cluster_closed_door_pvs(structure_bsp const *structure_bsp, short cluster_index)
{
	match_assert(THIS_FILE, 3337, structure_bsp);

	long pvs_size_in_longs = BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count);
	long total_size_in_longs = pvs_size_in_longs * structure_bsp->clusters.count;

	match_assert(THIS_FILE, 3342, cluster_index>=0 && cluster_index<structure_bsp->clusters.count);

	if (total_size_in_longs * sizeof(unsigned long) < structure_bsp->cluster_pvs_data.size)
	{
		return (unsigned long *)structure_bsp->cluster_pvs_data.address + total_size_in_longs + cluster_index * pvs_size_in_longs;
	}
	else
	{
		return structure_bsp_get_cluster_pvs(structure_bsp, cluster_index);
	}
}

void structure_bsp_find_material_for_strip_index(structure_cluster_data const *cluster_data, long section_strip_index, long *lightmap_group_index, long *part_index, long *part_strip_index)
{
	long index;

	match_assert(THIS_FILE, 3368, cluster_data && lightmap_group_index && part_index && part_strip_index);

	*lightmap_group_index = 0;

	for (index = 0; index < cluster_data->section.parts.count; index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.parts, index, geometry_part);

		if (part->indices_start_index <= section_strip_index && part->indices_length + part->indices_start_index > section_strip_index)
		{
			*part_strip_index = section_strip_index - part->indices_start_index;
			break;
		}
	}

	if (index == cluster_data->section.parts.count)
	{
		*part_index = NONE;
	}
	else
	{
		*part_index = index;
	}
}

bool structure_bsp_cluster_has_planar_fog(long cluster_index, long expected_planar_fog_definition_index)
{
	scenario *scenario = global_scenario_get();
	structure_bsp *structure = global_structure_bsp_get();
	bool has_planar_fog = false;

	if (scenario && structure && cluster_index != NONE)
	{
		if (scenario_fog_override_is_active(true))
		{
			has_planar_fog = true;
		}
		else
		{
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

			if (cluster->planar_fog_designator != NONE)
			{
				if (expected_planar_fog_definition_index != NONE && rasterizer_debug_options.fog_planar_give_a_shit)
				{
					long scenario_planar_fog_index = NONE;

					if (cluster->planar_fog_designator & k_planar_fog_designator_fog_plane_flag)
					{
						long fog_plane_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
						structure_fog_plane const *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, fog_plane_index, structure_fog_plane);

						scenario_planar_fog_index = fog_plane->scenario_planar_fog_index;
					}
					else
					{
						scenario_planar_fog_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
					}

					if (scenario_planar_fog_index != NONE)
					{
						s_scenario_planar_fog_palette_entry const *planar_fog_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->planar_fog_palette, scenario_planar_fog_index, s_scenario_planar_fog_palette_entry);

						if (planar_fog_palette_entry->planar_fog.index == expected_planar_fog_definition_index)
						{
							has_planar_fog = true;
						}
					}
				}
				else
				{
					has_planar_fog = true;
				}
			}
		}
	}

	return has_planar_fog;
}

bool structure_bsp_cluster_data_available(structure_cluster const *cluster)
{
	match_assert(THIS_FILE, 3469, cluster);

	return !geometry_cache_in_use() || geometry_cache_block_loaded(&cluster->block_info);
}

structure_cluster_data const *structure_bsp_cluster_get_cached_data(structure_cluster const *cluster)
{
	structure_cluster_data const *cluster_data = NULL;

	if (structure_bsp_cluster_data_available(cluster))
	{
		cluster_data = TAG_BLOCK_GET_ELEMENT(&cluster->cluster_data, 0, structure_cluster_data);
	}

	match_vassert(THIS_FILE, 3484, cluster_data, "structure_bsp_cluster_data is unavailable (you must load it using geometry_cache_block_load!)");

	return cluster_data;
}

void structure_bsp_fixup(long structure_bsp_definition_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_definition_index);

	for (long definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; definition_index++)
	{
		structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

		if (definition->bsp.surfaces.count > 0)
		{
			s_collision_bsp_physics_definition *bsp_physics = collision_bsp_physics_get(&definition->bsp_physics, 0);

			collision_bsp_physics_fixup(bsp_physics, &definition->bsp);
		}
	}
}

char const *structure_bsp_cluster_debug_info_get_error_string_const(long flag_index)
{
	switch (flag_index)
	{
	case _structure_cluster_debug_info_error_multiple_fog_plane_bit:
		return "multiple fog planes";
	case _structure_cluster_debug_info_error_fog_zone_collision_bit:
		return "fog plane / zone different media";
	case _structure_cluster_debug_info_error_fog_zone_immersion_bit:
		return "multiple immersed fog zones";
	default:
		return "unknown";
	}
}

char const *structure_bsp_cluster_debug_info_get_warning_string_const(long flag_index)
{
	switch (flag_index)
	{
	case _structure_cluster_debug_info_warning_multiple_visible_fog_plane_bit:
		return "multiple visible fog planes";
	case _structure_cluster_debug_info_warning_visible_fog_plane_omission_bit:
		return "visible fog plane omission";
	case _structure_cluster_debug_info_warning_fog_plane_missed_bit:
		return "fog plane missed BSP";
	default:
		return "unknown";
	}
}
