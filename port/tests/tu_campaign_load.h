#pragma once

/* ---------- campaign services */

/* A loaded solo map with one BSP. The real TU worker, options checks and
   restore caller run between these observations of the game callbacks. */
scenario *global_scenario;
static long campaign_profile = NONE;
static e_map_id last_campaign_level = _map_id_none;
static bool resume_campaign;
static long restore_order;

bool game_in_progress(void) { return global_scenario != NULL; }
bool game_in_editor(void) { return false; }
game_options const *game_options_get(void) { return &game_state_globals.header->options; }
void user_interface_set_last_campaign_level(e_map_id map_id) { last_campaign_level = map_id; }

bool user_interface_get_reload_from_persistent_storage(void)
{
	CHECK(last_campaign_level == _map_id_first && !game_options_get()->campaign_is_cooperative);
	return resume_campaign;
}

long user_interface_get_solo_campaign_player_profile_index(void)
{
	CHECK(resume_campaign);
	return campaign_profile;
}

bool main_game_change_immediate(game_options const *) { abort(); }
void main_menu_launch(void) { abort(); }
short global_structure_bsp_index_get(void) { return 0; }
short game_get_active_structure_bsp_index(void) { return 0; }

void network_life_cycle_end(void)
{
	CHECK(!restore_order);
	restore_order++;
}

bool scenario_switch_structure_bsp(short index)
{
	CHECK(restore_order == 1 && index == 0);
	restore_order++;
	return true;
}

void game_state_call_before_load_procs(long flags)
{
	CHECK(restore_order == 2 && flags == (FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit)));
	CHECK(game_state_globals.header->unused == 1);
	CHECK(((byte *)game_state_globals.base_address)[sizeof(game_state_header)] == 0);
	restore_order++;
}

void game_state_call_after_load_procs(long flags)
{
	CHECK(restore_order == 3 && flags == (FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit)));
	CHECK(game_state_globals.header->unused == 0);
	CHECK(((byte *)game_state_globals.base_address)[sizeof(game_state_header)] == 0x42);
	restore_order++;
}

void game_state_call_before_save_procs(long flags)
{
	CHECK(!flags && restore_order == 4 && !game_state_globals.loaded_from_persistent_storage);
	restore_order++;
}

long game_time_get(void) { return 120; }

void game_state_call_after_save_procs(long flags)
{
	CHECK(!flags && restore_order == 5 && game_state_globals.saved_game_valid);
	restore_order++;
}

void main_time_reset(void)
{
	CHECK(restore_order == 6);
	restore_order++;
}

#include "tu_campaign_load.inc"

static void check_campaign_body(byte const *snapshot, byte expected)
{
	for (long i = sizeof(game_state_header); i < k_game_state_file_size; i++)
		CHECK(snapshot[i] == expected);
}

static void check_campaign_resume(long index, bool save)
{
	static scenario map = {};
	map.structure_bsp_references.count = 1;
	global_scenario = &map;
	campaign_profile = index;
	game_state_header *header = game_state_globals.header;
	byte *snapshot = (byte *)game_state_globals.base_address;
	SDL_memset(snapshot, 0, k_game_state_file_size);
	header->base_address = snapshot;
	header->allocation_size_checksum = game_state_globals.allocation_size_checksum = 123;
	header->cache_file_checksum = 456;
	csstrnzcpy(header->build_number, BUILD_STRING, sizeof(header->build_number));
	csstrnzcpy(header->map_name, "levels\\test", sizeof(header->map_name));
	game_options &options = header->options;
	csstrnzcpy(options.scenario_path, header->map_name, sizeof(options.scenario_path));
	options.game_mode = _game_mode_campaign;
	options.game_simulation = _game_simulation_local;
	options.game_tick_rate = 30;
	options.map_id = _map_id_first;
	options.campaign_difficulty = _campaign_difficulty_level_hard;
	options.machines.local_machine_exists = true;
	options.machines.machine_valid_mask = 1;
	options.players[0].valid = true;
	options.players[0].player_identifier.identifier[0] = 1;
	CHECK(game_options_verify(&options));

	if (save)
	{
		SDL_memset(snapshot + sizeof(*header), 0x42, k_game_state_file_size - sizeof(*header));
		CHECK(game_state_write_to_persistent_storage_blocking(index, snapshot, sizeof(*header), k_game_state_file_size));
		CHECK(retries == 3);
	}
	else
	{
		alignas(game_state_header) byte stored[k_maximum_game_state_header_size] = {};
		s_saved_game_io_completion read = {};
		CHECK(game_state_read_persistent_storage_header_nonblocking(index, stored, &read));
		async_yield_until_done(&read.done, false);
		e_map_id id;
		e_campaign_difficulty_level difficulty;
		CHECK(read.success && game_state_query_persistent_storage_header(stored, &id, &difficulty));
		CHECK(id == options.map_id && difficulty == options.campaign_difficulty);
		CHECK(!SDL_memcmp(stored, header, sizeof(*header)));
		retries = 0;

		main_game_campaign_loaded(&options);
		CHECK(last_campaign_level == id && !restore_order && !retries);
		resume_campaign = true;
		options.campaign_is_cooperative = true;
		main_game_campaign_loaded(&options);
		CHECK(!restore_order && !retries);
		options.campaign_is_cooperative = false;

		/* Distinguish the live header without changing TU compatibility checks. */
		header->unused = 1;
		options.campaign_difficulty = _campaign_difficulty_level_normal;
		expected_storage_error = "invalid header for persistent gamestate!";
		main_game_campaign_loaded(&options);
		CHECK(!expected_storage_error && !restore_order && !game_state_globals.loaded_from_persistent_storage);
		CHECK(retries == 2 && options.campaign_difficulty == _campaign_difficulty_level_normal);
		retries = 0;
		check_campaign_body(snapshot, 0);
		CHECK(header->unused == 1);
		options.campaign_difficulty = difficulty;
		main_game_campaign_loaded(&options);
		CHECK(restore_order == 7 && game_state_globals.loaded_from_persistent_storage);
		CHECK(game_state_globals.game_time_at_last_save == 120 && game_state_globals.current_saved_game_index == 1);
		CHECK(!game_state_file_is_valid(0) && game_state_file_is_valid(1));
		CHECK(!SDL_memcmp(stored, header, sizeof(*header)));
		check_campaign_body(snapshot, 0x42);
		SDL_memset(snapshot, 0, k_game_state_file_size);
		CHECK(game_state_read_from_file(1));
		CHECK(!SDL_memcmp(stored, header, sizeof(*header)));
		check_campaign_body(snapshot, 0x42);
	}
	retries = 0;
	campaign_profile = NONE;
	last_campaign_level = _map_id_none;
	resume_campaign = false;
	restore_order = 0;
	global_scenario = NULL;
}
