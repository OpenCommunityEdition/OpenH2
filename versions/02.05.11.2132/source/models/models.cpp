/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\models\\models.cpp"

/* ---------- types */

struct s_model_permutation_possibility
{
	long region_permutation_index;
	long variant_permutation_index;
	real probability;
};

/* ---------- prototypes */

static long model_find_variant_region_by_region_index(long model_index, long variant_index, long region_index);
static void model_find_permutation_possibilities(s_model_variant_region const *variant_region, long required_variant_permutation_index, long model_state, long *possibility_count, long maximum_possibility_count, s_model_permutation_possibility *possibilities);
static long model_select_permutation_possibility(long possibility_count, s_model_permutation_possibility const *possibilities);

/* ---------- code */

long model_find_variant_by_name(long model_index, string_id variant_name)
{
	long result = NONE;

	if (model_index != NONE)
	{
		s_model_definition const *model = model_definition_get(model_index);

		if (variant_name == _string_id_empty_string)
		{
			if (model->variants.count > 0)
			{
				result = 0;
			}
		}
		else
		{
			for (long variant_index = 0; variant_index < model->variants.count; variant_index++)
			{
				s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant const);

				if (variant->name == variant_name)
				{
					result = variant_index;
					break;
				}
			}

			if (result == NONE)
			{
				error(_error_silent, "### WARNING model '%s' unknown variant name '%s'", tag_get_name(model_index), string_id_get_string_const(variant_name));
			}
		}
	}

	return result;
}

long model_find_region_by_name(long model_index, string_id region_name)
{
	long result = NONE;

	if (model_index != NONE && region_name != _string_id_empty_string)
	{
		s_model_definition const *model = model_definition_get(model_index);
		long region_index;

		for (region_index = 0; region_index < model->runtime_regions.count; region_index++)
		{
			s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region const);

			if (region->name == region_name)
			{
				result = region_index;
				break;
			}
		}
	}

	return result;
}

long model_find_permutation_by_name(long model_index, long region_index, string_id permutation_name)
{
	long result = NONE;

	if (model_index != NONE && region_index != NONE && permutation_name != _string_id_empty_string)
	{
		s_model_definition const *model = model_definition_get(model_index);
		s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region const);
		long permutation_index;

		for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation const);

			if (permutation->name == permutation_name)
			{
				result = permutation_index;
				break;
			}
		}
	}

	return result;
}

void model_set_region_permutation_direct(long model_index, long region_index, long permutation_index, char *region_permutation_indices, char *variant_permutation_indices)
{
	s_model_region const *model_region;
	s_model_definition const *model_definition = model_definition_get(model_index);

	match_assert(THIS_FILE, 151, region_permutation_indices);
	match_assert(THIS_FILE, 152, variant_permutation_indices);
	match_assert(THIS_FILE, 153, region_index>=0 && region_index<MAXIMUM_REGIONS_PER_MODEL);
	match_assert(THIS_FILE, 154, permutation_index>=0 && permutation_index<MAXIMUM_PERMUTATIONS_PER_MODEL_REGION);

	model_region = TAG_BLOCK_GET_ELEMENT(&model_definition->runtime_regions, region_index, s_model_region const);

	match_assert(THIS_FILE, 161, permutation_index < model_region->permutations.count);

	region_permutation_indices[region_index] = (char)permutation_index;
	variant_permutation_indices[region_index] = NONE;
}

void model_select_initial_permutation(long model_index, long variant_index, char *region_permutation_indices, char *variant_permutation_indices)
{
	s_model_definition const *model = model_definition_get(model_index);
	long region_index;

	match_assert(THIS_FILE, 181, region_permutation_indices);
	match_assert(THIS_FILE, 182, variant_permutation_indices);

	csmemset(region_permutation_indices, NONE, MAXIMUM_REGIONS_PER_MODEL * sizeof(*region_permutation_indices));
	csmemset(variant_permutation_indices, NONE, MAXIMUM_REGIONS_PER_MODEL * sizeof(*variant_permutation_indices));

	for (region_index = 0; region_index < model->runtime_regions.count; region_index++)
	{
		s_model_permutation_possibility possibilities[MAXIMUM_PERMUTATIONS_PER_MODEL_REGION];
		long possibility_count = 0;

		if (variant_index != NONE)
		{
			s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant const);
			long variant_region_index = model_find_variant_region_by_region_index(model_index, variant_index, region_index);

			if (variant_region_index != NONE)
			{
				s_model_variant_region const *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, variant_region_index, s_model_variant_region const);

				model_find_permutation_possibilities(variant_region, NONE, _model_state_default, &possibility_count, NUMBEROF(possibilities), possibilities);
			}
		}

		if (possibility_count == 0)
		{
			s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region const);
			long permutation_index;

			for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation const);

				if (!TEST_BIT(permutation->flags, _model_permutation_cannot_be_chosen_randomly_bit))
				{
					match_assert(THIS_FILE, 220, possibility_count<NUMBEROF(possibilities));

					possibilities[possibility_count].region_permutation_index = permutation_index;
					possibilities[possibility_count].variant_permutation_index = NONE;
					possibilities[possibility_count].probability = 1.0f;
					possibility_count++;
				}
			}

			if (possibility_count == 0 && region->permutations.count > 0)
			{
				match_assert(THIS_FILE, 231, possibility_count<NUMBEROF(possibilities));

				possibilities[possibility_count].region_permutation_index = 0;
				possibilities[possibility_count].variant_permutation_index = NONE;
				possibilities[possibility_count].probability = 1.0f;
				possibility_count++;
			}
		}

		{
			long possibility_index = model_select_permutation_possibility(possibility_count, possibilities);

			if (possibility_index != NONE)
			{
				s_model_permutation_possibility const *possibility = &possibilities[possibility_index];

				match_assert(THIS_FILE, 247, possibility_index>=0 && possibility_index<possibility_count);

				region_permutation_indices[region_index] = (char)possibility->region_permutation_index;
				variant_permutation_indices[region_index] = (char)possibility->variant_permutation_index;
			}
		}
	}
}

bool model_set_state(long model_index, long variant_index, long specified_region_index, long model_state, char *region_permutation_indices, char *variant_permutation_indices)
{
	s_model_definition const *model = model_definition_get(model_index);
	bool set_state = false;
	long region_index;

	match_assert(THIS_FILE, 269, region_permutation_indices);
	match_assert(THIS_FILE, 270, variant_permutation_indices);
	match_assert(THIS_FILE, 271, model_state>=0 && model_state<k_number_of_model_states);

	for (region_index = 0; region_index < model->runtime_regions.count; region_index++)
	{
		if (specified_region_index == NONE || specified_region_index == region_index)
		{
			long variant_region_index = model_find_variant_region_by_region_index(model_index, variant_index, region_index);
			s_model_permutation_possibility possibilities[MAXIMUM_PERMUTATIONS_PER_MODEL_REGION];
			long possibility_count = 0;

			if (variant_region_index != NONE)
			{
				s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant const);
				s_model_variant_region const *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, variant_region_index, s_model_variant_region const);

				model_find_permutation_possibilities(variant_region, variant_permutation_indices[region_index], model_state, &possibility_count, NUMBEROF(possibilities), possibilities);
			}

			{
				long possibility_index = model_select_permutation_possibility(possibility_count, possibilities);

				if (possibility_index != NONE)
				{
					s_model_permutation_possibility const *possibility = &possibilities[possibility_index];

					match_assert(THIS_FILE, 300, possibility_index>=0 && possibility_index<possibility_count);

					region_permutation_indices[region_index] = (char)possibility->region_permutation_index;
					variant_permutation_indices[region_index] = (char)possibility->variant_permutation_index;
					set_state = true;
				}
			}
		}
	}

	return set_state;
}

void model_adjust_node_matrices_children_recursive(render_model_definition const *render_model, real_matrix4x3 const *adjustment_matrix, long root_node_index, real_matrix4x3 *node_matrices)
{
	render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, root_node_index, render_model_node const);
	long node_index = node->first_child_node_index;

	while (node_index != NONE)
	{
		render_model_node const *child_node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node const);

		matrix4x3_multiply(adjustment_matrix, &node_matrices[node_index], &node_matrices[node_index]);

		if (child_node->first_child_node_index != NONE)
		{
			model_adjust_node_matrices_children_recursive(render_model, adjustment_matrix, node_index, node_matrices);
		}

		node_index = child_node->next_sibling_node_index;
	}
}

void model_get_node_orientations(render_model_definition const *render_model, real_orientation *node_orientations)
{
	long node_index;

	match_assert(THIS_FILE, 347, render_model);
	match_assert(THIS_FILE, 348, node_orientations);

	for (node_index = 0; node_index < render_model->nodes.count; node_index++)
	{
		render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node const);

		node_orientations[node_index].rotation = node->default_rotation;
		node_orientations[node_index].translation = node->default_translation;
		node_orientations[node_index].scale = 1.0f;
	}
}

void model_get_node_matrices(render_model_definition const *render_model, real_matrix4x3 *node_matrices, real_point3d const *origin, real_vector3d const *forward, real_vector3d const *up)
{
	long node_stack[MAXIMUM_NODES_PER_MODEL];
	long read_index = 0;
	long write_index = 0;

	match_assert(THIS_FILE, 373, render_model);
	match_assert(THIS_FILE, 374, node_matrices);
	match_assert(THIS_FILE, 375, origin);
	match_assert(THIS_FILE, 376, forward);
	match_assert(THIS_FILE, 377, up);

	node_stack[write_index++] = MODEL_ROOT_NODE_INDEX;

	while (read_index != write_index)
	{
		long node_index = node_stack[read_index++];
		render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node const);
		real_matrix4x3 local_matrix;

		matrix4x3_from_point_and_quaternion(&local_matrix, &node->default_translation, &node->default_rotation);

		if (node_index == MODEL_ROOT_NODE_INDEX)
		{
			matrix4x3_from_point_and_vectors(&node_matrices[node_index], origin ? origin : global_origin3d, forward ? forward : global_forward3d, up ? up : global_up3d);
			matrix4x3_multiply(&node_matrices[node_index], &local_matrix, &node_matrices[node_index]);
		}
		else
		{
			match_assert(THIS_FILE, 398, node->parent_node_index!=NONE);

			matrix4x3_multiply(&node_matrices[node->parent_node_index], &local_matrix, &node_matrices[node_index]);
		}

		if (node->next_sibling_node_index != NONE)
		{
			match_assert(THIS_FILE, 405, write_index<NUMBEROF(node_stack));

			node_stack[write_index++] = node->next_sibling_node_index;
		}

		if (node->first_child_node_index != NONE)
		{
			match_assert(THIS_FILE, 411, write_index<NUMBEROF(node_stack));

			node_stack[write_index++] = node->first_child_node_index;
		}
	}
}

void model_node_matrices_from_orientations(render_model_definition const *render_model, real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *origin, real_vector3d const *forward, real_vector3d const *up)
{
	real_matrix4x3 root_matrix;

	match_assert(THIS_FILE, 429, render_model);
	match_assert(THIS_FILE, 430, node_matrices);
	match_assert(THIS_FILE, 431, node_orientations);
	match_assert(THIS_FILE, 432, origin);
	match_assert(THIS_FILE, 433, forward);
	match_assert(THIS_FILE, 434, up);

	matrix4x3_from_point_and_vectors(&root_matrix, origin, forward, up);

	if (render_model->nodes.count > 0)
	{
		long node_stack[MAXIMUM_NODES_PER_MODEL];
		long read_index = 0;
		long write_index = 0;

		node_stack[write_index++] = MODEL_ROOT_NODE_INDEX;

		while (read_index != write_index)
		{
			long node_index = node_stack[read_index++];
			render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node const);
			real_matrix4x3 const *parent_matrix = node_index == MODEL_ROOT_NODE_INDEX ? &root_matrix : &node_matrices[node->parent_node_index];
			real_matrix4x3 orientation_matrix;

			matrix4x3_from_orientation(&orientation_matrix, &node_orientations[node_index]);
			matrix4x3_multiply(parent_matrix, &orientation_matrix, &node_matrices[node_index]);

			if (node->next_sibling_node_index != NONE)
			{
				match_assert(THIS_FILE, 458, write_index<NUMBEROF(node_stack));

				node_stack[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				match_assert(THIS_FILE, 464, write_index<NUMBEROF(node_stack));

				node_stack[write_index++] = node->first_child_node_index;
			}
		}
	}
}

real_matrix4x3 const *model_get_default_inverse_matrix(render_model_definition const *render_model, long node_index)
{
	match_assert(THIS_FILE, 477, render_model);

	return &TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node const)->default_inverse_matrix;
}

long model_find_node(long model_index, char const *name)
{
	long node_index = NONE;

	match_assert(THIS_FILE, 488, name);

	if (model_index != NONE)
	{
		s_model_definition const *model_definition = model_definition_get(model_index);
		bool found = false;

		for (node_index = 0; node_index < model_definition->runtime_nodes.count; node_index++)
		{
			s_model_node const *node = TAG_BLOCK_GET_ELEMENT(&model_definition->runtime_nodes, node_index, s_model_node const);

			if (strcmp(string_id_get_string_const(node->name), name) == 0)
			{
				found = true;
				break;
			}
		}

		if (!found)
		{
			node_index = NONE;
		}
	}

	return node_index;
}

long model_find_node_from_list(long model_index, char const **names)
{
	long node_index = NONE;

	for (long name_index = 0; node_index == NONE && names[name_index] != NULL; name_index++)
	{
		char const *current_name = names[name_index];

		node_index = model_find_node(model_index, current_name);
	}

	return node_index;
}

static long model_find_variant_region_by_region_index(long model_index, long variant_index, long region_index)
{
	long variant_region_index = NONE;

	if (model_index != NONE && variant_index != NONE && region_index != NONE)
	{
		s_model_definition const *model = model_definition_get(model_index);
		s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant const);

		match_assert(THIS_FILE, 550, region_index>=0 && region_index<model->runtime_regions.count);

		variant_region_index = variant->runtime_variant_region_indices[region_index];
	}

	return variant_region_index;
}

static void model_find_permutation_possibilities(s_model_variant_region const *variant_region, long required_variant_permutation_index, long model_state, long *possibility_count, long maximum_possibility_count, s_model_permutation_possibility *possibilities)
{
	long variant_permutation_index;

	match_assert(THIS_FILE, 570, variant_region);
	match_assert(THIS_FILE, 571, possibility_count);
	match_assert(THIS_FILE, 572, *possibility_count <= maximum_possibility_count);
	match_assert(THIS_FILE, 573, possibilities);

	for (variant_permutation_index = 0; variant_permutation_index < variant_region->permutations.count; variant_permutation_index++)
	{
		if (required_variant_permutation_index == NONE || required_variant_permutation_index == variant_permutation_index)
		{
			s_model_variant_permutation const *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, variant_permutation_index, s_model_variant_permutation const);
			long region_permutation_index = NONE;

			if (model_state == _model_state_default)
			{
				region_permutation_index = variant_permutation->runtime_permutation_index;
			}
			else
			{
				long variant_state_index;

				for (variant_state_index = 0; variant_state_index < variant_permutation->states.count; variant_state_index++)
				{
					s_model_variant_state const *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, variant_state_index, s_model_variant_state const);

					if (variant_state->state == model_state && variant_state->runtime_permutation_index != NONE)
					{
						region_permutation_index = variant_state->runtime_permutation_index;
						break;
					}
				}
			}

			if (region_permutation_index != NONE && *possibility_count < maximum_possibility_count)
			{
				possibilities[*possibility_count].region_permutation_index = region_permutation_index;
				possibilities[*possibility_count].variant_permutation_index = variant_permutation_index;
				possibilities[*possibility_count].probability = variant_permutation->probability;
				(*possibility_count)++;
			}
		}
	}
}

static long model_select_permutation_possibility(long possibility_count, s_model_permutation_possibility const *possibilities)
{
	long possibility_index = NONE;

	match_assert(THIS_FILE, 633, possibility_count==0 || possibilities!=NULL);

	if (possibility_count == 0)
	{
		possibility_index = NONE;
	}
	else if (possibility_count == 1)
	{
		possibility_index = 0;
	}
	else if (possibility_count > 1)
	{
		real probability_sum = 0.0f;
		long i;

		for (i = 0; i < possibility_count; i++)
		{
			probability_sum += possibilities[i].probability;
		}

		real p = _real_random(get_global_random_seed_address(), THIS_FILE, 660) * probability_sum;
		real cumulative_probability = 0.0f;

		for (i = 0; i < possibility_count; i++)
		{
			cumulative_probability += possibilities[i].probability;

			if (p <= cumulative_probability || i == possibility_count - 1)
			{
				possibility_index = i;
				break;
			}
		}
	}

	return possibility_index;
}
