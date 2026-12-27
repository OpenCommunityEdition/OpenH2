#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_engine.h"
#include "game/game_engine_util.h"
#include "game/materials.h"
#include "game/players.h"
#include "interface/hud.h"
#include "items/equipment.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "objects/damage_reporting.h"
#include "objects/object_constants.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_units.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"
#include "sound/game_sound.h"
#include "tag_files/tag_files.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/unit_internal.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_units.cpp"

/* the program loads this number from a variable of this file; the name is ours */
static real const k_maximum_melee_target_distance_squared = 4.0f;

/* ---------- types */

struct s_simulation_unit_creation_data
{
	s_simulation_object_creation_data object_creation;
	s_player_appearance player_appearance;
	short team_index;
};

struct s_simulation_unit_weapon_state_data
{
	long weapon_definition_index;
	short multiplayer_weapon_identifier;
	short rounds_loaded;
	short rounds_inventory;
	real age;
};

struct s_simulation_unit_state_data
{
	s_simulation_object_state_data object_state;
	short controlling_player_absolute_index;
	short controlling_simulation_actor_index;
	long parent_vehicle_entity_index;
	short parent_seat_index;
	real_vector3d desired_aiming_vector;
	s_unit_weapon_set desired_weapon_set;
	s_simulation_unit_weapon_state_data weapons[MAXIMUM_WEAPONS_PER_UNIT];
	char grenade_counts[k_unit_grenade_types_count];
	bool active_camouflage_active;
	real active_camouflage;
	real active_camouflage_regrowth_rate;
	byte unknownF8[4];
};

/* ---------- globals */

c_simulation_unit_entity_definition g_simulation_unit_entity_definition;
c_simulation_unit_enter_vehicle_event_definition g_simulation_unit_enter_vehicle_event_definition;
c_simulation_unit_exit_vehicle_event_definition g_simulation_unit_exit_vehicle_event_definition;
c_simulation_unit_board_vehicle_event_definition g_simulation_unit_board_vehicle_event_definition;
c_simulation_unit_grenade_initiate_event_definition g_simulation_unit_grenade_initiate_event_definition;
c_simulation_unit_grenade_release_event_definition g_simulation_unit_grenade_release_event_definition;
c_simulation_unit_melee_damage_event_definition g_simulation_unit_melee_damage_event_definition;
c_simulation_unit_melee_initiate_event_definition g_simulation_unit_melee_initiate_event_definition;
c_simulation_vehicle_flip_event_definition g_simulation_vehicle_flip_event_definition;
c_simulation_vehicle_trick_event_definition g_simulation_vehicle_trick_event_definition;
c_simulation_unit_pickup_event_definition g_simulation_unit_pickup_event_definition;

static real const k_weapon_age_minimum = 0.0f;
static real const k_weapon_age_maximum = 1.0f;
static real const k_active_camouflage_minimum = 0.0f;
static real const k_active_camouflage_maximum = 1.0f;
static real const k_active_camouflage_regrowth_minimum = 0.0f;
static real const k_active_camouflage_regrowth_maximum = 1.0f;
static real const k_melee_damage_scale_minimum = 0.0f;
static real const k_melee_damage_scale_maximum = 1.0f;

/* ---------- public code */

bool c_simulation_unit_entity_definition::object_required_to_join_game(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return !unit->object.damage_flags.test(_object_dead_bit);
}

bool c_simulation_unit_entity_definition::promote_object_to_authority(long unit_index)
{
	unit_detach_simulation_entity(unit_index);

	return true;
}

void c_simulation_unit_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 821, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits() + player_appearance_required_bits() + 1 + 4;
}

void c_simulation_unit_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 864, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "unit creation: relevance=%5.3f", relevance);
}

void c_simulation_unit_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char object_description[1024];

	match_assert(THIS_FILE, 1212, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "unit update:%srelevance=%5.3f:period=%d", object_description, relevance, update_period);
}

long c_simulation_unit_enter_vehicle_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_enter_vehicle_event_data);
}

void c_simulation_unit_enter_vehicle_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1768, event);
	match_assert(THIS_FILE, 1769, out_minimum_required_bits);

	*out_minimum_required_bits = 5;
}

real c_simulation_unit_enter_vehicle_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1783, event);
	match_assert(THIS_FILE, 1784, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_unit_enter_vehicle_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_enter_vehicle_event_data const *unit_enter_vehicle_data = (s_simulation_unit_enter_vehicle_event_data const *)payload;

	match_assert(THIS_FILE, 1829, payload_size==sizeof(struct s_simulation_unit_enter_vehicle_event_data));
	match_assert(THIS_FILE, 1830, payload);
	match_assert(THIS_FILE, 1831, packet);

	packet->write_integer("parent-seat-index", unit_enter_vehicle_data->parent_seat_index, 5);
}

bool c_simulation_unit_enter_vehicle_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_enter_vehicle_event_data *unit_enter_vehicle_data = (s_simulation_unit_enter_vehicle_event_data *)payload;

	match_assert(THIS_FILE, 1846, payload_size==sizeof(struct s_simulation_unit_enter_vehicle_event_data));
	match_assert(THIS_FILE, 1847, payload);
	match_assert(THIS_FILE, 1848, packet);

	unit_enter_vehicle_data->parent_seat_index = packet->read_integer("parent-seat-index", 5);

	return true;
}

long c_simulation_unit_exit_vehicle_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_exit_vehicle_event_data);
}

void c_simulation_unit_exit_vehicle_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2000, event);
	match_assert(THIS_FILE, 2001, out_minimum_required_bits);

	*out_minimum_required_bits = 5;
}

real c_simulation_unit_exit_vehicle_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2015, event);
	match_assert(THIS_FILE, 2016, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_unit_exit_vehicle_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_exit_vehicle_event_data const *unit_exit_vehicle_data = (s_simulation_unit_exit_vehicle_event_data const *)payload;

	match_assert(THIS_FILE, 2061, payload_size==sizeof(struct s_simulation_unit_exit_vehicle_event_data));
	match_assert(THIS_FILE, 2062, payload);
	match_assert(THIS_FILE, 2063, packet);

	packet->write_integer("parent-seat-index", unit_exit_vehicle_data->parent_seat_index, 5);
}

bool c_simulation_unit_exit_vehicle_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_exit_vehicle_event_data *unit_exit_vehicle_data = (s_simulation_unit_exit_vehicle_event_data *)payload;

	match_assert(THIS_FILE, 2078, payload_size==sizeof(struct s_simulation_unit_exit_vehicle_event_data));
	match_assert(THIS_FILE, 2079, payload);
	match_assert(THIS_FILE, 2080, packet);

	unit_exit_vehicle_data->parent_seat_index = packet->read_integer("parent-seat-index", 5);

	return true;
}

long c_simulation_unit_board_vehicle_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_board_vehicle_event_data);
}

void c_simulation_unit_board_vehicle_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2203, out_minimum_required_bits);

	*out_minimum_required_bits = 32;
}

real c_simulation_unit_board_vehicle_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2217, event);
	match_assert(THIS_FILE, 2218, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_unit_board_vehicle_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_board_vehicle_event_data const *unit_board_vehicle_data = (s_simulation_unit_board_vehicle_event_data const *)payload;

	match_assert(THIS_FILE, 2263, payload_size==sizeof(struct s_simulation_unit_board_vehicle_event_data));
	match_assert(THIS_FILE, 2264, payload);
	match_assert(THIS_FILE, 2265, packet);

	packet->write_integer("boarding-seat-index", unit_board_vehicle_data->boarding_seat_index, 5);
}

bool c_simulation_unit_board_vehicle_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_board_vehicle_event_data *unit_board_vehicle_data = (s_simulation_unit_board_vehicle_event_data *)payload;

	match_assert(THIS_FILE, 2280, payload_size==sizeof(struct s_simulation_unit_board_vehicle_event_data));
	match_assert(THIS_FILE, 2281, payload);
	match_assert(THIS_FILE, 2282, packet);

	unit_board_vehicle_data->boarding_seat_index = packet->read_integer("boarding-seat-index", 5);

	return true;
}

long c_simulation_unit_grenade_initiate_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_grenade_initiate_event_data);
}

void c_simulation_unit_grenade_initiate_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2492, event);
	match_assert(THIS_FILE, 2493, out_minimum_required_bits);

	*out_minimum_required_bits = 1;
}

real c_simulation_unit_grenade_initiate_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2507, event);
	match_assert(THIS_FILE, 2508, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_unit_grenade_initiate_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_grenade_initiate_event_data const *unit_grenade_initiate_data = (s_simulation_unit_grenade_initiate_event_data const *)payload;

	match_assert(THIS_FILE, 2553, payload_size==sizeof(struct s_simulation_unit_grenade_initiate_event_data));
	match_assert(THIS_FILE, 2554, payload);
	match_assert(THIS_FILE, 2555, packet);

	match_assert(THIS_FILE, 2557, unit_grenade_initiate_data->grenade_type>=0 && unit_grenade_initiate_data->grenade_type<k_unit_grenade_types_count);
	packet->write_integer("grenade-type", unit_grenade_initiate_data->grenade_type, 1);
}

bool c_simulation_unit_grenade_initiate_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_grenade_initiate_event_data *unit_grenade_initiate_data = (s_simulation_unit_grenade_initiate_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 2572, payload_size==sizeof(struct s_simulation_unit_grenade_initiate_event_data));
	match_assert(THIS_FILE, 2573, payload);
	match_assert(THIS_FILE, 2574, packet);

	unit_grenade_initiate_data->grenade_type = (short)packet->read_integer("grenade-type", 1);
	decode_success = decode_success && unit_grenade_initiate_data->grenade_type >= 0 && unit_grenade_initiate_data->grenade_type < k_unit_grenade_types_count;

	return decode_success;
}

long c_simulation_unit_grenade_release_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_grenade_release_event_data);
}

void c_simulation_unit_grenade_release_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2684, event);
	match_assert(THIS_FILE, 2685, out_minimum_required_bits);

	*out_minimum_required_bits = 66;
}

real c_simulation_unit_grenade_release_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2702, event);
	match_assert(THIS_FILE, 2703, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_unit_grenade_release_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_grenade_release_event_data const *unit_grenade_release_data = (s_simulation_unit_grenade_release_event_data const *)payload;

	match_assert(THIS_FILE, 2751, payload_size==sizeof(struct s_simulation_unit_grenade_release_event_data));
	match_assert(THIS_FILE, 2752, payload);
	match_assert(THIS_FILE, 2753, packet);

	match_assert(THIS_FILE, 2755, unit_grenade_release_data->grenade_type>=0 && unit_grenade_release_data->grenade_type<k_unit_grenade_types_count);
	packet->write_integer("grenade-type", unit_grenade_release_data->grenade_type, 1);
	simulation_write_quantized_position(packet, &unit_grenade_release_data->aiming_origin, 16, false);
	packet->write_unit_vector("aiming-vector", &unit_grenade_release_data->aiming_vector);
}

bool c_simulation_unit_grenade_release_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_grenade_release_event_data *unit_grenade_release_data = (s_simulation_unit_grenade_release_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 2775, payload_size==sizeof(struct s_simulation_unit_grenade_release_event_data));
	match_assert(THIS_FILE, 2776, payload);
	match_assert(THIS_FILE, 2777, packet);

	unit_grenade_release_data->grenade_type = (short)packet->read_integer("grenade-type", 1);
	simulation_read_quantized_position(packet, &unit_grenade_release_data->aiming_origin, 16);
	packet->read_unit_vector("aiming-vector", &unit_grenade_release_data->aiming_vector);
	decode_success = decode_success && unit_grenade_release_data->grenade_type >= 0 && unit_grenade_release_data->grenade_type < k_unit_grenade_types_count;

	return decode_success;
}

long c_simulation_unit_melee_damage_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_melee_damage_event_data);
}

void c_simulation_unit_melee_damage_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2892, event);
	match_assert(THIS_FILE, 2893, out_minimum_required_bits);

	*out_minimum_required_bits = 33;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_unit_melee_damage_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2916, event);
	match_assert(THIS_FILE, 2917, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_unit_melee_damage_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_melee_damage_event_data const *unit_melee_damage_data = (s_simulation_unit_melee_damage_event_data const *)payload;

	match_assert(THIS_FILE, 2962, payload_size==sizeof(struct s_simulation_unit_melee_damage_event_data));
	match_assert(THIS_FILE, 2963, payload);
	match_assert(THIS_FILE, 2964, packet);

	simulation_definition_index_encode_raw("damage-definition-index", packet, &unit_melee_damage_data->damage_definition_index);
	packet->write_bool("breakable-surface-exists", unit_melee_damage_data->breakable_surface_index != NONE);
	if (unit_melee_damage_data->breakable_surface_index != NONE)
	{
		match_assert(THIS_FILE, 2975, unit_melee_damage_data->surface_index!=NONE);
		packet->write_integer("breakable-surface-index", unit_melee_damage_data->breakable_surface_index, 8);
		packet->write_bool("instanced-geometry-instance-exists", unit_melee_damage_data->instanced_geometry_instance_index != NONE);
		if (unit_melee_damage_data->instanced_geometry_instance_index != NONE)
		{
			packet->write_integer("instanced-geometry-instance-index", unit_melee_damage_data->instanced_geometry_instance_index, 10);
		}
		packet->write_integer("surface-index", unit_melee_damage_data->surface_index, 17);
	}
	packet->write_raw_data("material-type", &unit_melee_damage_data->global_material_type, SIZEOF_BITS(unit_melee_damage_data->global_material_type));
	packet->write_quantized_real("scale", unit_melee_damage_data->scale, k_melee_damage_scale_minimum, k_melee_damage_scale_maximum, 8, false);
	packet->write_integer("damage-reporting-info", unit_melee_damage_data->damage_reporting_info, 8);
}

bool c_simulation_unit_melee_damage_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_melee_damage_event_data *unit_melee_damage_data = (s_simulation_unit_melee_damage_event_data *)payload;
	bool success = true;

	match_assert(THIS_FILE, 3001, payload_size==sizeof(struct s_simulation_unit_melee_damage_event_data));
	match_assert(THIS_FILE, 3002, payload);
	match_assert(THIS_FILE, 3003, packet);

	simulation_definition_index_decode_raw("damage-definition-index", packet, &unit_melee_damage_data->damage_definition_index);
	if (packet->read_bool("breakable-surface-exists"))
	{
		unit_melee_damage_data->breakable_surface_index = packet->read_integer("breakable-surface-index", 8);
		if (packet->read_bool("instanced-geometry-instance-exists"))
		{
			unit_melee_damage_data->instanced_geometry_instance_index = packet->read_integer("instanced-geometry-instance-index", 10);
		}
		else
		{
			unit_melee_damage_data->instanced_geometry_instance_index = NONE;
		}
		unit_melee_damage_data->surface_index = packet->read_integer("surface-index", 17);
	}
	else
	{
		unit_melee_damage_data->breakable_surface_index = NONE;
		unit_melee_damage_data->instanced_geometry_instance_index = NONE;
		unit_melee_damage_data->surface_index = NONE;
	}
	packet->read_raw_data("material-type", &unit_melee_damage_data->global_material_type, SIZEOF_BITS(unit_melee_damage_data->global_material_type));
	unit_melee_damage_data->scale = packet->read_quantized_real("scale", k_melee_damage_scale_minimum, k_melee_damage_scale_maximum, 8, false);
	unit_melee_damage_data->damage_reporting_info = (byte)packet->read_integer("damage-reporting-info", 8);

	return success;
}

long c_simulation_unit_melee_initiate_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_melee_initiate_event_data);
}

void c_simulation_unit_melee_initiate_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 3196, event);
	match_assert(THIS_FILE, 3197, out_minimum_required_bits);

	*out_minimum_required_bits = 2;
}

real c_simulation_unit_melee_initiate_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 3211, event);
	match_assert(THIS_FILE, 3212, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_unit_melee_initiate_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_melee_initiate_event_data const *unit_melee_initiate_data = (s_simulation_unit_melee_initiate_event_data const *)payload;

	match_assert(THIS_FILE, 3257, payload_size==sizeof(struct s_simulation_unit_melee_initiate_event_data));
	match_assert(THIS_FILE, 3258, payload);
	match_assert(THIS_FILE, 3259, packet);

	match_assert(THIS_FILE, 3261, unit_melee_initiate_data->player_melee_type>_unit_melee_player_type_none && unit_melee_initiate_data->player_melee_type<k_unit_melee_player_type_count);
	packet->write_integer("melee-type", unit_melee_initiate_data->player_melee_type, 2);
}

bool c_simulation_unit_melee_initiate_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_melee_initiate_event_data *unit_melee_initiate_data = (s_simulation_unit_melee_initiate_event_data *)payload;
	bool success = true;

	match_assert(THIS_FILE, 3277, payload_size==sizeof(struct s_simulation_unit_melee_initiate_event_data));
	match_assert(THIS_FILE, 3278, payload);
	match_assert(THIS_FILE, 3279, packet);

	unit_melee_initiate_data->player_melee_type = (short)packet->read_integer("melee-type", 2);
	success = success && unit_melee_initiate_data->player_melee_type > _unit_melee_player_type_none && unit_melee_initiate_data->player_melee_type < k_unit_melee_player_type_count;

	return success;
}

long c_simulation_vehicle_flip_event_definition::payload_size()
{
	return 0;
}

void c_simulation_vehicle_flip_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 3399, event);
	match_assert(THIS_FILE, 3400, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

real c_simulation_vehicle_flip_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 3414, event);
	match_assert(THIS_FILE, 3415, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_vehicle_flip_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 3458, payload_size==0);
	match_assert(THIS_FILE, 3459, payload==NULL);
	match_assert(THIS_FILE, 3460, packet);
}

bool c_simulation_vehicle_flip_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 3474, payload_size==0);
	match_assert(THIS_FILE, 3475, payload==NULL);
	match_assert(THIS_FILE, 3476, packet);

	return true;
}

long c_simulation_vehicle_trick_event_definition::payload_size()
{
	return sizeof(s_simulation_vehicle_trick_event_data);
}

void c_simulation_vehicle_trick_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 3599, event);
	match_assert(THIS_FILE, 3600, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

real c_simulation_vehicle_trick_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 3614, event);
	match_assert(THIS_FILE, 3615, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_vehicle_trick_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_vehicle_trick_event_data const *simulation_vehicle_trick_event_data = (s_simulation_vehicle_trick_event_data const *)payload;

	match_assert(THIS_FILE, 3660, payload_size==sizeof(s_simulation_vehicle_trick_event_data));
	match_assert(THIS_FILE, 3661, packet);

	packet->write_integer("vehicle-trick-type", simulation_vehicle_trick_event_data->vehicle_trick_type, 2);
}

bool c_simulation_vehicle_trick_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_vehicle_trick_event_data *simulation_vehicle_trick_event_data = (s_simulation_vehicle_trick_event_data *)payload;

	match_assert(THIS_FILE, 3677, payload_size==sizeof(s_simulation_vehicle_trick_event_data));
	match_assert(THIS_FILE, 3678, packet);

	simulation_vehicle_trick_event_data->vehicle_trick_type = (e_vehicle_trick_type)packet->read_integer("vehicle-trick-type", 2);

	return true;
}

long c_simulation_unit_pickup_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_pickup_event_data);
}

void c_simulation_unit_pickup_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	s_simulation_unit_pickup_event_data const *simulation_unit_pickup_event_data = (s_simulation_unit_pickup_event_data const *)event->get_payload_data();
	long required_bits = 0;

	match_assert(THIS_FILE, 3689, event);
	match_assert(THIS_FILE, 3784, out_minimum_required_bits);

	required_bits = 3;
	required_bits += simulation_definition_index_bits();
	if (simulation_unit_pickup_event_data->pickup_type == _simulation_unit_pickup_type_ammo)
	{
		required_bits += 16;
	}

	*out_minimum_required_bits = required_bits;
}

real c_simulation_unit_pickup_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 3811, event);
	match_assert(THIS_FILE, 3812, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_unit_pickup_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_pickup_event_data const *simulation_unit_pickup_event_data = (s_simulation_unit_pickup_event_data const *)payload;

	match_assert(THIS_FILE, 3868, payload_size == c_simulation_unit_pickup_event_definition::payload_size());
	match_assert(THIS_FILE, 3869, packet);

	packet->write_integer("unit-pickup-type", simulation_unit_pickup_event_data->pickup_type, 3);
	simulation_definition_index_encode_raw("unit-pickup-definition-index", packet, &simulation_unit_pickup_event_data->definition_index);
	if (simulation_unit_pickup_event_data->pickup_type == _simulation_unit_pickup_type_ammo)
	{
		packet->write_raw_data("count", &simulation_unit_pickup_event_data->count, SIZEOF_BITS(simulation_unit_pickup_event_data->count));
	}
}

bool c_simulation_unit_pickup_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_pickup_event_data *simulation_unit_pickup_event_data = (s_simulation_unit_pickup_event_data *)payload;

	match_assert(THIS_FILE, 3896, payload_size == c_simulation_unit_pickup_event_definition::payload_size());
	match_assert(THIS_FILE, 3897, packet);

	simulation_unit_pickup_event_data->pickup_type = (short)packet->read_integer("unit-pickup-type", 3);
	simulation_definition_index_decode_raw("unit-pickup-definition-index", packet, &simulation_unit_pickup_event_data->definition_index);
	if (simulation_unit_pickup_event_data->pickup_type == _simulation_unit_pickup_type_ammo)
	{
		packet->read_raw_data("count", &simulation_unit_pickup_event_data->count, SIZEOF_BITS(simulation_unit_pickup_event_data->count));
	}

	return true;
}

char const *c_simulation_unit_entity_definition::entity_type_name()
{
	return "unit";
}

long c_simulation_unit_entity_definition::update_flag_count()
{
	return k_simulation_unit_update_flag_count;
}

unsigned long c_simulation_unit_entity_definition::initial_update_mask()
{
	return FLAG(_simulation_object_update_dead_bit) |
		FLAG(_simulation_object_update_position_bit) |
		FLAG(_simulation_object_update_forward_and_up_bit) |
		FLAG(_simulation_object_update_scale_bit) |
		FLAG(_simulation_object_update_translational_velocity_bit) |
		FLAG(_simulation_object_update_angular_velocity_bit) |
		FLAG(_simulation_unit_update_control_bit) |
		FLAG(_simulation_unit_update_parent_vehicle_bit) |
		FLAG(_simulation_unit_update_first_weapon_type_bit + 0) |
		FLAG(_simulation_unit_update_first_weapon_type_bit + 1) |
		FLAG(_simulation_unit_update_first_weapon_type_bit + 2) |
		FLAG(_simulation_unit_update_first_weapon_state_bit + 0) |
		FLAG(_simulation_unit_update_first_weapon_state_bit + 1) |
		FLAG(_simulation_unit_update_first_weapon_state_bit + 2) |
		FLAG(_simulation_unit_update_grenade_counts_bit);
}

bool c_simulation_unit_entity_definition::handle_delete_object(long unit_index)
{
	return false;
}

bool c_simulation_unit_entity_definition::ensure_object_position_update_quantization_inside_bsp()
{
	return false;
}

long c_simulation_unit_enter_vehicle_event_definition::event_type()
{
	return _simulation_event_type_unit_enter_vehicle;
}

char const *c_simulation_unit_enter_vehicle_event_definition::event_type_name()
{
	return "unit-enter-vehicle";
}

long c_simulation_unit_enter_vehicle_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_unit_enter_vehicle_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_unit_enter_vehicle_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_unit_enter_vehicle_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "unit enter vehicle: relevance=%5.3f", relevance);
}

long c_simulation_unit_exit_vehicle_event_definition::event_type()
{
	return _simulation_event_type_unit_exit_vehicle;
}

char const *c_simulation_unit_exit_vehicle_event_definition::event_type_name()
{
	return "unit-exit-vehicle";
}

long c_simulation_unit_exit_vehicle_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_unit_exit_vehicle_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_unit_exit_vehicle_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_unit_exit_vehicle_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "unit exit vehicle: relevance=%5.3f", relevance);
}

long c_simulation_unit_board_vehicle_event_definition::event_type()
{
	return _simulation_event_type_unit_board_vehicle;
}

char const *c_simulation_unit_board_vehicle_event_definition::event_type_name()
{
	return "unit-board-vehicle";
}

long c_simulation_unit_board_vehicle_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_unit_board_vehicle_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_unit_board_vehicle_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_unit_board_vehicle_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "unit board vehicle: relevance=%5.3f", relevance);
}

long c_simulation_unit_grenade_initiate_event_definition::event_type()
{
	return _simulation_event_type_unit_grenade_initiate;
}

char const *c_simulation_unit_grenade_initiate_event_definition::event_type_name()
{
	return "unit-grenade-initiate";
}

long c_simulation_unit_grenade_initiate_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_unit_grenade_initiate_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_unit_grenade_initiate_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_unit_grenade_initiate_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "unit-grenade-initiate: relevance=%5.3f", relevance);
}

long c_simulation_unit_grenade_release_event_definition::event_type()
{
	return _simulation_event_type_unit_grenade_release;
}

char const *c_simulation_unit_grenade_release_event_definition::event_type_name()
{
	return "unit-grenade-release";
}

long c_simulation_unit_grenade_release_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_unit_grenade_release_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_unit_grenade_release_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_unit_grenade_release_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "unit-grenade-release: relevance=%5.3f", relevance);
}

long c_simulation_unit_melee_damage_event_definition::event_type()
{
	return _simulation_event_type_unit_melee_damage;
}

char const *c_simulation_unit_melee_damage_event_definition::event_type_name()
{
	return "unit-melee-damage";
}

long c_simulation_unit_melee_damage_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_unit_melee_damage_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_unit_melee_damage_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_unit_melee_damage_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "unit-melee-damage: relevance=%5.3f", relevance);
}

long c_simulation_unit_melee_initiate_event_definition::event_type()
{
	return _simulation_event_type_unit_melee_initiate;
}

char const *c_simulation_unit_melee_initiate_event_definition::event_type_name()
{
	return "unit-melee-initiate";
}

long c_simulation_unit_melee_initiate_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_unit_melee_initiate_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_unit_melee_initiate_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_unit_melee_initiate_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "unit-melee-initiate: relevance=%5.3f", relevance);
}

long c_simulation_vehicle_flip_event_definition::event_type()
{
	return _simulation_event_type_vehicle_flip;
}

char const *c_simulation_vehicle_flip_event_definition::event_type_name()
{
	return "vehicle-flip";
}

long c_simulation_vehicle_flip_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_vehicle_flip_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_vehicle_flip_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_vehicle_flip_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "vehicle-flip relevance=%5.3f", relevance);
}

long c_simulation_vehicle_trick_event_definition::event_type()
{
	return _simulation_event_type_vehicle_trick;
}

char const *c_simulation_vehicle_trick_event_definition::event_type_name()
{
	return "vehicle-trick";
}

long c_simulation_vehicle_trick_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_vehicle_trick_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_vehicle_trick_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_vehicle_trick_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "vehicle-trick: relevance=%5.3f", relevance);
}

long c_simulation_unit_pickup_event_definition::event_type()
{
	return _simulation_event_type_unit_pickup;
}

char const *c_simulation_unit_pickup_event_definition::event_type_name()
{
	return "unit-pickup";
}

long c_simulation_unit_pickup_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_unit_pickup_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_unit_pickup_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_unit_pickup_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "unit-pickup : relevance=%5.3f", relevance);
}

long c_simulation_unit_entity_definition::entity_type()
{
	return _simulation_entity_type_unit;
}

long c_simulation_unit_entity_definition::state_data_size()
{
	return sizeof(s_simulation_unit_state_data);
}

long c_simulation_unit_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_unit_creation_data);
}

bool c_simulation_unit_entity_definition::get_object_interpolation_data(
	long state_data_size,
	void const *state_data,
	s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_unit_state_data const *unit_state_data = (s_simulation_unit_state_data const *)state_data;

	match_assert(THIS_FILE, 776, state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 777, object_interpolation_data_out);

	*object_interpolation_data_out = unit_state_data->object_state.interpolation_data;

	return true;
}

void c_simulation_unit_entity_definition::set_object_interpolation_data(
	long state_data_size,
	void *state_data,
	s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_unit_state_data *unit_state_data = (s_simulation_unit_state_data *)state_data;

	match_assert(THIS_FILE, 791, state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 792, object_interpolation_data);

	unit_state_data->object_state.interpolation_data = *object_interpolation_data;
}

bool c_simulation_unit_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	s_simulation_unit_creation_data *unit_creation_data_a = (s_simulation_unit_creation_data *)creation_data_a;
	s_simulation_unit_creation_data *unit_creation_data_b = (s_simulation_unit_creation_data *)creation_data_b;
	bool result;

	match_assert(THIS_FILE, 953, creation_data_size==sizeof(struct s_simulation_unit_creation_data));

	result = object_creation_compare(&unit_creation_data_a->object_creation, &unit_creation_data_b->object_creation);

	return result;
}

bool c_simulation_unit_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_simulation_unit_state_data *unit_state_data_a = (s_simulation_unit_state_data *)state_data_a;
	s_simulation_unit_state_data *unit_state_data_b = (s_simulation_unit_state_data *)state_data_b;
	long weapon_index = 0;
	bool result;

	match_assert(THIS_FILE, 1675, state_data_size==sizeof(struct s_simulation_unit_state_data));

	result = object_state_compare(&unit_state_data_a->object_state, &unit_state_data_b->object_state);

	result = result && c_bitstream::compare_unit_vectors(&unit_state_data_a->desired_aiming_vector, &unit_state_data_b->desired_aiming_vector);
	unit_state_data_a->desired_aiming_vector = unit_state_data_b->desired_aiming_vector = *global_zero_vector3d;

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		result = result && c_bitstream::compare_quantized_reals(unit_state_data_a->weapons[weapon_index].age, unit_state_data_b->weapons[weapon_index].age, k_weapon_age_minimum, k_weapon_age_maximum, 7, true, false);
		unit_state_data_b->weapons[weapon_index].age = 0.0f;
		unit_state_data_a->weapons[weapon_index].age = 0.0f;
	}

	result = result && c_bitstream::compare_quantized_reals(unit_state_data_a->active_camouflage, unit_state_data_b->active_camouflage, k_active_camouflage_minimum, k_active_camouflage_maximum, 6, true, false);
	unit_state_data_b->active_camouflage = 0.0f;
	unit_state_data_a->active_camouflage = 0.0f;

	result = result && c_bitstream::compare_quantized_reals(unit_state_data_a->active_camouflage_regrowth_rate, unit_state_data_b->active_camouflage_regrowth_rate, k_active_camouflage_regrowth_minimum, k_active_camouflage_regrowth_maximum, 6, true, false);
	unit_state_data_b->active_camouflage_regrowth_rate = 0.0f;
	unit_state_data_a->active_camouflage_regrowth_rate = 0.0f;

	return result;
}
