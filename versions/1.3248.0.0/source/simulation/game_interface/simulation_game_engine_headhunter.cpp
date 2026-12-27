#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/game_interface/simulation_game_engine_headhunter.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_headhunter.cpp"

/* ---------- globals */

c_simulation_headhunter_engine_globals_definition g_simulation_headhunter_engine_globals_definition;

/* ---------- public code */

void c_simulation_headhunter_engine_globals_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 61, minimum_required_bits);

	*minimum_required_bits = global_update_minimum_required_bits(update_data);
}

void c_simulation_headhunter_engine_globals_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	char global_update_description[1024];
	real relevance = 0.0f;
	long update_period = 0;

	match_assert(THIS_FILE, 91, buffer);

	global_update_write_description_to_string(update_data, sizeof(global_update_description), global_update_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "headhunter update: %s relevance=%5.3f: period=%d", global_update_description, relevance, update_period);
}

bool c_simulation_headhunter_engine_globals_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet)
{
	s_headhunter_engine_state_data *headhunter_state_data = (s_headhunter_engine_state_data *)state_data;
	unsigned long update_mask_read = 0;
	bool success = true;

	match_assert(THIS_FILE, 144, update_mask);
	match_assert(THIS_FILE, 145, state_data_size==sizeof(struct s_headhunter_engine_state_data));
	match_assert(THIS_FILE, 146, state_data);

	packet->push_structure("headhunter-game-state", NONE, 0);
	success = global_update_decode(&update_mask_read, &headhunter_state_data->global_state, packet);
	packet->pop_structure("headhunter-game-state", NONE);

	success = success && update_mask_read != 0;
	*update_mask = update_mask_read;

	return success;
}

unsigned long c_simulation_headhunter_engine_globals_definition::initial_update_mask()
{
	return MASK(k_simulation_headhunter_update_flag_count);
}

bool c_simulation_headhunter_engine_globals_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	s_headhunter_engine_state_data *headhunter_state_data_a = (s_headhunter_engine_state_data *)state_data_a;
	s_headhunter_engine_state_data *headhunter_state_data_b = (s_headhunter_engine_state_data *)state_data_b;
	bool result = global_state_compare(&headhunter_state_data_a->global_state, &headhunter_state_data_b->global_state);

	return result;
}

bool c_simulation_headhunter_engine_globals_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_headhunter_engine_state_data const *headhunter_state_data = (s_headhunter_engine_state_data const *)state_data;
	bool wrote_update = false;

	match_assert(THIS_FILE, 117, state_data_size==sizeof(struct s_headhunter_engine_state_data));
	match_assert(THIS_FILE, 118, state_data);

	packet->push_structure("headhunter-game-state", NONE, 0);
	wrote_update = global_update_encode(update_mask, update_mask_written, &headhunter_state_data->global_state, packet, must_leave_space_bits);
	packet->pop_structure("headhunter-game-state", NONE);

	return wrote_update;
}
