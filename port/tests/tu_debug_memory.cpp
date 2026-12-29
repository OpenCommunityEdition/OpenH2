/* ---------- headers */

#include "files/dvd.h"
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

/* ---------- globals */

bool profile_global_enable;
static long free_bytes = 4096;
static long clock_reads;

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

static bool threads_started;
void threads_initialize(void) { CHECK(!threads_started); threads_started = true; }
void threads_dispose(void) { CHECK(threads_started); threads_started = false; }
void profile_initialize(void) { profile_global_enable = true; }
void profile_enter_private(profile_section *) { abort(); }
void profile_exit_private(profile_section *) { abort(); }
void main_halt_and_catch_fire(void) { abort(); }
void editor_save_progress(void) { abort(); }
void call_fatal_error_callbacks(void) { abort(); }
void stack_walk(short) { abort(); }
void system_stack_dump(unsigned long) { abort(); }
unsigned long XGetLanguage(void) { abort(); }
unsigned long XGetGameRegion(void) { abort(); }
char const *shell_get_version(void) { abort(); }
void error(e_error_priority, char const *, ...) { abort(); }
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

int main(int argc, char **argv)
{
	s_utility_slot slots[k_utility_slot_count] = {};
	CHECK(argc == 3 && !utility_heap_dump_open(true));
	CHECK(dvd_open(argv[1]) && utility_drives_mount(argv[2], slots));
	FILE *file = utility_heap_dump_open(false);
	CHECK(file && !fclose(file));
	system_debug_memory_internal("begin", "test.cpp", 101);
	CHECK(clock_reads == 1);
	check_totals(0, 0);
	for (int i = 0; i < 2; i++)
	{
		cseries_initialize();
		CHECK(threads_started && !profile_global_enable);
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
	puts("Verified TU debug memory tracking");
	return EXIT_SUCCESS;
}
