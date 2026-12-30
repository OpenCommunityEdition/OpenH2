/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/upload_debug.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/players.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_storage.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_time.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/tools/network_debug_dump.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state_procs.h"
#include "saved_games/game_state_xbox.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "tag_files/files.h"

#ifdef OPENH2_NATIVE
/* port: own the pending snapshot until the verified restore completes. */
#include <memory>
#include <string.h>
#endif
#include <new>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\saved_games\\game_state.cpp"

enum
{
	k_game_state_cpu_size = 0x3BE000,
	k_game_state_gpu_size = 0x40000,
	k_game_state_file_size = k_game_state_cpu_size + k_game_state_gpu_size,
	NUMBER_OF_SAVED_GAME_FILES = 2
};

enum _game_state_test_option
{
	GAME_STATE_TEST_OPTION_DEFAULT = 0,
	GAME_STATE_TEST_OPTION_REPRO,
	GAME_STATE_TEST_OPTION_STRESS,
	k_game_state_test_option_count
};

#define CORE_DIRECTORY "d:\\core\\"

#define CRASH_CORE_RECENT_NAME "crash_core_recent"
#define CRASH_CORE_OLD_NAME "crash_core_old"

static real const k_game_state_backup_recent_interval = 1.0f;
static real const k_game_state_backup_old_interval = 30.0f;
static real const k_game_state_upload_to_debug_server_interval = 180.0f;

/* ---------- types */

struct game_state_header
{
	unsigned long allocation_size_checksum;
	void *base_address;
	char map_name[256];
	char build_number[32];
	unsigned long cache_file_checksum;
	long unused;
	game_options options;
	short structure_bsp_index;
	byte unused2[62];
};

struct s_game_state_globals
{
	bool initialized;
	bool locked;
	bool saved_game_valid;
	bool fallback_valid;
	short current_saved_game_index;
	game_state_header saved_game_headers[NUMBER_OF_SAVED_GAME_FILES];
	unsigned long game_time_at_last_save;
	short number_of_bad_reverts;
	void *base_address;
	long cpu_allocation_size;
	long gpu_allocation_size;
	unsigned long allocation_size_checksum;
	long revert_time;
	game_state_header *header;
#ifdef DEBUG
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
	bool loaded_from_persistent_storage;
};

/* ---------- prototypes */

static void game_state_persistent_save_termination_proc(void *block, void *user_data);
#ifdef DEBUG
static void game_state_upload_to_debug_server(char const *name);
static void game_state_upload_to_debug_server_immediate_completion_callback(void *user_data);
static void game_state_upload_to_debug_server_completion_callback(void *user_data);
#endif
static bool game_state_header_valid(game_state_header *header);
static bool game_state_header_prepare_to_load(game_state_header *header, bool allow_networking, bool allow_change_maps, bool *out_changed_maps);
static void game_state_verify(void);
static bool game_state_header_matches(game_state_header const *current_header, game_state_header *file_header);
static void game_state_allocation_record(char const *name, char const *type, long size, bool gpu);
static bool game_state_write_core(char const *name, void *buffer, unsigned long buffer_size);
static bool game_state_read_core(char const *name, void *buffer, unsigned long buffer_size);
#ifdef DEBUG
static void create_file_from_buffer_and_upload(char const *file_name, char const *file_contents, void (*upload_callback)(void *));
#endif

/* ---------- globals */

bool recover_saved_games_hack;
c_gamestate_allocation *g_gamestate_allocation;
char const *k_game_state_test_option_description[k_game_state_test_option_count] = { "default", "repro", "stress" };

static s_game_state_globals game_state_globals;

static bool const k_tracked_build = true;

#ifndef OPENH2_NATIVE
/* port: the allocation log targets the read-only DVD. */
static FILE *g_game_state_allocation_file = NULL;
#endif

/* ---------- code */

void game_state_reset_mapping(long game_state_proc_flags)
{
	game_state_set_buffer_protection(game_state_globals.base_address, k_game_state_cpu_size, k_game_state_gpu_size);
}

void game_state_initialize(void)
{
#ifdef OPENH2_NATIVE
	/* port: unwind partial startup before returning the failure to the shell. */
	if (game_state_globals.initialized)
		return;
	try
#else
	if (!game_state_globals.initialized)
#endif
	{
		crc_new(&game_state_globals.allocation_size_checksum);

		game_state_globals.base_address = game_state_allocate_buffer(k_game_state_cpu_size, k_game_state_gpu_size);
		match_assert(THIS_FILE, 238, game_state_globals.base_address);
		csmemset(game_state_globals.base_address, 0, k_game_state_file_size);

		game_state_create_or_open_file();

		game_state_globals.header = (game_state_header *)game_state_malloc("header", NULL, sizeof(game_state_header));
		match_assert(THIS_FILE, 246, game_state_globals.header == (game_state_header *) game_state_globals.base_address);

#ifdef DEBUG
		game_state_globals.game_state_backup_address = match_malloc(THIS_FILE, 249, 2 * k_game_state_file_size);
#ifdef OPENH2_NATIVE
		/* port: the backup must exist before the game starts using it. */
		if (!game_state_globals.game_state_backup_address)
			throw std::bad_alloc();
#else
		match_assert(THIS_FILE, 250, game_state_globals.game_state_backup_address);
#endif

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

		g_gamestate_allocation = (c_gamestate_allocation *)game_state_malloc("gamestate allocation", NULL, sizeof(c_gamestate_allocation));
		game_state_restore_internal(0);
	}
#ifdef OPENH2_NATIVE
	/* port: disposal also releases partially acquired resources. */
	catch (...)
	{
		game_state_dispose();
		throw;
	}
#endif
}

void game_state_dispose(void)
{
#ifdef OPENH2_NATIVE
	/* port: startup may have acquired the pages without completing both opens. */
	g_gamestate_allocation = NULL;
	if (game_state_globals.base_address)
#else
	if (game_state_globals.initialized)
#endif
	{
		game_state_free_buffer();
		game_state_close_file();
#ifdef DEBUG
		match_free(THIS_FILE, 289, game_state_globals.game_state_backup_address);
#endif

		csmemset(&game_state_globals, 0, sizeof(game_state_globals));
	}
#ifdef OPENH2_NATIVE
	/* port: allocation failure leaves only the initial checksum. */
	else
		game_state_globals.allocation_size_checksum = 0;
#endif
}

void game_state_initialize_for_new_map(void)
{
	game_state_reset_mapping(0);

	game_state_globals.locked = true;
	game_state_globals.saved_game_valid = false;
	game_state_globals.fallback_valid = false;
	csmemset(game_state_globals.saved_game_headers, 0, sizeof(game_state_globals.saved_game_headers));
	game_state_globals.revert_time = NONE;

	csmemset(game_state_globals.header, 0, sizeof(game_state_header));
	game_state_globals.header->allocation_size_checksum = game_state_globals.allocation_size_checksum;
	game_state_globals.header->base_address = game_state_globals.base_address;
	csstrnzcpy(game_state_globals.header->map_name, cache_files_get_header()->tag_path, sizeof(game_state_globals.header->map_name));
	csstrnzcpy(game_state_globals.header->build_number, BUILD_STRING, sizeof(game_state_globals.header->build_number));
	game_state_globals.header->cache_file_checksum = cache_files_get_checksum();
	csmemcpy(&game_state_globals.header->options, game_options_get(), sizeof(game_state_globals.header->options));
	match_assert(THIS_FILE, 326, game_state_header_valid(game_state_globals.header));

#ifdef DEBUG
	game_state_globals.last_recent_backup_time = 0;
	game_state_globals.last_old_backup_time = 0;
	game_state_globals.last_upload_to_debug_server_time = 0;
#endif
	game_state_globals.loaded_from_persistent_storage = false;
}

void game_state_dispose_from_old_map(void)
{
}

void game_state_initialize_for_new_structure_bsp(void)
{
	game_state_globals.header->structure_bsp_index = global_structure_bsp_index_get();
}

void game_state_dispose_from_old_structure_bsp(void)
{
}

void *game_state_malloc(char const *name, char const *type, long unaligned_size)
{
	long size = (unaligned_size + 3) & ~3;
	void *address;

	match_assert(THIS_FILE, 371, !(size&3));
	match_assert(THIS_FILE, 374, !game_state_globals.locked);
	match_assert(THIS_FILE, 377, game_state_globals.cpu_allocation_size+size<=k_game_state_cpu_size);

	game_state_allocation_record(name, type, size, false);
	address = (byte *)game_state_globals.base_address + game_state_globals.cpu_allocation_size;
	game_state_globals.cpu_allocation_size = game_state_globals.cpu_allocation_size + size;
	crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));

	return address;
}

void *game_state_malloc_aligned(char const *name, char const *type, long in_size, long alignment_bits)
{
	match_vassert(THIS_FILE, 398, alignment_bits > 2, "trying to align by hand on boundries of 4 bytes or less is unnessesary");
	match_vassert(THIS_FILE, 399, alignment_bits < 6, "trying to align by hand on boundries greater than 32bytes is silly");

	long request_size = in_size + FLAG(alignment_bits);
	void *address = game_state_malloc(name, type, request_size);

	address = (void *)align_address((unsigned int)address, alignment_bits);

	return address;
}

void *game_state_gpu_malloc(char const *name, char const *type, long size)
{
	void *address;

	match_assert(THIS_FILE, 422, !(size&3));
	match_assert(THIS_FILE, 425, !game_state_globals.locked);
	match_assert(THIS_FILE, 428, game_state_globals.gpu_allocation_size+size<=k_game_state_gpu_size);

	game_state_allocation_record(name, type, size, true);
	game_state_globals.gpu_allocation_size = game_state_globals.gpu_allocation_size + size;
	address = (byte *)game_state_globals.base_address + k_game_state_file_size - game_state_globals.gpu_allocation_size;
	crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));

	return address;
}

s_memory_pool *game_state_memory_pool_new(char const *name, long size)
{
	long allocation_size = memory_pool_allocation_size(size);
	s_memory_pool *pool = (s_memory_pool *)game_state_malloc(name, "memory pool", allocation_size);

	memory_pool_initialize(pool, name, size, NULL);

	return pool;
}

void game_state_save(void)
{
	game_state_call_before_save_procs(0);

	game_state_globals.number_of_bad_reverts = 0;
	game_state_globals.game_time_at_last_save = game_time_get();
	game_state_globals.fallback_valid = game_state_globals.saved_game_valid;
	game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % NUMBER_OF_SAVED_GAME_FILES;
	game_state_write_to_file(game_state_globals.current_saved_game_index);
	game_state_globals.saved_game_valid = true;
	csmemcpy(&game_state_globals.saved_game_headers[game_state_globals.current_saved_game_index], game_state_globals.header, sizeof(game_state_header));

	game_state_call_after_save_procs(0);
	main_time_reset();
}

void game_state_prepare_for_revert(void)
{
	if (game_state_globals.saved_game_valid && game_state_globals.fallback_valid
#ifdef OPENH2_NATIVE
		/* port: TU compares the x87 product before rounding it to real. */
		&& (double)(real)(game_time_get() - game_state_globals.game_time_at_last_save) * game_tick_length() < 8.0)
#else
		&& game_ticks_to_seconds((real)(game_time_get() - game_state_globals.game_time_at_last_save)) < 8.0f)
#endif
	{
		game_state_globals.number_of_bad_reverts += 1;
		if (debug_game_save)
		{
			console_printf("the player died right after saving %d time(s).", game_state_globals.number_of_bad_reverts);
		}

		if (game_state_globals.number_of_bad_reverts >= 5)
		{
			if (game_state_globals.fallback_valid)
			{
				if (debug_game_save)
				{
					console_warning("too many bad reverts; falling back to previous save!!!");
				}

				game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % NUMBER_OF_SAVED_GAME_FILES;
				game_state_globals.saved_game_valid = true;
				game_state_globals.fallback_valid = false;
			}
			else
			{
				game_state_globals.saved_game_valid = false;
			}
		}
	}
	else
	{
		game_state_globals.number_of_bad_reverts = 0;
		if (debug_game_save)
		{
			console_printf("reverted successfully to previous saved game");
		}
	}
}

void game_state_revert(unsigned long revert_flags)
{
	bool success = false;

	if (game_state_globals.saved_game_valid && game_state_file_is_valid(game_state_globals.current_saved_game_index))
	{
		game_state_header header = game_state_globals.saved_game_headers[game_state_globals.current_saved_game_index];

		if (game_state_header_valid(&header)
			&& game_state_header_prepare_to_load(&header, true, false, NULL)
			&& game_state_header_matches(game_state_globals.header, &header))
		{
			game_state_header origin_header = *game_state_globals.header;
			bool done = false;
			bool reverted_by_scripting = TEST_BIT(revert_flags, _game_state_revert_by_scripting_bit);
			bool keep_playing_outros = TEST_BIT(revert_flags, _game_state_revert_keep_playing_cinematic_outros_bit);
			long game_state_flags = 0;

			SET_BIT(game_state_flags, _restored_by_scripting_bit, reverted_by_scripting);
			SET_BIT(game_state_flags, _keep_playing_cinematic_outros_bit, keep_playing_outros);

			game_state_call_before_load_procs(game_state_flags);
			while (!done)
			{
				done = game_state_read_from_file(game_state_globals.current_saved_game_index);
				match_vassert(THIS_FILE, 548, done, "failed to read the gamestate, we are toast");
				done = game_state_header_matches(game_state_globals.header, &header);
				match_vassert(THIS_FILE, 550, done, "whoops, mismatched saved game files on the utility drive, we're butterred");
			}
			game_state_call_after_load_procs(game_state_flags);

			game_state_verify();
			match_assert(THIS_FILE, 560, game_state_header_matches(&origin_header, game_state_globals.header));
			success = true;
		}
	}

	if (!success)
	{
		main_reset_map();
	}
}

#ifdef OPENH2_NATIVE
/* port: read the header and body together. The auxiliary reader verifies both before signalling success. */
static bool game_state_read_persistent_snapshot(long saved_game_file_index, byte *snapshot, game_state_header *header)
{
	s_saved_game_io_completion completion = {};
	if (!snapshot || recover_saved_games_hack || !game_in_progress() || !global_scenario_get() ||
		!game_state_globals.header || !game_state_globals.base_address ||
		!saved_game_file_read_auxilary_data_nonblocking(saved_game_file_index, snapshot, sizeof(game_state_header),
			snapshot + sizeof(game_state_header), k_game_state_file_size - sizeof(game_state_header), &completion))
		return false;

	async_yield_until_done(&completion.done, true);
	if (completion.cancel || !completion.success)
		return false;

	/* TU prepares a copy of the header before restoring the original bytes. */
	csmemcpy(header, snapshot, sizeof(*header));
	return memchr(header->build_number, 0, sizeof(header->build_number)) &&
		memchr(header->map_name, 0, sizeof(header->map_name)) &&
		memchr(header->options.scenario_path, 0, sizeof(header->options.scenario_path)) &&
		header->structure_bsp_index >= 0 && header->structure_bsp_index < global_scenario_get()->structure_bsp_references.count &&
		header->cache_file_checksum == game_state_globals.header->cache_file_checksum &&
		!strcmp(header->map_name, game_state_globals.header->map_name);
}
#endif

void game_state_try_and_load_from_persistent_storage(long saved_game_file_index)
{
	bool success = false;
	bool changed_maps = false;

	if (k_tracked_build)
	{
		game_state_header header;

		match_assert(THIS_FILE, 586, game_in_progress());

#ifdef OPENH2_NATIVE
		/* port: keep failed reads out of the active game and its callbacks. */
		std::unique_ptr<byte[]> snapshot(new (std::nothrow) byte[k_game_state_file_size]);
		if (game_state_read_persistent_snapshot(saved_game_file_index, snapshot.get(), &header))
#else
		if (game_state_read_header_from_persistent_storage_blocking(saved_game_file_index, &header, sizeof(header), k_game_state_file_size))
#endif
		{
#ifdef OPENH2_NATIVE
			/* port: preparation ends networking and can switch the BSP. Check options first. */
			if (game_state_header_valid(&header) && game_options_match(game_options_get(), &header.options))
#else
			if (game_state_header_valid(&header))
#endif
			{
				if (game_state_header_prepare_to_load(&header, false, false, &changed_maps))
				{
					if (game_state_header_matches(game_state_globals.header, &header))
					{
						game_state_header origin_header = *game_state_globals.header;

						game_state_call_before_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));
#ifdef OPENH2_NATIVE
						/* port: restore the same snapshot whose header passed the TU checks. */
						csmemcpy(game_state_globals.base_address, snapshot.get(), k_game_state_file_size);
#else
						game_state_read_from_persistent_storage_blocking(saved_game_file_index, game_state_globals.base_address, k_game_state_file_size);
#endif
						game_state_call_after_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));

						game_state_verify();
						match_assert(THIS_FILE, 615, game_state_header_matches(&origin_header, game_state_globals.header));
						game_state_save();
						game_state_globals.loaded_from_persistent_storage = true;
						success = true;
					}
					else
					{
						error(_error_silent, "unable to load persistent gamestate due to header mismatch!");
					}
				}
				else
				{
					error(_error_silent, "unable to load game/map for persistent gamestate!");
				}
			}
			else
			{
				error(_error_silent, "invalid header for persistent gamestate!");
			}
		}
		else
		{
			error(_error_silent, "unable to read header for persistent gamestate!");
		}
	}
	else
	{
		error(_error_silent, "persistent gamestate is disabled in untracked builds!");
	}

	if (!success && changed_maps)
	{
		main_menu_launch();
	}
}

bool game_state_is_blocking_due_to_shitty_hard_drive(void)
{
	bool blocking = false;

	if (geometry_cache_is_blocking())
	{
		blocking = game_state_globals.loaded_from_persistent_storage;
	}
	else
	{
		game_state_globals.loaded_from_persistent_storage = false;
	}

	return blocking;
}

bool game_state_can_save_to_persistent_storage(void)
{
	return game_is_campaign() && !game_is_cooperative();
}

void game_state_save_to_persistent_storage_nonblocking(s_saved_game_io_completion *completion)
{
	match_assert(THIS_FILE, 702, completion);

	if (k_tracked_build)
	{
		if (game_state_can_save_to_persistent_storage())
		{
			e_controller_index controller_index = user_interface_get_solo_campaign_player_controller_index();
			long saved_game_file_index = user_interface_get_solo_campaign_player_profile_index();
			void *game_state_buffer;

			game_state_revert(0);

			game_state_buffer = texture_cache_malloc(k_game_state_file_size, _texture_cache_allocation_most_reliable, THIS_FILE, 715, NULL, NULL,
				game_state_persistent_save_termination_proc);
			if (game_state_buffer)
			{
				csmemcpy(game_state_buffer, game_state_globals.base_address, k_game_state_file_size);
				if (game_state_write_to_persistent_storage_nonblocking(saved_game_file_index, game_state_buffer, sizeof(game_state_header), k_game_state_file_size, completion))
				{
					user_interface_controller_set_saved_a_solo_level(controller_index);
				}
			}
			else
			{
				error(_error_log, "could not allocate space for game state save, writing in the most horrible fashion possible");
				if (game_state_write_to_persistent_storage_blocking(saved_game_file_index, game_state_globals.base_address, sizeof(game_state_header), k_game_state_file_size))
				{
					completion->done = true;
					completion->success = true;
					completion->error = _saved_game_file_error_none;
					user_interface_controller_set_saved_a_solo_level(controller_index);
				}
			}
		}
	}
}

static void game_state_persistent_save_termination_proc(void *block, void *user_data)
{
	if (!user_interface_storage_io_in_progress())
	{
		texture_cache_free(block, THIS_FILE, 687);
	}
}

bool game_state_read_persistent_storage_header_nonblocking(long saved_game_file_index, byte (&header_storage)[k_maximum_game_state_header_size], s_saved_game_io_completion *completion)
{
	match_assert(THIS_FILE, 750, completion);
	match_assert(THIS_FILE, 751, header_storage);

	return game_state_read_header_from_persistent_storage_nonblocking(saved_game_file_index, header_storage, sizeof(game_state_header), k_game_state_file_size, completion);
}

bool game_state_query_persistent_storage_header(byte const (&header_storage)[k_maximum_game_state_header_size], e_map_id *out_map_id, e_campaign_difficulty_level *out_difficulty)
{
	match_assert(THIS_FILE, 761, header_storage);
	match_assert(THIS_FILE, 763, out_map_id);
	match_assert(THIS_FILE, 764, out_difficulty);

	game_state_header const *header = (game_state_header const *)header_storage;

	*out_map_id = header->options.map_id;
	*out_difficulty = (e_campaign_difficulty_level)header->options.campaign_difficulty;

	return true;
}

void game_state_save_core(char const *name)
{
	unsigned long gamestate_proc_flags = 0;
	bool core_creation_success = false;

	if (!game_is_server() && !game_is_distributed())
	{
		gamestate_proc_flags = FLAG(_doesnt_effect_location_after_death_bit) | FLAG(_dont_cancel_pending_game_save_bit) | FLAG(_dont_rebuild_havok_bit);
	}

	game_state_call_before_save_procs(gamestate_proc_flags);
	core_creation_success = game_state_write_core(name, game_state_globals.base_address, k_game_state_file_size);
	if (core_creation_success)
	{
		console_printf("saved '%s'", name);
#ifdef DEBUG
		game_state_upload_to_debug_server(name);
#endif
	}
	else
	{
		console_printf("error writing '%s'", name);
	}
	bug_notify_core_creation(name, core_creation_success);
	game_state_call_after_save_procs(gamestate_proc_flags);
}

#ifdef DEBUG
static void game_state_upload_to_debug_server(char const *name)
{
	if (game_state_globals.upload_game_state_to_debug_server_immediatly)
	{
		if (!game_state_globals.currently_uploading_immediate_game_state_to_debug_server)
		{
			char core_path[128] = { 0 };
			char core_info_file_path[128] = { 0 };
			game_options options = { 0 };

			if (game_state_get_game_options_from_core(name, &options))
			{
				game_state_globals.currently_uploading_immediate_game_state_to_debug_server = true;
				game_state_globals.upload_game_state_to_debug_server_immediatly = false;

				csstrnzcpy(core_path, CORE_DIRECTORY, sizeof(core_path));
				csstrnzcat(core_path, name, sizeof(core_path));
				csstrnzcat(core_path, ".bin", sizeof(core_path));

				csstrnzcpy(core_info_file_path, CORE_DIRECTORY "core_info_user_", sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, name, sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, ".txt", sizeof(core_info_file_path));

				create_file_from_buffer_and_upload(core_info_file_path, options.scenario_path, NULL);
				netdebug_upload_file(NULL, core_path, NULL, game_state_upload_to_debug_server_immediate_completion_callback, NULL);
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
}

static void game_state_upload_to_debug_server_immediate_completion_callback(void *user_data)
{
	game_state_globals.currently_uploading_immediate_game_state_to_debug_server = false;
	console_printf("core uploaded to debug server");
}
#endif

void game_state_load_core(char const *name)
{
	game_state_header header;
	bool success = false;
	bool changed_maps = false;

	if (game_state_read_core(name, &header, sizeof(header)))
	{
		if (game_state_header_valid(&header))
		{
			if (game_state_header_prepare_to_load(&header, false, true, &changed_maps))
			{
				if (game_state_header_matches(game_state_globals.header, &header))
				{
					game_state_call_before_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));
					if (game_state_read_core(name, game_state_globals.base_address, k_game_state_file_size))
					{
						console_printf("loaded '%s'", name);
					}
					else
					{
						match_vassert(THIS_FILE, 896, false, "game state has been corrupted (thank you, come again)");
					}
					game_state_call_after_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));

#ifdef DEBUG
					if (game_state_globals.game_state_test_option == GAME_STATE_TEST_OPTION_STRESS)
					{
						game_save_immediate();
					}
#endif
					success = true;
				}
				else
				{
					error(_error_silent, "unable to load core '%s' due to header mismatch!", name);
				}
			}
			else
			{
				error(_error_silent, "unable to load game/map for core '%s'!", name);
			}
		}
		else
		{
			error(_error_silent, "invalid core '%s'!", name);
		}
	}
	else
	{
		error(_error_silent, "unable to read core '%s'!", name);
	}

	if (!success && changed_maps)
	{
		main_menu_launch();
	}
}

bool game_state_reverted(void)
{
	return game_state_globals.revert_time == game_time_get();
}

bool game_state_get_game_options_from_core(char const *core_name, game_options *options)
{
	bool success = false;
	game_state_header header = { 0 };

	match_assert(THIS_FILE, 958, core_name);
	match_assert(THIS_FILE, 959, options);

	if (game_state_read_core(core_name, &header, sizeof(header)) && game_state_header_valid(&header))
	{
		csmemcpy(options, &header.options, sizeof(header.options));
		success = true;
	}

	return success;
}

void const *game_state_get_buffer_address(long *buffer_size)
{
	match_assert(THIS_FILE, 975, buffer_size);

	*buffer_size = k_game_state_file_size;

	return game_state_globals.base_address;
}

void game_state_preserve(void)
{
#ifdef DEBUG
	long current_time = game_time_get();
	bool backup_recent = game_ticks_to_seconds(current_time - game_state_globals.last_recent_backup_time) >= k_game_state_backup_recent_interval;
	bool backup_old = game_ticks_to_seconds(current_time - game_state_globals.last_old_backup_time) >= k_game_state_backup_old_interval;

	match_assert(THIS_FILE, 1002, game_state_globals.game_state_backup_address);
	match_assert(THIS_FILE, 1003, game_state_globals.base_address);

	if (backup_recent || backup_old)
	{
		game_state_call_before_save_procs(FLAG(_doesnt_effect_location_after_death_bit) | FLAG(_dont_cancel_pending_game_save_bit) | FLAG(_dont_rebuild_havok_bit));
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
		game_state_call_after_save_procs(FLAG(_doesnt_effect_location_after_death_bit) | FLAG(_dont_cancel_pending_game_save_bit) | FLAG(_dont_rebuild_havok_bit));
	}

	if (game_state_globals.upload_game_state_to_debug_server_periodic)
	{
		if (game_ticks_to_seconds(current_time - game_state_globals.last_upload_to_debug_server_time) >= k_game_state_upload_to_debug_server_interval
			|| (game_state_globals.last_upload_to_debug_server_time == 0 && current_time != 0))
		{
			if (!game_state_globals.currently_uploading_periodic_game_state_to_debug_server)
			{
				char world_position_buffer[128];
				char core_name[128];
				char core_path[256];
				c_data_iterator<player_datum> player_iterator;
				char core_info_file_path[128];
				char core_info_data_buffer[256];

				csnzprintf(core_name, sizeof(core_name), "%i", game_state_globals.periodic_debug_server_upload_count);

				csstrnzcpy(core_info_file_path, CORE_DIRECTORY "core_info_stress_", sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, core_name, sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, ".txt", sizeof(core_info_file_path));

				csstrnzcpy(core_info_data_buffer, game_state_globals.header->map_name, sizeof(core_info_data_buffer));
				csstrnzcat(core_info_data_buffer, "\r\n", sizeof(core_info_data_buffer));

				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					player_datum const *player = player_iterator.get_datum();

					if (player->unit_index != NONE)
					{
						real_point3d player_position;

						object_get_origin(player->unit_index, &player_position);
						csnzprintf(world_position_buffer, sizeof(world_position_buffer), "%f,%f,%f\r\n", player_position.x, player_position.y, player_position.z);
						csstrnzcat(core_info_data_buffer, world_position_buffer, sizeof(core_info_data_buffer));
					}
					else
					{
						csnzprintf(world_position_buffer, sizeof(world_position_buffer), "0.0,0.0,0.0\r\n");
						csstrnzcat(core_info_data_buffer, world_position_buffer, sizeof(core_info_data_buffer));
					}
				}
				core_info_data_buffer[NUMBEROF(core_info_data_buffer) - 1] = 0;
				create_file_from_buffer_and_upload(core_info_file_path, core_info_data_buffer, NULL);

				csstrnzcpy(core_path, CORE_DIRECTORY, sizeof(core_path));
				csstrnzcat(core_path, core_name, sizeof(core_path));
				csstrnzcat(core_path, ".bin", sizeof(core_path));
				if (game_state_write_core(core_name, game_state_globals.game_state_backup_address, k_game_state_file_size))
				{
					game_state_globals.currently_uploading_periodic_game_state_to_debug_server = true;
					netdebug_upload_file(NULL, core_path, NULL, game_state_upload_to_debug_server_completion_callback, NULL);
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

#ifdef DEBUG
static void game_state_upload_to_debug_server_completion_callback(void *user_data)
{
	game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
	game_state_globals.periodic_debug_server_upload_count++;
	console_printf("stress core uploaded to debug server");
}
#endif

void game_state_toggle_periodic_uploading_to_debug_server(bool upload_core)
{
#ifdef DEBUG
	game_state_globals.upload_game_state_to_debug_server_periodic = upload_core;
	game_state_globals.last_upload_to_debug_server_time = 0;
	game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
	console_printf("Uploading cores to debug server %s\n", upload_core ? "enabled" : "disabled");
#endif
}

char const *game_state_get_test_option_string(void)
{
#ifdef DEBUG
	return k_game_state_test_option_description[game_state_globals.game_state_test_option];
#else
	return NULL;
#endif
}

void game_state_set_test_options(char const *test_option)
{
	main_status("test-type", "%s", test_option);
#ifdef DEBUG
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

#ifdef DEBUG
void game_state_upload_core_name(char const *core_name)
{
	if (!game_state_globals.currently_uploading_immediate_game_state_to_debug_server)
	{
		main_save_core_name(core_name);
		game_state_globals.upload_game_state_to_debug_server_immediatly = true;
	}
	else
	{
		error(_error_silent, "Currently uploading a core, cannot queue another!");
	}
}

void game_state_upload_core(void)
{
	game_state_upload_core_name("core");
}
#endif

bool game_state_debug_server_file_uploading_enabled(void)
{
	bool upload_to_server = true;

#ifdef DEBUG
	upload_to_server = game_state_globals.game_state_test_option != GAME_STATE_TEST_OPTION_REPRO;
#endif

	return upload_to_server;
}

#ifdef DEBUG
long game_state_upload_debug_init(long maximum_file_count, s_file_reference *out_file_list)
{
	long out_file_index = 0;

	match_assert(THIS_FILE, 1225, out_file_list);

	if (game_state_globals.game_state_test_option != GAME_STATE_TEST_OPTION_REPRO)
	{
		game_options options_recent = { 0 };
		game_options options_old = { 0 };

		if (game_state_globals.game_state_backup_address != NULL)
		{
			if (game_state_write_core(CRASH_CORE_RECENT_NAME, game_state_globals.game_state_backup_address, k_game_state_file_size)
				&& game_state_get_game_options_from_core(CRASH_CORE_RECENT_NAME, &options_recent))
			{
				match_assert(THIS_FILE, 1240, out_file_index<maximum_file_count);
				create_file_from_buffer(CORE_DIRECTORY "core_info_crash_recent.txt", options_recent.scenario_path);
				file_reference_create_from_path(&out_file_list[out_file_index], CORE_DIRECTORY "core_info_crash_recent.txt", false);
				out_file_index++;

				match_assert(THIS_FILE, 1245, out_file_index<maximum_file_count);
				file_reference_create_from_path(&out_file_list[out_file_index], CORE_DIRECTORY CRASH_CORE_RECENT_NAME ".bin", false);
				out_file_index++;
			}

			if (game_state_write_core(CRASH_CORE_OLD_NAME, (byte *)game_state_globals.game_state_backup_address + k_game_state_file_size, k_game_state_file_size)
				&& game_state_get_game_options_from_core(CRASH_CORE_OLD_NAME, &options_old))
			{
				match_assert(THIS_FILE, 1256, out_file_index<maximum_file_count);
				create_file_from_buffer(CORE_DIRECTORY "core_info_crash_old.txt", options_old.scenario_path);
				file_reference_create_from_path(&out_file_list[out_file_index], CORE_DIRECTORY "core_info_crash_old.txt", false);
				out_file_index++;

				match_assert(THIS_FILE, 1261, out_file_index<maximum_file_count);
				file_reference_create_from_path(&out_file_list[out_file_index], CORE_DIRECTORY CRASH_CORE_OLD_NAME ".bin", false);
				out_file_index++;
			}
		}
	}

	return out_file_index;
}

void game_state_upload_debug_cleanup(void)
{
}
#endif

void game_state_get_core_file_reference(char const *core_name, s_file_reference *file)
{
	c_static_string<1024> filename;

	match_assert(THIS_FILE, 1285, core_name);
	match_assert(THIS_FILE, 1286, file);

	if (string_is_absolute_path(core_name))
	{
		filename.print("%s.bin", core_name);
	}
	else
	{
		filename.print(CORE_DIRECTORY "%s.bin", core_name);
	}
	file_reference_create_from_path(file, filename.get_string(), false);
}

bool create_file_from_buffer(char const *file_name, char const *file_contents)
{
	bool success = false;
	unsigned long file_error_code = 0;
	s_file_reference file;

	match_assert(THIS_FILE, 1310, file_name);
	match_assert(THIS_FILE, 1311, file_contents);

	file_reference_create_from_path(&file, file_name, false);
	if (file_exists(&file))
	{
		file_delete(&file);
	}
	file_create(&file);
	success = file_open(&file, FLAG(_permission_write_bit), &file_error_code);
	if (!success)
	{
		error(_error_silent, "Failed to open file");
	}
	else
	{
		success = file_write(&file, strlen(file_contents), file_contents);
		file_close(&file);
		if (!success)
		{
			error(_error_silent, "Failed to write to file");
		}
		else
		{
			success = true;
		}
	}

	return success;
}

static bool game_state_header_valid(game_state_header *header)
{
	bool valid = false;

	if (recover_saved_games_hack)
	{
		valid = true;
	}
	else if (!shell_build_string_is_compatible(header->build_number))
	{
		error(_error_silent, "savegame error: build '%s' isn't compatible with current build '%s'", header->build_number, BUILD_STRING);
	}
	else if (header->allocation_size_checksum != game_state_globals.allocation_size_checksum)
	{
		error(_error_silent, "savegame error: gamestate code checksum mismatch %08X!=%08X (allocations have changed)",
			header->allocation_size_checksum, game_state_globals.allocation_size_checksum);
	}
	else if (header->base_address != game_state_globals.base_address)
	{
		error(_error_silent, "savegame error: gamestate allocation base mismatch %08X!=%08X",
			header->base_address, game_state_globals.base_address);
	}
	else if (strlen(header->map_name) <= 0 || strchr(header->map_name, '\\') == NULL)
	{
		error(_error_silent, "savegame error: map name \"%s\" is invalid", header->map_name);
	}
	else if (!game_options_verify(&header->options))
	{
		error(_error_silent, "savegame error: game options are invalid");
	}
	else
	{
		valid = true;
	}

	return valid;
}

static bool game_state_header_prepare_to_load(game_state_header *header, bool allow_networking, bool allow_change_maps, bool *out_changed_maps)
{
	bool success = true;

	if (!allow_networking)
	{
		network_life_cycle_end();
	}

	header->options.game_simulation = _game_simulation_local;
	game_state_globals.header->options.game_simulation = _game_simulation_local;

	if (game_in_progress() && game_options_match(game_options_get(), &header->options))
	{
	}
	else if (allow_change_maps)
	{
		if (out_changed_maps != NULL)
		{
			*out_changed_maps = true;
		}
		success = main_game_change_immediate(&header->options);
	}
	else
	{
		success = false;
	}

	success = success && scenario_switch_structure_bsp(header->structure_bsp_index);
	if (success)
	{
		game_state_verify();
		match_assert(THIS_FILE, 1434, game_options_match(&game_state_globals.header->options, &header->options));
		match_assert(THIS_FILE, 1435, game_state_globals.header->structure_bsp_index==header->structure_bsp_index);
	}

	return success;
}

static void game_state_verify(void)
{
	match_assert(THIS_FILE, 1447, game_in_progress());
	match_assert(THIS_FILE, 1448, game_state_globals.header);
	match_assert(THIS_FILE, 1450, game_options_match(game_options_get(), &game_state_globals.header->options));
	match_assert(THIS_FILE, 1451, global_structure_bsp_index_get()==game_state_globals.header->structure_bsp_index);
	match_assert(THIS_FILE, 1452, game_get_active_structure_bsp_index()==game_state_globals.header->structure_bsp_index);
}

static bool game_state_header_matches(game_state_header const *current_header, game_state_header *file_header)
{
	bool matches = false;

	if (recover_saved_games_hack)
	{
		matches = true;
	}
	else if (!game_state_header_valid(file_header))
	{
		error(_error_silent, "savegame error: file header is invalid");
	}
	else if (strcmp(current_header->map_name, file_header->map_name) != 0)
	{
		error(_error_silent, "savegame error: map \"%s\" doesn't match current map \"%s\"", file_header->map_name, current_header->map_name);
	}
	else if (current_header->cache_file_checksum != file_header->cache_file_checksum)
	{
		error(_error_silent, "savegame error: map file checksum doesn't match %08X!=%08X (tags have changed)",
			file_header->cache_file_checksum, current_header->cache_file_checksum);
	}
	else if (!game_options_match(&current_header->options, &file_header->options))
	{
		error(_error_silent, "savegame error: game options don't match");
	}
	else if (current_header->structure_bsp_index != file_header->structure_bsp_index)
	{
		error(_error_silent, "savegame error: active structure bsp index doesn't match %d!=%d",
			file_header->structure_bsp_index, current_header->structure_bsp_index);
	}
	else
	{
		matches = true;
	}

	return matches;
}

static void game_state_allocation_record(char const *name, char const *type, long size, bool gpu)
{
#ifndef OPENH2_NATIVE
	/* port: never resolve the DVD log path against the host filesystem. */
	if (g_game_state_allocation_file == NULL)
	{
		g_game_state_allocation_file = fopen("d:\\gamestate.txt", "w");
	}
	if (g_game_state_allocation_file != NULL)
	{
		fprintf(g_game_state_allocation_file, "% 40s% 20s% 10d%s\n", name, type, size, gpu ? "*" : "");
		fflush(g_game_state_allocation_file);
	}
#endif
}

void game_state_set_revert_time(long game_state_proc_flags)
{
	game_state_globals.revert_time = game_time_get();
	game_time_set_paused(false);
#ifdef DEBUG
	game_state_globals.last_old_backup_time = game_state_globals.revert_time;
	game_state_globals.last_recent_backup_time = game_state_globals.revert_time;
	game_state_globals.last_upload_to_debug_server_time = game_state_globals.revert_time;
#endif
}

static bool game_state_write_core(char const *name, void *buffer, unsigned long buffer_size)
{
	bool success = false;
	s_file_reference core_file;
	unsigned long file_error_code;

	game_state_get_core_file_reference(name, &core_file);
	file_create_parent_directories_if_not_present(&core_file);
	if (!file_exists(&core_file))
	{
		file_create(&core_file);
	}
	if (file_open(&core_file, FLAG(_permission_write_bit), &file_error_code))
	{
		success = file_write(&core_file, buffer_size, buffer);
		file_close(&core_file);
	}

	return success;
}

static bool game_state_read_core(char const *name, void *buffer, unsigned long buffer_size)
{
	bool success = false;
	s_file_reference core_file;
	unsigned long file_error_code;

	game_state_get_core_file_reference(name, &core_file);
	if (file_open(&core_file, FLAG(_permission_read_bit), &file_error_code))
	{
		success = file_read(&core_file, buffer_size, false, buffer);
		file_close(&core_file);
	}

	return success;
}

#ifdef DEBUG
static void create_file_from_buffer_and_upload(char const *file_name, char const *file_contents, void (*upload_callback)(void *data))
{
	match_assert(THIS_FILE, 1589, file_name);
	match_assert(THIS_FILE, 1590, file_contents);

	if (create_file_from_buffer(file_name, file_contents))
	{
		netdebug_upload_file(NULL, file_name, NULL, upload_callback, NULL);
	}
}
#endif

void *c_gamestate_allocation::ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
#ifdef DEBUG
	return game_state_malloc(name, type, size);
#else
	return game_state_malloc("", "", size);
#endif
}

void c_gamestate_allocation::DEALLOCATE(void *pointer, char const *file, long line)
{
}

void game_state_restore_internal(long game_state_proc_flags)
{
	new(g_gamestate_allocation) c_gamestate_allocation(false);
}

bool game_state_make_valid_persistent_storage(long saved_game_file_index)
{
	return game_state_write_to_persistent_storage_blocking(saved_game_file_index, NULL, sizeof(game_state_header), k_game_state_file_size);
}

bool game_state_read_header_from_persistent_storage_blocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size)
{
	bool success = false;
	s_saved_game_io_completion completion;

	if (game_state_read_header_from_persistent_storage_nonblocking(saved_game_file_index, header, header_size, buffer_size, &completion))
	{
		async_yield_until_done(&completion.done, true);
		success = completion.success;
	}

	return success;
}

void game_state_read_from_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long buffer_size)
{
	s_saved_game_io_completion completion;

	match_assert(THIS_FILE, 1672, buffer);

	if (saved_game_file_read_auxilary_data_nonblocking(saved_game_file_index, NULL, 0, buffer, buffer_size, &completion))
	{
		async_yield_until_done(&completion.done, true);
	}
}

bool game_state_write_to_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size)
{
	bool success = false;
	s_saved_game_io_completion completion;

	if (game_state_write_to_persistent_storage_nonblocking(saved_game_file_index, buffer, header_size, buffer_size, &completion))
	{
		async_yield_until_done(&completion.done, true);
		success = completion.success;
	}

	return success;
}
