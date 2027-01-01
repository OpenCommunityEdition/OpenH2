/* ---------- headers */

#include "cache/physical_memory_map.h"
#include "cache/animation_cache.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_windows.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "math/real_math.h"
#include "memory/memory_pool.h"
#include "networking/network_event.h"
#include "networking/online/voice_xbox.h"
#include "xbox/tu_fpu.h"
#include "xbox/tu_shell.h"

#include <stdio.h>
#include <xmmintrin.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- test services */

static bool campaign;
static bool fail_texture;
static void *texture;
static e_voice_engine_configuration engine;

bool game_is_campaign(void) { return campaign; }
bool data_mine_tracking_event(e_data_mine_event) { abort(); }
void data_mine_upload_file(char const *, char const *) { abort(); }
c_network_event::c_network_event(void) { abort(); }
bool c_network_event::query(e_network_event_level) { abort(); }
void c_network_event::generate(char *, ...) { abort(); }

/* Observe the requested mode without starting the voice device. */
static struct
{
	bool initialized(void) { return engine != _voice_engine_configuration_none; }
	void initialize(e_voice_engine_configuration configuration)
	{
		CHECK(!initialized());
		engine = configuration;
	}
	void dispose(void)
	{
		CHECK(initialized());
		engine = _voice_engine_configuration_none;
	}
} g_voice_engine;

#include "tu_voice.inc"

/* The TU texture allocator calls these services for the Y menu. */
void *texture_cache_malloc(long size, e_texture_cache_allocation speed, char const *, long, void *user_data,
	void (*idle)(void *, void *), void (*terminate)(void *, void *))
{
	CHECK(!texture && !user_data && !idle && !terminate && speed == _texture_cache_allocation_more_reliable);
	CHECK(size == memory_pool_allocation_size(k_voice_y_menu_memory_pool_size));
	if (!fail_texture)
		texture = _physical_memory_malloc(_memory_stage_map_configuration, "test", size, 0, __FILE__, __LINE__);
	return texture;
}

void texture_cache_free(void *pointer, char const *, long)
{
	CHECK(texture && pointer == texture);
	physical_memory_free(texture);
	texture = NULL;
}

/* ---------- code */

static void check_pool(s_memory_pool *pool, long capacity)
{
	CHECK(pool && memory_pool_get_free_size(pool) == capacity);
	static DWORD const ids[] = { eXALLOCAllocatorId_XVOICE, eXALLOCAllocatorId_XHV };
	for (DWORD id : ids)
	{
		DWORD flags = id << 16;
		CHECK(!XMemSize(NULL, flags));
		XMemFree(NULL, flags);
		void *first = XMemAlloc(0, flags);
		void *second = XMemAlloc(17, flags);
		CHECK(first && second && first != second);
		CHECK(XMemSize(first, flags) == 544 && XMemSize(second, flags) == 64);
		CHECK(memory_pool_get_free_size(pool) == capacity - 608);
		XMemFree(first, flags);
		CHECK(XMemSize(second, flags) == 64);
		XMemFree(second, flags);
		CHECK(!memory_pool_get_number_of_blocks(pool) && memory_pool_get_free_size(pool) == capacity);
	}
}

void check_map_caches(e_map_memory_configuration mode);

static void check_voice_mode(e_map_memory_configuration mode, e_voice_engine_configuration expected)
{
	long remaining = physical_memory_get_remaining();
	physical_memory_stage_push(_memory_stage_map_configuration);
	campaign = mode != _map_memory_configuration_multiplayer;
	s_voice_interface_globals &state = g_voice_interface_globals;
	voice_memory_initialize(mode);
	CHECK(state.voice_engine_memory_configuration == expected);
	check_map_caches(mode);
	if (expected == _voice_engine_configuration_voice_chat)
	{
		CHECK(engine == expected && !state.use_y_menu_memory_pool);
		check_pool(state.voice_engine_memory_pool, 0x78000);
	}
	else
	{
		CHECK(!state.voice_engine_memory_pool && !g_voice_engine.initialized());
	}
	if (expected == _voice_engine_configuration_voice_mail)
	{
		fail_texture = true;
		voice_memory_initialize_y_menu();
		CHECK(state.use_y_menu_memory_pool && !state.voice_engine_y_menu_memory_pool && !g_voice_engine.initialized());
		voice_memory_dispose_y_menu();
		CHECK(!state.use_y_menu_memory_pool);
		fail_texture = false;
	}

	voice_memory_initialize_y_menu();
	if (expected == _voice_engine_configuration_voice_mail)
	{
		CHECK(engine == expected && texture && state.use_y_menu_memory_pool);
		check_pool(state.voice_engine_y_menu_memory_pool, 0x61800);
	}
	else
	{
		CHECK(!state.use_y_menu_memory_pool && !state.voice_engine_y_menu_memory_pool);
	}
	voice_memory_dispose_y_menu();
	voice_memory_dispose();
	CHECK(!texture && !g_voice_engine.initialized() && !state.use_y_menu_memory_pool);
	CHECK(!state.voice_engine_memory_pool && !state.voice_engine_y_menu_memory_pool);
	animation_cache_memory_dispose();
	geometry_cache_memory_dispose();
	CHECK(!geometry_cache_in_use());
	CHECK(!physical_memory_get_next_journal_entry(_memory_stage_map_configuration, NULL));
	physical_memory_stage_pop(_memory_stage_map_configuration);
	CHECK(physical_memory_get_remaining() == remaining);
}

void check_voice_memory(void)
{
	g_voice_interface_globals.initialized = true;
	check_voice_mode(_map_memory_configuration_campaign, _voice_engine_configuration_none);
	check_voice_mode(_map_memory_configuration_coop_campaign, _voice_engine_configuration_none);
	check_voice_mode(_map_memory_configuration_multiplayer, _voice_engine_configuration_voice_chat);
	check_voice_mode(_map_memory_configuration_online_campaign, _voice_engine_configuration_voice_mail);
	check_voice_mode(_map_memory_configuration_online_coop_campaign, _voice_engine_configuration_voice_mail);
	check_voice_mode(_map_memory_configuration_multiplayer, _voice_engine_configuration_voice_chat);
	g_voice_interface_globals.initialized = false;

	unsigned short control = 0x0772;
	__asm__ volatile("fldcw %0" : : "m"(control));
	_mm_setcsr(0x5900);
	voice_prepare_fpu();
	__asm__ volatile("fnstcw %0" : "=m"(control));
	CHECK((control & 0x1F3F) == 0x073F && _mm_getcsr() == 0x5F80);
	/* Leave an invalid operation pending on x87 while the mask is active. */
	unsigned short status;
	__asm__ volatile("fld1; fchs; fsqrt; fstp %%st(0); fnstsw %0" : "=m"(status) : : "st");
	CHECK(status & 1);
	_mm_setcsr(0x5FA0);
	voice_restore_fpu();
	__asm__ volatile("fnstsw %0" : "=m"(status));
	CHECK(!(status & 0x3F));
	__asm__ volatile("fnstcw %0" : "=m"(control));
#ifdef DEBUG
	CHECK((control & 0x1F3F) == 0x0232 && _mm_getcsr() == 0x5900);
#else
	CHECK((control & 0x1F3F) == 0x023F && _mm_getcsr() == 0x5F80);
#endif
	_mm_setcsr(0x1F80);
	real_math_reset_precision();
}
