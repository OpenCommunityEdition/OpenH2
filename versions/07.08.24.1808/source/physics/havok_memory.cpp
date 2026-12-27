/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "physics/havok.h"
#include "physics/havok_debug.h"
#include "physics/havok_memory.h"
#include "physics/havok_memory_pool.h"
#include "physics/havok_runtime_pool.h"
#include "physics/havok_startup_pool.h"
#include "physics/havok_overflow_pool.h"
#include "physics/havok_2nd_overflow_pool.h"
#include "visibility/visibility_collection.h"

#ifndef _XBOX
#include "cseries/debug_memory.h"
#include "cseries/upload_debug.h"
#include "physics/havok_memory_interface.h" /* before any header of the SDK */

#include <hkbase/basesystem/hkBaseSystem.h>

extern void *(HK_CALL *hkSystemMalloc)(int size, int alignment);
extern void (HK_CALL *hkSystemFree)(void *pointer);

#include <hkbase/memory/impl/hkMallocMemory.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok_memory.cpp"

enum
{
	k_minimum_overflow_memory_size = 0x25800,
	k_maximum_2nd_overflow_pool_buffer_size = 0x800000,
	k_minimum_2nd_overflow_pool_buffer_size = 0x100000,
	k_maximum_cleanup_iterations = 50,
	k_recent_garbage_collection_reset_ticks = 10
};

/* ---------- types */

class c_havok_memory :
	public hkMemory
{
public:
	enum
	{
		k_stack_size = 0x4000
	};

	c_havok_memory();
	virtual ~c_havok_memory();

	virtual void *allocate(int nbytes, HK_MEMORY_CLASS cl);
	virtual void deallocate(void *ptr);
	virtual void *alignedAllocate(int alignment, int nbytes, HK_MEMORY_CLASS cl);
	virtual void alignedDeallocate(void *ptr);
	virtual void *allocateChunk(int nbytes, HK_MEMORY_CLASS cl);
	virtual void deallocateChunk(void *ptr, int nbytes, HK_MEMORY_CLASS cl);
	virtual void printStatistics(hkOstream *c);
	virtual void getStatSynopsis(hkMemoryStatistics *in);

private:
	__declspec(align(16)) char m_stack_buffer[k_stack_size];

	friend void havok_memory_initialize();
};

struct s_havok_memory_globals
{
	s_havok_memory_globals()
	{
		initialized = false;
#ifdef TAG_BUILD
		malloc_memory = NULL;
#endif
		startup_pool_memory = NULL;
		runtime_pool_memory = NULL;
		overflow_pool_memory = NULL;
		second_overflow_pool_memory = NULL;
		memory_allocator_buffer = NULL;
		second_overflow_pool_buffer = NULL;
		active_memory_allocator_type = _memory_allocator_type_none;
		last_garbage_collection_reset_time = NONE;
	}

	bool initialized;
	long last_garbage_collection_reset_time;
	char *memory_allocator_buffer;
	char *second_overflow_pool_buffer;
	e_memory_allocator_type active_memory_allocator_type;
	hkMemory *startup_pool_memory;
	hkMemory *runtime_pool_memory;
	hkMemory *overflow_pool_memory;
	hkMemory *second_overflow_pool_memory;
#ifdef TAG_BUILD
	hkMemory *malloc_memory;
#endif
};

/* ---------- prototypes */

bool havok_overflow_memory_is_active();
void *havok_aligned_malloc(int size, int alignment);
void havok_aligned_free(void *pointer);
void havok_memory_temporary_initialize_system_allocator();
void havok_memory_temporary_dispose_system_allocator();
e_havok_memory_condition_type havok_get_memory_condition_type(bool inside_havok_simulation_step);
hkMemory *__cdecl halo_allocate_havok_memory_allocator();

static void havok_memory_garbage_collect_reset_allocated_state();
static hkMemory *havok_get_2nd_overflow_pool();

/* ---------- globals */

bool g_havok_memory_always_system;
static s_havok_memory_globals g_havok_memory_globals;
c_havok_memory g_havok_memory;

/* ---------- code */

void havok_memory_initialize()
{
	match_assert(THIS_FILE, 100, &hkMemory::getInstance()==NULL);

	g_havok_memory_globals.last_garbage_collection_reset_time = NONE;
#ifndef TAG_BUILD
	g_havok_memory_globals.active_memory_allocator_type = _memory_allocator_type_startup;
#else
	g_havok_memory_globals.active_memory_allocator_type = g_havok_memory_always_system ? _memory_allocator_type_system : _memory_allocator_type_startup;
#endif
	g_havok_memory_globals.initialized = true;

	match_assert(THIS_FILE, 113, g_havok_memory_globals.memory_allocator_buffer!=NULL);

	g_havok_memory_globals.startup_pool_memory = initialize_startup_pool(g_havok_memory_globals.memory_allocator_buffer);
	g_havok_memory_globals.runtime_pool_memory = initialize_runtime_pool(g_havok_memory_globals.memory_allocator_buffer + calculate_16byte_aligned_startup_pool_size());
#ifdef TAG_BUILD
	g_havok_memory_globals.malloc_memory = new hkMallocMemory();
#endif

	match_assert(THIS_FILE, 121, g_havok_memory.m_referenceCount==1);

	g_havok_memory.addReference();
}

void havok_memory_dispose()
{
	if (is_havok_update_memory_initialized())
	{
		havok_memory_update_dispose();
	}

	match_assert(THIS_FILE, 136, (g_havok_memory_globals.second_overflow_pool_buffer==NULL) == (g_havok_memory_globals.second_overflow_pool_memory==NULL));

	if (g_havok_memory_globals.second_overflow_pool_memory)
	{
		dispose_2nd_overflow_pool(g_havok_memory_globals.second_overflow_pool_memory);
		g_havok_memory_globals.second_overflow_pool_memory = NULL;
		texture_cache_free(g_havok_memory_globals.second_overflow_pool_buffer, THIS_FILE, 142);
		g_havok_memory_globals.second_overflow_pool_buffer = NULL;
	}

	dispose_startup_pool(g_havok_memory_globals.startup_pool_memory);
	g_havok_memory_globals.startup_pool_memory = NULL;
	dispose_runtime_pool(g_havok_memory_globals.runtime_pool_memory);
	g_havok_memory_globals.runtime_pool_memory = NULL;
#ifdef TAG_BUILD
	match_assert(THIS_FILE, 151, g_havok_memory_globals.malloc_memory->m_referenceCount==1);
	g_havok_memory_globals.malloc_memory->removeReference();
	g_havok_memory_globals.malloc_memory = NULL;
#endif
	g_havok_memory_globals.active_memory_allocator_type = _memory_allocator_type_none;
	g_havok_memory_globals.initialized = false;
}

void havok_memory_initialize_global_allocations()
{
	long const k_alignement_bits = 4;

	match_assert(THIS_FILE, 167, g_havok_memory_globals.memory_allocator_buffer==NULL);
	match_assert(THIS_FILE, 168, g_havok_memory_globals.second_overflow_pool_buffer==NULL);

	g_havok_memory_globals.memory_allocator_buffer = (char *)system_malloc_aligned(havok_get_maximum_memory_allocated(), k_alignement_bits);
}

void havok_memory_dispose_global_allocations()
{
	match_assert(THIS_FILE, 178, g_havok_memory_globals.memory_allocator_buffer!=NULL);
	match_assert(THIS_FILE, 179, g_havok_memory_globals.second_overflow_pool_buffer==NULL);

	system_free_aligned(g_havok_memory_globals.memory_allocator_buffer);
	g_havok_memory_globals.memory_allocator_buffer = NULL;
}

bool havok_overflow_memory_is_active()
{
	match_assert(THIS_FILE, 190, havok_memory_allocator_is_initialized());

	return g_havok_memory_globals.overflow_pool_memory != NULL;
}

void havok_memory_update_initialize()
{
	match_assert(THIS_FILE, 198, g_havok_memory_globals.overflow_pool_memory==NULL);
	match_assert(THIS_FILE, 199, g_havok_memory_globals.memory_allocator_buffer!=NULL);

	long overflow_memory_size;
	long const k_16_byte_alignment_mask = 15;
	char *overflow_memory_buffer = (char *)visibility_collection_borrow_region_memory(&overflow_memory_size);
	match_vassert(THIS_FILE, 204, overflow_memory_size >= k_minimum_overflow_memory_size, "hey Ben! why are you short changing me?");

	if (TEST_MASK(reinterpret_cast<long>(overflow_memory_buffer), k_16_byte_alignment_mask))
	{
		long const offset = (16 - reinterpret_cast<long>(overflow_memory_buffer)) & k_16_byte_alignment_mask;

		overflow_memory_buffer += offset;
		overflow_memory_size -= offset;
	}

	match_assert(THIS_FILE, 214, (reinterpret_cast<long>(overflow_memory_buffer)&k_16_byte_alignment_mask) == 0);

	g_havok_memory_globals.overflow_pool_memory = initialize_overflow_pool(
		g_havok_memory_globals.memory_allocator_buffer + calculate_16byte_aligned_startup_pool_size() + calculate_16byte_aligned_runtime_pool_size(),
		overflow_memory_buffer,
		overflow_memory_size);
}

void havok_memory_garbage_collect()
{
	if (!game_in_editor() && !havok_debug_force_malloc() && !havok_garbage_collection_locked())
	{
		long const k_maximum_garbage_collection_iterations = 8;
		e_havok_memory_condition_type current_memory_condition = havok_get_memory_condition_type(false);
		long havok_reclaim_memory_level;

		havok_garbage_collection_lock(true);

		match_assert(THIS_FILE, 238, g_havok_memory_globals.memory_allocator_buffer!=NULL);

		for (havok_reclaim_memory_level = _havok_reclaim_memory_level_garbage;
			havok_reclaim_memory_level < k_havok_reclaim_memory_level_count && current_memory_condition >= _havok_memory_condition_type_orange;
			havok_reclaim_memory_level++)
		{
			long const k_activaty_iteration_count = 3;
			long iterations = 0;

			if (current_memory_condition >= _havok_memory_condition_type_red)
			{
				error(_error_silent, "Havok memory usage has peaked unexpectedly.  We must clean up...");
				havok_display_stats(true);
			}

			current_memory_condition = havok_get_memory_condition_type(false);

			for (long activity_iteration_index = 0;
				activity_iteration_index < k_activaty_iteration_count && current_memory_condition >= _havok_memory_condition_type_orange;
				activity_iteration_index++)
			{
				bool const clean_active_islands = activity_iteration_index == 2;
				bool const clean_active_halo_object = activity_iteration_index > 1;
				long cleanup_iterations = 0;

				do
				{
					bool const recently_reset = g_havok_memory_globals.last_garbage_collection_reset_time != NONE &&
						game_time_get() - g_havok_memory_globals.last_garbage_collection_reset_time < k_recent_garbage_collection_reset_ticks;

					if (!havok_cull_objects(static_cast<e_havok_reclaim_memory_level>(havok_reclaim_memory_level), clean_active_islands, clean_active_halo_object, recently_reset, NONE))
					{
						if (havok_reclaim_memory_level == _havok_reclaim_memory_level_garbage && !recently_reset)
						{
							havok_memory_garbage_collect_reset_allocated_state();
							current_memory_condition = havok_get_memory_condition_type(false);
							g_havok_memory_globals.last_garbage_collection_reset_time = game_time_get();
						}
						break;
					}

					current_memory_condition = havok_get_memory_condition_type(false);
					if (current_memory_condition < _havok_memory_condition_type_orange)
					{
						break;
					}

					cleanup_iterations++;
					iterations++;

					if (iterations % k_maximum_garbage_collection_iterations == 0)
					{
						error(_error_silent, "during havok memory cleanup, we executed the an inordinate number of cleanup iterations, this forces a rebuild of havok state");
						havok_memory_garbage_collect_reset_allocated_state();
						current_memory_condition = havok_get_memory_condition_type(false);
						g_havok_memory_globals.last_garbage_collection_reset_time = game_time_get();
					}

					if (cleanup_iterations > k_maximum_cleanup_iterations)
					{
						match_vassert(THIS_FILE, 298, false, "havok performed on 50 cleanup iterations");
						break;
					}
				}
				while (true);
			}
		}

		match_assert(THIS_FILE, 307, havok_get_overflow_pool_memory_condition_type(g_havok_memory_globals.overflow_pool_memory, false)!=_havok_memory_condition_type_red);

		havok_garbage_collection_lock(false);
	}
}

static void havok_memory_garbage_collect_reset_allocated_state()
{
	bool update_memory_initialized = is_havok_update_memory_initialized();

	havok_dispose_all_allocated_state();
	havok_initialize_all_allocated_state();

	if (update_memory_initialized && !is_havok_update_memory_initialized())
	{
		havok_memory_update_initialize();
	}
}

void havok_memory_update_dispose()
{
	if (g_havok_memory_globals.overflow_pool_memory)
	{
		dispose_overflow_pool(g_havok_memory_globals.overflow_pool_memory);
		g_havok_memory_globals.overflow_pool_memory = NULL;
		visibility_collection_return_region_memory();
	}

	match_assert(THIS_FILE, 342, (g_havok_memory_globals.second_overflow_pool_buffer==NULL) == (g_havok_memory_globals.second_overflow_pool_memory==NULL));

	if (g_havok_memory_globals.second_overflow_pool_memory)
	{
		dispose_2nd_overflow_pool(g_havok_memory_globals.second_overflow_pool_memory);
		g_havok_memory_globals.second_overflow_pool_memory = NULL;
		texture_cache_free(g_havok_memory_globals.second_overflow_pool_buffer, THIS_FILE, 348);
		g_havok_memory_globals.second_overflow_pool_buffer = NULL;
	}
}

static hkMemory *havok_get_2nd_overflow_pool()
{
	if (!g_havok_memory_globals.second_overflow_pool_memory)
	{
		match_assert(THIS_FILE, 368, g_havok_memory_globals.overflow_pool_memory!=NULL);

		long const k_alignement_bits = 4;
		long const memory_offset = calculate_16byte_aligned_startup_pool_size() + calculate_16byte_aligned_runtime_pool_size() + calculate_16byte_aligned_overflow_pool_size();
		long buffer_count = k_maximum_2nd_overflow_pool_buffer_size;

		while (buffer_count >= k_minimum_2nd_overflow_pool_buffer_size)
		{
			g_havok_memory_globals.second_overflow_pool_buffer = (char *)texture_cache_malloc(buffer_count, _texture_cache_allocation_most_reliable, THIS_FILE, 378, NULL, NULL, NULL);
			if (g_havok_memory_globals.second_overflow_pool_buffer)
			{
				break;
			}

			buffer_count >>= 1;
		}

		match_malloc_assert(THIS_FILE, 388, g_havok_memory_globals.second_overflow_pool_buffer!=NULL);

		char *aligned_pool_buffer = (char *)align_pointer(g_havok_memory_globals.second_overflow_pool_buffer, k_alignement_bits);
		long buffer_alignment_offset = aligned_pool_buffer - g_havok_memory_globals.second_overflow_pool_buffer;

		/* an original bug: (1<<k_alignement_bits)-1 was meant, and the pool below gets the buffer that is not aligned.
		   Without effect, because the texture cache returns whole pages. */
		match_assert(THIS_FILE, 393, IN_RANGE(buffer_alignment_offset, 0, (k_alignement_bits<<1)-1));

		g_havok_memory_globals.second_overflow_pool_memory = initialize_2nd_overflow_pool(
			g_havok_memory_globals.memory_allocator_buffer + memory_offset,
			g_havok_memory_globals.second_overflow_pool_buffer,
			buffer_count - buffer_alignment_offset);

		error(_error_silent, "some large collision happended we are now using the 2nd havok overflow pool");
		havok_display_stats(true);
	}

	match_assert(THIS_FILE, 404, g_havok_memory_globals.second_overflow_pool_memory!=NULL);

	return g_havok_memory_globals.second_overflow_pool_memory;
}

bool is_havok_update_memory_initialized()
{
	bool const update_memory_initialized = g_havok_memory_globals.overflow_pool_memory != NULL;

	return update_memory_initialized;
}

unsigned int havok_get_maximum_memory_allocated()
{
	return calculate_16byte_aligned_runtime_pool_size() +
		calculate_16byte_aligned_startup_pool_size() +
		calculate_16byte_aligned_overflow_pool_size() +
		calculate_16byte_aligned_2nd_overflow_pool_size();
}

void havok_compute_memory_in_use(s_havok_memory_usage *havok_memory_usage)
{
	match_assert(THIS_FILE, 421, havok_memory_usage!=NULL);

	havok_compute_2nd_overflow_pool_memory_in_use(&havok_memory_usage->second_overflow_pool_memory_usage, g_havok_memory_globals.second_overflow_pool_memory);
	havok_compute_overflow_pool_memory_in_use(&havok_memory_usage->overflow_pool_memory_usage, g_havok_memory_globals.overflow_pool_memory);
	havok_compute_runtime_pool_memory_in_use(&havok_memory_usage->runtime_pool_memory_usage, g_havok_memory_globals.runtime_pool_memory);
	havok_compute_startup_pool_memory_in_use(&havok_memory_usage->startup_pool_memory_usage, g_havok_memory_globals.startup_pool_memory);
}

void *havok_aligned_malloc(int size, int alignment)
{
#ifndef TAG_BUILD
	match_unreachable(THIS_FILE, 436);

	return NULL;
#else
	match_assert(THIS_FILE, 440, g_havok_memory_globals.active_memory_allocator_type==_memory_allocator_type_system || game_in_editor() || havok_debug_force_malloc());
	match_assert(THIS_FILE, 441, g_havok_memory_globals.initialized);

	long const k_alignment_bits = 4;
	void *memory = system_malloc_aligned(size, k_alignment_bits);

	if (!memory)
	{
		char error_buffer[256];

		csnzprintf(error_buffer, sizeof(error_buffer), "Your system has run out of memory with a request for of %d bytes from havok", size);
		debug_dump_out_of_memory(THIS_FILE, 456);
		match_vassert(THIS_FILE, 458, false, error_buffer);
		create_and_upload_bug_files(error_buffer);
	}

	debug_track_nonheap_alloc(memory, size, _debug_memory_type_normal, THIS_FILE, 464, "havok_aligned_malloc", "", "");

	return memory;
#endif
}

void havok_aligned_free(void *pointer)
{
#ifndef TAG_BUILD
	match_unreachable(THIS_FILE, 474);
#else
	match_assert(THIS_FILE, 478, g_havok_memory_globals.initialized);
	match_assert(THIS_FILE, 479, g_havok_memory_globals.active_memory_allocator_type==_memory_allocator_type_system || game_in_editor() || havok_debug_force_malloc());

	system_free_aligned(pointer);
	debug_track_nonheap_free(pointer, THIS_FILE, 483);
#endif
}

void havok_set_active_memory_allocator(e_memory_allocator_type memory_allocator)
{
	match_assert(THIS_FILE, 492, g_havok_memory_globals.active_memory_allocator_type!=memory_allocator);
	match_assert(THIS_FILE, 493, g_havok_memory_globals.active_memory_allocator_type!=_memory_allocator_type_none);
	match_assert(THIS_FILE, 494, IN_RANGE(g_havok_memory_globals.active_memory_allocator_type, 0, k_memory_allocator_type_count-1));

	if (!g_havok_memory_always_system)
	{
		g_havok_memory_globals.active_memory_allocator_type = memory_allocator;
	}
}

e_memory_allocator_type havok_get_active_memory_allocator()
{
	match_assert(THIS_FILE, 507, g_havok_memory_globals.active_memory_allocator_type!=_memory_allocator_type_none);
	match_assert(THIS_FILE, 508, IN_RANGE(g_havok_memory_globals.active_memory_allocator_type, 0, k_memory_allocator_type_count-1));

	return g_havok_memory_globals.active_memory_allocator_type;
}

bool havok_memory_allocator_is_initialized()
{
	match_assert(THIS_FILE, 516, IN_RANGE(g_havok_memory_globals.active_memory_allocator_type, 0, k_memory_allocator_type_count-1));

	return g_havok_memory_globals.active_memory_allocator_type != _memory_allocator_type_none;
}

void havok_memory_temporary_initialize_system_allocator()
{
#ifndef TAG_BUILD
	match_unreachable(THIS_FILE, 525);
#else
	match_assert(THIS_FILE, 527, !havok_memory_allocator_is_initialized());

	if (!g_havok_memory_globals.memory_allocator_buffer)
	{
		havok_memory_initialize_global_allocations();
	}
	havok_memory_initialize();
	g_havok_memory_globals.active_memory_allocator_type = _memory_allocator_type_system;
	hkBaseSystem::init();

	match_assert(THIS_FILE, 538, g_havok_memory_globals.active_memory_allocator_type==_memory_allocator_type_system);
#endif
}

void havok_memory_temporary_dispose_system_allocator()
{
#ifndef TAG_BUILD
	match_unreachable(THIS_FILE, 549);
#else
	hkBaseSystem::quit();
	havok_memory_dispose();
#endif
}

e_havok_memory_condition_type havok_get_memory_condition_type(bool inside_havok_simulation_step)
{
	e_havok_memory_condition_type second_overflow_pool_havok_memory_condition_type = havok_get_2nd_overflow_pool_memory_condition_type(g_havok_memory_globals.second_overflow_pool_memory, inside_havok_simulation_step);
	e_havok_memory_condition_type overflow_pool_havok_memory_condition_type = havok_get_overflow_pool_memory_condition_type(g_havok_memory_globals.overflow_pool_memory, inside_havok_simulation_step);
	e_havok_memory_condition_type runtime_pool_havok_memory_condition_type = havok_get_runtime_pool_memory_condition_type(g_havok_memory_globals.runtime_pool_memory, inside_havok_simulation_step);
	e_havok_memory_condition_type havok_memory_condition_type = MAX(overflow_pool_havok_memory_condition_type, MAX(runtime_pool_havok_memory_condition_type, second_overflow_pool_havok_memory_condition_type));

	match_assert(THIS_FILE, 565, IN_RANGE(havok_memory_condition_type, 0, k_havok_memory_condition_type_count-1));

	return havok_memory_condition_type;
}

unsigned long havok_get_overflow_memory_usage()
{
	unsigned long const overflow_pool_memory_usage = havok_get_overflow_pool_memory_usage(g_havok_memory_globals.overflow_pool_memory);
	unsigned long const second_overflow_pool_memory_usage = havok_get_2nd_overflow_pool_memory_usage(g_havok_memory_globals.second_overflow_pool_memory);

	return overflow_pool_memory_usage + second_overflow_pool_memory_usage;
}

c_havok_memory::c_havok_memory()
{
	setStackArea(m_stack_buffer, k_stack_size);
}

c_havok_memory::~c_havok_memory()
{
}

void *c_havok_memory::allocate(int nbytes, HK_MEMORY_CLASS cl)
{
	void *memory;

	match_assert(THIS_FILE, 632, havok_can_modify_state());

	switch (havok_get_active_memory_allocator())
	{
#ifdef TAG_BUILD
	case _memory_allocator_type_system:
		memory = g_havok_memory_globals.malloc_memory->allocate(nbytes, cl);
		break;
#endif
	case _memory_allocator_type_startup:
		memory = g_havok_memory_globals.startup_pool_memory->allocate(nbytes, cl);
		break;
	case _memory_allocator_type_runtime:
		memory = g_havok_memory_globals.runtime_pool_memory->allocate(nbytes, cl);
		if (!memory)
		{
#ifdef TAG_BUILD
			if (game_in_editor() || havok_debug_force_malloc())
			{
				match_malloc_assert(THIS_FILE, 650, g_havok_memory_globals.malloc_memory!=NULL);

				memory = g_havok_memory_globals.malloc_memory->allocate(nbytes, cl);
				break;
			}
#endif

			match_assert(THIS_FILE, 658, g_havok_memory_globals.overflow_pool_memory!=NULL);

			memory = g_havok_memory_globals.overflow_pool_memory->allocate(nbytes, cl);
			if (!memory)
			{
				memory = havok_get_2nd_overflow_pool()->allocate(nbytes, cl);
			}
		}
		break;
	default:
		match_unreachable(THIS_FILE, 667);
		break;
	}

#ifdef DEBUG
	if (!memory)
	{
		havok_display_stats(true);
		match_vassert(THIS_FILE, 675, false, csnzprintf(temporary, sizeof(temporary), "havok pool has fatally run out of memory with request for %d bytes", nbytes));
	}
#endif

	return memory;
}

void c_havok_memory::deallocate(void *ptr)
{
	match_assert(THIS_FILE, 685, havok_can_modify_state());

	if (ptr)
	{
		switch (havok_get_active_memory_allocator())
		{
#ifdef TAG_BUILD
		case _memory_allocator_type_system:
			match_assert(THIS_FILE, 693, !is_startup_pool_memory_address(ptr, g_havok_memory_globals.startup_pool_memory)&&!is_runtime_pool_memory_address(ptr, g_havok_memory_globals.runtime_pool_memory));

			g_havok_memory_globals.malloc_memory->deallocate(ptr);
			break;
#endif
		case _memory_allocator_type_startup:
		case _memory_allocator_type_runtime:
			if (is_runtime_pool_memory_address(ptr, g_havok_memory_globals.runtime_pool_memory))
			{
				g_havok_memory_globals.runtime_pool_memory->deallocate(ptr);
			}
			else if (is_startup_pool_memory_address(ptr, g_havok_memory_globals.startup_pool_memory))
			{
				g_havok_memory_globals.startup_pool_memory->deallocate(ptr);
			}
			else
			{
#ifdef TAG_BUILD
				if (game_in_editor() || havok_debug_force_malloc())
				{
					match_malloc_assert(THIS_FILE, 714, g_havok_memory_globals.malloc_memory!=NULL);

					g_havok_memory_globals.malloc_memory->deallocate(ptr);
					break;
				}
#endif

				match_assert(THIS_FILE, 721, g_havok_memory_globals.overflow_pool_memory!=NULL);

				if (is_overflow_pool_memory_address(ptr, g_havok_memory_globals.overflow_pool_memory))
				{
					g_havok_memory_globals.overflow_pool_memory->deallocate(ptr);
				}
				else
				{
					havok_get_2nd_overflow_pool()->deallocate(ptr);
				}
			}
			break;
		default:
			match_unreachable(THIS_FILE, 735);
			break;
		}
	}
}

void *c_havok_memory::alignedAllocate(int alignment, int nbytes, HK_MEMORY_CLASS cl)
{
	void *memory;

	match_assert(THIS_FILE, 750, havok_can_modify_state());

	switch (havok_get_active_memory_allocator())
	{
#ifdef TAG_BUILD
	case _memory_allocator_type_system:
		memory = g_havok_memory_globals.malloc_memory->alignedAllocate(alignment, nbytes, cl);
		break;
#endif
	case _memory_allocator_type_startup:
		memory = g_havok_memory_globals.startup_pool_memory->alignedAllocate(alignment, nbytes, cl);
		break;
	case _memory_allocator_type_runtime:
		memory = g_havok_memory_globals.runtime_pool_memory->alignedAllocate(alignment, nbytes, cl);
		if (!memory)
		{
#ifdef TAG_BUILD
			if (game_in_editor() || havok_debug_force_malloc())
			{
				match_malloc_assert(THIS_FILE, 768, g_havok_memory_globals.malloc_memory!=NULL);

				memory = g_havok_memory_globals.malloc_memory->alignedAllocate(alignment, nbytes, cl);
				break;
			}
#endif

			match_assert(THIS_FILE, 776, g_havok_memory_globals.overflow_pool_memory!=NULL);

			memory = g_havok_memory_globals.overflow_pool_memory->alignedAllocate(alignment, nbytes, cl);
			if (!memory)
			{
				memory = havok_get_2nd_overflow_pool()->alignedAllocate(alignment, nbytes, cl);
			}
		}
		break;
	default:
		match_unreachable(THIS_FILE, 785);
		break;
	}

#ifdef DEBUG
	if (!memory)
	{
		havok_display_stats(true);
		match_vassert(THIS_FILE, 793, false, csnzprintf(temporary, sizeof(temporary), "havok pool has fatally run out of memory with request for %d bytes", nbytes));
	}
#endif

	return memory;
}

void c_havok_memory::alignedDeallocate(void *ptr)
{
	match_assert(THIS_FILE, 803, havok_can_modify_state());

	if (ptr)
	{
		switch (havok_get_active_memory_allocator())
		{
#ifdef TAG_BUILD
		case _memory_allocator_type_system:
			match_assert(THIS_FILE, 811, !is_startup_pool_memory_address(ptr, g_havok_memory_globals.startup_pool_memory)&&!is_runtime_pool_memory_address(ptr, g_havok_memory_globals.runtime_pool_memory));

			g_havok_memory_globals.malloc_memory->alignedDeallocate(ptr);
			break;
#endif
		case _memory_allocator_type_startup:
		case _memory_allocator_type_runtime:
			if (is_runtime_pool_memory_address(ptr, g_havok_memory_globals.runtime_pool_memory))
			{
				g_havok_memory_globals.runtime_pool_memory->alignedDeallocate(ptr);
			}
			else if (is_startup_pool_memory_address(ptr, g_havok_memory_globals.startup_pool_memory))
			{
				g_havok_memory_globals.startup_pool_memory->alignedDeallocate(ptr);
			}
			else
			{
#ifdef TAG_BUILD
				if (game_in_editor() || havok_debug_force_malloc())
				{
					match_malloc_assert(THIS_FILE, 832, g_havok_memory_globals.malloc_memory!=NULL);

					g_havok_memory_globals.malloc_memory->alignedDeallocate(ptr);
					break;
				}
#endif

				match_assert(THIS_FILE, 839, g_havok_memory_globals.overflow_pool_memory!=NULL);

				if (is_overflow_pool_memory_address(ptr, g_havok_memory_globals.overflow_pool_memory))
				{
					g_havok_memory_globals.overflow_pool_memory->alignedDeallocate(ptr);
				}
				else
				{
					havok_get_2nd_overflow_pool()->alignedDeallocate(ptr);
				}
			}
			break;
		default:
			match_unreachable(THIS_FILE, 853);
			break;
		}
	}
}

void *c_havok_memory::allocateChunk(int nbytes, HK_MEMORY_CLASS cl)
{
	void *memory;

	match_assert(THIS_FILE, 867, havok_can_modify_state());

	switch (havok_get_active_memory_allocator())
	{
#ifdef TAG_BUILD
	case _memory_allocator_type_system:
		memory = g_havok_memory_globals.malloc_memory->allocateChunk(nbytes, cl);
		break;
#endif
	case _memory_allocator_type_startup:
		memory = g_havok_memory_globals.startup_pool_memory->allocateChunk(nbytes, cl);
		break;
	case _memory_allocator_type_runtime:
		memory = g_havok_memory_globals.runtime_pool_memory->allocateChunk(nbytes, cl);
		if (!memory)
		{
#ifdef TAG_BUILD
			if (game_in_editor() || havok_debug_force_malloc())
			{
				match_malloc_assert(THIS_FILE, 886, g_havok_memory_globals.malloc_memory!=NULL);

				memory = g_havok_memory_globals.malloc_memory->allocateChunk(nbytes, cl);
				break;
			}
#endif

#ifdef DEBUG
			if (!g_havok_memory_globals.overflow_pool_memory)
			{
				havok_display_stats(true);
				match_vassert(THIS_FILE, 897, false, csnzprintf(temporary, sizeof(temporary), "overflow buffer is not available and runtime pool is full.  Failed reques for %d bytes", nbytes));
			}
#endif

			memory = g_havok_memory_globals.overflow_pool_memory->allocateChunk(nbytes, cl);
			if (!memory)
			{
				memory = havok_get_2nd_overflow_pool()->allocateChunk(nbytes, cl);
			}
		}
		break;
	default:
		match_unreachable(THIS_FILE, 908);
		break;
	}

#ifdef DEBUG
	if (!memory)
	{
		havok_display_stats(true);
		match_vassert(THIS_FILE, 916, false, csnzprintf(temporary, sizeof(temporary), "havok pool has fatally run out of memory with request for %d bytes", nbytes));
	}
#endif

	return memory;
}

void c_havok_memory::deallocateChunk(void *ptr, int nbytes, HK_MEMORY_CLASS cl)
{
	match_assert(THIS_FILE, 928, havok_can_modify_state());

	if (ptr)
	{
		switch (havok_get_active_memory_allocator())
		{
#ifdef TAG_BUILD
		case _memory_allocator_type_system:
			match_assert(THIS_FILE, 936, !is_startup_pool_memory_address(ptr, g_havok_memory_globals.startup_pool_memory)&&!is_runtime_pool_memory_address(ptr, g_havok_memory_globals.runtime_pool_memory));

			g_havok_memory_globals.malloc_memory->deallocateChunk(ptr, nbytes, cl);
			break;
#endif
		case _memory_allocator_type_startup:
		case _memory_allocator_type_runtime:
			if (is_runtime_pool_memory_address(ptr, g_havok_memory_globals.runtime_pool_memory))
			{
				g_havok_memory_globals.runtime_pool_memory->deallocateChunk(ptr, nbytes, cl);
			}
			else if (is_startup_pool_memory_address(ptr, g_havok_memory_globals.startup_pool_memory))
			{
				g_havok_memory_globals.startup_pool_memory->deallocateChunk(ptr, nbytes, cl);
			}
			else
			{
#ifdef TAG_BUILD
				if (game_in_editor() || havok_debug_force_malloc())
				{
					match_malloc_assert(THIS_FILE, 957, g_havok_memory_globals.malloc_memory!=NULL);

					g_havok_memory_globals.malloc_memory->deallocateChunk(ptr, nbytes, cl);
					break;
				}
#endif

				match_assert(THIS_FILE, 965, g_havok_memory_globals.overflow_pool_memory!=NULL);

				if (is_overflow_pool_memory_address(ptr, g_havok_memory_globals.overflow_pool_memory))
				{
					g_havok_memory_globals.overflow_pool_memory->deallocateChunk(ptr, nbytes, cl);
				}
				else
				{
					havok_get_2nd_overflow_pool()->deallocateChunk(ptr, nbytes, cl);
				}
			}
			break;
		default:
			match_unreachable(THIS_FILE, 979);
			break;
		}
	}
}

void c_havok_memory::printStatistics(hkOstream *c)
{
}

void c_havok_memory::getStatSynopsis(hkMemoryStatistics *in)
{
}

hkMemory *__cdecl halo_allocate_havok_memory_allocator()
{
	match_assert(THIS_FILE, 1002, &hkMemory::getInstance()==NULL);
	match_assert(THIS_FILE, 1003, havok_memory_allocator_is_initialized());
	match_assert(THIS_FILE, 1004, g_havok_memory_globals.startup_pool_memory!=NULL);

	return &g_havok_memory;
}
