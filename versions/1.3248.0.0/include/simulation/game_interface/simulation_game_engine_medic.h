#ifndef __SIMULATION_GAME_ENGINE_MEDIC_H__
#define __SIMULATION_GAME_ENGINE_MEDIC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_entities.h"

/* ---------- constants */

enum
{
	_simulation_medic_update_team_bitvectors_bit = k_simulation_game_engine_update_flag_count,
	k_simulation_medic_update_flag_count
};

/* ---------- types */

struct s_medic_engine_state_data
{
	s_game_engine_state_data global_state;
	word team_bitvectors[k_multiplayer_team_count];
};

static_assert(sizeof(s_medic_engine_state_data) == 0x34, "s_medic_engine_state_data");

class c_simulation_medic_engine_globals_definition :
	public c_simulation_game_engine_globals_definition
{
public:
	~c_simulation_medic_engine_globals_definition()
	{
	}

	virtual long entity_type()
	{
		return _simulation_entity_type_medic_engine_globals;
	}

	virtual char const *entity_type_name()
	{
		return "medic-engine-globals";
	}

	virtual long state_data_size()
	{
		return sizeof(s_medic_engine_state_data);
	}

	virtual long update_flag_count()
	{
		return k_simulation_medic_update_flag_count;
	}

	virtual unsigned long initial_update_mask();
	virtual void update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits);
	virtual void write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer);
	virtual bool entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	virtual bool entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet);
	virtual bool entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size);
};

/* ---------- globals */

extern c_simulation_medic_engine_globals_definition g_simulation_medic_engine_globals_definition;

#endif // __SIMULATION_GAME_ENGINE_MEDIC_H__
