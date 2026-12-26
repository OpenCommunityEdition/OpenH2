/* ---------- headers */

#include "entry_game_state.inc"
#include "files/utility_drive.h"

#include <SDL3/SDL_stdinc.h>

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "game state line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

static_assert(sizeof(game_state_header) == 0x1288);
static_assert(sizeof(c_gamestate_allocation) == 4);
static_assert(sizeof(s_game_state_globals) == 0x2540);
static_assert(sizeof(s_xbox_game_state_globals) == 0x28);

/* ---------- globals */

static void *saved_copy;

/* ---------- prototypes */

void hold_game_state_write(void);

/* ---------- code */

/* Supply the texture buffer while the game uses its own temporary write path. */
void *texture_cache_malloc(long size, e_texture_cache_allocation speed, char const *, long, void *user_data,
	void (*idle)(void *, void *), void (*terminate)(void *, void *))
{
	CHECK(!saved_copy && size == k_game_state_file_size && speed == _texture_cache_allocation_fast && !user_data);
	CHECK(idle == game_state_idle_save_game_block && terminate == game_state_terminate_save_game_block);
	saved_copy = SDL_malloc(size);
	CHECK(saved_copy);
	return saved_copy;
}

void texture_cache_free(void *pointer, char const *, long)
{
	s_xbox_game_state_globals &storage = xbox_game_state_globals;
	CHECK(pointer && pointer == saved_copy);
	CHECK(xbox::async_test_completion_flag(&storage.write_done));
	bool success = SDL_getenv("OPENH2_TEST_STATE_WRITE") != NULL;
	CHECK(storage.current_file_index == (success ? 1 : 0));
	CHECK(storage.file_valid_for_read[storage.current_file_index] == success);
	CHECK(storage.bytes_written == (success ? storage.buffer_size : 0));
	SDL_free(saved_copy);
	saved_copy = NULL;
}

/* Fail the first resize after the worker has opened a real, short slot. */
bool host_utility_file_resize(FILE *file, unsigned long size)
{
	static bool failed;
	if (!failed && size == k_game_state_temporary_storage_file_size && SDL_getenv("OPENH2_TEST_STATE_RESIZE"))
	{
		failed = true;
		return false;
	}
	return utility_file_resize(file, size);
}

void prepare_game_state_memory(bool exhaust)
{
	if (!exhaust)
	{
		/* The entry check has made only high-end allocations since the stage push. */
		unsigned long address = 0x61000 + physical_memory_get_remaining() - k_game_state_file_size;
		void *base = physical_memory_map_physical_address(address);
		CHECK(base && physical_memory_range_writable(base, k_game_state_file_size));
		SDL_memset(base, 0xA5, k_game_state_file_size);
		return;
	}

	long size = physical_memory_get_remaining() - k_game_state_file_size + k_physical_memory_page_size;
	void *pressure = _physical_memory_malloc(_memory_stage_game_initialize, "test", size, 0, __FILE__, __LINE__);
	CHECK(pressure);
	/* Releasing the journal entry leaves the stage bounds in place until pop. */
	physical_memory_free(pressure);
	CHECK(physical_memory_get_remaining() == k_game_state_file_size - k_physical_memory_page_size);
}

void check_game_state(bool live)
{
	static void *previous_buffer;
	static s_file_handle previous_files[NUMBER_OF_SAVED_GAME_FILES];
	s_game_state_globals &state = game_state_globals;
	s_xbox_game_state_globals &storage = xbox_game_state_globals;
	CHECK(state.initialized == live && storage.buffer_allocated == live && storage.file_open == live);
	if (!live)
	{
		CHECK(!state.base_address && !state.header && !g_gamestate_allocation && !storage.buffer);
		CHECK(!state.cpu_allocation_size && !state.gpu_allocation_size && !state.allocation_size_checksum);
		CHECK(!storage.files[0].handle && !storage.files[1].handle && !saved_copy);
		if (previous_buffer)
		{
			CHECK(XQueryMemoryProtect(previous_buffer) == PAGE_READONLY);
			for (s_file_handle file : previous_files)
				CHECK(GetFileSize(file.handle, NULL) == INVALID_FILE_SIZE);
			previous_buffer = NULL;
		}
		return;
	}

	byte *base = (byte *)state.base_address;
	CHECK(base && state.base_address == state.header && base == storage.buffer);
	CHECK(base == physical_memory_map_physical_address(0x61000 + physical_memory_get_remaining()));
	CHECK(storage.buffer_size == k_game_state_file_size && physical_memory_range_writable(base, storage.buffer_size));
	CHECK((byte *)g_gamestate_allocation == base + sizeof(game_state_header));
	CHECK(state.cpu_allocation_size == 0x128C && !state.gpu_allocation_size);
	CHECK(state.allocation_size_checksum == 0x6520A449);
	for (long i = 0; i < k_game_state_file_size; i++)
		if (i < sizeof(game_state_header) || i >= state.cpu_allocation_size)
			CHECK(!base[i]);

	previous_buffer = base;
	for (short i = 0; i < NUMBER_OF_SAVED_GAME_FILES; i++)
	{
		previous_files[i] = storage.files[i];
		CHECK(!storage.file_valid_for_read[i]);
		if (SDL_getenv("OPENH2_TEST_NO_UTILITY") || (i == 0 && SDL_getenv("OPENH2_TEST_STATE_REJECT")))
		{
			CHECK(!file_handle_is_valid(storage.files[i]));
			continue;
		}
		if (i == 0 && SDL_getenv("OPENH2_TEST_STATE_RESIZE"))
		{
			CHECK(GetFileSize(storage.files[i].handle, NULL) == 2048);
			game_state_write_to_file(i);
			CHECK(!game_state_file_is_valid(i) && !storage.bytes_written && !saved_copy);
			continue;
		}
		CHECK(GetFileSize(storage.files[i].handle, NULL) == k_game_state_temporary_storage_file_size);
		CHECK(SetFilePointer(storage.files[i].handle, 1, NULL, FILE_END) == INVALID_SET_FILE_POINTER);
		if (SDL_getenv("OPENH2_TEST_STATE_WARM"))
		{
			byte header[2048];
			unsigned long count;
			CHECK(SetFilePointer(storage.files[i].handle, 0, NULL, FILE_BEGIN) == 0);
			CHECK(ReadFile(storage.files[i].handle, header, sizeof(header), &count, NULL) && count == sizeof(header));
			for (byte value : header)
				CHECK(value == 0xA0 + i);
		}
	}
	c_allocation_base *allocation = g_gamestate_allocation;
	CHECK(allocation->ALLOCATE(5, __FILE__, __LINE__, NULL, NULL, "test") == base + 0x128C);
	CHECK(state.cpu_allocation_size == 0x1294 && state.allocation_size_checksum == 0x55857B91);
	CHECK(game_state_gpu_malloc("test", NULL, 4) == base + k_game_state_file_size - 4);
	CHECK(state.gpu_allocation_size == 4 && state.allocation_size_checksum == 0x8FCF5F52);
	if (SDL_getenv("OPENH2_TEST_STATE_WRITE"))
	{
		base[k_game_state_file_size - 1] = 0x71;
		hold_game_state_write();
		game_state_write_to_file(1);
		CHECK(saved_copy && storage.stolen_buffer == saved_copy && !xbox::async_test_completion_flag(&storage.write_done));
		base[k_game_state_file_size - 1] = 0;
	}
}
