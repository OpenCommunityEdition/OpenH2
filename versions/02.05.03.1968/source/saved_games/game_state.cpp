/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/players.h"
#include "main/console.h"
#include "main/main.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "tag_files/files.h"
#include "networking/tools/network_debug_dump.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "units/units.h"

#ifdef _XBOX
#include "saved_games/game_state_xbox.h"
#else
#include "saved_games/game_state_pc.h"
#endif

#include <stdio.h>

/* ---------- constants */

/* cores are only sent to the debug server from an Xbox */
#if defined(DEBUG) && defined(_XBOX)
#define GAME_STATE_DEBUG_SERVER
#endif

#define THIS_FILE "\\prophets\\source\\saved_games\\game_state.cpp"

enum
{
	k_game_state_backup_recent_interval = 30,
	k_game_state_backup_old_interval = 900,
	k_game_state_upload_to_debug_server_interval = 5400
};

enum _game_state_test_option
{
	GAME_STATE_TEST_OPTION_DEFAULT = 0,
	GAME_STATE_TEST_OPTION_REPRO,
	GAME_STATE_TEST_OPTION_STRESS,
	k_game_state_test_option_count
};

#ifdef _XBOX
#define CORE_DIRECTORY "d:\\core\\"
#else
#define CORE_DIRECTORY "core\\"
#endif

#define CRASH_CORE_RECENT_NAME "crash_core_recent"
#define CRASH_CORE_OLD_NAME "crash_core_old"

/* ---------- types */

struct game_state_header
{
	unsigned long allocation_size_checksum;
	char map_name[256];
	char build_number[32];
	unsigned long cache_file_checksum;
	game_options options;
	byte unused[64];
	unsigned long checksum;
};

struct s_game_state_globals
{
	bool initialized;
	bool locked;
	bool saved_game_valid;
	void *base_address;
	long cpu_allocation_size;
	long gpu_allocation_size;
	unsigned long allocation_size_checksum;
	long revert_time;
	game_state_header *header;
#ifdef GAME_STATE_DEBUG_SERVER
	void *game_state_backup_address;
	long last_recent_backup_time;
	long last_old_backup_time;
	bool upload_game_state_to_debug_server_periodic;
	bool currently_uploading_periodic_game_state_to_debug_server;
	long last_upload_to_debug_server_time;
	long periodic_debug_server_upload_count;
	bool currently_uploading_immediate_game_state_to_debug_server;
	bool upload_game_state_to_debug_server_immediatly;
	bool upload_game_state_recent_backup_complete;
	bool upload_game_state_old_backup_complete;
	_game_state_test_option game_state_test_option;
#endif
};

/* ---------- prototypes */

#ifdef GAME_STATE_DEBUG_SERVER
static void game_state_upload_to_debug_server_immediate_completion_callback(void *user_data);
static void game_state_upload_to_debug_server_completion_callback(void *user_data);
static void game_state_recent_backup_upload_completion_callback(void *user_data);
static void game_state_old_backup_upload_completion_callback(void *user_data);
static void set_game_state_backup_completion_flags(bool complete);
#endif
static byte game_state_header_valid(game_state_header const *current_header, game_state_header *file_header);
static bool game_state_write_core(char const *name, void *buffer, unsigned long buffer_size);
static void game_state_get_core_file_reference(char const *core_name, file_reference *file);
static bool game_state_read_core(char const *name, void *buffer, unsigned long buffer_size);

/* ---------- globals */

bool recover_saved_games_hack;
#ifdef GAME_STATE_DEBUG_SERVER
char const *k_game_state_test_option_description[k_game_state_test_option_count] = { "default", "repro", "stress" };
#endif

static s_game_state_globals game_state_globals;

/* ---------- code */

#ifdef TAG_BUILD
/* the Windows programs load tag files and no cache file */
inline unsigned long cache_files_get_checksum(void)
{
	return NONE;
}
#endif

void game_state_reset_mapping(void)
{
	game_state_protect_buffer(game_state_globals.base_address, k_game_state_cpu_size, k_game_state_gpu_size);
}

void game_state_initialize(void)
{
	if (!game_state_globals.initialized)
	{
		crc_new(&game_state_globals.allocation_size_checksum);

		game_state_globals.base_address = game_state_allocate_buffer(k_game_state_cpu_size, k_game_state_gpu_size);
		game_state_create_or_open_file();

		game_state_globals.header = (game_state_header *)game_state_malloc("header", NULL, sizeof(game_state_header));
		match_assert(THIS_FILE, 191, game_state_globals.header == (game_state_header *) game_state_globals.base_address);

#ifdef GAME_STATE_DEBUG_SERVER
		game_state_globals.game_state_backup_address = match_malloc(THIS_FILE, 194, 2 * k_game_state_file_size);
		match_assert(THIS_FILE, 195, game_state_globals.game_state_backup_address);

		game_state_globals.last_recent_backup_time = 0;
		game_state_globals.last_old_backup_time = 0;
		game_state_globals.last_upload_to_debug_server_time = 0;
		game_state_globals.periodic_debug_server_upload_count = 0;
		game_state_globals.upload_game_state_to_debug_server_periodic = false;
		game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
		game_state_globals.currently_uploading_immediate_game_state_to_debug_server = false;
		game_state_globals.upload_game_state_to_debug_server_immediatly = false;
		game_state_globals.upload_game_state_recent_backup_complete = false;
		game_state_globals.upload_game_state_old_backup_complete = false;
		game_state_globals.game_state_test_option = GAME_STATE_TEST_OPTION_DEFAULT;
#endif

		game_state_globals.initialized = true;
	}
}

void game_state_dispose(void)
{
	if (game_state_globals.initialized)
	{
		game_state_free_buffer();
		game_state_close_file();
#ifdef GAME_STATE_DEBUG_SERVER
		match_free(THIS_FILE, 230, game_state_globals.game_state_backup_address);
#endif

		csmemset(&game_state_globals, 0, sizeof(&game_state_globals));
	}
}

void game_state_initialize_for_new_map(void)
{
	game_state_reset_mapping();

	game_state_globals.locked = true;
	game_state_globals.saved_game_valid = false;
	game_state_globals.revert_time = NONE;

	csmemset(game_state_globals.header, 0, sizeof(game_state_header));
	game_state_globals.header->allocation_size_checksum = game_state_globals.allocation_size_checksum;
	strcpy(game_state_globals.header->map_name, tag_get_name(global_scenario_index));
	strcpy(game_state_globals.header->build_number, BUILD_STRING);
	game_state_globals.header->cache_file_checksum = cache_files_get_checksum();
	csmemcpy(&game_state_globals.header->options, game_options_get(), sizeof(game_state_globals.header->options));

#ifdef GAME_STATE_DEBUG_SERVER
	game_state_globals.last_recent_backup_time = 0;
	game_state_globals.last_old_backup_time = 0;
	game_state_globals.last_upload_to_debug_server_time = 0;
#endif
}

void game_state_dispose_from_old_map(void)
{
}

void *game_state_malloc(char const *name, char const *type, long size)
{
	void *address;

	match_assert(THIS_FILE, 284, !(size&3));
	match_assert(THIS_FILE, 287, !game_state_globals.locked);
	match_assert(THIS_FILE, 290, game_state_globals.cpu_allocation_size+size<=k_game_state_cpu_size);

	address = (byte *)game_state_globals.base_address + game_state_globals.cpu_allocation_size;
	game_state_globals.cpu_allocation_size += size;
	crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));

	return address;
}

void *game_state_gpu_malloc(char const *name, char const *type, long size)
{
	void *address;

	match_assert(THIS_FILE, 313, !(size&3));
	match_assert(THIS_FILE, 316, !game_state_globals.locked);
	match_assert(THIS_FILE, 319, game_state_globals.gpu_allocation_size+size<=k_game_state_gpu_size);

	game_state_globals.gpu_allocation_size += size;
	address = (byte *)game_state_globals.base_address + k_game_state_file_size - game_state_globals.gpu_allocation_size;
	crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));

	return address;
}

s_data_array *game_state_data_new(char const *name, long maximum_count, long size)
{
	long allocation_size = data_allocation_size(maximum_count, size);
	s_data_array *data = (s_data_array *)game_state_malloc(name, "data array", allocation_size);

	data_initialize(data, name, maximum_count, size);

	return data;
}

memory_pool *game_state_memory_pool_new(char const *name, long size)
{
	long allocation_size = memory_pool_allocation_size(size);
	memory_pool *pool = (memory_pool *)game_state_malloc(name, "memory pool", allocation_size);

	memory_pool_initialize(pool, name, size);

	return pool;
}

void game_state_save(void)
{
	main_stop_time();
	game_state_call_before_save_procs();

	if (game_state_write_to_file())
	{
		game_state_globals.saved_game_valid = true;
	}
	else
	{
		game_state_globals.saved_game_valid = false;
	}

	game_state_call_after_save_procs();
	main_start_time();
}

void game_state_revert(void)
{
	if (game_state_globals.saved_game_valid || recover_saved_games_hack)
	{
		game_state_call_before_load_procs();
		game_state_read_from_file();
		game_state_call_after_load_procs();
	}
	else
	{
		main_reset_map();
	}
}

void game_state_try_and_load_from_persistent_storage(void)
{
#ifdef _XBOX
	game_state_header header;

	match_assert(THIS_FILE, 403, game_in_progress());

	if (game_state_read_header_from_persistent_storage(&header, &header.checksum, sizeof(header), k_game_state_file_size, NULL)
		&& game_state_header_valid(game_state_globals.header, &header)
		&& game_options_match(&game_state_globals.header->options, &header.options))
	{
		game_state_call_before_load_procs();
		game_state_read_from_persistent_storage(game_state_globals.base_address, k_game_state_file_size);
		game_state_call_after_load_procs();
		game_state_save();
	}
#endif
}

void game_state_save_to_persistent_storage(void)
{
#ifdef _XBOX
	if (game_is_campaign() && !game_is_cooperative())
	{
		game_state_revert();
		game_state_write_to_persistent_storage(game_state_globals.base_address, &game_state_globals.header->checksum, sizeof(game_state_header), k_game_state_file_size);
	}
#endif
}

bool game_state_test_persistent_storage(char *const map_name, short *difficulty, bool *corrupted)
{
#ifdef _XBOX
	game_state_header header;

	if (game_state_read_header_from_persistent_storage(&header, &header.checksum, sizeof(header), k_game_state_file_size, corrupted))
	{
		*difficulty = header.options.campaign_difficulty;
		strcpy(map_name, header.map_name);

		return true;
	}
	else
#endif
	{
		*difficulty = _campaign_difficulty_level_normal;
		strcpy(map_name, "");

		return false;
	}
}

void game_state_save_core(char const *name)
{
	game_state_call_before_save_procs();

	if (game_state_write_core(name, game_state_globals.base_address, k_game_state_file_size))
	{
		console_printf("saved '%s'", name);

#ifdef GAME_STATE_DEBUG_SERVER
		if (game_state_globals.upload_game_state_to_debug_server_immediatly)
		{
			if (!game_state_globals.currently_uploading_immediate_game_state_to_debug_server)
			{
				char core_path[128];
				char core_info_name[128];
				game_options options;

				if (game_state_get_game_options_from_core(name, &options))
				{
					game_state_globals.currently_uploading_immediate_game_state_to_debug_server = true;
					game_state_globals.upload_game_state_to_debug_server_immediatly = false;

					strncpy(core_path, CORE_DIRECTORY, sizeof(core_path));
					strncat(core_path, name, sizeof(core_path) - strlen(core_path));
					strncat(core_path, ".bin", sizeof(core_path) - strlen(core_path));

					strcpy(core_info_name, "core_info_user_");
					strncat(core_info_name, name, sizeof(core_info_name) - strlen(core_info_name));

					netdebug_report_string(NULL, core_info_name, NULL, NULL, options.map_name);
					netdebug_upload_file(NULL, core_path, game_state_upload_to_debug_server_immediate_completion_callback, NULL);
					console_printf("%s queued for uploading\n", core_path);
				}
				else
				{
					error(_error_silent, "Failed to get game options from core, so not uploading to debug server");
				}
			}
			else
			{
				error(_error_silent, "A core upload is already in progress!");
			}
		}
#endif
	}
	else
	{
		console_printf("error writing '%s'", name);
	}

	game_state_call_after_save_procs();
}

#ifdef GAME_STATE_DEBUG_SERVER
static void game_state_upload_to_debug_server_immediate_completion_callback(void *user_data)
{
	game_state_globals.currently_uploading_immediate_game_state_to_debug_server = false;
	console_printf("core uploaded to debug server");
}
#endif

void game_state_load_core(char const *name)
{
	game_state_header header;

	match_assert(THIS_FILE, 550, game_in_progress());

	if (game_state_read_core(name, &header, sizeof(header)) && game_state_header_valid(game_state_globals.header, &header))
	{
		game_state_call_before_load_procs();
		if (game_state_read_core(name, game_state_globals.base_address, k_game_state_file_size))
		{
			console_printf("loaded '%s'", name);
		}
		else
		{
			error(_error_immediate, "game state has been corrupted (thank you, come again)");
		}
		game_state_call_after_load_procs();

#ifdef GAME_STATE_DEBUG_SERVER
		if (game_state_globals.game_state_test_option == GAME_STATE_TEST_OPTION_STRESS)
		{
			game_save_immediate();
		}
#endif
	}
	else
	{
		error(_error_silent, "unable to load core '%s'!", name);
	}
}

bool game_state_reverted(void)
{
	return game_state_globals.revert_time == game_time_get();
}

bool game_state_get_game_options_from_core(char const *core_name, game_options *options)
{
	bool success = false;
	game_state_header header;

	match_assert(THIS_FILE, 597, core_name);
	match_assert(THIS_FILE, 598, options);

	if (game_state_read_core(core_name, &header, sizeof(header)))
	{
		csmemcpy(options, &header.options, sizeof(header.options));
		success = true;
	}

	return success;
}

void game_state_preserve(void)
{
#ifdef GAME_STATE_DEBUG_SERVER
	long current_time = game_time_get();
	bool backup_recent = current_time - game_state_globals.last_recent_backup_time >= k_game_state_backup_recent_interval;
	bool backup_old = current_time - game_state_globals.last_old_backup_time >= k_game_state_backup_old_interval;

	match_assert(THIS_FILE, 630, game_state_globals.game_state_backup_address);
	match_assert(THIS_FILE, 631, game_state_globals.base_address);

	if (backup_recent || backup_old)
	{
		game_state_call_before_save_procs();
		if (backup_recent)
		{
			csmemcpy(game_state_globals.game_state_backup_address, game_state_globals.base_address, k_game_state_file_size);
			game_state_globals.last_recent_backup_time = current_time;
		}
		if (backup_old)
		{
			void *second_slot = offset_pointer(game_state_globals.game_state_backup_address, k_game_state_file_size);

			csmemcpy(second_slot, game_state_globals.base_address, k_game_state_file_size);
			game_state_globals.last_old_backup_time = current_time;
		}
		game_state_call_after_save_procs();
	}

	if (game_state_globals.upload_game_state_to_debug_server_periodic)
	{
		if (current_time - game_state_globals.last_upload_to_debug_server_time >= k_game_state_upload_to_debug_server_interval
			|| game_state_globals.last_upload_to_debug_server_time == 0)
		{
			if (!game_state_globals.currently_uploading_periodic_game_state_to_debug_server)
			{
				c_data_iterator<player_datum> player_iterator;
				player_datum *player = NULL;
				unit_datum *unit = NULL;
				char core_path[256];
				char core_name[128];
				char core_info_name[128];
				char world_position_buffer[128];

				sprintf(core_name, "%i", game_state_globals.periodic_debug_server_upload_count);

				strcpy(core_info_name, "core_info_stress_");
				strncat(core_info_name, core_name, sizeof(core_info_name) - strlen(core_info_name));
				netdebug_report_string(NULL, core_info_name, NULL, NULL, game_state_globals.header->map_name);

				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					player = player_iterator.get_datum();
					match_assert(THIS_FILE, 692, player);
					match_assert(THIS_FILE, 693, player->unit_index != NONE);

					unit = unit_get(player->unit_index);
					match_assert(THIS_FILE, 697, unit);

					sprintf(world_position_buffer, "%f,%f,%f", unit->object.position.x, unit->object.position.y, unit->object.position.z);
					netdebug_report_string(NULL, core_info_name, NULL, NULL, world_position_buffer);
				}

				strcpy(core_path, CORE_DIRECTORY);
				strncat(core_path, core_name, sizeof(core_path) - strlen(core_path));
				strncat(core_path, ".bin", sizeof(core_path) - strlen(core_path));
				if (game_state_write_core(core_name, game_state_globals.game_state_backup_address, k_game_state_file_size))
				{
					game_state_globals.currently_uploading_periodic_game_state_to_debug_server = true;
					netdebug_upload_file(NULL, core_path, game_state_upload_to_debug_server_completion_callback, NULL);
					console_printf("Core queued to be uploaded to debug server\n");
				}
				else
				{
					console_printf("Failed to write core to disk, cannot upload to debug server\n");
				}
			}
			else
			{
				error(_error_silent, "Failed to upload a core to the debug server, as an upload is already in progress!");
			}
			game_state_globals.last_upload_to_debug_server_time = current_time;
		}
	}
#endif
}

#ifdef GAME_STATE_DEBUG_SERVER
static void game_state_upload_to_debug_server_completion_callback(void *user_data)
{
	game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
	game_state_globals.periodic_debug_server_upload_count++;
	console_printf("stress core uploaded to debug server");
}
#endif

void game_state_toggle_periodic_uploading_to_debug_server(bool upload_core)
{
#ifdef GAME_STATE_DEBUG_SERVER
	game_state_globals.upload_game_state_to_debug_server_periodic = upload_core;
	game_state_globals.last_upload_to_debug_server_time = 0;
	game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
	console_printf("Uploading cores to debug server %s\n", upload_core ? "enabled" : "disabled");
#endif
}

void game_state_set_test_options(char const *test_option)
{
#ifdef GAME_STATE_DEBUG_SERVER
	if (test_option != NULL)
	{
		unsigned long option_index = 0;

		for (option_index = 0; option_index < k_game_state_test_option_count; option_index++)
		{
			char const *option_description = k_game_state_test_option_description[option_index];

			if (option_description != NULL && strncmp(test_option, option_description, strlen(option_description)) == 0)
			{
				game_state_globals.game_state_test_option = (_game_state_test_option)option_index;
				console_printf("game state test option set to %s\n", option_description);
				break;
			}
		}
	}
#endif
}

void game_state_upload_core_name(char const *core_name)
{
#ifdef GAME_STATE_DEBUG_SERVER
	if (!game_state_globals.currently_uploading_immediate_game_state_to_debug_server)
	{
		main_save_core_name(core_name);
		game_state_globals.upload_game_state_to_debug_server_immediatly = true;
	}
	else
	{
		error(_error_silent, "Currently uploading a core, cannot queue another!");
	}
#endif
}

void game_state_upload_core(void)
{
#ifdef GAME_STATE_DEBUG_SERVER
	game_state_upload_core_name("core");
#endif
}

bool game_state_debug_server_file_uploading_enabled(void)
{
	bool upload_to_server = true;

#ifdef GAME_STATE_DEBUG_SERVER
	upload_to_server = game_state_globals.game_state_test_option != GAME_STATE_TEST_OPTION_REPRO;
#endif

	return upload_to_server;
}

#ifdef GAME_STATE_DEBUG_SERVER
bool game_state_backups_upload_to_debug_server(void)
{
	bool success = false;
	game_options options;

	if (game_state_globals.game_state_test_option != GAME_STATE_TEST_OPTION_REPRO)
	{
		if (game_state_globals.game_state_backup_address != NULL)
		{
			if (game_state_write_core(CRASH_CORE_RECENT_NAME, game_state_globals.game_state_backup_address, k_game_state_file_size)
				&& game_state_get_game_options_from_core(CRASH_CORE_RECENT_NAME, &options))
			{
				netdebug_report_string(NULL, "core_info_crash_recent", NULL, NULL, options.map_name);
				game_state_globals.upload_game_state_recent_backup_complete = false;
				netdebug_upload_file(NULL, CORE_DIRECTORY CRASH_CORE_RECENT_NAME ".bin", game_state_recent_backup_upload_completion_callback, NULL);
				success = true;
			}

			if (game_state_write_core(CRASH_CORE_OLD_NAME, (byte *)game_state_globals.game_state_backup_address + k_game_state_file_size, k_game_state_file_size)
				&& game_state_get_game_options_from_core(CRASH_CORE_OLD_NAME, &options))
			{
				netdebug_report_string(NULL, "core_info_crash_old", NULL, NULL, options.map_name);
				game_state_globals.upload_game_state_old_backup_complete = false;
				netdebug_upload_file(NULL, CORE_DIRECTORY CRASH_CORE_OLD_NAME ".bin", game_state_old_backup_upload_completion_callback, NULL);
				success = success && true;
			}
		}
		else
		{
			error(_error_silent, "No valid game state exists to upload to the debug server");
			set_game_state_backup_completion_flags(true);
		}
	}
	else
	{
		error(_error_silent, "Game state upload options set to repro, not uploading game states to debug server");
		set_game_state_backup_completion_flags(true);
	}

	return success;
}

static void game_state_recent_backup_upload_completion_callback(void *user_data)
{
	game_state_globals.upload_game_state_recent_backup_complete = true;
}

static void game_state_old_backup_upload_completion_callback(void *user_data)
{
	game_state_globals.upload_game_state_old_backup_complete = true;
}

static void set_game_state_backup_completion_flags(bool complete)
{
	game_state_globals.upload_game_state_recent_backup_complete = complete;
	game_state_globals.upload_game_state_old_backup_complete = complete;
}

bool game_state_backups_upload_complete(void)
{
	return game_state_globals.upload_game_state_recent_backup_complete && game_state_globals.upload_game_state_old_backup_complete;
}
#else
bool game_state_backups_upload_to_debug_server(void)
{
	return false;
}

bool game_state_backups_upload_complete(void)
{
	return true;
}
#endif

static byte game_state_header_valid(game_state_header const *current_header, game_state_header *file_header)
{
	bool valid = false;

	if (strcmp(current_header->build_number, file_header->build_number) != 0)
	{
		error(_error_silent, "savegame error: build '%s' doesn't match current build '%s'", file_header->build_number, current_header->build_number);
	}
	else if (current_header->allocation_size_checksum != file_header->allocation_size_checksum)
	{
		error(_error_silent, "savegame error: gamestate code checksum mismatch (allocations have changed)");
	}
	else if (strcmp(current_header->map_name, file_header->map_name) != 0)
	{
		error(_error_silent, "savegame error: map \"%s\" doesn't match current map \"%s\"", file_header->map_name, current_header->map_name);
	}
	else if (current_header->cache_file_checksum != file_header->cache_file_checksum)
	{
		error(_error_silent, "savegame error: map file checksum doesn't match (tags have changed)");
	}
	else if (!game_options_verify(&file_header->options))
	{
		error(_error_silent, "savegame error: game options are invalid");
	}
	else
	{
		valid = true;
	}

	return valid;
}

void game_state_set_revert_time(void)
{
	game_state_globals.revert_time = game_time_get();
	game_time_set_paused(false);
#ifdef GAME_STATE_DEBUG_SERVER
	game_state_globals.last_old_backup_time = game_state_globals.revert_time;
	game_state_globals.last_recent_backup_time = game_state_globals.revert_time;
	game_state_globals.last_upload_to_debug_server_time = game_state_globals.revert_time;
#endif
}

static bool game_state_write_core(char const *name, void *buffer, unsigned long buffer_size)
{
	file_reference file;
	bool success = false;
	unsigned long error;

	game_state_get_core_file_reference(name, &file);
	file_create_parent_directories_if_not_present(&file);
	if (!file_exists(&file))
	{
		file_create(&file);
	}

	if (file_open(&file, FLAG(_permission_write_bit), &error))
	{
		success = file_write(&file, buffer_size, buffer);
		file_close(&file);
	}

	return success;
}

static void game_state_get_core_file_reference(char const *core_name, file_reference *file)
{
	char filename[1024];

	match_assert(THIS_FILE, 1001, core_name);
	match_assert(THIS_FILE, 1002, file);

	_snprintf(filename, sizeof(filename), CORE_DIRECTORY "%s.bin", core_name);
	filename[sizeof(filename) - 1] = '\0';
	file_reference_create_from_path(file, filename, false);
}

static bool game_state_read_core(char const *name, void *buffer, unsigned long buffer_size)
{
	file_reference file;
	bool success = false;
	unsigned long error;

	game_state_get_core_file_reference(name, &file);
	if (file_open(&file, FLAG(_permission_read_bit), &error))
	{
		success = file_read(&file, buffer_size, false, buffer);
		file_close(&file);
	}

	return success;
}
