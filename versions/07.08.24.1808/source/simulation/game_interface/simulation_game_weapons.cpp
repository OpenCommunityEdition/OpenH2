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

#define THIS_FILE "..\\simulation\\game_interface\\simulation_game_weapons.cpp"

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

long c_simulation_weapon_entity_definition::entity_type()
{
	return _simulation_entity_type_weapon;
}

char const *c_simulation_weapon_entity_definition::entity_type_name()
{
	return "weapon";
}

long c_simulation_weapon_entity_definition::state_data_size()
{
	return sizeof(s_simulation_weapon_state_data);
}

long c_simulation_weapon_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_weapon_creation_data);
}

long c_simulation_weapon_entity_definition::update_flag_count()
{
	return k_simulation_weapon_update_flag_count;
}

unsigned long c_simulation_weapon_entity_definition::initial_update_mask()
{
	return c_simulation_item_entity_definition::initial_update_mask() |
		FLAG(_simulation_weapon_update_ammo_bit) |
		FLAG(_simulation_weapon_update_multiplayer_state_bit) |
		FLAG(_simulation_weapon_update_multiplayer_weapon_identifier_bit);
}

bool c_simulation_weapon_entity_definition::object_required_to_join_game(long weapon_index)
{
	return true;
}

void c_simulation_weapon_entity_definition::build_object_creation_data(long weapon_index, long creation_data_size, void *creation_data)
{
	s_simulation_weapon_creation_data *weapon_creation_data = (s_simulation_weapon_creation_data *)creation_data;

	match_assert(THIS_FILE, 136, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 137, creation_data);

	csmemset(weapon_creation_data, 0, sizeof(s_simulation_weapon_creation_data));
	c_simulation_item_entity_definition::build_object_creation_data(weapon_index, sizeof(s_simulation_item_creation_data), weapon_creation_data);
}

bool c_simulation_weapon_entity_definition::build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data)
{
	s_simulation_weapon_creation_data const *weapon_creation_data = (s_simulation_weapon_creation_data const *)creation_data;
	s_simulation_weapon_state_data *weapon_baseline_state_data = (s_simulation_weapon_state_data *)baseline_state_data;
	bool baseline_valid = false;

	match_assert(THIS_FILE, 157, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 158, baseline_state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 159, creation_data);
	match_assert(THIS_FILE, 160, baseline_state_data);

	csmemset(weapon_baseline_state_data, 0, sizeof(s_simulation_weapon_state_data));
	if (c_simulation_item_entity_definition::build_baseline_state_data(sizeof(s_simulation_item_creation_data), weapon_creation_data, sizeof(s_simulation_item_state_data), weapon_baseline_state_data))
	{
		weapon_baseline_state_data->multiplayer_state_flags = 0;
		weapon_baseline_state_data->multiplayer_weapon_identifier = NONE;
		baseline_valid = true;
	}

	return baseline_valid;
}

unsigned long c_simulation_weapon_entity_definition::handle_object_update(long weapon_index, unsigned long update_mask, long state_data_size, void *state_data)
{
	s_simulation_weapon_state_data *weapon_state_data = (s_simulation_weapon_state_data *)state_data;
	weapon_datum *weapon = weapon_get(weapon_index);
	unsigned long valid_update_mask = 0;

	match_assert(THIS_FILE, 186, (update_mask & ~MASK(k_simulation_weapon_update_flag_count))==0);
	match_assert(THIS_FILE, 187, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 188, state_data);

	unsigned long item_update_mask = update_mask & MASK(k_simulation_item_update_flag_count);
	valid_update_mask |= c_simulation_item_entity_definition::handle_object_update(weapon_index, item_update_mask, sizeof(s_simulation_item_state_data), weapon_state_data);

	if (weapon_get_multiplayer_type(weapon_index) != _weapon_multiplayer_type_none)
	{
		if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_state_bit))
		{
			byte multiplayer_state_flags = 0;
			for (long flag_index = 0; flag_index < k_multiplayer_weapon_state_flag_count; flag_index++)
			{
				SET_BIT(multiplayer_state_flags, flag_index, weapon->weapon.flags.test((e_weapon_flags)(_weapon_game_engine_first_bit + flag_index)));
			}

			if (weapon_state_data->multiplayer_state_flags != multiplayer_state_flags)
			{
				weapon_state_data->multiplayer_state_flags = multiplayer_state_flags;
				SET_BIT(valid_update_mask, _simulation_weapon_update_multiplayer_state_bit, true);
			}
		}

		if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit))
		{
			if (weapon_state_data->multiplayer_weapon_identifier != weapon->weapon.multiplayer_weapon_identifier)
			{
				weapon_state_data->multiplayer_weapon_identifier = weapon->weapon.multiplayer_weapon_identifier;
				SET_BIT(valid_update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit, true);
			}
		}
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_ammo_bit))
	{
		struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		bool age_updated = false;
		bool force_update = !weapon_can_be_fired(weapon_index);

		if (weapon_state_data->age != weapon->weapon.age || force_update)
		{
			weapon_state_data->age = weapon->weapon.age;
			SET_BIT(valid_update_mask, _simulation_weapon_update_ammo_bit, true);
			age_updated = true;
		}

		if (weapon_definition->weapon.magazines.count > 0)
		{
			weapon_magazine *primary_magazine = &weapon->weapon.magazines[0];

			if (weapon_state_data->rounds_loaded != primary_magazine->rounds_loaded ||
				weapon_state_data->rounds_inventory != primary_magazine->rounds_inventory ||
				age_updated ||
				force_update)
			{
				weapon_state_data->age = weapon->weapon.age;
				weapon_state_data->rounds_loaded = primary_magazine->rounds_loaded;
				weapon_state_data->rounds_inventory = primary_magazine->rounds_inventory;
				SET_BIT(valid_update_mask, _simulation_weapon_update_ammo_bit, true);
			}
		}
	}

	return valid_update_mask;
}

long c_simulation_weapon_entity_definition::create_object(long creation_data_size, void const *creation_data, unsigned long *initial_update_mask, long initial_state_data_size, void const *initial_state_data)
{
	s_simulation_weapon_creation_data const *weapon_creation_data = (s_simulation_weapon_creation_data const *)creation_data;
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)initial_state_data;
	long weapon_index = NONE;

	match_assert(THIS_FILE, 272, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 273, initial_state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 274, creation_data);
	match_assert(THIS_FILE, 275, initial_state_data);

	weapon_index = c_simulation_item_entity_definition::create_object(sizeof(s_simulation_item_creation_data), weapon_creation_data, initial_update_mask, sizeof(s_simulation_item_state_data), weapon_state_data);

	return weapon_index;
}

bool c_simulation_weapon_entity_definition::handle_delete_object(long weapon_index)
{
	return false;
}

void c_simulation_weapon_entity_definition::apply_object_update(long weapon_index, unsigned long update_mask, long state_data_size, void const *state_data)
{
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)state_data;
	weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 305, update_mask!=0);
	match_assert(THIS_FILE, 306, (update_mask & ~MASK(k_simulation_weapon_update_flag_count))==0);
	match_assert(THIS_FILE, 307, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 308, state_data);

	unsigned long item_update_mask;
	if ((item_update_mask = update_mask & MASK(k_simulation_item_update_flag_count)) != 0)
	{
		c_simulation_item_entity_definition::apply_object_update(weapon_index, item_update_mask, sizeof(s_simulation_item_state_data), weapon_state_data);
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_state_bit) || TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit))
	{
		if (weapon_get_multiplayer_type(weapon_index) != _weapon_multiplayer_type_none)
		{
			if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_state_bit))
			{
				for (long flag_index = 0; flag_index < k_multiplayer_weapon_state_flag_count; flag_index++)
				{
					weapon->weapon.flags.set((e_weapon_flags)(_weapon_game_engine_first_bit + flag_index), TEST_BIT(weapon_state_data->multiplayer_state_flags, flag_index));
				}
			}

			if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit))
			{
				if (weapon->weapon.multiplayer_weapon_identifier != weapon_state_data->multiplayer_weapon_identifier)
				{
					if (weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit))
					{
						game_engine_multiplayer_weapon_deregister(weapon_index);
					}
					else
					{
						match_assert(THIS_FILE, 345, weapon->weapon.multiplayer_weapon_identifier==NONE);
					}

					if (weapon_state_data->multiplayer_weapon_identifier != NONE)
					{
						game_engine_multiplayer_weapon_register(weapon_index, weapon_state_data->multiplayer_weapon_identifier);
					}

					if (weapon->weapon.multiplayer_weapon_identifier != weapon_state_data->multiplayer_weapon_identifier)
					{
						NETWORK_EVENT(_network_event_level_error, ("simulation:objects: weapon entity [0x%08x] object [0x%08x] receiving multiplayer update and failed to set weapon identifier properly, expected [%d] instead it is set to [%d]", weapon->object.simulation_entity_index, weapon_index, weapon_state_data->multiplayer_weapon_identifier, weapon->weapon.multiplayer_weapon_identifier));
					}
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: weapon entity [0x%08x] object [0x%08x] receiving multiplayer updates but it is not a multiplayer weapon", weapon->object.simulation_entity_index, weapon_index));
		}
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_ammo_bit))
	{
		struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		match_assert(THIS_FILE, 375, weapon_definition);

		weapon->weapon.age = weapon_state_data->age;
		if (weapon_definition->weapon.magazines.count > 0)
		{
			weapon_magazine *primary_magazine = &weapon->weapon.magazines[0];
			weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, 0, weapon_magazine_definition);

			if (weapon_state_data->rounds_loaded > magazine_definition->rounds_loaded_maximum ||
				weapon_state_data->rounds_inventory > magazine_definition->rounds_inventory_maximum)
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:objects: weapon entity [0x%08x] object [0x%08x], attempting to set rounds loaded/inventroy over maximum", weapon->object.simulation_entity_index, weapon_index));
			}
			else
			{
				primary_magazine->rounds_loaded = weapon_state_data->rounds_loaded;
				primary_magazine->rounds_inventory = weapon_state_data->rounds_inventory;
			}
		}
	}
}

bool c_simulation_weapon_entity_definition::promote_object_to_authority(long weapon_index)
{
	return true;
}

bool c_simulation_weapon_entity_definition::get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)state_data;

	match_assert(THIS_FILE, 416, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 417, object_interpolation_data_out);

	*object_interpolation_data_out = weapon_state_data->item_state.object_state.interpolation_data;

	return true;
}

void c_simulation_weapon_entity_definition::set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_weapon_state_data *weapon_state_data = (s_simulation_weapon_state_data *)state_data;

	match_assert(THIS_FILE, 431, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 432, object_interpolation_data);

	weapon_state_data->item_state.object_state.interpolation_data = *object_interpolation_data;
}

bool c_simulation_weapon_entity_definition::entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_entity_definition::creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	match_assert(THIS_FILE, 452, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits();
}

void c_simulation_weapon_entity_definition::write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 489, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "weapon creation: relevance=%5.3f", relevance);
}

void c_simulation_weapon_entity_definition::entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet)
{
	s_simulation_weapon_creation_data const *weapon_creation_data = (s_simulation_weapon_creation_data const *)creation_data;

	match_assert(THIS_FILE, 507, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 508, creation_data);
	match_assert(THIS_FILE, 509, packet);

	packet->push_structure("weapon-create", NONE, 0);
	c_simulation_item_entity_definition::entity_creation_encode(sizeof(s_simulation_item_creation_data), weapon_creation_data, telemetry_data, packet);
	packet->pop_structure("weapon-create", NONE);
}

bool c_simulation_weapon_entity_definition::entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet)
{
	s_simulation_weapon_creation_data *weapon_creation_data = (s_simulation_weapon_creation_data *)creation_data;

	match_assert(THIS_FILE, 530, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 531, creation_data);
	match_assert(THIS_FILE, 532, packet);

	packet->push_structure("weapon-create", NONE, 0);
	bool item_success = c_simulation_item_entity_definition::entity_creation_decode(sizeof(s_simulation_item_creation_data), weapon_creation_data, packet);
	packet->pop_structure("weapon-create", NONE);

	bool decode_success = !packet->overflowed();
	decode_success = decode_success && item_success;

	return decode_success;
}

bool c_simulation_weapon_entity_definition::entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size)
{
	s_simulation_weapon_creation_data *weapon_creation_data_a = (s_simulation_weapon_creation_data *)creation_data_a;
	s_simulation_weapon_creation_data *weapon_creation_data_b = (s_simulation_weapon_creation_data *)creation_data_b;
	bool result;

	match_assert(THIS_FILE, 556, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));

	result = c_simulation_item_entity_definition::entity_creation_lossy_compare(weapon_creation_data_a, weapon_creation_data_b, sizeof(s_simulation_item_creation_data));

	return result;
}

void c_simulation_weapon_entity_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	c_simulation_item_entity_definition::rotate_entity_indices(entity);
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

	match_assert(THIS_FILE, 689, buffer);

	c_simulation_item_entity_definition::write_update_description_to_string(entity, update_data, buffer_length, buffer);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	csnzprintf(buffer, buffer_length, "weapon update:%srelevance=%5.3f:period=%d", object_description, relevance, update_period);
}

bool c_simulation_weapon_entity_definition::entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)state_data;
	bool wrote_update = false;

	match_assert(THIS_FILE, 719, update_mask!=0);
	match_assert(THIS_FILE, 720, (update_mask & ~MASK(k_simulation_weapon_update_flag_count))==0);
	match_assert(THIS_FILE, 721, update_mask_written);
	match_assert(THIS_FILE, 722, *update_mask_written==0);
	match_assert(THIS_FILE, 723, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 724, state_data);
	match_assert(THIS_FILE, 725, packet);

	packet->push_structure("weapon-update", NONE, 0);

	unsigned long item_update_mask = update_mask & MASK(k_simulation_item_update_flag_count);
	long item_must_leave_space_bits = must_leave_space_bits + (k_simulation_weapon_update_flag_count - k_simulation_item_update_flag_count);
	if (item_update_encode(initial_update, item_update_mask, update_mask_written, &weapon_state_data->item_state, packet, item_must_leave_space_bits))
	{
		c_entity_update_encode_helper update;
		long first_update_flag = k_simulation_item_update_flag_count;
		long update_flag_count = k_simulation_weapon_update_flag_count - first_update_flag;
		unsigned long weapon_update_mask = (MASK(update_flag_count) << first_update_flag) & update_mask;

		if (update.make_room_for_update(packet, must_leave_space_bits, first_update_flag, update_flag_count, weapon_update_mask))
		{
			if (update.write_component_header(_simulation_weapon_update_multiplayer_state_bit, "multiplayer-state-exists"))
			{
				packet->write_integer("multiplayer-state-flags", weapon_state_data->multiplayer_state_flags, 4);
			}
			update.finish_component();

			if (update.write_component_header(_simulation_weapon_update_multiplayer_weapon_identifier_bit, "multiplayer-team-exists"))
			{
				packet->write_integer("multiplayer-team-index", weapon_state_data->multiplayer_weapon_identifier + 1, 5);
			}
			update.finish_component();

			if (update.write_component_header(_simulation_weapon_update_ammo_bit, "weapon-ammo-exists"))
			{
				packet->write_integer("rounds-loaded", weapon_state_data->rounds_loaded, 8);
				packet->write_integer("rounds-inventory", weapon_state_data->rounds_inventory, 11);
				packet->write_quantized_real("age", weapon_state_data->age, k_weapon_update_age_min, k_weapon_update_age_max, 7, true);
			}
			update.finish_component();

			update.finish_update(update_mask_written);
			wrote_update = true;
		}
	}

	packet->pop_structure("weapon-update", NONE);

	return wrote_update;
}

bool c_simulation_weapon_entity_definition::entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet)
{
	s_simulation_weapon_state_data *weapon_state_data = (s_simulation_weapon_state_data *)state_data;
	bool decode_success = true;

	match_assert(THIS_FILE, 796, update_mask);
	match_assert(THIS_FILE, 797, *update_mask==0);
	match_assert(THIS_FILE, 798, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 799, state_data);
	match_assert(THIS_FILE, 800, packet);

	packet->push_structure("weapon-update", NONE, 0);

	bool item_success = item_update_decode(initial_update, update_mask, &weapon_state_data->item_state, packet);
	decode_success = decode_success && item_success;

	bandwidth_profiler_record_push(_bandwidth_usage_type_weapon, packet);

	if (packet->read_bool("multiplayer-state-exists"))
	{
		weapon_state_data->multiplayer_state_flags = (byte)packet->read_integer("multiplayer-state-flags", 4);
		SET_BIT(*update_mask, _simulation_weapon_update_multiplayer_state_bit, true);
	}

	if (packet->read_bool("multiplayer-team-exists"))
	{
		weapon_state_data->multiplayer_weapon_identifier = (short)(packet->read_integer("multiplayer-team-index", 5) - 1);
		SET_BIT(*update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit, true);

		if (weapon_state_data->multiplayer_weapon_identifier != NONE)
		{
			decode_success = decode_success && weapon_state_data->multiplayer_weapon_identifier >= 0 && weapon_state_data->multiplayer_weapon_identifier < k_multiplayer_maximum_weapon_identifiers;
		}
	}

	if (packet->read_bool("weapon-ammo-exists"))
	{
		weapon_state_data->rounds_loaded = (short)packet->read_integer("rounds-loaded", 8);
		weapon_state_data->rounds_inventory = (short)packet->read_integer("rounds-inventory", 11);
		weapon_state_data->age = packet->read_quantized_real("age", k_weapon_update_age_min, k_weapon_update_age_max, 7, true);
		SET_BIT(*update_mask, _simulation_weapon_update_ammo_bit, true);
	}

	packet->pop_structure("weapon-update", NONE);
	bandwidth_profiler_record_pop(_bandwidth_usage_type_weapon, packet);

	decode_success = decode_success && !packet->overflowed();

	return decode_success;
}

bool c_simulation_weapon_entity_definition::entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size)
{
	s_simulation_weapon_state_data *weapon_state_data_a = (s_simulation_weapon_state_data *)state_data_a;
	s_simulation_weapon_state_data *weapon_state_data_b = (s_simulation_weapon_state_data *)state_data_b;
	bool result;

	match_assert(THIS_FILE, 851, state_data_size==sizeof(struct s_simulation_weapon_state_data));

	result = c_simulation_item_entity_definition::entity_state_lossy_compare(weapon_state_data_a, weapon_state_data_b, sizeof(s_simulation_item_state_data));
	result = result && c_bitstream::compare_quantized_reals(weapon_state_data_a->age, weapon_state_data_b->age, k_weapon_update_age_min, k_weapon_update_age_max, 7, true, false);
	weapon_state_data_b->age = 0.0f;
	weapon_state_data_a->age = 0.0f;

	return result;
}

long c_simulation_weapon_fire_event_definition::event_type()
{
	return _simulation_event_type_weapon_fire;
}

char const *c_simulation_weapon_fire_event_definition::event_type_name()
{
	return "weapon-fire";
}

long c_simulation_weapon_fire_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_fire_event_data);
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

void c_simulation_weapon_fire_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	s_simulation_weapon_fire_event_data const *simulation_weapon_fire_event_data = (s_simulation_weapon_fire_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 922, event);
	match_assert(THIS_FILE, 921, out_minimum_required_bits);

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

	match_assert(THIS_FILE, 955, event);
	match_assert(THIS_FILE, 956, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_fire_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon fire : relevance=%5.3f", relevance);
}

void c_simulation_weapon_fire_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_fire_event_data const *weapon_fire_data = (s_simulation_weapon_fire_event_data const *)payload;

	match_assert(THIS_FILE, 1003, payload_size==sizeof(struct s_simulation_weapon_fire_event_data));
	match_assert(THIS_FILE, 1004, payload);
	match_assert(THIS_FILE, 1005, packet);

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

	match_assert(THIS_FILE, 1051, payload_size==sizeof(struct s_simulation_weapon_fire_event_data));
	match_assert(THIS_FILE, 1052, payload);
	match_assert(THIS_FILE, 1053, packet);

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

bool c_simulation_weapon_fire_event_definition::apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_fire_event_data const *weapon_fire_data = (s_simulation_weapon_fire_event_data const *)payload;
	bool handled = false;

	match_assert(THIS_FILE, 1106, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 1107, entity_reference_indices);
	match_assert(THIS_FILE, 1108, payload_size==sizeof(struct s_simulation_weapon_fire_event_data));
	match_assert(THIS_FILE, 1109, payload);

	long reference_object_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (reference_object_index != NONE)
	{
		e_object_type object_type = object_get_type(reference_object_index);
		long gunner_unit_index = NONE;
		long weapon_index = NONE;

		if (object_type == _object_type_weapon)
		{
			weapon_index = reference_object_index;
		}
		else if (FLAG(object_type) & _object_mask_unit)
		{
			if (weapon_fire_data->unit_inventory_index >= 0 && weapon_fire_data->unit_inventory_index < k_maximum_weapons_per_unit)
			{
				unit_datum *unit = unit_get(reference_object_index);

				if (unit->object.damage_flags.test(_object_dead_bit))
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-fire event referred to entity 0x%08X unit 0x%08X that is currently dead", entity_reference_indices[0], reference_object_index));
				}
				else
				{
					weapon_index = unit->unit.weapon_object_indices[weapon_fire_data->unit_inventory_index];
					gunner_unit_index = unit->unit.weapon_control_unit_index != NONE ? unit->unit.weapon_control_unit_index : reference_object_index;

					if (weapon_index == NONE)
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-fire entity 0x%08X unit 0x%08X inventory index %d has no weapon", entity_reference_indices[0], reference_object_index, weapon_fire_data->unit_inventory_index));
					}
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-fire event referred to entity [0x%08X] unit [0x%08X] with invalid inventory index [%d]", entity_reference_indices[0], reference_object_index, weapon_fire_data->unit_inventory_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-fire event referred to entity [0x%08X] with object [0x%08X] type %d (not a unit or weapon)", entity_reference_indices[0], reference_object_index, object_type));
		}

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_fire_data->weapon_definition_index == weapon->definition_index)
			{
				if (weapon_fire_data->barrel_index >= 0 && weapon_fire_data->barrel_index < match_assert_return(THIS_FILE, 1171, weapon_definition)->weapon.barrels.count)
				{
					if (gunner_unit_index != NONE)
					{
						unit_datum *gunner_unit = unit_get(gunner_unit_index);
						s_aim_assist_targeting_result reconstructed_aim_assist;

						aim_assist_targeting_clear(&reconstructed_aim_assist);
						simulation_game_reconstruct_predicted_aim_assist(&weapon_fire_data->predicted_aim_assist, &reconstructed_aim_assist);
						if ((reconstructed_aim_assist.primary_autoaim_level > 0.0f || reconstructed_aim_assist.secondary_autoaim_level > 0.0f) && reconstructed_aim_assist.object_index != NONE)
						{
							match_vassert(THIS_FILE, 1188, sizeof(gunner_unit->unit.aim_assist_data)==sizeof(reconstructed_aim_assist), "sizeof(gunner_unit->unit.aim_assist_data)==sizeof(reconstructed_aim_assist)");
							csmemcpy(&gunner_unit->unit.aim_assist_data, &reconstructed_aim_assist, sizeof(reconstructed_aim_assist));
						}

						weapon_barrel_definition *weapon_barrel_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.barrels, weapon_fire_data->barrel_index, ::weapon_barrel_definition);
						if (weapon_barrel_definition->flags.test(_weapon_barrel_fires_locked_projectiles_bit) && weapon_fire_data->tracked_projectile_data_valid)
						{
							reference_object_index = simulation_object_get_replicated_object_from_entity(weapon_fire_data->tracked_entity_index);
							long tracked_object_index = reference_object_index;

							if (tracked_object_index == NONE)
							{
								NETWORK_EVENT(_network_event_level_warning, ("simulation:weapons: weapon fire event referred to entity [0x%08X] that has no object index", weapon_fire_data->tracked_entity_index));
							}
							else if (weapon_fire_data->tracked_model_target_index == NONE)
							{
								NETWORK_EVENT(_network_event_level_error, ("simulation:weapons: weapon-fire event received with invalid model target data (%s)", object_describe(weapon_index)));
							}
							else
							{
								weapon->weapon.tracked_model_target_index = (char)weapon_fire_data->tracked_model_target_index;
								weapon->weapon.tracked_object_index = tracked_object_index;
							}
						}
						else if (weapon_fire_data->tracked_projectile_data_valid)
						{
							NETWORK_EVENT(_network_event_level_error, ("simulation:weapons: weapon-fire event received with tracking data for a non-tracking weapon (%s)", object_describe(weapon_index)));
						}

						if (weapon_fire_data->projectile_impact_valid)
						{
							if (entity_reference_indices[1] == NONE)
							{
								NETWORK_EVENT(_network_event_level_warning, ("simulation:weapon: weapon fire w/impact entity index should be valid but is not?"));
							}
							else
							{
								long projectile_impact_object_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);

								if (projectile_impact_object_index == NONE)
								{
									NETWORK_EVENT(_network_event_level_warning, ("simulation:weapon: weapon fire w/impact referred to entity 0x%08X without an object", entity_reference_indices[1]));
								}
								else
								{
									long object_node_matrices_count = 0;
									real_matrix4x3 *object_node_matrices = object_get_node_matrices(projectile_impact_object_index, &object_node_matrices_count);

									if (weapon_fire_data->impact_node_index < 0 || weapon_fire_data->impact_node_index >= object_node_matrices_count)
									{
										NETWORK_EVENT(_network_event_level_warning, ("simulation:weapon: out of range node index for object 0x%08X node index 0x%08X", projectile_impact_object_index, weapon_fire_data->impact_node_index));
									}
									else
									{
										s_aim_assist_targeting_result *aim_assist = &gunner_unit->unit.aim_assist_data;

										match_assert(THIS_FILE, 1256, !TEST_BIT(aim_assist->flags, _aim_assist_targeting_result_predicted_projectile_impact_position_valid_bit));
										matrix4x3_transform_point(&object_node_matrices[weapon_fire_data->impact_node_index], &weapon_fire_data->impact_position, &aim_assist->aiming_point);
										SET_BIT(aim_assist->flags, _aim_assist_targeting_result_predicted_projectile_impact_position_valid_bit, true);
									}
								}
							}
						}

						unit_set_aiming_vector(gunner_unit_index, &weapon_fire_data->aiming_vector);

						NETWORK_EVENT(_network_event_level_verbose, ("simulation:weapon: weapon-fire apply %s %s 0x%08X gunner 0x%08X player 0x%08X predicted: paim %.2f saim %.2f at entity 0x%08X actual: paim %.2f saim %.2f at object 0x%08X",
							game_is_predicted() ? "predicted" : "authority",
							tag_name_strip_path(tag_get_name(weapon->definition_index)),
							weapon_index,
							gunner_unit_index,
							gunner_unit->unit.player_index,
							weapon_fire_data->predicted_aim_assist.primary_autoaim_level,
							weapon_fire_data->predicted_aim_assist.secondary_autoaim_level,
							weapon_fire_data->predicted_aim_assist.entity_index,
							reconstructed_aim_assist.primary_autoaim_level,
							reconstructed_aim_assist.secondary_autoaim_level,
							reconstructed_aim_assist.object_index));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_verbose, ("simulation:weapon: weapon-fire apply %s %s 0x%08X unowned weapon", game_is_predicted() ? "predicted" : "authority", tag_name_strip_path(tag_get_name(weapon->definition_index)), weapon_index));
					}

					weapon_barrel_fire(weapon_index, (short)weapon_fire_data->barrel_index);
					weapon_barrel_recover(weapon_index, (short)weapon_fire_data->barrel_index);
					weapon_barrel_increase_error(weapon_index, weapon_fire_data->barrel_index);
					weapon_fire_barrels(weapon_index);

					if (gunner_unit_index != NONE && weapon_fire_data->projectile_impact_valid)
					{
						unit_datum *gunner_unit = unit_get(gunner_unit_index);
						s_aim_assist_targeting_result *aim_assist = &gunner_unit->unit.aim_assist_data;

						SET_BIT(aim_assist->flags, _aim_assist_targeting_result_predicted_projectile_impact_position_valid_bit, false);
					}

					handled = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-fire no such barrel on weapon [0x%08X] definition [0x%08X] %s ([%d] barrels, specified invalid barrel [%d])", weapon_index, weapon->definition_index, tag_name_strip_path(tag_get_name(weapon->definition_index)), weapon_definition->weapon.barrels.count, weapon_fire_data->barrel_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-fire weapon 0x%08X definition 0x%08X %s didn't match specified definition 0x%08X", weapon_index, weapon->definition_index, tag_name_strip_path(tag_get_name(weapon->definition_index)), weapon_fire_data->weapon_definition_index));
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-fire event referred to entity 0x%08X without an object", entity_reference_indices[0]));
	}

	return handled;
}

long c_simulation_weapon_reload_event_definition::event_type()
{
	return _simulation_event_type_weapon_reload;
}

char const *c_simulation_weapon_reload_event_definition::event_type_name()
{
	return "weapon-reload";
}

long c_simulation_weapon_reload_event_definition::payload_size()
{
	return 0;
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

void c_simulation_weapon_reload_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1384, event);
	match_assert(THIS_FILE, 1385, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

real c_simulation_weapon_reload_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1399, event);
	match_assert(THIS_FILE, 1400, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_reload_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-reload: relevance=%5.3f", relevance);
}

void c_simulation_weapon_reload_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	match_assert(THIS_FILE, 1443, payload_size==0);
	match_assert(THIS_FILE, 1444, payload==NULL);
	match_assert(THIS_FILE, 1445, packet);
}

bool c_simulation_weapon_reload_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	match_assert(THIS_FILE, 1458, payload_size==0);
	match_assert(THIS_FILE, 1459, payload==NULL);
	match_assert(THIS_FILE, 1460, packet);

	return true;
}

bool c_simulation_weapon_reload_event_definition::apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload)
{
	bool handled = false;

	match_assert(THIS_FILE, 1477, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 1478, entity_reference_indices);
	match_assert(THIS_FILE, 1479, payload_size==0);
	match_assert(THIS_FILE, 1480, payload==NULL);

	long unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (unit_index != NONE)
	{
		e_object_type object_type = object_get_type(unit_index);

		if (FLAG(object_type) & _object_mask_unit)
		{
			unit_datum *unit = unit_get(unit_index);

			if (unit->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-reload event for dead unit 0x%08X", unit_index));
			}
			else
			{
				unit_action_submit(unit_index, _unit_action_primary_weapon_primary_reload);
				unit_action_submit(unit_index, _unit_action_secondary_weapon_primary_reload);
				simulation_action_unit_reload(unit_index);
				handled = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-reload event referred to entity [0x%08X] with object [0x%08X] type %d (not a unit)", entity_reference_indices[0], unit_index, object_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-reload event referred to entity 0x%08X without an object", entity_reference_indices[0]));
	}

	return handled;
}

long c_simulation_weapon_drop_event_definition::event_type()
{
	return _simulation_event_type_weapon_drop;
}

char const *c_simulation_weapon_drop_event_definition::event_type_name()
{
	return "weapon-drop";
}

long c_simulation_weapon_drop_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_drop_event_data);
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

void c_simulation_weapon_drop_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1576, event);
	match_assert(THIS_FILE, 1577, out_minimum_required_bits);

	*out_minimum_required_bits = 4;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_weapon_drop_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1599, event);
	match_assert(THIS_FILE, 1600, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_drop_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-drop : relevance=%5.3f", relevance);
}

void c_simulation_weapon_drop_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_drop_event_data const *weapon_drop_data = (s_simulation_weapon_drop_event_data const *)payload;

	match_assert(THIS_FILE, 1648, payload_size==sizeof(struct s_simulation_weapon_drop_event_data));
	match_assert(THIS_FILE, 1649, payload);
	match_assert(THIS_FILE, 1650, packet);

	packet->write_integer("unit-weapon-set-index", weapon_drop_data->unit_weapon_set_index, 1);
	packet->write_integer("unit-inventory-index", weapon_drop_data->unit_inventory_index, 3);
	simulation_definition_index_encode("weapon-definition", packet, weapon_drop_data->weapon_definition_index);
}

bool c_simulation_weapon_drop_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_simulation_weapon_drop_event_data *weapon_drop_data = (s_simulation_weapon_drop_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 1673, payload_size==sizeof(struct s_simulation_weapon_drop_event_data));
	match_assert(THIS_FILE, 1674, payload);
	match_assert(THIS_FILE, 1675, packet);

	weapon_drop_data->unit_weapon_set_index = (short)packet->read_integer("unit-weapon-set-index", 1);
	weapon_drop_data->unit_inventory_index = (short)packet->read_integer("unit-inventory-index", 3);
	weapon_drop_data->weapon_definition_index = simulation_definition_index_decode("weapon-definition", packet);
	decode_success = decode_success && weapon_drop_data->unit_weapon_set_index >= 0 && weapon_drop_data->unit_weapon_set_index < k_unit_weapon_set_count;
	decode_success = decode_success && weapon_drop_data->unit_inventory_index >= 0 && weapon_drop_data->unit_inventory_index < k_maximum_weapons_per_unit;

	return decode_success;
}

bool c_simulation_weapon_drop_event_definition::apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_drop_event_data const *weapon_drop_data = (s_simulation_weapon_drop_event_data const *)payload;
	bool handled = false;

	match_assert(THIS_FILE, 1703, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 1704, entity_reference_indices);
	match_assert(THIS_FILE, 1705, payload_size==sizeof(struct s_simulation_weapon_drop_event_data));
	match_assert(THIS_FILE, 1706, payload);

	long unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (unit_index != NONE)
	{
		e_object_type object_type = object_get_type(unit_index);

		if (FLAG(object_type) & _object_mask_unit)
		{
			unit_datum *unit = unit_get(unit_index);
			bool primary_weapon = weapon_drop_data->unit_weapon_set_index == _unit_weapon_set_primary;

			match_assert(THIS_FILE, 1720, weapon_drop_data->unit_weapon_set_index>=0 && weapon_drop_data->unit_weapon_set_index<k_unit_weapon_set_count);
			match_assert(THIS_FILE, 1721, weapon_drop_data->unit_inventory_index>=0 && weapon_drop_data->unit_inventory_index<k_maximum_weapons_per_unit);

			if (unit->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop event for dead unit 0x%08X inventory index %d", unit_index, weapon_drop_data->unit_inventory_index));
			}
			else if (weapon_drop_data->unit_inventory_index == unit->unit.current_weapon_set.weapon_indices[weapon_drop_data->unit_weapon_set_index])
			{
				long weapon_index = unit->unit.weapon_object_indices[weapon_drop_data->unit_inventory_index];

				if (weapon_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_index);

					if (weapon_drop_data->weapon_definition_index == weapon->definition_index)
					{
						unit_action_submit(unit_index, primary_weapon ? _unit_action_primary_weapon_drop : _unit_action_secondary_weapon_drop);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop unit 0x%08X with incorrect %s weapon type in inventory index %d (0x%08X != 0x%08X)", unit_index, primary_weapon ? "primary" : "secondary", weapon_drop_data->unit_inventory_index, weapon_drop_data->weapon_definition_index, weapon->definition_index));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop unit 0x%08X without a weapon in inventory index %d", unit_index, weapon_drop_data->unit_inventory_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop unit 0x%08X with invalid %s inventory index %d (current %d)", unit_index, primary_weapon ? "primary" : "secondary", weapon_drop_data->unit_inventory_index, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-drop event referred to entity [0x%08X] with object [0x%08X] type %d (not a unit)", entity_reference_indices[0], unit_index, object_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop event referred to entity 0x%08X without an object", entity_reference_indices[0]));
	}

	return handled;
}

long c_simulation_weapon_put_away_event_definition::event_type()
{
	return _simulation_event_type_weapon_put_away;
}

char const *c_simulation_weapon_put_away_event_definition::event_type_name()
{
	return "weapon-put-away";
}

long c_simulation_weapon_put_away_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_put_away_event_data);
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

void c_simulation_weapon_put_away_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1826, event);
	match_assert(THIS_FILE, 1827, out_minimum_required_bits);

	*out_minimum_required_bits = 4;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_weapon_put_away_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1849, event);
	match_assert(THIS_FILE, 1850, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_put_away_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-put-away : relevance=%5.3f", relevance);
}

void c_simulation_weapon_put_away_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_put_away_event_data const *weapon_put_away_data = (s_simulation_weapon_put_away_event_data const *)payload;

	match_assert(THIS_FILE, 1898, payload_size==sizeof(struct s_simulation_weapon_put_away_event_data));
	match_assert(THIS_FILE, 1899, payload);
	match_assert(THIS_FILE, 1900, packet);

	packet->write_integer("unit-weapon-set-index", weapon_put_away_data->unit_weapon_set_index, 1);
	packet->write_integer("unit-inventory-index", weapon_put_away_data->unit_inventory_index, 3);
	simulation_definition_index_encode("weapon-definition", packet, weapon_put_away_data->weapon_definition_index);
}

bool c_simulation_weapon_put_away_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_simulation_weapon_put_away_event_data *weapon_put_away_data = (s_simulation_weapon_put_away_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 1923, payload_size==sizeof(struct s_simulation_weapon_put_away_event_data));
	match_assert(THIS_FILE, 1924, payload);
	match_assert(THIS_FILE, 1925, packet);

	weapon_put_away_data->unit_weapon_set_index = (short)packet->read_integer("unit-weapon-set-index", 1);
	weapon_put_away_data->unit_inventory_index = (short)packet->read_integer("unit-inventory-index", 3);
	weapon_put_away_data->weapon_definition_index = simulation_definition_index_decode("weapon-definition", packet);
	decode_success = decode_success && weapon_put_away_data->unit_weapon_set_index >= 0 && weapon_put_away_data->unit_weapon_set_index < k_unit_weapon_set_count;
	decode_success = decode_success && weapon_put_away_data->unit_inventory_index >= 0 && weapon_put_away_data->unit_inventory_index < k_maximum_weapons_per_unit;

	return decode_success;
}

bool c_simulation_weapon_put_away_event_definition::apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_put_away_event_data const *weapon_put_away_data = (s_simulation_weapon_put_away_event_data const *)payload;
	bool handled = false;

	match_assert(THIS_FILE, 1954, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 1955, entity_reference_indices);
	match_assert(THIS_FILE, 1956, payload_size==sizeof(struct s_simulation_weapon_put_away_event_data));
	match_assert(THIS_FILE, 1957, payload);

	long unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (unit_index != NONE)
	{
		e_object_type object_type = object_get_type(unit_index);

		if (FLAG(object_type) & _object_mask_unit)
		{
			unit_datum *unit = unit_get(unit_index);
			bool primary_weapon = weapon_put_away_data->unit_weapon_set_index == _unit_weapon_set_primary;

			match_assert(THIS_FILE, 1972, weapon_put_away_data->unit_weapon_set_index>=0 && weapon_put_away_data->unit_weapon_set_index<k_unit_weapon_set_count);
			match_assert(THIS_FILE, 1973, weapon_put_away_data->unit_inventory_index>=0 && weapon_put_away_data->unit_inventory_index<k_maximum_weapons_per_unit);

			if (unit->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away event for dead unit 0x%08X inventory index %d", unit_index, weapon_put_away_data->unit_inventory_index));
			}
			else if (weapon_put_away_data->unit_inventory_index == unit->unit.current_weapon_set.weapon_indices[weapon_put_away_data->unit_weapon_set_index])
			{
				long weapon_index = unit->unit.weapon_object_indices[weapon_put_away_data->unit_inventory_index];

				if (weapon_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_index);

					if (weapon_put_away_data->weapon_definition_index == weapon->definition_index)
					{
						unit_put_away_weapon(unit_index, weapon_put_away_data->unit_weapon_set_index, false);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away unit 0x%08X with incorrect %s weapon type in inventory index %d (0x%08X != 0x%08X)", unit_index, primary_weapon ? "primary" : "secondary", weapon_put_away_data->unit_inventory_index, weapon_put_away_data->weapon_definition_index, weapon->definition_index));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away unit 0x%08X without a weapon in inventory index %d", unit_index, weapon_put_away_data->unit_inventory_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away unit 0x%08X with invalid %s inventory index %d (current %d)", unit_index, primary_weapon ? "primary" : "secondary", weapon_put_away_data->unit_inventory_index, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-put-away event referred to entity [0x%08X] with object [0x%08X] type %d (not a unit)", entity_reference_indices[0], unit_index, object_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away event referred to entity 0x%08X without an object", entity_reference_indices[0]));
	}

	return handled;
}

long c_simulation_weapon_pickup_event_definition::event_type()
{
	return _simulation_event_type_weapon_pickup;
}

char const *c_simulation_weapon_pickup_event_definition::event_type_name()
{
	return "weapon-pickup";
}

long c_simulation_weapon_pickup_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_pickup_event_data);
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

void c_simulation_weapon_pickup_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2078, event);
	match_assert(THIS_FILE, 2079, out_minimum_required_bits);

	*out_minimum_required_bits = 14;
}

real c_simulation_weapon_pickup_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2096, event);
	match_assert(THIS_FILE, 2097, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_pickup_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-pickup : relevance=%5.3f", relevance);
}

void c_simulation_weapon_pickup_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_pickup_event_data const *weapon_pickup_data = (s_simulation_weapon_pickup_event_data const *)payload;
	s_unit_weapon_set const *weapon_set = &weapon_pickup_data->current_weapon_set;

	match_assert(THIS_FILE, 2146, payload_size==sizeof(struct s_simulation_weapon_pickup_event_data));
	match_assert(THIS_FILE, 2147, payload);
	match_assert(THIS_FILE, 2148, packet);

	match_assert(THIS_FILE, 2150, weapon_set->weapon_indices[_unit_weapon_set_primary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_primary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2151, weapon_set->weapon_indices[_unit_weapon_set_secondary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_secondary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_secondary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2152, weapon_pickup_data->unit_add_weapon_mode>=0 && weapon_pickup_data->unit_add_weapon_mode<k_unit_add_weapon_modes_count);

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

	match_assert(THIS_FILE, 2175, payload_size==sizeof(struct s_simulation_weapon_pickup_event_data));
	match_assert(THIS_FILE, 2176, payload);
	match_assert(THIS_FILE, 2177, packet);

	weapon_set->set_identifier = (short)(packet->read_integer("weapon-set-identifier", 5) - 1);
	weapon_set->weapon_indices[_unit_weapon_set_primary] = (char)(packet->read_integer("primary-weapon-index", 3) - 1);
	weapon_set->weapon_indices[_unit_weapon_set_secondary] = (char)(packet->read_integer("secondary-weapon-index", 3) - 1);
	weapon_pickup_data->unit_add_weapon_mode = (e_weapon_addition_method)packet->read_integer("add-weapon-type", 3);
	decode_success = decode_success && (weapon_set->weapon_indices[_unit_weapon_set_primary] == NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary] >= 0 && weapon_set->weapon_indices[_unit_weapon_set_primary] < k_maximum_weapons_per_unit));
	decode_success = decode_success && (weapon_set->weapon_indices[_unit_weapon_set_secondary] == NONE || (weapon_set->weapon_indices[_unit_weapon_set_secondary] >= 0 && weapon_set->weapon_indices[_unit_weapon_set_secondary] < k_maximum_weapons_per_unit));
	decode_success = decode_success && weapon_pickup_data->unit_add_weapon_mode >= 0 && weapon_pickup_data->unit_add_weapon_mode < k_unit_add_weapon_modes_count;

	return decode_success;
}

bool c_simulation_weapon_pickup_event_definition::apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_pickup_event_data const *weapon_pickup_data = (s_simulation_weapon_pickup_event_data const *)payload;
	bool handled = false;

	match_assert(THIS_FILE, 2206, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 2207, entity_reference_indices);
	match_assert(THIS_FILE, 2208, payload_size==sizeof(struct s_simulation_weapon_pickup_event_data));
	match_assert(THIS_FILE, 2209, payload);

	long unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	long weapon_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);
	if (unit_index != NONE && weapon_index != NONE)
	{
		e_object_type object1_type = object_get_type(unit_index);
		e_object_type object2_type = object_get_type(weapon_index);

		if ((FLAG(object1_type) & _object_mask_unit) && (FLAG(object2_type) & _object_mask_weapon))
		{
			unit_datum *unit = unit_get(unit_index);
			weapon_datum *weapon = weapon_get(weapon_index);

			if (!unit->object.damage_flags.test(_object_dead_bit) && weapon->item.ignore_object_index != unit_index)
			{
				if (!weapon->item.flags.test(_item_in_unit_inventory_bit))
				{
					if (csmemcmp(&unit->unit.current_weapon_set, &weapon_pickup_data->current_weapon_set, sizeof(s_unit_weapon_set)) == 0)
					{
						unit_weapon_pickup_result pickup_result;

						if (unit_can_pickup_weapon(unit_index, weapon_index, &pickup_result))
						{
							bool must_be_readied = false;

							switch (weapon_pickup_data->unit_add_weapon_mode)
							{
							case _unit_add_weapon_as_primary_weapon:
								must_be_readied = pickup_result.can_pick_up[_unit_weapon_set_primary];
								break;
							case _unit_add_weapon_swap_for_primary_weapon:
								must_be_readied = pickup_result.can_swap_for_current[_unit_weapon_set_primary];
								break;
							case _unit_add_weapon_as_secondary_weapon:
								must_be_readied = pickup_result.can_pick_up[_unit_weapon_set_secondary];
								break;
							case _unit_add_weapon_swap_for_secondary_weapon:
								must_be_readied = pickup_result.can_swap_for_current[_unit_weapon_set_secondary];
								break;
							}

							if (must_be_readied)
							{
								if (distance_squared3d(&unit->object.bounding_sphere_center, &weapon->object.bounding_sphere_center) < 4.0f)
								{
									unit_action_request request;

									csmemset(&request, 0, sizeof(request));
									request.type = _unit_action_weapon_pickup;
									request.weapon_pickup.weapon_index = weapon_index;
									request.weapon_pickup.add_weapon_mode = (short)weapon_pickup_data->unit_add_weapon_mode;
									if (unit_action_submit(unit_index, &request))
									{
										handled = true;
									}
									else
									{
										NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-pickup unit [0x%08X] weapon [0x%08X] failed to add weapon to inventory (mode %d)", unit_index, weapon_index, weapon_pickup_data->unit_add_weapon_mode));
									}
								}
								else
								{
									NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X failed distance sanity check", unit_index, weapon_index));
								}
							}
							else
							{
								NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X pickup rejected (add-weapon mode %d)", unit_index, weapon_index, weapon_pickup_data->unit_add_weapon_mode));
							}
						}
						else
						{
							NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X unit_can_pickup_weapon failed (unknown reason)", unit_index, weapon_index));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X inventories differ (#%d %d/%d != #%d %d/%d)",
							unit_index,
							weapon_index,
							unit->unit.current_weapon_set.set_identifier,
							unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary],
							unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary],
							weapon_pickup_data->current_weapon_set.set_identifier,
							weapon_pickup_data->current_weapon_set.weapon_indices[_unit_weapon_set_primary],
							weapon_pickup_data->current_weapon_set.weapon_indices[_unit_weapon_set_secondary]));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X is already owned by unit 0x%08X", unit_index, weapon_index, weapon->item.inventory_unit_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X but unit is already dead", unit_index, weapon_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-pickup event referred to entities [0x%08X]/[0x%08X] with objects [0x%08x]/[0x%08X] types %d/%d (not a unit and a weapon)", entity_reference_indices[0], entity_reference_indices[1], unit_index, weapon_index, object1_type, object2_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup event referred to entities 0x%08X/0x%08X without objects (0x%08x/0x%08X)", entity_reference_indices[0], entity_reference_indices[1], unit_index, weapon_index));
	}

	return handled;
}

long c_simulation_weapon_effect_event_definition::event_type()
{
	return _simulation_event_type_weapon_effect;
}

char const *c_simulation_weapon_effect_event_definition::event_type_name()
{
	return "weapon-effect";
}

long c_simulation_weapon_effect_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_effect_event_data);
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

void c_simulation_weapon_effect_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2387, event);
	match_assert(THIS_FILE, 2388, out_minimum_required_bits);

	*out_minimum_required_bits = 37;
}

real c_simulation_weapon_effect_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2404, event);
	match_assert(THIS_FILE, 2405, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_effect_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-effect : relevance=%5.3f", relevance);
}

void c_simulation_weapon_effect_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_simulation_weapon_effect_event_data const *weapon_effect_data = (s_simulation_weapon_effect_event_data const *)payload;

	match_assert(THIS_FILE, 2452, payload_size==sizeof(struct s_simulation_weapon_effect_event_data));
	match_assert(THIS_FILE, 2453, payload);
	match_assert(THIS_FILE, 2454, packet);

	packet->write_integer("weapon-effect-type", weapon_effect_data->effect_type, 1);
	simulation_write_quantized_position(packet, &weapon_effect_data->position, 12, true);
}

bool c_simulation_weapon_effect_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_simulation_weapon_effect_event_data *weapon_effect_data = (s_simulation_weapon_effect_event_data *)payload;
	bool decode_successful = true;

	match_assert(THIS_FILE, 2471, payload_size==sizeof(struct s_simulation_weapon_effect_event_data));
	match_assert(THIS_FILE, 2472, payload);
	match_assert(THIS_FILE, 2473, packet);

	weapon_effect_data->effect_type = packet->read_integer("weapon-effect-type", 1);
	simulation_read_quantized_position(packet, &weapon_effect_data->position, 12);
	decode_successful = decode_successful && IN_RANGE(weapon_effect_data->effect_type, _simulation_weapon_effect_type_bomb_explode, k_simulation_weapon_effect_type_count - 1);

	return decode_successful;
}

bool c_simulation_weapon_effect_event_definition::apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_effect_event_data const *weapon_effect_data = (s_simulation_weapon_effect_event_data const *)payload;
	bool handled = false;
	long weapon_index;

	match_assert(THIS_FILE, 2494, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 2495, entity_reference_indices);
	match_assert(THIS_FILE, 2496, payload_size==sizeof(struct s_simulation_weapon_effect_event_data));
	match_assert(THIS_FILE, 2497, payload);

	weapon_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (weapon_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-effect event referred to entities 0x%08X without an object (0x%08x)", entity_reference_indices[0], weapon_index));
	}
	else if (weapon_get_multiplayer_type(weapon_index) != _weapon_multiplayer_type_ctf_flag)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-effect event weapon index is not correct type 0x%08X", weapon_index));
	}
	else
	{
		s_game_globals *globals = scenario_get_game_globals();
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);

		match_assert(THIS_FILE, 2516, multiplayer_globals);

		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);

		match_assert(THIS_FILE, 2517, runtime_data);

		s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&runtime_data->multiplayer_constants, 0, s_multiplayer_constants);
		long effect_definition_index = NONE;

		switch (weapon_effect_data->effect_type)
		{
		case _simulation_weapon_effect_type_bomb_explode:
			effect_definition_index = constants->bomb_explode_effect.index;
			break;
		case _simulation_weapon_effect_type_bomb_defuse:
			effect_definition_index = constants->bomb_defuse_effect.index;
			break;
		default:
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-effect event had an invalid effect type (0x%08x)", weapon_effect_data->effect_type));
			break;
		}

		if (effect_definition_index != NONE)
		{
			real_point3d origin = weapon_effect_data->position;
			real_vector3d forward = *global_up3d;
			s_effect_vector effect_vectors[5];

			effect_vectors[0].position = effect_vectors[1].position = effect_vectors[2].position = effect_vectors[3].position = effect_vectors[4].position = origin;
			effect_vectors[0].forward = *global_up3d;
			effect_vectors[1].forward = *global_down3d;
			effect_vectors[2].forward = *global_up3d;
			negate_vector3d(&forward, &effect_vectors[3].forward);
			effect_vectors[4].forward = forward;
			effect_vectors[0].name = _string_id_forward;
			effect_vectors[1].name = _string_id_gravity;
			effect_vectors[2].name = _string_id_up;
			effect_vectors[3].name = _string_id_backward;
			effect_vectors[4].name = _string_id_root;
			effect_new_unattached_from_markers_lite(effect_definition_index, NULL, NUMBEROF(effect_vectors), effect_vectors, _effect_deterministic);
		}
	}

	return handled;
}
