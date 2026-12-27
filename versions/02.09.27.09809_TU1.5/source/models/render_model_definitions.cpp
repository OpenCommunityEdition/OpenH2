/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/render_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\models\\render_model_definitions.cpp"

enum
{
	k_max_lod_to_include_in_deterministic_set = 3
};

/* ---------- public code */

render_model_section_data const *render_model_section_get_cached_section_data(render_model_section const *section)
{
	render_model_section_data const *section_data = NULL;

	if (!geometry_cache_in_use() || geometry_cache_block_loaded(&section->block_info))
	{
		section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
	}

	match_vassert(THIS_FILE, 1221, section_data, "render_model_section_data is unavailable (you must load it using geometry_cache_block_load!)");

	return section_data;
}

void render_model_definition_get_node_orientation(render_model_definition const *definition, short node_index, real_orientation *output)
{
	render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&definition->nodes, node_index, render_model_node);

	output->rotation = node->default_rotation;
	output->translation = node->default_translation;
	output->scale = 1.0f;
}

void render_model_flag_deterministic_nodes(long render_model_definition_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *flags)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_definition_index);

	for (long marker_group_index = 0; marker_group_index < render_model->marker_groups.count; marker_group_index++)
	{
		render_model_marker_group const *marker_group = TAG_BLOCK_GET_ELEMENT(&render_model->marker_groups, marker_group_index, render_model_marker_group);

		for (long marker_index = 0; marker_index < marker_group->markers.count; marker_index++)
		{
			render_model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&marker_group->markers, marker_index, render_model_marker);

			if (marker->node_index >= 0)
			{
				flags->set(marker->node_index, true);
			}
		}
	}

	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		byte node_usage_list[MAXIMUM_NODES_PER_MODEL];
		long permutation_index;
		long min_permutation_count;

		csmemset(node_usage_list, 0, sizeof(node_usage_list));

		for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);
			long lod_number;

			for (lod_number = 0; lod_number < k_max_lod_to_include_in_deterministic_set; lod_number++)
			{
				long section_index = permutation->section_indices[lod_number];

				if (section_index != NONE)
				{
					render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

					if (section->section_data.count > 0)
					{
						render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
						long node_num;

						for (node_num = 0; node_num < section_data->node_map.count; node_num++)
						{
							byte const *node_index_ptr = TAG_BLOCK_GET_ELEMENT(&section_data->node_map, node_num, byte);
							long node_index = *node_index_ptr;

							if (node_index != NONE)
							{
								node_usage_list[node_index]++;
							}
						}
					}
				}
			}
		}

		min_permutation_count = region->permutations.count >> 1;

		for (long node_index = 0; node_index < MAXIMUM_NODES_PER_MODEL; node_index++)
		{
			if (node_usage_list[node_index] > min_permutation_count)
			{
				flags->set(node_index, true);
			}
		}
	}
}

void render_model_flag_sections_which_require_render_only_nodes(long render_model_definition_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *render_only_flags, c_static_flags<MAXIMUM_NODES_PER_MODEL> *section_flags)
{
	match_assert(THIS_FILE, 1326, render_only_flags);
	match_assert(THIS_FILE, 1327, section_flags);

	render_model_definition const *render_model = render_model_definition_get(render_model_definition_index);
	long region_index;

	for (region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		long permutation_index;

		for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);
			long lod_number;

			for (lod_number = 0; lod_number < NUMBEROF(permutation->section_indices); lod_number++)
			{
				long section_index = permutation->section_indices[lod_number];

				if (section_index != NONE && !section_flags->test(section_index))
				{
					render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

					if (section->section_data.count > 0)
					{
						render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
						long node_num;

						for (node_num = 0; node_num < section_data->node_map.count; node_num++)
						{
							byte const *node_index_ptr = TAG_BLOCK_GET_ELEMENT(&section_data->node_map, node_num, byte);
							long node_index = *node_index_ptr;

							if (node_index != NONE && node_index < MAXIMUM_NODES_PER_MODEL && render_only_flags->test(node_index))
							{
								if (!section_flags->test(section_index))
								{
									section_flags->set(section_index, true);

									if (lod_number < k_max_lod_to_include_in_deterministic_set)
									{
										render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

										error(_error_silent, "###PERF WARNING: Model:%s, Region:%s Perm:%s LOD:%i uses render-only node #%i (%s)\n",
											tag_get_name(render_model_definition_index),
											region->name.get_string(),
											permutation->name.get_string(),
											lod_number + 1,
											node_index,
											node->name.get_string());
									}
								}
							}
						}
					}
				}
			}
		}
	}
}
