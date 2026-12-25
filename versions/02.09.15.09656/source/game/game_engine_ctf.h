#ifndef __GAME_ENGINE_CTF_H__
#define __GAME_ENGINE_CTF_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_multiplayer_teams = 8,
	k_neutral_ctf_flag_identifier = k_maximum_multiplayer_teams,
	k_ctf_flag_count
};

/* ---------- forward declarations */

class c_game_engine;

/* ---------- types */

struct s_return_zone_info
{
	real radius;
	real depth;
	real height;
};

struct s_ctf_globals
{
	bool netpoints_initialized;
	c_static_array<short, k_ctf_flag_count> flag_spawn_netpoint_indices;
	c_static_array<short, k_ctf_flag_count> return_netpoint_indices;
	c_static_array<short, k_ctf_flag_count> alternate_return_netpoint_indices;
	long neutral_flag_spawn_netpoint_index;
	c_static_array<s_return_zone_info, k_ctf_flag_count> return_zones;
	c_static_array<s_return_zone_info, k_ctf_flag_count> alternate_return_zones;
	c_static_array<short, k_ctf_flag_count> flag_reset_timer;
	c_static_array<short, k_ctf_flag_count> timeout_return_second_counter;
	c_static_array<short, k_ctf_flag_count> touch_return_timer;
	c_static_array<long, k_ctf_flag_count> player_emblem_for_flag;
	c_static_array<byte, k_ctf_flag_count> flag_weapon_flags;
	c_static_array<long, k_ctf_flag_count> player_that_placed_bomb;
	c_static_array<short, k_ctf_flag_count> flag_arming_timer;
	long failure_event_times[k_maximum_players];
	long defensive_team_index;
	byte unknown1F8[0x4];
	bool timer_frozen;
	long sudden_death_ticks;
	word helper_flags;
};

/* ---------- prototypes */

real ctf_bomb_get_arming_theta(long weapon_index);

/* ---------- globals */

extern c_game_engine *ctf_engine;

#endif // __GAME_ENGINE_CTF_H__
