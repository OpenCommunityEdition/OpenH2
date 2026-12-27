/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/game_interface/simulation_game_engine_ctf.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\game_interface\\simulation_game_engine_ctf.cpp"

/* ---------- globals */

c_simulation_ctf_engine_globals_definition g_simulation_ctf_engine_globals_definition;

/* ---------- public code */

unsigned long c_simulation_ctf_engine_globals_definition::initial_update_mask()
{
	return MASK(_simulation_ctf_update_flag_swap_timer_bit);
}

void c_simulation_ctf_engine_globals_definition::update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long required_bits = global_update_minimum_required_bits(update_data) + (k_simulation_ctf_update_flag_count - k_simulation_game_engine_update_flag_count);

	if (TEST_BIT(update_mask, _simulation_ctf_update_defensive_team_bit))
	{
		long defensive_team_bits = 15;
		required_bits = MIN(defensive_team_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_flag_swap_timer_bit))
	{
		long flag_swap_timer_bits = 27;
		required_bits = MIN(flag_swap_timer_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_flag_reset_timers_bit))
	{
		long flag_reset_timers_bits = 83;
		required_bits = MIN(flag_reset_timers_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_flag_arming_timers_bit))
	{
		long flag_arming_timers_bits = 92;
		required_bits = MIN(flag_arming_timers_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_flag_weapon_flags_bit))
	{
		long flag_weapon_flags_bits = 47;
		required_bits = MIN(flag_weapon_flags_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_player_that_placed_bombs_bit))
	{
		long player_that_placed_bombs_bits = 56;
		required_bits = MIN(player_that_placed_bombs_bits, required_bits);
	}

	*minimum_required_bits = required_bits;
}

void c_simulation_ctf_engine_globals_definition::write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char global_update_description[1024];

	match_assert(THIS_FILE, 165, buffer);

	global_update_write_description_to_string(update_data, sizeof(global_update_description), global_update_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "ctf update: %s relevance=%5.3f: period=%d", global_update_description, relevance, update_period);
}

bool c_simulation_ctf_engine_globals_definition::entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	s_ctf_engine_state_data const *ctf_state_data = (s_ctf_engine_state_data const *)state_data;
	bool wrote_update = false;

	match_assert(THIS_FILE, 192, state_data_size==sizeof(struct s_ctf_engine_state_data));
	match_assert(THIS_FILE, 193, state_data);

	packet->push_structure("ctf-game-state", NONE, 0);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	long global_update_must_leave_space_bits = must_leave_space_bits + (k_simulation_ctf_update_flag_count - k_simulation_game_engine_update_flag_count);
	if (global_update_encode(global_update_mask, update_mask_written, &ctf_state_data->global_state, packet, global_update_must_leave_space_bits))
	{
		c_entity_update_encode_helper update;
		long first_update_flag = k_simulation_game_engine_update_flag_count;
		long update_flag_count = k_simulation_ctf_update_flag_count - first_update_flag;
		unsigned long ctf_update_mask = (MASK(update_flag_count) << first_update_flag) & update_mask;

		if (update.make_room_for_update(packet, must_leave_space_bits, first_update_flag, update_flag_count, ctf_update_mask))
		{
			if (update.write_component_header(_simulation_ctf_update_defensive_team_bit, "defensive-team-exists"))
			{
				packet->write_integer("defensive-team", ctf_state_data->defensive_team_index + 1, 4);
			}
			update.finish_component();

			if (update.write_component_header(_simulation_ctf_update_flag_swap_timer_bit, "flag-swap-timer"))
			{
				packet->write_integer("flag-swap-timer", ctf_state_data->flag_swap_timer, 16);
			}
			update.finish_component();

			if (update.write_component_header(_simulation_ctf_update_flag_reset_timers_bit, "flag-reset-timers"))
			{
				for (long flag_identifier = 0; flag_identifier < k_multiplayer_team_designator_count; flag_identifier++)
				{
					packet->write_bool("flag-reset-timer-exists", ctf_state_data->flag_reset_timers[flag_identifier] != NONE);
					if (ctf_state_data->flag_reset_timers[flag_identifier] != NONE)
					{
						packet->write_integer("flag-reset-timer", ctf_state_data->flag_reset_timers[flag_identifier], 8);
					}
				}
			}
			update.finish_component();

			if (update.write_component_header(_simulation_ctf_update_flag_arming_timers_bit, "flag-arming-timers"))
			{
				for (long flag_identifier = 0; flag_identifier < k_multiplayer_team_designator_count; flag_identifier++)
				{
					packet->write_bool("flag-arming-timer-exists", ctf_state_data->flag_arming_timers[flag_identifier] != NONE);
					if (ctf_state_data->flag_arming_timers[flag_identifier] != NONE)
					{
						packet->write_integer("flag-arming-timer", ctf_state_data->flag_arming_timers[flag_identifier], 9);
					}
				}
			}
			update.finish_component();

			if (update.write_component_header(_simulation_ctf_update_flag_weapon_flags_bit, "flag-weapon-flags"))
			{
				for (long flag_identifier = 0; flag_identifier < k_multiplayer_team_designator_count; flag_identifier++)
				{
					packet->write_bool("flag-weapon-flag-exists", ctf_state_data->flag_weapon_flags[flag_identifier] != 0);
					if (ctf_state_data->flag_weapon_flags[flag_identifier] != 0)
					{
						packet->write_integer("flag-weapon-flag", ctf_state_data->flag_weapon_flags[flag_identifier], 4);
					}
				}
			}
			update.finish_component();

			if (update.write_component_header(_simulation_ctf_update_player_that_placed_bombs_bit, "player-that-placed-bombs"))
			{
				for (long bomb_index = 0; bomb_index < k_multiplayer_team_designator_count; bomb_index++)
				{
					packet->write_integer("player-that-placed-bomb", ctf_state_data->absolute_player_that_placed_bomb[bomb_index] + 1, 5);
				}
			}
			update.finish_component();

			update.finish_update(update_mask_written);
			wrote_update = true;
		}
	}

	packet->pop_structure("ctf-game-state", NONE);

	return wrote_update;
}

bool c_simulation_ctf_engine_globals_definition::entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet)
{
	s_ctf_engine_state_data *ctf_state_data = (s_ctf_engine_state_data *)state_data;
	unsigned long update_mask_read = 0;
	bool success = true;

	match_assert(THIS_FILE, 318, update_mask);
	match_assert(THIS_FILE, 319, state_data_size==sizeof(struct s_ctf_engine_state_data));
	match_assert(THIS_FILE, 320, state_data);

	packet->push_structure("ctf-game-state", NONE, 0);

	bool global_decode_success = global_update_decode(&update_mask_read, &ctf_state_data->global_state, packet);
	success = success && global_decode_success;

	if (packet->read_bool("defensive-team-exists"))
	{
		ctf_state_data->defensive_team_index = packet->read_integer("defensive-team", 4) - 1;
		if (ctf_state_data->defensive_team_index != NONE)
		{
			success = success && ctf_state_data->defensive_team_index >= 0 && ctf_state_data->defensive_team_index < k_multiplayer_team_count;
		}
		SET_FLAG(update_mask_read, _simulation_ctf_update_defensive_team_bit, true);
	}

	if (packet->read_bool("flag-swap-timer"))
	{
		ctf_state_data->flag_swap_timer = packet->read_integer("flag-swap-timer", 16);
		success = success && ctf_state_data->flag_swap_timer >= 0;
		SET_FLAG(update_mask_read, _simulation_ctf_update_flag_swap_timer_bit, true);
	}

	if (packet->read_bool("flag-reset-timers"))
	{
		for (long flag_identifier = 0; flag_identifier < k_multiplayer_team_designator_count; flag_identifier++)
		{
			if (packet->read_bool("flag-reset-timer-exists"))
			{
				ctf_state_data->flag_reset_timers[flag_identifier] = (short)packet->read_integer("flag-reset-timer", 8);
			}
			else
			{
				ctf_state_data->flag_reset_timers[flag_identifier] = NONE;
			}
		}
		SET_FLAG(update_mask_read, _simulation_ctf_update_flag_reset_timers_bit, true);
	}

	if (packet->read_bool("flag-arming-timers"))
	{
		for (long flag_identifier = 0; flag_identifier < k_multiplayer_team_designator_count; flag_identifier++)
		{
			if (packet->read_bool("flag-arming-timer-exists"))
			{
				ctf_state_data->flag_arming_timers[flag_identifier] = (short)packet->read_integer("flag-arming-timer", 9);
			}
			else
			{
				ctf_state_data->flag_arming_timers[flag_identifier] = NONE;
			}
		}
		SET_FLAG(update_mask_read, _simulation_ctf_update_flag_arming_timers_bit, true);
	}

	if (packet->read_bool("flag-weapon-flags"))
	{
		for (long flag_identifier = 0; flag_identifier < k_multiplayer_team_designator_count; flag_identifier++)
		{
			if (packet->read_bool("flag-weapon-flag-exists"))
			{
				ctf_state_data->flag_weapon_flags[flag_identifier] = (byte)packet->read_integer("flag-weapon-flag", 4);
			}
			else
			{
				ctf_state_data->flag_weapon_flags[flag_identifier] = 0;
			}
		}
		SET_FLAG(update_mask_read, _simulation_ctf_update_flag_weapon_flags_bit, true);
	}

	if (packet->read_bool("player-that-placed-bombs"))
	{
		for (long bomb_index = 0; bomb_index < k_multiplayer_team_designator_count; bomb_index++)
		{
			long player_index = packet->read_integer("player-that-placed-bomb", 5) - 1;
			ctf_state_data->absolute_player_that_placed_bomb[bomb_index] = player_index;
		}
		SET_FLAG(update_mask_read, _simulation_ctf_update_player_that_placed_bombs_bit, true);
	}

	packet->pop_structure("ctf-game-state", NONE);

	success = success && update_mask_read != 0;
	*update_mask = update_mask_read;

	return success;
}

bool c_simulation_ctf_engine_globals_definition::entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size)
{
	s_ctf_engine_state_data *ctf_state_data_a = (s_ctf_engine_state_data *)state_data_a;
	s_ctf_engine_state_data *ctf_state_data_b = (s_ctf_engine_state_data *)state_data_b;
	bool result = global_state_compare(&ctf_state_data_a->global_state, &ctf_state_data_b->global_state);

	return result;
}
