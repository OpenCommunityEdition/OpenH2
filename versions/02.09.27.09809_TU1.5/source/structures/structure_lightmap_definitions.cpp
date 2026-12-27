/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\structures\\structure_lightmap_definitions.cpp"

/* ---------- globals */

bool lightmap_pointsample;

/* ---------- public code */

bool structure_lightmap_section_data_available(structure_lightmap_section const *section)
{
	match_assert(THIS_FILE, 1179, section);

	return !geometry_cache_in_use() || geometry_cache_block_loaded(&section->block_info);
}

structure_lightmap_section_data const *structure_lightmap_section_get_cached_data(structure_lightmap_section const *section)
{
	structure_lightmap_section_data const *section_data = NULL;

	if (structure_lightmap_section_data_available(section))
	{
		section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, structure_lightmap_section_data);
	}

	match_vassert(THIS_FILE, 1194, section_data, "structure_lightmap_section_data is unavailable (you must load it using geometry_cache_block_load!)");

	return section_data;
}

void structure_lightmap_test_expose(real, real, real)
{
}

bool runtime_lightmap_cluster_is_valid(structure_lightmap_group const *group, long cluster_index)
{
	bool valid = false;

	return valid;
}

bool lightmap_cluster_validate(structure_cluster const *cluster, structure_lightmap_section const *section, structure_lightmap_cluster_info const *cluster_info)
{
	bool result = false;
	structure_cluster_data const *cluster_data = TAG_BLOCK_GET_ELEMENT(&cluster->cluster_data, 0, structure_cluster_data);
	bool volume_matches = false;

	if (cluster_info)
	{
		real_rectangle3d intersection_test = *global_null_rectangle3d;

		if (real_rectangle3d_compute_intersection(&cluster->bounds, &cluster_info->bounds, &intersection_test))
		{
			real intersection_volume = real_rectangle3d_volume(&intersection_test);
			real cluster_volume = real_rectangle3d_volume(&cluster->bounds);
			real volume_threshold = 0.9f;

			if (MAX(cluster_volume, intersection_volume) > 0.0001f)
			{
				if (MIN(cluster_volume, intersection_volume) / MAX(cluster_volume, intersection_volume) > volume_threshold)
				{
					volume_matches = true;
				}
			}
			else
			{
				volume_matches = true;
			}
		}
	}

	if (cluster_info
		&& volume_matches
		&& cluster_data->section.parts.count == cluster_info->part_count
		&& cluster->section_info.total_vertex_count == cluster_info->total_vertex_count)
	{
		for (long part_index = 0; part_index < cluster_data->section.parts.count; part_index++)
		{
			geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.parts, part_index, geometry_part);
			structure_lightmap_cluster_part const *lightmap_part_info = TAG_BLOCK_GET_ELEMENT(&cluster_info->parts, part_index, structure_lightmap_cluster_part);

			if (lightmap_part_info->strip_length == part->indices_length)
			{
				result = true;
			}
		}
	}

	return result;
}

void structure_lightmap_prepare_for_matching(long structure_bsp_index, long lightmap_index, structure_lightmap_group *group)
{
}

void structure_lightmap_finish_matching(long structure_bsp_index, long lightmap_index, structure_lightmap_group *group)
{
}

unsigned long generate_strip_crc(word *strip_indices, long strip_index_count)
{
	unsigned long crc = NONE;

	for (long strip_index = 0; strip_index < strip_index_count; strip_index++)
	{
		unsigned long value = strip_indices[strip_index] * (strip_index + 1);

		crc ^= value;
	}

	return crc;
}
