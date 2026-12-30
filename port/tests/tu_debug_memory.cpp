/* ---------- headers */

#include <stdexcept>
#include "files/dvd.h"
#include "cache/physical_memory_map.h"
#include "xbox/physical_memory.h"
#include "files/utility_drive.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "data_mining/data_mining.h"
#include "tag_files/files.h"
#include "xbox/tu_cseries.h"
#include "xbox/tu_shell.h"
#include "xbox/memory_dump.h"

#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

#include "tu_shell_calls.h"

/* ---------- globals */

bool profile_global_enable;
static long free_bytes = 4096;
static long clock_reads;
static long halts;
static bool threads_started;
static unsigned long code_size;

/* ---------- code */

/* Supply the same physical counters as the TU replay. */
void test_memory_status(long *available, long *total)
{
	*available = free_bytes;
	*total = 8192;
}

__int64 profile_get_time(void)
{
	clock_reads++;
	return 501;
}

void threads_initialize(void)
{
	CHECK(!threads_started);
	threads_started = true;
	if (next_call)
		called("cseries_initialize");
}

void threads_dispose(void)
{
	CHECK(threads_started);
	threads_started = false;
	if (next_call)
	{
		check_worker_disposed();
		called("cseries_dispose");
	}
}

void profile_initialize(void) { profile_global_enable = true; }
void editor_save_progress(void) { abort(); }
void call_fatal_error_callbacks(void) { abort(); }
void stack_walk(short) { abort(); }
void system_stack_dump(unsigned long) { abort(); }
unsigned long XGetLanguage(void) { return XC_LANGUAGE_ENGLISH; }
unsigned long XGetGameRegion(void) { abort(); }
static void check_other_error(char const *) { abort(); }
bool data_mine_tracking_event(e_data_mine_event) { abort(); }
void data_mine_upload_file(char const *, char const *) { abort(); }

static void check_totals(long heap, long nonheap)
{
	long h, n;
	debug_memory_get_tracked_sizes(&h, &n);
	CHECK(h == heap && n == nonheap);
}

/* TU tracks XMem on the main thread only. The main thread waits here. */
static int SDLCALL check_worker(void *)
{
	void *p = XMemAlloc_Internal(64, 0x00830002);
	CHECK(p && XMemSize_Internal(p, 0x00830002) == 64);
	check_totals(128, 256);
	XMemFree_Internal(p, 0x00830002);
	return 0;
}

int tu_main(void);

void main_time_reset(void) { abort(); }
void *voice_memory_allocate(unsigned long, XALLOC_ATTRIBUTES) { abort(); }
unsigned long voice_memory_size(void *, XALLOC_ATTRIBUTES) { abort(); }
void voice_memory_free(void *, XALLOC_ATTRIBUTES) { abort(); }

bool rasterizer_preinitialize(void)
{
	void const *base;
	CHECK(shell_get_code_module((void const *)tu_main, &base, &code_size));
	check_totals(0, code_size);
	called("rasterizer_preinitialize");
	return true;
}

void errors_initialize(void)
{
	CHECK(!thread_valid(async_thread));
	check_totals(0, code_size + k_runtime_state_size);
	called("errors_initialize");
}

bool rasterizer_is_initialized(void)
{
	called("rasterizer_is_initialized");
	return ready;
}

bool input_initialize(void)
{
	called("input_initialize");
	return true;
}

/* TU tracks both caches separately from the raw font pixel pages. */
static long cache_heap_size(void)
{
	return data_allocation_size(k_font_cache_maximum_character_count, sizeof(s_character_datum), 0) +
		data_allocation_size(k_font_cache_maximum_predicted_count, sizeof(s_font_cache_predicted_datum), 0) +
		data_allocation_size(k_font_cache_maximum_character_count, sizeof(s_font_pixel_datum), 0) +
		lruv_allocation_size(k_font_cache_maximum_character_count) + k_font_hash_table_size +
		data_allocation_size(k_maximum_animation_blocks, sizeof(s_animation_block_datum), 0) +
		data_allocation_size(k_maximum_predicted_animations, sizeof(s_animation_predict_datum), 0) +
		lruv_allocation_size(k_maximum_animation_blocks);
}

static long shell_heap_size(void)
{
	return cache_heap_size() + 2 * k_game_state_file_size;
}

void sound_initialize(void)
{
	void *block = XMemAlloc(256, 0x00830002);
	CHECK(block && XMemSize(block, 0x00830002) == 256);
	check_totals(shell_heap_size(), code_size + k_runtime_state_size + 256);
	XMemFree(block, 0x00830002);
	called("sound_initialize");
}

void main_loop(void)
{
	called("main_loop");
}

void main_halt_and_catch_fire(void)
{
	if (fault && !halts)
	{
		CHECK(next_call == fault);
		long heap = fault == k_fault_at_errors_initialize ? 0 : cache_heap_size();
		if (game_state_globals.initialized)
			heap = shell_heap_size();
		check_totals(heap, code_size + k_runtime_state_size);
	}
	else
	{
		/* system_exit calls the halt service even on success. */
		long size;
		CHECK(!runtime_state_get_buffer_address(&size) && !size && !physical_memory_get_remaining());
		check_totals(0, fault || !ready ? code_size : 0);
	}
	halts++;
}

static void launch(bool initialized, long stop)
{
	next_call = 0;
	halts = 0;
	clock_reads = 0;
	ready = initialized;
	fault = stop;
	try
	{
		CHECK(tu_main() == EXIT_SUCCESS);
		CHECK(halts == (stop ? 2 : 1));
		if (!initialized || stop)
			check_worker_disposed();
	}
	catch (int code)
	{
		/* An uncaught loop exception leaves both the stage and tracker with the caller. */
		CHECK(code == 1 && !g_catch_exceptions && stop == 15 && !halts);
		check_totals(shell_heap_size(), code_size + k_runtime_state_size);
		CHECK(thread_valid(async_thread));
		game_state_dispose();
		async_dispose();
		check_worker_disposed();
		animation_cache_delete();
		CHECK(dvd_file_count());
		shell_platform_unmount();
		runtime_state_shell_dispose();
		physical_memory_stage_pop(_memory_stage_game_initialize);
		physical_memory_dispose();
		debug_memory_manager_dispose();
	}
	check_game_state_disposed();
	check_animation_cache_disposed();
	check_font_cache_disposed();
	check_map_slots(false);
	CHECK(clock_reads == 1);
	CHECK(next_call == (!ready ? 12 : fault ? fault : 26));
	check_totals(0, 0);
	/* The TU thread hooks have empty bodies. Only normal disposal calls the second hook. */
	CHECK(threads_started == (!ready || stop != 0));
	threads_started = false;
}

int main(int argc, char **argv)
{
	s_utility_slot slots[k_utility_slot_count] = {};
	CHECK(argc == 3 && !utility_heap_dump_open(true));
	CHECK(dvd_open(argv[1]) && utility_drives_mount(argv[2], slots));
	CHECK(!utility_saved_games_directory("n:\\sgf"));
	FILE *file = utility_heap_dump_open(false);
	CHECK(file && !fclose(file));
	for (int i = 0; i < 2; i++)
	{
		clock_reads = 0;
		system_debug_memory_internal("begin", "test.cpp", 101);
		CHECK(clock_reads == 1);
		check_totals(0, 0);
		cseries_initialize();
		CHECK(threads_started && !profile_global_enable);
		CHECK(utility_saved_games_directory("n:\\sgf"));
		check_totals(0, 0);
		void *p = debug_malloc(128, 4, "test.cpp", 102, "test", NULL, NULL);
		CHECK(p && !((unsigned long)p & 15));
		debug_xbox_memory_consumer("shell", "test.cpp", 103);
		void *q = XMemAlloc_Internal(256, 0x00830002);
		CHECK(q && XMemSize_Internal(q, 0x00830002) == 256);
		check_totals(128, 256);
		SDL_Thread *worker = SDL_CreateThread(check_worker, "XMem", NULL);
		CHECK(worker);
		int status = -1;
		SDL_WaitThread(worker, &status);
		CHECK(status == 0);
		try
		{
			debug_memory_manager_dispose();
			CHECK(false);
		}
		catch (std::logic_error const &)
		{
			check_totals(128, 256);
		}
		free_bytes = 3072;
		system_debug_memory_internal("load", "test.cpp", 103);
		check_totals(128, 256 + 640);
		debug_dump_memory_by_file();
		debug_dump_memory();
		s_file_reference upload;
		CHECK(upload_heap_dump_start(1, &upload) == 0);
		runtime_state_shell_initialize();
		check_totals(128, 256 + 640 + k_runtime_state_size);
		runtime_state_shell_dispose();
		debug_free(p, "test.cpp", 104);
		XMemFree_Internal(q, 0x00830002);
		xbox_memory_consumer_end();
		check_totals(0, 640);
		cseries_dispose();
		CHECK(!threads_started);
		free_bytes = 4096;
		system_debug_memory_internal("end", "test.cpp", 105);
		CHECK(clock_reads == 1);
		check_totals(0, 0);
		debug_memory_manager_dispose();
	}
	dvd_close();
	launch(true, k_fault_at_errors_initialize);
	launch(true, k_before_game_state);
	launch(true, 0);
	launch(false, 0);
	launch(true, 14); /* sound_initialize */
	launch(true, 15); /* main_loop */
	launch(true, 17); /* sound_dispose */
	g_catch_exceptions = false;
	launch(true, 15);
	g_catch_exceptions = true;
	launch(true, 0);
	CHECK(!dvd_file_count());
	puts("Verified TU debug memory tracking");
	return EXIT_SUCCESS;
}
