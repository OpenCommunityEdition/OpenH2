/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_turrets.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\game_interface\\simulation_game_turrets.cpp"

/* ---------- types */

struct s_simulation_turret_creation_data
{
	s_simulation_object_creation_data object_creation;
	long parent_entity_index;
};

struct s_simulation_turret_state_data
{
	s_simulation_object_state_data object_state;
};

/* ---------- globals */

c_simulation_turret_entity_definition g_simulation_turret_entity_definition;

/* ---------- public code */

long c_simulation_turret_entity_definition::entity_type()
{
	return _simulation_entity_type_parented_vehicle;
}

char const *c_simulation_turret_entity_definition::entity_type_name()
{
	return "turret";
}

long c_simulation_turret_entity_definition::state_data_size()
{
	return sizeof(s_simulation_turret_state_data);
}

long c_simulation_turret_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_turret_creation_data);
}

long c_simulation_turret_entity_definition::update_flag_count()
{
	return k_simulation_turret_update_flag_count;
}

unsigned long c_simulation_turret_entity_definition::initial_update_mask()
{
	return FLAG(_simulation_object_update_dead_bit) |
		FLAG(_simulation_object_update_position_bit) |
		FLAG(_simulation_object_update_forward_and_up_bit) |
		FLAG(_simulation_object_update_scale_bit) |
		FLAG(_simulation_object_update_translational_velocity_bit) |
		FLAG(_simulation_object_update_angular_velocity_bit);
}

bool c_simulation_turret_entity_definition::object_required_to_join_game(long turret_index)
{
	object_datum *turret = object_get(turret_index);
	bool required = false;

	if (turret->object.object_identifier.get_source() != _object_source_dynamic)
	{
		required = true;
	}
	else if (!turret->object.damage_flags.test(_object_dead_bit))
	{
		required = true;
	}

	return required;
}

void c_simulation_turret_entity_definition::build_object_creation_data(long turret_index, long creation_data_size, void *creation_data)
{
	s_simulation_turret_creation_data *turret_creation_data = (s_simulation_turret_creation_data *)creation_data;
	object_datum *turret = object_get(turret_index);

	match_assert(THIS_FILE, 99, creation_data_size==sizeof(struct s_simulation_turret_creation_data));
	match_assert(THIS_FILE, 100, creation_data);

	csmemset(turret_creation_data, 0, sizeof(*turret_creation_data));
	object_build_creation_data(turret_index, &turret_creation_data->object_creation);
	turret_creation_data->parent_entity_index = simulation_object_get_authoritative_entity(turret->object.parent_object_index);
}

bool c_simulation_turret_entity_definition::build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data)
{
	s_simulation_turret_creation_data const *turret_creation_data = (s_simulation_turret_creation_data const *)creation_data;
	s_simulation_turret_state_data *turret_baseline_state_data = (s_simulation_turret_state_data *)baseline_state_data;
	bool baseline_valid = false;

	match_assert(THIS_FILE, 121, creation_data_size==sizeof(struct s_simulation_turret_creation_data));
	match_assert(THIS_FILE, 122, baseline_state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 123, creation_data);
	match_assert(THIS_FILE, 124, baseline_state_data);

	csmemset(turret_baseline_state_data, 0, sizeof(*turret_baseline_state_data));
	if (object_build_baseline_state_data(&turret_creation_data->object_creation, &turret_baseline_state_data->object_state))
	{
		baseline_valid = true;
	}

	return baseline_valid;
}

unsigned long c_simulation_turret_entity_definition::handle_object_update(long turret_index, unsigned long update_mask, long state_data_size, void *state_data)
{
	s_simulation_turret_state_data *turret_state_data = (s_simulation_turret_state_data *)state_data;
	unsigned long valid_update_mask = 0;

	match_assert(THIS_FILE, 146, (update_mask & ~MASK(k_simulation_turret_update_flag_count))==0);
	match_assert(THIS_FILE, 147, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 148, state_data);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	valid_update_mask |= object_handle_update(turret_index, object_update_mask, &turret_state_data->object_state);

	return valid_update_mask;
}

long c_simulation_turret_entity_definition::create_object(long creation_data_size, void const *creation_data, unsigned long *initial_update_mask, long initial_state_data_size, void const *initial_state_data)
{
	s_simulation_turret_creation_data const *turret_creation_data = (s_simulation_turret_creation_data const *)creation_data;
	long turret_index = NONE;

	match_assert(THIS_FILE, 167, creation_data_size==sizeof(struct s_simulation_turret_creation_data));
	match_assert(THIS_FILE, 168, creation_data);

	long parent_object_index = simulation_object_get_replicated_object_from_entity(turret_creation_data->parent_entity_index);
	if (parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(parent_object_index);
		long child_object_index = parent_object->object.first_child_object_index;
		long total_child_count = 0;
		long matching_child_count = 0;
		long available_child_count = 0;
		object_datum *child_object;

		while (child_object_index != NONE)
		{
			child_object = object_get(child_object_index);
			total_child_count++;
			if (child_object->definition_index == turret_creation_data->object_creation.object_definition_index)
			{
				matching_child_count++;
				if (child_object->object.simulation_entity_index == NONE)
				{
					available_child_count++;
					if (turret_index == NONE)
					{
						turret_index = child_object_index;
					}
				}
			}
			child_object_index = child_object->object.next_object_index;
		}

		if (turret_index != NONE)
		{
			if (available_child_count == 1)
			{
				// exactly one turret can receive this entity
			}
			else
			{
				match_assert(THIS_FILE, 217, available_child_count>1);

				NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: turret '%s' creation parent entity 0x%08X object 0x%08X/%s has multiple available turrets to receive this entity",
					tag_name_strip_path(tag_get_name(turret_creation_data->object_creation.object_definition_index)),
					turret_creation_data->parent_entity_index,
					parent_object_index,
					tag_name_strip_path(tag_get_name(parent_object->definition_index))));
			}
		}
		else if (matching_child_count > 0)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: turret '%s' creation parent entity 0x%08X object 0x%08X/%s has no available turrets to receive this entity",
				tag_name_strip_path(tag_get_name(turret_creation_data->object_creation.object_definition_index)),
				turret_creation_data->parent_entity_index,
				parent_object_index,
				tag_name_strip_path(tag_get_name(parent_object->definition_index))));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: turret '%s' creation parent entity [0x%08X] object [0x%08X]/%s has no turrets of that type",
				tag_name_strip_path(tag_get_name(turret_creation_data->object_creation.object_definition_index)),
				turret_creation_data->parent_entity_index,
				parent_object_index,
				tag_name_strip_path(tag_get_name(parent_object->definition_index))));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:objects: turret '%s' creation parent entity [0x%08X] does not exist",
			tag_name_strip_path(tag_get_name(turret_creation_data->object_creation.object_definition_index)),
			turret_creation_data->parent_entity_index));
	}

	return turret_index;
}

bool c_simulation_turret_entity_definition::handle_delete_object(long turret_index)
{
	bool detached = false;
	object_datum *turret = object_get(turret_index);

	if (turret->object.parent_object_index != NONE)
	{
		object_detach_simulation_entity(turret_index, turret->object.simulation_entity_index);
		detached = true;
	}

	return detached;
}

void c_simulation_turret_entity_definition::apply_object_update(long turret_index, unsigned long update_mask, long state_data_size, void const *state_data)
{
	s_simulation_turret_state_data const *turret_state_data = (s_simulation_turret_state_data const *)state_data;

	match_assert(THIS_FILE, 281, update_mask!=0);
	match_assert(THIS_FILE, 282, (update_mask & ~MASK(k_simulation_turret_update_flag_count))==0);
	match_assert(THIS_FILE, 283, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 284, state_data);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	if (object_update_mask != 0)
	{
		object_apply_update(turret_index, object_update_mask, &turret_state_data->object_state);
	}
}

bool c_simulation_turret_entity_definition::promote_object_to_authority(long turret_index)
{
	return true;
}

bool c_simulation_turret_entity_definition::ensure_object_position_update_quantization_inside_bsp()
{
	return false;
}

bool c_simulation_turret_entity_definition::get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_turret_state_data const *turret_state_data = (s_simulation_turret_state_data const *)state_data;

	match_assert(THIS_FILE, 316, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 317, object_interpolation_data_out);

	*object_interpolation_data_out = turret_state_data->object_state.interpolation_data;

	return true;
}

void c_simulation_turret_entity_definition::set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_turret_state_data *turret_state_data = (s_simulation_turret_state_data *)state_data;

	match_assert(THIS_FILE, 331, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 332, object_interpolation_data);

	turret_state_data->object_state.interpolation_data = *object_interpolation_data;
}

bool c_simulation_turret_entity_definition::entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_turret_entity_definition::creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	match_assert(THIS_FILE, 354, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits() + (1 + k_replication_entity_index_encoding_bits);
}

void c_simulation_turret_entity_definition::write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 398, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "turret creation: relevance=%5.3f", relevance);
}

void c_simulation_turret_entity_definition::entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet)
{
	s_simulation_turret_creation_data const *turret_creation_data = (s_simulation_turret_creation_data const *)creation_data;

	match_assert(THIS_FILE, 416, creation_data_size==sizeof(struct s_simulation_turret_creation_data));
	match_assert(THIS_FILE, 417, creation_data);
	match_assert(THIS_FILE, 418, packet);

	packet->push_structure("turret-creation", NONE, 0);
	object_creation_encode(&turret_creation_data->object_creation, packet);
	packet->write_bool("parent-entity-exists", turret_creation_data->parent_entity_index != NONE);
	if (turret_creation_data->parent_entity_index != NONE)
	{
		replication_entity_index_encode(packet, turret_creation_data->parent_entity_index);
	}
	packet->pop_structure("turret-creation", NONE);
}

bool c_simulation_turret_entity_definition::entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet)
{
	s_simulation_turret_creation_data *turret_creation_data = (s_simulation_turret_creation_data *)creation_data;

	match_assert(THIS_FILE, 445, creation_data_size==sizeof(struct s_simulation_turret_creation_data));
	match_assert(THIS_FILE, 446, creation_data);
	match_assert(THIS_FILE, 447, packet);

	packet->push_structure("turret-creation", NONE, 0);
	bool object_success = object_creation_decode(&turret_creation_data->object_creation, packet);
	if (packet->read_bool("parent-entity-exists"))
	{
		replication_entity_index_decode(packet, &turret_creation_data->parent_entity_index);
	}
	else
	{
		turret_creation_data->parent_entity_index = NONE;
	}
	packet->pop_structure("turret-creation", NONE);

	bool decode_success = !packet->overflowed();
	decode_success = decode_success && object_success;

	return decode_success;
}

bool c_simulation_turret_entity_definition::entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size)
{
	s_simulation_turret_creation_data *turret_creation_data_a = (s_simulation_turret_creation_data *)creation_data_a;
	s_simulation_turret_creation_data *turret_creation_data_b = (s_simulation_turret_creation_data *)creation_data_b;

	match_assert(THIS_FILE, 480, creation_data_size==sizeof(struct s_simulation_turret_creation_data));

	bool equal = object_creation_compare(&turret_creation_data_a->object_creation, &turret_creation_data_b->object_creation);
	return equal;
}

void c_simulation_turret_entity_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	s_simulation_turret_creation_data *turret_creation_data = (s_simulation_turret_creation_data *)entity->creation_data;

	match_assert(THIS_FILE, 492, entity->creation_data_size==sizeof(struct s_simulation_turret_creation_data));
	match_assert(THIS_FILE, 493, entity->creation_data);

	object_rotate_entity_index(entity);

	c_simulation_world *world = simulation_get_world();
	c_simulation_entity_database *entity_database = world->get_entity_database();
	entity_database->rotate_entity_index(&turret_creation_data->parent_entity_index);
}

void c_simulation_turret_entity_definition::update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits)
{
	object_calculate_update_requirements(entity, update_data, minimum_required_bits);
}

void c_simulation_turret_entity_definition::write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char object_description[1024];

	match_assert(THIS_FILE, 569, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "turret update:%srelevance=%5.3f: period=%d", object_description, relevance, update_period);
}

bool c_simulation_turret_entity_definition::entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	s_simulation_turret_state_data const *turret_state_data = (s_simulation_turret_state_data const *)state_data;
	bool wrote_update = false;

	match_assert(THIS_FILE, 597, update_mask!=0);
	match_assert(THIS_FILE, 598, (update_mask & ~MASK(k_simulation_turret_update_flag_count))==0);
	match_assert(THIS_FILE, 599, update_mask_written);
	match_assert(THIS_FILE, 600, *update_mask_written==0);
	match_assert(THIS_FILE, 601, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 602, state_data);
	match_assert(THIS_FILE, 603, packet);

	packet->push_structure("turret-update", NONE, 0);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	long object_must_leave_space_bits = must_leave_space_bits;
	if (object_update_encode(initial_update, object_update_mask, update_mask_written, &turret_state_data->object_state, packet, object_must_leave_space_bits, ensure_object_position_update_quantization_inside_bsp()))
	{
		wrote_update = true;
	}

	packet->pop_structure("turret-update", NONE);

	return wrote_update;
}

bool c_simulation_turret_entity_definition::entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet)
{
	s_simulation_turret_state_data *turret_state_data = (s_simulation_turret_state_data *)state_data;
	bool decode_success = true;

	match_assert(THIS_FILE, 641, update_mask);
	match_assert(THIS_FILE, 642, *update_mask==0);
	match_assert(THIS_FILE, 643, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 644, state_data);
	match_assert(THIS_FILE, 645, packet);

	bandwidth_profiler_record_push(_bandwidth_usage_type_turret, packet);
	packet->push_structure("turret-update", NONE, 0);
	bool object_success = object_update_decode(initial_update, update_mask, &turret_state_data->object_state, packet);
	packet->pop_structure("turret-update", NONE);
	bandwidth_profiler_record_pop(_bandwidth_usage_type_turret, packet);

	decode_success = decode_success && object_success;
	decode_success = decode_success && !packet->overflowed();

	return decode_success;
}

bool c_simulation_turret_entity_definition::entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size)
{
	s_simulation_turret_state_data *turret_state_data_a = (s_simulation_turret_state_data *)state_data_a;
	s_simulation_turret_state_data *turret_state_data_b = (s_simulation_turret_state_data *)state_data_b;

	match_assert(THIS_FILE, 671, state_data_size==sizeof(struct s_simulation_turret_state_data));

	bool equal = object_state_compare(&turret_state_data_a->object_state, &turret_state_data_b->object_state);
	return equal;
}
