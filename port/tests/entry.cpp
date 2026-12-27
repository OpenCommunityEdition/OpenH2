/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "files/dvd.h"
#include "files/player_storage.h"
#include "files/utility_drive.h"
#include "game/campaign.h"
#include "input/controllers.h"
#include "gpu/gpu_sdl.h"
#include "main/game_preferences.h"
#include "main/main.h"
#include "math/periodic_functions.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_preinitialize.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "text/font_cache.h"
#include "text/font_fallback.h"
#include "xbox/files.h"
#include "xbox/physical_pages.h"
#include "xbox/shell.h"

#include <stdio.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <signal.h>
#endif

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

static bool checked_code;
static bool reservation_failed;
static bool maps_opened;
static long previous_vblank_rate;
static int attempts;
static bool device_created;
static int device_attempts;
static SDL_Window *device_window;
static bool halted;
static bool damaged_media;
static bool short_font_read;
static SDL_Semaphore *resume_io;
static bool cseries_disposed;
static void *runtime_buffer;
static SDL_ThreadID main_thread;
static bool worker_started;
static bool worker_joined;
static bool volatile read_done;
static bool masking;
static bool timer_reset;
static char const *fault;

bool profile_global_enable = true;

static struct
{
	bool startup_sequence;
} main_globals;

/* ---------- prototypes */

int host_main(void);
decltype(physical_memory_dispose) host_physical_memory_dispose;
decltype(code_page_is_protected) host_code_page_is_protected;
decltype(vulkan_preinitialize) host_vulkan_preinitialize;
decltype(vulkan_window_new) host_vulkan_window_new;
decltype(rasterizer_initialize) host_rasterizer_initialize;
decltype(rasterizer_is_initialized) host_rasterizer_is_initialized;
decltype(rasterizer_dispose) host_rasterizer_dispose;
void check_input_initialize(SDL_Window *window, bool fail);
void check_input_dispose(void);
void check_player_profiles(bool bad_name);
void check_sound_initialize(void);
void check_sound_disposed(void);
void host_sound_dispose(void);
decltype(cseries_dispose) host_cseries_dispose;
decltype(async_initialize) host_async_initialize;
decltype(async_dispose) host_async_dispose;
decltype(global_preferences_initialize) host_global_preferences_initialize;
decltype(font_initialize) host_font_initialize;
decltype(font_dispose) host_font_dispose;
decltype(font_cache_new) host_font_cache_new;
decltype(font_cache_delete) host_font_cache_delete;
void check_font_cache(bool live);
void queue_cache_read(e_async_category category);
decltype(animation_cache_new) host_animation_cache_new;
decltype(animation_cache_delete) host_animation_cache_delete;
void check_animation_cache(bool live);
decltype(game_state_initialize) host_game_state_initialize;
decltype(game_state_dispose) host_game_state_dispose;
void check_game_state(bool live);
void prepare_game_state_memory(bool exhaust);
decltype(tag_files_open) host_tag_files_open;
decltype(tag_files_close) host_tag_files_close;
void check_map_slots(bool mounted);
decltype(periodic_functions_initialize) host_periodic_functions_initialize;
decltype(periodic_functions_dispose) host_periodic_functions_dispose;

/* ---------- code */

/* Observe calls from the original entry without changing the game link. */
bool code_page_is_protected(void const *address)
{
	CHECK(!checked_code && !attempts && !physical_memory_get_remaining());
	CHECK(address == (void const *)write_protect_code);
	CHECK(host_code_page_is_protected(address));
	CHECK(!host_code_page_is_protected(&checked_code));
	checked_code = true;
	return !SDL_getenv("OPENH2_TEST_REJECT_CODE");
}

bool vulkan_preinitialize(int width, int height, bool *presented)
{
	CHECK(checked_code && !physical_memory_get_remaining());
	CHECK(width == RASTERIZER_TARGET_WIDTH && height == RASTERIZER_TARGET_HEIGHT);
	attempts++;
	if (attempts == 3)
	{
		/* A missed Present must not change the device creation result. */
		*presented = false;
		return true;
	}
	bool created = host_vulkan_preinitialize(width, height, presented);
	CHECK(!SDL_WasInit(0) && *presented == created);
	if (attempts == 1)
	{
		device_created = created;
		CHECK(dvd_file_count() > 0);
		unsigned long capacity, size;
		CHECK(!utility_file_open("n:\\cache004.map", &capacity, &size));
	}
	else
		CHECK(created == device_created);
	return created;
}

void error(e_error_priority priority, char const *format, ...)
{
	if (priority == _error_silent && SDL_getenv("OPENH2_TEST_PROFILE_WRITES") &&
		(!strcmp(format, "failed to open newly created player profile") ||
		 !strcmp(format, "XCreateSaveGame() failed to create meta data for a new saved game file") ||
		 !strcmp(format, "failed to create new player profile")))
	{
		fprintf(stderr, "%s\n", format);
		return;
	}
	if (priority == _error_silent && SDL_getenv("OPENH2_TEST_BAD_PROFILE_NAME") &&
		!strcmp(format, "unterminated player profile name in preferences"))
	{
		fprintf(stderr, "%s\n", format);
		return;
	}
	if (!reservation_failed && SDL_getenv("OPENH2_TEST_OCCUPIED_RANGE") && priority == _error_log &&
		!strcmp(format, "physical_memory_initialize could not reserve the cached address range"))
	{
		fprintf(stderr, "%s\n", format);
		reservation_failed = true;
		return;
	}
	fprintf(stderr, "Unexpected engine error: %s\n", format);
	CHECK(false);
}

/* Isolate the original startup decision from media and controller services. */
bool bink_playback_active(void)
{
	return masking;
}

void main_kick_startup_masking_sequence(bool blocking)
{
	CHECK(!blocking && !masking);
	masking = true;
}

void input_abstraction_reset_controller_detection_timer(void)
{
	CHECK(!timer_reset);
	timer_reset = true;
}

#include "startup.inc"

/* The original shell owns ordering. Record its service calls without
   starting the game or initialising the remaining devices. */
static char const *const calls[] =
{
	"runtime_state_allocate_buffer", "periodic_functions_initialize", "async_initialize", "global_preferences_initialize",
	"font_initialize", "font_cache_new", "tag_files_open", "animation_cache_new", "game_state_initialize",
	"rasterizer_initialize", "rasterizer_is_initialized", "input_initialize",
	"sound_initialize", "main_loop", "game_state_dispose", "sound_dispose",
	"input_dispose", "rasterizer_dispose", "animation_cache_delete",
	"periodic_functions_dispose", "tag_files_close", "font_dispose", "font_cache_delete", "async_dispose"
};

static unsigned int next_call;
static long runtime_bytes = 32;

static void record_call(char const *name, bool inject_fault = true)
{
	CHECK(!halted && next_call < NUMBEROF(calls) && !strcmp(calls[next_call], name));
	if (next_call)
	{
		long used;
		CHECK(runtime_state_get_buffer_address(&used) && used == runtime_bytes);
	}
	next_call++;
	if (inject_fault && fault && !strcmp(name, fault))
		throw name;
}

void main_halt_and_catch_fire(void)
{
	CHECK(fault && !halted && next_call && !strcmp(calls[next_call - 1], fault));
	CHECK(physical_memory_get_remaining() > 0);
	halted = true;
}

/* Only the runtime provider sees these hooks. Dirty the pages so the
   zeroing check is independent of the host allocator. */
extern "C" void *SDLCALL host_SDL_aligned_alloc(size_t alignment, size_t size)
{
	CHECK(!profile_global_enable && attempts == 1 && !SDL_WasInit(0));
	CHECK(alignment == k_physical_memory_page_size && size == k_runtime_state_size);
	unsigned long capacity, length;
	FILE *file = utility_file_open("n:\\cache004.map", &capacity, &length);
	if (SDL_getenv("OPENH2_TEST_NO_UTILITY"))
		CHECK(!file);
	else
	{
		CHECK(file && capacity == 0x11800000 && !fclose(file));
		CHECK(length == (maps_opened || SDL_getenv("OPENH2_TEST_MAP_WARM") ? capacity : 0));
	}
	CHECK(!rasterizer_globals.pal && rasterizer_globals.vblank_rate == previous_vblank_rate);
	CHECK(!rasterizer_globals.widescreen && !rasterizer_globals.letterbox);
	CHECK(!rasterizer_globals.progressive && !rasterizer_globals.hdtv);

	void *base = _physical_memory_malloc(_memory_stage_game_initialize, "entry", 1, 0, __FILE__, __LINE__);
	CHECK(base);
	physical_memory_free(base);
	record_call("runtime_state_allocate_buffer");
	fault = SDL_getenv("OPENH2_TEST_SHELL_FAULT");
	if (fault && !strcmp(fault, "runtime_state_allocate_buffer"))
		return NULL;
	runtime_buffer = SDL_aligned_alloc(alignment, size);
	CHECK(runtime_buffer);
	/* Enter real_math_initialize with downward x87 rounding and upward
	   SSE rounding. Only the x87 control word should change. */
	unsigned short const control = 0x077F;
	__asm__ volatile("fldcw %0" : : "m"(control));
	__builtin_ia32_ldmxcsr(0x5F80);
	return SDL_memset(runtime_buffer, 0xA5, size);
}

extern "C" void SDLCALL host_SDL_aligned_free(void *buffer)
{
	CHECK(buffer && buffer == runtime_buffer && !*shell_get_command_line());
	CHECK(!worker_started || (worker_joined && read_done));
	CHECK(physical_memory_get_remaining() > 0);
	SDL_aligned_free(buffer);
	runtime_buffer = NULL;
}

void cseries_dispose(void)
{
	long used;
	CHECK(!cseries_disposed && !runtime_buffer && !*shell_get_command_line());
	CHECK(!runtime_state_get_buffer_address(&used) && !used);
	host_cseries_dispose();
	cseries_disposed = true;
}

void physical_memory_dispose(void)
{
	/* The entry allocation consumes a page until stage pop. Disposal
	   clears the bounds even if the shell skipped that pop. */
	CHECK(cseries_disposed && physical_memory_get_remaining() == 0x30E4000);
	host_physical_memory_dispose();
}

void profile_enter_private(profile_section *) { abort(); }
void profile_exit_private(profile_section *) { abort(); }

static e_async_completion read_header(s_async_task *task)
{
	CHECK(SDL_GetCurrentThreadID() != main_thread);
#ifdef _WIN32
	CHECK(GetThreadPriority(GetCurrentThread()) == THREAD_PRIORITY_ABOVE_NORMAL);
#endif
	CHECK(async_get_buffer_size() == 0x8000);
	void *buffer = async_get_buffer(task, NULL);
	CHECK(buffer && dvd_read("D:\\default.xbe", 0, buffer, 4) && !memcmp(buffer, "XBEH", 4));
	async_release_buffer();
	return _async_completion_done;
}

void periodic_functions_initialize(void)
{
	unsigned short control;
	__asm__ volatile("fnstcw %0" : "=m"(control));
	CHECK(control == 0x027F && (__builtin_ia32_stmxcsr() & 0xFFC0) == 0x5F80);
	__builtin_ia32_ldmxcsr(0x1F80);
	long used;
	byte const *base = (byte const *)runtime_state_get_buffer_address(&used);
	CHECK(base && base == runtime_buffer && !used && !((uintptr_t)base & k_physical_memory_page_mask));
	for (long i = 0; i < k_runtime_state_size; i++)
		CHECK(!base[i]);
	CHECK(runtime_state_malloc("entry", "byte", 1) == base);
	CHECK(runtime_state_malloc_aligned("entry", "block", 16, 4) == base + 16);
	printf("Command line [%s]\n", shell_get_command_line());
	record_call(__func__);
	host_periodic_functions_initialize();
}

void periodic_functions_dispose(void)
{
	record_call(__func__);
	host_periodic_functions_dispose();
}

extern "C" SDL_Semaphore *SDLCALL host_SDL_CreateSemaphore(Uint32 initial_value)
{
	CHECK(!initial_value);
	if (SDL_getenv("OPENH2_TEST_SEMAPHORE_FAILURE"))
	{
		SDL_SetError("Failed to create test semaphore");
		return NULL;
	}
	return SDL_CreateSemaphore(initial_value);
}

void async_initialize(void)
{
	record_call(__func__, false);
	if (fault && !strcmp(fault, __func__) && !SDL_getenv("OPENH2_TEST_SEMAPHORE_FAILURE"))
		dvd_close();
	host_async_initialize();
	worker_started = true;
	main_thread = SDL_GetCurrentThreadID();
	s_async_task task = {};
	CHECK(async_task_add(_async_priority_blocking_generic, &task, _async_category_cache_misc,
		read_header, &read_done) != NONE);
}

void async_dispose(void)
{
	CHECK(!worker_joined);
	if (!halted && !SDL_getenv("OPENH2_TEST_SHELL_FAILURE"))
		record_call(__func__);
	host_async_dispose();
	worker_joined = true;
	CHECK(!worker_started || read_done);
}

SDL_Window *vulkan_window_new(int width, int height, bool immediate, bool hidden)
{
	CHECK(!device_window && !hidden);
	CHECK(immediate == (rasterizer_debug_options.vblank_interval == 0));
	CHECK(width == 640 && height == 480);
	device_attempts++;
	if (device_created || SDL_getenv("OPENH2_TEST_SHELL_FAILURE"))
		device_window = host_vulkan_window_new(width, height, immediate, true);
	else
	{
		/* Dummy video has no Vulkan. Keep the SDL lifetime for unrelated shell tests. */
		CHECK(SDL_InitSubSystem(SDL_INIT_VIDEO));
		device_window = SDL_CreateWindow("OpenH2", width, height, SDL_WINDOW_HIDDEN);
	}
	return device_window;
}

static void check_rasterizer(short x, short y, short rate)
{
	CHECK(host_rasterizer_is_initialized() && device_window && !rasterizer_globals.initialized);
	CHECK(SDL_WasInit(SDL_INIT_VIDEO) && !SDL_WasInit(SDL_INIT_AUDIO | SDL_INIT_GAMEPAD));
	CHECK(rasterizer_globals.frame_index == 1 && rasterizer_get_vblank_rate() == rate);
	CHECK(rasterizer_globals.clip_planes.z_near == 0.015625f && rasterizer_globals.clip_planes.z_far == 1024.0f);
	rectangle2d screen, frame;
	rasterizer_get_screen_bounds(&screen);
	rasterizer_get_frame_bounds(&frame);
	CHECK(!screen.x0 && !screen.y0 && screen.x1 == 640 && screen.y1 == 480);
	CHECK(frame.x0 == x && frame.y0 == y && frame.x1 == 640 - x && frame.y1 == 480 - y);
	rasterizer_device_parameters const &parameters = rasterizer_globals.device_parameters;
	CHECK(!parameters.floating_point_zbuffer && !parameters.allow_lazy_swap);
	CHECK(parameters.vblank_interval == rasterizer_debug_options.vblank_interval);
	CHECK(parameters.flicker_filter == 3 && parameters.soft_display_filter);
	if (device_created)
	{
		bool presented;
		CHECK(vulkan_present(device_window, 0, 0, 0, &presented) && presented);
		vulkan_resize();
		CHECK(vulkan_present(device_window, 0, 0, 0, &presented) && presented);
		int width, height;
		vulkan_size(&width, &height);
		CHECK(width == 640 && height == 480);
	}
}

void rasterizer_initialize(void)
{
	record_call(__func__);
	CHECK(!host_rasterizer_is_initialized() && rasterizer_debug_options.vblank_interval == 1);
	host_rasterizer_initialize();
	CHECK(device_attempts == 1);
	if (!SDL_getenv("OPENH2_TEST_SHELL_FAILURE"))
	{
		host_rasterizer_initialize();
		check_rasterizer(48, 36, 60);
	}
}

bool rasterizer_is_initialized(void)
{
	record_call(__func__);
	bool ready = host_rasterizer_is_initialized();
	CHECK(ready == !SDL_getenv("OPENH2_TEST_SHELL_FAILURE"));
	return ready;
}

static void check_rasterizer_dispose(void)
{
	CHECK(host_rasterizer_is_initialized() == (device_window != NULL));
	host_rasterizer_dispose();
	CHECK(!host_rasterizer_is_initialized() && !SDL_WasInit(SDL_INIT_VIDEO));
	int width, height;
	vulkan_size(&width, &height);
	CHECK(!width && !height);
	device_window = NULL;
}

void rasterizer_dispose(void)
{
	if (!halted && !SDL_getenv("OPENH2_TEST_SHELL_FAILURE"))
		record_call(__func__);
	CHECK(!SDL_WasInit(SDL_INIT_GAMEPAD));
	check_rasterizer_dispose();
}

bool input_initialize(void)
{
	CHECK(host_rasterizer_is_initialized());
	record_call(__func__, false);
	check_input_initialize(device_window, fault && !strcmp(fault, __func__));
	return true;
}

void input_dispose(void)
{
	check_sound_disposed();
	if (!halted && !SDL_getenv("OPENH2_TEST_SHELL_FAILURE"))
		record_call(__func__);
	CHECK(host_rasterizer_is_initialized() == (device_window != NULL));
	check_input_dispose();
}

void main_loop(void)
{
	record_call(__func__);
	if (SDL_getenv("OPENH2_TEST_SAVE") || SDL_getenv("OPENH2_TEST_WARM"))
		check_player_profiles(SDL_getenv("OPENH2_TEST_BAD_PROFILE_NAME") != NULL);
	if (SDL_getenv("OPENH2_TEST_MAP_SAVE"))
		global_preferences_flush();
	/* Even the XDEMOS command ends in a space. Preserve the original
	   comparison with "xdemo" and the ensuing masking sequence. */
	main_globals.startup_sequence = true;
	CHECK(main_startup_sequence() && masking && timer_reset);
	CHECK(!main_startup_sequence());
}

/* Simulate a host short read after measuring the file at open. */
FILE *host_utility_preferences_open(unsigned long *size)
{
	FILE *file = utility_preferences_open(size);
	if (file && SDL_getenv("OPENH2_TEST_READ_FAILURE"))
		(*size)++;
	return file;
}

void global_preferences_initialize(void)
{
	record_call(__func__);
	async_yield_until_done(&read_done, false);
	CHECK(read_done && !async_tasks_in_queue());
	host_global_preferences_initialize();
	bool warm = SDL_getenv("OPENH2_TEST_WARM") != NULL;
	long solo, coop;
	global_preferences_get_last_campaign_difficulty(&solo);
	global_preferences_get_last_campaign_difficulty_coop(&coop);
	CHECK(solo == (warm ? _campaign_difficulty_level_hard : _campaign_difficulty_level_normal));
	CHECK(coop == _campaign_difficulty_level_normal);
	bool maps = SDL_getenv("OPENH2_TEST_MAP_SLOTS") != NULL;
	CHECK(global_preferences_get_last_language() == (maps ? _language_english : warm ? _language_german : _language_invalid));
	CHECK(global_preferences_get_last_font_language() ==
		(maps || SDL_getenv("OPENH2_TEST_FONT_WARM") ? _language_english : _language_invalid));
	CHECK(global_preferences_get_build_number() == (warm || maps ? BUILD_NUMBER : 0));
	if (SDL_getenv("OPENH2_TEST_SAVE"))
	{
		global_preferences_set_last_language(_language_german);
		global_preferences_set_last_campaign_difficulty(_campaign_difficulty_level_hard);
		global_preferences_set_build_number(BUILD_NUMBER);
		global_preferences_set_last_used_player_profile(_controller0, L"Absent");
		global_preferences_set_last_used_player_profile(_controller1, L"dEfAuLt");
		global_preferences_set_last_used_player_profile(_controller2, L"\x9810\x8a2d");
		global_preferences_set_last_used_player_profile(_controller3, L"01234567890123456789012345678901");
		host_global_preferences_initialize();
		CHECK(global_preferences_get_last_language() == _language_german);
		global_preferences_flush();
	}
}

/* Hold the final transfer until teardown waits on the worker. */
extern "C" void SDLCALL host_SDL_WaitCondition(SDL_Condition *condition, SDL_Mutex *mutex)
{
	if (resume_io)
		SDL_SignalSemaphore(resume_io);
	SDL_WaitCondition(condition, mutex);
}

static void hold_io(void)
{
	CHECK(!resume_io);
	resume_io = SDL_CreateSemaphore(0);
	CHECK(resume_io);
}

static void finish_held_io(void)
{
	if (resume_io)
	{
		SDL_DestroySemaphore(resume_io);
		resume_io = NULL;
	}
}

static e_async_completion wait_for_disposal(s_async_task *)
{
	CHECK(SDL_GetCurrentThreadID() != main_thread);
	CHECK(SDL_WaitSemaphoreTimeout(resume_io, 5000));
	return _async_completion_done;
}

void hold_game_state_write(void)
{
	/* A higher priority task keeps the write queued even on a fast disk. */
	static bool volatile done;
	s_async_task task = {};
	hold_io();
	CHECK(async_task_add(_async_priority_blocking_generic, &task, _async_category_cache_misc,
		wait_for_disposal, &done) != INVALID_ASYNC_TASK_ID);
}

/* Fail a worker read after the cache has passed its startup checks. */
namespace xbox
{
decltype(ReadFile) host_ReadFile;

BOOL ReadFile(HANDLE handle, void *buffer, unsigned long count, unsigned long *bytes_read, void *overlapped)
{
	if (resume_io)
		CHECK(SDL_WaitSemaphoreTimeout(resume_io, 5000));
	char const *failure = SDL_getenv("OPENH2_TEST_FONT_READ");
	if (failure && count && ((!strcmp(failure, "table") && count == utility_fonts[0].capacity) ||
		(!strcmp(failure, "header") && count == sizeof(s_font_header))))
	{
		CHECK(SDL_GetCurrentThreadID() != main_thread);
		short_font_read = true;
		count--;
	}
	return host_ReadFile(handle, buffer, count, bytes_read, overlapped);
}
}

void font_initialize(void)
{
	record_call(__func__);
	host_font_initialize();
	if (SDL_getenv("OPENH2_TEST_FONT_SAVE"))
		global_preferences_flush();
}

void font_dispose(void)
{
	record_call(__func__);
	host_font_dispose();
}

static void check_font_headers(void)
{
	CHECK(!async_tasks_in_queue());
	CHECK(short_font_read == (SDL_getenv("OPENH2_TEST_FONT_READ") != NULL));
	CHECK(damaged_media == (SDL_getenv("OPENH2_TEST_DAMAGED_MEDIA") != NULL));
	if (damaged_media)
	{
		CHECK(global_preferences_get_last_font_language() == _language_invalid);
		for (long i = 0; i < k_public_font_id_count; i++)
			CHECK(font_get_font_index((e_font_id)i) == _font_index_fallback);
		return;
	}
	e_language language = get_current_language();
	if (!strcmp(SDL_getenv("SDL_PREFERRED_LOCALES"), "de"))
		CHECK(language == _language_german);
	e_language table = language == _language_german ? _language_english : language;
	CHECK(global_preferences_get_last_font_language() == table);
	s_file_last_modification_date date;
	global_preferences_get_last_fonts_modification_date(&date);
	Uint64 creation_date = dvd_creation_date();
	CHECK(!memcmp(&date, &creation_date, sizeof(date)));
	for (long i = 0; i < k_public_font_id_count; i++)
	{
		e_font_id id = (e_font_id)i;
		e_font_index index = font_get_font_index(id);
		CHECK(index >= 0 && index < k_maximum_font_index_count);
		CHECK(file_handle_is_valid(font_index_get_file(index)));
		CHECK(font_get_header(id) && font_get_header(id)->version == k_font_version);
		CHECK(font_get_line_height(id) > 0);
		if (SDL_getenv("OPENH2_TEST_FONT_FIXTURE"))
		{
			CHECK(index == (i & 1));
			CHECK(font_get_line_height(id) == 14 + index);
		}
	}
}

void font_cache_new(void)
{
	record_call(__func__, !SDL_getenv("OPENH2_TEST_CACHE_FAILURE"));
	check_font_headers();
	host_font_cache_new();
	check_font_cache(true);
}

static void dispose_cache(void (*dispose)(void), e_async_category category)
{
	CHECK(worker_joined == (halted || SDL_getenv("OPENH2_TEST_SHELL_FAILURE")));
	if (!worker_joined && !damaged_media)
	{
		hold_io();
		queue_cache_read(category);
	}
	dispose();
	finish_held_io();
}

void font_cache_delete(void)
{
	if (!halted && !SDL_getenv("OPENH2_TEST_SHELL_FAILURE"))
	{
		record_call(__func__);
		check_font_cache(true);
	}
	dispose_cache(host_font_cache_delete, _async_category_text);
	check_font_cache(false);
}

void damaged_media_halt_and_display_error(void)
{
	CHECK(!damaged_media && SDL_GetCurrentThreadID() == main_thread);
	damaged_media = true;
	fprintf(stderr, "Failed to cache fonts\n");
}

s_font_header const *k_fallback_font_header;
void font_cache_flush(void) { abort(); }
void font_cache_idle(void) { abort(); }
void async_idle(void) { abort(); }

void tag_files_open(void)
{
	record_call(__func__);
	host_tag_files_open();
	maps_opened = true;
	CHECK(global_preferences_get_last_language() == get_current_language());
	CHECK(global_preferences_get_build_number() == BUILD_NUMBER);
	check_map_slots(true);
}

void tag_files_close(void)
{
	record_call(__func__);
	host_tag_files_close();
	check_map_slots(true);
}

void animation_cache_new(void)
{
	record_call(__func__, !SDL_getenv("OPENH2_TEST_CACHE_FAILURE"));
	host_animation_cache_new();
	check_animation_cache(true);
	host_animation_cache_new();
	check_animation_cache(true);
}

void animation_cache_delete(void)
{
	if (!halted && !SDL_getenv("OPENH2_TEST_SHELL_FAILURE"))
	{
		record_call(__func__);
		check_animation_cache(true);
	}
	dispose_cache(host_animation_cache_delete, _async_category_cache_file_animation);
	check_animation_cache(false);
}

void game_state_initialize(void)
{
	bool exhaust = SDL_getenv("OPENH2_TEST_STATE_MEMORY") != NULL;
	record_call(__func__, !exhaust);
	check_game_state(false);
	prepare_game_state_memory(exhaust);
	host_game_state_initialize();
	host_game_state_initialize();
	check_game_state(true);
}

void game_state_dispose(void)
{
	if (!halted && !SDL_getenv("OPENH2_TEST_SHELL_FAILURE"))
		record_call(__func__);
	CHECK(!worker_joined);
	if (SDL_getenv("OPENH2_TEST_STATE_WRITE"))
		CHECK(halted && resume_io && async_category_in_queue(_async_category_saved_games));
	host_game_state_dispose();
	finish_held_io();
	check_game_state(false);
}

void sound_initialize(void)
{
	record_call(__func__, false);
	check_sound_initialize();
	runtime_bytes = 0x1B7DC;
	if (fault && !strcmp(fault, __func__))
		throw __func__;
}

void sound_dispose(void)
{
	record_call(__func__);
	host_sound_dispose();
	check_sound_disposed();
}

static void check_launch_restart(void)
{
	SDL_Environment *environment = SDL_GetEnvironment();
	CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_LAUNCH_TITLE", "XDEMOS", true));
	CHECK(shell_platform_initialize() && !strcmp(shell_get_command_line(), "xdemo "));
	CHECK(shell_platform_initialize() && !strcmp(shell_get_command_line(), "xdemo "));
	char const *const near_misses[] = { "", "xdemos", "XDEMOS ", "XDEMOS2" };
	for (char const *title : near_misses)
	{
		CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_LAUNCH_TITLE", title, true));
		char const *launch = shell_platform_launch_title();
		CHECK(*title ? launch && !strcmp(launch, title) : !launch);
		CHECK(shell_platform_initialize() && !*shell_get_command_line());
	}
	CHECK(SDL_UnsetEnvironmentVariable(environment, "OPENH2_LAUNCH_TITLE"));
	CHECK(!shell_platform_launch_title());
	CHECK(shell_platform_initialize() && !*shell_get_command_line());
	shell_platform_dispose();
}

/* A native C++ catch must leave the host's fault policy intact. Use a
   synthetic exception or signal with a handler confined to this test. */
#ifdef _WIN32
static void check_host_fault(void)
{
	__try
	{
		shell_platform_run([] { RaiseException(0xE0000400, 0, 0, NULL); }, main_halt_and_catch_fire);
		CHECK(false);
	}
	__except (GetExceptionCode() == 0xE0000400 ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
	{
	}
}
#else
static volatile sig_atomic_t received_signal;

static void check_host_fault(void)
{
	struct sigaction action = {}, previous;
	sigemptyset(&action.sa_mask);
	action.sa_handler = [](int value) { received_signal = value; };
	CHECK(sigaction(SIGFPE, &action, &previous) == 0);
	shell_platform_run([] { raise(SIGFPE); }, main_halt_and_catch_fire);
	CHECK(sigaction(SIGFPE, &previous, NULL) == 0);
	CHECK(received_signal == SIGFPE);
}
#endif

/* COFF also resolves unused variant, data, pool, pause and screenshot paths. */
bool game_variant_get_by_name(wchar_t const *, s_game_variant *, long *) { abort(); }
s_game_variant *build_default_game_variant(s_game_variant *, e_game_variant_type) { abort(); }

long memory_pool_allocation_size(long)
{
	abort();
}

void memory_pool_initialize(s_memory_pool *, char const *, long, c_allocation_base *)
{
	abort();
}

void main_time_reset(void)
{
	abort();
}

bool game_is_available(void)
{
	abort();
}

bool game_is_ui_shell(void)
{
	abort();
}

float screenshot_mipmap_lod_bias(void)
{
	abort();
}

void system_exit(int code)
{
	CHECK(!SDL_WasInit(SDL_INIT_GAMEPAD));
	CHECK(!device_window && !host_rasterizer_is_initialized() && !SDL_WasInit(SDL_INIT_VIDEO));
	check_game_state(false);
	check_map_slots(false);
	check_animation_cache(false);
	check_font_cache(false);
	if (SDL_getenv("OPENH2_TEST_CACHE_FAILURE"))
	{
		CHECK(halted);
		host_font_cache_new();
		check_font_cache(true);
		host_animation_cache_new();
		check_animation_cache(true);
		host_animation_cache_delete();
		check_animation_cache(false);
		host_font_cache_delete();
		check_font_cache(false);
	}
	CHECK(code == EXIT_SUCCESS && !physical_memory_get_remaining());
	CHECK(cseries_disposed && !runtime_buffer && !*shell_get_command_line());
	CHECK(!utility_saved_games_directory("n:\\sgf"));
	CHECK(!player_profile_exists("u:\\000000000001\\profile"));
	CHECK(!dvd_file_count() && !XMountSecondaryUtilityDrive());
	CHECK(!utility_font_directory);
	for (long i = 0; i < k_public_font_id_count; i++)
		CHECK(font_get_font_index((e_font_id)i) == _font_index_fallback);
	for (s_utility_font const &font : utility_fonts)
		CHECK(!font.file);
	CHECK(!global_preferences_get_build_number());
	CHECK(next_call && halted == (fault != NULL));
	if (!halted && !SDL_getenv("OPENH2_TEST_SHELL_FAILURE"))
		CHECK(next_call == NUMBEROF(calls));
	printf(halted ? "Halted in %s\n" : "Returned after %s\n", calls[next_call - 1]);
}

int main(void)
{
	if (SDL_getenv("OPENH2_TEST_OCCUPIED_RANGE"))
	{
		byte *occupied = (byte *)(0x80061000 + 16 * k_physical_memory_page_size);
		CHECK(physical_pages_allocate(occupied, k_physical_memory_page_size, true));
		*occupied = 37;
		CHECK(host_main() == EXIT_FAILURE && reservation_failed && !next_call);
		CHECK(!physical_memory_get_remaining() && !dvd_file_count() && !XMountSecondaryUtilityDrive());
		CHECK(*occupied == 37 && physical_pages_free(occupied, k_physical_memory_page_size));
		checked_code = false;
		attempts = 0;
	}
	int result = host_main();
	if (result != EXIT_SUCCESS)
		return result;
	if (SDL_getenv("OPENH2_TEST_RESTART"))
	{
		/* Reset test observations only. Reuse the same drives and engine globals. */
		SDL_Environment *environment = SDL_GetEnvironment();
		char const *const overrides[] =
		{
			"OPENH2_LAUNCH_TITLE", "OPENH2_TEST_SHELL_FAULT", "OPENH2_TEST_SHELL_FAILURE",
			"OPENH2_TEST_SEMAPHORE_FAILURE", "OPENH2_TEST_CACHE_FAILURE", "OPENH2_TEST_STATE_WRITE",
			"OPENH2_TEST_SOUND_MEMORY", "OPENH2_TEST_SOUND_PLATFORM_FAULT", "OPENH2_TEST_SOUND_SHARED_FAULT"
		};
		for (char const *name : overrides)
			CHECK(SDL_UnsetEnvironmentVariable(environment, name));
		previous_vblank_rate = rasterizer_globals.vblank_rate;
		checked_code = halted = cseries_disposed = false;
		worker_started = worker_joined = false;
		read_done = false;
		masking = timer_reset = false;
		attempts = device_attempts = next_call = 0;
		runtime_bytes = 32;
		fault = NULL;
		CHECK(host_main() == EXIT_SUCCESS);
	}
	check_launch_restart();
	check_host_fault();
	rasterizer_determine_display_parameters(3, 0x01);
	CHECK(rasterizer_globals.pal && rasterizer_globals.vblank_rate == 50);
	CHECK(rasterizer_globals.widescreen && !rasterizer_globals.letterbox);
	CHECK(!rasterizer_globals.progressive && !rasterizer_globals.hdtv);
	if (device_created)
	{
		host_rasterizer_initialize();
		check_rasterizer(48, 36, 50);
		check_rasterizer_dispose();
	}
	rasterizer_determine_display_parameters(3, 0x58);
	CHECK(rasterizer_globals.pal && rasterizer_globals.vblank_rate == 60);
	CHECK(!rasterizer_globals.widescreen && rasterizer_globals.letterbox);
	CHECK(rasterizer_globals.progressive && rasterizer_globals.hdtv);
	if (device_created)
	{
		for (short interval = 0; interval <= 1; interval++)
		{
			rasterizer_debug_options.vblank_interval = interval;
			host_rasterizer_initialize();
			check_rasterizer(32, 24, 60);
			check_rasterizer_dispose();
		}
		check_rasterizer_dispose();
	}

	/* Non-PAL leaves the previous rate alone. Repeat after teardown. */
	CHECK(rasterizer_preinitialize() == device_created && attempts == 2);
	CHECK(!rasterizer_globals.pal && rasterizer_globals.vblank_rate == 60);
	CHECK(!rasterizer_globals.widescreen && !rasterizer_globals.letterbox);
	CHECK(!rasterizer_globals.progressive && !rasterizer_globals.hdtv);
	CHECK(rasterizer_preinitialize() && attempts == 3);
	puts(device_created ? "Verified sep27 entry and Vulkan presentation" : "Verified sep27 entry after device failure");
}
