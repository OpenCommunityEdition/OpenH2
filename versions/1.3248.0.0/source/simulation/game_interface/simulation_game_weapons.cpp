#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/effects.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_encoding.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_items.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_weapons.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_weapons.cpp"

enum
{
	k_multiplayer_weapon_state_flag_count = 4
};

/* ---------- types */

struct s_simulation_weapon_creation_data
{
	s_simulation_item_creation_data item_creation;
};

struct s_simulation_weapon_state_data
{
	s_simulation_item_state_data item_state;
	byte multiplayer_state_flags;
	short multiplayer_weapon_identifier;
	short rounds_loaded;
	short rounds_inventory;
	real age;
};

/* ---------- globals */

c_simulation_weapon_entity_definition g_simulation_weapon_entity_definition;
c_simulation_weapon_fire_event_definition g_simulation_weapon_fire_event_definition;
c_simulation_weapon_reload_event_definition g_simulation_weapon_reload_event_definition;
c_simulation_weapon_pickup_event_definition g_simulation_weapon_pickup_event_definition;
c_simulation_weapon_put_away_event_definition g_simulation_weapon_put_away_event_definition;
c_simulation_weapon_drop_event_definition g_simulation_weapon_drop_event_definition;
c_simulation_weapon_effect_event_definition g_simulation_weapon_effect_event_definition;

static real const k_weapon_update_age_min = 0.0f;
static real const k_weapon_update_age_max = 1.0f;

/* ---------- public code */

long c_simulation_weapon_entity_definition::state_data_size()
{
	return sizeof(s_simulation_weapon_state_data);
}

unsigned long c_simulation_weapon_entity_definition::initial_update_mask()
{
	return c_simulation_item_entity_definition::initial_update_mask() |
		FLAG(_simulation_weapon_update_ammo_bit) |
		FLAG(_simulation_weapon_update_multiplayer_state_bit) |
		FLAG(_simulation_weapon_update_multiplayer_weapon_identifier_bit);
}

bool c_simulation_weapon_entity_definition::get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)state_data;

	match_assert(THIS_FILE, 450, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 451, object_interpolation_data_out);

	*object_interpolation_data_out = weapon_state_data->item_state.object_state.interpolation_data;

	return true;
}

void c_simulation_weapon_entity_definition::set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_weapon_state_data *weapon_state_data = (s_simulation_weapon_state_data *)state_data;

	match_assert(THIS_FILE, 465, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 466, object_interpolation_data);

	weapon_state_data->item_state.object_state.interpolation_data = *object_interpolation_data;
}

void c_simulation_weapon_entity_definition::creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	match_assert(THIS_FILE, 486, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits();
}

void c_simulation_weapon_entity_definition::write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 523, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "weapon creation: relevance=%5.3f", relevance);
}

void c_simulation_weapon_entity_definition::update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long required_bits;

	c_simulation_item_entity_definition::update_minimum_required_bits(entity, update_data, &required_bits);
	required_bits += 3;

	if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_state_bit))
	{
		long multiplayer_state_required_bits = 18;
		required_bits = MIN(required_bits, multiplayer_state_required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit))
	{
		long multiplayer_weapon_identifier_required_bits = 19;
		required_bits = MIN(required_bits, multiplayer_weapon_identifier_required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_ammo_bit))
	{
		long ammo_required_bits = 40;
		required_bits = MIN(required_bits, ammo_required_bits);
	}

	*minimum_required_bits = required_bits;
}

void c_simulation_weapon_entity_definition::write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char object_description[1024];

	match_assert(THIS_FILE, 725, buffer);

	c_simulation_item_entity_definition::write_update_description_to_string(entity, update_data, buffer_length, buffer);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	csnzprintf(buffer, buffer_length, "weapon update:%srelevance=%5.3f:period=%d", object_description, relevance, update_period);
}

bool c_simulation_weapon_entity_definition::entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size)
{
	s_simulation_weapon_state_data *weapon_state_data_a = (s_simulation_weapon_state_data *)state_data_a;
	s_simulation_weapon_state_data *weapon_state_data_b = (s_simulation_weapon_state_data *)state_data_b;
	bool result;

	match_assert(THIS_FILE, 888, state_data_size==sizeof(struct s_simulation_weapon_state_data));

	result = c_simulation_item_entity_definition::entity_state_lossy_compare(weapon_state_data_a, weapon_state_data_b, sizeof(s_simulation_item_state_data));
	result = result && c_bitstream::compare_quantized_reals(weapon_state_data_a->age, weapon_state_data_b->age, k_weapon_update_age_min, k_weapon_update_age_max, 7, true, false);
	weapon_state_data_b->age = 0.0f;
	weapon_state_data_a->age = 0.0f;

	return result;
}

long c_simulation_weapon_fire_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_fire_event_data);
}

void c_simulation_weapon_fire_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	s_simulation_weapon_fire_event_data const *simulation_weapon_fire_event_data = (s_simulation_weapon_fire_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 993, event);
	match_assert(THIS_FILE, 958, out_minimum_required_bits);

	*out_minimum_required_bits = 6;
	*out_minimum_required_bits += simulation_definition_index_bits();
	if (simulation_weapon_fire_event_data->projectile_impact_valid)
	{
		*out_minimum_required_bits += 44;
	}
	if (simulation_weapon_fire_event_data->tracked_projectile_data_valid)
	{
		*out_minimum_required_bits += 19;
	}
}

real c_simulation_weapon_fire_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 993, event);
	match_assert(THIS_FILE, 994, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_fire_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_fire_event_data const *weapon_fire_data = (s_simulation_weapon_fire_event_data const *)payload;

	match_assert(THIS_FILE, 1042, payload_size==sizeof(struct s_simulation_weapon_fire_event_data));
	match_assert(THIS_FILE, 1043, payload);
	match_assert(THIS_FILE, 1044, packet);

	packet->write_integer("unit-inventory-index", weapon_fire_data->unit_inventory_index + 1, 3);
	simulation_definition_index_encode("weapon-definition", packet, weapon_fire_data->weapon_definition_index);
	packet->write_integer("barrel-index", weapon_fire_data->barrel_index, 1);
	packet->write_bool("proj-impact-valid", weapon_fire_data->projectile_impact_valid);
	if (weapon_fire_data->projectile_impact_valid)
	{
		packet->write_integer("obj-node-index", weapon_fire_data->impact_node_index, 8);
		simulation_write_quantized_node_space_position(packet, &weapon_fire_data->impact_position, 12);
	}
	predicted_aim_assist_encode(packet, &weapon_fire_data->predicted_aim_assist);
	packet->write_unit_vector("aiming-vector", &weapon_fire_data->aiming_vector);
	packet->write_bool("tracked-data-valid", weapon_fire_data->tracked_projectile_data_valid);
	if (weapon_fire_data->tracked_projectile_data_valid)
	{
		packet->write_integer("tracked-model-target-index", weapon_fire_data->tracked_model_target_index, 5);
		replication_entity_index_encode(packet, weapon_fire_data->tracked_entity_index);
	}
}

bool c_simulation_weapon_fire_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_simulation_weapon_fire_event_data *weapon_fire_data = (s_simulation_weapon_fire_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 1107, payload_size==sizeof(struct s_simulation_weapon_fire_event_data));
	match_assert(THIS_FILE, 1108, payload);
	match_assert(THIS_FILE, 1109, packet);

	weapon_fire_data->unit_inventory_index = packet->read_integer("unit-inventory-index", 3) - 1;
	if (weapon_fire_data->unit_inventory_index != NONE)
	{
		decode_success = decode_success && weapon_fire_data->unit_inventory_index >= 0 && weapon_fire_data->unit_inventory_index < k_maximum_weapons_per_unit;
	}
	weapon_fire_data->weapon_definition_index = simulation_definition_index_decode("weapon-definition", packet);
	weapon_fire_data->barrel_index = packet->read_integer("barrel-index", 1);
	decode_success = decode_success && weapon_fire_data->barrel_index >= 0 && weapon_fire_data->barrel_index < k_barrels_per_weapon_datum;
	weapon_fire_data->projectile_impact_valid = packet->read_bool("proj-impact-valid");
	if (weapon_fire_data->projectile_impact_valid)
	{
		weapon_fire_data->impact_node_index = (short)packet->read_integer("obj-node-index", 8);
		simulation_read_quantized_node_space_position(packet, &weapon_fire_data->impact_position, 12);
	}
	bool aim_assist_success = predicted_aim_assist_decode(packet, &weapon_fire_data->predicted_aim_assist);
	decode_success = decode_success && aim_assist_success;
	packet->read_unit_vector("aiming-vector", &weapon_fire_data->aiming_vector);
	weapon_fire_data->tracked_projectile_data_valid = packet->read_bool("tracked-data-valid");
	if (weapon_fire_data->tracked_projectile_data_valid)
	{
		weapon_fire_data->tracked_model_target_index = packet->read_integer("tracked-model-target-index", 5);
		replication_entity_index_decode(packet, &weapon_fire_data->tracked_entity_index);
	}

	return decode_success;
}

long c_simulation_weapon_reload_event_definition::payload_size()
{
	return 0;
}

void c_simulation_weapon_reload_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1800, event);
	match_assert(THIS_FILE, 1801, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

real c_simulation_weapon_reload_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1815, event);
	match_assert(THIS_FILE, 1816, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_reload_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	match_assert(THIS_FILE, 1860, payload_size==0);
	match_assert(THIS_FILE, 1861, payload==NULL);
	match_assert(THIS_FILE, 1862, packet);
}

bool c_simulation_weapon_reload_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	match_assert(THIS_FILE, 1876, payload_size==0);
	match_assert(THIS_FILE, 1877, payload==NULL);
	match_assert(THIS_FILE, 1878, packet);

	return true;
}

long c_simulation_weapon_drop_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_drop_event_data);
}

void c_simulation_weapon_drop_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2005, event);
	match_assert(THIS_FILE, 2006, out_minimum_required_bits);

	*out_minimum_required_bits = 4;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_weapon_drop_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2028, event);
	match_assert(THIS_FILE, 2029, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_drop_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_drop_event_data const *weapon_drop_data = (s_simulation_weapon_drop_event_data const *)payload;

	match_assert(THIS_FILE, 2078, payload_size==sizeof(struct s_simulation_weapon_drop_event_data));
	match_assert(THIS_FILE, 2079, payload);
	match_assert(THIS_FILE, 2080, packet);

	packet->write_integer("unit-weapon-set-index", weapon_drop_data->unit_weapon_set_index, 1);
	packet->write_integer("unit-inventory-index", weapon_drop_data->unit_inventory_index, 3);
	simulation_definition_index_encode("weapon-definition", packet, weapon_drop_data->weapon_definition_index);
}

bool c_simulation_weapon_drop_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_simulation_weapon_drop_event_data *weapon_drop_data = (s_simulation_weapon_drop_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 2104, payload_size==sizeof(struct s_simulation_weapon_drop_event_data));
	match_assert(THIS_FILE, 2105, payload);
	match_assert(THIS_FILE, 2106, packet);

	weapon_drop_data->unit_weapon_set_index = (short)packet->read_integer("unit-weapon-set-index", 1);
	weapon_drop_data->unit_inventory_index = (short)packet->read_integer("unit-inventory-index", 3);
	weapon_drop_data->weapon_definition_index = simulation_definition_index_decode("weapon-definition", packet);
	decode_success = decode_success && weapon_drop_data->unit_weapon_set_index >= 0 && weapon_drop_data->unit_weapon_set_index < k_unit_weapon_set_count;
	decode_success = decode_success && weapon_drop_data->unit_inventory_index >= 0 && weapon_drop_data->unit_inventory_index < k_maximum_weapons_per_unit;

	return decode_success;
}

long c_simulation_weapon_put_away_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_put_away_event_data);
}

void c_simulation_weapon_put_away_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2268, event);
	match_assert(THIS_FILE, 2269, out_minimum_required_bits);

	*out_minimum_required_bits = 4;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_weapon_put_away_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2291, event);
	match_assert(THIS_FILE, 2292, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_put_away_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_put_away_event_data const *weapon_put_away_data = (s_simulation_weapon_put_away_event_data const *)payload;

	match_assert(THIS_FILE, 2341, payload_size==sizeof(struct s_simulation_weapon_put_away_event_data));
	match_assert(THIS_FILE, 2342, payload);
	match_assert(THIS_FILE, 2343, packet);

	packet->write_integer("unit-weapon-set-index", weapon_put_away_data->unit_weapon_set_index, 1);
	packet->write_integer("unit-inventory-index", weapon_put_away_data->unit_inventory_index, 3);
	simulation_definition_index_encode("weapon-definition", packet, weapon_put_away_data->weapon_definition_index);
}

bool c_simulation_weapon_put_away_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_simulation_weapon_put_away_event_data *weapon_put_away_data = (s_simulation_weapon_put_away_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 2367, payload_size==sizeof(struct s_simulation_weapon_put_away_event_data));
	match_assert(THIS_FILE, 2368, payload);
	match_assert(THIS_FILE, 2369, packet);

	weapon_put_away_data->unit_weapon_set_index = (short)packet->read_integer("unit-weapon-set-index", 1);
	weapon_put_away_data->unit_inventory_index = (short)packet->read_integer("unit-inventory-index", 3);
	weapon_put_away_data->weapon_definition_index = simulation_definition_index_decode("weapon-definition", packet);
	decode_success = decode_success && weapon_put_away_data->unit_weapon_set_index >= 0 && weapon_put_away_data->unit_weapon_set_index < k_unit_weapon_set_count;
	decode_success = decode_success && weapon_put_away_data->unit_inventory_index >= 0 && weapon_put_away_data->unit_inventory_index < k_maximum_weapons_per_unit;

	return decode_success;
}

long c_simulation_weapon_pickup_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_pickup_event_data);
}

void c_simulation_weapon_pickup_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2533, event);
	match_assert(THIS_FILE, 2534, out_minimum_required_bits);

	*out_minimum_required_bits = 14;
}

real c_simulation_weapon_pickup_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2551, event);
	match_assert(THIS_FILE, 2552, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_pickup_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_pickup_event_data const *weapon_pickup_data = (s_simulation_weapon_pickup_event_data const *)payload;
	s_unit_weapon_set const *weapon_set = &weapon_pickup_data->current_weapon_set;

	match_assert(THIS_FILE, 2602, payload_size==sizeof(struct s_simulation_weapon_pickup_event_data));
	match_assert(THIS_FILE, 2603, payload);
	match_assert(THIS_FILE, 2604, packet);

	match_assert(THIS_FILE, 2606, weapon_set->weapon_indices[_unit_weapon_set_primary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_primary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2607, weapon_set->weapon_indices[_unit_weapon_set_secondary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_secondary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_secondary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2608, weapon_pickup_data->unit_add_weapon_mode>=0 && weapon_pickup_data->unit_add_weapon_mode<k_unit_add_weapon_modes_count);

	packet->write_integer("weapon-set-identifier", weapon_set->set_identifier + 1, 5);
	packet->write_integer("primary-weapon-index", weapon_set->weapon_indices[_unit_weapon_set_primary] + 1, 3);
	packet->write_integer("secondary-weapon-index", weapon_set->weapon_indices[_unit_weapon_set_secondary] + 1, 3);
	packet->write_integer("add-weapon-type", weapon_pickup_data->unit_add_weapon_mode, 3);
}

bool c_simulation_weapon_pickup_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_simulation_weapon_pickup_event_data *weapon_pickup_data = (s_simulation_weapon_pickup_event_data *)payload;
	s_unit_weapon_set *weapon_set = &weapon_pickup_data->current_weapon_set;
	bool decode_success = true;

	match_assert(THIS_FILE, 2632, payload_size==sizeof(struct s_simulation_weapon_pickup_event_data));
	match_assert(THIS_FILE, 2633, payload);
	match_assert(THIS_FILE, 2634, packet);

	weapon_set->set_identifier = (short)(packet->read_integer("weapon-set-identifier", 5) - 1);
	weapon_set->weapon_indices[_unit_weapon_set_primary] = (char)(packet->read_integer("primary-weapon-index", 3) - 1);
	weapon_set->weapon_indices[_unit_weapon_set_secondary] = (char)(packet->read_integer("secondary-weapon-index", 3) - 1);
	weapon_pickup_data->unit_add_weapon_mode = (e_weapon_addition_method)packet->read_integer("add-weapon-type", 3);
	decode_success = decode_success && (weapon_set->weapon_indices[_unit_weapon_set_primary] == NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary] >= 0 && weapon_set->weapon_indices[_unit_weapon_set_primary] < k_maximum_weapons_per_unit));
	decode_success = decode_success && (weapon_set->weapon_indices[_unit_weapon_set_secondary] == NONE || (weapon_set->weapon_indices[_unit_weapon_set_secondary] >= 0 && weapon_set->weapon_indices[_unit_weapon_set_secondary] < k_maximum_weapons_per_unit));
	decode_success = decode_success && weapon_pickup_data->unit_add_weapon_mode >= 0 && weapon_pickup_data->unit_add_weapon_mode < k_unit_add_weapon_modes_count;

	return decode_success;
}

long c_simulation_weapon_effect_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_effect_event_data);
}

void c_simulation_weapon_effect_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2859, event);
	match_assert(THIS_FILE, 2860, out_minimum_required_bits);

	*out_minimum_required_bits = 37;
}

real c_simulation_weapon_effect_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2876, event);
	match_assert(THIS_FILE, 2877, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_effect_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_effect_event_data const *weapon_effect_data = (s_simulation_weapon_effect_event_data const *)payload;

	match_assert(THIS_FILE, 2925, payload_size==sizeof(struct s_simulation_weapon_effect_event_data));
	match_assert(THIS_FILE, 2926, payload);
	match_assert(THIS_FILE, 2927, packet);

	packet->write_integer("weapon-effect-type", weapon_effect_data->effect_type, 1);
	simulation_write_quantized_position(packet, &weapon_effect_data->position, 12, true);
}

bool c_simulation_weapon_effect_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_simulation_weapon_effect_event_data *weapon_effect_data = (s_simulation_weapon_effect_event_data *)payload;
	bool decode_successful = true;

	match_assert(THIS_FILE, 2945, payload_size==sizeof(struct s_simulation_weapon_effect_event_data));
	match_assert(THIS_FILE, 2946, payload);
	match_assert(THIS_FILE, 2947, packet);

	weapon_effect_data->effect_type = packet->read_integer("weapon-effect-type", 1);
	simulation_read_quantized_position(packet, &weapon_effect_data->position, 12);
	decode_successful = decode_successful && IN_RANGE(weapon_effect_data->effect_type, _simulation_weapon_effect_type_bomb_explode, k_simulation_weapon_effect_type_count - 1);

	return decode_successful;
}

char const *c_simulation_weapon_entity_definition::entity_type_name()
{
	return "weapon";
}

long c_simulation_weapon_entity_definition::update_flag_count()
{
	return k_simulation_weapon_update_flag_count;
}

bool c_simulation_weapon_entity_definition::object_required_to_join_game(long weapon_index)
{
	return true;
}

bool c_simulation_weapon_entity_definition::handle_delete_object(long weapon_index)
{
	return false;
}

bool c_simulation_weapon_entity_definition::promote_object_to_authority(long weapon_index)
{
	return true;
}

bool c_simulation_weapon_entity_definition::entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_entity_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	c_simulation_item_entity_definition::rotate_entity_indices(entity);
}

long c_simulation_weapon_fire_event_definition::event_type()
{
	return _simulation_event_type_weapon_fire;
}

char const *c_simulation_weapon_fire_event_definition::event_type_name()
{
	return "weapon-fire";
}

long c_simulation_weapon_fire_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_weapon_fire_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_fire_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_fire_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon fire : relevance=%5.3f", relevance);
}

long c_simulation_weapon_reload_event_definition::event_type()
{
	return _simulation_event_type_weapon_reload;
}

char const *c_simulation_weapon_reload_event_definition::event_type_name()
{
	return "weapon-reload";
}

long c_simulation_weapon_reload_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_weapon_reload_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_reload_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_reload_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-reload: relevance=%5.3f", relevance);
}

long c_simulation_weapon_drop_event_definition::event_type()
{
	return _simulation_event_type_weapon_drop;
}

char const *c_simulation_weapon_drop_event_definition::event_type_name()
{
	return "weapon-drop";
}

long c_simulation_weapon_drop_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_weapon_drop_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_drop_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_drop_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-drop : relevance=%5.3f", relevance);
}

long c_simulation_weapon_put_away_event_definition::event_type()
{
	return _simulation_event_type_weapon_put_away;
}

char const *c_simulation_weapon_put_away_event_definition::event_type_name()
{
	return "weapon-put-away";
}

long c_simulation_weapon_put_away_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_weapon_put_away_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_put_away_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_put_away_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-put-away : relevance=%5.3f", relevance);
}

long c_simulation_weapon_pickup_event_definition::event_type()
{
	return _simulation_event_type_weapon_pickup;
}

char const *c_simulation_weapon_pickup_event_definition::event_type_name()
{
	return "weapon-pickup";
}

long c_simulation_weapon_pickup_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_weapon_pickup_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_pickup_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_pickup_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-pickup : relevance=%5.3f", relevance);
}

long c_simulation_weapon_effect_event_definition::event_type()
{
	return _simulation_event_type_weapon_effect;
}

char const *c_simulation_weapon_effect_event_definition::event_type_name()
{
	return "weapon-effect";
}

long c_simulation_weapon_effect_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_weapon_effect_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_effect_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_effect_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-effect : relevance=%5.3f", relevance);
}

long c_simulation_weapon_entity_definition::entity_type()
{
	return _simulation_entity_type_weapon;
}

long c_simulation_weapon_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_weapon_creation_data);
}

long c_simulation_weapon_entity_definition::create_object(long creation_data_size, void const *creation_data, unsigned long *initial_update_mask, long initial_state_data_size, void const *initial_state_data)
{
	s_simulation_weapon_creation_data const *weapon_creation_data = (s_simulation_weapon_creation_data const *)creation_data;
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)initial_state_data;
	long weapon_index = NONE;

	match_assert(THIS_FILE, 306, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 307, initial_state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 308, creation_data);
	match_assert(THIS_FILE, 309, initial_state_data);

	weapon_index = c_simulation_item_entity_definition::create_object(sizeof(s_simulation_item_creation_data), weapon_creation_data, initial_update_mask, sizeof(s_simulation_item_state_data), weapon_state_data);

	return weapon_index;
}

bool c_simulation_weapon_entity_definition::entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size)
{
	s_simulation_weapon_creation_data *weapon_creation_data_a = (s_simulation_weapon_creation_data *)creation_data_a;
	s_simulation_weapon_creation_data *weapon_creation_data_b = (s_simulation_weapon_creation_data *)creation_data_b;
	bool result;

	match_assert(THIS_FILE, 592, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));

	result = c_simulation_item_entity_definition::entity_creation_lossy_compare(weapon_creation_data_a, weapon_creation_data_b, sizeof(s_simulation_item_creation_data));

	return result;
}
