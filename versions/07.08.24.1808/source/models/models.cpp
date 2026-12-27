/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_definitions.h"
#ifndef TAG_BUILD
#include "cache/cache_files.h"
#endif
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\models\\models.cpp"

/* ---------- types */

struct s_model_permutation_possibility
{
	long region_permutation_index;
	long variant_permutation_index;
	long state;
	unsigned long state_property_flags;
	long looping_effect_definition_index;
	string_id looping_effect_marker_name;
	real probability;
};

/* ---------- prototypes */

static long model_find_variant_region_by_region_index(long model_index, long variant_index, long region_index);
static void model_find_permutation_possibilities(s_model_variant_region const *variant_region, long required_variant_permutation_index, long model_state, long state_property_flags, bool allow_random_selection, long *possibility_count, long maximum_possibility_count, s_model_permutation_possibility *possibilities);
static long model_select_permutation_possibility(long possibility_count, s_model_permutation_possibility const *possibilities);

/* ---------- code */

long model_find_variant_by_name(long model_index, string_id variant_name)
{
	long result = NONE;

	if (model_index != NONE)
	{
		s_model_definition const *model = model_definition_get(model_index);

		match_assert(THIS_FILE, 52, model);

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
				error(_error_category_objects, _error_silent, "### WARNING model '%s' unknown variant name '%s'", tag_get_name(model_index), string_id_get_string_const(variant_name));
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

		match_assert(THIS_FILE, 99, model);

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

		match_assert(THIS_FILE, 135, region);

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

void model_set_region_permutation_direct(long model_index, long region_index, long permutation_index, char *region_permutation_indices, object_region_information *region_information)
{
	match_assert(THIS_FILE, 160, region_information);
	match_assert(THIS_FILE, 161, region_index>=0 && region_index<MAXIMUM_REGIONS_PER_MODEL);
	match_assert(THIS_FILE, 162, permutation_index==NONE || (permutation_index>=0 && permutation_index<MAXIMUM_PERMUTATIONS_PER_MODEL_REGION));

	if (permutation_index != NONE)
	{
		s_model_definition const *model_definition = model_definition_get(model_index);
		s_model_region const *model_region = TAG_BLOCK_GET_ELEMENT(&model_definition->runtime_regions, region_index, s_model_region const);

		match_assert(THIS_FILE, 172, model_region && permutation_index < model_region->permutations.count);
	}

	region_permutation_indices[region_index] = (char)permutation_index;
	region_information[region_index].variant_permutation_index = NONE;
	region_information[region_index].region_state = _model_state_default;
	region_information[region_index].region_state_properties = 0;
	region_information[region_index].looping_effect_index = NONE;
}

void model_select_initial_permutation(long model_index, long variant_index, long region_count, char *region_permutation_indices, object_region_information *region_information, long disabled_regions)
{
	s_model_definition const *model = model_definition_get(model_index);
	long region_index;

	match_assert(THIS_FILE, 195, model);
	match_assert(THIS_FILE, 199, region_information);

	for (region_index = 0; region_index < model->runtime_regions.count; region_index++)
	{
		if (region_index >= region_count)
		{
			match_assert(THIS_FILE, 206, false);
			break;
		}

		region_permutation_indices[region_index] = NONE;
		region_information[region_index].variant_permutation_index = NONE;
		region_information[region_index].region_state = _model_state_default;
		region_information[region_index].region_state_properties = 0;
		region_information[region_index].looping_effect_index = NONE;
	}

	for (region_index = 0; region_index < model->runtime_regions.count; region_index++)
	{
		if (region_index >= region_count)
		{
			match_assert(THIS_FILE, 221, false);
			break;
		}

		s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region const);
		s_model_permutation_possibility possibilities[MAXIMUM_PERMUTATIONS_PER_MODEL_REGION];
		long possibility_count = 0;

		if (variant_index != NONE)
		{
			s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant const);
			long variant_region_index = model_find_variant_region_by_region_index(model_index, variant_index, region_index);

			if (variant_region_index != NONE)
			{
				s_model_variant_region const *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, variant_region_index, s_model_variant_region const);

				model_find_permutation_possibilities(variant_region, NONE, _model_state_default, 0, true, &possibility_count, NUMBEROF(possibilities), possibilities);
			}
		}

		if (possibility_count == 0)
		{
			long permutation_index;

			for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation const);

				if (!TEST_BIT(permutation->flags, _model_permutation_cannot_be_chosen_randomly_bit))
				{
					match_assert(THIS_FILE, 255, possibility_count<NUMBEROF(possibilities));

					possibilities[possibility_count].region_permutation_index = permutation_index;
					possibilities[possibility_count].variant_permutation_index = NONE;
					possibilities[possibility_count].state = _model_state_default;
					possibilities[possibility_count].state_property_flags = 0;
					possibilities[possibility_count].looping_effect_definition_index = NONE;
					possibilities[possibility_count].looping_effect_marker_name = _string_id_empty_string;
					possibilities[possibility_count].probability = 1.0f;
					possibility_count++;
				}
			}

			if (possibility_count == 0 && region->permutations.count > 0)
			{
				match_assert(THIS_FILE, 270, possibility_count<NUMBEROF(possibilities));

				possibilities[possibility_count].region_permutation_index = 0;
				possibilities[possibility_count].variant_permutation_index = NONE;
				possibilities[possibility_count].state = _model_state_default;
				possibilities[possibility_count].state_property_flags = 0;
				possibilities[possibility_count].looping_effect_definition_index = NONE;
				possibilities[possibility_count].looping_effect_marker_name = _string_id_empty_string;
				possibilities[possibility_count].probability = 1.0f;
				possibility_count++;
			}
		}

		if (!TEST_BIT(disabled_regions, region_index))
		{
			long possibility_index = model_select_permutation_possibility(possibility_count, possibilities);

			if (possibility_index != NONE)
			{
				s_model_permutation_possibility const *possibility = &possibilities[possibility_index];

				match_assert(THIS_FILE, 291, possibility_index>=0 && possibility_index<possibility_count);

				region_permutation_indices[region_index] = (char)possibility->region_permutation_index;

				match_assert(THIS_FILE, 294, region_permutation_indices[region_index]==NONE || (region_permutation_indices[region_index]>=0 && region_permutation_indices[region_index]<region->permutations.count));

				region_information[region_index].variant_permutation_index = (char)possibility->variant_permutation_index;
				region_information[region_index].region_state_properties = (byte)possibility->state_property_flags;
				region_information[region_index].region_state = (char)possibility->state;
			}
		}
	}
}

bool model_set_state_or_property_per_region(long object_index, long model_index, long variant_index, long specified_region_index, long model_state, bool force_new_state, long property_flag_index, short region_property_flag_value_bit_vector, long region_count, char *region_permutation_indices, object_region_information *region_information)
{
	s_model_definition const *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 320, model);

	bool set_state = false;

	match_assert(THIS_FILE, 325, region_information);
	match_assert(THIS_FILE, 326, model_state==NONE || (model_state>=0 && model_state<k_number_of_model_states));

	for (long region_index = 0; region_index < model->runtime_regions.count; region_index++)
	{
		if (region_index >= region_count)
		{
			match_assert(THIS_FILE, 332, false);
			break;
		}

		s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region const);
		long desired_state = model_state == NONE ? region_information[region_index].region_state : model_state;
		long desired_state_flags = region_information[region_index].region_state_properties;

		if (property_flag_index != NONE)
		{
			match_assert(THIS_FILE, 345, property_flag_index>=0 && property_flag_index<k_number_of_model_state_property_flags);
			match_assert(THIS_FILE, 346, region_index<MAXIMUM_REGIONS_PER_MODEL);

			SET_BIT(desired_state_flags, property_flag_index, TEST_BIT(region_property_flag_value_bit_vector, region_index));
		}

		if ((desired_state >= region_information[region_index].region_state || force_new_state) &&
			(specified_region_index == NONE || specified_region_index == region_index))
		{
			long variant_region_index = model_find_variant_region_by_region_index(model_index, variant_index, region_index);
			s_model_permutation_possibility possibilities[MAXIMUM_PERMUTATIONS_PER_MODEL_REGION];
			long possibility_count = 0;

			if (variant_region_index != NONE)
			{
				s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant const);
				s_model_variant_region const *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, variant_region_index, s_model_variant_region const);

				model_find_permutation_possibilities(variant_region, region_information[region_index].variant_permutation_index, desired_state, desired_state_flags, false, &possibility_count, NUMBEROF(possibilities), possibilities);
			}

			if (possibility_count > 0)
			{
				long possibility_index = model_select_permutation_possibility(possibility_count, possibilities);

				if (possibility_index != NONE)
				{
					s_model_permutation_possibility const *possibility = &possibilities[possibility_index];

					match_assert(THIS_FILE, 377, possibility_index>=0 && possibility_index<possibility_count);

					region_permutation_indices[region_index] = (char)possibility->region_permutation_index;

					match_assert(THIS_FILE, 380, region_permutation_indices[region_index]==NONE || (region_permutation_indices[region_index]>=0 && region_permutation_indices[region_index]<region->permutations.count));

					region_information[region_index].variant_permutation_index = (char)possibility->variant_permutation_index;

					if (region_information[region_index].region_state != possibility->state)
					{
						if (region_information[region_index].looping_effect_index != NONE)
						{
							effect_stop(region_information[region_index].looping_effect_index, true);
						}

						if (possibility->looping_effect_definition_index != NONE)
						{
							s_effect_creation_data creation_data;

							effect_creation_data_initialize(&creation_data);
							creation_data.definition_index = possibility->looping_effect_definition_index;
							creation_data.object_index = object_index;
							creation_data.input_marker_name = possibility->looping_effect_marker_name;
							creation_data.scale_a_function_reference = _string_id_one;
							creation_data.scale_b_function_reference = _string_id_one;
							creation_data.flags.clear();
							creation_data.flags.set(_effect_creation_create_attached_bit, true);
							creation_data.flags.set(_effect_creation_create_looping_bit, true);

							region_information[region_index].looping_effect_index = effect_new_from_creation_data(&creation_data);
						}
					}

					region_information[region_index].region_state = (char)possibility->state;
					region_information[region_index].region_state_properties = (byte)possibility->state_property_flags;
					set_state = true;
				}
			}
		}
	}

	return set_state;
}

long model_find_region_by_physics_region_index(long model_index, long physics_model_region_index)
{
	s_model_definition const *model = model_definition_get(model_index);

	match_assert(THIS_FILE, 427, model);

	long region_count = model->runtime_regions.count;
	long found_region_index = NONE;
	long region_index;

	for (region_index = 0; region_index < region_count; region_index++)
	{
		s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region const);

		if (region->physics_region_index == physics_model_region_index)
		{
			found_region_index = region_index;
			break;
		}
	}

	return found_region_index;
}

void model_adjust_node_matrices_children_recursive(render_model_definition const *render_model, real_matrix4x3 const *adjustment_matrix, long root_node_index, long node_matrices_count, real_matrix4x3 *node_matrices)
{
	render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, root_node_index, render_model_node const);

	match_assert(THIS_FILE, 457, node);

	long node_index = node->first_child_node_index;

	while (node_index >= 0 && node_index < render_model->nodes.count && node_index < node_matrices_count)
	{
		render_model_node const *child_node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node const);

		matrix4x3_multiply(adjustment_matrix, &node_matrices[node_index], &node_matrices[node_index]);

		if (child_node->first_child_node_index != NONE)
		{
			model_adjust_node_matrices_children_recursive(render_model, adjustment_matrix, node_index, node_matrices_count, node_matrices);
		}

		node_index = child_node->next_sibling_node_index;
	}
}

void model_get_node_orientations(render_model_definition const *render_model, long node_orientation_count, real_orientation *node_orientations)
{
	static profile_section profile_section_model_get_node_orientations = { "model_get_node_orientations", NONE, true };
	c_profile_section_scoped profile_scope_model_get_node_orientations(&profile_section_model_get_node_orientations);
	long node_index;

	match_assert(THIS_FILE, 489, render_model);
	match_assert(THIS_FILE, 490, node_orientations);
	match_assert(THIS_FILE, 491, node_orientation_count>=render_model->nodes.count);

	for (node_index = 0; node_index < render_model->nodes.count; node_index++)
	{
		render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node const);

		node_orientations[node_index].rotation = node->default_rotation;
		node_orientations[node_index].translation = node->default_translation;
		node_orientations[node_index].scale = 1.0f;
	}
}

void model_node_matrices_from_orientations(render_model_definition const *render_model, long node_matrices_count, real_matrix4x3 *node_matrices, long node_orientations_count, real_orientation const *node_orientations, real_point3d const *origin, real_vector3d const *forward, real_vector3d const *up)
{
	real_matrix4x3 root_matrix;

	match_assert(THIS_FILE, 517, render_model);
	match_assert(THIS_FILE, 518, node_matrices);
	match_assert(THIS_FILE, 519, node_orientations);
	match_assert(THIS_FILE, 520, origin);
	match_assert(THIS_FILE, 521, forward);
	match_assert(THIS_FILE, 522, up);
	match_assert(THIS_FILE, 524, node_matrices_count==render_model->nodes.count);
	match_assert(THIS_FILE, 525, node_orientations_count==render_model->nodes.count);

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
				match_assert(THIS_FILE, 549, write_index<NUMBEROF(node_stack));

				node_stack[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				match_assert(THIS_FILE, 555, write_index<NUMBEROF(node_stack));

				node_stack[write_index++] = node->first_child_node_index;
			}
		}
	}
}

real_matrix4x3 const *model_get_default_inverse_matrix(render_model_definition const *render_model, long node_index)
{
	match_assert(THIS_FILE, 568, render_model);

	return &TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node const)->default_inverse_matrix;
}

long model_find_node(long model_index, string_id name)
{
	long result = NONE;

	if (model_index != NONE)
	{
		s_model_definition const *model_definition = model_definition_get(model_index);

		match_assert(THIS_FILE, 582, model_definition);

		for (long node_index = 0; node_index < model_definition->runtime_nodes.count; node_index++)
		{
			s_model_node const *node = TAG_BLOCK_GET_ELEMENT(&model_definition->runtime_nodes, node_index, s_model_node const);

			if (node->name == name)
			{
				result = node_index;
				break;
			}
		}
	}

	return result;
}

long model_find_node(long model_index, char const *name)
{
	match_assert(THIS_FILE, 604, name);

	return model_find_node(model_index, string_id_exists(name));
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

		match_assert(THIS_FILE, 644, region_index>=0 && region_index<model->runtime_regions.count);
		match_assert(THIS_FILE, 646, variant);

		variant_region_index = variant->runtime_variant_region_indices[region_index];
	}

	return variant_region_index;
}

/* Asks for the state without its properties when no permutation has them. */
static void model_find_permutation_possibilities(s_model_variant_region const *variant_region, long required_variant_permutation_index, long model_state, long state_property_flags, bool allow_random_selection, long *possibility_count, long maximum_possibility_count, s_model_permutation_possibility *possibilities)
{
	long variant_permutation_index;
	long tries = 1;

	match_assert(THIS_FILE, 669, variant_region);
	match_assert(THIS_FILE, 670, possibility_count);
	match_assert(THIS_FILE, 671, *possibility_count < maximum_possibility_count);
	match_assert(THIS_FILE, 672, possibilities);

	while (tries--)
	{
		for (variant_permutation_index = 0; variant_permutation_index < variant_region->permutations.count; variant_permutation_index++)
		{
			if (required_variant_permutation_index == NONE || required_variant_permutation_index == variant_permutation_index)
			{
				s_model_variant_permutation const *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, variant_permutation_index, s_model_variant_permutation const);
				bool found_possibility = false;
				long region_permutation_index = NONE;
				long looping_effect_definition_index = NONE;
				string_id looping_effect_marker_name = _string_id_empty_string;
				long local_model_state = model_state;
				byte local_state_property_flags = (byte)state_property_flags;

				if (allow_random_selection && variant_permutation->states.count > 0)
				{
					real random_result = _real_random(get_random_seed_address(), "random permutation selection", THIS_FILE, 693);
					real accumulation = 0.0f;
					long variant_state_index;

					for (variant_state_index = 0; variant_state_index < variant_permutation->states.count; variant_state_index++)
					{
						s_model_variant_state const *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, variant_state_index, s_model_variant_state const);

						if (variant_state->initial_probability + accumulation > random_result)
						{
							region_permutation_index = variant_state->runtime_permutation_index;
							looping_effect_definition_index = variant_state->looping_effect.index;
							looping_effect_marker_name = variant_state->looping_effect_marker_name;
							local_model_state = variant_state->state;
							local_state_property_flags = variant_state->state_property_flags;
							found_possibility = true;
							break;
						}
						else
						{
							accumulation += variant_state->initial_probability;
						}
					}

					if (!found_possibility)
					{
						region_permutation_index = variant_permutation->runtime_permutation_index;
						found_possibility = true;
					}
				}
				else if (model_state == _model_state_default && state_property_flags == 0)
				{
					region_permutation_index = variant_permutation->runtime_permutation_index;
					found_possibility = true;
				}
				else
				{
					for (long variant_state_index = 0; variant_state_index < variant_permutation->states.count; variant_state_index++)
					{
						s_model_variant_state const *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, variant_state_index, s_model_variant_state const);

						if (variant_state->state == model_state && variant_state->state_property_flags == state_property_flags)
						{
							region_permutation_index = variant_state->runtime_permutation_index;
							looping_effect_definition_index = variant_state->looping_effect.index;
							looping_effect_marker_name = variant_state->looping_effect_marker_name;
							found_possibility = true;
							break;
						}
					}
				}

				if (found_possibility && *possibility_count < maximum_possibility_count)
				{
					possibilities[*possibility_count].region_permutation_index = region_permutation_index;
					possibilities[*possibility_count].variant_permutation_index = variant_permutation_index;
					possibilities[*possibility_count].state = local_model_state;
					possibilities[*possibility_count].state_property_flags = local_state_property_flags;
					possibilities[*possibility_count].looping_effect_definition_index = looping_effect_definition_index;
					possibilities[*possibility_count].looping_effect_marker_name = looping_effect_marker_name;
					possibilities[*possibility_count].probability = variant_permutation->probability;
					(*possibility_count)++;
				}
			}
		}

		if (*possibility_count == 0 && state_property_flags != 0)
		{
			tries++;
			state_property_flags = 0;
		}
	}
}

static long model_select_permutation_possibility(long possibility_count, s_model_permutation_possibility const *possibilities)
{
	long possibility_index = NONE;

	match_assert(THIS_FILE, 792, possibility_count==0 || possibilities!=NULL);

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
		real cumulative_probability;
		real p;
		long i;

		for (i = 0; i < possibility_count; i++)
		{
			probability_sum = (probability_sum + possibilities[i].probability);
		}

		p = _real_random(get_random_seed_address(), "model-permutation", THIS_FILE, 819) * probability_sum;
		cumulative_probability = 0.0f;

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

bool model_has_animation(long model_index)
{
	bool has_animation;
	s_model_definition const *model_definition = model_definition_get(model_index);

	match_assert(THIS_FILE, 843, model_definition);

	has_animation = model_definition->animation_graph.index != NONE;

	return has_animation;
}

render_model_definition *model_get_render_model(long model_index)
{
	s_model_definition const *model_definition = model_definition_get(model_index);

	match_assert(THIS_FILE, 853, model_definition);

	render_model_definition *render_model = render_model_definition_get(model_definition->render_model.index);

	return render_model;
}

long model_get_animation_graph_index(long model_index)
{
	s_model_definition const *model_definition = model_definition_get(model_index);

	match_assert(THIS_FILE, 863, model_definition);

	return model_definition->animation_graph.index;
}
