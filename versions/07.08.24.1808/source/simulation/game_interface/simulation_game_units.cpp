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

#define THIS_FILE "..\\simulation\\game_interface\\simulation_game_units.cpp"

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

long c_simulation_unit_entity_definition::entity_type()
{
	return _simulation_entity_type_unit;
}

char const *c_simulation_unit_entity_definition::entity_type_name()
{
	return "unit";
}

long c_simulation_unit_entity_definition::state_data_size()
{
	return sizeof(s_simulation_unit_state_data);
}

long c_simulation_unit_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_unit_creation_data);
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

bool c_simulation_unit_entity_definition::object_required_to_join_game(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return !unit->object.damage_flags.test(_object_dead_bit);
}

void c_simulation_unit_entity_definition::build_object_creation_data(
	long unit_index,
	long creation_data_size,
	void *creation_data)
{
	s_simulation_unit_creation_data *unit_creation_data = (s_simulation_unit_creation_data *)creation_data;
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 184, creation_data_size==sizeof(struct s_simulation_unit_creation_data));
	match_assert(THIS_FILE, 185, creation_data);

	csmemset(unit_creation_data, 0, sizeof(s_simulation_unit_creation_data));
	object_build_creation_data(unit_index, &unit_creation_data->object_creation);
	player_appearance_initialize(&unit_creation_data->player_appearance);
	if (unit->unit.player_index != NONE)
	{
		player_datum *player = player_get(unit->unit.player_index);
		unit_creation_data->player_appearance = player->configuration.appearance;
	}
	unit_creation_data->team_index = unit->unit.team_index;
}

bool c_simulation_unit_entity_definition::build_baseline_state_data(
	long creation_data_size,
	void const *creation_data,
	long baseline_state_data_size,
	void *baseline_state_data)
{
	s_simulation_unit_creation_data const *unit_creation_data = (s_simulation_unit_creation_data const *)creation_data;
	s_simulation_unit_state_data *unit_baseline_state_data = (s_simulation_unit_state_data *)baseline_state_data;
	bool baseline_valid = false;

	match_assert(THIS_FILE, 217, creation_data_size==sizeof(struct s_simulation_unit_creation_data));
	match_assert(THIS_FILE, 218, baseline_state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 219, creation_data);
	match_assert(THIS_FILE, 220, baseline_state_data);

	csmemset(unit_baseline_state_data, 0, sizeof(s_simulation_unit_state_data));
	if (object_build_baseline_state_data(&unit_creation_data->object_creation, &unit_baseline_state_data->object_state))
	{
		unit_baseline_state_data->controlling_player_absolute_index = NONE;
		unit_baseline_state_data->controlling_simulation_actor_index = NONE;
		unit_baseline_state_data->parent_vehicle_entity_index = NONE;
		unit_baseline_state_data->parent_seat_index = NONE;
		unit_baseline_state_data->desired_aiming_vector = unit_baseline_state_data->object_state.forward;
		unit_baseline_state_data->desired_weapon_set.set_identifier = NONE;
		unit_baseline_state_data->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
		unit_baseline_state_data->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;

		for (long weapon_num = 0; weapon_num < NUMBEROF(unit_baseline_state_data->weapons); weapon_num++)
		{
			unit_baseline_state_data->weapons[weapon_num].weapon_definition_index = NONE;
			unit_baseline_state_data->weapons[weapon_num].multiplayer_weapon_identifier = NONE;
		}

		if (unit_creation_data->object_creation.object_definition_index != NONE)
		{
			unit_definition *unit_definition = unit_definition_get(unit_creation_data->object_creation.object_definition_index);

			if (unit_definition->unit.grenade_type >= 0 && unit_definition->unit.grenade_type < k_unit_grenade_types_count && unit_definition->unit.grenade_count >= 0)
			{
				unit_baseline_state_data->grenade_counts[unit_definition->unit.grenade_type] = (char)unit_definition->unit.grenade_count;
			}
		}

		baseline_valid = true;
	}

	return baseline_valid;
}

unsigned long c_simulation_unit_entity_definition::handle_object_update(
	long unit_index,
	unsigned long update_mask,
	long state_data_size,
	void *state_data)
{
	s_simulation_unit_state_data *unit_state_data = (s_simulation_unit_state_data *)state_data;
	unit_datum *unit = unit_get(unit_index);
	unsigned long valid_update_mask = 0;
	unsigned long object_update_mask;

	match_assert(THIS_FILE, 281, (update_mask & ~MASK(k_simulation_unit_update_flag_count))==0);
	match_assert(THIS_FILE, 282, state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 283, state_data);

	object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	valid_update_mask |= object_handle_update(unit_index, object_update_mask, &unit_state_data->object_state);

	if (TEST_BIT(update_mask, _simulation_unit_update_control_bit))
	{
		short player_absolute_index = NONE;
		short simulation_actor_index = (short)unit->unit.simulation_actor_index;

		if (unit->unit.player_index != NONE)
		{
			player_absolute_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index);
		}

		if (player_absolute_index != NONE && simulation_actor_index != NONE)
		{
			NETWORK_EVENT(_network_event_level_error, ("unit [0x%08X] is controlled by both player [0x%08X] and simulation actor [0x%08X]", unit_index, unit->unit.player_index, unit->unit.simulation_actor_index));
		}
		else if (unit_state_data->controlling_player_absolute_index != player_absolute_index || unit_state_data->controlling_simulation_actor_index != simulation_actor_index)
		{
			unit_state_data->controlling_player_absolute_index = player_absolute_index;
			unit_state_data->controlling_simulation_actor_index = simulation_actor_index;
			SET_BIT(valid_update_mask, _simulation_unit_update_control_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_parent_vehicle_bit))
	{
		long parent_entity_index = NONE;
		short parent_seat_index = NONE;

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			parent_entity_index = simulation_object_get_authoritative_entity(unit->object.parent_object_index);
			if (parent_entity_index != NONE)
			{
				parent_seat_index = unit->unit.parent_seat_index;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("unit [0x%08X] is riding in vehicle [0x%08X] with no entity", unit_index, unit->object.parent_object_index));
			}
		}

		if (unit_state_data->parent_vehicle_entity_index != parent_entity_index || unit_state_data->parent_seat_index != parent_seat_index)
		{
			unit_state_data->parent_vehicle_entity_index = parent_entity_index;
			unit_state_data->parent_seat_index = parent_seat_index;
			SET_BIT(valid_update_mask, _simulation_unit_update_parent_vehicle_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_desired_aiming_vector_bit))
	{
		if (!(realcmp(unit_state_data->desired_aiming_vector.i, unit->unit.desired_aiming_vector.i) &&
			realcmp(unit_state_data->desired_aiming_vector.j, unit->unit.desired_aiming_vector.j) &&
			realcmp(unit_state_data->desired_aiming_vector.k, unit->unit.desired_aiming_vector.k)))
		{
			unit_state_data->desired_aiming_vector = unit->unit.desired_aiming_vector;
			SET_BIT(valid_update_mask, _simulation_unit_update_desired_aiming_vector_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_desired_weapon_bit))
	{
		if (csmemcmp(&unit_state_data->desired_weapon_set, &unit->unit.desired_weapon_set, sizeof(s_unit_weapon_set)) != 0)
		{
			csmemcpy(&unit_state_data->desired_weapon_set, &unit->unit.desired_weapon_set, sizeof(s_unit_weapon_set));
			SET_BIT(valid_update_mask, _simulation_unit_update_desired_weapon_bit, true);
		}
	}

	for (long weapon_num = 0; weapon_num < NUMBEROF(unit_state_data->weapons); weapon_num++)
	{
		if (TEST_BIT(update_mask, _simulation_unit_update_first_weapon_type_bit + weapon_num) ||
			TEST_BIT(update_mask, _simulation_unit_update_first_weapon_state_bit + weapon_num))
		{
			long weapon_object_index = unit_inventory_get_weapon(unit_index, (short)weapon_num);
			long weapon_definition_index = NONE;
			short multiplayer_weapon_identifier = NONE;
			long rounds_loaded = 0;
			long rounds_inventory = 0;
			real age = 0.0f;

			if (weapon_object_index != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_object_index);
				weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

				match_assert(THIS_FILE, 388, weapon_definition);

				weapon_definition_index = weapon->definition_index;
				multiplayer_weapon_identifier = weapon->weapon.multiplayer_weapon_identifier;
				age = weapon->weapon.age;
				if (weapon_definition->weapon.magazines.count > 0)
				{
					weapon_magazine *primary_magazine = &weapon->weapon.magazines[0];

					rounds_loaded = primary_magazine->rounds_loaded;
					rounds_inventory = primary_magazine->rounds_inventory;
				}
			}

			if (TEST_BIT(update_mask, _simulation_unit_update_first_weapon_type_bit + weapon_num))
			{
				if (unit_state_data->weapons[weapon_num].weapon_definition_index != weapon_definition_index ||
					unit_state_data->weapons[weapon_num].multiplayer_weapon_identifier != multiplayer_weapon_identifier)
				{
					unit_state_data->weapons[weapon_num].weapon_definition_index = weapon_definition_index;
					unit_state_data->weapons[weapon_num].multiplayer_weapon_identifier = multiplayer_weapon_identifier;
					SET_BIT(valid_update_mask, _simulation_unit_update_first_weapon_type_bit + weapon_num, true);
				}
			}

			if (TEST_BIT(update_mask, _simulation_unit_update_first_weapon_state_bit + weapon_num))
			{
				if (unit_state_data->weapons[weapon_num].rounds_loaded != rounds_loaded ||
					unit_state_data->weapons[weapon_num].rounds_inventory != rounds_inventory ||
					unit_state_data->weapons[weapon_num].age != age)
				{
					unit_state_data->weapons[weapon_num].rounds_loaded = (short)rounds_loaded;
					unit_state_data->weapons[weapon_num].rounds_inventory = (short)rounds_inventory;
					unit_state_data->weapons[weapon_num].age = age;
					SET_BIT(valid_update_mask, _simulation_unit_update_first_weapon_state_bit + weapon_num, true);
				}
			}
		}
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_grenade_counts_bit))
	{
		if (csmemcmp(unit_state_data->grenade_counts, unit->unit.grenade_counts, sizeof(unit_state_data->grenade_counts)) != 0)
		{
			csmemcpy(unit_state_data->grenade_counts, unit->unit.grenade_counts, sizeof(unit_state_data->grenade_counts));
			SET_BIT(valid_update_mask, _simulation_unit_update_grenade_counts_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_active_camouflage_bit))
	{
		bool update_active_camo_flag = false;
		bool update_active_camo_value = false;
		bool update_active_camo_regrowth_rate = false;
		real pinned_active_camo = PIN(unit->unit.active_camouflage, k_active_camouflage_minimum, k_active_camouflage_maximum);
		real pinned_active_camo_regrowth = PIN(unit->unit.active_camouflage_regrowth, k_active_camouflage_regrowth_minimum, k_active_camouflage_regrowth_maximum);

		if (unit_state_data->active_camouflage_active != unit->unit.flags.test(_unit_active_camouflaged_bit))
		{
			unit_state_data->active_camouflage_active = unit->unit.flags.test(_unit_active_camouflaged_bit);
			update_active_camo_flag = true;
		}
		if (unit_state_data->active_camouflage != pinned_active_camo)
		{
			unit_state_data->active_camouflage = pinned_active_camo;
			update_active_camo_value = true;
		}
		if (unit_state_data->active_camouflage_regrowth_rate != pinned_active_camo_regrowth)
		{
			unit_state_data->active_camouflage_regrowth_rate = pinned_active_camo_regrowth;
			update_active_camo_regrowth_rate = true;
		}

		if (update_active_camo_flag || update_active_camo_value || update_active_camo_regrowth_rate)
		{
			SET_BIT(valid_update_mask, _simulation_unit_update_active_camouflage_bit, true);
		}
	}

	return valid_update_mask;
}

long c_simulation_unit_entity_definition::create_object(
	long creation_data_size,
	void const *creation_data,
	unsigned long *initial_update_mask,
	long initial_state_data_size,
	void const *initial_state_data)
{
	s_simulation_unit_creation_data *unit_creation_data = (s_simulation_unit_creation_data *)creation_data;
	s_simulation_unit_state_data const *unit_state_data = (s_simulation_unit_state_data const *)initial_state_data;
	object_placement_data placement_data;
	long unit_index;

	match_assert(THIS_FILE, 490, creation_data_size==sizeof(struct s_simulation_unit_creation_data));
	match_assert(THIS_FILE, 491, initial_state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 492, creation_data);
	match_assert(THIS_FILE, 493, initial_state_data);

	object_placement_data_new(&placement_data, unit_creation_data->object_creation.object_definition_index, NONE, NULL);
	object_setup_placement_data(&unit_creation_data->object_creation, &unit_state_data->object_state, initial_update_mask, &placement_data);

	{
		real_rgb_color change_colors[k_object_change_color_count];

		if (game_engine_get_change_colors(&unit_creation_data->player_appearance, unit_creation_data->team_index, change_colors))
		{
			SET_FLAG(placement_data.change_color_override_mask, _object_change_color_primary, true);
			SET_FLAG(placement_data.change_color_override_mask, _object_change_color_secondary, true);
			SET_FLAG(placement_data.change_color_override_mask, _object_change_color_tertiary, true);
			SET_FLAG(placement_data.change_color_override_mask, _object_change_color_quaternary, true);
			csmemcpy(placement_data.change_color_overrides, change_colors, sizeof(change_colors));
		}
	}

	unit_index = object_create_object(&unit_creation_data->object_creation, &unit_state_data->object_state, initial_update_mask, &placement_data);
	if (unit_index != NONE)
	{
		unit_delete_all_weapons(unit_index);

		NETWORK_EVENT(_network_event_level_status, ("simulation:objects: unit object 0x%08x created with team %d", unit_index, unit_creation_data->team_index));
	}

	return unit_index;
}

bool c_simulation_unit_entity_definition::handle_delete_object(long unit_index)
{
	return false;
}

void c_simulation_unit_entity_definition::apply_object_update(
	long unit_index,
	unsigned long update_mask,
	long state_data_size,
	void const *state_data)
{
	s_simulation_unit_state_data const *unit_state_data = (s_simulation_unit_state_data const *)state_data;
	unsigned long object_update_mask;

	match_assert(THIS_FILE, 556, update_mask!=0);
	match_assert(THIS_FILE, 557, (update_mask & ~MASK(k_simulation_unit_update_flag_count))==0);
	match_assert(THIS_FILE, 558, state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 559, state_data);

	if (object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count))
	{
		object_apply_update(unit_index, object_update_mask, &unit_state_data->object_state);
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_control_bit))
	{
		long player_index = NONE;
		player_datum *player = NULL;

		player = (player_datum *)datum_try_and_get_absolute(player_data, unit_state_data->controlling_player_absolute_index);
		if (player)
		{
			player_index = player_index_from_absolute_player_index(unit_state_data->controlling_player_absolute_index);
		}
		unit_set_predicted_controller(unit_index, player_index, unit_state_data->controlling_simulation_actor_index);
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_parent_vehicle_bit))
	{
		long parent_vehicle_index = simulation_object_get_replicated_object_from_entity(unit_state_data->parent_vehicle_entity_index);
		short parent_seat_index = unit_state_data->parent_seat_index;

		if (parent_vehicle_index != NONE)
		{
			object_datum *parent_object = object_get(parent_vehicle_index);

			if (FLAG(parent_object->object.object_identifier.get_type()) & _object_mask_unit)
			{
				unit_definition *parent_unit_definition = unit_definition_get(parent_object->definition_index);

				if (parent_seat_index >= 0 && parent_seat_index < parent_unit_definition->unit.seats.count)
				{
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:units: unit [0x%08X] in parent unit [0x%08X] '%s' entity [0x%08X] seat %d outside range [0, %d-1]", unit_index, parent_vehicle_index, tag_get_name(parent_object->definition_index), unit_state_data->parent_vehicle_entity_index, parent_seat_index, parent_unit_definition->unit.seats.count));
					parent_vehicle_index = NONE;
					parent_seat_index = NONE;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:units: unit [0x%08X] in parent object [0x%08X] '%s' entity [0x%08X] not a unit (type %d)!", unit_index, parent_vehicle_index, tag_get_name(parent_object->definition_index), unit_state_data->parent_vehicle_entity_index, parent_object->object.object_identifier.get_type()));
				parent_vehicle_index = NONE;
				parent_seat_index = NONE;
			}
		}
		else if (parent_seat_index != NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:units: unit 0x%08X in parent entity 0x%08X which does not exist!", unit_index, unit_state_data->parent_vehicle_entity_index));
			parent_seat_index = NONE;
		}

		unit_set_predicted_vehicle(unit_index, parent_vehicle_index, parent_seat_index);
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_desired_aiming_vector_bit))
	{
		unit_set_aiming_vector(unit_index, &unit_state_data->desired_aiming_vector);
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_desired_weapon_bit))
	{
		unit_set_desired_weapon_set(unit_index, &unit_state_data->desired_weapon_set);
	}

	for (long weapon_num = 0; weapon_num < NUMBEROF(unit_state_data->weapons); weapon_num++)
	{
		if (TEST_BIT(update_mask, _simulation_unit_update_first_weapon_type_bit + weapon_num))
		{
			s_simulation_unit_weapon_state_data const *weapon_state_data = &unit_state_data->weapons[weapon_num];

			if (weapon_state_data->weapon_definition_index == NONE || tag_try_and_get_unsafe(WEAPON_DEFINITION_TAG, weapon_state_data->weapon_definition_index))
			{
				unit_set_weapon_type(unit_index, weapon_num, weapon_state_data->weapon_definition_index, weapon_state_data->multiplayer_weapon_identifier, &unit_state_data->desired_weapon_set);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:units: unit [0x%08X] weapon [%d] definition index [0x%08X] is invalid", unit_index, weapon_num, weapon_state_data->weapon_definition_index));
			}
		}

		if (TEST_BIT(update_mask, _simulation_unit_update_first_weapon_type_bit + weapon_num) ||
			TEST_BIT(update_mask, _simulation_unit_update_first_weapon_state_bit + weapon_num))
		{
			s_simulation_unit_weapon_state_data const *weapon_state_data = &unit_state_data->weapons[weapon_num];

			unit_set_weapon_state(unit_index, weapon_num, weapon_state_data->rounds_loaded, weapon_state_data->rounds_inventory, weapon_state_data->age);
		}
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_grenade_counts_bit))
	{
		unit_set_grenade_counts(unit_index, unit_state_data->grenade_counts);
	}

	if (TEST_BIT(update_mask, _simulation_unit_update_active_camouflage_bit))
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.active_camouflage = unit_state_data->active_camouflage;
		if (unit_state_data->active_camouflage_active)
		{
			unit_active_camouflage_enable(unit_index, 1.0f, false);
		}
		else
		{
			unit_active_camouflage_disable(unit_index, 1.0f);
		}
		unit->unit.active_camouflage_regrowth = unit_state_data->active_camouflage_regrowth_rate;
	}
}

bool c_simulation_unit_entity_definition::promote_object_to_authority(long unit_index)
{
	unit_detach_simulation_entity(unit_index);

	return true;
}

bool c_simulation_unit_entity_definition::ensure_object_position_update_quantization_inside_bsp()
{
	return false;
}

bool c_simulation_unit_entity_definition::get_object_interpolation_data(
	long state_data_size,
	void const *state_data,
	s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_unit_state_data const *unit_state_data = (s_simulation_unit_state_data const *)state_data;

	match_assert(THIS_FILE, 727, state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 728, object_interpolation_data_out);

	*object_interpolation_data_out = unit_state_data->object_state.interpolation_data;

	return true;
}

void c_simulation_unit_entity_definition::set_object_interpolation_data(
	long state_data_size,
	void *state_data,
	s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_unit_state_data *unit_state_data = (s_simulation_unit_state_data *)state_data;

	match_assert(THIS_FILE, 742, state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 743, object_interpolation_data);

	unit_state_data->object_state.interpolation_data = *object_interpolation_data;
}

bool c_simulation_unit_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_unit_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 762, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits() + player_appearance_required_bits() + 1 + 4;
}

void c_simulation_unit_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 805, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "unit creation: relevance=%5.3f", relevance);
}

void c_simulation_unit_entity_definition::entity_creation_encode(
	long creation_data_size,
	void const *creation_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet)
{
	s_simulation_unit_creation_data const *unit_creation_data = (s_simulation_unit_creation_data const *)creation_data;

	match_assert(THIS_FILE, 823, creation_data_size==sizeof(struct s_simulation_unit_creation_data));
	match_assert(THIS_FILE, 824, creation_data);
	match_assert(THIS_FILE, 825, packet);

	packet->push_structure("unit-creation", NONE, 0);
	object_creation_encode(&unit_creation_data->object_creation, packet);
	player_appearance_encode(packet, &unit_creation_data->player_appearance);
	packet->write_bool("team-valid", unit_creation_data->team_index != NONE);
	if (unit_creation_data->team_index != NONE)
	{
		packet->write_integer("team", unit_creation_data->team_index, 4);
	}
	packet->pop_structure("unit-creation", NONE);
}

bool c_simulation_unit_entity_definition::entity_creation_decode(
	long creation_data_size,
	void *creation_data,
	c_bitstream *packet)
{
	s_simulation_unit_creation_data *unit_creation_data = (s_simulation_unit_creation_data *)creation_data;
	bool decode_success;
	bool object_success;
	bool appearance_success;

	match_assert(THIS_FILE, 855, creation_data_size==sizeof(struct s_simulation_unit_creation_data));
	match_assert(THIS_FILE, 856, creation_data);
	match_assert(THIS_FILE, 857, packet);

	packet->push_structure("unit-creation", NONE, 0);
	object_success = object_creation_decode(&unit_creation_data->object_creation, packet);
	appearance_success = player_appearance_decode(packet, &unit_creation_data->player_appearance);
	if (packet->read_bool("team-valid"))
	{
		unit_creation_data->team_index = (short)packet->read_integer("team", 4);
	}
	else
	{
		unit_creation_data->team_index = NONE;
	}
	packet->pop_structure("unit-creation", NONE);

	decode_success = !packet->overflowed();
	decode_success = decode_success && object_success;
	decode_success = decode_success && appearance_success;

	return decode_success;
}

bool c_simulation_unit_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	s_simulation_unit_creation_data *unit_creation_data_a = (s_simulation_unit_creation_data *)creation_data_a;
	s_simulation_unit_creation_data *unit_creation_data_b = (s_simulation_unit_creation_data *)creation_data_b;
	bool result;

	match_assert(THIS_FILE, 892, creation_data_size==sizeof(struct s_simulation_unit_creation_data));

	result = object_creation_compare(&unit_creation_data_a->object_creation, &unit_creation_data_b->object_creation);

	return result;
}

void c_simulation_unit_entity_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	s_simulation_unit_state_data *unit_state_data = (s_simulation_unit_state_data *)entity->state_data;

	match_assert(THIS_FILE, 904, entity->state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 905, entity->state_data);

	object_rotate_entity_index(entity);

	{
		c_simulation_world *world = simulation_get_world();
		c_simulation_entity_database *entity_database = world->get_entity_database();

		entity_database->rotate_entity_index(&unit_state_data->parent_vehicle_entity_index);
	}
}

void c_simulation_unit_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *out_minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long minimum_required_bits;

	object_calculate_update_requirements(entity, update_data, &minimum_required_bits);
	minimum_required_bits += 14;

	if (update_mask & FLAG(_simulation_unit_update_control_bit))
	{
		long required_bits = 34;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (update_mask & FLAG(_simulation_unit_update_parent_vehicle_bit))
	{
		long required_bits = 44;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (update_mask & FLAG(_simulation_unit_update_desired_aiming_vector_bit))
	{
		long required_bits = 41;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (update_mask & FLAG(_simulation_unit_update_desired_weapon_bit))
	{
		long required_bits = 35;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (update_mask & FLAG_RANGE(_simulation_unit_update_first_weapon_type_bit, _simulation_unit_update_last_weapon_type_bit))
	{
		long required_bits = 30;
		required_bits += simulation_definition_index_bits();
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (update_mask & FLAG_RANGE(_simulation_unit_update_first_weapon_state_bit, _simulation_unit_update_last_weapon_state_bit))
	{
		long required_bits = 50;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	/* BUG: these two test the number of the bit, not the bit. */
	if (update_mask & _simulation_unit_update_grenade_counts_bit)
	{
		long required_bits = 40;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (update_mask & _simulation_unit_update_active_camouflage_bit)
	{
		long required_bits = 31;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	*out_minimum_required_bits = minimum_required_bits;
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

	match_assert(THIS_FILE, 1151, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "unit update:%srelevance=%5.3f:period=%d", object_description, relevance, update_period);
}

bool c_simulation_unit_entity_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_simulation_unit_state_data const *unit_state_data = (s_simulation_unit_state_data const *)state_data;
	bool wrote_update = false;
	unsigned long object_update_mask;
	long object_must_leave_space_bits;

	match_assert(THIS_FILE, 1179, update_mask!=0);
	match_assert(THIS_FILE, 1180, (update_mask & ~MASK(k_simulation_unit_update_flag_count))==0);
	match_assert(THIS_FILE, 1181, update_mask_written);
	match_assert(THIS_FILE, 1182, *update_mask_written==0);
	match_assert(THIS_FILE, 1183, state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 1184, state_data);
	match_assert(THIS_FILE, 1185, packet);

	object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	object_must_leave_space_bits = must_leave_space_bits + 14;
	packet->push_structure("unit-update", NONE, 0);
	if (object_update_encode(initial_update, object_update_mask, update_mask_written, &unit_state_data->object_state, packet, object_must_leave_space_bits, ensure_object_position_update_quantization_inside_bsp()))
	{
		c_entity_update_encode_helper update;
		long first_update_flag = k_simulation_object_update_flag_count;
		long update_flag_count = k_simulation_unit_update_flag_count - first_update_flag;
		unsigned long unit_update_mask = update_mask & (MASK(update_flag_count) << first_update_flag);

		if (update.make_room_for_update(packet, must_leave_space_bits, first_update_flag, update_flag_count, unit_update_mask))
		{
			if (update.write_component_header(_simulation_unit_update_control_bit, "control-exists"))
			{
				packet->write_bool("controlling-player-exists", unit_state_data->controlling_player_absolute_index != NONE);
				if (unit_state_data->controlling_player_absolute_index != NONE)
				{
					packet->write_integer("controlling-player-index", unit_state_data->controlling_player_absolute_index, 4);
				}

				packet->write_bool("controlling-actor-exists", unit_state_data->controlling_simulation_actor_index != NONE);
				if (unit_state_data->controlling_simulation_actor_index != NONE)
				{
					packet->write_integer("controlling-actor-index", unit_state_data->controlling_simulation_actor_index, 4);
				}
			}
			update.finish_component();

			if (update.write_component_header(_simulation_unit_update_parent_vehicle_bit, "parent-vehicle-exists"))
			{
				bool update_possible = true;

				if (unit_state_data->parent_vehicle_entity_index != NONE && telemetry_data)
				{
					match_assert(THIS_FILE, 1236, telemetry_data->provider);
					update_possible = telemetry_data->provider->entity_is_active(unit_state_data->parent_vehicle_entity_index);
				}

				if (update_possible)
				{
					packet->write_bool("parent-vehicle-exists", unit_state_data->parent_vehicle_entity_index != NONE);
					if (unit_state_data->parent_vehicle_entity_index != NONE)
					{
						replication_entity_index_encode(packet, unit_state_data->parent_vehicle_entity_index);
						packet->write_integer("parent-seat", unit_state_data->parent_seat_index, 5);
					}
				}
				else
				{
					update.skip_component();
				}
			}
			update.finish_component();

			if (update.write_component_header(_simulation_unit_update_desired_aiming_vector_bit, "desired-aiming-vector-exists"))
			{
				packet->write_unit_vector("desired-aiming-vector", &unit_state_data->desired_aiming_vector);
			}
			update.finish_component();

			if (update.write_component_header(_simulation_unit_update_desired_weapon_bit, "desired-weapon-set-exists"))
			{
				packet->write_integer("desired-weapon-set-identifier", unit_state_data->desired_weapon_set.set_identifier + 1, 5);
				packet->write_integer("desired-primary-weapon", unit_state_data->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] + 1, 3);
				packet->write_integer("desired-secondary-weapon", unit_state_data->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] + 1, 3);
			}
			update.finish_component();

			for (long weapon_num = 0; weapon_num < NUMBEROF(unit_state_data->weapons); weapon_num++)
			{
				if (update.write_component_header(_simulation_unit_update_first_weapon_type_bit + weapon_num, "weapon-type-exists"))
				{
					s_simulation_unit_weapon_state_data const *weapon_state_data = &unit_state_data->weapons[weapon_num];

					simulation_definition_index_encode("weapon-definition-index", packet, weapon_state_data->weapon_definition_index);
					packet->write_integer("multiplayer-team-index", weapon_state_data->multiplayer_weapon_identifier + 1, 4);
				}
				update.finish_component();

				if (update.write_component_header(_simulation_unit_update_first_weapon_state_bit + weapon_num, "weapon-state-exists"))
				{
					s_simulation_unit_weapon_state_data const *weapon_state_data = &unit_state_data->weapons[weapon_num];

					packet->write_integer("rounds-loaded", weapon_state_data->rounds_loaded, 8);
					packet->write_integer("rounds-inventory", weapon_state_data->rounds_inventory, 11);
					packet->write_quantized_real("age", weapon_state_data->age, k_weapon_age_minimum, k_weapon_age_maximum, 7, true);
				}
				update.finish_component();
			}

			if (update.write_component_header(_simulation_unit_update_grenade_counts_bit, "grenade-counts-exists"))
			{
				packet->write_raw_data("grenade-counts", unit_state_data->grenade_counts, SIZEOF_BITS(unit_state_data->grenade_counts));
			}
			update.finish_component();

			if (update.write_component_header(_simulation_unit_update_active_camouflage_bit, "active-camo-exists"))
			{
				packet->write_bool("active-camo-active", unit_state_data->active_camouflage_active);
				packet->write_quantized_real("active-camo", unit_state_data->active_camouflage, k_active_camouflage_minimum, k_active_camouflage_maximum, 6, true);
				packet->write_quantized_real("active-camo-regrowth", unit_state_data->active_camouflage_regrowth_rate, k_active_camouflage_regrowth_minimum, k_active_camouflage_regrowth_maximum, 6, true);
			}
			update.finish_component();

			update.finish_update(update_mask_written);
			wrote_update = true;
		}
	}
	packet->pop_structure("unit-update", NONE);

	return wrote_update;
}

bool c_simulation_unit_entity_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet)
{
	s_simulation_unit_state_data *unit_state_data = (s_simulation_unit_state_data *)state_data;
	bool decode_success = true;
	bool object_success;

	match_assert(THIS_FILE, 1344, update_mask);
	match_assert(THIS_FILE, 1345, *update_mask==0);
	match_assert(THIS_FILE, 1346, state_data_size==sizeof(struct s_simulation_unit_state_data));
	match_assert(THIS_FILE, 1347, state_data);
	match_assert(THIS_FILE, 1348, packet);

	bandwidth_profiler_record_push(_bandwidth_usage_type_unit, packet);
	packet->push_structure("unit-update", NONE, 0);
	object_success = object_update_decode(initial_update, update_mask, &unit_state_data->object_state, packet);
	decode_success = decode_success && object_success;
	if (!decode_success)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode object"));
	}

	if (packet->read_bool("control-exists"))
	{
		if (packet->read_bool("controlling-player-exists"))
		{
			unit_state_data->controlling_player_absolute_index = (short)packet->read_integer("controlling-player-index", 4);
			decode_success = decode_success && IN_RANGE_INCLUSIVE(unit_state_data->controlling_player_absolute_index, 0, k_maximum_players);
			if (!decode_success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode controlling player index"));
			}
		}
		else
		{
			unit_state_data->controlling_player_absolute_index = NONE;
		}

		if (packet->read_bool("controlling-actor-exists"))
		{
			unit_state_data->controlling_simulation_actor_index = (short)packet->read_integer("controlling-actor-index", 4);
			decode_success = decode_success && IN_RANGE_INCLUSIVE(unit_state_data->controlling_simulation_actor_index, 0, k_maximum_players);
			if (!decode_success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode controlling actor index"));
			}
		}
		else
		{
			unit_state_data->controlling_simulation_actor_index = NONE;
		}

		decode_success = decode_success && (unit_state_data->controlling_player_absolute_index == NONE || unit_state_data->controlling_simulation_actor_index == NONE);
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode, bad controlling_player_absolute_index/controlling_simulation_actor_index"));
		}

		SET_FLAG(*update_mask, _simulation_unit_update_control_bit, true);
	}

	if (packet->read_bool("parent-vehicle-exists"))
	{
		if (packet->read_bool("parent-vehicle-exists"))
		{
			replication_entity_index_decode(packet, &unit_state_data->parent_vehicle_entity_index);
			unit_state_data->parent_seat_index = (short)packet->read_integer("parent-seat", 5);
		}
		else
		{
			unit_state_data->parent_vehicle_entity_index = NONE;
			unit_state_data->parent_seat_index = NONE;
		}

		SET_FLAG(*update_mask, _simulation_unit_update_parent_vehicle_bit, true);

		if (unit_state_data->parent_vehicle_entity_index == NONE)
		{
			decode_success = decode_success && unit_state_data->parent_seat_index == NONE;
			if (!decode_success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode, bad parent seat index"));
			}
		}
		else
		{
			decode_success = decode_success && unit_state_data->parent_seat_index >= 0 && unit_state_data->parent_seat_index < MAXIMUM_SEATS_PER_UNIT_DEFINITION;
			if (!decode_success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode, bad parent seat index range"));
			}
		}
	}

	if (packet->read_bool("desired-aiming-vector-exists"))
	{
		packet->read_unit_vector("desired-aiming-vector", &unit_state_data->desired_aiming_vector);
		SET_FLAG(*update_mask, _simulation_unit_update_desired_aiming_vector_bit, true);
		decode_success = decode_success && valid_real_normal3d(&unit_state_data->desired_aiming_vector);
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode, desired aiming vector bit"));
		}
	}

	if (packet->read_bool("desired-weapon-set-exists"))
	{
		unit_state_data->desired_weapon_set.set_identifier = (short)(packet->read_integer("desired-weapon-set-identifier", 5) - 1);
		unit_state_data->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = (char)(packet->read_integer("desired-primary-weapon", 3) - 1);
		unit_state_data->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = (char)(packet->read_integer("desired-secondary-weapon", 3) - 1);
		SET_FLAG(*update_mask, _simulation_unit_update_desired_weapon_bit, true);

		if (unit_state_data->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE && unit_state_data->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] == unit_state_data->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary])
		{
			if (!decode_success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode, duplicate weapon index!"));
			}
			decode_success = false;
		}
	}

	for (long weapon_num = 0; weapon_num < NUMBEROF(unit_state_data->weapons); weapon_num++)
	{
		if (packet->read_bool("weapon-type-exists"))
		{
			s_simulation_unit_weapon_state_data *weapon_state_data = &unit_state_data->weapons[weapon_num];

			weapon_state_data->weapon_definition_index = simulation_definition_index_decode("weapon-definition-index", packet);
			weapon_state_data->multiplayer_weapon_identifier = (short)(packet->read_integer("multiplayer-team-index", 4) - 1);
			SET_FLAG(*update_mask, _simulation_unit_update_first_weapon_type_bit + weapon_num, true);

			/* an original bug: the test of the index is always true; a bad index is only caught in apply_object_update */
			decode_success = decode_success && (weapon_state_data->weapon_definition_index == NONE || weapon_state_data->weapon_definition_index != NONE);
			if (!decode_success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode, bad weapon definition index"));
			}

			decode_success = decode_success && (weapon_state_data->multiplayer_weapon_identifier == NONE || (weapon_state_data->multiplayer_weapon_identifier >= 0 && weapon_state_data->multiplayer_weapon_identifier < k_multiplayer_maximum_weapon_identifiers));
			if (!decode_success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode, bad multiplayer_weapon_identifier"));
			}
		}

		if (packet->read_bool("weapon-state-exists"))
		{
			s_simulation_unit_weapon_state_data *weapon_state_data = &unit_state_data->weapons[weapon_num];

			weapon_state_data->rounds_loaded = (short)packet->read_integer("rounds-loaded", 8);
			weapon_state_data->rounds_inventory = (short)packet->read_integer("rounds-inventory", 11);
			weapon_state_data->age = packet->read_quantized_real("age", k_weapon_age_minimum, k_weapon_age_maximum, 7, true);
			SET_FLAG(*update_mask, _simulation_unit_update_first_weapon_state_bit + weapon_num, true);
		}
	}

	if (packet->read_bool("grenade-counts-exists"))
	{
		packet->read_raw_data("grenade-counts", unit_state_data->grenade_counts, SIZEOF_BITS(unit_state_data->grenade_counts));
		SET_FLAG(*update_mask, _simulation_unit_update_grenade_counts_bit, true);

		for (long grenade_num = 0; grenade_num < k_unit_grenade_types_count; grenade_num++)
		{
			decode_success = decode_success && unit_state_data->grenade_counts[grenade_num] >= 0;
			if (!decode_success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode, bad grenade count"));
			}
		}
	}

	if (packet->read_bool("active-camo-exists"))
	{
		unit_state_data->active_camouflage_active = packet->read_bool("active-camo-active");
		unit_state_data->active_camouflage = packet->read_quantized_real("active-camo", k_active_camouflage_minimum, k_active_camouflage_maximum, 6, true);
		unit_state_data->active_camouflage_regrowth_rate = packet->read_quantized_real("active-camo-regrowth", k_active_camouflage_regrowth_minimum, k_active_camouflage_regrowth_maximum, 6, true);
		SET_FLAG(*update_mask, _simulation_unit_update_active_camouflage_bit, true);
	}

	packet->pop_structure("unit-update", NONE);
	bandwidth_profiler_record_pop(_bandwidth_usage_type_unit, packet);

	decode_success = decode_success && !packet->overflowed();
	if (!decode_success)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:units: failed to decode, overflowed!"));
	}

	return decode_success;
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

	match_assert(THIS_FILE, 1592, state_data_size==sizeof(struct s_simulation_unit_state_data));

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

long c_simulation_unit_enter_vehicle_event_definition::event_type()
{
	return _simulation_event_type_unit_enter_vehicle;
}

char const *c_simulation_unit_enter_vehicle_event_definition::event_type_name()
{
	return "unit-enter-vehicle";
}

long c_simulation_unit_enter_vehicle_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_enter_vehicle_event_data);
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

void c_simulation_unit_enter_vehicle_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1685, event);
	match_assert(THIS_FILE, 1686, out_minimum_required_bits);

	*out_minimum_required_bits = 5;
}

real c_simulation_unit_enter_vehicle_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1700, event);
	match_assert(THIS_FILE, 1701, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_unit_enter_vehicle_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_enter_vehicle_event_data const *unit_enter_vehicle_data = (s_simulation_unit_enter_vehicle_event_data const *)payload;

	match_assert(THIS_FILE, 1745, payload_size==sizeof(struct s_simulation_unit_enter_vehicle_event_data));
	match_assert(THIS_FILE, 1746, payload);
	match_assert(THIS_FILE, 1747, packet);

	packet->write_integer("parent-seat-index", unit_enter_vehicle_data->parent_seat_index, 5);
}

bool c_simulation_unit_enter_vehicle_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_enter_vehicle_event_data *unit_enter_vehicle_data = (s_simulation_unit_enter_vehicle_event_data *)payload;

	match_assert(THIS_FILE, 1761, payload_size==sizeof(struct s_simulation_unit_enter_vehicle_event_data));
	match_assert(THIS_FILE, 1762, payload);
	match_assert(THIS_FILE, 1763, packet);

	unit_enter_vehicle_data->parent_seat_index = packet->read_integer("parent-seat-index", 5);

	return true;
}

bool c_simulation_unit_enter_vehicle_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_unit_enter_vehicle_event_data const *unit_enter_vehicle_data = (s_simulation_unit_enter_vehicle_event_data const *)payload;
	bool handled = false;
	long unit_index;
	long parent_unit_index;

	match_assert(THIS_FILE, 1781, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 1782, entity_reference_indices);
	match_assert(THIS_FILE, 1783, payload_size==sizeof(struct s_simulation_unit_enter_vehicle_event_data));
	match_assert(THIS_FILE, 1784, payload);

	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	parent_unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);
	if (unit_index != NONE && parent_unit_index != NONE)
	{
		e_object_type object_type_a = object_get_type(unit_index);
		e_object_type object_type_b = object_get_type(parent_unit_index);

		if ((FLAG(object_type_a) & _object_mask_unit) && (FLAG(object_type_b) & _object_mask_unit))
		{
			unit_datum *unit = unit_get(unit_index);
			unit_datum *parent_unit = unit_get(parent_unit_index);
			unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);

			if (unit->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-enter-vehicle for unit 0x%08X that is already dead", unit_index));
			}
			else if (unit->object.parent_object_index != NONE)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-enter-vehicle for unit 0x%08X with existing parent 0x%08X (requested 0x%08X)", unit_index, unit->object.parent_object_index, parent_unit_index));
			}
			else if (parent_unit->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-enter-vehicle for unit 0x%08X into parent unit 0x%08X that is already dead", unit_index, parent_unit_index));
			}
			else if (unit_enter_vehicle_data->parent_seat_index >= 0 && unit_enter_vehicle_data->parent_seat_index < match_assert_return(THIS_FILE, 1819, parent_unit_definition)->unit.seats.count)
			{
				long occupant_unit_index;
				bool is_boarding_seat;

				if (unit_can_enter_seat(unit_index, parent_unit_index, (short)unit_enter_vehicle_data->parent_seat_index, &occupant_unit_index, &is_boarding_seat))
				{
					if (distance_squared3d(&unit->object.bounding_sphere_center, &parent_unit->object.bounding_sphere_center) < 16.0f)
					{
						unit_action_request request;

						csmemset(&request, 0, sizeof(request));
						request.type = _unit_action_vehicle_enter;
						request.vehicle_enter.vehicle_index = parent_unit_index;
						request.vehicle_enter.seat_index = (short)unit_enter_vehicle_data->parent_seat_index;
						handled = unit_action_submit(unit_index, &request);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-enter-vehicle for unit 0x%08X parent 0x%08X seat #%d failed distance sanity check", unit_index, parent_unit_index, unit_enter_vehicle_data->parent_seat_index));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-enter-vehicle for unit 0x%08X parent 0x%08X seat #%d failed - occupant 0x%08X (%s)", unit_index, parent_unit_index, unit_enter_vehicle_data->parent_seat_index, occupant_unit_index, is_boarding_seat ? "boarding" : "normal"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-enter-vehicle for unit 0x%08X seat #%d out of range for %s 0x%08X [0, %d)", unit_index, unit_enter_vehicle_data->parent_seat_index, tag_name_strip_path(tag_get_name(parent_unit->definition_index)), parent_unit_index, parent_unit_definition->unit.seats.count));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: unit-enter-vehicle event referred to entities [0x%08X]/[0x%08X] with objects [0x%08x]/[0x%08X] types %d/%d (not both units)", entity_reference_indices[0], entity_reference_indices[1], unit_index, parent_unit_index, object_type_a, object_type_b));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-enter-vehicle event referred to entities [0x%08X]/[0x%08X] without objects ([0x%08x]/[0x%08X])", entity_reference_indices[0], entity_reference_indices[1], unit_index, parent_unit_index));
	}

	return handled;
}

long c_simulation_unit_exit_vehicle_event_definition::event_type()
{
	return _simulation_event_type_unit_exit_vehicle;
}

char const *c_simulation_unit_exit_vehicle_event_definition::event_type_name()
{
	return "unit-exit-vehicle";
}

long c_simulation_unit_exit_vehicle_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_exit_vehicle_event_data);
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

void c_simulation_unit_exit_vehicle_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1918, event);
	match_assert(THIS_FILE, 1919, out_minimum_required_bits);

	*out_minimum_required_bits = 5;
}

real c_simulation_unit_exit_vehicle_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1933, event);
	match_assert(THIS_FILE, 1934, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_unit_exit_vehicle_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_exit_vehicle_event_data const *unit_exit_vehicle_data = (s_simulation_unit_exit_vehicle_event_data const *)payload;

	match_assert(THIS_FILE, 1978, payload_size==sizeof(struct s_simulation_unit_exit_vehicle_event_data));
	match_assert(THIS_FILE, 1979, payload);
	match_assert(THIS_FILE, 1980, packet);

	packet->write_integer("parent-seat-index", unit_exit_vehicle_data->parent_seat_index, 5);
}

bool c_simulation_unit_exit_vehicle_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_exit_vehicle_event_data *unit_exit_vehicle_data = (s_simulation_unit_exit_vehicle_event_data *)payload;

	match_assert(THIS_FILE, 1994, payload_size==sizeof(struct s_simulation_unit_exit_vehicle_event_data));
	match_assert(THIS_FILE, 1995, payload);
	match_assert(THIS_FILE, 1996, packet);

	unit_exit_vehicle_data->parent_seat_index = packet->read_integer("parent-seat-index", 5);

	return true;
}

bool c_simulation_unit_exit_vehicle_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_unit_exit_vehicle_event_data const *unit_exit_vehicle_data = (s_simulation_unit_exit_vehicle_event_data const *)payload;
	bool handled = false;
	long unit_index;
	long parent_unit_index;

	match_assert(THIS_FILE, 2014, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 2015, entity_reference_indices);
	match_assert(THIS_FILE, 2016, payload_size==sizeof(struct s_simulation_unit_exit_vehicle_event_data));
	match_assert(THIS_FILE, 2017, payload);

	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	parent_unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);
	if (unit_index != NONE && parent_unit_index != NONE)
	{
		e_object_type object_type_a = object_get_type(unit_index);
		e_object_type object_type_b = object_get_type(parent_unit_index);

		if ((FLAG(object_type_a) & _object_mask_unit) && (FLAG(object_type_b) & _object_mask_unit))
		{
			unit_datum *unit = unit_get(unit_index);

			if (unit->object.parent_object_index == NONE)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-exit-vehicle event recv. for a unit [0x%08X] not in a vehicle", unit_index));
			}
			else if (unit->object.parent_object_index != parent_unit_index)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-exit-vehicle parent index mismatch 0x%08X->0x%08X for unit 0x%08X", unit->object.parent_object_index, parent_unit_index, unit_index));
			}
			else if (unit->unit.parent_seat_index == NONE)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-exit-vehicle event for a unit with an invalid parent seat", unit_index));
			}
			else if (unit->unit.parent_seat_index != unit_exit_vehicle_data->parent_seat_index)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-exit-vehicle parent seat mismatch 0x%08X->0x%08X for unit 0x%08X", unit->unit.parent_seat_index, unit_exit_vehicle_data->parent_seat_index, unit_index));
			}
			else
			{
				unit_action_submit(unit_index, _unit_action_vehicle_exit);
				handled = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: unit-exit-vehicle event referred to entities [0x%08X]/[0x%08X] with objects [0x%08x]/[0x%08X] types %d/%d (not both units)", entity_reference_indices[0], entity_reference_indices[1], unit_index, parent_unit_index, object_type_a, object_type_b));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-exit-vehicle event referred to entities 0x%08X/0x%08X without objects (0x%08x/0x%08X)", entity_reference_indices[0], entity_reference_indices[1], unit_index, parent_unit_index));
	}

	return handled;
}

long c_simulation_unit_board_vehicle_event_definition::event_type()
{
	return _simulation_event_type_unit_board_vehicle;
}

char const *c_simulation_unit_board_vehicle_event_definition::event_type_name()
{
	return "unit-board-vehicle";
}

long c_simulation_unit_board_vehicle_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_board_vehicle_event_data);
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

void c_simulation_unit_board_vehicle_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2123, out_minimum_required_bits);

	*out_minimum_required_bits = 32;
}

real c_simulation_unit_board_vehicle_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2137, event);
	match_assert(THIS_FILE, 2138, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_unit_board_vehicle_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_board_vehicle_event_data const *unit_board_vehicle_data = (s_simulation_unit_board_vehicle_event_data const *)payload;

	match_assert(THIS_FILE, 2182, payload_size==sizeof(struct s_simulation_unit_board_vehicle_event_data));
	match_assert(THIS_FILE, 2183, payload);
	match_assert(THIS_FILE, 2184, packet);

	packet->write_integer("boarding-seat-index", unit_board_vehicle_data->boarding_seat_index, 5);
}

bool c_simulation_unit_board_vehicle_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_board_vehicle_event_data *unit_board_vehicle_data = (s_simulation_unit_board_vehicle_event_data *)payload;

	match_assert(THIS_FILE, 2198, payload_size==sizeof(struct s_simulation_unit_board_vehicle_event_data));
	match_assert(THIS_FILE, 2199, payload);
	match_assert(THIS_FILE, 2200, packet);

	unit_board_vehicle_data->boarding_seat_index = packet->read_integer("boarding-seat-index", 5);

	return true;
}

bool c_simulation_unit_board_vehicle_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_unit_board_vehicle_event_data const *unit_board_vehicle_data = (s_simulation_unit_board_vehicle_event_data const *)payload;
	bool handled = false;
	long unit_index;

	match_assert(THIS_FILE, 2217, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 2218, entity_reference_indices);
	match_assert(THIS_FILE, 2219, payload_size==sizeof(struct s_simulation_unit_board_vehicle_event_data));
	match_assert(THIS_FILE, 2220, payload);

	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (unit_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-board-vehicle event has invalid unit index (entity index 0x%08X)", entity_reference_indices[0]));
	}
	else
	{
		unit_datum *unit = unit_get(unit_index);
		long target_parent_object_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);

		if (unit->object.damage_flags.test(_object_dead_bit))
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-board-vehicle event from unit 0x%08X that is dead", unit_index));
		}
		else if (target_parent_object_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-board-vehicle event has invalid target parent object index (entity index 0x%08X)", entity_reference_indices[1]));
		}
		else
		{
			object_datum *target_parent_object = object_get(target_parent_object_index);

			if (!(FLAG(target_parent_object->object.object_identifier.get_type()) & _object_mask_vehicle))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-board-vehicle target parent object is not a vehicle [0x%08X] (entity index 0x%08X)", target_parent_object_index, entity_reference_indices[1]));
			}
			else if (unit_board_vehicle_data->boarding_seat_index == NONE)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-board-vehicle invalid boarding seat"));
			}
			else if (unit_action_executing(unit_index, _unit_action_vehicle_board))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-board-vehicle unit [0x%08X] is alread boarding", unit_index));
			}
			else
			{
				unit_datum *target_parent_unit = (unit_datum *)target_parent_object;
				unit_definition *parent_unit_definition = unit_definition_get(target_parent_unit->definition_index);

				match_assert(THIS_FILE, 2267, parent_unit_definition);

				if (unit_board_vehicle_data->boarding_seat_index >= parent_unit_definition->unit.seats.count)
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-board-vehicle boarding seat index [0x%08X] is greater than parent object seat count [0x%08X]", unit_board_vehicle_data->boarding_seat_index, parent_unit_definition->unit.seats.count));
				}
				else
				{
					unit_seat *boarding_seat_definition = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit_board_vehicle_data->boarding_seat_index, unit_seat);

					if (!boarding_seat_definition->flags.test(_unit_seat_boarding_bit) || boarding_seat_definition->boarding_seat == NONE)
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-board-vehicle boarding seat is not bordable"));
					}
					else
					{
						bool enter_target_parent = false;

						if (unit->object.parent_object_index == NONE)
						{
							enter_target_parent = true;
						}
						else if (unit->object.parent_object_index != target_parent_object_index || unit->unit.parent_seat_index != unit_board_vehicle_data->boarding_seat_index)
						{
							unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
							enter_target_parent = true;
						}

						if (target_parent_unit->object.damage_flags.test(_object_dead_bit))
						{
							enter_target_parent = false;
						}

						if (enter_target_parent)
						{
							long boarding_seat_occupant_index = unit_seat_get_occupant(target_parent_object_index, (short)unit_board_vehicle_data->boarding_seat_index);

							if (boarding_seat_occupant_index != NONE && boarding_seat_occupant_index != unit_index)
							{
								unit_action_submit(boarding_seat_occupant_index, _unit_action_vehicle_exit_immediate);
							}

							unit_action_request request = { 0 };
							request.type = _unit_action_vehicle_enter;
							request.vehicle_enter.vehicle_index = target_parent_object_index;
							request.vehicle_enter.seat_index = (short)unit_board_vehicle_data->boarding_seat_index;
							request.vehicle_enter.immediate = false;
							request.vehicle_enter.force_entry = false;
							unit_action_submit(unit_index, &request);
						}

						if (unit->object.parent_object_index == target_parent_object_index && unit->unit.parent_seat_index == unit_board_vehicle_data->boarding_seat_index)
						{
							unit_action_submit(unit_index, _unit_action_vehicle_board);
							handled = true;
						}
					}
				}
			}
		}
	}

	return handled;
}

long c_simulation_unit_grenade_initiate_event_definition::event_type()
{
	return _simulation_event_type_unit_grenade_initiate;
}

char const *c_simulation_unit_grenade_initiate_event_definition::event_type_name()
{
	return "unit-grenade-initiate";
}

long c_simulation_unit_grenade_initiate_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_grenade_initiate_event_data);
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

void c_simulation_unit_grenade_initiate_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2399, event);
	match_assert(THIS_FILE, 2400, out_minimum_required_bits);

	*out_minimum_required_bits = 1;
}

real c_simulation_unit_grenade_initiate_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2414, event);
	match_assert(THIS_FILE, 2415, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_unit_grenade_initiate_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_grenade_initiate_event_data const *unit_grenade_initiate_data = (s_simulation_unit_grenade_initiate_event_data const *)payload;

	match_assert(THIS_FILE, 2459, payload_size==sizeof(struct s_simulation_unit_grenade_initiate_event_data));
	match_assert(THIS_FILE, 2460, payload);
	match_assert(THIS_FILE, 2461, packet);

	match_assert(THIS_FILE, 2463, unit_grenade_initiate_data->grenade_type>=0 && unit_grenade_initiate_data->grenade_type<k_unit_grenade_types_count);
	packet->write_integer("grenade-type", unit_grenade_initiate_data->grenade_type, 1);
}

bool c_simulation_unit_grenade_initiate_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_grenade_initiate_event_data *unit_grenade_initiate_data = (s_simulation_unit_grenade_initiate_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 2477, payload_size==sizeof(struct s_simulation_unit_grenade_initiate_event_data));
	match_assert(THIS_FILE, 2478, payload);
	match_assert(THIS_FILE, 2479, packet);

	unit_grenade_initiate_data->grenade_type = (short)packet->read_integer("grenade-type", 1);
	decode_success = decode_success && unit_grenade_initiate_data->grenade_type >= 0 && unit_grenade_initiate_data->grenade_type < k_unit_grenade_types_count;

	return decode_success;
}

bool c_simulation_unit_grenade_initiate_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_unit_grenade_initiate_event_data const *unit_grenade_initiate_data = (s_simulation_unit_grenade_initiate_event_data const *)payload;
	bool handled = false;
	long unit_index;

	match_assert(THIS_FILE, 2498, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 2499, entity_reference_indices);
	match_assert(THIS_FILE, 2500, payload_size==sizeof(struct s_simulation_unit_grenade_initiate_event_data));
	match_assert(THIS_FILE, 2501, payload);

	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (unit_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-grenade-initiate event has invalid unit index (entity index 0x%08X)", entity_reference_indices[0]));
	}
	else
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.object_identifier.get_type() != _object_type_biped)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-grenade-initiate event for a unit 0x%08X who is not a biped (%s)", unit_index, tag_name_strip_path(tag_get_name(unit->definition_index))));
		}
		else if (unit->object.damage_flags.test(_object_dead_bit))
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-grenade-initiate event for dead unit 0x%08X", unit_index));
		}
		else
		{
			unit_action_request request;

			unit_set_desired_grenade_type(unit_index, unit_grenade_initiate_data->grenade_type);
			csmemset(&request, 0, sizeof(request));
			request.type = _unit_action_grenade;
			request.grenade.network_predicted = true;
			unit_action_submit(unit_index, &request);
			handled = true;
		}
	}

	return handled;
}

long c_simulation_unit_grenade_release_event_definition::event_type()
{
	return _simulation_event_type_unit_grenade_release;
}

char const *c_simulation_unit_grenade_release_event_definition::event_type_name()
{
	return "unit-grenade-release";
}

long c_simulation_unit_grenade_release_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_grenade_release_event_data);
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

void c_simulation_unit_grenade_release_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2585, event);
	match_assert(THIS_FILE, 2586, out_minimum_required_bits);

	*out_minimum_required_bits = 66;
}

real c_simulation_unit_grenade_release_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2603, event);
	match_assert(THIS_FILE, 2604, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_unit_grenade_release_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_grenade_release_event_data const *unit_grenade_release_data = (s_simulation_unit_grenade_release_event_data const *)payload;

	match_assert(THIS_FILE, 2651, payload_size==sizeof(struct s_simulation_unit_grenade_release_event_data));
	match_assert(THIS_FILE, 2652, payload);
	match_assert(THIS_FILE, 2653, packet);

	match_assert(THIS_FILE, 2655, unit_grenade_release_data->grenade_type>=0 && unit_grenade_release_data->grenade_type<k_unit_grenade_types_count);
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

	match_assert(THIS_FILE, 2674, payload_size==sizeof(struct s_simulation_unit_grenade_release_event_data));
	match_assert(THIS_FILE, 2675, payload);
	match_assert(THIS_FILE, 2676, packet);

	unit_grenade_release_data->grenade_type = (short)packet->read_integer("grenade-type", 1);
	simulation_read_quantized_position(packet, &unit_grenade_release_data->aiming_origin, 16);
	packet->read_unit_vector("aiming-vector", &unit_grenade_release_data->aiming_vector);
	decode_success = decode_success && unit_grenade_release_data->grenade_type >= 0 && unit_grenade_release_data->grenade_type < k_unit_grenade_types_count;

	return decode_success;
}

bool c_simulation_unit_grenade_release_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_unit_grenade_release_event_data const *unit_grenade_release_data = (s_simulation_unit_grenade_release_event_data const *)payload;
	bool handled = false;
	long unit_index;

	match_assert(THIS_FILE, 2697, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 2698, entity_reference_indices);
	match_assert(THIS_FILE, 2699, payload_size==sizeof(struct s_simulation_unit_grenade_release_event_data));
	match_assert(THIS_FILE, 2700, payload);

	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (unit_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-grenade-release event has invalid unit index (entity index 0x%08X)", entity_reference_indices[0]));
	}
	else
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.object_identifier.get_type() != _object_type_biped)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-grenade-release event for a unit 0x%08X who is not a biped (%s)", unit_index, tag_name_strip_path(tag_get_name(unit->definition_index))));
		}
		else if (unit->object.damage_flags.test(_object_dead_bit))
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-grenade-release event for dead unit 0x%08X", unit_index));
		}
		else
		{
			unit_action_request request;

			unit_set_desired_grenade_type(unit_index, unit_grenade_release_data->grenade_type);
			csmemset(&request, 0, sizeof(request));
			request.type = _unit_action_grenade;
			request.grenade.network_throw_immediate = true;
			request.grenade.network_aiming_origin = unit_grenade_release_data->aiming_origin;
			request.grenade.network_aiming_vector = unit_grenade_release_data->aiming_vector;
			unit_action_submit(unit_index, &request);
			handled = true;
		}
	}

	return handled;
}

long c_simulation_unit_melee_damage_event_definition::event_type()
{
	return _simulation_event_type_unit_melee_damage;
}

char const *c_simulation_unit_melee_damage_event_definition::event_type_name()
{
	return "unit-melee-damage";
}

long c_simulation_unit_melee_damage_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_melee_damage_event_data);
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

void c_simulation_unit_melee_damage_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2788, event);
	match_assert(THIS_FILE, 2789, out_minimum_required_bits);

	*out_minimum_required_bits = 33;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_unit_melee_damage_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2812, event);
	match_assert(THIS_FILE, 2813, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_unit_melee_damage_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_melee_damage_event_data const *unit_melee_damage_data = (s_simulation_unit_melee_damage_event_data const *)payload;

	match_assert(THIS_FILE, 2857, payload_size==sizeof(struct s_simulation_unit_melee_damage_event_data));
	match_assert(THIS_FILE, 2858, payload);
	match_assert(THIS_FILE, 2859, packet);

	simulation_definition_index_encode_raw("damage-definition-index", packet, &unit_melee_damage_data->damage_definition_index);
	packet->write_bool("breakable-surface-exists", unit_melee_damage_data->breakable_surface_index != NONE);
	if (unit_melee_damage_data->breakable_surface_index != NONE)
	{
		match_assert(THIS_FILE, 2870, unit_melee_damage_data->surface_index!=NONE);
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

	match_assert(THIS_FILE, 2895, payload_size==sizeof(struct s_simulation_unit_melee_damage_event_data));
	match_assert(THIS_FILE, 2896, payload);
	match_assert(THIS_FILE, 2897, packet);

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

bool c_simulation_unit_melee_damage_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_unit_melee_damage_event_data const *unit_melee_damage_data = (s_simulation_unit_melee_damage_event_data const *)payload;
	c_global_material_type global_material_type;
	long unit_index;
	long target_object_index;
	long breakable_surface_index;
	long instanced_geometry_instance_index;
	long surface_index;
	s_damage_reporting_info damage_reporting_info;
	bool handled = false;

	match_assert(THIS_FILE, 2947, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 2948, entity_reference_indices);
	match_assert(THIS_FILE, 2949, payload_size==sizeof(struct s_simulation_unit_melee_damage_event_data));
	match_assert(THIS_FILE, 2950, payload);

	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	target_object_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);

	breakable_surface_index = unit_melee_damage_data->breakable_surface_index;
	instanced_geometry_instance_index = unit_melee_damage_data->instanced_geometry_instance_index;
	surface_index = unit_melee_damage_data->surface_index;
	if (breakable_surface_index != NONE && !breakable_surface_valid(instanced_geometry_instance_index, breakable_surface_index, surface_index))
	{
		breakable_surface_index = NONE;
		instanced_geometry_instance_index = NONE;
		surface_index = NONE;
	}

	damage_reporting_info.info = unit_melee_damage_data->damage_reporting_info;
	if (damage_reporting_info.type < 0 || damage_reporting_info.type >= k_damage_reporting_type_count)
	{
		damage_reporting_info.type = _damage_reporting_type_unknown;
	}

	global_material_type = unit_melee_damage_data->global_material_type;
	if (!global_get_material(global_material_type))
	{
		global_material_type = k_global_material_type_invalid;
	}

	if (unit_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-damage event has invalid unit index (entity index 0x%08X)", entity_reference_indices[0]));
	}
	else
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.object_identifier.get_type() != _object_type_biped)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-damage event for a unit 0x%08X who is not a biped (%s)", unit_index, tag_name_strip_path(tag_get_name(unit->definition_index))));
		}
		else if (unit->object.damage_flags.test(_object_dead_bit))
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-damage event for dead unit 0x%08X", unit_index));
		}
		else if (target_object_index == NONE && breakable_surface_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-damage event for unit 0x%08X has no valid target (entity 0x%08X surface %d/%d)", unit_index, entity_reference_indices[1], unit_melee_damage_data->breakable_surface_index, unit_melee_damage_data->surface_index));
		}
		else if (!tag_try_and_get_unsafe(DAMAGE_EFFECT_DEFINITION_TAG, unit_melee_damage_data->damage_definition_index))
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-damage event for unit 0x%08X has corrupt damage definition tag index (0x%08X)", unit_index, unit_melee_damage_data->damage_definition_index));
		}
		else if (target_object_index != NONE &&
			distance_squared3d(&unit->object.bounding_sphere_center, &object_get(target_object_index)->object.bounding_sphere_center) > k_maximum_melee_target_distance_squared)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-damage event for unit 0x%08X vs object 0x%08X failed distance sanity check", unit_index, target_object_index));
		}
		else
		{
			s_unit_player_melee_damage_target damage_target;

			damage_target.object_index = target_object_index;
			damage_target.breakable_surface_index = breakable_surface_index;
			damage_target.instanced_geometry_instance_index = instanced_geometry_instance_index;
			damage_target.surface_index = surface_index;
			damage_target.global_material_type = global_material_type;
			damage_target.scale = unit_melee_damage_data->scale;
			damage_target.damage_reporting_info = damage_reporting_info.info;
			unit_cause_player_melee_damage(unit_index, unit_melee_damage_data->damage_definition_index, &damage_target);
		}
	}

	return handled;
}

long c_simulation_unit_melee_initiate_event_definition::event_type()
{
	return _simulation_event_type_unit_melee_initiate;
}

char const *c_simulation_unit_melee_initiate_event_definition::event_type_name()
{
	return "unit-melee-initiate";
}

long c_simulation_unit_melee_initiate_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_melee_initiate_event_data);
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

void c_simulation_unit_melee_initiate_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 3078, event);
	match_assert(THIS_FILE, 3079, out_minimum_required_bits);

	*out_minimum_required_bits = 2;
}

real c_simulation_unit_melee_initiate_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 3093, event);
	match_assert(THIS_FILE, 3094, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_unit_melee_initiate_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_melee_initiate_event_data const *unit_melee_initiate_data = (s_simulation_unit_melee_initiate_event_data const *)payload;

	match_assert(THIS_FILE, 3138, payload_size==sizeof(struct s_simulation_unit_melee_initiate_event_data));
	match_assert(THIS_FILE, 3139, payload);
	match_assert(THIS_FILE, 3140, packet);

	match_assert(THIS_FILE, 3142, unit_melee_initiate_data->player_melee_type>_unit_melee_player_type_none && unit_melee_initiate_data->player_melee_type<k_unit_melee_player_type_count);
	packet->write_integer("melee-type", unit_melee_initiate_data->player_melee_type, 2);
}

bool c_simulation_unit_melee_initiate_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_unit_melee_initiate_event_data *unit_melee_initiate_data = (s_simulation_unit_melee_initiate_event_data *)payload;
	bool success = true;

	match_assert(THIS_FILE, 3157, payload_size==sizeof(struct s_simulation_unit_melee_initiate_event_data));
	match_assert(THIS_FILE, 3158, payload);
	match_assert(THIS_FILE, 3159, packet);

	unit_melee_initiate_data->player_melee_type = (short)packet->read_integer("melee-type", 2);
	success = success && unit_melee_initiate_data->player_melee_type > _unit_melee_player_type_none && unit_melee_initiate_data->player_melee_type < k_unit_melee_player_type_count;

	return success;
}

bool c_simulation_unit_melee_initiate_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	s_simulation_unit_melee_initiate_event_data const *unit_melee_initiate_data = (s_simulation_unit_melee_initiate_event_data const *)payload;
	bool handled = false;
	long unit_index;
	long target_unit_index;

	match_assert(THIS_FILE, 3179, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 3180, entity_reference_indices);
	match_assert(THIS_FILE, 3181, payload_size==sizeof(struct s_simulation_unit_melee_initiate_event_data));
	match_assert(THIS_FILE, 3182, payload);

	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	target_unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);
	if (unit_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-initiate event has invalid unit index (entity index 0x%08X)", entity_reference_indices[0]));
	}
	else
	{
		unit_datum *unit = unit_get(unit_index);

		if (target_unit_index != NONE && !(FLAG(object_get_type(target_unit_index)) & _object_mask_unit))
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-initiate event for unit 0x%08X with target 0x%08X that is not a unit (%s)", unit_index, target_unit_index, tag_name_strip_path(tag_get_name(object_get(target_unit_index)->definition_index))));
			target_unit_index = NONE;
		}

		if (unit->object.object_identifier.get_type() != _object_type_biped)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-initiate event for a unit 0x%08X who is not a biped (%s)", unit_index, tag_name_strip_path(tag_get_name(unit->definition_index))));
		}
		else if (unit->object.damage_flags.test(_object_dead_bit))
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-melee-initiate event for dead unit 0x%08X", unit_index));
		}
		else
		{
			unit_action_request request;

			csmemset(&request, 0, sizeof(request));
			request.type = _unit_action_melee_player;
			request.melee_player.melee_player_type = unit_melee_initiate_data->player_melee_type;
			request.melee_player.target_unit_index = target_unit_index;
			request.melee_player.melee_prediction_type = true;
			unit_action_submit(unit_index, &request);
		}
	}

	return handled;
}

long c_simulation_vehicle_flip_event_definition::event_type()
{
	return _simulation_event_type_vehicle_flip;
}

char const *c_simulation_vehicle_flip_event_definition::event_type_name()
{
	return "vehicle-flip";
}

long c_simulation_vehicle_flip_event_definition::payload_size()
{
	return 0;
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

void c_simulation_vehicle_flip_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 3280, event);
	match_assert(THIS_FILE, 3281, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

real c_simulation_vehicle_flip_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 3295, event);
	match_assert(THIS_FILE, 3296, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_vehicle_flip_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 3338, payload_size==0);
	match_assert(THIS_FILE, 3339, payload==NULL);
	match_assert(THIS_FILE, 3340, packet);
}

bool c_simulation_vehicle_flip_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	match_assert(THIS_FILE, 3353, payload_size==0);
	match_assert(THIS_FILE, 3354, payload==NULL);
	match_assert(THIS_FILE, 3355, packet);

	return true;
}

bool c_simulation_vehicle_flip_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	long vehicle_index;
	long unit_index;
	bool handled = false;

	match_assert(THIS_FILE, 3373, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 3374, entity_reference_indices);
	match_assert(THIS_FILE, 3375, payload_size==0);
	match_assert(THIS_FILE, 3376, payload==NULL);

	vehicle_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[1]);
	if (vehicle_index != NONE && unit_index != NONE)
	{
		e_object_type object_type_a = object_get_type(vehicle_index);
		e_object_type object_type_b = object_get_type(unit_index);

		if ((FLAG(object_type_a) & _object_mask_vehicle) && (FLAG(object_type_b) & _object_mask_unit))
		{
			unit_datum *unit = unit_get(unit_index);
			unit_datum *vehicle = unit_get(vehicle_index);

			if (unit->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-vehicle-flip event from dead unit 0x%08X", unit_index));
			}
			else if (vehicle->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-vehicle-flip event from unit 0x%08X on dead vehicle 0x%08X", unit_index, vehicle_index));
			}
			else if (distance_squared3d(&unit->object.bounding_sphere_center, &vehicle->object.bounding_sphere_center) > 16.0f)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-vehicle-flip event from unit 0x%08X on vehicle 0x%08X failed distance sanity check", unit_index, vehicle_index));
			}
			else
			{
				unit_action_request request;

				request.type = _unit_action_vehicle_flip;
				request.vehicle_flip.flipper_unit_index = unit_index;
				handled = unit_action_submit(vehicle_index, &request);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: vehicle-flip event referred to entities [0x%08X]/[0x%08X] with objects [0x%08x]/[0x%08X] types %d/%d (not a vehicle and a unit)", entity_reference_indices[0], entity_reference_indices[1], vehicle_index, unit_index, object_type_a, object_type_b));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: vehicle-flip event referred to entities 0x%08X/0x%08X without objects (0x%08x/0x%08X)", entity_reference_indices[0], entity_reference_indices[1], vehicle_index, unit_index));
	}

	return handled;
}

long c_simulation_vehicle_trick_event_definition::event_type()
{
	return _simulation_event_type_vehicle_trick;
}

char const *c_simulation_vehicle_trick_event_definition::event_type_name()
{
	return "vehicle-trick";
}

long c_simulation_vehicle_trick_event_definition::payload_size()
{
	return sizeof(s_simulation_vehicle_trick_event_data);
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

void c_simulation_vehicle_trick_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 3482, event);
	match_assert(THIS_FILE, 3483, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

real c_simulation_vehicle_trick_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 3497, event);
	match_assert(THIS_FILE, 3498, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_vehicle_trick_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_vehicle_trick_event_data const *simulation_vehicle_trick_event_data = (s_simulation_vehicle_trick_event_data const *)payload;

	match_assert(THIS_FILE, 3542, payload_size==sizeof(s_simulation_vehicle_trick_event_data));
	match_assert(THIS_FILE, 3543, packet);

	packet->write_integer("vehicle-trick-type", simulation_vehicle_trick_event_data->vehicle_trick_type, 2);
}

bool c_simulation_vehicle_trick_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet)
{
	s_simulation_vehicle_trick_event_data *simulation_vehicle_trick_event_data = (s_simulation_vehicle_trick_event_data *)payload;

	match_assert(THIS_FILE, 3558, payload_size==sizeof(s_simulation_vehicle_trick_event_data));
	match_assert(THIS_FILE, 3559, packet);

	simulation_vehicle_trick_event_data->vehicle_trick_type = (e_vehicle_trick_type)packet->read_integer("vehicle-trick-type", 2);

	return true;
}

bool c_simulation_vehicle_trick_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	long vehicle_index;
	bool handled = false;
	s_simulation_vehicle_trick_event_data const *simulation_vehicle_trick_event_data;

	match_assert(THIS_FILE, 3576, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 3577, entity_reference_indices);
	match_assert(THIS_FILE, 3578, payload_size==sizeof(s_simulation_vehicle_trick_event_data));

	simulation_vehicle_trick_event_data = (s_simulation_vehicle_trick_event_data const *)payload;
	vehicle_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (vehicle_index != NONE)
	{
		e_object_type object_type = object_get_type(vehicle_index);

		if (FLAG(object_type) & _object_mask_vehicle)
		{
			if (IN_RANGE(simulation_vehicle_trick_event_data->vehicle_trick_type, _vehicle_trick_type_none, _vehicle_trick_type_back_loop))
			{
				handled = vehicle_start_trick(vehicle_index, simulation_vehicle_trick_event_data->vehicle_trick_type);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:event: vehicle-trick event (entity [0x%08X], object [0x%08x]) had an out of range trick type. expected trick in range 0 -> %d, got %d", entity_reference_indices[0], vehicle_index, _vehicle_trick_type_back_loop, simulation_vehicle_trick_event_data->vehicle_trick_type));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: vehicle-trick event referred to entity [0x%08X] with object [0x%08x] types %d (not a vehicle)", entity_reference_indices[0], vehicle_index, object_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: vehicle-flip event referred to entity 0x%08X without object (0x%08x)", entity_reference_indices[0], vehicle_index));
	}

	return handled;
}

long c_simulation_unit_pickup_event_definition::event_type()
{
	return _simulation_event_type_unit_pickup;
}

char const *c_simulation_unit_pickup_event_definition::event_type_name()
{
	return "unit-pickup";
}

long c_simulation_unit_pickup_event_definition::payload_size()
{
	return sizeof(s_simulation_unit_pickup_event_data);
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

void c_simulation_unit_pickup_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	s_simulation_unit_pickup_event_data const *simulation_unit_pickup_event_data = (s_simulation_unit_pickup_event_data const *)event->get_payload_data();
	long required_bits = 0;

	match_assert(THIS_FILE, 3689, event);
	match_assert(THIS_FILE, 3668, out_minimum_required_bits);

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

	match_assert(THIS_FILE, 3695, event);
	match_assert(THIS_FILE, 3696, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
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

void c_simulation_unit_pickup_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet)
{
	s_simulation_unit_pickup_event_data const *simulation_unit_pickup_event_data = (s_simulation_unit_pickup_event_data const *)payload;

	match_assert(THIS_FILE, 3751, payload_size == c_simulation_unit_pickup_event_definition::payload_size());
	match_assert(THIS_FILE, 3752, packet);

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

	match_assert(THIS_FILE, 3778, payload_size == c_simulation_unit_pickup_event_definition::payload_size());
	match_assert(THIS_FILE, 3779, packet);

	simulation_unit_pickup_event_data->pickup_type = (short)packet->read_integer("unit-pickup-type", 3);
	simulation_definition_index_decode_raw("unit-pickup-definition-index", packet, &simulation_unit_pickup_event_data->definition_index);
	if (simulation_unit_pickup_event_data->pickup_type == _simulation_unit_pickup_type_ammo)
	{
		packet->read_raw_data("count", &simulation_unit_pickup_event_data->count, SIZEOF_BITS(simulation_unit_pickup_event_data->count));
	}

	return true;
}

bool c_simulation_unit_pickup_event_definition::apply_game_event(
	long entity_reference_count,
	long const *entity_reference_indices,
	long payload_size,
	void const *payload)
{
	bool handled = false;
	long unit_index;

	match_assert(THIS_FILE, 3807, entity_reference_count==number_of_entity_references());
	match_assert(THIS_FILE, 3808, entity_reference_indices);
	match_assert(THIS_FILE, 3809, payload_size == c_simulation_unit_pickup_event_definition::payload_size());
	match_assert(THIS_FILE, 3810, payload);

	unit_index = simulation_object_get_replicated_object_from_entity(entity_reference_indices[0]);
	if (unit_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: invalid unit index for unit pickup 0x%08X", entity_reference_indices[0]));
	}
	else
	{
		s_simulation_unit_pickup_event_data const *simulation_unit_pickup_event_data = (s_simulation_unit_pickup_event_data const *)payload;
		long user_index = user_index_from_unit_index(unit_index);

		if (user_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit index 0x%08X has invalid user index", unit_index));
		}
		else if (simulation_unit_pickup_event_data->pickup_type != _simulation_unit_pickup_type_teleporter_blocked && (simulation_unit_pickup_event_data->definition_index == NONE || !tag_try_and_get_unsafe(ITEM_DEFINITION_TAG, simulation_unit_pickup_event_data->definition_index)))
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit pickup bad definition index 0x%08X", simulation_unit_pickup_event_data->definition_index));
		}
		else
		{
			switch (simulation_unit_pickup_event_data->pickup_type)
			{
			case _simulation_unit_pickup_type_weapon:
				hud_picked_up_weapon(user_index, simulation_unit_pickup_event_data->definition_index);
				break;
			case _simulation_unit_pickup_type_grenade:
				hud_picked_up_grenade(user_index, simulation_unit_pickup_event_data->definition_index);
				equipment_definition_handle_pickup(simulation_unit_pickup_event_data->definition_index);
				break;
			case _simulation_unit_pickup_type_ammo:
			{
				struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, simulation_unit_pickup_event_data->definition_index);

				if (FLAG(object_definition->object.type) & _object_mask_weapon)
				{
					struct weapon_definition *weapon_definition = (struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, simulation_unit_pickup_event_data->definition_index);

					if (weapon_definition->weapon.pickup_sound.index != NONE)
					{
						unspatialized_impulse_sound_new(weapon_definition->weapon.pickup_sound.index, 1.0f);
					}
				}
				else
				{
					equipment_definition_handle_pickup(simulation_unit_pickup_event_data->definition_index);
				}
				hud_picked_up_ammunition(user_index, simulation_unit_pickup_event_data->definition_index, simulation_unit_pickup_event_data->count);
				break;
			}
			case _simulation_unit_pickup_type_powerup:
			{
				equipment_definition *equipment = equipment_definition_get(simulation_unit_pickup_event_data->definition_index);
				unit_datum *unit = unit_get(unit_index);
				long player_index = unit->unit.player_index;

				if (equipment->equipment.powerup_type == _equipment_powerup_over_shield)
				{
					player_over_shield_screen_effect(player_index);
				}
				else if (equipment->equipment.powerup_type == _equipment_powerup_health)
				{
					player_health_pack_screen_effect(player_index);
				}
				else if (equipment->equipment.powerup_type == _equipment_powerup_active_camouflage)
				{
					player_active_camo_screen_effect(player_index);
				}
				equipment_definition_handle_pickup(simulation_unit_pickup_event_data->definition_index);
				hud_picked_up_powerup(user_index, simulation_unit_pickup_event_data->definition_index);
				break;
			}
			case _simulation_unit_pickup_type_teleporter_blocked:
			{
				unit_datum *unit = unit_get(unit_index);

				if (unit->unit.player_index == NONE)
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:unit: player blocking teleporter event has an invalid player index"));
				}
				else
				{
					display_teleporter_blocked_message(unit->unit.player_index);
				}
				break;
			}
			default:
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:event: unit pickup invalid type %d unit [0x%08X]", simulation_unit_pickup_event_data->pickup_type, unit_index));
				break;
			}
			}
		}
	}

	return handled;
}
