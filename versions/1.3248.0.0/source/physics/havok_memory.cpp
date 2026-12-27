#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "physics/havok_memory.h"
#include "physics/havok_debug.h"
#include "physics/havok.h"
#include "visibility/visibility_collection.h"
#include "cache/texture_cache.h"

class hkMemory;

struct s_havok_memory_globals
{
	bool initialized;
	bool unknown01;
	long last_garbage_collection_reset_time;
	char *memory_allocator_buffer;
	char *second_overflow_pool_buffer;
	e_memory_allocator_type active_memory_allocator_type;
	hkMemory *startup_pool_memory;
	hkMemory *runtime_pool_memory;
	hkMemory *overflow_pool_memory;
	hkMemory *second_overflow_pool_memory;
};

extern s_havok_memory_globals g_havok_memory_globals;

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_memory.cpp"

bool havok_overflow_memory_is_active()
{
	match_assert(THIS_FILE, 221, havok_memory_allocator_is_initialized());

	return g_havok_memory_globals.overflow_pool_memory != NULL;
}

bool is_havok_update_memory_initialized()
{
	bool const update_memory_initialized = g_havok_memory_globals.overflow_pool_memory != NULL;

	return update_memory_initialized;
}

void *havok_aligned_malloc(int size, int alignment)
{
	match_unreachable(THIS_FILE, 467);

	return NULL;
}

void havok_aligned_free(void *pointer)
{
	match_unreachable(THIS_FILE, 505);
}

void havok_set_active_memory_allocator(e_memory_allocator_type memory_allocator)
{
	match_assert(THIS_FILE, 523, g_havok_memory_globals.active_memory_allocator_type!=memory_allocator);
	match_assert(THIS_FILE, 524, g_havok_memory_globals.active_memory_allocator_type!=_memory_allocator_type_none);
	match_assert(THIS_FILE, 525, IN_RANGE(g_havok_memory_globals.active_memory_allocator_type, 0, k_memory_allocator_type_count-1));

	if (!g_havok_memory_always_system)
	{
		g_havok_memory_globals.active_memory_allocator_type = memory_allocator;
	}
}

e_memory_allocator_type havok_get_active_memory_allocator()
{
	match_assert(THIS_FILE, 538, g_havok_memory_globals.active_memory_allocator_type!=_memory_allocator_type_none);
	match_assert(THIS_FILE, 539, IN_RANGE(g_havok_memory_globals.active_memory_allocator_type, 0, k_memory_allocator_type_count-1));

	return g_havok_memory_globals.active_memory_allocator_type;
}

bool havok_memory_allocator_is_initialized()
{
	match_assert(THIS_FILE, 547, IN_RANGE(g_havok_memory_globals.active_memory_allocator_type, 0, k_memory_allocator_type_count-1));

	return g_havok_memory_globals.active_memory_allocator_type != _memory_allocator_type_none;
}

void havok_memory_temporary_initialize_system_allocator()
{
	match_unreachable(THIS_FILE, 556);
}

void havok_memory_temporary_dispose_system_allocator()
{
	match_unreachable(THIS_FILE, 580);
}

enum e_havok_memory_condition_type
{
	_havok_memory_condition_type_green = 0,
	_havok_memory_condition_type_yellow,
	_havok_memory_condition_type_orange,
	_havok_memory_condition_type_red,

	k_havok_memory_condition_type_count
};

enum { k_minimum_overflow_memory_size = 0x25800 };

void *debug_malloc(size_t size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *source_file, long source_line);
long calculate_16byte_aligned_runtime_pool_size();
void havok_compute_runtime_pool_memory_in_use(s_runtime_pool_memory_usage *runtime_pool_memory_usage, hkMemory *pool);
e_havok_memory_condition_type havok_get_runtime_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
long calculate_16byte_aligned_startup_pool_size();
void havok_compute_startup_pool_memory_in_use(s_startup_pool_memory_usage *startup_pool_memory_usage, hkMemory *pool);
long calculate_16byte_aligned_overflow_pool_size();
hkMemory *initialize_overflow_pool(void *memory, char *buffer, long buffer_count);
void dispose_overflow_pool(hkMemory *overflow_pool);
void havok_compute_overflow_pool_memory_in_use(s_overflow_pool_memory_usage *overflow_pool_memory_usage, hkMemory *pool);
e_havok_memory_condition_type havok_get_overflow_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
unsigned long havok_get_overflow_pool_memory_usage(hkMemory *pool);
long calculate_16byte_aligned_2nd_overflow_pool_size();
void dispose_2nd_overflow_pool(hkMemory *overflow_pool);
void havok_compute_2nd_overflow_pool_memory_in_use(s_2nd_overflow_pool_memory_usage *overflow_pool_memory_usage, hkMemory *pool);
e_havok_memory_condition_type havok_get_2nd_overflow_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
unsigned long havok_get_2nd_overflow_pool_memory_usage(hkMemory *pool);

void havok_memory_initialize_global_allocations()
{
	long const k_alignement_bits = 4;

	match_assert(THIS_FILE, 198, g_havok_memory_globals.memory_allocator_buffer==NULL);
	match_assert(THIS_FILE, 199, g_havok_memory_globals.second_overflow_pool_buffer==NULL);

	g_havok_memory_globals.memory_allocator_buffer = (char *)debug_malloc(havok_get_maximum_memory_allocated(), k_alignement_bits, THIS_FILE, 201, NULL, NULL, NULL);
}

void havok_memory_dispose_global_allocations()
{
	match_assert(THIS_FILE, 209, g_havok_memory_globals.memory_allocator_buffer!=NULL);
	match_assert(THIS_FILE, 210, g_havok_memory_globals.second_overflow_pool_buffer==NULL);

	debug_free(g_havok_memory_globals.memory_allocator_buffer, THIS_FILE, 212);
	g_havok_memory_globals.memory_allocator_buffer = NULL;
}

void havok_memory_update_initialize()
{
	match_assert(THIS_FILE, 229, g_havok_memory_globals.overflow_pool_memory==NULL);
	match_assert(THIS_FILE, 230, g_havok_memory_globals.memory_allocator_buffer!=NULL);

	long overflow_memory_size;
	long const k_16_byte_alignment_mask = 15;
	char *overflow_memory_buffer = (char *)visibility_collection_borrow_region_memory(&overflow_memory_size);
	match_vassert(THIS_FILE, 235, overflow_memory_size >= k_minimum_overflow_memory_size, "hey Ben! why are you short changing me?");

	if (TEST_MASK(reinterpret_cast<size_t>(overflow_memory_buffer), k_16_byte_alignment_mask))
	{
		long const offset = (16 - reinterpret_cast<size_t>(overflow_memory_buffer)) & k_16_byte_alignment_mask;

		overflow_memory_buffer += offset;
		overflow_memory_size -= offset;
	}

	match_vassert(THIS_FILE, 245, (reinterpret_cast<size_t>(overflow_memory_buffer)&k_16_byte_alignment_mask) == 0, "(reinterpret_cast<long>(overflow_memory_buffer)&k_16_byte_alignment_mask) == 0");

	g_havok_memory_globals.overflow_pool_memory = initialize_overflow_pool(
		g_havok_memory_globals.memory_allocator_buffer + calculate_16byte_aligned_startup_pool_size() + calculate_16byte_aligned_runtime_pool_size(),
		overflow_memory_buffer,
		overflow_memory_size);
}

void havok_memory_garbage_collect_reset_allocated_state()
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

	match_assert(THIS_FILE, 373, (g_havok_memory_globals.second_overflow_pool_buffer==NULL) == (g_havok_memory_globals.second_overflow_pool_memory==NULL));

	if (g_havok_memory_globals.second_overflow_pool_memory)
	{
		dispose_2nd_overflow_pool(g_havok_memory_globals.second_overflow_pool_memory);
		g_havok_memory_globals.second_overflow_pool_memory = NULL;
		texture_cache_free(g_havok_memory_globals.second_overflow_pool_buffer, THIS_FILE, 379);
		g_havok_memory_globals.second_overflow_pool_buffer = NULL;
	}
}

size_t havok_get_maximum_memory_allocated()
{
	return calculate_16byte_aligned_runtime_pool_size() +
		calculate_16byte_aligned_startup_pool_size() +
		calculate_16byte_aligned_overflow_pool_size() +
		calculate_16byte_aligned_2nd_overflow_pool_size();
}

void havok_compute_memory_in_use(s_havok_memory_usage *havok_memory_usage)
{
	match_assert(THIS_FILE, 452, havok_memory_usage!=NULL);

	havok_compute_2nd_overflow_pool_memory_in_use(&havok_memory_usage->second_overflow_pool_memory_usage, g_havok_memory_globals.second_overflow_pool_memory);
	havok_compute_overflow_pool_memory_in_use(&havok_memory_usage->overflow_pool_memory_usage, g_havok_memory_globals.overflow_pool_memory);
	havok_compute_runtime_pool_memory_in_use(&havok_memory_usage->runtime_pool_memory_usage, g_havok_memory_globals.runtime_pool_memory);
	havok_compute_startup_pool_memory_in_use(&havok_memory_usage->startup_pool_memory_usage, g_havok_memory_globals.startup_pool_memory);
}

e_havok_memory_condition_type havok_get_memory_condition_type(bool inside_havok_simulation_step)
{
	e_havok_memory_condition_type second_overflow_pool_havok_memory_condition_type = havok_get_2nd_overflow_pool_memory_condition_type(g_havok_memory_globals.second_overflow_pool_memory, inside_havok_simulation_step);
	e_havok_memory_condition_type overflow_pool_havok_memory_condition_type = havok_get_overflow_pool_memory_condition_type(g_havok_memory_globals.overflow_pool_memory, inside_havok_simulation_step);
	e_havok_memory_condition_type runtime_pool_havok_memory_condition_type = havok_get_runtime_pool_memory_condition_type(g_havok_memory_globals.runtime_pool_memory, inside_havok_simulation_step);
	e_havok_memory_condition_type havok_memory_condition_type = MAX(overflow_pool_havok_memory_condition_type, MAX(runtime_pool_havok_memory_condition_type, second_overflow_pool_havok_memory_condition_type));

	match_assert(THIS_FILE, 596, IN_RANGE(havok_memory_condition_type, 0, k_havok_memory_condition_type_count-1));

	return havok_memory_condition_type;
}

unsigned long havok_get_overflow_memory_usage()
{
	unsigned long const overflow_pool_memory_usage = havok_get_overflow_pool_memory_usage(g_havok_memory_globals.overflow_pool_memory);
	unsigned long const second_overflow_pool_memory_usage = havok_get_2nd_overflow_pool_memory_usage(g_havok_memory_globals.second_overflow_pool_memory);

	return overflow_pool_memory_usage + second_overflow_pool_memory_usage;
}

enum
{
	k_maximum_cleanup_iterations = 50,
	k_recent_garbage_collection_reset_ticks = 10,
	k_maximum_2nd_overflow_pool_buffer_size = 0x800000,
	k_minimum_2nd_overflow_pool_buffer_size = 0x100000
};

void *texture_cache_malloc(size_t size, e_texture_cache_allocation allocation_speed, char const *source_file, long source_line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *));
void dispose_startup_pool(hkMemory *pool);
void dispose_runtime_pool(hkMemory *pool);
hkMemory *initialize_2nd_overflow_pool(void *memory, char *buffer, long buffer_count);

void havok_memory_dispose()
{
	if (is_havok_update_memory_initialized())
	{
		havok_memory_update_dispose();
	}

	match_assert(THIS_FILE, 165, (g_havok_memory_globals.second_overflow_pool_buffer==NULL) == (g_havok_memory_globals.second_overflow_pool_memory==NULL));

	if (g_havok_memory_globals.second_overflow_pool_memory)
	{
		dispose_2nd_overflow_pool(g_havok_memory_globals.second_overflow_pool_memory);
		g_havok_memory_globals.second_overflow_pool_memory = NULL;
		texture_cache_free(g_havok_memory_globals.second_overflow_pool_buffer, THIS_FILE, 171);
		g_havok_memory_globals.second_overflow_pool_buffer = NULL;
	}

	dispose_startup_pool(g_havok_memory_globals.startup_pool_memory);
	g_havok_memory_globals.startup_pool_memory = NULL;
	dispose_runtime_pool(g_havok_memory_globals.runtime_pool_memory);
	g_havok_memory_globals.runtime_pool_memory = NULL;
	g_havok_memory_globals.active_memory_allocator_type = _memory_allocator_type_none;
	g_havok_memory_globals.initialized = false;
}

void havok_memory_garbage_collect()
{
	if (!game_in_editor() && !havok_debug_force_malloc() && !havok_garbage_collection_locked())
	{
		long const k_maximum_garbage_collection_iterations = 8;
		e_havok_memory_condition_type current_memory_condition = havok_get_memory_condition_type(false);
		long havok_reclaim_memory_level;

		havok_garbage_collection_lock(true);

		match_assert(THIS_FILE, 269, g_havok_memory_globals.memory_allocator_buffer!=NULL);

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
						match_vassert(THIS_FILE, 329, false, "havok performed on 50 cleanup iterations");
						break;
					}
				}
				while (true);
			}
		}

		match_assert(THIS_FILE, 338, havok_get_overflow_pool_memory_condition_type(g_havok_memory_globals.overflow_pool_memory, false)!=_havok_memory_condition_type_red);

		havok_garbage_collection_lock(false);
	}
}

hkMemory *havok_get_2nd_overflow_pool()
{
	if (!g_havok_memory_globals.second_overflow_pool_memory)
	{
		match_assert(THIS_FILE, 399, g_havok_memory_globals.overflow_pool_memory!=NULL);

		long const k_alignement_bits = 4;
		long const memory_offset = calculate_16byte_aligned_startup_pool_size() + calculate_16byte_aligned_runtime_pool_size() + calculate_16byte_aligned_overflow_pool_size();
		long buffer_count = k_maximum_2nd_overflow_pool_buffer_size;

		while (buffer_count >= k_minimum_2nd_overflow_pool_buffer_size)
		{
			g_havok_memory_globals.second_overflow_pool_buffer = (char *)texture_cache_malloc(static_cast<size_t>(buffer_count), _texture_cache_allocation_most_reliable, THIS_FILE, 409, NULL, NULL, NULL);
			if (g_havok_memory_globals.second_overflow_pool_buffer)
			{
				break;
			}

			buffer_count >>= 1;
		}

		match_malloc_assert(THIS_FILE, 419, g_havok_memory_globals.second_overflow_pool_buffer!=NULL);

		char *aligned_pool_buffer = (char *)align_pointer(g_havok_memory_globals.second_overflow_pool_buffer, k_alignement_bits);
		long buffer_alignment_offset = aligned_pool_buffer - g_havok_memory_globals.second_overflow_pool_buffer;

		/* an original bug: (1<<k_alignement_bits)-1 was meant, and the pool below gets the buffer that is not aligned.
		   Without effect, because the texture cache returns whole pages. */
		match_assert(THIS_FILE, 424, IN_RANGE(buffer_alignment_offset, 0, (k_alignement_bits<<1)-1));

		g_havok_memory_globals.second_overflow_pool_memory = initialize_2nd_overflow_pool(
			g_havok_memory_globals.memory_allocator_buffer + memory_offset,
			g_havok_memory_globals.second_overflow_pool_buffer,
			buffer_count - buffer_alignment_offset);

		error(_error_silent, "some large collision happended we are now using the 2nd havok overflow pool");
		havok_display_stats(true);
	}

	match_assert(THIS_FILE, 435, g_havok_memory_globals.second_overflow_pool_memory!=NULL);

	return g_havok_memory_globals.second_overflow_pool_memory;
}

// MCC's global allocator pointer is also used by the visibility query code.
class hkArrayMemory;
extern hkArrayMemory *g_visibility_query_memory;

struct s_havok_memory_layout
{
	// Inferred from the allocator vtable at 0x181CCAF00 and the count at +0x10.
	byte unknown00[0x10];
	long m_referenceCount;
};
extern s_havok_memory_layout g_havok_memory;

hkMemory *initialize_startup_pool(void *memory);
hkMemory *initialize_runtime_pool(void *memory);

void havok_memory_initialize()
{
	match_vassert(THIS_FILE, 127, g_visibility_query_memory == NULL, "&hkMemory::getInstance()==NULL");

	g_havok_memory_globals.last_garbage_collection_reset_time = NONE;
	g_havok_memory_globals.active_memory_allocator_type = _memory_allocator_type_startup;
	g_havok_memory_globals.initialized = true;

	match_assert(THIS_FILE, 140, g_havok_memory_globals.memory_allocator_buffer!=NULL);

	g_havok_memory_globals.startup_pool_memory = initialize_startup_pool(g_havok_memory_globals.memory_allocator_buffer);
	g_havok_memory_globals.runtime_pool_memory = initialize_runtime_pool(g_havok_memory_globals.memory_allocator_buffer + calculate_16byte_aligned_startup_pool_size());
	g_havok_memory_globals.unknown01 = false;

	match_assert(THIS_FILE, 150, g_havok_memory.m_referenceCount==1);

	g_havok_memory.m_referenceCount++;
}
