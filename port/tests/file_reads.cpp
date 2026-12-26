/* ---------- headers */

#include "files/dvd.h"
#include "xbox/files.h"
#include "cache/retail.h"

#include "tag_files/string_ids.h"
#include "cache/cache_files_windows.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"

#include <stddef.h>
#include <stdio.h>

using namespace xbox;

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s (%s)\n", __LINE__, #test, SDL_GetError()); exit(1); } } while (0)

/* ---------- test services */

/* Step one request at a time in place of the Xbox worker thread. The game
   callback owns the actual seek, read, byte count and decision to retry. */
static s_async_task work;
static e_async_completion (*callback)(s_async_task *);
static bool volatile *completion;
static e_async_category work_category;
static long task_id;

long async_task_add(e_async_priority priority, s_async_task *task, e_async_category category,
	e_async_completion (*proc)(s_async_task *), bool volatile *done)
{
	CHECK(!callback && done && priority == _async_priority_blocking_generic);
	csmemcpy(&work, task, sizeof(work));
	callback = proc;
	work_category = category;
	completion = done;
	*done = false;
	return ++task_id;
}

bool async_category_in_queue(e_async_category category)
{
	return callback && work_category == category;
}

static void SwitchToThread(void)
{
	CHECK(callback && completion);
	if (callback(&work) == _async_completion_done)
	{
		*completion = true;
		completion = NULL;
		callback = NULL;
	}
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

#include "file_callers.inc"

static_assert(sizeof(void *) == 4);
static_assert(sizeof(s_file_handle) == 4);
static_assert(sizeof(file_reference_info) == 264);
static_assert(sizeof(s_windows_file_reference_info) == sizeof(s_file_reference));
static_assert(sizeof(s_read_position_task) == sizeof(s_async_task));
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

static char const *test_headers(long caches)
{
	long verified = 0;
	char const *scenario = NULL;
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
			scenario = file->path;
		verified++;
	}
	CHECK(verified && verified == caches && scenario);
	s_cache_file_header header;
	CHECK(cache_file_read_header_from_dvd("scenarios\\ui\\mainmenu\\mainmenu", &header));
	CHECK(header.scenario_type == _scenario_type_main_menu);
	CHECK(!cache_file_read_header_from_dvd("t:\\maps\\mainmenu.map", &header));
	header.footer_signature = 0;
	CHECK(!cache_file_header_verify(&header, "invalid footer", false));
	CHECK(errors == 3);
	SDL_ClearError();
	printf("Verified %ld cache headers through cache_file_read_header_from_dvd\n", verified);
	return scenario;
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
			_async_priority_blocking_generic) != NONE && !done);
		SwitchToThread();
		CHECK(done && header.scenario_type == _scenario_type_main_menu + i);
		CHECK(CloseHandle(shared.handle));
		invalidate_file_handle(&shared);
	}

	static byte data[0x40000 + CACHE_FILE_PAGE_SIZE];
	static byte expected[sizeof(data)];
	CHECK(k_maximum_async_read_size == sizeof(data) - CACHE_FILE_PAGE_SIZE);
	CHECK(dvd_read(scenario, CACHE_FILE_PAGE_SIZE, expected, sizeof(expected)));
	CHECK(cache_file_read_ex(NONE, CACHE_FILE_PAGE_SIZE, sizeof(data), data, &bytes, &done,
		_async_category_cache_file_geometry, _async_priority_blocking_generic) != NONE && !done);
	SwitchToThread();
	CHECK(!done && bytes == (long)k_maximum_async_read_size && !memcmp(data, expected, bytes));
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
	CHECK(async_read_position(current, data, CACHE_FILE_PAGE_SIZE * 2, size - CACHE_FILE_PAGE_SIZE,
		_async_category_cache_misc, _async_priority_blocking_generic, &bytes, &done) != NONE);
	SwitchToThread();
	CHECK(done && bytes == CACHE_FILE_PAGE_SIZE && data[bytes] == 0xCC);

	/* Lose the handle between callbacks. Reopening the same path must not
	   redirect a pending read into the new file. */
	memset(data, 0xCC, sizeof(data));
	CHECK(async_read_position(current, data, sizeof(data), 0, _async_category_cache_misc,
		_async_priority_blocking_generic, &bytes, &done) != NONE);
	SwitchToThread();
	CHECK(!done && bytes == (long)k_maximum_async_read_size);
	CHECK(CloseHandle(current.handle));
	current.handle = open_map(scenario);
	SwitchToThread();
	CHECK(done && bytes == (long)k_maximum_async_read_size && data[bytes] == 0xCC);
	CHECK(GetLastError() == ERROR_INVALID_HANDLE);
	CHECK(SetFilePointer(current.handle, 0, NULL, FILE_CURRENT) == 0);
	CHECK(CloseHandle(current.handle));
	invalidate_file_handle(&current);
	puts("Verified shared cache routing, retry, close drain, short completion and interrupted read");
}

int main(int argc, char **argv)
{
	CHECK((argc == 2 || argc == 3) && dvd_open(argv[1]));
	long caches, shared;
	CHECK(retail_verify(&caches, &shared));
	if (argc == 3)
	{
		CHECK(!strcmp(argv[2], "--fixture") && caches == 4);
		s_file_reference file;
		byte executable[2048];
		file_reference_create_from_path(&file, "default.xbe", false);
		CHECK(file_read_into_buffer(&file, executable, sizeof(executable)));
		CHECK(!memcmp(executable, "XBEH", 4));
	}
	test_files();
	test_cache_reads(test_headers(caches));

	HANDLE stale = open_map("D:\\maps\\mainmenu.map");
	HANDLE other = open_map("D:\\maps\\shared.map");
	dvd_close();
	CHECK(dvd_open(argv[1]));
	HANDLE current = open_map("D:\\maps\\mainmenu.map");
	CHECK(!CloseHandle(stale) && !CloseHandle(other) && CloseHandle(current));
	dvd_close();
	return 0;
}
