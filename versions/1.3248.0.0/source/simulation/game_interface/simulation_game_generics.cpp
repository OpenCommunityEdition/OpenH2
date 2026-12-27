#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/bitstream.h"
#include "models/model_definitions.h"
#include "networking/network_utilities.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_generics.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_generics.cpp"

/* ---------- types */

struct s_simulation_generic_creation_data
{
	s_simulation_object_creation_data object_creation;
	string_id variant_name;
};

struct s_simulation_generic_state_data
{
	s_simulation_object_state_data object_state;
};

/* ---------- globals */

c_simulation_generic_entity_definition g_simulation_generic_entity_definition;

/* ---------- public code */

long c_simulation_generic_entity_definition::state_data_size()
{
	return sizeof(s_simulation_generic_state_data);
}

bool c_simulation_generic_entity_definition::object_required_to_join_game(
	long generic_index)
{
	object_datum *object = object_get(generic_index);
	bool required = false;

	if (object->object.object_identifier.get_source() != _object_source_dynamic)
	{
		required = true;
	}
	else if (TEST_BIT(_object_mask_vehicle, object->object.object_identifier.get_type()) && !object->object.damage_flags.test(_object_dead_bit))
	{
		required = true;
	}

	return required;
}

unsigned long c_simulation_generic_entity_definition::handle_object_update(
	long generic_index,
	unsigned long update_mask,
	long state_data_size,
	void *state_data)
{
	s_simulation_generic_state_data *generic_state_data = (s_simulation_generic_state_data *)state_data;
	unsigned long valid_update_mask = 0;

	match_assert(THIS_FILE, 177, (update_mask & ~MASK(k_simulation_generic_update_flag_count))==0);
	match_assert(THIS_FILE, 178, state_data_size==sizeof(struct s_simulation_generic_state_data));
	match_assert(THIS_FILE, 179, state_data);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	valid_update_mask |= object_handle_update(generic_index, object_update_mask, &generic_state_data->object_state);

	return valid_update_mask;
}

void c_simulation_generic_entity_definition::apply_object_update(
	long generic_index,
	unsigned long update_mask,
	long state_data_size,
	void const *state_data)
{
	s_simulation_generic_state_data const *generic_state_data = (s_simulation_generic_state_data const *)state_data;

	match_assert(THIS_FILE, 263, update_mask!=0);
	match_assert(THIS_FILE, 264, (update_mask & ~MASK(k_simulation_generic_update_flag_count))==0);
	match_assert(THIS_FILE, 265, state_data_size==sizeof(struct s_simulation_generic_state_data));
	match_assert(THIS_FILE, 266, state_data);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	if (object_update_mask != 0)
	{
		object_apply_update(generic_index, object_update_mask, &generic_state_data->object_state);
	}
}

bool c_simulation_generic_entity_definition::get_object_interpolation_data(
	long state_data_size,
	void const *state_data,
	s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_generic_state_data const *generic_state_data = (s_simulation_generic_state_data const *)state_data;

	match_assert(THIS_FILE, 298, state_data_size==sizeof(struct s_simulation_generic_state_data));
	match_assert(THIS_FILE, 299, object_interpolation_data_out);

	*object_interpolation_data_out = generic_state_data->object_state.interpolation_data;

	return true;
}

void c_simulation_generic_entity_definition::set_object_interpolation_data(
	long state_data_size,
	void *state_data,
	s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_generic_state_data *generic_state_data = (s_simulation_generic_state_data *)state_data;

	match_assert(THIS_FILE, 313, state_data_size==sizeof(struct s_simulation_generic_state_data));
	match_assert(THIS_FILE, 314, object_interpolation_data);

	generic_state_data->object_state.interpolation_data = *object_interpolation_data;
}

void c_simulation_generic_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 333, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits() + SIZEOF_BITS(string_id);
}

void c_simulation_generic_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 374, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "generic creation: relevance=%5.3f", relevance);
}

void c_simulation_generic_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	char object_description[1024];
	real relevance = 0.0f;
	long update_period = 0;

	match_assert(THIS_FILE, 511, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "generic update:%srelevance=%5.3f: period=%d", object_description, relevance, update_period);
}

bool c_simulation_generic_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_simulation_generic_state_data *generic_state_data_a = (s_simulation_generic_state_data *)state_data_a;
	s_simulation_generic_state_data *generic_state_data_b = (s_simulation_generic_state_data *)state_data_b;

	match_assert(THIS_FILE, 625, state_data_size==sizeof(struct s_simulation_generic_state_data));

	bool result = object_state_compare(&generic_state_data_a->object_state, &generic_state_data_b->object_state);

	return result;
}

char const *c_simulation_generic_entity_definition::entity_type_name()
{
	return "generic";
}

long c_simulation_generic_entity_definition::update_flag_count()
{
	return k_simulation_generic_update_flag_count;
}

unsigned long c_simulation_generic_entity_definition::initial_update_mask()
{
	return FLAG(_simulation_object_update_dead_bit) |
		FLAG(_simulation_object_update_position_bit) |
		FLAG(_simulation_object_update_forward_and_up_bit) |
		FLAG(_simulation_object_update_scale_bit) |
		FLAG(_simulation_object_update_translational_velocity_bit) |
		FLAG(_simulation_object_update_angular_velocity_bit);
}

bool c_simulation_generic_entity_definition::handle_delete_object(
	long generic_index)
{
	return false;
}

bool c_simulation_generic_entity_definition::promote_object_to_authority(
	long generic_index)
{
	return true;
}

bool c_simulation_generic_entity_definition::ensure_object_position_update_quantization_inside_bsp()
{
	return false;
}

bool c_simulation_generic_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_generic_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *minimum_required_bits)
{
	object_calculate_update_requirements(entity, update_data, minimum_required_bits);
}

void c_simulation_generic_entity_definition::rotate_entity_indices(
	s_simulation_entity const *entity)
{
	object_rotate_entity_index(entity);
}

long c_simulation_generic_entity_definition::entity_type()
{
	return _simulation_entity_type_generic;
}

long c_simulation_generic_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_generic_creation_data);
}

long c_simulation_generic_entity_definition::create_object(
	long creation_data_size,
	void const *creation_data,
	unsigned long *initial_update_mask,
	long initial_state_data_size,
	void const *initial_state_data)
{
	s_simulation_generic_creation_data const *generic_creation_data = (s_simulation_generic_creation_data const *)creation_data;
	s_simulation_generic_state_data const *generic_state_data = (s_simulation_generic_state_data const *)initial_state_data;
	object_placement_data placement_data;

	match_assert(THIS_FILE, 226, creation_data_size==sizeof(struct s_simulation_generic_creation_data));
	match_assert(THIS_FILE, 227, initial_state_data_size==sizeof(struct s_simulation_generic_state_data));
	match_assert(THIS_FILE, 228, creation_data);
	match_assert(THIS_FILE, 229, initial_state_data);

	object_setup_placement_data(&generic_creation_data->object_creation, &generic_state_data->object_state, initial_update_mask, &placement_data);
	placement_data.variant_name = generic_creation_data->variant_name;

	long generic_index = object_create_object(&generic_creation_data->object_creation, &generic_state_data->object_state, initial_update_mask, &placement_data);
	if (generic_index != NONE)
	{
		object_set_at_rest(generic_index, true);
	}

	return generic_index;
}
