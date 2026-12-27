/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/bitstream.h"
#include "models/model_definitions.h"
#include "networking/network_utilities.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_vehicles.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\game_interface\\simulation_game_vehicles.cpp"

/* ---------- types */

struct s_simulation_vehicle_creation_data
{
	s_simulation_object_creation_data object_creation;
	string_id variant_name;
};

struct s_simulation_vehicle_state_data
{
	s_simulation_object_state_data object_state;
};

/* ---------- globals */

c_simulation_vehicle_entity_definition g_simulation_vehicle_entity_definition;

/* ---------- public code */

long c_simulation_vehicle_entity_definition::entity_type()
{
	return _simulation_entity_type_vehicle;
}

char const *c_simulation_vehicle_entity_definition::entity_type_name()
{
	return "vehicle";
}

long c_simulation_vehicle_entity_definition::state_data_size()
{
	return sizeof(s_simulation_vehicle_state_data);
}

long c_simulation_vehicle_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_vehicle_creation_data);
}

long c_simulation_vehicle_entity_definition::update_flag_count()
{
	return k_simulation_vehicle_update_flag_count;
}

unsigned long c_simulation_vehicle_entity_definition::initial_update_mask()
{
	return FLAG(_simulation_object_update_dead_bit) |
		FLAG(_simulation_object_update_position_bit) |
		FLAG(_simulation_object_update_forward_and_up_bit) |
		FLAG(_simulation_object_update_scale_bit) |
		FLAG(_simulation_object_update_translational_velocity_bit) |
		FLAG(_simulation_object_update_angular_velocity_bit);
}

bool c_simulation_vehicle_entity_definition::object_required_to_join_game(long vehicle_index)
{
	object_datum *object = object_get(vehicle_index);
	bool required = false;

	if (object->object.object_identifier.get_source() != _object_source_dynamic)
	{
		required = true;
	}
	else if (!object->object.damage_flags.test(_object_dead_bit))
	{
		required = true;
	}

	return required;
}

void c_simulation_vehicle_entity_definition::build_object_creation_data(
	long vehicle_index,
	long creation_data_size,
	void *creation_data)
{
	s_simulation_vehicle_creation_data *vehicle_creation_data = (s_simulation_vehicle_creation_data *)creation_data;
	object_datum *object = object_get(vehicle_index);
	object_definition *vehicle_definition;

	match_assert(THIS_FILE, 111, creation_data_size==sizeof(struct s_simulation_vehicle_creation_data));
	match_assert(THIS_FILE, 112, creation_data);

	csmemset(vehicle_creation_data, 0, sizeof(s_simulation_vehicle_creation_data));
	object_build_creation_data(vehicle_index, &vehicle_creation_data->object_creation);

	vehicle_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	if (object->object.model_variant_index != NONE && vehicle_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, vehicle_definition->object.model.index);
		s_model_variant *model_variant = TAG_BLOCK_GET_ELEMENT(&model_definition->variants, object->object.model_variant_index, s_model_variant);

		vehicle_creation_data->variant_name = model_variant->name;
	}
	else
	{
		vehicle_creation_data->variant_name = _string_id_empty_string;
	}
}

bool c_simulation_vehicle_entity_definition::build_baseline_state_data(
	long creation_data_size,
	void const *creation_data,
	long baseline_state_data_size,
	void *baseline_state_data)
{
	s_simulation_vehicle_creation_data const *vehicle_creation_data = (s_simulation_vehicle_creation_data const *)creation_data;
	s_simulation_vehicle_state_data *vehicle_baseline_state_data = (s_simulation_vehicle_state_data *)baseline_state_data;
	bool baseline_valid = false;

	match_assert(THIS_FILE, 151, creation_data_size==sizeof(struct s_simulation_vehicle_creation_data));
	match_assert(THIS_FILE, 152, baseline_state_data_size==sizeof(struct s_simulation_vehicle_state_data));
	match_assert(THIS_FILE, 153, creation_data);
	match_assert(THIS_FILE, 154, baseline_state_data);

	csmemset(vehicle_baseline_state_data, 0, sizeof(s_simulation_vehicle_state_data));
	if (object_build_baseline_state_data(&vehicle_creation_data->object_creation, &vehicle_baseline_state_data->object_state))
	{
		baseline_valid = true;
	}

	return baseline_valid;
}

unsigned long c_simulation_vehicle_entity_definition::handle_object_update(
	long vehicle_index,
	unsigned long update_mask,
	long state_data_size,
	void *state_data)
{
	s_simulation_vehicle_state_data *vehicle_state_data = (s_simulation_vehicle_state_data *)state_data;
	unsigned long valid_update_mask = 0;
	unsigned long object_update_mask;

	match_assert(THIS_FILE, 176, (update_mask & ~MASK(k_simulation_vehicle_update_flag_count))==0);
	match_assert(THIS_FILE, 177, state_data_size==sizeof(struct s_simulation_vehicle_state_data));
	match_assert(THIS_FILE, 178, state_data);

	object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	valid_update_mask |= object_handle_update(vehicle_index, object_update_mask, &vehicle_state_data->object_state);

	return valid_update_mask;
}

long c_simulation_vehicle_entity_definition::create_object(
	long creation_data_size,
	void const *creation_data,
	unsigned long *initial_update_mask,
	long initial_state_data_size,
	void const *initial_state_data)
{
	s_simulation_vehicle_creation_data const *vehicle_creation_data = (s_simulation_vehicle_creation_data const *)creation_data;
	s_simulation_vehicle_state_data const *vehicle_state_data = (s_simulation_vehicle_state_data const *)initial_state_data;
	object_placement_data placement_data;
	long vehicle_index;

	match_assert(THIS_FILE, 199, creation_data_size==sizeof(struct s_simulation_vehicle_creation_data));
	match_assert(THIS_FILE, 200, initial_state_data_size==sizeof(struct s_simulation_vehicle_state_data));
	match_assert(THIS_FILE, 201, creation_data);
	match_assert(THIS_FILE, 202, initial_state_data);

	object_setup_placement_data(&vehicle_creation_data->object_creation, &vehicle_state_data->object_state, initial_update_mask, &placement_data);
	placement_data.variant_name = vehicle_creation_data->variant_name;

	vehicle_index = object_create_object(&vehicle_creation_data->object_creation, &vehicle_state_data->object_state, initial_update_mask, &placement_data);
	if (vehicle_index != NONE)
	{
		object_set_at_rest(vehicle_index, true);
	}

	return vehicle_index;
}

bool c_simulation_vehicle_entity_definition::handle_delete_object(long vehicle_index)
{
	return false;
}

void c_simulation_vehicle_entity_definition::apply_object_update(
	long vehicle_index,
	unsigned long update_mask,
	long state_data_size,
	void const *state_data)
{
	s_simulation_vehicle_state_data const *vehicle_state_data = (s_simulation_vehicle_state_data const *)state_data;
	unsigned long object_update_mask;

	match_assert(THIS_FILE, 236, update_mask!=0);
	match_assert(THIS_FILE, 237, (update_mask & ~MASK(k_simulation_vehicle_update_flag_count))==0);
	match_assert(THIS_FILE, 238, state_data_size==sizeof(struct s_simulation_vehicle_state_data));
	match_assert(THIS_FILE, 239, state_data);

	if (object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count))
	{
		object_apply_update(vehicle_index, object_update_mask, &vehicle_state_data->object_state);
	}
}

bool c_simulation_vehicle_entity_definition::promote_object_to_authority(long vehicle_index)
{
	return true;
}

bool c_simulation_vehicle_entity_definition::ensure_object_position_update_quantization_inside_bsp()
{
	return false;
}

bool c_simulation_vehicle_entity_definition::get_object_interpolation_data(
	long state_data_size,
	void const *state_data,
	s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_vehicle_state_data const *vehicle_state_data = (s_simulation_vehicle_state_data const *)state_data;

	match_assert(THIS_FILE, 271, state_data_size==sizeof(struct s_simulation_vehicle_state_data));
	match_assert(THIS_FILE, 272, object_interpolation_data_out);

	*object_interpolation_data_out = vehicle_state_data->object_state.interpolation_data;

	return true;
}

void c_simulation_vehicle_entity_definition::set_object_interpolation_data(
	long state_data_size,
	void *state_data,
	s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_vehicle_state_data *vehicle_state_data = (s_simulation_vehicle_state_data *)state_data;

	match_assert(THIS_FILE, 286, state_data_size==sizeof(struct s_simulation_vehicle_state_data));
	match_assert(THIS_FILE, 287, object_interpolation_data);

	vehicle_state_data->object_state.interpolation_data = *object_interpolation_data;
}

bool c_simulation_vehicle_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_vehicle_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 306, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits() + SIZEOF_BITS(string_id);
}

void c_simulation_vehicle_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 347, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "vehicle creation: relevance=%5.3f", relevance);
}

void c_simulation_vehicle_entity_definition::entity_creation_encode(
	long creation_data_size,
	void const *creation_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet)
{
	s_simulation_vehicle_creation_data const *vehicle_creation_data = (s_simulation_vehicle_creation_data const *)creation_data;

	match_assert(THIS_FILE, 365, creation_data_size==sizeof(struct s_simulation_vehicle_creation_data));
	match_assert(THIS_FILE, 366, creation_data);
	match_assert(THIS_FILE, 367, packet);

	packet->push_structure("vehicle-creation", NONE, 0);
	object_creation_encode(&vehicle_creation_data->object_creation, packet);
	packet->write_raw_data("variant-name", &vehicle_creation_data->variant_name, SIZEOF_BITS(vehicle_creation_data->variant_name));
	packet->pop_structure("vehicle-creation", NONE);
}

bool c_simulation_vehicle_entity_definition::entity_creation_decode(
	long creation_data_size,
	void *creation_data,
	c_bitstream *packet)
{
	s_simulation_vehicle_creation_data *vehicle_creation_data = (s_simulation_vehicle_creation_data *)creation_data;
	bool object_success;
	bool decode_success;

	match_assert(THIS_FILE, 389, creation_data_size==sizeof(struct s_simulation_vehicle_creation_data));
	match_assert(THIS_FILE, 390, creation_data);
	match_assert(THIS_FILE, 391, packet);

	packet->push_structure("vehicle-creation", NONE, 0);
	object_success = object_creation_decode(&vehicle_creation_data->object_creation, packet);
	packet->read_raw_data("variant-name", &vehicle_creation_data->variant_name, SIZEOF_BITS(vehicle_creation_data->variant_name));
	packet->pop_structure("vehicle-creation", NONE);

	decode_success = !packet->overflowed();
	decode_success = decode_success && object_success;

	return decode_success;
}

bool c_simulation_vehicle_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	s_simulation_vehicle_creation_data *vehicle_creation_data_a = (s_simulation_vehicle_creation_data *)creation_data_a;
	s_simulation_vehicle_creation_data *vehicle_creation_data_b = (s_simulation_vehicle_creation_data *)creation_data_b;
	bool result;

	match_assert(THIS_FILE, 417, creation_data_size==sizeof(struct s_simulation_vehicle_creation_data));

	result = object_creation_compare(&vehicle_creation_data_a->object_creation, &vehicle_creation_data_b->object_creation);

	return result;
}

void c_simulation_vehicle_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *minimum_required_bits)
{
	object_calculate_update_requirements(entity, update_data, minimum_required_bits);
}

void c_simulation_vehicle_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	char object_description[1024];
	real relevance = 0.0f;
	long update_period = 0;

	match_assert(THIS_FILE, 482, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "vehicle update:%srelevance=%5.3f: period=%d", object_description, relevance, update_period);
}

void c_simulation_vehicle_entity_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	object_rotate_entity_index(entity);
}

bool c_simulation_vehicle_entity_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_simulation_vehicle_state_data const *vehicle_state_data = (s_simulation_vehicle_state_data const *)state_data;
	bool wrote_update = false;
	unsigned long object_update_mask;
	long object_must_leave_space_bits;

	match_assert(THIS_FILE, 521, update_mask!=0);
	match_assert(THIS_FILE, 522, (update_mask & ~MASK(k_simulation_vehicle_update_flag_count))==0);
	match_assert(THIS_FILE, 523, update_mask_written);
	match_assert(THIS_FILE, 524, *update_mask_written==0);
	match_assert(THIS_FILE, 525, state_data_size==sizeof(struct s_simulation_vehicle_state_data));
	match_assert(THIS_FILE, 526, state_data);
	match_assert(THIS_FILE, 527, packet);

	packet->push_structure("vehicle-update", NONE, 0);
	object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	object_must_leave_space_bits = must_leave_space_bits;
	if (object_update_encode(initial_update, object_update_mask, update_mask_written, &vehicle_state_data->object_state, packet, object_must_leave_space_bits, ensure_object_position_update_quantization_inside_bsp()))
	{
		wrote_update = true;
	}
	packet->pop_structure("vehicle-update", NONE);

	return wrote_update;
}

bool c_simulation_vehicle_entity_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet)
{
	s_simulation_vehicle_state_data *vehicle_state_data = (s_simulation_vehicle_state_data *)state_data;
	bool decode_success = true;
	bool object_success;

	match_assert(THIS_FILE, 565, update_mask);
	match_assert(THIS_FILE, 566, *update_mask==0);
	match_assert(THIS_FILE, 567, state_data_size==sizeof(struct s_simulation_vehicle_state_data));
	match_assert(THIS_FILE, 568, state_data);
	match_assert(THIS_FILE, 569, packet);

	bandwidth_profiler_record_push(_bandwidth_usage_type_vehicle, packet);
	packet->push_structure("vehicle-update", NONE, 0);
	object_success = object_update_decode(initial_update, update_mask, &vehicle_state_data->object_state, packet);
	packet->pop_structure("vehicle-update", NONE);
	bandwidth_profiler_record_pop(_bandwidth_usage_type_vehicle, packet);

	decode_success = decode_success && object_success;
	decode_success = decode_success && !packet->overflowed();

	return decode_success;
}

bool c_simulation_vehicle_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_simulation_vehicle_state_data *vehicle_state_data_a = (s_simulation_vehicle_state_data *)state_data_a;
	s_simulation_vehicle_state_data *vehicle_state_data_b = (s_simulation_vehicle_state_data *)state_data_b;
	bool result;

	match_assert(THIS_FILE, 595, state_data_size==sizeof(struct s_simulation_vehicle_state_data));

	result = object_state_compare(&vehicle_state_data_a->object_state, &vehicle_state_data_b->object_state);

	return result;
}
