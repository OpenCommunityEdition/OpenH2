#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_device_machines.cpp"

/* ---------- globals */

c_simulation_device_entity_definition g_simulation_device_entity_definition;
c_simulation_device_touch_event_definition g_simulation_device_touch_event_definition;

static real const k_device_update_position_min = 0.0f;
static real const k_device_update_position_max = 1.0f;

/* ---------- public code */

long c_simulation_device_entity_definition::state_data_size()
{
	return sizeof(s_simulation_device_state_data);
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

	match_assert(THIS_FILE, 149, (update_mask & ~MASK(k_simulation_device_update_flag_count))==0);
	match_assert(THIS_FILE, 150, state_data_size==sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 151, state_data);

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

void c_simulation_device_entity_definition::apply_object_update(
	long device_index,
	unsigned long update_mask,
	long state_data_size,
	void const *state_data)
{
	s_simulation_device_state_data const *device_state_data = (s_simulation_device_state_data const *)state_data;
	unsigned long object_update_mask;

	match_assert(THIS_FILE, 263, update_mask!=0);
	match_assert(THIS_FILE, 264, (update_mask & ~MASK(k_simulation_device_update_flag_count))==0);
	match_assert(THIS_FILE, 265, state_data_size==sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 266, state_data);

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

void c_simulation_device_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *mininmum_required_bits)
{
	match_assert(THIS_FILE, 397, mininmum_required_bits);

	*mininmum_required_bits = object_creation_required_bits();
}

void c_simulation_device_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 436, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "device creation: relevance=%5.3f", relevance);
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

	match_assert(THIS_FILE, 547, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "device update:%s relevance=%5.3f: period=%d", object_description, relevance, update_period);
}

bool c_simulation_device_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_simulation_device_state_data *device_state_data_a = (s_simulation_device_state_data *)state_data_a;
	s_simulation_device_state_data *device_state_data_b = (s_simulation_device_state_data *)state_data_b;
	bool result;

	match_assert(THIS_FILE, 742, state_data_size==sizeof(struct s_simulation_device_state_data));

	result = object_state_compare(&device_state_data_a->object, &device_state_data_b->object);

	result = result && c_bitstream::compare_quantized_reals(device_state_data_a->position, device_state_data_b->position, k_device_update_position_min, k_device_update_position_max, 14, false, false);
	device_state_data_b->position = 0.0f;
	device_state_data_a->position = 0.0f;

	result = result && c_bitstream::compare_quantized_reals(device_state_data_a->position_group_position, device_state_data_b->position_group_position, k_device_update_position_min, k_device_update_position_max, 14, false, false);
	device_state_data_b->position_group_position = 0.0f;
	device_state_data_a->position_group_position = 0.0f;

	return result;
}

long c_simulation_device_touch_event_definition::payload_size()
{
	return 0;
}

void c_simulation_device_touch_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 838, event);
	match_assert(THIS_FILE, 839, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

real c_simulation_device_touch_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 853, event);
	match_assert(THIS_FILE, 854, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_device_touch_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 896, payload_size==0);
	match_assert(THIS_FILE, 897, payload==NULL);
	match_assert(THIS_FILE, 898, packet);
}

bool c_simulation_device_touch_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 912, payload_size==0);
	match_assert(THIS_FILE, 913, payload==NULL);
	match_assert(THIS_FILE, 914, packet);

	return true;
}

char const *c_simulation_device_entity_definition::entity_type_name()
{
	return "device";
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

bool c_simulation_device_entity_definition::handle_delete_object(long device_index)
{
	return false;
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

void c_simulation_device_entity_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	object_rotate_entity_index(entity);
}

long c_simulation_device_touch_event_definition::event_type()
{
	return _simulation_event_type_device_touch;
}

char const *c_simulation_device_touch_event_definition::event_type_name()
{
	return "device-touch";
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

long c_simulation_device_entity_definition::entity_type()
{
	return _simulation_entity_type_device;
}

long c_simulation_device_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_device_creation_data);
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

	match_assert(THIS_FILE, 220, creation_data_size==sizeof(struct s_simulation_device_creation_data));
	match_assert(THIS_FILE, 221, initial_state_data_size==sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 222, creation_data);
	match_assert(THIS_FILE, 223, initial_state_data);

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
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: device gamestate [0x%08x] object [0x%08x] update has bad position [%f]", device->object.simulation_entity_index, device_index, position));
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
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: device gamestate [0x%08x] object [0x%08x] update has bad position group position [%f]", device->object.simulation_entity_index, device_index, position_group_position));
		}
		else if (device->device.position_group_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: device gamestate [0x%08x] object [0x%08x] position group update received for invalid position group", device->object.simulation_entity_index, device_index));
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

void c_simulation_device_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *out_minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long minimum_required_bits;

	match_assert(THIS_FILE, 453, entity->state_data_size == sizeof(struct s_simulation_device_state_data));
	match_assert(THIS_FILE, 454, out_minimum_required_bits);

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

bool c_simulation_device_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	s_simulation_device_creation_data *device_creation_data_a = (s_simulation_device_creation_data *)creation_data_a;
	s_simulation_device_creation_data *device_creation_data_b = (s_simulation_device_creation_data *)creation_data_b;
	bool result;

	match_assert(THIS_FILE, 780, creation_data_size==sizeof(struct s_simulation_device_creation_data));

	result = object_creation_compare(&device_creation_data_a->object, &device_creation_data_b->object);

	return result;
}
