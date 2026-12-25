#ifndef __SIMULATION_UPDATE_H__
#define __SIMULATION_UPDATE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/controllers.h"
#include "simulation/simulation_actors.h"
#include "units/unit_control.h"

/* ---------- constants */

enum
{
	k_maximum_simulation_player_updates = 64
};

enum e_simulation_player_update_type
{
	_simulation_player_update_type_left_game = 0,
	_simulation_player_update_type_swap,
	_simulation_player_update_type_remove,
	_simulation_player_update_type_added,
	_simulation_player_update_type_configuration,
	k_simulation_player_update_type_count
};

/* ---------- types */

struct simulation_player_update
{
	long player_index;
	s_player_identifier player_identifier;
	long update_type;
	s_machine_identifier machine_identifier;
	long user_index;
	e_controller_index controller_index;
	bool player_left_game;
	s_player_configuration player_data;
	long swap_player_index;
	s_player_identifier swap_player_identifier;
};

struct simulation_machine_update
{
	unsigned long machine_valid_mask;
	s_machine_identifier machine_identifiers[k_maximum_machines];
};

/* simulation_update is a function too: with simulation.h it has to be struct simulation_update */
struct simulation_update
{
	long update_number;
	bool simulation_in_progress;
	unsigned long valid_player_mask;
	player_action player_actions[k_maximum_players];
	unsigned long valid_actor_mask;
	long actor_unit_indices[k_network_maximum_actors_per_simulation];
	unit_control_data actor_control[k_network_maximum_actors_per_simulation];
	bool machine_update_valid;
	simulation_machine_update machine_update;
	long player_update_count;
	simulation_player_update player_updates[k_maximum_simulation_player_updates];
	bool flush_gamestate;
	long verify_game_time;
	unsigned long verify_random_seed;
};

#endif // __SIMULATION_UPDATE_H__
