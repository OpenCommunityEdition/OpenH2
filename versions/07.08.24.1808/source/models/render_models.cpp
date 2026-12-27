/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\models\\render_models.cpp"

/* ---------- prototypes */

static long render_model_get_markers_by_group_index(long render_model_index, long marker_group_index, char const *region_permutation_indices, long node_remap_count, long const *node_remapping_table, long node_count, real_matrix4x3 const *node_matrices, bool mirrored_flag, object_marker *markers, long maximum_marker_count);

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

long render_model_find_marker_group_by_name(long render_model_index, string_id name)
{
	long matching_marker_group_index = NONE;

	if (render_model_index != NONE && name != _string_id_invalid && name != _string_id_empty_string)
	{
		render_model_definition const *render_model = render_model_definition_get(render_model_index);
		match_assert(THIS_FILE, 43, render_model);

		for (long marker_group_index = 0; marker_group_index < render_model->marker_groups.count; marker_group_index++)
		{
			render_model_marker_group const *marker_group = TAG_BLOCK_GET_ELEMENT(&render_model->marker_groups, marker_group_index, render_model_marker_group);

			if (marker_group->name.m_id == name)
			{
				matching_marker_group_index = marker_group_index;
				break;
			}
		}
	}

	return matching_marker_group_index;
}

long render_model_get_markers_by_name(long render_model_index, string_id name, char const *region_permutation_indices, long node_remap_count, long const *node_remapping_table, long node_count, real_matrix4x3 const *node_matrices, bool mirrored_flag, object_marker *markers, long maximum_marker_count)
{
	long marker_group_index = render_model_find_marker_group_by_name(render_model_index, name);
	long marker_count = render_model_get_markers_by_group_index(render_model_index, marker_group_index, region_permutation_indices, node_remap_count, node_remapping_table, node_count, node_matrices, mirrored_flag, markers, maximum_marker_count);

	return marker_count;
}

static long render_model_get_markers_by_group_index(long render_model_index, long marker_group_index, char const *region_permutation_indices, long node_remap_count, long const *node_remapping_table, long node_count, real_matrix4x3 const *node_matrices, bool mirrored_flag, object_marker *markers, long maximum_marker_count)
{
	long marker_count = 0;

	if (node_remap_count == NONE)
	{
		match_assert(THIS_FILE, 76, node_remapping_table==NULL);
	}
	else
	{
		match_assert(THIS_FILE, 80, node_remap_count>0 && node_remap_count<=MAXIMUM_NODES_PER_MODEL);
		match_assert(THIS_FILE, 81, node_remapping_table!=NULL);
	}

	match_assert(THIS_FILE, 83, node_count>0 && node_count<=MAXIMUM_NODES_PER_MODEL);
	match_assert(THIS_FILE, 84, node_matrices);
	match_assert(THIS_FILE, 85, markers);

	if (marker_group_index != NONE)
	{
		render_model_definition const *model = render_model_definition_get(render_model_index);
		render_model_marker_group const *marker_group = TAG_BLOCK_GET_ELEMENT(&model->marker_groups, marker_group_index, render_model_marker_group);
		long marker_index;

		if (node_remapping_table != NULL)
		{
			match_assert(THIS_FILE, 96, node_remap_count==model->nodes.count);
		}
		else
		{
			match_assert(THIS_FILE, 101, node_count==model->nodes.count);
		}

		match_assert(THIS_FILE, 104, marker_group);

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
					long node_index = marker->node_index;

					match_assert(THIS_FILE, 125, node_index>=0 && node_index<model->nodes.count);

					if (node_remapping_table != NULL)
					{
						node_index = node_remapping_table[marker->node_index];
					}

					match_assert(THIS_FILE, 131, node_index>=0 && node_index<node_count);

					object_marker->node_index = (short)node_index;
					matrix4x3_from_point_and_quaternion(&object_marker->node_matrix, &marker->translation, &marker->rotation);
					matrix4x3_multiply(&node_matrices[object_marker->node_index], &object_marker->node_matrix, &object_marker->matrix);
					object_marker->radius = marker->scale;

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

/* The pairs of sections form a triangle: one bit for each pair, by rows of the upper section. */
bool render_model_check_shadow_manifold_by_section_pair(long render_model_index, long lower_section_index, long upper_section_index)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	long pair_index = lower_section_index + upper_section_index * (upper_section_index - 1) / 2;

	match_assert(THIS_FILE, 191, lower_section_index<upper_section_index);

	void *addr = tag_block_get_address(&render_model->invalid_section_pair_bits);

	match_assert(THIS_FILE, 194, addr);

	return !BIT_VECTOR_TEST_FLAG((dword const *)match_assert_return(THIS_FILE, 196, addr), pair_index);
}

bool render_model_check_shadow_manifold(long render_model_index, char const *region_permutation_indices)
{
	bool result = true;

	return result;
}

void render_model_apply_two_bone_ik(long hand_render_model_index, long hand_node_index, real_matrix4x3 *hand_marker_matrix, real_matrix4x3 *grip_marker_matrix, real scale, long node_matrices_count, real_matrix4x3 *node_matrices)
{
	render_model_definition const *hand_render_model = render_model_definition_get(hand_render_model_index);
	render_model_node const *hand_node = TAG_BLOCK_GET_ELEMENT(&hand_render_model->nodes, hand_node_index, render_model_node);
	match_assert(THIS_FILE, 255, hand_node);
	short elbow_node_index = hand_node->parent_node_index;

	match_assert(THIS_FILE, 260, hand_render_model->nodes.count==node_matrices_count);

	if (elbow_node_index != NONE)
	{
		render_model_node const *elbow_node = TAG_BLOCK_GET_ELEMENT(&hand_render_model->nodes, elbow_node_index, render_model_node);
		short shoulder_node_index = elbow_node->parent_node_index;

		if (shoulder_node_index != NONE)
		{
			real_matrix4x3 desired_hand_matrix;
			real_matrix4x3 finger_change_matrix;
			real_matrix4x3 inverse_hand_matrix;

			matrix4x3_inverse(hand_marker_matrix, &desired_hand_matrix);
			matrix4x3_multiply(grip_marker_matrix, &desired_hand_matrix, &desired_hand_matrix);
			matrix4x3_inverse(&node_matrices[hand_node_index], &inverse_hand_matrix);

			if (!realcmp(scale, 1.0f))
			{
				real src_scale = 1.0f - scale;

				desired_hand_matrix.position.x = node_matrices[hand_node_index].position.x * src_scale + desired_hand_matrix.position.x * scale;
				desired_hand_matrix.position.y = node_matrices[hand_node_index].position.y * src_scale + desired_hand_matrix.position.y * scale;
				desired_hand_matrix.position.z = node_matrices[hand_node_index].position.z * src_scale + desired_hand_matrix.position.z * scale;
			}

			matrix4x3_inverse_kinematics_adjust_matrices(&desired_hand_matrix, &node_matrices[shoulder_node_index], &node_matrices[elbow_node_index], &node_matrices[hand_node_index]);
			matrix4x3_multiply(&node_matrices[hand_node_index], &inverse_hand_matrix, &finger_change_matrix);
			model_adjust_node_matrices_children_recursive(hand_render_model, &finger_change_matrix, hand_node_index, node_matrices_count, node_matrices);
		}
	}
}
