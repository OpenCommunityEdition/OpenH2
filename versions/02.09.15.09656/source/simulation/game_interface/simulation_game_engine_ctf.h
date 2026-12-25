#ifndef __SIMULATION_GAME_ENGINE_CTF_H__
#define __SIMULATION_GAME_ENGINE_CTF_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_entities.h"

/* ---------- constants */

enum
{
	_simulation_ctf_update_defensive_team_bit = k_simulation_game_engine_update_flag_count,
	_simulation_ctf_update_flag_swap_timer_bit,
	_simulation_ctf_update_flag_reset_timers_bit,
	_simulation_ctf_update_flag_arming_timers_bit,
	_simulation_ctf_update_flag_weapon_flags_bit,
	_simulation_ctf_update_player_that_placed_bombs_bit,
	k_simulation_ctf_update_flag_count
};

/* ---------- types */

struct s_ctf_engine_state_data
{
	s_game_engine_state_data global_state;
	long defensive_team_index;
	long flag_swap_timer;
	short flag_reset_timers[k_multiplayer_team_designator_count];
	short flag_arming_timers[k_multiplayer_team_designator_count];
	byte flag_weapon_flags[k_multiplayer_team_designator_count];
	long absolute_player_that_placed_bomb[k_multiplayer_team_designator_count];
	bool unknown80;
};

class c_simulation_ctf_engine_globals_definition :
	public c_simulation_game_engine_globals_definition
{
public:
	~c_simulation_ctf_engine_globals_definition()
	{
	}

	virtual long entity_type()
	{
		return _simulation_entity_type_ctf_engine_globals;
	}

	virtual char const *entity_type_name()
	{
		return "ctf-engine-globals";
	}

	virtual long state_data_size()
	{
		return sizeof(s_ctf_engine_state_data);
	}

	virtual long update_flag_count()
	{
		return k_simulation_ctf_update_flag_count;
	}

	virtual unsigned long initial_update_mask();
	virtual void update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits);
	virtual void write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer);
	virtual bool entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	virtual bool entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet);
	virtual bool entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size);
};

/* ---------- globals */

extern c_simulation_ctf_engine_globals_definition g_simulation_ctf_engine_globals_definition;

#endif // __SIMULATION_GAME_ENGINE_CTF_H__
