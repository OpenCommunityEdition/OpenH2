#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/game_interface/simulation_game_engine_juggernaut.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_juggernaut.cpp"

/* ---------- globals */

c_simulation_juggernaut_engine_globals_definition g_simulation_juggernaut_engine_globals_definition;

/* ---------- public code */

void c_simulation_juggernaut_engine_globals_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long required_bits = global_update_minimum_required_bits(update_data) + (k_simulation_juggernaut_update_flag_count - k_simulation_game_engine_update_flag_count);

	if (TEST_BIT(update_mask, _simulation_juggernaut_update_juggernaut_bit))
	{
		long bitvector_bits = 22;
		required_bits = MIN(bitvector_bits, required_bits);
	}

	*minimum_required_bits = required_bits;
}

void c_simulation_juggernaut_engine_globals_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char global_update_description[1024];

	match_assert(THIS_FILE, 128, buffer);

	global_update_write_description_to_string(update_data, sizeof(global_update_description), global_update_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "juggernaut update: %s relevance=%5.3f: period=%d", global_update_description, relevance, update_period);
}

bool c_simulation_juggernaut_engine_globals_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_juggernaut_engine_state_data const *juggernaut_state_data = (s_juggernaut_engine_state_data const *)state_data;
	bool wrote_update = false;

	match_assert(THIS_FILE, 156, state_data_size==sizeof(struct s_juggernaut_engine_state_data));
	match_assert(THIS_FILE, 157, state_data);

	packet->push_structure("juggernaut-game-state", NONE, 0);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	long global_update_must_leave_space_bits = must_leave_space_bits + (k_simulation_juggernaut_update_flag_count - k_simulation_game_engine_update_flag_count);
	if (global_update_encode(global_update_mask, update_mask_written, &juggernaut_state_data->global_state, packet, global_update_must_leave_space_bits))
	{
		c_entity_update_encode_helper update;
		long first_update_flag = k_simulation_game_engine_update_flag_count;
		long update_flag_count = k_simulation_juggernaut_update_flag_count - first_update_flag;
		unsigned long juggernaut_update_mask = (MASK(update_flag_count) << first_update_flag) & update_mask;

		if (update.make_room_for_update(packet, must_leave_space_bits, first_update_flag, update_flag_count, juggernaut_update_mask))
		{
			if (update.write_component_header(_simulation_juggernaut_update_juggernaut_bit, "juggernaut-bitvector-exists"))
			{
				packet->write_integer("juggernaut-bitvector", juggernaut_state_data->juggernaut_bitvector, 16);
			}
			update.finish_component();
			update.finish_update(update_mask_written);
			wrote_update = true;
		}
	}

	packet->pop_structure("juggernaut-game-state", NONE);

	return wrote_update;
}

bool c_simulation_juggernaut_engine_globals_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet)
{
	s_juggernaut_engine_state_data *juggernaut_state_data = (s_juggernaut_engine_state_data *)state_data;
	unsigned long update_mask_read = 0;
	bool success = true;

	match_assert(THIS_FILE, 206, update_mask);
	match_assert(THIS_FILE, 207, state_data_size==sizeof(struct s_juggernaut_engine_state_data));
	match_assert(THIS_FILE, 208, state_data);

	packet->push_structure("juggernaut-game-state", NONE, 0);

	bool global_decode_success = global_update_decode(&update_mask_read, &juggernaut_state_data->global_state, packet);
	success = success && global_decode_success;

	if (packet->read_bool("juggernaut-bitvector-exists"))
	{
		juggernaut_state_data->juggernaut_bitvector = (word)packet->read_integer("juggernaut-bitvector", 16);
		SET_BIT(update_mask_read, _simulation_juggernaut_update_juggernaut_bit, true);
	}

	packet->pop_structure("juggernaut-game-state", NONE);

	success = success && update_mask_read != 0;
	*update_mask = update_mask_read;

	return success;
}

unsigned long c_simulation_juggernaut_engine_globals_definition::initial_update_mask()
{
	return MASK(k_simulation_juggernaut_update_flag_count);
}

bool c_simulation_juggernaut_engine_globals_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_juggernaut_engine_state_data *juggernaut_state_data_a = (s_juggernaut_engine_state_data *)state_data_a;
	s_juggernaut_engine_state_data *juggernaut_state_data_b = (s_juggernaut_engine_state_data *)state_data_b;

	bool result = global_state_compare(&juggernaut_state_data_a->global_state, &juggernaut_state_data_b->global_state);
	return result;
}
