#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_turrets.cpp"

/* ---------- types */

struct s_simulation_turret_creation_data
{
	s_simulation_object_creation_data object_creation;
	long parent_entity_index;
	byte unknown18[4];
};

struct s_simulation_turret_state_data
{
	s_simulation_object_state_data object_state;
};

/* ---------- globals */

c_simulation_turret_entity_definition g_simulation_turret_entity_definition;

/* ---------- public code */

long c_simulation_turret_entity_definition::state_data_size()
{
	return sizeof(s_simulation_turret_state_data);
}

unsigned long c_simulation_turret_entity_definition::handle_object_update(long turret_index, unsigned long update_mask, long state_data_size, void *state_data)
{
	s_simulation_turret_state_data *turret_state_data = (s_simulation_turret_state_data *)state_data;
	unsigned long valid_update_mask = 0;

	match_assert(THIS_FILE, 148, (update_mask & ~MASK(k_simulation_turret_update_flag_count))==0);
	match_assert(THIS_FILE, 149, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 150, state_data);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	valid_update_mask |= object_handle_update(turret_index, object_update_mask, &turret_state_data->object_state);

	return valid_update_mask;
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

	match_assert(THIS_FILE, 323, update_mask!=0);
	match_assert(THIS_FILE, 324, (update_mask & ~MASK(k_simulation_turret_update_flag_count))==0);
	match_assert(THIS_FILE, 325, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 326, state_data);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	if (object_update_mask != 0)
	{
		object_apply_update(turret_index, object_update_mask, &turret_state_data->object_state);
	}
}

bool c_simulation_turret_entity_definition::get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_turret_state_data const *turret_state_data = (s_simulation_turret_state_data const *)state_data;

	match_assert(THIS_FILE, 358, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 359, object_interpolation_data_out);

	*object_interpolation_data_out = turret_state_data->object_state.interpolation_data;

	return true;
}

void c_simulation_turret_entity_definition::set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_turret_state_data *turret_state_data = (s_simulation_turret_state_data *)state_data;

	match_assert(THIS_FILE, 373, state_data_size==sizeof(struct s_simulation_turret_state_data));
	match_assert(THIS_FILE, 374, object_interpolation_data);

	turret_state_data->object_state.interpolation_data = *object_interpolation_data;
}

void c_simulation_turret_entity_definition::creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	match_assert(THIS_FILE, 411, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits() + (1 + k_replication_entity_index_encoding_bits);
}

void c_simulation_turret_entity_definition::write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 455, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "turret creation: relevance=%5.3f", relevance);
}

void c_simulation_turret_entity_definition::write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char object_description[1024];

	match_assert(THIS_FILE, 649, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "turret update:%srelevance=%5.3f: period=%d", object_description, relevance, update_period);
}

bool c_simulation_turret_entity_definition::entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size)
{
	s_simulation_turret_state_data *turret_state_data_a = (s_simulation_turret_state_data *)state_data_a;
	s_simulation_turret_state_data *turret_state_data_b = (s_simulation_turret_state_data *)state_data_b;

	match_assert(THIS_FILE, 752, state_data_size==sizeof(struct s_simulation_turret_state_data));

	bool equal = object_state_compare(&turret_state_data_a->object_state, &turret_state_data_b->object_state);
	return equal;
}

char const *c_simulation_turret_entity_definition::entity_type_name()
{
	return "turret";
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

bool c_simulation_turret_entity_definition::promote_object_to_authority(long turret_index)
{
	return true;
}

bool c_simulation_turret_entity_definition::ensure_object_position_update_quantization_inside_bsp()
{
	return false;
}

void c_simulation_turret_entity_definition::update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits)
{
	object_calculate_update_requirements(entity, update_data, minimum_required_bits);
}

long c_simulation_turret_entity_definition::entity_type()
{
	return _simulation_entity_type_parented_vehicle;
}

long c_simulation_turret_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_turret_creation_data);
}

bool c_simulation_turret_entity_definition::entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size)
{
	s_simulation_turret_creation_data *turret_creation_data_a = (s_simulation_turret_creation_data *)creation_data_a;
	s_simulation_turret_creation_data *turret_creation_data_b = (s_simulation_turret_creation_data *)creation_data_b;

	match_assert(THIS_FILE, 560, creation_data_size==sizeof(struct s_simulation_turret_creation_data));

	bool equal = object_creation_compare(&turret_creation_data_a->object_creation, &turret_creation_data_b->object_creation);
	return equal;
}
