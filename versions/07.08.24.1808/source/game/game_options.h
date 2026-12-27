#ifndef __GAME_OPTIONS_H__
#define __GAME_OPTIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

enum
{
	k_persistent_campaign_grenade_count = 2,
	k_persistent_campaign_character_count = 2
};

/* ---------- forward declarations */

enum e_main_menu_entry_point;

/* ---------- types */

struct s_persistent_campaign_weapon
{
	short damage_reporting_type;
	short rounds_inventory;
	short rounds_loaded;
	short battery;
};

struct s_persistent_campaign_player
{
	bool valid;
	s_persistent_campaign_weapon primary_weapon;
	s_persistent_campaign_weapon backpack_weapon;
	s_persistent_campaign_weapon secondary_weapon;
	byte grenade_counts[k_persistent_campaign_grenade_count];
};

struct game_player_options
{
	bool valid;
	bool player_left_game;
	short user_index;
	e_controller_index controller_index;
	s_machine_identifier machine_identifier;
	s_player_identifier player_identifier;
	s_player_configuration configuration;
	s_persistent_campaign_player campaign_players[k_persistent_campaign_character_count];   /* as the master chief and as the arbiter */
};

struct game_machine_options
{
	unsigned long machine_valid_mask;
	s_machine_identifier machine_identifiers[k_maximum_machines];
	bool local_machine_exists;
	s_machine_identifier local_machine_identifier;
};

struct game_options
{
	long game_mode;
	char game_simulation;
	char game_network_type;
	bool dedicated;                                  /* game_is_dedicated */
	short game_tick_rate;
	unsigned __int64 game_instance;
	unsigned long random_seed;
	bool load_map_securely;
	s_map_id secure_map_id;                          /* in place of scenario_path */
	e_campaign_id campaign_id;
	e_map_id map_id;
	wchar_t scenario_path[260];
	short initial_bsp_index;
	byte unknown292[2];
	bool load_level_only;
	char dump_machine_index;
	bool dump_object_log;
	bool dump_random_seeds;
	bool playtest_mode;
	short campaign_difficulty;
	bool campaign_is_cooperative;
	bool campaign_allow_persistent_storage;
	s_game_variant game_variant;
	e_main_menu_entry_point main_menu_entry_point;
	game_machine_options machines;
	game_player_options players[k_maximum_players];
};

#endif // __GAME_OPTIONS_H__
