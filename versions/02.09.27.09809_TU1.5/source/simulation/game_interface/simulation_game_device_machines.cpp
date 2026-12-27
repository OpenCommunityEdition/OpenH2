/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/devices.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_device_machines.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\game_interface\\simulation_game_device_machines.cpp"

/* ---------- globals */

c_simulation_device_entity_definition g_simulation_device_entity_definition;
c_simulation_device_touch_event_definition g_simulation_device_touch_event_definition;

static real const k_device_update_position_min = 0.0f;
static real const k_device_update_position_max = 1.0f;

/* ---------- public code */

long c_simulation_device_entity_definition::entity_type()
{
	return _simulation_entity_type_device;
}

char const *c_simulation_device_entity_definition::entity_type_name()
{
	return "device";
}

long c_simulation_device_entity_definition::state_data_size()
{
	return sizeof(s_simulation_device_state_data);
}

long c_simulation_device_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_device_creation_data);
}

long c_simulation_device_entity_definition::update_flag_count()
{
	return k_simulation_device_update_flag_count;
}

unsigned long c_simulation_device_entity_definition::initial_update_mask()
{
	return MASK(_simulation_object_update_body_vitality_bit) | FLAG(_simulation_device_update_position_bit) | FLAG(_simulation_device_update_position_group_position_bit);
}

bool c_simulation_device_entity_definition::object_required_to_join_game(long device_index)
{
	return true;
}

void c_simulation_device_entity_definition::build_object_creation_data(
	long device_index,
	long creation_data_size,
	void *creation_data)
{
	s_simulation_device_creation_data *device_creation_data = (s_simulation_device_creation_data *)creation_data;

	match_assert(THIS_FILE, 102, creation_data_size==sizeof(struct s_simulation_device_creation_data));
	match_assert(THIS_FILE, 103, creation_data);

	csmemset(device_creation_data, 0, sizeof(*device_creation_data));
	object_build_creation_data(device_index, &device_creation_data->object);
}

bool c_simulation_device_entity_definition::build_baseline_state_data(
	long creation_data_size,
	void const *creation_data,
	long baseline_state_data_size,
	void *baseline_state_data)
{
	s_simulation_device_creation_data const *device_creation_data = (s_simulation_device_creation_data const *)creation_data;
	s_simulation_device_state_data *device_baseline_state_data = (s_simulation_device_state_data *)baseline_state_data;
	bool baseline_valid = false;

	match_assert(THIS_FILE, 122, creation_data_size==sizeof(struct s_simulation_device_creation_data));
	match_assert(THIS_FILE, 123, baseline_state_data_size==sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 124, creation_data);
	match_assert(THIS_FILE, 125, baseline_state_data);

	csmemset(device_baseline_state_data, 0, sizeof(*device_baseline_state_data));
	if (object_build_baseline_state_data(&device_creation_data->object, &device_baseline_state_data->object))
	{
		baseline_valid = true;
	}

	return baseline_valid;
}

unsigned long c_simulation_device_entity_definition::handle_object_update(
	long device_index,
	unsigned long update_mask,
	long state_data_size,
	void *state_data)
{
	s_simulation_device_state_data *device_state_data = (s_simulation_device_state_data *)state_data;
	device_datum *device = device_get(device_index);
	unsigned long update_mask_written = 0;
	unsigned long object_update_mask;

	match_assert(THIS_FILE, 148, (update_mask & ~MASK(k_simulation_device_update_flag_count))==0);
	match_assert(THIS_FILE, 149, state_data_size==sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 150, state_data);

	object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	update_mask_written |= object_handle_update(device_index, object_update_mask, &device_state_data->object);

	if (TEST_BIT(update_mask, _simulation_device_update_position_bit))
	{
		if (device_state_data->position != device->device.position)
		{
			device_state_data->position = device->device.position;
			SET_FLAG(update_mask_written, _simulation_device_update_position_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_device_update_position_group_position_bit) && device->device.position_group_index != NONE)
	{
		device_group_datum *device_group = device_group_get(device->device.position_group_index);
		if (device_state_data->position_group_position != device_group->desired_value)
		{
			device_state_data->position_group_position = device_group->desired_value;
			SET_FLAG(update_mask_written, _simulation_device_update_position_group_position_bit, true);
		}
	}

	return update_mask_written;
}

long c_simulation_device_entity_definition::create_object(
	long creation_data_size,
	void const *creation_data,
	unsigned long *initial_update_mask,
	long initial_state_data_size,
	void const *initial_state_data)
{
	s_simulation_device_creation_data const *device_creation_data = (s_simulation_device_creation_data const *)creation_data;
	s_simulation_device_state_data const *device_state_data = (s_simulation_device_state_data const *)initial_state_data;
	object_placement_data placement_data;
	long device_index;

	match_assert(THIS_FILE, 193, creation_data_size==sizeof(struct s_simulation_device_creation_data));
	match_assert(THIS_FILE, 194, initial_state_data_size==sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 195, creation_data);
	match_assert(THIS_FILE, 196, initial_state_data);

	object_setup_placement_data(&device_creation_data->object, &device_state_data->object, initial_update_mask, &placement_data);
	device_index = object_create_object(&device_creation_data->object, &device_state_data->object, initial_update_mask, &placement_data);
	if (device_index != NONE && (TEST_BIT(*initial_update_mask, _simulation_device_update_position_bit) || TEST_BIT(*initial_update_mask, _simulation_device_update_position_group_position_bit)))
	{
		bool updated_position = TEST_BIT(*initial_update_mask, _simulation_device_update_position_bit);
		bool updated_position_group = TEST_BIT(*initial_update_mask, _simulation_device_update_position_group_position_bit);

		apply_device_position_update(device_index, true, updated_position, device_state_data->position, updated_position_group, device_state_data->position_group_position);
		SET_FLAG(*initial_update_mask, _simulation_device_update_position_bit, false);
		SET_FLAG(*initial_update_mask, _simulation_device_update_position_group_position_bit, false);
	}

	return device_index;
}

bool c_simulation_device_entity_definition::handle_delete_object(long device_index)
{
	return false;
}

void c_simulation_device_entity_definition::apply_object_update(
	long device_index,
	unsigned long update_mask,
	long state_data_size,
	void const *state_data)
{
	s_simulation_device_state_data const *device_state_data = (s_simulation_device_state_data const *)state_data;
	unsigned long object_update_mask;

	match_assert(THIS_FILE, 236, update_mask!=0);
	match_assert(THIS_FILE, 237, (update_mask & ~MASK(k_simulation_device_update_flag_count))==0);
	match_assert(THIS_FILE, 238, state_data_size==sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 239, state_data);

	if ((object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count)) != 0)
	{
		object_apply_update(device_index, object_update_mask, &device_state_data->object);
	}

	if (TEST_BIT(update_mask, _simulation_device_update_position_bit) || TEST_BIT(update_mask, _simulation_device_update_position_group_position_bit))
	{
		bool updated_position = TEST_BIT(update_mask, _simulation_device_update_position_bit);
		bool updated_position_group = TEST_BIT(update_mask, _simulation_device_update_position_group_position_bit);

		apply_device_position_update(device_index, false, updated_position, device_state_data->position, updated_position_group, device_state_data->position_group_position);
	}
}

void c_simulation_device_entity_definition::apply_device_position_update(
	long device_index,
	bool initial_update,
	bool position_update,
	real position,
	bool position_group_update,
	real position_group_position)
{
	device_datum *device = device_get(device_index);

	if (position_update)
	{
		if (position < k_device_update_position_min || position > k_device_update_position_max)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: device entity [0x%08x] object [0x%08x] update has bad position [%f]", device->object.simulation_entity_index, device_index, position));
		}
		else
		{
			device->device.position = position;
			device->device.position_velocity = 0.0f;
			device_set_animation_changed(device_index);
			if (device->device.position_group_index != NONE)
			{
				device_group_datum *position_group = device_group_get(device->device.position_group_index);
				position_group->desired_value = position;
			}
		}
	}

	if (position_group_update)
	{
		if (position_group_position < k_device_update_position_min || position_group_position > k_device_update_position_max)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: device entity [0x%08x] object [0x%08x] update has bad position group position [%f]", device->object.simulation_entity_index, device_index, position_group_position));
		}
		else if (device->device.position_group_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: device entity [0x%08x] object [0x%08x] position group update received for invalid position group", device->object.simulation_entity_index, device_index));
		}
		else if (initial_update)
		{
			device_set_actual_position(device_index, position_group_position);
		}
		else
		{
			device_group_set_desired_value(device_index, device->device.position_group_index, position_group_position);
		}
	}
}

bool c_simulation_device_entity_definition::ensure_object_position_update_quantization_inside_bsp()
{
	return false;
}

bool c_simulation_device_entity_definition::get_object_interpolation_data(
	long state_data_size,
	void const *state_data,
	s_simulation_object_interploation_data *object_interpolation_data_out)
{
	return false;
}

void c_simulation_device_entity_definition::set_object_interpolation_data(
	long state_data_size,
	void *state_data,
	s_simulation_object_interploation_data const *object_interpolation_data)
{
}

bool c_simulation_device_entity_definition::promote_object_to_authority(long device_index)
{
	return true;
}

bool c_simulation_device_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_device_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *mininmum_required_bits)
{
	match_assert(THIS_FILE, 370, mininmum_required_bits);

	*mininmum_required_bits = object_creation_required_bits();
}

void c_simulation_device_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 409, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "device creation: relevance=%5.3f", relevance);
}

void c_simulation_device_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *out_minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long minimum_required_bits;

	match_assert(THIS_FILE, 426, entity->state_data_size == sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 427, out_minimum_required_bits);

	object_calculate_update_requirements(entity, update_data, &minimum_required_bits);
	minimum_required_bits += k_simulation_device_update_flag_count - k_simulation_object_update_flag_count;

	if (TEST_BIT(update_mask, _simulation_device_update_position_bit))
	{
		long required_bits = 26;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_device_update_position_group_position_bit))
	{
		long required_bits = 26;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	*out_minimum_required_bits = minimum_required_bits;
}

void c_simulation_device_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char object_description[1024];

	match_assert(THIS_FILE, 520, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "device update:%s relevance=%5.3f: period=%d", object_description, relevance, update_period);
}

void c_simulation_device_entity_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	object_rotate_entity_index(entity);
}

void c_simulation_device_entity_definition::entity_creation_encode(
	long creation_data_size,
	void const *creation_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet)
{
	s_simulation_device_creation_data const *device_creation_data = (s_simulation_device_creation_data const *)creation_data;

	match_assert(THIS_FILE, 551, creation_data_size==sizeof(struct s_simulation_device_creation_data));
	match_assert(THIS_FILE, 552, creation_data);
	match_assert(THIS_FILE, 553, packet);

	packet->push_structure("device-creation", NONE, 0);
	object_creation_encode(&device_creation_data->object, packet);
	packet->pop_structure("device-creation", NONE);
}

bool c_simulation_device_entity_definition::entity_creation_decode(
	long creation_data_size,
	void *creation_data,
	c_bitstream *packet)
{
	s_simulation_device_creation_data *device_creation_data = (s_simulation_device_creation_data *)creation_data;
	bool decode_success;
	bool object_success;

	match_assert(THIS_FILE, 573, creation_data_size==sizeof(struct s_simulation_device_creation_data));
	match_assert(THIS_FILE, 574, creation_data);
	match_assert(THIS_FILE, 575, packet);

	packet->push_structure("device-creation", NONE, 0);
	object_success = object_creation_decode(&device_creation_data->object, packet);
	packet->pop_structure("device-creation", NONE);

	decode_success = !packet->overflowed();
	decode_success = decode_success && object_success;

	return decode_success;
}

bool c_simulation_device_entity_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_simulation_device_state_data const *device_state_data = (s_simulation_device_state_data const *)state_data;
	bool wrote_update = false;
	unsigned long object_update_mask;
	long object_must_leave_space_bits;

	match_assert(THIS_FILE, 604, update_mask!=0);
	match_assert(THIS_FILE, 605, (update_mask & ~MASK(k_simulation_device_update_flag_count))==0);
	match_assert(THIS_FILE, 606, update_mask_written);
	match_assert(THIS_FILE, 607, *update_mask_written==0);
	match_assert(THIS_FILE, 608, state_data_size==sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 609, state_data);
	match_assert(THIS_FILE, 610, packet);

	packet->push_structure("device-update", NONE, 0);
	object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	object_must_leave_space_bits = must_leave_space_bits + (k_simulation_device_update_flag_count - k_simulation_object_update_flag_count);
	if (object_update_encode(initial_update, object_update_mask, update_mask_written, &device_state_data->object, packet, object_must_leave_space_bits, ensure_object_position_update_quantization_inside_bsp()))
	{
		c_entity_update_encode_helper update;
		long first_update_flag = k_simulation_object_update_flag_count;
		long update_flag_count = k_simulation_device_update_flag_count - first_update_flag;
		unsigned long entity_update_mask = update_mask & (MASK(update_flag_count) << first_update_flag);

		if (update.make_room_for_update(packet, must_leave_space_bits, first_update_flag, update_flag_count, entity_update_mask))
		{
			if (update.write_component_header(_simulation_device_update_position_bit, "position-exists"))
			{
				packet->write_quantized_real("position", device_state_data->position, k_device_update_position_min, k_device_update_position_max, 14, false);
			}
			update.finish_component();

			if (update.write_component_header(_simulation_device_update_position_group_position_bit, "position-group-position-exists"))
			{
				packet->write_quantized_real("position-group-position", device_state_data->position_group_position, k_device_update_position_min, k_device_update_position_max, 14, false);
			}
			update.finish_component();

			update.finish_update(update_mask_written);
			wrote_update = true;
		}
	}
	packet->pop_structure("device-update", NONE);

	return wrote_update;
}

bool c_simulation_device_entity_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet)
{
	s_simulation_device_state_data *device_state_data = (s_simulation_device_state_data *)state_data;
	bool decode_success = true;
	bool object_success;

	match_assert(THIS_FILE, 671, update_mask);
	match_assert(THIS_FILE, 672, *update_mask==0);
	match_assert(THIS_FILE, 673, state_data_size==sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 674, state_data);
	match_assert(THIS_FILE, 675, packet);

	bandwidth_profiler_record_push(_bandwidth_usage_type_device, packet);
	packet->push_structure("device-update", NONE, 0);
	object_success = object_update_decode(initial_update, update_mask, &device_state_data->object, packet);

	if (packet->read_bool("position-exists"))
	{
		device_state_data->position = packet->read_quantized_real("position", k_device_update_position_min, k_device_update_position_max, 14, false);
		SET_FLAG(*update_mask, _simulation_device_update_position_bit, true);
	}

	if (packet->read_bool("position-group-position-exists"))
	{
		device_state_data->position_group_position = packet->read_quantized_real("position-group-position", k_device_update_position_min, k_device_update_position_max, 14, false);
		SET_FLAG(*update_mask, _simulation_device_update_position_group_position_bit, true);
	}

	packet->pop_structure("device-update", NONE);
	bandwidth_profiler_record_pop(_bandwidth_usage_type_device, packet);

	decode_success = decode_success && object_success;
	decode_success = decode_success && !packet->overflowed();

	return decode_success;
}

bool c_simulation_device_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_simulation_device_state_data *device_state_data_a = (s_simulation_device_state_data *)state_data_a;
	s_simulation_device_state_data *device_state_data_b = (s_simulation_device_state_data *)state_data_b;
	bool result;

	match_assert(THIS_FILE, 712, state_data_size==sizeof(struct s_simulation_device_state_data));

	result = object_state_compare(&device_state_data_a->object, &device_state_data_b->object);

	result = result && c_bitstream::compare_quantized_reals(device_state_data_a->position, device_state_data_b->position, k_device_update_position_min, k_device_update_position_max, 14, false, false);
	device_state_data_b->position = 0.0f;
	device_state_data_a->position = 0.0f;

	result = result && c_bitstream::compare_quantized_reals(device_state_data_a->position_group_position, device_state_data_b->position_group_position, k_device_update_position_min, k_device_update_position_max, 14, false, false);
	device_state_data_b->position_group_position = 0.0f;
	device_state_data_a->position_group_position = 0.0f;

	return result;
}

bool c_simulation_device_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	s_simulation_device_creation_data *device_creation_data_a = (s_simulation_device_creation_data *)creation_data_a;
	s_simulation_device_creation_data *device_creation_data_b = (s_simulation_device_creation_data *)creation_data_b;
	bool result;

	match_assert(THIS_FILE, 750, creation_data_size==sizeof(struct s_simulation_device_creation_data));

	result = object_creation_compare(&device_creation_data_a->object, &device_creation_data_b->object);

	return result;
}

long c_simulation_device_touch_event_definition::event_type()
{
	return _simulation_event_type_device_touch;
}

char const *c_simulation_device_touch_event_definition::event_type_name()
{
	return "device-touch";
}

long c_simulation_device_touch_event_definition::payload_size()
{
	return 0;
}

long c_simulation_device_touch_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_device_touch_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_device_touch_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_device_touch_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 808, event);
	match_assert(THIS_FILE, 809, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

real c_simulation_device_touch_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 823, event);
	match_assert(THIS_FILE, 824, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_device_touch_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "device-touch: relevance %5.3f", relevance);
}

void c_simulation_device_touch_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 865, payload_size==0);
	match_assert(THIS_FILE, 866, payload==NULL);
	match_assert(THIS_FILE, 867, packet);
}

bool c_simulation_device_touch_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 880, payload_size==0);
	match_assert(THIS_FILE, 881, payload==NULL);
	match_assert(THIS_FILE, 882, packet);

	return true;
}

bool c_simulation_device_touch_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	bool handled = false;
	long device_index;
	long unit_index;

	match_assert(THIS_FILE, 900, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 901, entity_reference_indices);
	match_assert(THIS_FILE, 902, payload_size==0);
	match_assert(THIS_FILE, 903, payload==NULL);

	device_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);
	if (device_index != NONE && unit_index != NONE)
	{
		e_object_type object_type_a = object_get_type(device_index);
		e_object_type object_type_b = object_get_type(unit_index);

		if ((FLAG(object_type_a) & _object_mask_device) && (FLAG(object_type_b) & _object_mask_unit))
		{
			unit_datum *unit = unit_get(unit_index);

			if (!unit->object.damage_flags.test(_object_dead_bit))
			{
				device_datum *device = device_get(device_index);

				if (distance_squared3d(&unit->object.bounding_sphere_center, &device->object.bounding_sphere_center) < 2.0f * 2.0f)
				{
					device_touched(device_index, unit_index);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: device-touch event device 0x%08X unit 0x%08x failed distance sanity check", device_index, unit_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: device-touch event entity 0x%08X unit 0x%08x is dead and cannot touch device", entity_reference_indices[0], unit_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: device-touch event referred to entities [x%08X]/[0x%08X] with objects [0x%08x]/[0x%08X] types %d/%d (not a device and a unit)", entity_reference_indices[0], entity_reference_indices[1], device_index, unit_index, object_type_a, object_type_b));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: device-touch event referred to entities 0x%08X/0x%08X without objects (0x%08x/0x%08X)", entity_reference_indices[0], entity_reference_indices[1], device_index, unit_index));
	}

	return handled;
}
