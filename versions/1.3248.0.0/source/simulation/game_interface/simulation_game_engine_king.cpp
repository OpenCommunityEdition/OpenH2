#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/game_interface/simulation_game_engine_king.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_king.cpp"

/* ---------- globals */

c_simulation_king_engine_globals_definition g_simulation_king_engine_globals_definition;

/* ---------- public code */

void c_simulation_king_engine_globals_definition::update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long required_bits = global_update_minimum_required_bits(update_data) + (k_simulation_king_update_flag_count - k_simulation_game_engine_update_flag_count);

	if (TEST_BIT(update_mask, _simulation_king_update_hill_index_bit))
	{
		long hill_id_bits = 11;
		required_bits = MIN(hill_id_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_king_update_players_in_hill_bit))
	{
		long players_in_hill_bits = 23;
		required_bits = MIN(players_in_hill_bits, required_bits);
	}

	*minimum_required_bits = required_bits;
}

void c_simulation_king_engine_globals_definition::write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char global_update_description[1024];

	match_assert(THIS_FILE, 135, buffer);

	global_update_write_description_to_string(update_data, sizeof(global_update_description), global_update_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "king update: %s relevance=%5.3f: period=%d", global_update_description, relevance, update_period);
}

bool c_simulation_king_engine_globals_definition::entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	s_king_engine_state_data const *king_state_data = (s_king_engine_state_data const *)state_data;
	bool wrote_update = false;

	match_assert(THIS_FILE, 163, state_data_size==sizeof(struct s_king_engine_state_data));
	match_assert(THIS_FILE, 164, state_data);

	packet->push_structure("king-game-state", NONE, 0);

	unsigned long global_update_mask = update_mask & (FLAG(k_simulation_game_engine_update_flag_count) - 1);
	long global_update_must_leave_space_bits = must_leave_space_bits + (k_simulation_king_update_flag_count - k_simulation_game_engine_update_flag_count);
	if (global_update_encode(global_update_mask, update_mask_written, &king_state_data->global_state, packet, global_update_must_leave_space_bits))
	{
		c_entity_update_encode_helper update;
		long first_update_flag = k_simulation_game_engine_update_flag_count;
		long update_flag_count = k_simulation_king_update_flag_count - first_update_flag;
		unsigned long king_update_mask = ((FLAG(update_flag_count) - 1) << first_update_flag) & update_mask;

		if (update.make_room_for_update(packet, must_leave_space_bits, first_update_flag, update_flag_count, king_update_mask))
		{
			if (update.write_component_header(_simulation_king_update_hill_index_bit, "hill-id-exists"))
			{
				packet->write_integer("hill-id", king_state_data->hill_index + 1, 4);
			}
			update.finish_component();

			if (update.write_component_header(_simulation_king_update_players_in_hill_bit, "players-in-hill-exists"))
			{
				packet->write_integer("players-in-hill", king_state_data->players_in_hill, 16);
			}
			update.finish_component();

			update.finish_update(update_mask_written);
			wrote_update = true;
		}
	}

	packet->pop_structure("king-game-state", NONE);

	return wrote_update;
}

bool c_simulation_king_engine_globals_definition::entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet)
{
	s_king_engine_state_data *king_state_data = (s_king_engine_state_data *)state_data;
	unsigned long update_mask_read = 0;
	bool success = true;

	match_assert(THIS_FILE, 220, update_mask);
	match_assert(THIS_FILE, 221, state_data_size==sizeof(struct s_king_engine_state_data));
	match_assert(THIS_FILE, 222, state_data);

	packet->push_structure("king-game-state", NONE, 0);

	bool global_decode_success = global_update_decode(&update_mask_read, &king_state_data->global_state, packet);
	success = success && global_decode_success;

	if (packet->read_bool("hill-id-exists"))
	{
		king_state_data->hill_index = (short)(packet->read_integer("hill-id", 4) - 1);
		SET_BIT(update_mask_read, _simulation_king_update_hill_index_bit, true);
	}

	if (packet->read_bool("players-in-hill-exists"))
	{
		king_state_data->players_in_hill = (word)packet->read_integer("players-in-hill", 16);
		SET_BIT(update_mask_read, _simulation_king_update_players_in_hill_bit, true);
	}

	packet->pop_structure("king-game-state", NONE);

	success = success && update_mask_read != 0;
	*update_mask = update_mask_read;

	return success;
}

unsigned long c_simulation_king_engine_globals_definition::initial_update_mask()
{
	return FLAG(k_simulation_king_update_flag_count) - 1;
}

bool c_simulation_king_engine_globals_definition::entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size)
{
	s_king_engine_state_data *king_state_data_a = (s_king_engine_state_data *)state_data_a;
	s_king_engine_state_data *king_state_data_b = (s_king_engine_state_data *)state_data_b;
	bool result = global_state_compare(&king_state_data_a->global_state, &king_state_data_b->global_state);

	return result;
}
