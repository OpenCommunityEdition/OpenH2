#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/game_interface/simulation_game_engine_territories.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_territories.cpp"

/* ---------- globals */

c_simulation_territories_engine_globals_definition g_simulation_territories_engine_globals_definition;

/* ---------- public code */

void c_simulation_territories_engine_globals_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long required_bits = global_update_minimum_required_bits(update_data) + (k_simulation_territories_update_flag_count - k_simulation_game_engine_update_flag_count);
	long player_index;

	if (TEST_BIT(update_mask, _simulation_territories_update_controller_indices_bit))
	{
		long controller_indices_bits = 62;
		required_bits = MIN(controller_indices_bits, required_bits);
	}

	for (player_index = 0; player_index < k_maximum_territory_players; player_index++)
	{
		if (TEST_BIT(update_mask, _simulation_territories_update_first_player_bit + player_index))
		{
			long player_bits = 32;
			required_bits = MIN(player_bits, required_bits);
		}
	}

	*minimum_required_bits = required_bits;
}

void c_simulation_territories_engine_globals_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char global_update_description[1024];

	match_assert(THIS_FILE, 139, buffer);

	global_update_write_description_to_string(update_data, sizeof(global_update_description), global_update_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "territories update: %s relevance=%5.3f: period=%d", global_update_description, relevance, update_period);
}

bool c_simulation_territories_engine_globals_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_territories_engine_state_data const *territories_state_data = (s_territories_engine_state_data const *)state_data;
	bool wrote_update = false;

	match_assert(THIS_FILE, 167, state_data_size==sizeof(struct s_territories_engine_state_data));
	match_assert(THIS_FILE, 168, state_data);

	packet->push_structure("territories-game-state", NONE, 0);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	long global_update_must_leave_space_bits = must_leave_space_bits + (k_simulation_territories_update_flag_count - k_simulation_game_engine_update_flag_count);
	if (global_update_encode(global_update_mask, update_mask_written, &territories_state_data->global_state, packet, global_update_must_leave_space_bits))
	{
		c_entity_update_encode_helper update;
		long first_update_flag = k_simulation_game_engine_update_flag_count;
		long update_flag_count = k_simulation_territories_update_flag_count - first_update_flag;
		unsigned long territories_update_mask = (MASK(update_flag_count) << first_update_flag) & update_mask;

		if (update.make_room_for_update(packet, must_leave_space_bits, first_update_flag, update_flag_count, territories_update_mask))
		{
			long player_index;

			if (update.write_component_header(_simulation_territories_update_controller_indices_bit, "territory-controller-indices-exist"))
			{
				for (long territory_index = 0; territory_index < k_maximum_territories_flags; territory_index++)
				{
					packet->write_integer("player-index", territories_state_data->territory_controller_player_indices[territory_index] + 1, 5);
				}
			}
			update.finish_component();

			for (player_index = 0; player_index < k_maximum_territory_players; player_index++)
			{
				if (update.write_component_header(_simulation_territories_update_first_player_bit + player_index, "territory-player-exist"))
				{
					packet->write_integer("territory-index", territories_state_data->player_territory_indices[player_index] + 1, 4);
					packet->write_integer("fraction", territories_state_data->player_territory_fractions[player_index], 6);
				}
				update.finish_component();
			}

			update.finish_update(update_mask_written);
			wrote_update = true;
		}
	}

	packet->pop_structure("territories-game-state", NONE);

	return wrote_update;
}

bool c_simulation_territories_engine_globals_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet)
{
	s_territories_engine_state_data *territories_state_data = (s_territories_engine_state_data *)state_data;
	unsigned long update_mask_read = 0;
	bool success = true;
	long player_index;

	match_assert(THIS_FILE, 235, update_mask);
	match_assert(THIS_FILE, 236, state_data_size==sizeof(struct s_territories_engine_state_data));
	match_assert(THIS_FILE, 237, state_data);

	packet->push_structure("territories-game-state", NONE, 0);

	bool global_decode_success = global_update_decode(&update_mask_read, &territories_state_data->global_state, packet);
	success = success && global_decode_success;

	if (packet->read_bool("territory-controller-indices-exist"))
	{
		for (long territory_index = 0; territory_index < k_maximum_territories_flags; territory_index++)
		{
			long controller_player_index = packet->read_integer("player-index", 5) - 1;
			territories_state_data->territory_controller_player_indices[territory_index] = controller_player_index;
		}
		SET_BIT(update_mask_read, _simulation_territories_update_controller_indices_bit, true);
	}

	for (player_index = 0; player_index < k_maximum_territory_players; player_index++)
	{
		bool player_exists = packet->read_bool("territory-player-exist");
		if (player_exists)
		{
			territories_state_data->player_territory_indices[player_index] = (char)(packet->read_integer("territory-index", 4) - 1);
			territories_state_data->player_territory_fractions[player_index] = (byte)packet->read_integer("fraction", 6);
			SET_BIT(update_mask_read, _simulation_territories_update_first_player_bit + player_index, true);
		}
	}

	packet->pop_structure("territories-game-state", NONE);

	success = success && update_mask_read != 0;
	*update_mask = update_mask_read;

	return success;
}

unsigned long c_simulation_territories_engine_globals_definition::initial_update_mask()
{
	return MASK(k_simulation_territories_update_flag_count);
}

bool c_simulation_territories_engine_globals_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_territories_engine_state_data *territories_state_data_a = (s_territories_engine_state_data *)state_data_a;
	s_territories_engine_state_data *territories_state_data_b = (s_territories_engine_state_data *)state_data_b;

	bool result = global_state_compare(&territories_state_data_a->global_state, &territories_state_data_b->global_state);
	return result;
}
