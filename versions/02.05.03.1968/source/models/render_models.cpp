/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\models\\render_models.cpp"

/* ---------- prototypes */

static long render_model_get_markers_by_group_index(long render_model_index, long marker_group_index, char const *region_permutation_indices, long const *node_remapping_table, long node_count, real_matrix4x3 const *node_matrices, bool mirrored_flag, object_marker *markers, long maximum_marker_count);

/* ---------- globals */

bool debug_render_model_no_geometry = false;
bool debug_render_model_markers = false;
bool debug_render_model_all_costs = false;
bool debug_render_model_geometry_usage = false;
bool debug_render_model_texture_usage = false;
bool debug_render_model_collision_surface_counts = false;
bool debug_render_model_collision_vertex_counts = false;
bool debug_render_model_triangle_counts = false;
bool debug_render_model_vertex_counts = false;
bool debug_render_model_point_counts = false;
bool debug_render_model_nodes_old = false;
bool debug_render_model_nodes = false;
bool debug_render_model_names = false;

/* ---------- code */

long render_model_find_marker_group_by_string(long render_model_index, char const *name)
{
	long matching_marker_group_index = NONE;

	if (render_model_index != NONE && name != NULL && *name != '\0')
	{
		render_model_definition const *render_model = render_model_definition_get(render_model_index);
		long marker_group_index;

		for (marker_group_index = 0; marker_group_index < render_model->marker_groups.count; marker_group_index++)
		{
			render_model_marker_group const *marker_group = TAG_BLOCK_GET_ELEMENT(&render_model->marker_groups, marker_group_index, render_model_marker_group);

			if (marker_group->name.is_string(name))
			{
				matching_marker_group_index = marker_group_index;
				break;
			}
		}
	}

	return matching_marker_group_index;
}

long render_model_find_marker_group_by_string_id(long render_model_index, string_id name)
{
	long matching_marker_group_index = NONE;

	if (render_model_index != NONE && name != _string_id_invalid && name != _string_id_empty_string)
	{
		render_model_definition const *render_model = render_model_definition_get(render_model_index);
		long marker_group_index;

		for (marker_group_index = 0; marker_group_index < render_model->marker_groups.count; marker_group_index++)
		{
			render_model_marker_group const *marker_group = TAG_BLOCK_GET_ELEMENT(&render_model->marker_groups, marker_group_index, render_model_marker_group);

			if (name == marker_group->name.m_id)
			{
				matching_marker_group_index = marker_group_index;
				break;
			}
		}
	}

	return matching_marker_group_index;
}

long render_model_get_markers_by_string(long render_model_index, char const *name, char const *region_permutation_indices, long const *node_remapping_table, long node_count, real_matrix4x3 const *node_matrices, bool mirrored_flag, object_marker *markers, long maximum_marker_count)
{
	long marker_group_index = render_model_find_marker_group_by_string(render_model_index, name);
	long marker_count = render_model_get_markers_by_group_index(render_model_index, marker_group_index, region_permutation_indices, node_remapping_table, node_count, node_matrices, mirrored_flag, markers, maximum_marker_count);

	return marker_count;
}

static long render_model_get_markers_by_group_index(long render_model_index, long marker_group_index, char const *region_permutation_indices, long const *node_remapping_table, long node_count, real_matrix4x3 const *node_matrices, bool mirrored_flag, object_marker *markers, long maximum_marker_count)
{
	long marker_count = 0;

	match_assert(THIS_FILE, 97, node_matrices);
	match_assert(THIS_FILE, 98, markers);

	if (marker_group_index != NONE)
	{
		render_model_definition const *model = render_model_definition_get(render_model_index);
		render_model_marker_group const *marker_group = TAG_BLOCK_GET_ELEMENT(&model->marker_groups, marker_group_index, render_model_marker_group);
		long marker_index;

		for (marker_index = 0; marker_index < marker_group->markers.count; marker_index++)
		{
			render_model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&marker_group->markers, marker_index, render_model_marker);
			bool marker_active = true;

			if (region_permutation_indices != NULL && marker->region_index != NONE)
			{
				match_assert(THIS_FILE, 114, marker->region_index>=0 && marker->region_index<MAXIMUM_REGIONS_PER_MODEL);

				marker_active = region_permutation_indices[marker->region_index] == marker->permutation_index;
			}

			if (marker_active)
			{
				if (marker_count < maximum_marker_count)
				{
					object_marker *object_marker = &markers[marker_count++];

					object_marker->node_index = (short)(node_remapping_table ? node_remapping_table[marker->node_index] : marker->node_index);
					matrix4x3_from_point_and_quaternion(&object_marker->node_matrix, &marker->translation, &marker->rotation);
					match_assert(THIS_FILE, 128, object_marker->node_index>=0 && object_marker->node_index<(node_remapping_table ? node_count : model->nodes.count));
					matrix4x3_multiply(&node_matrices[object_marker->node_index], &object_marker->node_matrix, &object_marker->matrix);

					if (mirrored_flag)
					{
						negate_vector3d(&object_marker->matrix.left, &object_marker->matrix.left);
					}
				}
				else
				{
					break;
				}
			}
		}
	}

	return marker_count;
}

long render_model_get_markers_by_string_id(long render_model_index, string_id name, char const *region_permutation_indices, long const *node_remapping_table, long node_count, real_matrix4x3 const *node_matrices, bool mirrored_flag, object_marker *markers, long maximum_marker_count)
{
	long marker_group_index = render_model_find_marker_group_by_string_id(render_model_index, name);
	long marker_count = render_model_get_markers_by_group_index(render_model_index, marker_group_index, region_permutation_indices, node_remapping_table, node_count, node_matrices, mirrored_flag, markers, maximum_marker_count);

	return marker_count;
}

/* The pairs of sections form a triangle: one bit for each pair, by rows of the upper section. */
bool render_model_check_shadow_manifold_by_section_pair(long render_model_index, long lower_section_index, long upper_section_index)
{
	render_model_definition const *addr = render_model_definition_get(render_model_index);
	long pair_index = lower_section_index + upper_section_index * (upper_section_index - 1) / 2;

	match_assert(THIS_FILE, 218, lower_section_index<upper_section_index);

	return !BIT_VECTOR_TEST_FLAG((dword const *)addr->invalid_section_pair_bits.address, pair_index);
}

bool render_model_check_shadow_manifold(long render_model_index, char const *region_permutation_indices)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	bool result = true;

	for (long detail_level = 0; result && detail_level < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; detail_level++)
	{
		for (long region_index1 = 0; result && region_index1 < render_model->regions.count; region_index1++)
		{
			for (long region_index2 = region_index1 + 1; result && region_index2 < render_model->regions.count; region_index2++)
			{
				render_model_region const *region1 = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index1, render_model_region);
				render_model_region const *region2 = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index2, render_model_region);
				long permutation_index1 = region_permutation_indices ? region_permutation_indices[region_index1] : 0;
				long permutation_index2 = region_permutation_indices ? region_permutation_indices[region_index2] : 0;
				render_model_permutation const *permutation1 = TAG_BLOCK_GET_ELEMENT(&region1->permutations, permutation_index1, render_model_permutation);
				render_model_permutation const *permutation2 = TAG_BLOCK_GET_ELEMENT(&region2->permutations, permutation_index2, render_model_permutation);
				long section_index1 = permutation1->section_indices[detail_level];
				long section_index2 = permutation2->section_indices[detail_level];
				long lower_section_index = MIN(section_index1, section_index2);
				long upper_section_index = MAX(section_index1, section_index2);
				long section_pair_index = lower_section_index + upper_section_index * (upper_section_index - 1) / 2;

				if (BIT_VECTOR_TEST_FLAG((dword const *)render_model->invalid_section_pair_bits.address, section_pair_index))
				{
					result = false;
				}
			}
		}
	}

	return result;
}
