/* ---------- headers */

#include <SDL3/SDL_stdinc.h>
#include "cache/geometry_cache.h"
#include "cache/physical_memory_map.h"
#include "main/main.h"
#include "networking/online/voice_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_xbox_shell.h"
#include "xbox/physical_memory.h"
#include "xbox/physical_pages.h"
#include "xbox/tu_shell.h"
#include "xbox/tu_system.h"
#include "xbox/tu_cseries.h"
#include "tu_runtime_state.h"
#include "tu_shell_calls.h"

/* ---------- constants */

/* The array has a 76-byte header and twelve in-use words after the records. */
enum
{
	k_sound_array_end = 220 + 76 + 384 * 188 + 12 * 4,
	k_sound_memory_offset = (k_sound_array_end + 15) & ~15,
	k_sound_memory_end = k_sound_memory_offset + 204
};

/* ---------- globals */

static long cseries_step;
static bool halted;
#ifdef DEBUG
static bool tracked;
static void const *tracked_runtime;
static bool expect_collision;
static bool expect_warning;
static long assert_step;
static long debug_calls;
#endif

/* ---------- code */

#ifndef OPENH2_TEST_RESTART
/* TU requests in order. Native pixel records also keep a four-byte read count. */
static unsigned int const cache_sizes[] =
{
	0x708C, 0xC6C, k_font_hash_table_size, 0x7800, 0x208C, 0x30FC,
	0x208C, 0x65C, 0x30FC
};
static void *cache_blocks[NUMBEROF(cache_sizes)];
static long cache_count;
static long fail_at;
decltype(system_malloc) entry_system_malloc;
decltype(system_free) entry_system_free;

void *system_malloc(unsigned int size)
{
	bool font = next_call == k_before_font_cache && font_cache_globals.status_lines[0].in_use;
	if (!font && next_call != k_before_animation_cache)
		return entry_system_malloc(size);

	CHECK(cache_count < NUMBEROF(cache_sizes) && size == cache_sizes[cache_count]);
	if (++cache_count == fail_at)
	{
		fault = next_call;
		if (fault == k_before_animation_cache)
			event_set(finish);
		return NULL;
	}
	void *block = entry_system_malloc(size);
	CHECK(block);
	cache_blocks[cache_count - 1] = block;
	return block;
}

void system_free(void *block)
{
	for (void *&allocation : cache_blocks)
	{
		if (allocation && allocation == block)
		{
			if (event_valid(finish) && block == font_cache_globals.pixel_base_address)
				CHECK(async_test_completion_flag((void *)&text_done) && text_bytes == 4);
			allocation = NULL;
			break;
		}
	}
	entry_system_free(block);
}
#endif

static void check_runtime_disposed(void)
{
	long size;
	CHECK(!runtime_state_get_buffer_address(&size) && !size);
#ifdef DEBUG
	CHECK(!tracked_runtime);
#endif
}

/* Observe the services called by the original cseries functions. */
#ifdef DEBUG
void debug_memory_manager_initialize(void)
{
	CHECK(next_call == 1 && cseries_step++ == 0);
}

void debug_memory_free_for_exit(void)
{
	CHECK(next_call == 23 && !thread_valid(async_thread) && cseries_step++ == 4);
}

void debug_memory_manager_dispose(void)
{
	CHECK(next_call == (!ready ? 12 : fault ? fault : 26));
	check_runtime_disposed();
}

/* The separate debug memory test exercises TU tracking for both caches. */
void *debug_malloc(unsigned int size, long alignment, char const *, long, char const *, char const *, char const *)
{
	CHECK(!alignment);
	if (next_call == k_before_game_state && !strcmp(SDL_getenv("OPENH2_TEST_ENTRY"), "backup"))
	{
		CHECK(size == 2 * k_game_state_file_size);
		fault = next_call;
		return NULL;
	}
	return system_malloc(size);
}

void debug_free(void *pointer, char const *, long)
{
	if (pointer)
		system_free(pointer);
}
void *system_malloc_tracked(unsigned int, char const *, long, char const *, char const *, char const *) { abort(); }
void system_free_tracked(void *, char const *, long) { abort(); }
#endif

__int64 profile_get_time(void) { abort(); }

unsigned long system_milliseconds(void) { return system_tick_count(); }

void threads_initialize(void)
{
	CHECK(cseries_step++ == 1);
	called("cseries_initialize");
}

void profile_initialize(void)
{
	CHECK(next_call == 2 && cseries_step++ == 2);
	profile_global_enable = true;
}

static struct s_test_language
{
	unsigned long xbox;
	e_language language;
	char const *suffix;
} const test_languages[] =
{
	{ XC_LANGUAGE_JAPANESE, _language_japanese, "jpn" },
	{ XC_LANGUAGE_ENGLISH, _language_english, "" },
	{ XC_LANGUAGE_KOREAN, _language_korean, "kor" },
	{ XC_LANGUAGE_TCHINESE, _language_traditional_chinese, "cht" }
};

static s_test_language const *test_language = &test_languages[0];

unsigned long XGetLanguage(void) { return test_language->xbox; }
unsigned long XGetGameRegion(void) { return XC_GAME_REGION_JAPAN; }

static int format_string(char *buffer, unsigned int size, char const *format, ...)
{
	va_list args;
	va_start(args, format);
	int result = cvsnzprintf(buffer, size, format, args);
	va_end(args);
	return result;
}

static void check_cseries(void)
{
	CHECK(get_current_language() == test_language->language);
	CHECK(!strcmp(get_current_language_suffix(), test_language->suffix));
	CHECK(get_current_region() == _region_japan && get_xbox_region_from_e_region(_region_japan) == 2);
#ifndef DEBUG
	char untouched = 'x';
	CHECK(format_string(&untouched, 0, "%d", 12345) == NONE && untouched == 'x');
#endif
	for (unsigned int size = 1; size <= 7; size++)
	{
		char text[8];
		memset(text, 'x', sizeof(text));
		CHECK(format_string(text, size, "%d", 12345) == (size < 6 ? NONE : 5));
		CHECK(!strncmp(text, "12345", size - 1) && !text[size - 1] && text[size] == 'x');
	}

	byte *data = (byte *)system_malloc(3 * k_physical_memory_page_size);
	CHECK(data && !XQueryMemoryProtect(data));
	byte *middle = data + k_physical_memory_page_size;
	*middle = 71;
	memory_set_protection(middle, 0, _memory_protection_noaccess);
	memory_set_protection(middle, k_physical_memory_page_size, _memory_protection_noaccess);
	CHECK(*middle == 71 && system_get_used_memory_size(data) == 3 * k_physical_memory_page_size);
	memory_set_protection(middle, k_physical_memory_page_size, _memory_protection_readwrite);
	*middle = 73;
	system_free(data);

	void *page = XPhysicalAlloc(k_physical_memory_page_size, 0xffffffff, 0, PAGE_READWRITE);
	CHECK(page);
	memory_set_protection(page, k_physical_memory_page_size, _memory_protection_readonly);
	CHECK(XQueryMemoryProtect(page) == PAGE_READONLY);
	memory_set_protection(page, k_physical_memory_page_size, _memory_protection_readwrite);
	CHECK(XQueryMemoryProtect(page) == PAGE_READWRITE && XPhysicalFree(page));
}

void errors_initialize(void)
{
	CHECK(!thread_valid(async_thread));
	CHECK(next_call == 2 && cseries_step++ == 3 && !profile_global_enable);
	char const *directory = SDL_getenv("OPENH2_UTILITY_ROOT");
	CHECK(utility_saved_games_directory("n:\\sgf") == (directory && *directory));
	check_cseries();
	long size;
	byte const *base = (byte const *)runtime_state_get_buffer_address(&size);
	CHECK(base && !size && !((unsigned long)base & k_physical_memory_page_mask));
#ifdef DEBUG
	CHECK(tracked_runtime == base);
#endif
	CHECK(!base[0] && !base[k_runtime_state_size - 1]);
	byte *first = (byte *)runtime_state_malloc("test", NULL, 3);
	CHECK(first == base);
	first[0] = 37;
	CHECK(runtime_state_malloc_aligned("test", NULL, 204, 4) == base + 16);
	CHECK(runtime_state_get_buffer_address(&size) == base && size == 220);
	called("errors_initialize");
}

void threads_dispose(void)
{
#ifdef DEBUG
	CHECK(cseries_step == 5);
#else
	CHECK(cseries_step == 4);
#endif
	check_worker_disposed();
	check_runtime_disposed();
	called("cseries_dispose");
}

bool rasterizer_preinitialize(void)
{
#ifdef DEBUG
	CHECK(tracked && debug_calls == 4);
	cseries_step = 0;
#else
	cseries_step = 1;
#endif
	char const *mode = SDL_getenv("OPENH2_TEST_ENTRY");
#ifndef OPENH2_TEST_RESTART
	if (!strncmp(mode, "cache-", 6))
		fail_at = SDL_atoi(mode + 6);
#endif
	ready = strcmp(mode, "reject") != 0;
	fault = 0;
	if (!strcmp(mode, "early"))
		fault = k_fault_at_errors_initialize;
	else if (!strcmp(mode, "busy"))
		fault = k_before_game_state;
	else if (!strcmp(mode, "startup"))
		fault = 14; /* sound_initialize */
	else if (!strcmp(mode, "fault"))
		fault = 15; /* main_loop */
	else if (!strcmp(mode, "shutdown"))
		fault = 17; /* sound_dispose */
	called("rasterizer_preinitialize");
	return true;
}

bool rasterizer_is_initialized(void)
{
	called("rasterizer_is_initialized");
	CHECK(XQueryMemoryProtect(physical_memory_map_physical_address(0x61000)) == PAGE_READONLY);
	return ready;
}

bool input_initialize(void)
{
	called("input_initialize");
	return true;
}

#ifdef OPENH2_TEST_RESTART
void check_voice_memory(void);
void check_geometry_memory(e_map_memory_configuration mode);
void check_geometry_flush(void);
static bool checked_voice;

void check_map_caches(e_map_memory_configuration mode)
{
	s_xbox_animation_cache_globals &cache = xbox_animation_cache_globals;
	long const size = mode == _map_memory_configuration_multiplayer ? 4 * MEG : 3 * MEG;
	long remaining = physical_memory_get_remaining();
	CHECK(!cache.cache_base_address && !cache.animation_cache_size_bytes && !cache.animation_cache_page_count);
	CHECK(!cache.cache->page_count && !animation_cache_in_use());
	animation_cache_memory_initialize(mode);
	void *base = cache.cache_base_address;
	CHECK(base && physical_memory_get_journal_entry(base));
	CHECK(cache.animation_cache_size_bytes == size && physical_memory_get_remaining() == remaining - size);
	CHECK(cache.animation_cache_page_count == size / 2048);
	CHECK(cache.cache->page_count == cache.animation_cache_page_count);
	CHECK(physical_memory_range_writable(base, size));
	check_geometry_memory(mode);

	/* Reopen on the same map configuration without carrying predictions across levels. */
	for (long level = 0; level < 2; level++)
	{
		physical_memory_stage_push(_memory_stage_level_initialize);
		animation_cache_open();
		CHECK(animation_cache_in_use() && cache.animation_blocks->valid && cache.predicted_animation->valid);
		CHECK(!cache.animation_blocks->actual_count && !cache.predicted_animation->actual_count);
		CHECK(datum_new(cache.predicted_animation) != NONE);
		animation_cache_open();
		CHECK(cache.predicted_animation->actual_count == 1);
		check_geometry_flush();
		animation_cache_close();
		CHECK(!animation_cache_in_use() && !cache.animation_blocks->valid && !cache.predicted_animation->valid);
		physical_memory_stage_pop(_memory_stage_level_initialize);
		CHECK(cache.cache_base_address == base && physical_memory_get_journal_entry(base));
	}
}
#endif

void main_loop(void)
{
	called("main_loop");
#ifdef OPENH2_TEST_RESTART
	geometry_cache_new();
	check_voice_memory();
	geometry_cache_delete();
	checked_voice = true;
#endif
}

void main_halt_and_catch_fire(void)
{
	CHECK(fault && !halted && next_call == fault);
	halted = true;
}

#ifdef DEBUG
void system_debug_memory_internal(char const *, char const *, long line)
{
	if (!debug_calls)
		CHECK(line == 101);
	debug_calls++;
}

void debug_track_nonheap_alloc(void const *base, unsigned int size, debug_memory_type type,
	char const *, long line, char const *name, char const *, char const *)
{
	if (line == 49)
	{
		CHECK(tracked && !tracked_runtime && next_call == 2);
		CHECK(base && size == k_runtime_state_size && type == _debug_memory_type_normal);
		CHECK(!strcmp(name, "runtime state buffer"));
		tracked_runtime = base;
		return;
	}
	CHECK(!tracked && debug_calls == 2 && type == _debug_memory_type_normal && line == 253);
	CHECK(!strcmp(name, "code") && (unsigned long)main_loop - (unsigned long)base < size);
	void const *data;
	unsigned long length;
	CHECK(!shell_get_code_module(&tracked, &data, &length));
	tracked = true;
}

void debug_track_nonheap_free(void const *base, char const *, long line)
{
	CHECK(base && base == tracked_runtime && line == 61);
	CHECK(!thread_valid(async_thread) && (fault == k_fault_at_errors_initialize || fault == k_before_font_cache || worker_done));
	tracked_runtime = NULL;
}

bool is_debugger_present(void) { return false; }

static void check_other_error(char const *message)
{
	CHECK(expect_collision || expect_warning);
	switch (assert_step++)
	{
	case 0:
	case 3:
		CHECK(!*message);
		break;
	case 4:
		CHECK(!strcmp(message, shell_get_version()));
		break;
	case 5:
		if (expect_warning)
			CHECK(!strcmp(message, "### RUNTIME WARNING:  at probe,#1"));
		else
		{
			CHECK(SDL_strstr(message, "### ASSERTION FAILED: ") == message);
			CHECK(SDL_strstr(message, "physical_memory_map.cpp,#173"));
		}
		break;
	case 6:
		CHECK(!strcmp(message, "  initial physical allocation failed"));
		break;
	default:
		CHECK(false);
	}
}

void stack_walk(short levels) { CHECK(assert_step++ == 1 && levels == 1); }
void editor_save_progress(void) { CHECK(assert_step++ == 2); }
void call_fatal_error_callbacks(void) { CHECK(assert_step++ == 7); }

/* Observe a returning stack dump request without raising an OS exception. */
void system_stack_dump(unsigned long code)
{
	CHECK(assert_step++ == 8 && code == 0x73746B);
}

void handle_fatal_error(unsigned long code, char const *message)
{
	CHECK(assert_step++ == 9 && code == (unsigned long)NONE);
	CHECK(!strcmp(message, "initial physical allocation failed"));
	expect_collision = false;
}

#else
static void check_other_error(char const *) { CHECK(false); }
#endif

void main_time_reset(void) { CHECK(false); }

/* Observe the voice and default recipients of the original allocation switches. */
static DWORD attributes;
static long owner;
static long operation;

static void check_route(long actual, long step, DWORD value)
{
	CHECK(actual == owner && operation == step && value == attributes);
	operation++;
}

#ifndef OPENH2_TEST_RESTART
static DWORD attribute_word(XALLOC_ATTRIBUTES flags)
{
	DWORD word;
	memcpy(&word, &flags, sizeof(word));
	return word;
}

void *voice_memory_allocate(unsigned long size, XALLOC_ATTRIBUTES flags)
{
	CHECK(size == 17);
	check_route(2, 0, attribute_word(flags));
	return &owner;
}

unsigned long voice_memory_size(void *address, XALLOC_ATTRIBUTES flags)
{
	CHECK(address == &owner);
	check_route(2, 1, attribute_word(flags));
	return 17;
}

void voice_memory_free(void *address, XALLOC_ATTRIBUTES flags)
{
	CHECK(address == &owner);
	check_route(2, 2, attribute_word(flags));
}
#endif

#ifdef DEBUG
void *XMemAlloc_Internal(unsigned long size, unsigned long flags)
{
	CHECK(size == 17);
	check_route(0, 0, flags);
	return &owner;
}

unsigned long XMemSize_Internal(void *address, unsigned long flags)
{
	CHECK(address == &owner);
	check_route(0, 1, flags);
	return 17;
}

void XMemFree_Internal(void *address, unsigned long flags)
{
	CHECK(address == &owner);
	check_route(0, 2, flags);
}
#endif

#ifdef OPENH2_TEST_RESTART
static void check_default_allocations(void)
{
	/* DirectSound object 2 reaches the default service in both builds. */
	DWORD flags = 0x44820002;
	byte *heap = (byte *)XMemAlloc(17, flags);
	CHECK(heap && XMemSize(heap, flags) == 17 && !((unsigned long)heap & 15));
	for (long i = 0; i < 17; i++)
		CHECK(!heap[i]);
	heap[16] = 37;
	DWORD const protections[] =
	{
		PAGE_READONLY, PAGE_READWRITE | PAGE_NOCACHE, PAGE_READWRITE, PAGE_READWRITE | PAGE_WRITECOMBINE
	};
	for (DWORD type = 0; type < 4; type++)
	{
		for (DWORD alignment = 0; alignment < 16; alignment++)
		{
			DWORD physical = 0x80820002 | (type << 28) | (alignment << 24);
			void *address = XMemAlloc(17, physical);
			CHECK(address && !((unsigned long)address & ((1UL << alignment) - 1)));
			if (alignment == 1)
				CHECK((unsigned long)address >= 0x80000000UL && (unsigned long)address < 0x81000000UL);
			CHECK(XMemSize(address, physical) == k_physical_memory_page_size);
			CHECK(XQueryMemoryProtect(address) == protections[type]);
			XMemFree(address, physical);
			CHECK(!XQueryMemoryProtect(address));
			DWORD clear = physical | 0x40000000;
			byte *zeroed = (byte *)XMemAlloc(17, clear);
			CHECK(zeroed && XQueryMemoryProtect(zeroed) == protections[type]);
			for (long i = 0; i < 17; i++)
				CHECK(!zeroed[i]);
			XMemFree(zeroed, clear);
		}
	}
	/* Hold one low page across a second allocation and a request that overlaps the stage map. */
	DWORD low = 0xa1820002;
	byte *first = (byte *)XMemAlloc(17, low);
	CHECK(first);
	*first = 41;
	void *second = XMemAlloc(17, low);
	CHECK(second && second != first && (unsigned long)second >= 0x80000000UL && (unsigned long)second < 0x81000000UL);
	CHECK(!XMemAlloc(0x1000000, low));
	XMemFree(second, low);
	CHECK(*first == 41);
	XMemFree(first, low);
	CHECK(heap[16] == 37 && !XMemAlloc(ULONG_MAX, flags));
	XMemFree(heap, flags);
}
#else
static long default_owner(DWORD flags)
{
#ifdef DEBUG
	return 1;
#else
	return ((flags >> 16) & 255) == eXALLOCAllocatorId_DSOUND ? 1 : 0;
#endif
}

void *WINAPI XMemAllocDefault(unsigned long size, unsigned long flags)
{
	CHECK(size == 17);
	check_route(default_owner(flags), 0, flags);
	return &owner;
}

unsigned long WINAPI XMemSizeDefault(void *address, unsigned long flags)
{
	CHECK(address == &owner);
	check_route(default_owner(flags), 1, flags);
	return 17;
}

void WINAPI XMemFreeDefault(void *address, unsigned long flags)
{
	CHECK(address == &owner);
	check_route(default_owner(flags), 2, flags);
}
#endif

void sound_initialize(void)
{
	/* Exercise only the shell allocation lifetime, without a sound device. */
	long size;
	byte const *base = (byte const *)runtime_state_get_buffer_address(&size);
	CHECK(base && size == 220);
	s_data_array *sources = runtime_state_data_new("sound sources", MAXIMUM_SOUNDS_PER_MAP, sizeof(sound_datum));
	CHECK((byte *)sources == base + 220 && sources->allocation == g_no_allocation);
	CHECK(sources->maximum_count == 384 && sources->size == 188 && !sources->valid);
	CHECK(sources->data == (byte *)sources + 76);
	CHECK((byte *)sources->in_use_bit_vector == (byte *)sources->data + 384 * 188);
	data_make_valid(sources);
	long index = datum_new(sources);
	CHECK((unsigned long)index == 0xef730000UL && datum_get(sources, index) == sources->data);
	datum_delete(sources, index);
	index = datum_new(sources);
	CHECK((unsigned long)index == 0xef740000UL && sources->actual_count == 1);
	datum_delete(sources, index);
	data_make_invalid(sources);
	CHECK(!sources->valid && !sources->actual_count);
	CHECK(runtime_state_get_buffer_address(&size) == base && size == k_sound_array_end);
	shell_sound_memory_initialize();
#ifdef OPENH2_TEST_RESTART
	check_default_allocations();
#endif
	CHECK(runtime_state_get_buffer_address(&size) == base && size == k_sound_memory_end);
	DWORD flags = 0x04820001;
	byte *block = (byte *)XMemAlloc(204, flags);
	CHECK(block == base + k_sound_memory_offset && XMemSize(block, flags) == 204);
	memset(block, 37, 204);
#ifndef DEBUG
	CHECK(!XMemAlloc(17, flags | 0x40000000));
#endif
	XMemFree(block, flags);
	CHECK(XMemAlloc(17, flags) == block && block[0] == 37 && block[203] == 37);
	XMemFree(block, flags);
	flags |= 0x40000000;
	CHECK(XMemAlloc(17, flags) == block && XMemSize(block, flags) == 204);
	for (int i = 0; i < 204; i++)
		CHECK(!block[i]);
	XMemFree(block, flags);
#ifndef DEBUG
	CHECK(!XMemAlloc(205, flags));
	CHECK(!XMemAlloc(17, flags ^ 0x01000000));
#endif
	shell_sound_memory_dispose();
#ifndef DEBUG
	CHECK(!XMemAlloc(17, flags));
#endif
	called("sound_initialize");
}

static void check_title(void)
{
	char const *title = SDL_getenv("OPENH2_LAUNCH_TITLE");
	CHECK(!strcmp(shell_get_command_line(), title && !strcmp(title, "XDEMOS") ? "xdemo " : ""));

#ifndef OPENH2_TEST_RESTART
	SDL_Environment *environment = SDL_GetEnvironment();
	CHECK(SDL_UnsetEnvironmentVariable(environment, "OPENH2_LAUNCH_TITLE"));
	CHECK(shell_platform_initialize() && !*shell_get_command_line());

	LAUNCH_DATA data;
	DWORD type;
	char text[sizeof(data.Data) + 1];
	memset(text, 'x', sizeof(text));
	text[sizeof(data.Data)] = 0;
	CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_LAUNCH_TITLE", text, true));
	CHECK(XGetLaunchInfo(&type, &data) != ::ERROR_SUCCESS);
	text[sizeof(data.Data) - 1] = 0;
	CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_LAUNCH_TITLE", text, true));
	CHECK(XGetLaunchInfo(&type, &data) == ::ERROR_SUCCESS && type == LDT_TITLE);
	CHECK(!strcmp((char const *)data.Data, text));
#endif
}

void system_exit(int code)
{
#ifdef DEBUG
	if (code == NONE)
	{
		CHECK(assert_step == 10 && !expect_collision && !halted && next_call == 1);
		throw code;
	}
#endif
	CHECK(code == EXIT_SUCCESS && halted == (fault != 0));
	CHECK(!dvd_file_count() && !utility_saved_games_directory("n:\\sgf"));
	check_game_state_disposed();
	check_animation_cache_disposed();
	check_font_cache_disposed();
	check_map_slots(false);
#ifndef OPENH2_TEST_RESTART
	CHECK(cache_count == (fail_at ? fail_at : NUMBEROF(cache_sizes)));
	CHECK(!fail_at || (halted && fault == (fail_at <= 6 ? k_before_font_cache : k_before_animation_cache)));
	for (void *block : cache_blocks)
		CHECK(!block);
#endif
	CHECK(font_get_font_index(_main_menu_font) == _font_index_fallback);
	if (!ready || fault)
		check_worker_disposed();
	CHECK(next_call == (!ready ? 12 : fault ? fault : 26));
	check_runtime_disposed();
	CHECK(!physical_memory_get_remaining() && !XQueryMemoryProtect((void *)0x80061000));
	check_title();

	for (long id = 0; id < 256; id++)
	{
		owner = id == 0x82 ? 1 : (id == 0x89 || id == 0x8a) ? 2 : 0;
		attributes = 0xa5001234 | (id << 16);
		operation = 0;
#ifdef OPENH2_TEST_RESTART
		/* The restart test exercises both voice IDs while the map pool is live. */
		if (owner == 2)
			continue;
#endif
		void *pointer = XMemAlloc(17, attributes);
#ifdef OPENH2_TEST_RESTART
#ifdef DEBUG
		if (owner == 1)
#endif
		{
			CHECK(pointer && XMemSize(pointer, attributes) == k_physical_memory_page_size);
			CHECK(XQueryMemoryProtect(pointer) == PAGE_READWRITE);
			XMemFree(pointer, attributes);
			CHECK(!XQueryMemoryProtect(pointer) && !operation);
			continue;
		}
#endif
		CHECK(pointer == &owner && XMemSize(pointer, attributes) == 17);
		XMemFree(pointer, attributes);
		CHECK(operation == 3);
	}
	puts("TU system_exit verified");
}

#ifdef OPENH2_TEST_RESTART
int tu_main(void);

static void launch(char const *mode, char const *title)
{
	next_call = 0;
	halted = false;
#ifdef DEBUG
	debug_calls = 0;
	tracked = false;
#endif
	SDL_Environment *environment = SDL_GetEnvironment();
	CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_TEST_ENTRY", mode, true));
	CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_LAUNCH_TITLE", title, true));
	checked_voice = false;
	CHECK(tu_main() == EXIT_SUCCESS);
	if (!strcmp(mode, "normal"))
		CHECK(checked_voice);
}

static byte *const occupied = (byte *)(0x80061000 + 16 * k_physical_memory_page_size);

#ifndef DEBUG
static void check_fatal_exit(void)
{
	if (next_call == 1 && !halted && !XQueryMemoryProtect(occupied) && *occupied == 37)
		puts("TU reservation failure verified");
}
#endif

int main(int argc, char **argv)
{
	if (argc == 3 && !strcmp(argv[1], "fonts"))
	{
		for (long i = 0; i < NUMBEROF(test_languages); i++)
		{
			if (!strcmp(argv[2], test_languages[i].suffix))
			{
				test_language = &test_languages[i];
				launch("normal", "ordinary");
				launch("normal", "ordinary");
				return EXIT_SUCCESS;
			}
		}
		return EXIT_FAILURE;
	}
#ifdef DEBUG
	/* A warning must return without a stack dump or fatal callbacks. */
	expect_warning = true;
	assert_step = 3;
	display_assert(NULL, "probe", 1, false);
	CHECK(assert_step == 6);
	expect_warning = false;
	assert_step = 0;

	/* The reservation happens before the TU shell fault boundary. */
	CHECK(physical_pages_allocate(occupied, k_physical_memory_page_size, true));
	*occupied = 37;
#ifdef __linux__
	CHECK(!IsBadReadPtr(occupied, k_physical_memory_page_size));
	CHECK(IsBadReadPtr(occupied, UINT_MAX));
#endif
	expect_collision = true;
	try
	{
		launch("normal", "ordinary");
		CHECK(false);
	}
	catch (int code)
	{
		CHECK(code == NONE && !expect_collision && !XQueryMemoryProtect(occupied) && *occupied == 37);
		CHECK(dvd_file_count());
		shell_platform_unmount();
	}
	CHECK(physical_pages_free(occupied, k_physical_memory_page_size));
#ifdef __linux__
	CHECK(IsBadReadPtr(occupied, k_physical_memory_page_size));
#endif
#else
	if (argc == 2 && !strcmp(argv[1], "occupied"))
	{
		CHECK(physical_pages_allocate(occupied, k_physical_memory_page_size, true));
		*occupied = 37;
		CHECK(!atexit(check_fatal_exit));
		launch("normal", "ordinary");
		CHECK(false);
	}
#endif

	launch("early", "ordinary");
	launch("normal", "ordinary");
	/* Remount a disc without the Japanese table, then restore the first disc. */
	SDL_Environment *environment = SDL_GetEnvironment();
	char *image = SDL_strdup(SDL_getenv("OPENH2_RETAIL_ISO"));
	bool retail = !strcmp(SDL_getenv("OPENH2_TEST_TU_FONTS"), "retail");
	CHECK(image && SDL_SetEnvironmentVariable(environment, "OPENH2_RETAIL_ISO", SDL_getenv("OPENH2_TEST_PARTIAL_ISO"), true));
	CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_TEST_TU_FONTS", "partial", true));
	launch("normal", "XDEMOS");
	CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_RETAIL_ISO", image, true));
	CHECK(SDL_SetEnvironmentVariable(environment, "OPENH2_TEST_TU_FONTS", retail ? "retail" : "full", true));
	SDL_free(image);
	launch("reject", "xdemos");
	launch("normal", "ordinary");
	launch("busy", "ordinary");
	launch("normal", "ordinary");
#ifdef DEBUG
	launch("backup", "ordinary");
#else
	launch("pressure", "ordinary");
#endif
	CHECK(fault == k_before_game_state && halted);
	launch("normal", "ordinary");
	launch("startup", "XDEMOS");
	launch("normal", "ordinary");
	launch("shutdown", "XDEMOS");
	launch("normal", "ordinary");
	launch("fault", "XDEMOS");
	launch("normal", "ordinary");

	/* A rethrow leaves the game stage owned by the caller. */
	g_catch_exceptions = false;
	try
	{
		launch("fault", "ordinary");
		CHECK(false);
	}
	catch (int value)
	{
		CHECK(value == 1 && !halted && next_call == 15);
		long size;
		CHECK(runtime_state_get_buffer_address(&size) && size == k_sound_memory_end);
		CHECK(thread_valid(async_thread));
		game_state_dispose();
		check_game_state_disposed();
		async_dispose();
		check_worker_disposed();
		animation_cache_delete();
		check_animation_cache_disposed();
		CHECK(dvd_file_count());
		shell_platform_unmount();
		check_map_slots(false);
		runtime_state_shell_dispose();
		check_runtime_disposed();
		CHECK(physical_memory_get_remaining() && XQueryMemoryProtect((void *)0x80061000) == PAGE_READONLY);
		physical_memory_stage_pop(_memory_stage_game_initialize);
		physical_memory_dispose();
	}
	g_catch_exceptions = true;
	launch("normal", "ordinary");
	puts("TU restart verified");
	return EXIT_SUCCESS;
}
#endif
