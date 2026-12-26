/* ---------- headers */

#include "files/dvd.h"
#include "files/utility_drive.h"
#include "xbox/files.h"
#include "cache/retail.h"

#include "tag_files/string_ids.h"
#include "main/levels.h"
#include "cache/cache_files_windows.h"
#include "cache/texture_cache.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"

#include <wctype.h>
#include <stddef.h>
#include <stdio.h>

using namespace xbox;

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s (%s)\n", __LINE__, #test, SDL_GetError()); exit(1); } } while (0)

/* ---------- test services */

/* Pause after real I/O but before the worker publishes the result. */
static SDL_Semaphore *paused;
static SDL_Semaphore *resume;
static SDL_AtomicInt pause_result;
static long paused_id;
static long observed[4];
static long observed_count;
static SDL_ThreadID main_thread;
static unsigned long worker_error;
static bool waiting_for_sound;
static long sound_idle_count;

/* Let the worker publish completion only after the caller has idled sound. */
void sound_idle(void)
{
	CHECK(waiting_for_sound && SDL_GetCurrentThreadID() == main_thread);
	if (!sound_idle_count++)
		SDL_SignalSemaphore(resume);
}

void async_io_observe(e_async_completion result, long id)
{
	CHECK(SDL_GetCurrentThreadID() != main_thread);
	worker_error = GetLastError();
	if (observed_count < NUMBEROF(observed))
		observed[observed_count++] = id;
	if (SDL_CompareAndSwapAtomicInt(&pause_result, result + 1, 0))
	{
		paused_id = id;
		SDL_SignalSemaphore(paused);
		CHECK(SDL_WaitSemaphoreTimeout(resume, 10000));
	}
}

static void SwitchToThread(void)
{
	SDL_Delay(0);
}

bool profile_global_enable = false;
void profile_enter_private(profile_section *) { abort(); }
void profile_exit_private(profile_section *) { abort(); }

__int64 c_stop_watch::get_absolute_time()
{
	return SDL_GetPerformanceCounter();
}

void get_current_file_time(s_file_last_modification_date *date)
{
	SDL_Time now;
	Uint32 time[2];
	CHECK(SDL_GetCurrentTime(&now));
	SDL_TimeToWindows(now, time, time + 1);
	csmemcpy(date, time, sizeof(time));
}

int __cdecl cvsnzprintf(char *buffer, unsigned int size, char const *format, char *args)
{
	return vsnprintf(buffer, size, format, args);
}

static long errors;

void error(e_error_priority, char const *format, ...)
{
	va_list args;
	va_start(args, format);
	SDL_SetErrorV(format, args);
	va_end(args);
	errors++;
}

unsigned long system_milliseconds(void)
{
	return (unsigned long)SDL_GetTicks();
}

int file_compare_last_modification_dates(s_file_last_modification_date const *a, s_file_last_modification_date const *b)
{
	Uint64 first, second;
	memcpy(&first, a, sizeof(first));
	memcpy(&second, b, sizeof(second));
	return (first > second) - (first < second);
}

/* The cache state machine requests temporary texture storage before the
   renderer exists. Exercise the original allocation and release callers. */
static void *copy_buffer;

void *texture_cache_malloc(long size, e_texture_cache_allocation speed, char const *, long,
	void *, void (*)(void *, void *), void (*termination_proc)(void *, void *))
{
	CHECK(!copy_buffer && speed == _texture_cache_allocation_fast);
	CHECK(termination_proc == cache_file_copy_texture_cache_termination_proc);
	copy_buffer = SDL_aligned_alloc(k_physical_memory_page_size, size);
	CHECK(copy_buffer);
	return copy_buffer;
}

void texture_cache_free(void *buffer, char const *, long)
{
	CHECK(buffer && buffer == copy_buffer);
	SDL_aligned_free(buffer);
	copy_buffer = NULL;
}

static void status_printf(char const *format, ...)
{
	va_list args;
	va_start(args, format);
	SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, format, args);
	va_end(args);
}

/* Only the two preference values read by cache_files_initialize. */
static struct
{
	bool dirty;
	struct
	{
		struct
		{
			e_language last_language;
			long build_number;
		} data;
	} current;
} g_global_preferences;

e_language get_current_language(void)
{
	return _language_english;
}

/* No active level or saved campaign selection during startup. */
scenario *global_scenario;
e_map_id user_interface_get_last_campaign_level(void) { return _map_id_none; }
bool user_interface_game_settings_get_map(e_campaign_id *, e_map_id *) { return false; }
static char const *get_next_scenario_path(void) { abort(); }
char const *user_interface_get_last_campaign_level_path(void) { abort(); }
bool bink_playback_active(void) { abort(); }

#define NETWORK_EVENT(level, message) SDL_Log message
#include "file_callers.inc"
/* The task layout checks below need the private definitions. */
#include "cseries/async_helpers.cpp"

static_assert(sizeof(void *) == 4);
static_assert(sizeof(s_file_handle) == 4);
static_assert(sizeof(file_reference_info) == 264);
static_assert(sizeof(s_windows_file_reference_info) == sizeof(s_file_reference));
static_assert(sizeof(s_read_position_task) == sizeof(s_async_task));
static_assert(sizeof(s_set_file_size_task) == sizeof(s_async_task));
static_assert(sizeof(s_create_file_task) == sizeof(s_async_task));
static_assert(sizeof(s_copy_position_task) == sizeof(s_async_task));
static_assert(sizeof(s_write_position_task) == sizeof(s_async_task));
static_assert(offsetof(s_cache_file_header, realtime_checksum) == 0x2D0);
static_assert(offsetof(s_read_position_task, bytes_read) == 16);
static_assert(sizeof(s_cache_file_header) == 2048);
static_assert(offsetof(s_cache_file_header, name) == 0x198);

/* ---------- tests */

static void test_files(void)
{
	s_file_reference file, second;
	unsigned long code;
	unsigned long const read = FLAG(_permission_read_bit);
	unsigned long const silent = FLAG(_file_open_silent_bit);
	byte data[16] = {};
	file_reference_create_from_path(&file, "MaPs/MainMenu.map", false);
	CHECK(file_is_readable(&file, &code) && code == _file_open_ok);
	CHECK(!file_read_into_buffer(&file, data, sizeof(data)));
	CHECK(file_open(&file, read | FLAG(_file_open_sequential_scan_bit), &code));
	file_reference_create_from_path(&second, "D:\\maps\\mainmenu.map", false);
	CHECK(file_open(&second, read | FLAG(_file_open_random_access_bit), &code));
	CHECK(CreateFileA("d:/maps/mainmenu.map", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE);
	CHECK(GetLastError() == ERROR_SHARING_VIOLATION);
	CHECK(file_read(&file, 4, false, data) && !memcmp(data, "daeh", 4));
	CHECK(file_get_position(&file) == 4 && file_get_position(&second) == 0);
	CHECK(file_read_from_position(&second, 2044, 4, false, data) && !memcmp(data, "toof", 4));
	CHECK(file_get_position(&second) == 2048 && file_get_position(&file) == 4);

	s_dvd_file const *entry = dvd_find_file("D:\\maps\\mainmenu.map");
	CHECK(entry && file_get_eof(&file) == entry->size);
	byte last[3];
	CHECK(dvd_read(entry->path, entry->size - sizeof(last), last, sizeof(last)));
	memset(data, 0xCC, sizeof(data));
	CHECK(!file_read_from_position(&file, entry->size - sizeof(last), sizeof(data), true, data));
	CHECK(file_get_position(&file) == entry->size && GetLastError() == ERROR_HANDLE_EOF);
	CHECK(!memcmp(data, last, sizeof(last)) && data[3] == 0xCC && !errors);
	CHECK(file_read(&file, 0, false, data));
	CHECK(!file_read(&file, 1, false, data) && errors == 1);
	CHECK(!file_read_from_position(&file, 0xFFFFFFFF, 1, true, data));
	CHECK(!file_read_from_position(&file, entry->size + 1, 1, true, data));
	CHECK(file_read_from_position(&file, 0, 4, false, data) && !memcmp(data, "daeh", 4));
	s_file_reference stale = file;
	CHECK(file_close(&file) && !file_get_position(&file));
	CHECK(file_open(&file, read, &code) && !file_read(&stale, 1, true, data));
	CHECK(GetLastError() == ERROR_INVALID_HANDLE && !file_get_position(&file));
	CHECK(file_close(&file) && file_close(&second));
	CHECK(!file_close(&file) && errors == 2);

	CHECK(!file_open(&file, FLAG(_permission_write_bit) | silent, &code) && code == _file_open_access_denied);
	CHECK(!file_open(&file, read | FLAG(_file_open_delete_on_close_bit) | silent, &code));
	CHECK(code == _file_open_access_denied);
	file_reference_create_from_path(&file, "T:\\maps\\mainmenu.map", false);
	CHECK(!file_open(&file, read | silent, &code) && code == _file_open_bad_drive);
	file_reference_create_from_path(&file, "maps\\missing.map", false);
	CHECK(!file_open(&file, read | silent, &code) && code == _file_open_no_exist);
	file_reference_create_from_path(&file, "maps\\..\\default.xbe", false);
	CHECK(!file_open(&file, read | silent, &code) && errors == 2);
	SDL_ClearError();
	puts("Verified sep27 file references, cursors, EOF, permissions and stale handles");
}

static HANDLE open_map(char const *path)
{
	HANDLE handle = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	CHECK(handle != INVALID_HANDLE_VALUE);
	return handle;
}

static void test_headers(long caches, s_dvd_file const **scenarios)
{
	long verified = 0;
	for (long i = 0; i < dvd_file_count(); i++)
	{
		s_dvd_file const *file = dvd_get_file(i);
		if (SDL_strncasecmp(file->path, "D:\\maps\\", 8) ||
			SDL_strcasecmp(file->path + strlen(file->path) - 4, ".map"))
			continue;

		s_cache_file_header header;
		byte expected[sizeof(header)];
		CHECK(dvd_read(file->path, 0, expected, sizeof(expected)));
		CHECK(cache_file_read_header_from_dvd(file->path, &header));
		CHECK(!memcmp(&header, expected, sizeof(expected)));
		if (header.scenario_type == _scenario_type_solo && file->size >= k_maximum_async_read_size + 2 * CACHE_FILE_PAGE_SIZE)
		{
			if (!scenarios[0] || file->size < scenarios[0]->size)
			{
				scenarios[1] = scenarios[0];
				scenarios[0] = file;
			}
			else if (!scenarios[1] || file->size < scenarios[1]->size)
				scenarios[1] = file;
		}
		verified++;
	}
	CHECK(verified && verified == caches && scenarios[1]);
	s_cache_file_header header;
	CHECK(cache_file_read_header_from_dvd("scenarios\\ui\\mainmenu\\mainmenu", &header));
	CHECK(header.scenario_type == _scenario_type_main_menu);
	CHECK(!cache_file_read_header_from_dvd("t:\\maps\\mainmenu.map", &header));
	header.footer_signature = 0;
	CHECK(!cache_file_header_verify(&header, "invalid footer", false));
	CHECK(errors == 3);
	SDL_ClearError();
	printf("Verified %ld cache headers through cache_file_read_header_from_dvd\n", verified);
}

static void test_cache_reads(char const *scenario)
{
	static char const *const paths[] = {
		"D:\\maps\\mainmenu.map", "D:\\maps\\shared.map", "D:\\maps\\single_player_shared.map"
	};
	static e_map_file_index const slots[] = {
		_first_ui_cached_map_file, _first_multiplayer_shared_cached_map_file, _first_single_player_shared_cached_map_file
	};
	cache_file_globals.open_map_file_index = _first_single_player_cached_map_file;
	s_file_handle &current = cached_map_file_get(cache_file_globals.open_map_file_index)->handle;
	current.handle = open_map(scenario);

	bool volatile done = true;
	long volatile bytes = 0;
	for (long i = 0; i < k_shared_resource_database_type_count; i++)
	{
		s_file_handle &shared = cached_map_file_get(slots[i])->handle;
		shared.handle = open_map(paths[i]);
		s_cache_file_header header;
		long offset = cache_file_offset_set_shared_type(0, (e_shared_resource_database_type)i);
		CHECK(cache_file_read(NONE, offset, sizeof(header), &header, &done, _async_category_cache_misc,
			_async_priority_blocking_generic) != NONE);
		async_yield_until_done(&done, false);
		CHECK(done && header.scenario_type == _scenario_type_main_menu + i);
		CHECK(CloseHandle(shared.handle));
		invalidate_file_handle(&shared);
	}

	static byte data[0x40000 + CACHE_FILE_PAGE_SIZE];
	static byte expected[sizeof(data)];
	CHECK(k_maximum_async_read_size == sizeof(data) - CACHE_FILE_PAGE_SIZE);
	CHECK(dvd_read(scenario, CACHE_FILE_PAGE_SIZE, expected, sizeof(expected)));
	SDL_SetAtomicInt(&pause_result, _async_completion_retry + 1);
	long read_id = cache_file_read_ex(NONE, CACHE_FILE_PAGE_SIZE, sizeof(data), data, &bytes, &done,
		_async_category_cache_file_geometry, _async_priority_blocking_generic);
	CHECK(SDL_WaitSemaphoreTimeout(paused, 10000) && paused_id == read_id);
	CHECK(!done && bytes == (long)k_maximum_async_read_size && !memcmp(data, expected, bytes));
	SDL_SignalSemaphore(resume);
	cache_file_close();
	CHECK(done && bytes == sizeof(data) && !memcmp(data, expected, sizeof(data)));
	CHECK(cache_file_globals.open_map_file_index == k_no_cached_map_file_index);

	unsigned long size = GetFileSize(current.handle, NULL);
	CHECK(size != INVALID_FILE_SIZE && size % CACHE_FILE_PAGE_SIZE == 0);
	CHECK(SetFilePointer(current.handle, -1, NULL, FILE_END) == size - 1);
	long high = LONG_MAX;
	CHECK(SetFilePointer(current.handle, -1, &high, FILE_CURRENT) == INVALID_SET_FILE_POINTER);
	CHECK(SetFilePointer(current.handle, 0, NULL, FILE_CURRENT) == size - 1);
	memset(data, 0xCC, sizeof(data));
	SDL_SetAtomicInt(&pause_result, _async_completion_done + 1);
	CHECK(async_read_position(current, data, CACHE_FILE_PAGE_SIZE * 2, size - CACHE_FILE_PAGE_SIZE,
		_async_category_cache_misc, _async_priority_blocking_generic, &bytes, &done) != NONE);
	CHECK(SDL_WaitSemaphoreTimeout(paused, 10000) && !done);
	sound_idle_count = 0;
	waiting_for_sound = true;
	async_yield_until_done(&done, true);
	CHECK(sound_idle_count > 0);
	waiting_for_sound = false;
	async_yield_until_done(&done, true);
	CHECK(done && bytes == CACHE_FILE_PAGE_SIZE && data[bytes] == 0xCC);

	/* Lose the handle between callbacks. Reopening the same path must not
	   redirect a pending read into the new file. */
	memset(data, 0xCC, sizeof(data));
	SDL_SetAtomicInt(&pause_result, _async_completion_retry + 1);
	CHECK(async_read_position(current, data, sizeof(data), 0, _async_category_cache_misc,
		_async_priority_blocking_generic, &bytes, &done) != NONE);
	CHECK(SDL_WaitSemaphoreTimeout(paused, 10000));
	CHECK(!done && bytes == (long)k_maximum_async_read_size);
	CHECK(CloseHandle(current.handle));
	current.handle = open_map(scenario);
	SDL_SignalSemaphore(resume);
	async_yield_until_done(&done, false);
	CHECK(done && bytes == (long)k_maximum_async_read_size && data[bytes] == 0xCC);
	CHECK(worker_error == ERROR_INVALID_HANDLE);
	CHECK(SetFilePointer(current.handle, 0, NULL, FILE_CURRENT) == 0);
	CHECK(CloseHandle(current.handle));
	invalidate_file_handle(&current);
	puts("Verified shared cache routing, retry, close drain, short completion and interrupted read");
}

static void advance_copy(e_cache_copy_state state)
{
	s_cache_file_copy_globals &copy = cache_file_copy_globals;
	for (long step = 0; copy.copy_state != state; step++)
	{
		CHECK(step < 10000 && !main_loading_is_idle());
		async_yield_until_done(&copy.copy_task_is_done, false);
		cache_files_copy_do_work();
	}
	async_yield_until_done(&copy.copy_task_is_done, false);
}

static void start_copy(char const *path, e_cache_file_load_action action)
{
	CHECK(cache_files_copy_map(path, action));
	CHECK(cache_files_get_file_status(path) == _cache_file_pending);
	cache_files_copy_do_work();
	CHECK(cache_files_get_file_status(path) == _cache_file_loading);
}

static void pause_copy(void)
{
	advance_copy(_cache_copy_state_copy_map_data);
	SDL_SetAtomicInt(&pause_result, _async_completion_retry + 1);
	cache_files_copy_do_work();
	CHECK(SDL_WaitSemaphoreTimeout(paused, 10000));
	s_cache_file_copy_globals &copy = cache_file_copy_globals;
	CHECK(copy.copy_state == _cache_copy_state_verify_copy_map_data && copy.copy_task_id == paused_id);
	CHECK(!copy.copy_task_is_done && copy.copy_bytes_transferred == 0 && copy_buffer == copy.buffer);
}

static void check_canceled(char const *path)
{
	s_cache_file_copy_globals &copy = cache_file_copy_globals;
	CHECK(copy.copy_state == _cache_copy_state_halt && copy_buffer);
	cache_files_copy_do_work();
	CHECK(copy.copy_state == _cache_copy_state_halt && !copy.copy_task_is_done);
	HANDLE source = copy.source_file_handle.handle;
	s_file_handle target = cached_map_file_get(copy.copying_to_map_file_index)->handle;
	SDL_SignalSemaphore(resume);
	advance_copy(_cache_copy_state_idle);
	CHECK(copy.finish_reason == _cache_copy_finish_reason_canceled && !copy_buffer);
	CHECK(!file_handle_is_valid(copy.source_file_handle) && !CloseHandle(source));
	CHECK(!cache_file_get_failed_count(path) && cache_files_get_file_status(path) == _cache_file_not_loaded);
	CHECK(GetFileSize(target.handle, NULL) > sizeof(s_cache_file_header));
	s_cache_file_header header;
	unsigned long bytes;
	CHECK(SetFilePointer(target.handle, 0, NULL, FILE_BEGIN) == 0);
	CHECK(ReadFile(target.handle, &header, sizeof(header), &bytes, NULL));
	CHECK(bytes == sizeof(header) && !header.header_signature && !header.footer_signature);
}

static void check_open_map(s_dvd_file const *file, e_shared_resource_database_type type = _shared_resource_database_type_none)
{
	e_map_file_index index = type == _shared_resource_database_type_none ?
		cache_file_globals.open_map_file_index : cached_map_file_get_shared_index(type);
	s_cached_map_file *slot = cached_map_file_get(index);
	s_cache_file_header published = slot->header;
	CHECK(cached_map_file_read_header(index));
	CHECK(!memcmp(&slot->header, &published, sizeof(published)));
	static byte data[0x40000];
	static byte expected[sizeof(data)];
	long volatile bytes;
	bool volatile done;
	for (unsigned long offset = sizeof(s_cache_file_header); offset < file->size; )
	{
		long size = MIN(sizeof(data), file->size - offset);
		CHECK(dvd_read(file->path, offset, expected, size));
		CHECK(cache_file_read_ex(NONE, cache_file_offset_set_shared_type(offset, type), size, data, &bytes, &done,
			_async_category_cache_misc, _async_priority_blocking_generic) != NONE);
		async_yield_until_done(&done, false);
		CHECK(bytes == size && !memcmp(data, expected, size));
		offset += size;
	}
	printf("Verified %lu cached bytes after the header in %s\n", (unsigned long)(file->size - sizeof(s_cache_file_header)), file->path);
}

static void test_copy_failure(char const *path, e_cache_copy_state expected)
{
	start_copy(path, _cache_file_load_action_request_level);
	for (long i = 0; i < k_maximum_cache_file_copy_failures; i++)
	{
		if (i)
			cache_files_copy_do_work();
		advance_copy(expected);
		cache_files_copy_do_work();
		CHECK(cache_file_copy_globals.finish_reason == _cache_copy_finish_reason_failed);
		CHECK(cache_file_copy_globals.copy_state == _cache_copy_state_halt);
		advance_copy(_cache_copy_state_idle);
		CHECK(cache_file_get_failed_count(path) == i + 1);
		CHECK(!copy_buffer && !async_tasks_in_queue());
	}
	CHECK(cache_files_get_file_status(path) == _cache_file_failed_to_load && main_loading_is_idle());
}

static void mount_drives(char const *directory)
{
	CHECK(retail_mount_utility_drives(directory));
	CHECK(!retail_mount_utility_drives(directory));
	unsigned long capacity, size;
	for (e_map_file_index i = _first_secondary_utility_drive_cached_map_file; i <= _last_secondary_utility_drive_cached_map_file; i++)
	{
		char path[32];
		cached_map_file_get_path(i, path, NUMBEROF(path));
		CHECK(!utility_file_open(path, &capacity, &size));
	}
	CHECK(XMountSecondaryUtilityDrive());
}

static void open_slots(bool linked)
{
	tag_files_open();
	CHECK(main_loading_is_idle() && cache_file_globals.open_map_file_index == k_no_cached_map_file_index);
	for (e_map_file_index i = k_first_cached_map_file; i < k_cached_map_files_count; i++)
	{
		s_file_handle file = cached_map_file_get_handle(i);
		if (linked && i == _last_single_player_cached_map_file)
		{
			CHECK(!file_handle_is_valid(file) && !cache_map_file_is_loaded(i));
			continue;
		}
		CHECK(file_handle_is_valid(file));
		CHECK(GetFileSize(file.handle, NULL) == cached_map_file_get_size(i));
		CHECK(SetFilePointer(file.handle, 1, NULL, FILE_END) == INVALID_SET_FILE_POINTER);
		char path[32];
		cached_map_file_get_path(i, path, NUMBEROF(path));
		CHECK(CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
			FILE_FLAG_NO_BUFFERING, NULL) == INVALID_HANDLE_VALUE);
		unsigned long written;
		CHECK(!WriteFile(file.handle, "x", 0xFFFFFFFF, &written, NULL) && !written);
	}
	CHECK(!DeleteFileA("z:\\..\\cache000.map") && !DeleteFileA("D:\\maps\\mainmenu.map"));
	CHECK(CreateFileA("z:\\cache005.map", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
		FILE_FLAG_NO_BUFFERING, NULL) == INVALID_HANDLE_VALUE);
	CHECK(!DeleteFileA("N:/CACHE004.MAP"));
}

static void copy_map(char const *path, e_cache_file_load_action action)
{
	start_copy(path, action);
	advance_copy(_cache_copy_state_idle);
	CHECK(cache_file_copy_globals.finish_reason == _cache_copy_finish_reason_copied && !copy_buffer);
	CHECK(cache_files_get_file_status(path) == _cache_file_loaded);
}

static void test_map_copy(s_dvd_file const *first, s_dvd_file const *second, bool fixture)
{
	s_cache_file_copy_globals &copy = cache_file_copy_globals;
	for (e_map_file_index i = k_first_cached_map_file; i < k_cached_map_files_count; i++)
		CHECK(!cache_map_file_is_loaded(i));
	char const *startup[] = { k_main_menu_scenario_tag, k_multiplayer_shared_scenario_tag, k_single_player_shared_scenario_tag };
	for (char const *path : startup)
	{
		main_loading_idle();
		CHECK(cache_files_get_file_status(path) == _cache_file_pending);
		cache_files_copy_do_work();
		advance_copy(_cache_copy_state_idle);
		CHECK(cache_files_get_file_status(path) == _cache_file_loaded && !copy_buffer);
	}
	if (fixture)
		copy_map("arena", _cache_file_load_action_request_level);

	/* An urgent read overtakes a background retry while another map
	   supersedes that copy. Only the worker can finish the in-flight block. */
	start_copy(second->path, _cache_file_load_action_precache_level);
	pause_copy();
	long interrupted = paused_id;
	s_file_handle source = { open_map(first->path) };
	unsigned long written;
	CHECK(!WriteFile(source.handle, "x", 1, &written, NULL) && !written && GetLastError() == ERROR_ACCESS_DENIED);
	bool volatile done;
	byte signature[4];
	observed_count = 0;
	long urgent = async_read_position(source, signature, sizeof(signature), 0, _async_category_cache_misc,
		_async_priority_blocking_generic, NULL, &done);
	CHECK(async_tasks_in_queue() == 2 && !done);
	CHECK(cache_files_copy_map(first->path, _cache_file_load_action_request_level));
	check_canceled(second->path);
	async_yield_until_done(&done, false);
	CHECK(observed_count >= 2 && observed[0] == urgent && observed[1] == interrupted);
	CHECK(!memcmp(signature, "daeh", 4) && CloseHandle(source.handle));
	CHECK(cache_files_get_file_status(first->path) == _cache_file_pending);
	cache_files_copy_do_work();
	advance_copy(_cache_copy_state_idle);
	CHECK(copy.finish_reason == _cache_copy_finish_reason_copied && main_loading_is_idle() && !copy_buffer);
	CHECK(cache_files_get_file_status(first->path) == _cache_file_loaded);
	s_cache_file_header header;
	CHECK(cache_file_open(first->path, &header) && header.size == first->size);
	e_map_file_index active = cache_file_globals.open_map_file_index;

	start_copy(second->path, _cache_file_load_action_request_level);
	pause_copy();
	CHECK(copy.copying_to_map_file_index != active);
	cache_files_copy_stop(second->path);
	check_canceled(second->path);
	CHECK(main_loading_is_idle() && cache_file_globals.open_map_file_index == active);

	if (fixture)
	{
		/* A stop after the final write can't unwind disk I/O. sep27
		   skips publishing the slot in memory until it is rediscovered. */
		start_copy(second->path, _cache_file_load_action_request_level);
		advance_copy(_cache_copy_state_write_header);
		e_map_file_index target = copy.copying_to_map_file_index;
		SDL_SetAtomicInt(&pause_result, _async_completion_done + 1);
		cache_files_copy_do_work();
		CHECK(SDL_WaitSemaphoreTimeout(paused, 10000) && paused_id == copy.copy_task_id);
		CHECK(copy.copy_state == _cache_copy_state_verify_write_header);
		cache_files_copy_stop(second->path);
		SDL_SignalSemaphore(resume);
		advance_copy(_cache_copy_state_idle);
		CHECK(copy.finish_reason == _cache_copy_finish_reason_canceled && !copy_buffer);
		CHECK(!cache_map_file_is_loaded(target) && cached_map_file_read_header(target));
		CHECK(map_names_are_equal(cached_map_file_get(target)->header.path, second->path));
		cached_map_file_get(target)->header.path.clear();
	}

	/* sep27 clears only the pending action. The name survives and the
	   request runs as a precache after stop. */
	CHECK(cache_files_copy_map(second->path, _cache_file_load_action_request_level));
	cache_files_copy_stop(second->path);
	CHECK(cache_files_get_file_status(second->path) == _cache_file_pending);
	CHECK(cache_files_get_load_action(second->path) == _cache_file_load_action_precache_level);
	cache_files_copy_do_work();
	advance_copy(_cache_copy_state_idle);
	CHECK(cache_files_get_file_status(second->path) == _cache_file_loaded && !copy_buffer);
	CHECK(cache_file_globals.open_map_file_index == active);
	check_open_map(first);
	cache_file_close();
	CHECK(cache_file_open(second->path, &header) && header.size == second->size);
	CHECK(cache_file_globals.open_map_file_index != active);
	check_open_map(second);
	cache_file_close();

	puts("Verified threaded priority, active and pending stops, supersession and slot reuse");
}

static void test_recovery(s_dvd_file const *first, s_dvd_file const *second, bool fixture)
{
	main_loading_idle();
	CHECK(main_loading_is_idle() && !async_tasks_in_queue());
	CHECK(cache_map_file_is_loaded(_first_multiplayer_shared_cached_map_file));
	CHECK(cache_map_file_is_loaded(_first_single_player_shared_cached_map_file));
	CHECK(cache_map_file_is_loaded(_first_ui_cached_map_file));
	CHECK(cache_map_file_is_loaded(_first_multiplayer_cached_map_file) == fixture);
	s_dvd_file const *maps[] = { first, second };
	for (s_dvd_file const *file : maps)
	{
		CHECK(cache_files_get_file_status(file->path) == _cache_file_loaded);
		CHECK(!cache_files_copy_map_start_only(file->path, _cache_file_load_action_request_level));
		s_cache_file_header header;
		CHECK(cache_file_open(file->path, &header));
		if (file == first)
		{
			for (e_shared_resource_database_type type = _shared_resource_database_type_first;
				type < k_shared_resource_database_type_count; type++)
			{
				s_dvd_file const *shared = dvd_find_file(cached_map_file_get_shared(type)->header.path);
				CHECK(shared);
				check_open_map(shared, type);
			}
		}
		check_open_map(file);
		cache_file_close();
	}
	if (fixture)
		test_copy_failure("damaged", _cache_copy_state_verify_copy_map_data);
	test_copy_failure("missing", _cache_copy_state_verify_create_source_file);
	puts("Verified persistent shared and solo maps, no recopy and terminal failure");
}

static void test_shutdown(s_dvd_file const *file)
{
	/* Fill the sep27 queue while the first task is between chunks. A
	   priority change must take effect before the worker retries it. */
	static byte data[0x40000 + CACHE_FILE_PAGE_SIZE];
	enum { count = 150 };
	byte results[count][4] = {};
	bool volatile done[count] = {};
	s_file_handle source = { open_map(file->path) };
	/* Shutdown must release the caller's scratch storage before it goes out of scope. */
	s_async_task task = {};
	void *default_buffer = async_get_buffer(&task, NULL);
	async_release_buffer();
	byte scratch[CACHE_FILE_PAGE_SIZE];
	async_set_buffer(scratch, sizeof(scratch));
	CHECK(async_get_buffer_size() == sizeof(scratch) && async_get_buffer(&task, NULL) == scratch);
	async_release_buffer();
	SDL_SetAtomicInt(&pause_result, _async_completion_retry + 1);
	long first = async_read_position(source, data, sizeof(data), 0, _async_category_cache_misc,
		_async_priority_predicted, NULL, done);
	CHECK(SDL_WaitSemaphoreTimeout(paused, 10000) && paused_id == first);
	long last = NONE;
	for (long i = 1; i < count; i++)
		last = async_read_position(source, results[i], sizeof(results[i]), i * 4, _async_category_cache_misc,
			_async_priority_background_loading, NULL, &done[i]);
	CHECK(async_tasks_in_queue() == count && async_task_change_priority(last, _async_priority_sound));
	observed_count = 0;
	SDL_SignalSemaphore(resume);
	byte header[sizeof(s_cache_file_header)];
	CHECK(dvd_read(file->path, 0, header, sizeof(header)));
	async_dispose();
	CHECK(async_get_buffer_size() == 0x8000 && async_get_buffer(&task, NULL) == default_buffer);
	async_release_buffer();
	CHECK(done[0] && observed[0] == last && observed[1] == first);
	for (long i = 1; i < count; i++)
		CHECK(done[i] && !memcmp(header + i * 4, results[i], 4));
	async_initialize();
	CHECK(!async_tasks_in_queue() && async_get_buffer_size() == 0x8000);
	CHECK(!async_task_change_priority(last, _async_priority_sound));
	CHECK(async_close_file(source, _async_category_none, _async_priority_blocking_generic, done) != NONE);
	async_dispose();
	CHECK(done[0] && !CloseHandle(source.handle));
	puts("Verified full queue, reprioritisation, drain on shutdown and worker restart");
}

int main(int argc, char **argv)
{
	CHECK(argc == 5 && dvd_open(argv[1]));
	long caches, shared;
	CHECK(retail_verify(&caches, &shared));
	bool fixture = !strcmp(argv[3], "fixture");
	CHECK(fixture || !strcmp(argv[3], "retail"));
	char const *mode = argv[4];
	if (fixture)
	{
		CHECK(caches == 7);
		s_file_reference file;
		byte executable[2048];
		file_reference_create_from_path(&file, "default.xbe", false);
		CHECK(file_read_into_buffer(&file, executable, sizeof(executable)));
		CHECK(!memcmp(executable, "XBEH", 4));
	}
	test_files();
	mount_drives(argv[2]);
	main_thread = SDL_GetCurrentThreadID();
	paused = SDL_CreateSemaphore(0);
	resume = SDL_CreateSemaphore(0);
	CHECK(paused && resume);
	async_initialize();
	s_dvd_file const *scenarios[2] = {};
	test_headers(caches, scenarios);
	test_cache_reads(scenarios[0]->path);
	bool language_changed = !strcmp(mode, "language");
	bool build_changed = !strcmp(mode, "build");
	g_global_preferences.current.data.build_number = build_changed ? BUILD_NUMBER - 1 : BUILD_NUMBER;
	g_global_preferences.current.data.last_language = language_changed ? _language_german : get_current_language();
	bool linked = fixture && !strcmp(mode, "linked");
	open_slots(linked);
	CHECK(global_preferences_get_build_number() == BUILD_NUMBER);
	CHECK(global_preferences_get_last_language() == get_current_language());
	CHECK(g_global_preferences.dirty == (language_changed || build_changed));
	if (!strcmp(mode, "recover"))
		test_recovery(scenarios[0], scenarios[1], fixture);
	else if (fixture && !strcmp(mode, "refill"))
	{
		bool missing_first = cache_files_get_file_status(scenarios[0]->path) == _cache_file_not_loaded;
		s_dvd_file const *missing = scenarios[missing_first ? 0 : 1];
		copy_map(missing->path, _cache_file_load_action_request_level);
		s_cache_file_header header;
		CHECK(cache_file_open(missing->path, &header));
		check_open_map(missing);
		cache_file_close();
	}
	else if (!strcmp(mode, "copy"))
		test_map_copy(scenarios[0], scenarios[1], fixture);
	else if (fixture && !strcmp(mode, "interrupt"))
	{
		/* Exit with an active copy after the old header has been flushed. */
		start_copy("damaged", _cache_file_load_action_request_level);
		pause_copy();
		_Exit(0);
	}
	else
	{
		CHECK(fixture && (language_changed || build_changed || linked || !strcmp(mode, "inspect")));
		printf("Recovered slots ");
		for (e_map_file_index i = k_first_cached_map_file; i < k_cached_map_files_count; i++)
			putchar(cache_map_file_is_loaded(i) ? '1' : '0');
		putchar('\n');
	}
	tag_files_close();
	test_shutdown(scenarios[0]);
	SDL_DestroySemaphore(paused);
	SDL_DestroySemaphore(resume);

	HANDLE stale = open_map("D:\\maps\\mainmenu.map");
	HANDLE other = open_map("D:\\maps\\shared.map");
	dvd_close();
	CHECK(dvd_open(argv[1]));
	CHECK(!DeleteFileA("z:\\cache000.map"));
	mount_drives(argv[2]);
	HANDLE current = open_map("D:\\maps\\mainmenu.map");
	CHECK(!CloseHandle(stale) && !CloseHandle(other) && CloseHandle(current));
	dvd_close();
	return 0;
}
