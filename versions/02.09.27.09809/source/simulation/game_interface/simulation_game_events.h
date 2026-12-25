#ifndef __SIMULATION_GAME_EVENTS_H__
#define __SIMULATION_GAME_EVENTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_simulation_event_type
{
	_simulation_event_type_damage_aftermath = 0,
	_simulation_event_type_damage_section_response,
	_simulation_event_type_breakable_surface_damage,
	_simulation_event_type_projectile_attached,
	_simulation_event_type_projectile_effect,
	_simulation_event_type_projectile_impact_effect,
	_simulation_event_type_projectile_object_impact_effect,
	_simulation_event_type_game_engine,
	_simulation_event_type_unit_board_vehicle,
	_simulation_event_type_unit_pickup,
	_simulation_event_type_weapon_effect,
	_simulation_event_type_unit_exit_vehicle,
	_simulation_event_type_weapon_fire,
	_simulation_event_type_weapon_reload,
	_simulation_event_type_unit_grenade_initiate,
	_simulation_event_type_unit_melee_initiate,
	_simulation_event_type_weapon_pickup,
	_simulation_event_type_weapon_put_away,
	_simulation_event_type_weapon_drop,
	_simulation_event_type_vehicle_flip,
	_simulation_event_type_vehicle_trick,
	_simulation_event_type_device_touch,
	_simulation_event_type_unit_grenade_release,
	_simulation_event_type_unit_melee_damage,
	_simulation_event_type_unit_enter_vehicle,
	_simulation_event_type_game_engine_request_boot_player,
	k_simulation_event_type_count
};

/* ---------- prototypes */

void simulation_event_generate(long event_type, long object_reference_count, long const *object_reference_indices, long exclude_player_index, long event_payload_size, void const *event_payload, long cancel_timer_milliseconds);
void simulation_event_generate_exclusive(long event_type, long object_reference_count, long const *object_reference_indices, long exclusive_player_index, long event_payload_size, void const *event_payload, long cancel_timer_milliseconds);

#endif // __SIMULATION_GAME_EVENTS_H__
