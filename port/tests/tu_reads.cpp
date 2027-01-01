/* ---------- headers */

#include "files/dvd.h"
#include "files/player_storage.h"
#include "xbox/preferences.h"
#include "xbox/saved_games.h"
#include "xbox/saved_game_io.h"
#include "xbox/saved_game_signature.h"
#include "xbox/shell_storage.h"
#include "xbox/font_files.h"
#include "input/input.h"
#include "saved_games/player_profile.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "saved_games/game_state_xbox.h"
#include "shell/shell.h"
#include "game/game_options.h"
#include "saved_games/saved_game_files_async_windows.h"
#include "text/unicode.h"
#include "files/utility_drive.h"
#include "cache/retail.h"
#include "cache/physical_memory_map.h"
#include "scenario/scenario.h"
#include "xbox/files.h"
#include "xbox/async.h"
#include "xbox/physical_memory.h"
#include "tag_files/string_ids.h"
#include "main/levels.h"
#include "main/game_preferences.h"
#include "game/campaign.h"
#include "game/game_engine.h"
#include "game/game_engine_oddball.h"
#include "game/players.h"
#include "input/input_abstraction.h"
#include "math/random_math.h"
#include "memory/secure_signature.h"
#include "cache/cache_files_windows.h"
#include "cache/cache_file_verification.h"
#include "cache/texture_cache.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cseries/allocation.h"
#include "data_mining/data_mining.h"
#include "memory/data_compress.h"
#include "memory/memory_pool.h"

#include <memory>
#include <new>
#include <stddef.h>
#include <stdexcept>
#include <stdio.h>
#include <stdlib.h>
#include <wctype.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

using namespace xbox;

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s (%s)\n", __LINE__, #test, SDL_GetError()); exit(1); } } while (0)

#include "tu_storage_calls.h"

/* ---------- globals */

bool g_catch_exceptions = true;
bool profile_global_enable = false;
static bool expect_protection_fault;
static bool expect_short_copy;
static char const *expected_storage_error;
static SDL_ThreadID main_thread;
static long retries;
static long completions;
static long errors;
static SDL_Semaphore *paused;
static SDL_Semaphore *resume_worker;
static long pause_on = NONE;

/* ---------- test services */

void check_tu_async(void);

void display_assert(char const *, char const *file, long line, bool fatal)
{
	CHECK(expect_protection_fault && fatal && line == 123 && SDL_strstr(file, "async_helpers.cpp"));
	expect_protection_fault = false;
}

void system_exit(int code)
{
	CHECK(!expect_protection_fault && code == NONE);
	throw code;
}

#ifdef DEBUG
bool is_debugger_present(void) { return false; }
#endif
__int64 c_stop_watch::get_absolute_time() { return SDL_GetPerformanceCounter(); }
unsigned long system_milliseconds(void) { return (unsigned long)SDL_GetTicks(); }

void error(e_error_priority priority, char const *format, ...)
{
	if (expected_storage_error)
	{
		CHECK(priority == _error_silent && !SDL_strcmp(format, expected_storage_error));
		expected_storage_error = NULL;
		return;
	}
	CHECK(priority == _error_silent && (expect_short_copy || GetLastError() == ERROR_INVALID_HANDLE));
	errors++;
}

static void pause_worker_on(e_async_completion result)
{
	paused = SDL_CreateSemaphore(0);
	resume_worker = SDL_CreateSemaphore(0);
	CHECK(paused && resume_worker);
	pause_on = result;
}

static void dispose_worker_pause(void)
{
	CHECK(pause_on == NONE && !async_tasks_in_queue());
	SDL_DestroySemaphore(paused);
	SDL_DestroySemaphore(resume_worker);
	paused = resume_worker = NULL;
}

void async_io_observe(e_async_completion result, long)
{
	CHECK(SDL_GetCurrentThreadID() != main_thread);
	if (result == pause_on)
	{
		pause_on = NONE;
		SDL_SignalSemaphore(paused);
		CHECK(SDL_WaitSemaphoreTimeout(resume_worker, 5000));
	}
	if (result == _async_completion_retry)
		retries++;
	else
	{
		CHECK(result == _async_completion_done);
		completions++;
	}
}

/* Fixed pools do not use the general allocator or submit diagnostic files. */
c_normal_allocation *g_normal_allocation;
bool data_mine_tracking_event(e_data_mine_event) { abort(); }
void data_mine_upload_file(char const *, char const *) { abort(); }

/* This storage test never starts the font group. */
void font_reset(void) { CHECK(!utility_fonts[0].file); }

char temporary[256];
e_language get_current_language(void) { return _language_english; }
void system_debug_memory_internal(char const *, char const *file, long line)
{
	CHECK(line == 323 && SDL_strstr(file, "cache_files_windows.cpp"));
}

/* One test scenario containing the three bytes "abc" and its standard SHA-1 digest. */
static s_scenario_signature const k_scenario_signatures[] =
{
	{ "test", { { 0xa9, 0x99, 0x3e, 0x36, 0x47, 0x06, 0x81, 0x6a, 0xba, 0x3e,
		0x25, 0x71, 0x78, 0x50, 0xc2, 0x6c, 0x9c, 0xd0, 0xd8, 0x9d } } }
};
static char const *k_campaign_scenario_names[] = { "campaign" };

#include "tu_memset.inc"
#include "tu_reads.inc"
#include "tu_storage.inc"
#include "tu_state_files.inc"
#include "tu_campaign_load.h"

/* ---------- private code */

/* The pinned TU replay reads these fields from guest memory. */
static_assert(offsetof(scenario, structure_bsp_references) == 0x210);
static_assert(sizeof(scenario_structure_bsp_reference) == 68);
static_assert(offsetof(scenario_structure_bsp_reference, structure_bsp) == 16);
static_assert(offsetof(scenario_structure_bsp_reference, structure_lightmap) == 24);
static_assert(offsetof(tag_reference, index) == 4);

static_assert(sizeof(s_read_position_task) == sizeof(s_async_task));
static_assert(sizeof(s_copy_position_task) == sizeof(s_async_task));
static_assert(offsetof(s_cache_file_header, realtime_checksum) == 0x2D0);
static_assert(CACHE_FILE_PAGE_SIZE == 512 && sizeof(s_cache_file_header) == 2048);

enum { k_transfer_size = 0x40000 + CACHE_FILE_PAGE_SIZE };
static byte expected[k_transfer_size];

static void check_read(byte *buffer, char const *path, unsigned long offset, long size, long count)
{
	SDL_memset(buffer, 0xCC, sizeof(expected));
	SDL_memset(expected, 0xCC, sizeof(expected));
	if (path)
		CHECK(dvd_read(path, offset & 0x3FFFFFFF, expected, count));

	long volatile bytes = NONE;
	bool volatile done = true;
	retries = completions = errors = 0;
	CHECK(cache_file_read_ex(NONE, offset, size, buffer, &bytes, &done, _async_category_cache_misc,
		_async_priority_blocking_generic) != NONE);
	async_yield_until_done(&done, false);
	CHECK(done && bytes == count && completions == 1);
	CHECK(retries == (size > 0x40000 ? 1 : 0));
#ifdef DEBUG
	CHECK(errors == (path ? 0 : 1));
#else
	CHECK(!errors);
#endif
	CHECK(!SDL_memcmp(buffer, expected, sizeof(expected)) && !async_tasks_in_queue());
}

static void check_slot_header(s_cached_map_file const *file)
{
	s_cache_file_header disk;
	unsigned long bytes;
	CHECK(SetFilePointer(file->handle.handle, 0, NULL, FILE_BEGIN) == 0);
	CHECK(ReadFile(file->handle.handle, &disk, sizeof(disk), &bytes, NULL) && bytes == sizeof(disk));
	CHECK(!SDL_memcmp(&file->header, &disk, sizeof(disk)));
}

#include "tu_cache_copy.h"

#ifdef DEBUG
static void check_protection(byte *buffer)
{
	/* The final page of a two-part transfer must be checked before enqueue. */
	bool volatile done = true;
	CHECK(XPhysicalProtect(buffer + 0x40000, CACHE_FILE_PAGE_SIZE, PAGE_READONLY));
	expect_protection_fault = true;
	try
	{
		cache_file_read_ex(NONE, 0, k_transfer_size, buffer, NULL, &done, _async_category_cache_misc,
			_async_priority_blocking_generic);
		CHECK(false);
	}
	catch (int code)
	{
		CHECK(code == NONE && !expect_protection_fault && done && !async_tasks_in_queue());
	}
	CHECK(XPhysicalProtect(buffer + 0x40000, CACHE_FILE_PAGE_SIZE, PAGE_READWRITE));
}
#endif

static void check_map(byte *buffer, char const *scenario, Uint64 creation)
{
	char const *const paths[] = {
		scenario, "D:\\maps\\mainmenu.map", "D:\\maps\\shared.map", "D:\\maps\\single_player_shared.map"
	};
	e_map_file_index const slots[] = { _first_single_player_cached_map_file, _first_ui_cached_map_file,
		_first_multiplayer_shared_cached_map_file, _first_single_player_shared_cached_map_file };

	cache_file_globals.open_map_file_index = slots[0];
	for (unsigned long i = 0; i < NUMBEROF(slots); i++)
	{
		s_file_reference reference;
		s_file_last_modification_date date;
		CHECK(file_reference_create_from_path(&reference, paths[i], false) && file_exists(&reference));
		CHECK(file_get_last_modification_date(&reference, &date) && !SDL_memcmp(&date, &creation, sizeof(date)));

		s_file_handle &file = cached_map_file_get(slots[i])->handle;
		file.handle = CreateFileA(paths[i], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
		CHECK(file.handle != INVALID_HANDLE_VALUE);
	}
#ifdef DEBUG
	check_protection(buffer);
#endif
	for (unsigned long i = 0; i < NUMBEROF(paths); i++)
		check_read(buffer, paths[i], i << 30, sizeof(s_cache_file_header), sizeof(s_cache_file_header));

	check_read(buffer, scenario, CACHE_FILE_PAGE_SIZE, k_transfer_size, k_transfer_size);
	unsigned long size = GetFileSize(cached_map_file_get_handle(slots[0]).handle, NULL);
	CHECK(size != INVALID_FILE_SIZE && !(size % CACHE_FILE_PAGE_SIZE));
	check_read(buffer, scenario, size - CACHE_FILE_PAGE_SIZE, 2 * CACHE_FILE_PAGE_SIZE, CACHE_FILE_PAGE_SIZE);

	for (e_map_file_index slot : slots)
		CHECK(CloseHandle(cached_map_file_get_handle(slot).handle));

	/* Failed seek leaves the caller's count untouched. */
	check_read(buffer, NULL, 0, CACHE_FILE_PAGE_SIZE, NONE);
	for (e_map_file_index slot : slots)
		invalidate_file_handle(&cached_map_file_get(slot)->handle);
	cache_file_globals.open_map_file_index = k_no_cached_map_file_index;
}

/* Copy a range through the same TU callbacks used by the cache state machine. */
static void copy_block(s_cached_map_file *file, void *buffer, long offset, long size, bool short_read)
{
	e_async_category const category = _async_category_background_copy;
	e_async_priority const priority = _async_priority_background_loading;
	s_file_handle source;
	bool volatile done;
	CHECK(async_create_file(file->header.path.get_string(), FLAG(_permission_read_bit), _open_disposition_open_existing,
		FLAG(_file_flag_no_buffering_bit), category, priority, &source, &done) != NONE);
	async_yield_until_done(&done, false);
	CHECK(done && file_handle_is_valid(source) && !errors);

	/* The short fixture leaves only 1,536 bytes of the final 2,048 in the source. */
	long const chunk = 0x40000;
	long source_offset = offset;
	if (short_read)
	{
		CHECK(size == chunk + 4 * CACHE_FILE_PAGE_SIZE);
		CHECK(GetFileSize(source.handle, NULL) == offset + size);
		source_offset += CACHE_FILE_PAGE_SIZE;
	}

	long volatile copied = NONE;
	retries = completions = 0;
	expect_short_copy = short_read;
	CHECK(async_copy_position(source, file->handle, buffer, size, source_offset, offset, category, priority,
		&copied, &done) != NONE);
	async_yield_until_done(&done, false);
	expect_short_copy = false;
	CHECK(done && completions == 1 && copied == (short_read ? chunk : size));
	CHECK(retries == (short_read ? 2 : 2 * ((size - 1) / chunk) + 1));
#ifdef DEBUG
	CHECK(errors == (short_read ? 1 : 0));
	errors = 0;
#endif

	async_flush_file_blocking(file->handle, category);
	CHECK(async_close_file(source, category, priority, &done) != NONE);
	async_yield_until_done(&done, false);
	CHECK(done && completions == 3 && !errors && !async_tasks_in_queue());
}

static void read_block(void)
{
	/* Binary pipes stay local to the replay and its child process. */
#ifdef _WIN32
	CHECK(_setmode(_fileno(stdin), _O_BINARY) != NONE);
	CHECK(_setmode(_fileno(stdout), _O_BINARY) != NONE);
#endif
	long request[4];
	CHECK(fread(request, sizeof(request), 1, stdin) == 1);
	CHECK(request[0] >= 0 && request[0] < k_cached_map_files_count);
	e_map_file_index slot = (e_map_file_index)request[0];
	long offset = request[1], size = request[2];
	s_cached_map_file *file = cached_map_file_get(slot);
	CHECK(cache_map_file_is_loaded(slot));
	CHECK(offset >= (long)sizeof(s_cache_file_header) && size > 0 && size <= file->header.size);
	CHECK(offset <= file->header.size - size && !(offset % CACHE_FILE_PAGE_SIZE) && !(size % CACHE_FILE_PAGE_SIZE));

	CHECK(request[3] == 0 || request[3] == 1);
	CHECK(file->header.size <= cached_map_file_get_size(slot));
	unsigned long allocation = ((unsigned long)size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;
	void *buffer = XPhysicalAlloc(allocation, 0x61000, 0, PAGE_READWRITE);
	CHECK(buffer);
	copy_block(file, buffer, offset, size, request[3] != 0);
	SDL_memset(buffer, 0xCD, size);
	long volatile bytes = NONE;
	bool volatile done = true;
	CHECK(async_read_position(file->handle, buffer, size, offset, _async_category_cache_misc,
		_async_priority_blocking_generic, &bytes, &done) != NONE);
	async_yield_until_done(&done, false);
	CHECK(done && bytes == size && !errors && !async_tasks_in_queue());
	CHECK(fwrite(buffer, 1, bytes, stdout) == bytes && !fflush(stdout));
	CHECK(XPhysicalFree(buffer));
}

static void check_slots(void)
{
	CHECK(!async_tasks_in_queue() && !retries && !errors);
	CHECK(cache_file_globals.open_map_file_index == k_no_cached_map_file_index);
	s_cache_file_header empty;
	SDL_memset(&empty, 0, sizeof(empty));
	for (e_map_file_index i = k_first_cached_map_file; i < k_cached_map_files_count; i++)
	{
		s_cached_map_file *file = cached_map_file_get(i);
		CHECK(file_handle_is_valid(file->handle));
		CHECK(GetFileSize(file->handle.handle, NULL) == cached_map_file_get_size(i));
		bool loaded = cache_map_file_is_loaded(i);
		if (loaded)
			check_slot_header(file);
		else
			CHECK(!SDL_memcmp(&file->header, &empty, sizeof(empty)));
		putchar(loaded ? '1' : '0');
	}
	printf(" %ld\n", completions);
}

static void check_preferences(char const *operation)
{
	if (!SDL_strcmp(operation, "unavailable"))
	{
		CHECK(!preferences_key_initialize());
		return;
	}
	CHECK(preferences_key_initialize());
	CHECK(!secure_signature_process_begin(1 << _secure_signature_content_bit));
	CHECK(!secure_signature_process_begin(1 << _secure_signature_save_game_bit));
	global_preferences_initialize();
	long solo, coop;
	global_preferences_get_last_campaign_difficulty(&solo);
	global_preferences_get_last_campaign_difficulty_coop(&coop);
	if (!SDL_strcmp(operation, "defaults"))
	{
		CHECK(global_preferences_get_last_language() == _language_invalid);
		CHECK(global_preferences_get_last_font_language() == _language_invalid);
		CHECK(!global_preferences_get_build_number());
		CHECK(solo == _campaign_difficulty_level_normal && coop == _campaign_difficulty_level_normal);

		/* Hold completion of the solo write while co-op changes. */
		global_preferences_flush();
		pause_worker_on(_async_completion_done);
		global_preferences_set_last_campaign_difficulty(_campaign_difficulty_level_hard);
		global_preferences_update();
		CHECK(SDL_WaitSemaphoreTimeout(paused, 5000));
		global_preferences_set_last_campaign_difficulty_coop(_campaign_difficulty_level_impossible);
		global_preferences_update();
		CHECK(async_tasks_in_queue() == 1);
		SDL_SignalSemaphore(resume_worker);
		global_preferences_initialize();
		global_preferences_get_last_campaign_difficulty_coop(&coop);
		CHECK(coop == _campaign_difficulty_level_impossible);
	}
	else if (!SDL_strcmp(operation, "reload"))
		CHECK(solo == _campaign_difficulty_level_hard && coop == _campaign_difficulty_level_impossible);
	else
	{
		CHECK(global_preferences_get_last_language() == _language_english);
		CHECK(global_preferences_get_build_number() == BUILD_NUMBER);
		if (!SDL_strcmp(operation, "language"))
			global_preferences_set_last_language(_language_japanese);
		else
		{
			CHECK(!SDL_strcmp(operation, "build"));
			global_preferences_set_build_number(BUILD_NUMBER - 1);
		}
	}
	global_preferences_flush();
	if (paused)
		dispose_worker_pause();
	CHECK(!async_tasks_in_queue() && !retries && !errors);
}

static void check_temporary_slot(void)
{
	auto open_slot = [](char const *path)
	{
		return CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_FLAG_NO_BUFFERING, NULL);
	};
	HANDLE file = open_slot("n:\\cache004.map");
	CHECK(file != INVALID_HANDLE_VALUE && !GetFileSize(file, NULL));
	CHECK(open_slot("N:/CACHE004.MAP") == INVALID_HANDLE_VALUE);
	CHECK(open_slot("z:\\cache004.map") == INVALID_HANDLE_VALUE);
	CHECK(!DeleteFileA("N:/CACHE004.MAP"));
	unsigned long count;
	CHECK(WriteFile(file, "A", 1, &count, NULL) && count == 1 && CloseHandle(file));
	file = open_slot("N:/CACHE004.MAP");
	char data;
	CHECK(file != INVALID_HANDLE_VALUE && GetFileSize(file, NULL) == 1);
	CHECK(ReadFile(file, &data, 1, &count, NULL) && count == 1 && data == 'A');
	CHECK(CloseHandle(file) && DeleteFileA("n:\\cache004.map"));
	file = open_slot("n:\\cache004.map");
	CHECK(file != INVALID_HANDLE_VALUE && !GetFileSize(file, NULL) && CloseHandle(file));
}

/* Count only game state resizes. The worker publishes completion before the caller checks the count. */
static long fail_resize;

bool test_utility_file_resize(FILE *file, unsigned long size)
{
	if (size == k_game_state_temporary_storage_file_size && fail_resize)
	{
		CHECK(SDL_GetCurrentThreadID() != main_thread);
		fail_resize--;
		if (!fail_resize)
			return false;
	}
	return utility_file_resize(file, size);
}

static void check_game_state_open_failure(void)
{
	physical_memory_stage_push(_memory_stage_game_initialize);
	game_state_allocate_buffer(0x3BE000, 0x40000);
	try
	{
		game_state_create_or_open_file();
		CHECK(false);
	}
	catch (std::runtime_error const &)
	{
		CHECK(!xbox_game_state_globals.file_open && !async_tasks_in_queue());
		for (s_file_handle file : xbox_game_state_globals.files)
			CHECK(!file_handle_is_valid(file));
	}
	game_state_free_buffer();
	physical_memory_stage_pop(_memory_stage_game_initialize);
}

class c_failed_menu_allocation : public c_allocation_base
{
public:
	void *ALLOCATE(unsigned int size, char const *, long, char const *, char const *, char const *) override
	{
		CHECK(size == sizeof(s_saved_game_files_main_menu_globals));
		return NULL;
	}

	void DEALLOCATE(void *, char const *, long) override { abort(); }
};

static void check_saved_game_memory(bool mounted)
{
	static_assert(sizeof(s_saved_game_files_main_menu_globals) == 442112);
	s_saved_game_files_globals &state = g_saved_game_files_globals;
	if (!mounted)
		expected_storage_error = "failed to find/create '%s' directory";
	saved_game_files_initialize();
	CHECK(!expected_storage_error && state.initialized && game_variant_globals.initialized);
	CHECK(state.async_io_complete && state.saved_game_file_metadata_update_done);
	CHECK(!state.memory_initialized_for_game && !state.cached_saved_game_files_valid);
	CHECK(state.saved_game_defaults_index == NONE && state.saved_game_file_index_salt == 123);

	c_failed_menu_allocation failed;
	try
	{
		saved_game_files_memory_initialize_internal(&failed);
		CHECK(false);
	}
	catch (std::bad_alloc const &)
	{
		CHECK(!g_saved_game_main_menu_globals && state.saved_game_file_index_salt == 123);
	}

	e_map_memory_configuration const modes[] =
	{
		_map_memory_configuration_none, _map_memory_configuration_multiplayer,
		_map_memory_configuration_online_campaign, _map_memory_configuration_online_coop_campaign,
		_map_memory_configuration_campaign, _map_memory_configuration_coop_campaign,
		_map_memory_configuration_multiplayer
	};
	long remaining = physical_memory_get_remaining();
	long menu_size = physical_memory_round_up_allocation_size(sizeof(s_saved_game_files_main_menu_globals));
	long salt = 123;
	for (e_map_memory_configuration mode : modes)
	{
		physical_memory_stage_push(_memory_stage_map_configuration);
		saved_game_files_memory_initialize(mode);
		CHECK(state.memory_initialized_for_game);
		if (mode == _map_memory_configuration_multiplayer)
		{
			CHECK(g_saved_game_main_menu_globals && g_saved_game_main_menu_globals->saved_game_file_index_salt == salt);
			CHECK(physical_memory_get_remaining() == remaining - menu_size);
			CHECK(state.memory_units_dirty.test(_memory_unit_hard_drive));
			state.memory_units_dirty.set(_memory_unit_hard_drive, false);
			salt++;
		}
		else
			CHECK(!g_saved_game_main_menu_globals && physical_memory_get_remaining() == remaining);
		CHECK(state.saved_game_file_index_salt == salt);
		saved_game_files_memory_dispose();
		CHECK(!g_saved_game_main_menu_globals && !state.memory_initialized_for_game);
		CHECK(state.cached_saved_game_files_valid == (salt > 123));
		CHECK(!physical_memory_get_next_journal_entry(_memory_stage_map_configuration, NULL));
		physical_memory_stage_pop(_memory_stage_map_configuration);
		CHECK(physical_memory_get_remaining() == remaining);
	}
	saved_game_files_dispose();
	CHECK(!state.initialized && !game_variant_globals.initialized && !async_tasks_in_queue());
}

static void check_game_state_files(bool mounted)
{
	s_xbox_game_state_globals &state = xbox_game_state_globals;
	char const *paths[] = { "N:\\SAVEGAME0.BIN", "N:\\SAVEGAME1.BIN" };
	static_assert(NUMBEROF(paths) == NUMBER_OF_SAVED_GAME_FILES);
	physical_memory_initialize();

	for (short i = 0; i < NUMBER_OF_SAVED_GAME_FILES; i++)
	{
		/* First hold this slot open, then let the worker open it and reject the resize. */
		HANDLE held = CreateFileA(paths[i], GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
		CHECK(held != INVALID_HANDLE_VALUE);
		check_game_state_open_failure();
		unsigned long count;
		byte marker = 0x41 + i;
		CHECK(WriteFile(held, &marker, 1, &count, NULL) && count == 1);
		CHECK(SetEndOfFile(held) && CloseHandle(held));

		fail_resize = i + 1;
		check_game_state_open_failure();
		CHECK(!fail_resize);
		HANDLE reopened = CreateFileA(paths[i], GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
		CHECK(reopened != INVALID_HANDLE_VALUE && GetFileSize(reopened, NULL) == 1);
		byte data;
		CHECK(ReadFile(reopened, &data, 1, &count, NULL) && count == 1 && data == marker);
		CHECK(CloseHandle(reopened));
	}

	physical_memory_stage_push(_memory_stage_game_initialize);
	void *buffer = game_state_allocate_buffer(0x3BE000, 0x40000);
	CHECK(buffer && state.buffer == buffer && state.buffer_size == 0x3FE000);
	game_state_create_or_open_file();
	CHECK(state.file_open && !async_tasks_in_queue());
	for (s_file_handle file : state.files)
		CHECK(file_handle_is_valid(file) && GetFileSize(file.handle, NULL) == 0x40B000);
	CHECK(CreateFileA(paths[1], GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL) == INVALID_HANDLE_VALUE);

	check_saved_game_memory(mounted);

	/* Exercise the blocking fallback and a snapshot that outlives the live data. */
	allow_sound_idle = true;
	for (short i = 0; i < NUMBER_OF_SAVED_GAME_FILES; i++)
	{
		CHECK(!game_state_file_is_valid(i));
		allow_save_copy = i == 1;
		if (allow_save_copy)
			pause_worker_on(_async_completion_retry);
		SDL_memset(buffer, 0x51 + i, state.buffer_size);
		game_state_write_to_file(i);
		if (allow_save_copy)
		{
			CHECK(SDL_WaitSemaphoreTimeout(paused, 5000));
			CHECK(state.stolen_buffer && !xbox::async_test_completion_flag(&state.write_done));
		}
		else
			CHECK(!state.stolen_buffer && state.file_valid_for_read[i]);
		SDL_memset(buffer, 0, state.buffer_size);
		if (allow_save_copy)
			SDL_SignalSemaphore(resume_worker);
		CHECK(game_state_file_is_valid(i) && !state.stolen_buffer);
		if (allow_save_copy)
			dispose_worker_pause();
	}
	for (short i = 0; i < NUMBER_OF_SAVED_GAME_FILES; i++)
	{
		CHECK(game_state_read_from_file(i));
		for (long offset = 0; offset < state.buffer_size; offset++)
			CHECK(((byte *)buffer)[offset] == 0x51 + i);
	}
	allow_sound_idle = false;
	game_state_write_to_file(0);
	CHECK(state.stolen_buffer);
	game_state_free_buffer();
	game_state_close_file();
	CHECK(!state.stolen_buffer && !state.file_valid_for_read[0] && !state.file_valid_for_read[1]);
	allow_save_copy = false;
	CHECK(!state.file_open && !state.buffer_allocated && !state.buffer && !state.buffer_size);
	CHECK(!async_tasks_in_queue());
	for (s_file_handle file : state.files)
		CHECK(!file_handle_is_valid(file));
	physical_memory_stage_pop(_memory_stage_game_initialize);
	physical_memory_dispose();
}

static void check_saved_game_signatures(void)
{
	/* TU can leave a request open while another callback runs. */
	byte data[480] = {};
	data[sizeof(data) - 1] = 1;
	s_secure_signature expected, header;
	CHECK(native_record_signature(sizeof(data), data, &expected));
	CHECK(native_record_signature(16, data, &header));
	CHECK(XCalculateSignatureBegin(~0UL) == INVALID_HANDLE_VALUE);
	HANDLE first = XCalculateSignatureBegin(0);
	HANDLE second = XCalculateSignatureBegin(XCALCSIG_FLAG_NON_ROAMABLE);
	CHECK(first != INVALID_HANDLE_VALUE && second != INVALID_HANDLE_VALUE && first != second);
	CHECK(XCalculateSignatureUpdate(first, data, 16) == ERROR_SUCCESS);
	CHECK(XCalculateSignatureUpdate(second, data, 16) == ERROR_SUCCESS);
	CHECK(XCalculateSignatureUpdate(first, data + 16, sizeof(data) - 16) == ERROR_SUCCESS);
	XCALCSIG_SIGNATURE signature;
	CHECK(XCalculateSignatureEnd(first, &signature) == ERROR_SUCCESS);
	CHECK(!SDL_memcmp(&signature, &expected, sizeof(expected)));
	CHECK(XCalculateSignatureEnd(first, NULL) == ERROR_INVALID_HANDLE);
	CHECK(XCalculateSignatureEnd(second, &signature) == ERROR_SUCCESS);
	CHECK(!SDL_memcmp(&signature, &header, sizeof(header)));

	HANDLE cancelled = XCalculateSignatureBegin(0);
	CHECK(cancelled != INVALID_HANDLE_VALUE && XCalculateSignatureEnd(cancelled, NULL) == ERROR_SUCCESS);
	CHECK(XCalculateSignatureUpdate(cancelled, data, 1) == ERROR_INVALID_HANDLE);
	HANDLE failed = XCalculateSignatureBegin(0);
	CHECK(failed != INVALID_HANDLE_VALUE && XCalculateSignatureUpdate(failed, NULL, 1) != ERROR_SUCCESS);
	s_secure_signature unchanged = expected;
	CHECK(XCalculateSignatureEnd(failed, &unchanged) != ERROR_SUCCESS);
	CHECK(!SDL_memcmp(&unchanged, &expected, sizeof(expected)));
}

static void check_scenario_digest(bool persistent)
{
	CHECK(XCalculateSignatureGetSize(XCALCSIG_FLAG_DIGEST) == sizeof(s_secure_signature));
	CHECK(XCalculateSignatureBegin(XCALCSIG_FLAG_DIGEST | XCALCSIG_FLAG_NON_ROAMABLE) == INVALID_HANDLE_VALUE);
	scenario_ignore_failures_disable();
	cache_file_verification_initialize("test");
	cache_file_verification_update("a", 1);
	if (persistent)
		check_saved_game_signatures();
	cache_file_verification_update("bc", 2);
	cache_file_verification_finish();
	s_scenario_verification_failure failure;
	CHECK(cache_file_verify_scenario_signature(&failure));
	cache_file_verification_dispose();

	cache_file_verification_initialize("test");
	cache_file_verification_update("abd", 3);
	cache_file_verification_finish();
	CHECK(!cache_file_verify_scenario_signature(&failure));
	CHECK(failure.reason == _scenario_verification_modified && !SDL_strcmp(failure.scenario_name, "test"));
	cache_file_verification_dispose();

	cache_file_verification_initialize("test");
	HANDLE cancelled = g_scenario_verification_data.signature_handle;
	CHECK(cancelled != INVALID_HANDLE_VALUE);
	cache_file_verification_dispose();
	CHECK(XCalculateSignatureEnd(cancelled, NULL) == ERROR_INVALID_HANDLE);

	/* Simulate loss of the provider between two reads. */
	cache_file_verification_initialize("test");
	cache_file_verification_update("a", 1);
	CHECK(XCalculateSignatureEnd(g_scenario_verification_data.signature_handle, NULL) == ERROR_SUCCESS);
	cache_file_verification_update("bc", 2);
	cache_file_verification_finish();
	CHECK(!cache_file_verify_scenario_signature(&failure));
	CHECK(failure.reason == _scenario_verification_secure_api_failure);
	cache_file_verification_dispose();
}

static void check_preference_mount(char const *directory, long expected, long difficulty)
{
	CHECK(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "OPENH2_UTILITY_ROOT", directory, true));
	CHECK(shell_platform_mount());
	s_file_reference index;
	CHECK(file_reference_create_from_path(&index, "n:\\sgf", true) && !file_exists(&index));
	CHECK(XMountSecondaryUtilityDrive() == (*directory != 0));
	CHECK(file_exists(&index) == (*directory != 0));
	if (!*directory)
	{
		CHECK(XCalculateSignatureBegin(0) == INVALID_HANDLE_VALUE);
		check_temporary_slot();
	}
	check_scenario_digest(*directory != 0);
	async_initialize();
	check_game_state_files(*directory != 0);
	global_preferences_initialize();
	long solo;
	global_preferences_get_last_campaign_difficulty(&solo);
	CHECK(solo == expected);

	if (difficulty != NONE)
	{
		global_preferences_flush();
		global_preferences_set_last_campaign_difficulty(difficulty);
		global_preferences_update();
		global_preferences_get_last_campaign_difficulty(&solo);
		CHECK(solo == difficulty);
	}
	/* Let shutdown retire the queued update before releasing the old drive. */
	HANDLE pending = XCalculateSignatureBegin(0);
	CHECK((pending != INVALID_HANDLE_VALUE) == (*directory != 0));
	HANDLE scenario = XCalculateSignatureBegin(XCALCSIG_FLAG_DIGEST);
	CHECK(scenario != INVALID_HANDLE_VALUE);
	async_dispose();
	shell_platform_unmount();
	CHECK(XCalculateSignatureEnd(pending, NULL) == ERROR_INVALID_HANDLE);
	CHECK(XCalculateSignatureEnd(scenario, NULL) == ERROR_INVALID_HANDLE);
	CHECK(XCalculateSignatureBegin(XCALCSIG_FLAG_DIGEST) == INVALID_HANDLE_VALUE);
	CHECK(!dvd_file_count() && !utility_saved_games_directory("n:\\sgf"));
}

/* Profile transfers must never fall through to the generic file calls. */
bool file_open(s_file_reference *, unsigned long, unsigned long *) { abort(); }
bool file_close(s_file_reference *) { abort(); }
bool file_set_eof(s_file_reference *, unsigned long) { abort(); }
bool file_read(s_file_reference *, unsigned long, bool, void *) { abort(); }
bool file_write(s_file_reference *, unsigned long, void const *) { abort(); }
bool file_read_from_position(s_file_reference *, unsigned long, unsigned long, bool, void *) { abort(); }
bool file_write_to_position(s_file_reference *, unsigned long, unsigned long, void const *) { abort(); }

/* Only the generated creation fixture supplies substitute image bytes.
   The mounted disc checks always use the production resource reader. */
static bool generated_image;
static byte const *expected_image;
static long image_operations;

static bool image_read(byte (&image)[k_metadata_image_size])
{
	if (!generated_image)
		return read_game_variant_metadata_image(image);
	for (long i = 0; i < k_metadata_image_size; i++)
		image[i] = (byte)i;
	return true;
}

static bool image_write(char const *path, e_saved_game_file_type type, byte const (&image)[k_metadata_image_size])
{
	image_operations++;
	if (!expected_image)
		return write_game_variant_metadata_image(path, type, image);
	CHECK(image_operations == 1 && !SDL_strcmp(path, "u:\\000000000001\\SaveImage.xbx"));
	CHECK(!SDL_memcmp(image, expected_image, sizeof(image)));
	return true;
}

#define read_game_variant_metadata_image image_read
#define write_game_variant_metadata_image image_write
#include "tu_metadata.inc"
#undef write_game_variant_metadata_image
#undef read_game_variant_metadata_image

static void check_variant_image(char const *source)
{
	/* Exercise a positive digest comparison on hosts without the disc. */
	byte sample[] = { 'a', 'b', 'c' };
	static byte const sha256[32] =
	{
		0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA, 0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23,
		0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C, 0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD
	};
	CHECK(dvd_resource_matches(sample, sizeof(sample), sha256));

	byte image[k_metadata_image_size];
	bool found = read_game_variant_metadata_image(image);
	if (!SDL_strcmp(source, "retail"))
		CHECK(found);
	else if (!SDL_strcmp(source, "changed"))
		CHECK(!found && SDL_strstr(SDL_GetError(), "Cannot verify the game variant image"));
	else
		CHECK(!SDL_strcmp(source, "missing") && !found && SDL_strstr(SDL_GetError(), "Invalid read range"));

	for (long i = 0; i < k_number_of_saved_game_file_types; i++)
	{
		e_saved_game_file_type type = (e_saved_game_file_type)i;
		bool variant = type != _saved_game_file_type_player_profile && type != _saved_game_file_type_playlist;
		expected_image = variant && found ? image : NULL;
		image_operations = 0;
		CHECK(saved_game_create_metadata_image("u:\\000000000001\\", type) == (!variant || found));
		CHECK(image_operations == (expected_image ? 1 : 0));
	}
	expected_image = NULL;
}

static void check_saved_game_checksum(void)
{
	static_assert(sizeof(s_saved_game_checksum) == 20);
	byte record[sizeof(s_saved_game_checksum) + sizeof(s_player_profile)] = {};
	record[sizeof(record) - 1] = 1;
	saved_game_generate_checksum(record, sizeof(record));
	CHECK(saved_game_verify_checksum(record, sizeof(record)));
	record[sizeof(record) - 1] = 2;
	CHECK(!saved_game_verify_checksum(record, sizeof(record)));
	record[0] = 0x5A;
	saved_game_generate_checksum(record, sizeof(s_saved_game_checksum) - 1);
	CHECK(record[0] == 0x5A && !saved_game_verify_checksum(record, sizeof(s_saved_game_checksum)));
}

static void check_playlist_lookup(wchar_t const *name, long profile_index)
{
	/* A player and a local playlist can share a display name. */
	long index = profile_index;
	CHECK(!playlist_get_by_name(name, NULL, &index) && index == NONE);
	CHECK(saved_game_file_size(_saved_game_file_type_playlist) == sizeof(s_game_variant_playlist));

	s_enumerated_saved_game_file file = {};
	file.type = _saved_game_file_type_playlist;
	file.display_name.set(name);
	long slot;
	CHECK(append_cached_saved_game_file_entry(_memory_unit_hard_drive, &file, &slot));
	CHECK(playlist_get_by_name(name, NULL, &index));
	CHECK(type_from_saved_game_file_index(index) == file.type);
	CHECK(enumerated_index_from_saved_game_file_index(index) == slot);
	long player;
	CHECK(player_profile_get_by_name(name, NULL, &player) && player == profile_index);
	remove_cached_saved_game_file_entry(index);
	CHECK(!playlist_get_by_name(name, NULL, &index) && index == NONE);
}

static void check_playlist_read(char const *operation)
{
	physical_memory_stage_push(_memory_stage_map_configuration);
	saved_game_files_memory_initialize(_map_memory_configuration_multiplayer);
	saved_game_files_initialize_from_main_menu(1);
	saved_game_files_make_up_to_date();
	CHECK(is_player_playlist_path("U:\\000000000001\\PLAYLIST"));
	CHECK(!is_player_playlist_path("u:\\000000000001\\playlist.bak"));
	CHECK(!is_player_variant_path("u:\\000000000001\\playlist"));

	wchar_t const *name = L"Test \u03A9";
	long profile, index;
	CHECK(player_profile_get_by_name(name, NULL, &profile));
	CHECK(playlist_get_by_name(name, NULL, &index) && index != profile);
	CHECK(type_from_saved_game_file_index(index) == _saved_game_file_type_playlist);
	static s_game_variant_playlist playlist;
	static byte untouched[sizeof(playlist)];
	SDL_memset(&playlist, 0xA5, sizeof(playlist));
	SDL_memset(untouched, 0xA5, sizeof(untouched));
	s_saved_game_io_completion read = {};
	CHECK(saved_game_file_read_nonblocking(index, &playlist, sizeof(playlist) - 1, &read));
	async_yield_until_done(&read.done, false);
	CHECK(!read.success && read.error == _saved_game_file_error_unknown);
	CHECK(!SDL_memcmp(&playlist, untouched, sizeof(playlist)));

	allow_sound_idle = true;
	long found;
	if (!SDL_strcmp(operation, "playlist-damaged"))
	{
		CHECK(saved_game_file_read_nonblocking(index, &playlist, sizeof(playlist), &read));
		async_yield_until_done(&read.done, false);
		CHECK(!read.success && read.error == _saved_game_file_error_corrupt);
		CHECK(!playlist_get_by_name(name, &playlist, &found) && found == NONE);
		CHECK(saved_game_files_get_last_error() == _saved_game_file_error_corrupt);
		CHECK(!SDL_memcmp(&playlist, untouched, sizeof(playlist)));
	}
	else
	{
		CHECK(playlist_get_by_name(name, &playlist, &found) && found == index);
		CHECK(!ustricmp(playlist.name, name));
		long count = !SDL_strcmp(operation, "playlist-empty") ? 0 : k_maximum_playlist_entries;
		CHECK(playlist.number_of_entries == count);
		for (long i = 0; i < count; i++)
		{
			s_game_variant_playlist_entry const &entry = playlist.entry[i];
			CHECK(entry.map_id == i + 1 && entry.variant.game_engine_index == _game_engine_type_slayer);
			CHECK(!ustricmp(entry.map_names[k_playlist_entry_map_name_count - 1].name, L"Map"));
			CHECK(!ustricmp(entry.variant.name, L"Slayer"));
		}
	}
	allow_sound_idle = false;
	saved_game_files_memory_dispose();
	physical_memory_stage_pop(_memory_stage_map_configuration);
}

static void check_tracked_profile(s_player_profile const &expected)
{
	long index = NONE;
	e_map_memory_configuration const modes[] =
	{
		_map_memory_configuration_multiplayer,
		_map_memory_configuration_campaign,
		_map_memory_configuration_multiplayer
	};
	for (e_map_memory_configuration mode : modes)
	{
		physical_memory_stage_push(_memory_stage_map_configuration);
		saved_game_files_memory_initialize(mode);
		if (mode == _map_memory_configuration_multiplayer)
		{
			saved_game_files_make_up_to_date();
			saved_game_files_make_up_to_date();
			long indices[2];
			word count = NUMBEROF(indices);
			player_profiles_enumerate_available_to_controller(k_any_controller, &count, indices, false);
			CHECK(count == 1);
			check_playlist_lookup(expected.name, indices[0]);
			if (index == NONE)
			{
				CHECK(indices[0] == (123L << _saved_game_file_index_salt_first_bit));
				index = indices[0];
				saved_game_files_add_tracked_saved_game(index);
			}
			else
			{
				CHECK(indices[0] == (124L << _saved_game_file_index_salt_first_bit));
				index = saved_game_files_refresh_tracked_saved_game(index);
				CHECK(index == indices[0]);
			}
			saved_game_files_dirty_tracked_files();
		}
		else
			CHECK(!g_saved_game_main_menu_globals && g_saved_game_files_globals.cached_saved_game_files_valid);

		wchar_t name[k_saved_game_file_display_name_length];
		CHECK(!ustrncmp(saved_game_file_get_display_name(index, name), expected.name, NUMBEROF(name)));
		s_player_profile profile = {};
		s_saved_game_io_completion read = {};
		CHECK(saved_game_file_read_nonblocking(index, &profile, sizeof(profile), &read));
		async_yield_until_done(&read.done, false);
		CHECK(read.done && read.success && read.error == _saved_game_file_error_none);
		CHECK(!SDL_memcmp(&profile, &expected, sizeof(profile)));
		saved_game_files_memory_dispose();
		physical_memory_stage_pop(_memory_stage_map_configuration);
	}
	saved_game_files_remove_tracked_saved_game(index);
	CHECK(g_saved_game_files_globals.cached_saved_game_files.empty());
}

static void check_campaign_header(long index, long other, bool valid)
{
	static_assert(sizeof(game_state_header) == 0x1288 && k_game_state_file_size == 0x3FE000);
	CHECK(game_state_persistent_storage_exists(index) && !game_state_persistent_storage_exists(other));
	c_static_string<256> path;
	CHECK(saved_game_file_get_auxilary_file_path(index, &path));
	HANDLE file = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_ALWAYS, 0, NULL);
	CHECK(file != INVALID_HANDLE_VALUE);
	unsigned long written;
	CHECK(!SetEndOfFile(file) && !WriteFile(file, "x", 1, &written, NULL) && !written);
	CHECK(!FlushFileBuffers(file) && CloseHandle(file));

	byte header[k_maximum_game_state_header_size] = {};
	s_saved_game_io_completion read = {};

	CHECK(game_state_read_persistent_storage_header_nonblocking(other, header, &read));
	async_yield_until_done(&read.done, false);
	CHECK(!read.success && !read.progress && !retries && !game_state_persistent_storage_exists(other));

	/* Cancel between the header and body, then reopen the same record. */
	pause_worker_on(_async_completion_retry);
	CHECK(game_state_read_persistent_storage_header_nonblocking(index, header, &read));
	CHECK(SDL_WaitSemaphoreTimeout(paused, 5000) && !read.done && !read.success);
	CHECK(read.progress > 0 && read.progress < 1);
	read.cancel = true;
	SDL_SignalSemaphore(resume_worker);
	async_yield_until_done(&read.done, false);
	dispose_worker_pause();
	CHECK(!read.success && retries == 1);
	retries = 0;

	SDL_memset(header, 0, sizeof(header));
	CHECK(game_state_read_persistent_storage_header_nonblocking(index, header, &read));
	async_yield_until_done(&read.done, false);
	CHECK(read.success == valid && read.progress == 1.0f && read.error == _saved_game_file_error_unknown);
	/* TU yields once for the header and after each chunk of the body. */
	long chunk = async_get_buffer_size();
	CHECK(chunk == 0x8000 && retries == 1 + (k_game_state_file_size - sizeof(game_state_header) + chunk - 1) / chunk);
	retries = 0;
	for (long i = 0; i < k_maximum_game_state_header_size; i++)
		CHECK(header[i] == (i < sizeof(game_state_header) ? 0x51 : 0));

	/* The native snapshot reads the header and body into one staging buffer. */
	static byte buffer[k_game_state_file_size];
	CHECK(saved_game_file_read_auxilary_data_nonblocking(index, buffer, sizeof(game_state_header),
		buffer + sizeof(game_state_header), sizeof(buffer) - sizeof(game_state_header), &read));
	async_yield_until_done(&read.done, false);
	CHECK(read.success == valid && read.progress == 1.0f && retries == 2);
	retries = 0;
	if (valid)
		CHECK(!SDL_memcmp(header, buffer, sizeof(game_state_header)) && buffer[sizeof(buffer) - 1] == 0x62);
}

static void check_preferred_profiles(char const *operation)
{
	bool missing = !SDL_strcmp(operation, "select-missing");
	bool corrupt = !SDL_strcmp(operation, "select-corrupt");
	bool save_names = !SDL_strcmp(operation, "create-other");
	bool campaign = !SDL_strcmp(operation, "select-campaign");
	bool damaged = !SDL_strcmp(operation, "select-damaged-campaign");
	CHECK(campaign || damaged || save_names || missing || corrupt || !SDL_strcmp(operation, "select"));
	global_preferences_initialize();
	if (save_names)
	{
		global_preferences_set_last_used_player_profile(_controller0, L"test \u03A9");
		global_preferences_set_last_used_player_profile(_controller1, L"Other");
		global_preferences_flush();
	}

	physical_memory_stage_push(_memory_stage_map_configuration);
	saved_game_files_memory_initialize(_map_memory_configuration_multiplayer);
	if (missing)
		expected_storage_error = "unrecognized saved game file in '%s'";
	saved_game_files_make_up_to_date();
	CHECK(!expected_storage_error);

	/* A saved name resolves an index before the game reads any settings. */
	long first = 0, second = NONE;
	if (missing)
		expected_storage_error = "failed to retrieve preferred player profile!!!";
	global_preferences_get_last_used_player_profile(_controller0, &first);
	CHECK(!expected_storage_error && (first == NONE) == missing);
	global_preferences_get_last_used_player_profile(_controller1, &second);
	CHECK(second != NONE && first != second);
	if (campaign || damaged)
		check_campaign_header(first, second, campaign);

	allow_sound_idle = true;
	s_player_profile other = {};
	CHECK(player_profile_get(second, &other));
	CHECK(!ustricmp(other.name, L"Other") && other.controller_settings.look_sensitivity == 7);
	s_player_profile profile = other;
	long index = second;
	CHECK(!player_profile_get_by_name(L"Unknown", &profile, &index));
	CHECK(index == NONE && !SDL_memcmp(&profile, &other, sizeof(profile)));

	/* TU fixes up the existing profile after a failed transfer. */
	if (corrupt)
		profile.name[k_maximum_player_profile_name_length - 1] = L'X';
	index = second;
	CHECK(player_profile_get_by_name(L"test \u03A9", &profile, &index) == (!corrupt && !missing));
	if (corrupt || missing)
		CHECK(index == NONE && !SDL_memcmp(&profile, &other, sizeof(profile)));
	else
	{
		CHECK(index == first && !ustricmp(profile.name, L"Test \u03A9"));
		CHECK(profile.controller_settings.look_sensitivity == 8);
	}

	e_saved_game_file_error error = corrupt ? _saved_game_file_error_corrupt : _saved_game_file_error_none;
	CHECK(saved_game_files_get_last_error() == error);
	CHECK(player_profile_get_by_name(L"Other", &profile, &index));
	CHECK(index == second && !SDL_memcmp(&profile, &other, sizeof(profile)));
	CHECK(saved_game_files_get_last_error() == error);
	saved_game_files_reset_last_error();
	CHECK(saved_game_files_get_last_error() == _saved_game_file_error_none);
	allow_sound_idle = false;
	saved_game_files_memory_dispose();
	physical_memory_stage_pop(_memory_stage_map_configuration);
}

static bool check_profile_record(char const *path, char const *operation, s_player_profile &expected)
{
	bool other = !SDL_strcmp(operation, "create-other");
	bool campaign = !SDL_strcmp(operation, "campaign-collision");
	bool collision = campaign || !SDL_strcmp(operation, "collision");
	bool create = collision || other || !SDL_strcmp(operation, "create");
	bool replace = !SDL_strcmp(operation, "replace");
	bool corrupt = !SDL_strcmp(operation, "corrupt");
	bool missing = !SDL_strcmp(operation, "missing");
	CHECK(create || replace || corrupt || missing || !SDL_strcmp(operation, "read"));

	s_enumerated_saved_game_file file = {};
	file.type = _saved_game_file_type_player_profile;
	char directory[20];
	CHECK(XCreateSaveGame("u:\\", other ? L"Profile: Other" : L"Profile: Test \u03A9", create ? CREATE_NEW : OPEN_EXISTING,
		0, directory, sizeof(directory)) == ERROR_SUCCESS);
	file.directory_path.set(directory);
	c_static_string<256> full;
	CHECK(get_saved_game_full_path(file.directory_path, file.type, &full));
	s_file_reference saved_game_file;
	CHECK(file_reference_create_from_path(&saved_game_file, full, false));
	CHECK(file_exists(&saved_game_file) == (!create && !missing));

	ustrnzcpy(expected.name, other ? L"Other" : L"Test \u03A9", k_maximum_player_profile_name_length);
	expected.controller_settings.look_sensitivity = replace || create ? 7 : 8;
	e_saved_game_file_error error = corrupt ? _saved_game_file_error_corrupt :
		(missing ? _saved_game_file_error_unknown : _saved_game_file_error_none);
	if (create)
	{
		CHECK(file_create(&saved_game_file));
		if (collision)
		{
			/* The chosen slot is occupied before the first queued write. */
			char *occupied;
			CHECK(SDL_asprintf(&occupied, "%s/%.12s.%s", path, directory + 3, campaign ? "auxilary.bin" : "name") > 0);
			CHECK(private_file_publish(occupied, "busy", 4, false));
			SDL_free(occupied);
			error = _saved_game_file_error_need_more_space;
		}
	}
	else
	{
		byte profile[sizeof(s_player_profile)];
		byte untouched[sizeof(profile)];
		SDL_memset(profile, 0xA5, sizeof(profile));
		SDL_memset(untouched, 0xA5, sizeof(untouched));
		if (replace)
		{
			/* A wrong record size must leave both the caller and the file intact. */
			s_saved_game_io_completion short_read = {};
			CHECK(saved_game_async_queue_read(full.get_string(), profile, sizeof(profile) - 1, false, &short_read));
			async_yield_until_done(&short_read.done, false);
			CHECK(!short_read.success && short_read.error == _saved_game_file_error_unknown);
			CHECK(!SDL_memcmp(profile, untouched, sizeof(profile)));
			s_saved_game_io_completion short_write = {};
			auto *metadata = new (short_write.full_path) c_saved_game_metadata_updater(0, &file);
			CHECK(saved_game_async_queue_write(metadata, profile, sizeof(profile) - 1, false, &short_write));
			async_yield_until_done(&short_write.done, false);
			CHECK(!short_write.success && short_write.error == _saved_game_file_error_unknown);
		}
		s_saved_game_io_completion read = {};
		CHECK(saved_game_async_queue_read(full.get_string(), profile, sizeof(profile), false, &read));
		async_yield_until_done(&read.done, false);
		CHECK(read.done && read.success == (error == _saved_game_file_error_none) && read.error == error);
		if (read.success)
			CHECK(!SDL_memcmp(profile, &expected, sizeof(profile)));
		else
			CHECK(!SDL_memcmp(profile, untouched, sizeof(profile)));
	}

	if (create || replace || corrupt || missing)
	{
		if (!create)
			expected.controller_settings.look_sensitivity = replace ? 8 : 9;
		s_saved_game_io_completion write = {};
		auto *metadata = new (write.full_path) c_saved_game_metadata_updater(0, &file);
		CHECK(saved_game_async_queue_write(metadata, &expected, sizeof(expected), false, &write));
		async_yield_until_done(&write.done, false);
		CHECK(write.done && write.success == (error == _saved_game_file_error_none) && write.error == error);
	}
	if (collision)
		CHECK(XDeleteSaveGame("u:\\", L"Profile: Test \u03A9") == ERROR_SUCCESS);
	CHECK(file_exists(&saved_game_file) == (!collision && !missing));
	return error == _saved_game_file_error_none;
}

/* The menu supplies a string list. TU owns the display names and separator. */
bool multilingual_unicode_string_list_test_string(long tag, string_id id)
{
	CHECK(tag == 1);
	if (id == _string_id_default_player_profile_name)
		return true;
	for (e_saved_game_file_type type = _saved_game_file_type_player_profile; type < k_number_of_saved_game_file_types; type++)
		if (id == saved_game_file_get_display_id(type))
			return true;
	return false;
}

char const *string_id_get_string_const(string_id) { abort(); }
void game_engine_get_universal_string(string_id, c_static_wchar_string<256> *) {}

static bool expect_invalid_variant;

void error(e_error_category category, e_error_priority priority, char const *format, ...)
{
	CHECK(expect_invalid_variant && category == _error_category_multiplayer && priority == _error_silent);
	CHECK(!SDL_strcmp(format, "INVALID MULTIPLAYER VARIANT: game_engine_variant_cleanup had to make changes"));
	expect_invalid_variant = false;
}

static unsigned long profile_seed;
unsigned long *get_local_random_seed_address(void) { return &profile_seed; }
void random_seed_debug(unsigned long *seed, char const *, char const *, char const *, unsigned long)
{
	CHECK(seed == &profile_seed);
}

/* Set before worker startup. Exit after closing the temporary file and
   before publishing it, without running normal shutdown or rollback. */
static bool interrupt_profile;

void test_before_profile_publish(bool replace)
{
	if (interrupt_profile)
	{
		CHECK(SDL_GetCurrentThreadID() != main_thread);
		_Exit(replace ? 92 : 91);
	}
}

/* Stop only the isolated process, before removing the selected member
   of a save. Earlier removals have closed their exclusive handles. */
static long removals_until_exit;

bool remove_test_file(char const *name, FILE *file);

bool private_file_delete(char const *name, FILE *file)
{
	if (removals_until_exit)
	{
		CHECK(SDL_GetCurrentThreadID() == main_thread);
		removals_until_exit--;
		if (!removals_until_exit)
			_Exit(93);
	}
	return remove_test_file(name, file);
}

static unsigned long long available_for_campaign;

bool measured_disk_space(char const *directory, unsigned long *cluster_size, unsigned long long *available,
	unsigned long long *total, unsigned long long *free_bytes);

bool private_disk_space(char const *directory, unsigned long *cluster_size, unsigned long long *available,
	unsigned long long *total, unsigned long long *free_bytes)
{
	if (!measured_disk_space(directory, cluster_size, available, total, free_bytes))
		return false;
	if (available_for_campaign)
	{
		*cluster_size = 4096;
		*available = available_for_campaign;
	}
	return true;
}

static void check_campaign_save(long index, char const *operation)
{
	bool occupied = !SDL_strcmp(operation, "save-campaign-occupied");
	if (occupied || !SDL_strcmp(operation, "save-campaign-busy"))
	{
		/* Occupied staging files stop the open. A busy destination stops publication. */
		CHECK(!game_state_make_valid_persistent_storage(index));
		CHECK(retries == (occupied ? 0 : 3) && !game_state_persistent_storage_exists(index));
	}
	else if (!SDL_strcmp(operation, "save-campaign-reserve"))
	{
		bool exists = game_state_persistent_storage_exists(index);
		unsigned long record = k_game_state_file_size + sizeof(s_secure_signature);
		unsigned long rounded = ((record + 4095) / 4096) * 4096;
		available_for_campaign = (exists ? 1 : 2) * rounded - 1;
		CHECK(!game_state_make_valid_persistent_storage(index));
		CHECK(!retries && game_state_persistent_storage_exists(index) == exists);
		available_for_campaign++;
		CHECK(game_state_make_valid_persistent_storage(index));
		available_for_campaign = 0;
		CHECK(retries == (exists ? 0 : 3) && game_state_persistent_storage_exists(index));
	}
	else
	{
		bool reject = !SDL_strcmp(operation, "save-campaign-reject");
		bool replace = !SDL_strcmp(operation, "save-campaign-replace");
		CHECK(reject || replace || !SDL_strcmp(operation, "save-campaign-first"));
		static byte snapshot[k_game_state_file_size];
		SDL_memset(snapshot, 0x51, sizeof(game_state_header));
		SDL_memset(snapshot + sizeof(game_state_header), replace ? 0x62 : 0x42,
			sizeof(snapshot) - sizeof(game_state_header));
		s_saved_game_io_completion write = {};
		CHECK(game_state_write_to_persistent_storage_nonblocking(index, snapshot, sizeof(game_state_header),
			sizeof(snapshot), &write));
		async_yield_until_done(&write.done, false);
		CHECK(write.success == !reject && retries == (reject ? 0 : 3));
		CHECK(write.error == (reject ? _saved_game_file_error_unknown : _saved_game_file_error_none));
	}
	retries = 0;
}

static void check_profile_rename_failure(long index, s_player_profile profile)
{
	long other;
	CHECK(player_profile_get_by_name(L"Other", NULL, &other) && other != index);
	ustrnzcpy(profile.name, L"Other", NUMBEROF(profile.name));

	/* A stopped worker rejects the request after TU locks the metadata. */
	s_saved_game_io_completion write = {};
	async_dispose();
	try
	{
		player_profile_save_nonblocking(index, &profile, &write);
		CHECK(false);
	}
	catch (std::logic_error const &)
	{
		CHECK(!write.success && !write.done && g_saved_game_files_globals.saved_game_file_metadata_update_done);
	}
	async_initialize();

	/* Retry against an existing name. TU reports the failed metadata
	   update through success, leaving the file error clear. */
	expected_storage_error = "XDeleteSaveGame() failed to delete empty saved game metadata "
		"in rename_metadata_display_name()... ghost meta-data likely";
	CHECK(player_profile_save_nonblocking(index, &profile, &write));
	async_yield_until_done(&write.done, false);
	CHECK(!expected_storage_error && !write.success && write.error == _saved_game_file_error_none);
	CHECK(g_saved_game_files_globals.saved_game_file_metadata_update_done);
	long found;
	CHECK(player_profile_get_by_name(profile.name, NULL, &found) && found == other);
}

static void check_profile_save(char const *operation)
{
	bool snapshot = !SDL_strcmp(operation, "save-campaign-snapshot");
	bool resume = !SDL_strcmp(operation, "save-campaign-resume");
	if (snapshot || resume)
	{
		game_state_globals.base_address = game_state_allocate_buffer(k_game_state_cpu_size, k_game_state_gpu_size);
		game_state_globals.header = (game_state_header *)game_state_globals.base_address;
		if (resume)
			game_state_create_or_open_file();
	}
	physical_memory_stage_push(_memory_stage_map_configuration);
	saved_game_files_memory_initialize(_map_memory_configuration_multiplayer);
	saved_game_files_initialize_from_main_menu(1);
	saved_game_files_make_up_to_date();
	allow_sound_idle = true;

	wchar_t name[] = L"Test \u03A9";
	long index;
	s_player_profile profile = {};
	if (!SDL_strcmp(operation, "new"))
	{
		/* Without the installation key the worker cannot publish the first write. */
		profile_seed = 42;
		expected_storage_error = "failed to open newly created player profile";
		CHECK(player_profile_new(_controller0, name) == NONE);
		CHECK(!expected_storage_error && saved_game_files_get_last_error() == _saved_game_file_error_unknown);
		CHECK(!player_profile_get_by_name(name, NULL, &index) && index == NONE);
		CHECK(count_enumerated_profiles_in_mapfile(_memory_unit_hard_drive) == 0);

		CHECK(preferences_key_initialize());
		profile_seed = 42;
		index = player_profile_new(_controller0, name);
		CHECK(index == (123L << _saved_game_file_index_salt_first_bit) && profile_seed == 110225632);
		CHECK(saved_game_files_get_last_error() == _saved_game_file_error_none);
		CHECK(player_profile_get(index, &profile));
		CHECK(!ustricmp(profile.name, name) && profile.controller_settings.look_sensitivity == 3);
	}
	else
	{
		bool reopened = !SDL_strcmp(operation, "save-renamed");
		wchar_t const *renamed = L"New";
		CHECK(player_profile_get_by_name(reopened ? renamed : name, &profile, &index) && index != NONE);
		if (reopened)
		{
			CHECK(!ustricmp(profile.name, renamed));
			CHECK(!player_profile_get_by_name(name, NULL, NULL));
		}
		else if (snapshot || resume)
			check_campaign_resume(index, snapshot);
		else if (!SDL_strncmp(operation, "save-campaign-", 14))
			check_campaign_save(index, operation);
		else if (!SDL_strcmp(operation, "save-rename-failure"))
			check_profile_rename_failure(index, profile);
		else if (!SDL_strncmp(operation, "save-rename", 11))
		{
			bool short_write = !SDL_strcmp(operation, "save-rename-short");
			bool reject = short_write || !SDL_strcmp(operation, "save-rename-reject");
			bool unload = !SDL_strcmp(operation, "save-rename-unload");
			CHECK(unload || reject || !SDL_strcmp(operation, "save-rename"));
			bool campaign = game_state_persistent_storage_exists(index);
			s_player_profile requested = profile;
			ustrnzcpy(requested.name, renamed, NUMBEROF(requested.name));
			s_saved_game_io_completion write = {};
			CHECK(!player_profile_save_nonblocking(index ^ FLAG(_saved_game_file_index_salt_first_bit), &requested, &write));
			if (short_write)
			{
				/* Fail the profile write after the last campaign chunk. */
				CHECK(saved_game_file_write_nonblocking(index, renamed, &requested, sizeof(requested) - 1, &write));
			}
			else
				CHECK(player_profile_save_nonblocking(index, &requested, &write));
			if (unload)
			{
				saved_game_files_memory_dispose();
				CHECK(!g_saved_game_main_menu_globals && g_saved_game_files_globals.saved_game_file_metadata_update_done);
			}
			else
			{
				/* A stale request must wait for the rename before reading the menu slot. */
				user_interface_delete_saved_game_file(index ^ FLAG(_saved_game_file_index_salt_first_bit));
				CHECK(g_saved_game_files_globals.saved_game_file_metadata_update_done);
			}
			async_yield_until_done(&write.done, false);
			CHECK(write.success == !reject && g_saved_game_files_globals.saved_game_file_metadata_update_done);
			/* Creation, image, auxiliary setup and cleanup. Each of the
			   32 campaign chunks needs a read and a write callback. */
			CHECK(retries == (reject && !short_write ? 2 : campaign ? 68 : 4));
			retries = 0;
			if (unload)
			{
				allow_sound_idle = false;
				physical_memory_stage_pop(_memory_stage_map_configuration);
				return;
			}
			long found;
			CHECK(player_profile_get_by_name(reject ? name : renamed, NULL, &found) && found == index);
			CHECK(!player_profile_get_by_name(reject ? renamed : name, NULL, NULL));
			if (!reject)
			{
				CHECK(write.error == _saved_game_file_error_none);
				profile = requested;
			}
		}
		else if (!SDL_strcmp(operation, "save-blocking"))
		{
			CHECK(profile.controller_settings.look_sensitivity == 3);
			profile.controller_settings.look_sensitivity = 7;
			CHECK(player_profile_save_blocking(index, &profile));
		}
		else
		{
			CHECK(!SDL_strcmp(operation, "save-queued") && profile.controller_settings.look_sensitivity == 7);
			profile.controller_settings.look_sensitivity = 8;
			s_saved_game_io_completion write = {};
			{
				c_dvd_lock lock;
				CHECK(player_profile_save_nonblocking(index, &profile, &write));
				CHECK(!write.done && !write.success && write.progress == -1.0f);
			}
			async_yield_until_done(&write.done, false);
			CHECK(write.done && write.success && write.error == _saved_game_file_error_none);
		}
		s_player_profile saved = {};
		CHECK(player_profile_get(index, &saved));
		CHECK(!SDL_memcmp(&profile, &saved, sizeof(profile)));
	}

	allow_sound_idle = false;
	saved_game_files_memory_dispose();
	physical_memory_stage_pop(_memory_stage_map_configuration);
	if (snapshot || resume)
	{
		game_state_free_buffer();
		if (resume)
			game_state_close_file();
		game_state_globals = {};
	}
}

/* Only the third controller holds the profile that moves during deletion.
   The second holds a default profile, and the others are signed out. */
static s_player_profile const *selected_profile;
static long selected_index = NONE;
static e_controller_index next_profile_controller = k_no_controller;

void user_interface_controller_get_player_profile(e_controller_index controller_index, s_player_profile *profile,
	long *profile_index)
{
	CHECK(selected_profile && controller_index == next_profile_controller);
	CHECK(count_enumerated_profiles_in_mapfile(_memory_unit_hard_drive) == 1);
	next_profile_controller = next_controller(controller_index);
	*profile = {};
	*profile_index = NONE;
	if (controller_index == _controller1)
		*profile_index = build_saved_game_file_index(_saved_game_file_type_player_profile, _memory_unit_hard_drive,
			0, salt_from_saved_game_file_index(selected_index), true);
	else if (controller_index == _controller2)
	{
		csmemcpy(profile, selected_profile, sizeof(*profile));
		*profile_index = selected_index;
	}
}

void user_interface_controller_set_player_profile(e_controller_index controller_index, s_player_profile *profile,
	long profile_index)
{
	CHECK(selected_profile && controller_index == _controller2 && next_profile_controller == _controller3);
	CHECK(!SDL_memcmp(profile, selected_profile, sizeof(*profile)));
	CHECK(profile_index != selected_index);
	selected_index = profile_index;
}

static void check_profile_delete(char const *operation)
{
	physical_memory_stage_push(_memory_stage_map_configuration);
	saved_game_files_memory_initialize(_map_memory_configuration_multiplayer);
	saved_game_files_initialize_from_main_menu(1);
	saved_game_files_make_up_to_date();
	allow_sound_idle = true;

	long indices[2];
	word count = NUMBEROF(indices);
	player_profiles_enumerate_available_to_controller(k_any_controller, &count, indices, false);
	if (interrupt_profile)
	{
		CHECK(count == 1);
		if (!SDL_strcmp(operation, "delete-before-name"))
			removals_until_exit = 1;
		else if (!SDL_strcmp(operation, "delete-before-campaign"))
			removals_until_exit = 2;
		else
		{
			CHECK(!SDL_strcmp(operation, "delete-before-profile"));
			removals_until_exit = 3;
		}
		delete_enumerated_saved_game_file(indices[0]);
		CHECK(!removals_until_exit);
	}
	else if (!SDL_strcmp(operation, "delete-damaged"))
	{
		long index;
		CHECK(count == 2 && player_profile_get_by_name(L"Test \u03A9", NULL, &index));
		expected_storage_error = "XDeleteSaveGame() failed... ghost meta data likely";
		delete_enumerated_saved_game_file(index);
		CHECK(!expected_storage_error && count_enumerated_profiles_in_mapfile(_memory_unit_hard_drive) == 1);
	}
	else
	{
		s_player_profile before = {}, after = {};
		if (!SDL_strcmp(operation, "delete-first"))
		{
			CHECK(count == 2 && player_profile_get(indices[1], &before));
			/* The same slot from another menu generation cannot own this save. */
			delete_enumerated_saved_game_file(indices[0] ^ FLAG(_saved_game_file_index_salt_first_bit));
			CHECK(count_enumerated_profiles_in_mapfile(_memory_unit_hard_drive) == 2);
			selected_profile = &before;
			selected_index = indices[1];
			next_profile_controller = first_controller();
			user_interface_delete_saved_game_file(indices[0]);
			CHECK(next_profile_controller == k_no_controller && selected_index == indices[0]);
			selected_profile = NULL;
			selected_index = NONE;
			CHECK(player_profile_get(indices[0], &after) && !SDL_memcmp(&before, &after, sizeof(after)));
		}
		else
			CHECK(!SDL_strcmp(operation, "delete-restart") && count == 1 && player_profile_get(indices[0], &after));
		CHECK(count_enumerated_profiles_in_mapfile(_memory_unit_hard_drive) == 1);
	}

	allow_sound_idle = false;
	saved_game_files_memory_dispose();
	physical_memory_stage_pop(_memory_stage_map_configuration);
}

static void check_slayer_lookup(long index, wchar_t const *name, s_game_variant const &variant, bool invalid)
{
	/* The blocking menu lookup validates settings after the transfer. */
	allow_sound_idle = true;
	expect_invalid_variant = invalid;
	s_game_variant selected = {};
	CHECK(game_variant_get_blocking(index, &selected) == !invalid);
	CHECK(!expect_invalid_variant);
	if (!invalid)
	{
		long found;
		CHECK(game_variant_get_by_name(name, &selected, &found) && found == index);
		CHECK(!SDL_memcmp(&selected, &variant, sizeof(variant)));
	}
	allow_sound_idle = false;
}

static void check_variant_save(bool damaged)
{
	long index;
	word count = 1;
	game_variants_enumerate_available_to_controller(k_any_controller, _saved_game_file_type_game_variant_slayer, &count, &index);
	CHECK(count == 1);
	s_game_variant variant = {};
	ustrnzcpy(variant.name, L"Test \u03A9", NUMBEROF(variant.name));
	variant.game_engine_index = _game_engine_type_slayer;
	variant.score_to_win_round = 25;
	s_saved_game_io_completion write = {};
	CHECK(!game_variant_save_nonblocking(index ^ FLAG(_saved_game_file_index_salt_first_bit), &variant, &write));
	long oddball = index ^ (_saved_game_file_type_game_variant_slayer ^ _saved_game_file_type_game_variant_oddball);
	CHECK(!game_variant_save_nonblocking(oddball, &variant, &write));
	CHECK(!saved_game_file_write_nonblocking(index, L"Rename", &variant, sizeof(variant), &write));
	CHECK(!write.done && !async_tasks_in_queue());
	CHECK(saved_game_file_write_nonblocking(index, variant.name, &variant, sizeof(variant) - 1, &write));
	async_yield_until_done(&write.done, false);
	CHECK(!write.success && write.error == _saved_game_file_error_unknown);
	variant.game_engine_index = _game_engine_type_ctf;
	CHECK(saved_game_file_write_nonblocking(index, variant.name, &variant, sizeof(variant), &write));
	async_yield_until_done(&write.done, false);
	CHECK(!write.success && write.error == _saved_game_file_error_unknown);
	variant.game_engine_index = _game_engine_type_slayer;

	allow_sound_idle = true;
	CHECK(game_variant_save_blocking(index, &variant) == !damaged);
	if (damaged)
		CHECK(saved_game_files_get_last_error() == _saved_game_file_error_corrupt);
	else
	{
		s_game_variant saved = {};
		CHECK(game_variant_get_blocking(index, &saved) && !SDL_memcmp(&saved, &variant, sizeof(saved)));
		variant.score_to_win_round = 50;
		CHECK(game_variant_save_nonblocking(index, &variant, &write));
		async_yield_until_done(&write.done, false);
		CHECK(write.success && write.error == _saved_game_file_error_none);
		CHECK(game_variant_get_blocking(index, &saved) && !SDL_memcmp(&saved, &variant, sizeof(saved)));
	}
	allow_sound_idle = false;
}

static void check_variants(char const *operation)
{
	bool damaged = !SDL_strcmp(operation, "variants-corrupt");
	bool invalid = !SDL_strcmp(operation, "variants-invalid");
	physical_memory_stage_push(_memory_stage_map_configuration);
	saved_game_files_memory_initialize(_map_memory_configuration_multiplayer);
	saved_game_files_initialize_from_main_menu(1);
	saved_game_files_make_up_to_date();
	long indices[2];
	word count = NUMBEROF(indices);
	player_profiles_enumerate_available_to_controller(k_any_controller, &count, indices, false);
	CHECK(count == 1);
	CHECK(player_game_file_exists("U:\\000000000001\\SLAYER"));
	CHECK(!is_player_variant_path("u:\\000000000001\\slayer.tmp"));
	CHECK(!is_player_variant_path("u:\\000000000001\\profile"));
	CHECK(!is_player_variant_path("u:\\000000000001\\slayer\\other"));
	CHECK(!is_player_variant_path("u:\\00000000000G\\slayer"));

	bool saving = !SDL_strcmp(operation, "variants-save");
	bool reopen = !SDL_strcmp(operation, "variants-reopen");
	bool reject = !SDL_strcmp(operation, "variants-reject");
	if (saving || reject)
		check_variant_save(reject);
	for (long i = k_first_game_variant_saved_game_file_type; !reject && i <= k_last_game_variant_saved_game_file_type; i++)
	{
		e_saved_game_file_type type = (e_saved_game_file_type)i;
		count = NUMBEROF(indices);
		game_variants_enumerate_available_to_controller(k_any_controller, type, &count, indices);
		CHECK(count == 1 && type_from_saved_game_file_index(indices[0]) == type);
		wchar_t name[k_saved_game_file_display_name_length];
		CHECK(!ustricmp(saved_game_file_get_display_name(indices[0], name), L"Test \u03A9"));

		s_game_variant variant;
		SDL_memset(&variant, 0xA5, sizeof(variant));
		byte untouched[sizeof(variant)];
		SDL_memset(untouched, 0xA5, sizeof(untouched));
		if (type == _saved_game_file_type_game_variant_slayer)
		{
			s_saved_game_io_completion rejected = {};
			CHECK(saved_game_file_read_nonblocking(indices[0], &variant, sizeof(variant) - 1, &rejected));
			async_yield_until_done(&rejected.done, false);
			CHECK(!rejected.success && rejected.error == _saved_game_file_error_unknown);
			CHECK(!SDL_memcmp(&variant, untouched, sizeof(variant)));
		}
		s_saved_game_io_completion read = {};
		CHECK(game_variant_get(indices[0], &variant, &read));
		async_yield_until_done(&read.done, false);
		CHECK(read.done);
		if (damaged && type == _saved_game_file_type_game_variant_slayer)
		{
			CHECK(!read.success && read.error == _saved_game_file_error_corrupt);
			CHECK(!SDL_memcmp(&variant, untouched, sizeof(variant)));
		}
		else
		{
			CHECK(read.success && read.error == _saved_game_file_error_none);
			bool slayer = type == _saved_game_file_type_game_variant_slayer;
			bool writable = type != _saved_game_file_type_game_variant_race && type != _saved_game_file_type_game_variant_headhunter;
			long score = (reopen && writable) || (saving && slayer) ? 50 : i;
			CHECK(variant.score_to_win_round == score && !ustricmp(variant.name, name));
			if (slayer)
				check_slayer_lookup(indices[0], name, variant, invalid);
			else if (saving)
			{
				/* Check the file type mapping independently of the Slayer menu validator. */
				s_saved_game_io_completion write = {};
				variant.score_to_win_round = 50;
				CHECK(saved_game_file_write_nonblocking(indices[0], name, &variant, sizeof(variant), &write));
				async_yield_until_done(&write.done, false);
				CHECK(write.success == writable);
				CHECK(write.error == (writable ? _saved_game_file_error_none : _saved_game_file_error_unknown));
			}
		}
	}
	saved_game_files_memory_dispose();
	physical_memory_stage_pop(_memory_stage_map_configuration);
}

static void check_variant_image_collision(char const *root)
{
	wchar_t const *display = L"Slayer: Test \u03A9";
	char directory[20];
	/* Force an ID collision with an orphaned name belonging to a different save. */
	SDL_srand(42);
	CHECK(XCreateSaveGame("u:\\", display, CREATE_NEW, 0, directory, sizeof(directory)) == ERROR_SUCCESS);
	CHECK(XDeleteSaveGame("u:\\", display) == ERROR_SUCCESS);
	char *dashboard;
	CHECK(SDL_asprintf(&dashboard, "%s/%.12s.name", root, directory + 3) > 0);
	wchar_t const other[] = L"Slayer: Other";
	CHECK(private_file_publish(dashboard, other, sizeof(other), false));
	SDL_free(dashboard);
	SDL_srand(42);
	CHECK(XCreateSaveGame("u:\\", display, CREATE_NEW, 0, directory, sizeof(directory)) == ERROR_ACCESS_DENIED);
	CHECK(XCreateSaveGame("u:\\", display, CREATE_NEW, 0, directory, sizeof(directory)) == ERROR_SUCCESS);
	c_static_string<256> full_path(directory);
	full_path.append("slayer");
	s_file_reference file;
	CHECK(file_reference_create_from_path(&file, full_path, false) && file_create(&file));
	CHECK(!saved_game_create_metadata_image(directory, _saved_game_file_type_game_variant_ctf));
	char *occupied;
	CHECK(SDL_asprintf(&occupied, "%s/%.12s.SaveImage.xbx", root, directory + 3) > 0);
	CHECK(private_file_publish(occupied, "busy", 4, false));
	SDL_free(occupied);
	CHECK(!saved_game_create_metadata_image(directory, _saved_game_file_type_game_variant_slayer));
	CHECK(XDeleteSaveGame("u:\\", display) == ERROR_SUCCESS);
}

static void check_variant_delete(wchar_t const *name, bool damaged)
{
	long index;
	CHECK(game_variant_get_by_name(name, NULL, &index));
	CHECK(type_from_saved_game_file_index(index) == _saved_game_file_type_game_variant_slayer);
	s_player_profile before = {}, after = {};
	CHECK(player_profile_get_by_name(name, &before, &selected_index));
	long slot = enumerated_index_from_saved_game_file_index(index);
	long salt = salt_from_saved_game_file_index(index);
	/* Rejected selections must not reach the controller fixups. */
	user_interface_delete_saved_game_file(index ^ FLAG(_saved_game_file_index_salt_first_bit));
	user_interface_delete_saved_game_file(build_saved_game_file_index(_saved_game_file_type_player_profile,
		_memory_unit_hard_drive, slot, salt, false));
	user_interface_delete_saved_game_file(index | FLAG(_saved_game_file_index_default_bit));
	user_interface_delete_saved_game_file(build_saved_game_file_index(_saved_game_file_type_game_variant_slayer,
		_memory_unit_hard_drive, 2, salt, false));
	delete_enumerated_saved_game_file(index ^ FLAG(_saved_game_file_index_salt_first_bit));
	CHECK(count_enumerated_profiles_in_mapfile(_memory_unit_hard_drive) == 2);

	if (damaged)
		expected_storage_error = "XDeleteSaveGame() failed... ghost meta data likely";
	selected_profile = &before;
	next_profile_controller = first_controller();
	user_interface_delete_saved_game_file(index);
	CHECK(!expected_storage_error && next_profile_controller == k_no_controller);
	CHECK(selected_index == build_saved_game_file_index(_saved_game_file_type_player_profile,
		_memory_unit_hard_drive, 0, salt, false));
	CHECK(player_profile_get(selected_index, &after) && !SDL_memcmp(&before, &after, sizeof(before)));
	CHECK(!game_variant_get_by_name(name, NULL, &index));
	selected_profile = NULL;
	selected_index = NONE;
}

static void check_variant_rename(wchar_t const *name, char const *operation)
{
	bool missing = !SDL_strcmp(operation, "variant-rename-missing");
	bool damaged = !SDL_strcmp(operation, "variant-rename-damaged");
	bool restart = !SDL_strcmp(operation, "variant-rename-restart");
	generated_image = damaged || !SDL_strcmp(operation, "variant-rename-fixture");
	wchar_t const *renamed = L"Renamed";
	s_game_variant variant = {};
	long index;
	CHECK(game_variant_get_by_name(restart ? renamed : name, &variant, &index));
	CHECK(variant.game_engine_index == _game_engine_type_slayer);
	if (restart)
	{
		CHECK(!game_variant_get_by_name(name, NULL, NULL));
		CHECK(!ustricmp(variant.name, renamed) && variant.score_to_win_round == 25);
		return;
	}

	s_saved_game_io_completion write = {};
	ustrnzcpy(variant.name, L"12345678901234567", NUMBEROF(variant.name));
	CHECK(!saved_game_file_write_nonblocking(index, variant.name, &variant, sizeof(variant), &write));
	ustrnzcpy(variant.name, renamed, NUMBEROF(variant.name));
	variant.score_to_win_round = 25;
	long found;
	if (!missing && !damaged)
	{
		/* A mismatched engine fails the final transfer after metadata preparation. */
		variant.game_engine_index = _game_engine_type_ctf;
		CHECK(saved_game_file_write_nonblocking(index, renamed, &variant, sizeof(variant), &write));
		async_yield_until_done(&write.done, false);
		CHECK(!write.success && write.error == _saved_game_file_error_unknown && retries == 4);
		CHECK(g_saved_game_files_globals.saved_game_file_metadata_update_done);
		CHECK(game_variant_get_by_name(name, NULL, &found) && found == index);
		CHECK(!game_variant_get_by_name(renamed, NULL, NULL));
		retries = 0;
		variant.game_engine_index = _game_engine_type_slayer;
	}
	CHECK(game_variant_save_nonblocking(index, &variant, &write));
	async_yield_until_done(&write.done, false);
	CHECK(write.success == (!missing && !damaged) && write.error == _saved_game_file_error_none);
	CHECK(retries == (missing ? 1 : damaged ? 2 : 4));
	retries = 0;
	CHECK(g_saved_game_files_globals.saved_game_file_metadata_update_done);
	s_game_variant saved = {};
	CHECK(game_variant_get_by_name(write.success ? renamed : name, &saved, &found) && found == index);
	CHECK(!game_variant_get_by_name(write.success ? name : renamed, NULL, NULL));
	if (write.success)
		CHECK(!SDL_memcmp(&saved, &variant, sizeof(saved)));
}

static void check_variant_creation(char const *path, char const *operation)
{
	bool collision = !SDL_strcmp(operation, "variant-collision");
	generated_image = collision || !SDL_strcmp(operation, "variant-new");
	physical_memory_stage_push(_memory_stage_map_configuration);
	saved_game_files_memory_initialize(_map_memory_configuration_multiplayer);
	saved_game_files_initialize_from_main_menu(1);
	saved_game_files_make_up_to_date();
	allow_sound_idle = true;
	wchar_t name[] = L"Test \u03A9";
	long index = NONE;
	if (collision)
		check_variant_image_collision(path);
	else if (!SDL_strncmp(operation, "variant-rename-", 15))
		check_variant_rename(name, operation);
	else if (!SDL_strcmp(operation, "variant-delete") || !SDL_strcmp(operation, "variant-damaged"))
		check_variant_delete(name, !SDL_strcmp(operation, "variant-damaged"));
	else if (!SDL_strcmp(operation, "variant-missing"))
	{
		CHECK(game_variant_new(_controller0, _saved_game_file_type_game_variant_slayer, name) == NONE);
		CHECK(!game_variant_get_by_name(name, NULL, &index));
	}
	else
	{
		if (SDL_strcmp(operation, "variant-load"))
		{
			/* Fail the first transfer after the image has been written. */
			expected_storage_error = "failed to open newly created variant";
			CHECK(game_variant_new(_controller0, _saved_game_file_type_game_variant_slayer, name) == NONE);
			CHECK(!expected_storage_error && !game_variant_get_by_name(name, NULL, &index));
			CHECK(preferences_key_initialize());
			index = game_variant_new(_controller0, _saved_game_file_type_game_variant_slayer, name);
			CHECK(index != NONE && saved_game_files_get_last_error() == _saved_game_file_error_none);
		}
		s_game_variant variant = {};
		long found;
		CHECK(game_variant_get_by_name(name, &variant, &found));
		CHECK(!SDL_strcmp(operation, "variant-load") || found == index);
		CHECK(variant.game_engine_index == _game_engine_type_slayer && !ustricmp(variant.name, name));
		CHECK(!TEST_FLAG(variant.flags, _game_variant_built_in_bit));
	}
	generated_image = false;
	allow_sound_idle = false;
	saved_game_files_memory_dispose();
	physical_memory_stage_pop(_memory_stage_map_configuration);
}

static void check_profile(char const *path, char const *operation)
{
	CHECK(player_storage_mount(path));
	bool create = !SDL_strcmp(operation, "new");
	bool save = create || !SDL_strncmp(operation, "save-", 5);
	bool lookup = !SDL_strncmp(operation, "select", 6);
	bool deleting = !SDL_strncmp(operation, "delete-", 7);
	bool playlist = !SDL_strncmp(operation, "playlist-", 9);
	bool variants = !SDL_strncmp(operation, "variants-", 9);
	bool creation = !SDL_strncmp(operation, "variant-", 8);
	bool first_write = !SDL_strcmp(operation, "variant-new") || !SDL_strcmp(operation, "variant-retail") ||
		!SDL_strcmp(operation, "variant-missing") || !SDL_strcmp(operation, "variant-collision");
	if (!create && !first_write)
	{
		CHECK(preferences_key_initialize());
		check_saved_game_checksum();
	}

	s_player_profile expected = {};
	if (save || lookup || deleting || playlist || variants || creation || check_profile_record(path, operation, expected))
	{
		/* input_initialize makes the hard drive available before polling devices. */
		SET_FLAG(input_globals.memory_unit_flags, _memory_unit_hard_drive, true);
		physical_memory_initialize();
		physical_memory_stage_push(_memory_stage_game_initialize);
		saved_game_files_initialize();

		if (playlist)
			check_playlist_read(operation);
		else if (creation)
			check_variant_creation(path, operation);
		else if (variants)
			check_variants(operation);
		else if (deleting)
			check_profile_delete(operation);
		else if (save)
			check_profile_save(operation);
		else if (lookup || !SDL_strcmp(operation, "create-other"))
			check_preferred_profiles(operation);
		else
			check_tracked_profile(expected);

		saved_game_files_dispose();
		physical_memory_stage_pop(_memory_stage_game_initialize);
		physical_memory_dispose();
		SET_FLAG(input_globals.memory_unit_flags, _memory_unit_hard_drive, false);
	}
	CHECK(!async_tasks_in_queue() && !retries && !errors);
}

static void check_memory_pool(bool track_references)
{
	alignas(16) byte storage[208] = {};
	CHECK(memory_pool_allocation_size(128) == sizeof(storage));
	s_memory_pool *pool = fixed_memory_pool_new("test", storage, sizeof(storage));
	CHECK(pool && memory_pool_get_free_size(pool) == 128);
	if (!track_references)
	{
		memory_pool_toggle_reference_tracking(pool, false);
		memory_pool_toggle_allocation_from_anywhere_in_pool(pool, true);
		memory_pool_toggle_verification(pool, false);
	}

	void *blocks[2] = {};
	for (long i = 0; i < 2; i++)
	{
		byte *data = storage + 96 + 64 * i;
		CHECK(data[0] == 0xFE);
		CHECK(memory_pool_block_allocate(pool, &blocks[i], 17));
		CHECK(blocks[i] == data && memory_pool_get_block_size(pool, &blocks[i]) == 64);
		CHECK(data[0] == 0xCD && data[31] == 0xCD);
		CHECK(memory_pool_get_free_size(pool) == 64 * (1 - i));
	}
	void *extra = NULL;
	CHECK(!memory_pool_block_allocate(pool, &extra, 1) && !extra);
	for (long i = 1; i >= 0; i--)
	{
		memory_pool_block_free(pool, &blocks[i]);
		CHECK(storage[96 + 64 * i] == 0xDD);
		CHECK(memory_pool_get_free_size(pool) == 128 - 64 * i);
	}
	CHECK(!memory_pool_get_number_of_blocks(pool));
	fixed_memory_pool_free(pool);
}

static void check_data_compression(void)
{
	static byte const original[] = "Test data";
	alignas(16) static byte scratch[k_data_compression_scratch_size];
	alignas(4) byte storage[128];
	byte result[sizeof(original) + 1];
	unsigned long written = 0;
	unsigned long size = 0;
	CHECK(runtime_data_compress(original, sizeof(original), storage, &written, sizeof(storage),
		k_zlib_compression_fast, sizeof(scratch), scratch));
	CHECK(written > sizeof(unsigned long) && written < sizeof(storage));

	/* Reads can start between words. Leave room for a byte beyond the result. */
	SDL_memmove(storage + 1, storage, written);
	byte *source = storage + 1;
	CHECK(data_decompressed_size(source, written) == sizeof(original));
	auto read = [&](unsigned long length, unsigned long capacity)
	{
		size = UNSIGNED_LONG_MAX;
		return runtime_data_decompress(source, length, result, &size, capacity,
			k_data_decompression_scratch_size, scratch);
	};

	SDL_memset(result, 1, sizeof(result));
	CHECK(!read(sizeof(unsigned long), sizeof(result)) && size == 0);
	CHECK(!read(written, sizeof(original) - 1) && size == 0);
	CHECK(result[0] == 1);
	CHECK(!read(written - 1, sizeof(result)) && size == 0);
	CHECK(read(written, sizeof(original)) && size == sizeof(original));
	CHECK(!SDL_memcmp(result, original, size) && result[size] == 1);
}

/* ---------- public code */

int main(int argc, char **argv)
{
	CHECK(argc >= 3);
	main_thread = SDL_GetCurrentThreadID();
	if (argc == 4 && !SDL_strcmp(argv[2], "--variant-image"))
	{
		CHECK(dvd_open(argv[1]));
		check_variant_image(argv[3]);
		dvd_close();
		return 0;
	}
	if (argc == 5 && !SDL_strcmp(argv[2], "--remount"))
	{
		/* Reject a file as a player directory after mounting the utility drive. */
		SDL_Environment *environment = SDL_GetEnvironment();
		CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_RETAIL_ISO", argv[1], true));
		CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_UTILITY_ROOT", argv[3], true));
		CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_PLAYER_ROOT", argv[1], true));
		CHECK(!shell_platform_mount() && !dvd_file_count());
		CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_PLAYER_ROOT", argv[3], true));
		check_preference_mount(argv[3], _campaign_difficulty_level_normal, _campaign_difficulty_level_hard);
		check_preference_mount("", _campaign_difficulty_level_normal, _campaign_difficulty_level_impossible);
		check_preference_mount(argv[4], _campaign_difficulty_level_normal, _campaign_difficulty_level_easy);
		check_preference_mount(argv[3], _campaign_difficulty_level_hard, NONE);
		check_preference_mount(argv[4], _campaign_difficulty_level_easy, NONE);
		return 0;
	}
	interrupt_profile = argc == 5 && !SDL_strcmp(argv[2], "--interrupt-profile");
	if (argc == 5 && (interrupt_profile || !SDL_strcmp(argv[2], "--profile") || !SDL_strcmp(argv[2], "--preferences")))
	{
		CHECK(dvd_open(argv[1]));
		CHECK(retail_mount_utility_drives(argv[3]) && XMountSecondaryUtilityDrive());
		async_initialize();
		if (!SDL_strcmp(argv[2], "--preferences"))
			check_preferences(argv[4]);
		else
			check_profile(argv[3], argv[4]);
		async_dispose();
		shell_platform_unmount();
		return 0;
	}
	bool copy = argc > 4 && !SDL_strcmp(argv[2], "--copy");
	if (copy || (argc == 4 && (!SDL_strcmp(argv[2], "--slots") || !SDL_strcmp(argv[2], "--read"))))
	{
		CHECK(dvd_open(argv[1]));
		if (copy)
		{
			long maps, references;
			CHECK(retail_verify(&maps, &references) && maps == argc - 4);
		}
		async_initialize();
		CHECK(retail_mount_utility_drives(argv[3]) && XMountSecondaryUtilityDrive());
		CHECK(preferences_key_initialize());
		global_preferences_initialize();
		/* Finish the initial resize before counting the cache requests. */
		global_preferences_flush();
		completions = 0;
		tag_files_open();
		CHECK(global_preferences_get_build_number() == BUILD_NUMBER);
		CHECK(global_preferences_get_last_language() == _language_english);
		if (copy)
			check_map_copies(argc - 4, argv + 4);
		else if (!SDL_strcmp(argv[2], "--read"))
			read_block();
		else
			check_slots();
		tag_files_close();
		global_preferences_flush();
		async_dispose();
		shell_platform_unmount();
		return 0;
	}
	CHECK(argc >= 4);
	Uint64 const creation = SDL_strtoull(argv[2], NULL, 10);
	check_tu_async();
	check_memory_pool(true);
	check_memory_pool(false);
	check_data_compression();
	for (long pass = 0; pass < 2; pass++)
	{
		CHECK(dvd_open(argv[1]));
		byte *buffer = (byte *)XPhysicalAlloc(0x41000, 0x61000, 0, PAGE_READWRITE);
		CHECK(buffer && XQueryMemoryProtect(buffer) == PAGE_READWRITE);
		async_initialize();
		for (long i = 3; i < argc; i++)
			check_map(buffer, argv[i], creation);
		async_dispose();
		CHECK(!blocking_io && !blocking_section && XPhysicalFree(buffer));
		dvd_close();
	}
	printf("Verified TU queued reads and restart, scenario count %d\n", argc - 3);
	return 0;
}
