#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_engine.h"
#include "items/items.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "networking/network_event.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_world.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_objects.cpp"

enum
{
	k_object_constraint_count = 16,
	k_maximum_number_of_model_states = 12
};

/* ---------- globals */

static long const k_object_region_state_size_bits = 3;
static long const k_object_constraint_count_bit_count = 5;
static real const k_object_translational_velocity_magnitude_maximum = 350.0f;
static real const k_object_translational_velocity_magnitude_minimum = 0.03f;
static real const k_object_angular_velocity_magnitude_maximum = 30.0f;
static real const k_object_angular_velocity_magnitude_minimum = 0.03f;
static real const k_object_body_vitality_maximum = 1.0f;
static real const k_object_body_vitality_minimum = -1.0f;
static real const k_object_shield_vitality_maximum = 3.0f;
static real const k_object_shield_vitality_minimum = 0.0f;
static real const k_object_scale_maximum = 10.0f;

/* ---------- public code */

bool c_simulation_object_entity_definition::object_setup_placement_data(s_simulation_object_creation_data const *object_creation_data, s_simulation_object_state_data const *object_state_data, unsigned long *initial_update_mask, object_placement_data *placement_data)
{
	bool setup_placement = false;

	match_assert(THIS_FILE, 622, object_creation_data);
	match_assert(THIS_FILE, 623, placement_data);

	if (object_creation_data->scenario_datum_index != NONE)
	{
		/* scenario objects are placed from their scenario datum */
	}
	else
	{
		object_placement_data_new(placement_data, object_creation_data->object_definition_index, NONE, NULL);
		SET_BIT(placement_data->flags, _new_object_exact_placement_bit, true);
		SET_BIT(placement_data->flags, _new_object_disable_automatic_deletion_bit, true);
		placement_data->emblem_info = object_creation_data->emblem_info;

		if (TEST_BIT(*initial_update_mask, _simulation_object_update_position_bit))
		{
			placement_data->position = object_state_data->position;
			SET_BIT(*initial_update_mask, _simulation_object_update_position_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_forward_and_up_bit))
		{
			placement_data->forward = object_state_data->forward;
			placement_data->up = object_state_data->up;
			SET_BIT(*initial_update_mask, _simulation_object_update_forward_and_up_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_scale_bit))
		{
			placement_data->scale = object_state_data->scale;
			SET_BIT(*initial_update_mask, _simulation_object_update_scale_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_translational_velocity_bit))
		{
			placement_data->translational_velocity = object_state_data->translational_velocity;
			SET_BIT(*initial_update_mask, _simulation_object_update_translational_velocity_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_angular_velocity_bit))
		{
			placement_data->angular_velocity = object_state_data->angular_velocity;
			SET_BIT(*initial_update_mask, _simulation_object_update_angular_velocity_bit, false);
		}

		setup_placement = true;
	}

	return setup_placement;
}

void c_simulation_object_entity_definition::object_calculate_update_requirements(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *out_minimum_required_bits)
{
	long minimum_required_bits = LONG_MAX;
	unsigned long update_mask = update_data->update_mask;

	if (TEST_BIT(update_mask, _simulation_object_update_position_bit))
	{
		long required_bits = 58;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_forward_and_up_bit))
	{
		long required_bits = 31;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_scale_bit))
	{
		long required_bits = 17;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_translational_velocity_bit) || TEST_BIT(update_mask, _simulation_object_update_angular_velocity_bit))
	{
		long required_bits = 33;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_body_vitality_bit))
	{
		long required_bits = 19;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_shield_vitality_bit))
	{
		long required_bits = 19;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_dead_bit))
	{
		long required_bits = 11;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_region_state_bit))
	{
		long required_bits = 14;
		required_bits += k_object_region_state_size_bits * MAXIMUM_REGIONS_PER_MODEL;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_constraints_bit))
	{
		long required_bits = 15;
		required_bits += 2 * k_object_constraint_count;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (minimum_required_bits == LONG_MAX)
	{
		minimum_required_bits = 0;
	}

	*out_minimum_required_bits = minimum_required_bits;
}

long c_simulation_object_entity_definition::object_create_object_by_scenario_datum_index(s_simulation_object_creation_data const *object_creation_data)
{
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_creation_data->object_definition_index);

	match_assert(THIS_FILE, 1775, object_definition);

	e_object_type object_type = (e_object_type)object_definition->object.type;
	object_type_definition *definition = object_type_definition_get(object_type);
	long object_index = NONE;

	if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
	{
		scenario *scenario = global_scenario_get();
		long scenario_datum_element_size = 0;
		tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
		if (PIN(object_creation_data->scenario_datum_index, 0, scenario_datums->count - 1) != object_creation_data->scenario_datum_index)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: invalid scenario datum index [0x%08X] , object creation failed for '%s'", object_creation_data->scenario_datum_index, tag_name_strip_path(tag_get_name(object_creation_data->object_definition_index))));
		}
		else
		{
			s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, object_creation_data->scenario_datum_index, scenario_datum_element_size);
			long old_object_index = scenario_object->object.object_identifier.find_object_index();
			if (old_object_index != NONE)
			{
				simulation_action_object_detach_from_entity_and_delete(old_object_index);
			}

			tag_block *palette = scenario_get_object_type_scenario_palette(scenario, object_type);
			if (scenario_object->header.palette_entry_index == NONE || PIN(scenario_object->header.palette_entry_index, 0, palette->count - 1) != scenario_object->header.palette_entry_index)
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:objects: attempted to create an object by scenario datum index [0x%08X] with an out of range palette entry index [0x%08X] (%s)", object_creation_data->scenario_datum_index, scenario_object->header.palette_entry_index, tag_name_strip_path(tag_get_name(object_creation_data->object_definition_index))));
			}
			else
			{
				scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);
				if (palette_entry->reference.index != object_creation_data->object_definition_index)
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:objects: attempted to create an object by scenario datum index [0x%08X] that had a palette reference mismatch [0x%08X]->[0x%08X] (%s)", object_creation_data->scenario_datum_index, palette_entry->reference.index, object_creation_data->object_definition_index, tag_name_strip_path(tag_get_name(object_creation_data->object_definition_index))));
				}
				else
				{
					object_index = object_new_from_scenario_bypass_simulation_object_placement_test(object_type, object_creation_data->scenario_datum_index, scenario_object, palette);
				}
			}
		}
	}

	return object_index;
}

long c_simulation_object_entity_definition::object_creation_required_bits()
{
	long required_bits = 97;
	required_bits += simulation_definition_index_bits();
	return required_bits;
}

bool c_simulation_object_entity_definition::object_creation_compare(s_simulation_object_creation_data *object_creation_data_a, s_simulation_object_creation_data *object_creation_data_b)
{
	return true;
}

bool c_simulation_object_entity_definition::object_state_compare(s_simulation_object_state_data *object_state_data_a, s_simulation_object_state_data *object_state_data_b)
{
	bool result = true;

	result = result && simulation_compare_quantized_positions(&object_state_data_a->position, &object_state_data_b->position, 16);
	object_state_data_a->position = object_state_data_b->position = *global_origin3d;

	result = result && c_bitstream::compare_axes(&object_state_data_a->forward, &object_state_data_a->up, &object_state_data_b->forward, &object_state_data_b->up);
	object_state_data_a->forward = object_state_data_b->forward = *global_zero_vector3d;
	object_state_data_a->up = object_state_data_b->up = *global_zero_vector3d;

	result = result && c_bitstream::compare_quantized_reals(object_state_data_a->scale, object_state_data_b->scale, 0.0f, k_object_scale_maximum, 7, false, false);
	object_state_data_a->scale = object_state_data_b->scale = 0.0f;

	result = result && c_bitstream::compare_vectors(&object_state_data_a->translational_velocity, &object_state_data_b->translational_velocity, k_object_translational_velocity_magnitude_minimum, k_object_translational_velocity_magnitude_maximum, 10);
	object_state_data_a->translational_velocity = object_state_data_b->translational_velocity = *global_zero_vector3d;

	result = result && c_bitstream::compare_vectors(&object_state_data_a->angular_velocity, &object_state_data_b->angular_velocity, k_object_angular_velocity_magnitude_minimum, k_object_angular_velocity_magnitude_maximum, 8);
	object_state_data_a->angular_velocity = object_state_data_b->angular_velocity = *global_zero_vector3d;

	result = result && c_bitstream::compare_quantized_reals(object_state_data_a->body_vitality, object_state_data_b->body_vitality, k_object_body_vitality_minimum, k_object_body_vitality_maximum, 8, true, false);
	object_state_data_a->body_vitality = object_state_data_b->body_vitality = 0.0f;

	result = result && c_bitstream::compare_quantized_reals(object_state_data_a->shield_vitality, object_state_data_b->shield_vitality, k_object_shield_vitality_minimum, k_object_shield_vitality_maximum, 8, true, false);
	object_state_data_a->shield_vitality = object_state_data_b->shield_vitality = 0.0f;

	memset(&object_state_data_a->interpolation_data, 0, sizeof(object_state_data_a->interpolation_data));
	memset(&object_state_data_b->interpolation_data, 0, sizeof(object_state_data_b->interpolation_data));

	return result;
}
