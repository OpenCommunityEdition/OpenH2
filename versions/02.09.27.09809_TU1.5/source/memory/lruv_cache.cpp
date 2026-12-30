/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/sort.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "memory/persist.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "shell/shell.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <stdio.h>
#include <xmmintrin.h>

#ifdef OPENH2_NATIVE
/* port: report allocation failure to the shell in both desktop builds. */
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\memory\\lruv_cache.cpp"

enum
{
	LRUV_CACHE_SIGNATURE = 'weee',
	LRUV_CACHE_FOOTER_SIGNATURE = 'lvft',

	k_maximum_lruv_cache_holes = 256,
	k_maximum_minimum_age = 8
};

unsigned long const k_lruv_max_frame_index = LONG_MAX;
unsigned long const k_post_wrap_frame_index = 256;

/* ---------- macros */

#define lruv_cache_block_get(cache, block_index) (DATUM_GET((cache)->blocks, (block_index), s_lruv_cache_block))

#ifndef DEBUG
#define lruv_cache_verify(cache, verify_blocks) ((void)0)
#endif

/* ---------- types */

struct s_lruv_cache
{
	c_static_string<32> name;
	lruv_delete_block_proc delete_block_proc;
	lruv_locked_block_proc locked_block_proc;
	lruv_usage_block_proc usage_block_proc;
	e_hole_algorithm hole_algorithm;
	long page_count;
	long page_size_bits;
	unsigned long frame_index;
	long first_block_index;
	long last_block_index;
	long failed_page_sizes[k_maximum_minimum_age];
	s_data_array *blocks;
	unsigned long signature;
	c_allocation_base *allocation;
};

struct s_lruv_cache_block : s_datum_header
{
	word pad;
	long page_count;
	long first_page_index;
	long next_block_index;
	long previous_block_index;
	unsigned long last_used_frame_index;
};

struct s_lruv_cache_hole
{
	long previous_block_index;
	unsigned long last_used_frame_index;
	long first_page_index;
	long page_count;
};

struct s_lruv_persist_header
{
	c_static_string<32> name;
	e_hole_algorithm hole_algorithm;
	long page_count;
	long page_size_bits;
	unsigned long frame_index;
	long first_block_index;
	long last_block_index;
	unsigned long signature;
};

/* ---------- prototypes */

static void lruv_wrap_frame_index(s_lruv_cache *cache);
static void lruv_reset_failed_pages(s_lruv_cache *cache);
static long lruv_cache_bytes_to_pages(s_lruv_cache *cache, long size_in_bytes);
#ifdef DEBUG
static void lruv_cache_verify(s_lruv_cache *cache, bool verify_blocks);
#endif
static void sort_render_page_list(s_lruv_cache *cache, long *list, long count);

inline bool should_use_this_hole_fragmentation(s_lruv_cache const *cache, s_lruv_cache_hole const *hole, s_lruv_cache_hole const *best_hole);
inline bool should_use_this_hole_blend(s_lruv_cache const *cache, s_lruv_cache_hole const *hole, s_lruv_cache_hole const *best_hole);
inline bool should_use_this_hole_age(s_lruv_cache const *cache, s_lruv_cache_hole const *hole, s_lruv_cache_hole const *best_hole);

/* ---------- globals */

bool lruv_lirp_enabled = true;

/* ---------- code */

s_lruv_cache *lruv_new(char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc, char const *file, long line, c_allocation_base *allocation)
{
	long buffer_size = lruv_allocation_size(maximum_block_count);
	s_lruv_cache *cache = (s_lruv_cache *)allocation->ALLOCATE(buffer_size, file, line, "lruv_cache", NULL, name);

#ifdef OPENH2_NATIVE
	/* port: initialization writes the cache header and block array. */
	if (!cache)
		throw std::bad_alloc();
#endif

	lruv_initialize(cache, name, page_count, page_size_bits, maximum_block_count, delete_block_proc, locked_block_proc, usage_block_proc, allocation);

	return cache;
}

long lruv_allocation_size(long maximum_block_count)
{
	return sizeof(s_lruv_cache) + data_allocation_size(maximum_block_count, sizeof(s_lruv_cache_block), 0);
}

void lruv_initialize(s_lruv_cache *cache, char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc, c_allocation_base *allocation)
{
	s_data_array *blocks = (s_data_array *)(cache + 1);

	match_assert(THIS_FILE, 167, name);
	match_assert(THIS_FILE, 168, page_size_bits>=0 && page_size_bits<SHORT_BITS);
	match_assert(THIS_FILE, 169, maximum_block_count>0);

	data_initialize((s_data_array *)(cache + 1), name, maximum_block_count, sizeof(s_lruv_cache_block), 0, g_no_allocation);
	data_make_valid(blocks);

	csmemset(cache, 0, sizeof(*cache));
	cache->name.set(name);
	cache->delete_block_proc = delete_block_proc;
	cache->locked_block_proc = locked_block_proc;
	cache->usage_block_proc = usage_block_proc;
	cache->page_count = page_count;
	cache->page_size_bits = page_size_bits;
	cache->blocks = blocks;
	cache->signature = LRUV_CACHE_SIGNATURE;
	cache->first_block_index = NONE;
	cache->last_block_index = NONE;
	cache->frame_index = 1;
	cache->hole_algorithm = _lruv_hole_algorithm_age;
	cache->allocation = allocation;
	lruv_reset_failed_pages(cache);
	lruv_cache_verify(cache, true);
}

void lruv_set_hole_algorithm(s_lruv_cache *cache, e_hole_algorithm algorithm)
{
	match_assert(THIS_FILE, 208, cache);

	cache->hole_algorithm = algorithm;
}

void lruv_update_function_pointers(s_lruv_cache *cache, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc)
{
	match_assert(THIS_FILE, 220, cache);

	cache->delete_block_proc = delete_block_proc;
	cache->locked_block_proc = locked_block_proc;
}

void lruv_delete(s_lruv_cache *cache, char const *source_file, long source_line)
{
	c_allocation_base *allocation = cache->allocation;

	lruv_cache_verify(cache, true);
	allocation->DEALLOCATE(cache, source_file, source_line);
}

static void lruv_wrap_frame_index(s_lruv_cache *cache)
{
	c_data_iterator<s_lruv_cache_block> iterator;

	cache->frame_index = k_post_wrap_frame_index + 1;

	iterator.begin(cache->blocks);
	while (iterator.next())
	{
		unsigned long block_age = k_lruv_max_frame_index - iterator.m_datum->last_used_frame_index;

		if (block_age > k_post_wrap_frame_index)
		{
			iterator.m_datum->last_used_frame_index = 0;
		}
		else
		{
			iterator.m_datum->last_used_frame_index = k_post_wrap_frame_index - block_age;
			match_assert(THIS_FILE, 270, (k_post_wrap_frame_index - iterator.m_datum->last_used_frame_index) == block_age);
		}
	}
}

static void lruv_reset_failed_pages(s_lruv_cache *cache)
{
	match_assert(THIS_FILE, 280, cache);

	for (long age_index = 0; age_index < NUMBEROF(cache->failed_page_sizes); age_index++)
	{
		cache->failed_page_sizes[age_index] = LONG_MAX;
	}
}

void lruv_idle(s_lruv_cache *cache)
{
	lruv_cache_verify(cache, false);

	if (cache->frame_index == k_lruv_max_frame_index)
	{
		lruv_wrap_frame_index(cache);
	}
	else
	{
		cache->frame_index++;
	}

	lruv_reset_failed_pages(cache);
}

long lruv_persist_compact_size(s_lruv_cache const *cache)
{
	return data_persist_compact_size(cache->blocks) + sizeof(s_lruv_persist_header) + sizeof(unsigned long);
}

bool lruv_persist(s_lruv_cache const *cache, c_persist_stream *persist_stream)
{
	bool success = false;

	if (persist_stream)
	{
		s_lruv_persist_header persist_header;

		persist_header.name = cache->name;
		persist_header.hole_algorithm = cache->hole_algorithm;
		persist_header.page_count = cache->page_count;
		persist_header.page_size_bits = cache->page_size_bits;
		persist_header.frame_index = cache->frame_index;
		persist_header.first_block_index = cache->first_block_index;
		persist_header.last_block_index = cache->last_block_index;
		persist_header.signature = cache->signature;

		if (!persist_stream->write(&persist_header, sizeof(persist_header)))
		{
			goto done;
		}

		if (!data_persist(cache->blocks, persist_stream, NULL))
		{
			goto done;
		}

		{
			unsigned long lruv_persist_footer_tag = LRUV_CACHE_FOOTER_SIGNATURE;

			if (!persist_stream->write(&lruv_persist_footer_tag, sizeof(lruv_persist_footer_tag)))
			{
				goto done;
			}
		}

		success = true;
	}

done:
	return success;
}

bool lruv_restore(s_lruv_cache *cache, c_persist_stream *persist_stream, bool allow_resize)
{
	bool success = false;

	if (persist_stream)
	{
		s_lruv_persist_header persist_header;

		if (!persist_stream->read(&persist_header, sizeof(persist_header)))
		{
			goto done;
		}

		if (persist_header.signature != cache->signature)
		{
			goto done;
		}

		if (!persist_header.name.is_equal(cache->name.get_string()))
		{
			goto done;
		}

		/* The header is compared with itself, not with the cache. */
		if (persist_header.page_size_bits != persist_header.page_size_bits)
		{
			goto done;
		}

		if (!IN_RANGE(persist_header.hole_algorithm, 0, k_number_of_lruv_hole_algorithms - 1))
		{
			goto done;
		}

		if (allow_resize && persist_header.page_count > cache->page_count)
		{
			lruv_resize(cache, persist_header.page_count);
		}

		if (!data_restore(cache->blocks, persist_stream, NULL))
		{
			goto done;
		}

		cache->frame_index = persist_header.frame_index;
		cache->first_block_index = persist_header.first_block_index;
		cache->last_block_index = persist_header.last_block_index;
		cache->hole_algorithm = persist_header.hole_algorithm;

		{
			unsigned long lruv_persist_footer_tag = LRUV_CACHE_FOOTER_SIGNATURE;

			if (!persist_stream->read(&lruv_persist_footer_tag, sizeof(lruv_persist_footer_tag)))
			{
				goto done;
			}
		}

		if (persist_header.page_count > cache->page_count)
		{
			c_data_iterator<s_lruv_cache_block> block_iterator;

			block_iterator.begin(cache->blocks);
			while (block_iterator.next())
			{
				s_lruv_cache_block *block = block_iterator.get_datum();

				if (block->first_page_index + block->page_count > persist_header.page_count)
				{
					goto done;
				}
			}
		}

		success = true;
	}

done:
	return success;
}

long lruv_get_age(s_lruv_cache *cache)
{
	return cache->frame_index;
}

void lruv_flush(s_lruv_cache *cache)
{
	c_data_iterator<s_lruv_cache_block> iterator;

	lruv_cache_verify(cache, true);

	iterator.begin(cache->blocks);
	while (iterator.next())
	{
		lruv_block_delete(cache, iterator.get_index());
	}
}

bool lruv_verify_slave_data_array(s_lruv_cache const *cache, s_data_array const *slave_data)
{
	bool in_sync = true;

	{
		c_data_iterator<s_lruv_cache_block> iterator;

		iterator.begin(cache->blocks);
		while (iterator.next() && in_sync)
		{
			in_sync &= datum_try_and_get(slave_data, iterator.get_index()) != NULL;
		}
	}

	{
		c_data_iterator<void> iterator;

		iterator.begin((s_data_array *)slave_data);
		while (iterator.next() && in_sync)
		{
			in_sync &= datum_try_and_get(cache->blocks, iterator.get_index()) != NULL;
		}
	}

	return in_sync;
}

long lruv_block_new(s_lruv_cache *cache, long size, long minimum_age)
{
	long desired_page_count = lruv_cache_bytes_to_pages(cache, size);
	long new_block_index = NONE;
	/* An age of k_maximum_minimum_age or more indexes one past the end of failed_page_sizes. */
	long pinned_minimum_age = PIN(minimum_age, 0, k_maximum_minimum_age);

	match_assert(THIS_FILE, 582, desired_page_count>0);
	match_assert(THIS_FILE, 583, minimum_age>=0);

	if (desired_page_count >= cache->failed_page_sizes[pinned_minimum_age] && pinned_minimum_age > 0)
	{
		/* a block of this size or smaller has already failed at this age during this frame */
	}
	else
	{
		s_lruv_cache_hole best_hole;
		bool best_hole_valid = false;
		long oldest_unlocked_block_index = NONE;
		unsigned long oldest_block_last_used_frame_index;

		{
			s_lruv_cache_hole holes[k_maximum_lruv_cache_holes];
			long hole_read_index = 0;
			long hole_write_index = 0;
			long block_index = cache->first_block_index;
			long previous_block_index = NONE;
			long page_index = 0;

			while (page_index < cache->page_count)
			{
				unsigned long last_used_frame_index;
				long page_count;
				bool locked;

				if ((hole_write_index + 1) % k_maximum_lruv_cache_holes != hole_read_index)
				{
					s_lruv_cache_hole *hole = &holes[hole_write_index];

					hole->previous_block_index = previous_block_index;
					hole->first_page_index = page_index;
					hole->last_used_frame_index = 0;
					hole->page_count = 0;
					hole_write_index = (hole_write_index + 1) % k_maximum_lruv_cache_holes;
				}

				if (block_index == NONE)
				{
					last_used_frame_index = 0;
					page_count = cache->page_count - page_index;
					locked = false;
					page_index = cache->page_count;
				}
				else
				{
					s_lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

					if (page_index == block->first_page_index)
					{
						last_used_frame_index = block->last_used_frame_index;
						page_count = block->page_count;
						locked = cache->locked_block_proc && cache->locked_block_proc(block_index);

						if (block->last_used_frame_index + minimum_age >= cache->frame_index)
						{
							locked = true;
						}

						if (!locked && (oldest_unlocked_block_index == NONE || block->last_used_frame_index < oldest_block_last_used_frame_index))
						{
							oldest_unlocked_block_index = block_index;
							oldest_block_last_used_frame_index = block->last_used_frame_index;
						}

						previous_block_index = block_index;
						block_index = block->next_block_index;
						page_index = block->first_page_index + block->page_count;

						_mm_prefetch((char const *)&((s_lruv_cache_block *)cache->blocks->data)[DATUM_INDEX_TO_ABSOLUTE_INDEX(block_index)], _MM_HINT_T0);
					}
					else
					{
						last_used_frame_index = 0;
						page_count = block->first_page_index - page_index;
						locked = false;
						match_assert(THIS_FILE, 693, page_count>0);
						page_index = block->first_page_index;
					}
				}

				if (locked)
				{
					hole_read_index = hole_write_index;
				}
				else
				{
					for (long hole_index = hole_read_index; hole_index != hole_write_index; hole_index = (hole_index + 1) % k_maximum_lruv_cache_holes)
					{
						s_lruv_cache_hole *hole = &holes[hole_index];

						_mm_prefetch((char const *)&holes[(hole_index + 1) % k_maximum_lruv_cache_holes], _MM_HINT_T0);

						if (last_used_frame_index > hole->last_used_frame_index)
						{
							hole->last_used_frame_index = last_used_frame_index;
						}

						hole->page_count += page_count;

						if (hole->page_count >= desired_page_count)
						{
							bool use_this_hole = false;

							if (!best_hole_valid)
							{
								use_this_hole = true;
							}
							else
							{
								switch (cache->hole_algorithm)
								{
								case _lruv_hole_algorithm_age:
									use_this_hole = should_use_this_hole_age(cache, hole, &best_hole);
									break;
								case _lruv_hole_algorithm_fragmentation:
									use_this_hole = should_use_this_hole_fragmentation(cache, hole, &best_hole);
									break;
								case _lruv_hole_algorithm_blend:
									use_this_hole = should_use_this_hole_blend(cache, hole, &best_hole);
									break;
								default:
									match_unreachable(THIS_FILE, 748);
									break;
								}
							}

							if (use_this_hole)
							{
								best_hole = *hole;
								best_hole_valid = true;
							}

							match_assert(THIS_FILE, 759, hole_read_index==hole_index);
							hole_read_index = (hole_read_index + 1) % k_maximum_lruv_cache_holes;
						}
					}
				}
			}
		}

		if (best_hole_valid)
		{
			c_data_iterator<s_lruv_cache_block> block_iterator;

			block_iterator.begin(cache->blocks);
			while (block_iterator.next())
			{
				s_lruv_cache_block *block = block_iterator.get_datum();

				if (block->first_page_index < best_hole.first_page_index + desired_page_count && block->first_page_index + block->page_count > best_hole.first_page_index)
				{
					match_assert(THIS_FILE, 784, !cache->locked_block_proc || !cache->locked_block_proc(block_iterator.get_index()));
					lruv_block_delete(cache, block_iterator.get_index());
				}
			}

			if (cache->blocks->actual_count == cache->blocks->maximum_count && oldest_unlocked_block_index != NONE)
			{
				if (best_hole.previous_block_index == oldest_unlocked_block_index)
				{
					best_hole.previous_block_index = lruv_cache_block_get(cache, oldest_unlocked_block_index)->previous_block_index;
				}

				match_assert(THIS_FILE, 801, lruv_cache_block_get(cache, oldest_unlocked_block_index));
				match_assert(THIS_FILE, 802, !cache->locked_block_proc || !cache->locked_block_proc(oldest_unlocked_block_index));
				lruv_block_delete(cache, oldest_unlocked_block_index);
			}

			new_block_index = datum_new(cache->blocks);

			if (new_block_index != NONE)
			{
				s_lruv_cache_block *block = lruv_cache_block_get(cache, new_block_index);

				if (best_hole.previous_block_index == NONE)
				{
					if (cache->first_block_index == NONE)
					{
						match_assert(THIS_FILE, 817, cache->last_block_index==NONE);
						block->previous_block_index = NONE;
						cache->last_block_index = new_block_index;
					}
					else
					{
						s_lruv_cache_block *next_block = lruv_cache_block_get(cache, cache->first_block_index);

						match_assert(THIS_FILE, 825, next_block->previous_block_index==NONE);
						block->previous_block_index = NONE;
						next_block->previous_block_index = new_block_index;
					}
				}
				else
				{
					s_lruv_cache_block *previous_block = lruv_cache_block_get(cache, best_hole.previous_block_index);

					if (previous_block->next_block_index == NONE)
					{
						block->previous_block_index = cache->last_block_index;
						cache->last_block_index = new_block_index;
					}
					else
					{
						s_lruv_cache_block *next_block = lruv_cache_block_get(cache, previous_block->next_block_index);

						block->previous_block_index = next_block->previous_block_index;
						next_block->previous_block_index = new_block_index;
					}
				}

				if (best_hole.previous_block_index == NONE)
				{
					block->next_block_index = cache->first_block_index;
					cache->first_block_index = new_block_index;
				}
				else
				{
					s_lruv_cache_block *previous_block = lruv_cache_block_get(cache, best_hole.previous_block_index);

					block->next_block_index = previous_block->next_block_index;
					previous_block->next_block_index = new_block_index;
				}

				block->first_page_index = best_hole.first_page_index;
				block->page_count = desired_page_count;
				block->last_used_frame_index = cache->frame_index;
				lruv_cache_verify(cache, true);
			}
		}

		if (new_block_index == NONE && minimum_age == pinned_minimum_age)
		{
			cache->failed_page_sizes[pinned_minimum_age] = MIN(cache->failed_page_sizes[pinned_minimum_age], desired_page_count);
		}
	}

	return new_block_index;
}

inline bool should_use_this_hole_fragmentation(s_lruv_cache const *cache, s_lruv_cache_hole const *hole, s_lruv_cache_hole const *best_hole)
{
	bool use_this_hole = false;
	long max_age = 300;
	long sizable_difference = 150;
	long hole_age = PIN(cache->frame_index - hole->last_used_frame_index, 0, max_age);
	long best_hole_age = PIN(cache->frame_index - best_hole->last_used_frame_index, 0, max_age);

	if (hole_age + sizable_difference < best_hole_age)
	{
		use_this_hole = false;
	}
	else if (hole_age > best_hole_age + sizable_difference)
	{
		use_this_hole = true;
	}
	else if (hole->page_count < best_hole->page_count)
	{
		use_this_hole = true;
	}

	return use_this_hole;
}

inline bool should_use_this_hole_blend(s_lruv_cache const *cache, s_lruv_cache_hole const *hole, s_lruv_cache_hole const *best_hole)
{
	bool use_this_hole = false;
	long hole_age = MAX(cache->frame_index - hole->last_used_frame_index, 0);
	long best_hole_age = MAX(cache->frame_index - best_hole->last_used_frame_index, 0);
	long page_count = hole->page_count;
	long best_page_count = best_hole->page_count;

	use_this_hole = hole_age * best_page_count > best_hole_age * page_count;

	return use_this_hole;
}

inline bool should_use_this_hole_age(s_lruv_cache const *cache, s_lruv_cache_hole const *hole, s_lruv_cache_hole const *best_hole)
{
	bool use_this_hole = false;

	if (hole->last_used_frame_index < best_hole->last_used_frame_index ||
		(hole->last_used_frame_index == best_hole->last_used_frame_index && hole->page_count < best_hole->page_count))
	{
		use_this_hole = true;
	}

	return use_this_hole;
}

void lruv_block_delete(s_lruv_cache *cache, long block_index)
{
	s_lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

	lruv_cache_verify(cache, true);

	if (cache->delete_block_proc)
	{
		cache->delete_block_proc(block_index);
	}

	if (block->previous_block_index != NONE)
	{
		s_lruv_cache_block *previous_block = lruv_cache_block_get(cache, block->previous_block_index);

		previous_block->next_block_index = block->next_block_index;
	}
	else
	{
		match_assert(THIS_FILE, 907, cache->first_block_index==block_index);
		cache->first_block_index = block->next_block_index;
	}

	if (block->next_block_index != NONE)
	{
		s_lruv_cache_block *next_block = lruv_cache_block_get(cache, block->next_block_index);

		next_block->previous_block_index = block->previous_block_index;
	}
	else
	{
		match_assert(THIS_FILE, 920, cache->last_block_index==block_index);
		cache->last_block_index = block->previous_block_index;
	}

	datum_delete(cache->blocks, block_index);
	lruv_cache_verify(cache, true);
}

void lruv_block_touch(s_lruv_cache *cache, long block_index)
{
	s_lruv_cache_block *block;

	lruv_cache_verify(cache, false);
	block = lruv_cache_block_get(cache, block_index);
	block->last_used_frame_index = cache->frame_index;
}

long lruv_block_get_age(s_lruv_cache *cache, long block_index)
{
	s_lruv_cache_block *block;
	long age;

	lruv_cache_verify(cache, false);
	block = lruv_cache_block_get(cache, block_index);
	age = cache->frame_index - block->last_used_frame_index;

	return age;
}

void lruv_block_set_age(s_lruv_cache *cache, long block_index, long age)
{
	s_lruv_cache_block *block;

	lruv_cache_verify(cache, false);
	block = lruv_cache_block_get(cache, block_index);
	block->last_used_frame_index = cache->frame_index - age;
}

unsigned long lruv_block_get_address(s_lruv_cache *cache, long block_index)
{
	s_lruv_cache_block *block;

	lruv_cache_verify(cache, false);
	block = lruv_cache_block_get(cache, block_index);

	return block->first_page_index << cache->page_size_bits;
}

bool lruv_block_touched(s_lruv_cache *cache, long block_index)
{
	s_lruv_cache_block *block;

	lruv_cache_verify(cache, false);
	block = lruv_cache_block_get(cache, block_index);

	return block->last_used_frame_index == cache->frame_index;
}

void lruv_cache_get_page_usage(s_lruv_cache *cache, unsigned char *page_usage)
{
	c_data_iterator<s_lruv_cache_block> block_iterator;

	lruv_cache_verify(cache, true);
	csmemset(page_usage, 0, cache->page_count);

	block_iterator.begin(cache->blocks);
	while (block_iterator.next())
	{
		s_lruv_cache_block *block = block_iterator.get_datum();
		unsigned char block_usage = FLAG(_lruv_cache_page_usage_allocated_bit);

		if (cache->locked_block_proc && cache->locked_block_proc(block_iterator.get_index()))
		{
			SET_FLAG(block_usage, _lruv_cache_page_usage_locked_bit, true);
		}

		if (block->last_used_frame_index == cache->frame_index)
		{
			SET_FLAG(block_usage, _lruv_cache_page_usage_used_this_frame_bit, true);
		}

		if (block->last_used_frame_index + 30 < cache->frame_index)
		{
			SET_FLAG(block_usage, _lruv_cache_page_usage_old_bit, true);
		}

		if (cache->usage_block_proc)
		{
			unsigned char custom = cache->usage_block_proc(block_iterator.get_index());

			match_assert(THIS_FILE, 1045, (custom & FLAG_RANGE(0, k_lruv_cache_page_usage_flags_built_in_count-1)) == 0);
			block_usage |= custom;
		}

		csmemset(page_usage + block->first_page_index, block_usage, block->page_count);
	}
}

void lruv_resize(s_lruv_cache *cache, long new_page_count)
{
	c_data_iterator<s_lruv_cache_block> block_iterator;

	lruv_cache_verify(cache, true);

	block_iterator.begin(cache->blocks);
	while (block_iterator.next())
	{
		s_lruv_cache_block *block = block_iterator.get_datum();

		if (block->first_page_index + block->page_count > new_page_count)
		{
			lruv_block_delete(cache, block_iterator.get_index());
		}
	}

	cache->page_count = new_page_count;
}

long lruv_get_page_count(s_lruv_cache *cache)
{
	long page_count = cache->page_count;

	return page_count;
}

bool lruv_has_locked_proc(s_lruv_cache const *cache)
{
	match_assert(THIS_FILE, 1097, cache);

	return cache->locked_block_proc != NULL;
}

void lruv_debug_to_file(char const *path, char const *failed_allocation_name, long failed_allocation_size, s_lruv_cache *cache, lruv_header_proc header_proc, lruv_name_block_proc name_block_proc)
{
	FILE *stream;

	lruv_cache_verify(cache, true);

	stream = fopen(path, "w+");
	if (stream)
	{
		long block_index;
		long page_index;

		fprintf(stream, "%s\n", shell_get_version());
		fprintf(stream, "%s (v1: only blocks used this frame are locked)\n", cache->name.get_string());
		header_proc(stream);
		fprintf(stream, "\n#%d pages, each #%d bytes\n#%d blocks at frame index #%d\nfailed allocation of \"%s\" was #%d bytes (#%d pages)\n\n",
			cache->page_count,
			FLAG(cache->page_size_bits),
			cache->blocks->actual_count,
			cache->frame_index,
			failed_allocation_name,
			failed_allocation_size,
			lruv_cache_bytes_to_pages(cache, failed_allocation_size));

		block_index = cache->first_block_index;
		page_index = 0;
		while (page_index < cache->page_count)
		{
			unsigned long age = 0;
			char const *name = NULL;
			bool locked = false;
			long page_count;
			char name_buffer[1024];

			if (block_index == NONE)
			{
				page_count = cache->page_count - page_index;
				page_index = cache->page_count;
			}
			else
			{
				s_lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

				if (page_index == block->first_page_index)
				{
					age = cache->frame_index - block->last_used_frame_index;
					page_count = block->page_count;
					locked = cache->locked_block_proc && cache->locked_block_proc(block_index);

					if (block->last_used_frame_index + 1 >= cache->frame_index)
					{
						locked = true;
					}

					page_index = block->first_page_index + block->page_count;
					name = name_block_proc(name_buffer, sizeof(name_buffer), block_index);
					block_index = block->next_block_index;
				}
				else
				{
					page_count = block->first_page_index - page_index;
					match_assert(THIS_FILE, 1184, page_count>0);
					page_index = block->first_page_index;
				}
			}

			fprintf(stream, "%s % 5d% 5d %s\n", locked ? "L" : " ", page_count, age >= 0 && age < 9999 ? age : 9999, name ? name : "");
		}

		fprintf(stream, "\n");
		fclose(stream);
	}
}

long lruv_get_locked_pages(s_lruv_cache *cache, long minimum_age)
{
	c_data_iterator<s_lruv_cache_block> iterator;
	long locked_pages = 0;

	iterator.begin(cache->blocks);
	while (iterator.next())
	{
		long block_index = iterator.get_index();
		s_lruv_cache_block *block = iterator.get_datum();
		bool locked = false;

		if (block->last_used_frame_index + minimum_age >= cache->frame_index)
		{
			locked = true;
		}
		else
		{
			locked = cache->locked_block_proc && cache->locked_block_proc(block_index);
		}

		if (locked)
		{
			locked_pages += block->page_count;
		}
	}

	return locked_pages;
}

static long lruv_cache_bytes_to_pages(s_lruv_cache *cache, long size_in_bytes)
{
	long page_count = size_in_bytes >> cache->page_size_bits;

	if (size_in_bytes & MASK(cache->page_size_bits))
	{
		page_count++;
	}

	return page_count;
}

#ifdef DEBUG
static void lruv_cache_verify(s_lruv_cache *cache, bool verify_blocks)
{
	match_assert(THIS_FILE, 1254, cache);
	match_assert(THIS_FILE, 1255, cache->signature==LRUV_CACHE_SIGNATURE);
	data_verify(cache->blocks);

	if (verify_blocks)
	{
		long block_index = cache->first_block_index;

		while (block_index != NONE)
		{
			s_lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

			if (block->previous_block_index == NONE)
			{
				match_assert(THIS_FILE, 1270, cache->first_block_index==block_index);
			}
			else
			{
				s_lruv_cache_block *previous_block = lruv_cache_block_get(cache, block->previous_block_index);

				match_assert(THIS_FILE, 1276, previous_block->next_block_index==block_index);
				match_assert(THIS_FILE, 1277, previous_block->first_page_index<block->first_page_index);
				match_assert(THIS_FILE, 1278, previous_block->first_page_index+previous_block->page_count<=block->first_page_index);
			}

			if (block->next_block_index == NONE)
			{
				match_assert(THIS_FILE, 1284, cache->last_block_index==block_index);
			}
			else
			{
				s_lruv_cache_block *next_block = lruv_cache_block_get(cache, block->next_block_index);

				match_assert(THIS_FILE, 1290, next_block->previous_block_index==block_index);
				match_assert(THIS_FILE, 1291, next_block->first_page_index>block->first_page_index);
				match_assert(THIS_FILE, 1292, block->first_page_index+block->page_count<=next_block->first_page_index);
			}

			block_index = block->next_block_index;
		}
	}
}
#endif

void lruv_render_page_usage(s_lruv_cache *cache, char const *header, lruv_page_usage_color_proc callback, long row_count, long y_start)
{
	long const k_max_page_count = 32768;
	long page_count = MIN(lruv_get_page_count(cache), k_max_page_count);
	long row_width = render.camera.window_bounds.x1 - render.camera.window_bounds.x0;
	unsigned char page_info[k_max_page_count];

	if (header)
	{
		e_font_id font = _terminal_font;
		long line_height = font_get_line_height(font);
		rectangle2d bounds;

		draw_string_set_draw_mode(font, _text_style_plain, _text_justification_left, 0, global_real_argb_white, global_real_argb_black);

		bounds.x0 = render.camera.window_bounds.x0;
		bounds.x1 = render.camera.window_bounds.x1;
		bounds.y0 = render.camera.window_bounds.y0 + y_start;
		bounds.y1 = bounds.y0 + line_height;
		offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, header);

		y_start += line_height;
	}

	rasterizer_debug_end();
	rasterizer_debug_begin_screenspace();

	csmemset(page_info, 0, page_count);

	if (page_count <= k_max_page_count)
	{
		lruv_cache_get_page_usage(cache, page_info);
	}

	for (long page_index = 0; page_index < page_count; page_index++)
	{
		for (long row = 0; row < row_count; row++)
		{
			real_rgb_color const *color = callback(row, page_info[page_index]);

			if (color)
			{
				long x = render.camera.window_bounds.x0 + page_index % row_width;
				long y = render.camera.window_bounds.y0 + y_start + 10 * (page_index / row_width * row_count + row);
				point2d line_point[2];
				real_argb_color color_argb;

				line_point[0].x = x;
				line_point[0].y = y;
				line_point[1].x = x;
				line_point[1].y = y + 10;

				color_argb.rgb = *color;
				color_argb.alpha = 1.0f;

				rasterizer_debug_line_screenspace(&line_point[0], &line_point[1], &color_argb, NULL);
			}
		}
	}

	rasterizer_debug_end_screenspace();
	rasterizer_debug_begin(true);
}

bool sort_render_page_list_compare(long inA, long inB, void const *compare_data)
{
	bool result;
	s_lruv_cache *cache = (s_lruv_cache *)compare_data;
	s_lruv_cache_block *block_a = lruv_cache_block_get(cache, inA);
	s_lruv_cache_block *block_b = lruv_cache_block_get(cache, inB);
	long age_a = lruv_block_get_age(cache, inA);
	long age_b = lruv_block_get_age(cache, inB);
	bool a_is_old = age_a > 9;
	bool b_is_old = age_b > 9;

	if (a_is_old && !b_is_old)
	{
		result = true;
	}
	else if (!a_is_old && b_is_old)
	{
		result = false;
	}
	else
	{
		result = block_a->page_count < block_b->page_count;
	}

	return result;
}

void lruv_render_page_list(s_lruv_cache *cache, char const *header, lruv_page_list_get_string_proc callback)
{
	long const k_lruv_render_page_list_count = 50;
	long block_count = 0;
	c_data_iterator<s_lruv_cache_block> iterator;
	long block_list[250];

	iterator.begin(cache->blocks);
	while (iterator.next())
	{
		if (block_count >= NUMBEROF(block_list))
		{
			sort_render_page_list(cache, block_list, block_count);
			block_count = k_lruv_render_page_list_count;
		}

		match_assert(THIS_FILE, 1441, block_count < NUMBEROF(block_list));
		block_list[block_count] = iterator.get_index();
		block_count++;
	}

	sort_render_page_list(cache, block_list, block_count);
	block_count = MIN(block_count, k_lruv_render_page_list_count);

	draw_string_reset_state();

	{
		short tab_stops[3];
		rectangle2d frame_bounds;

		rasterizer_get_frame_bounds(&frame_bounds);
		tab_stops[0] = frame_bounds.x0;
		tab_stops[1] = frame_bounds.x0 + 60;
		tab_stops[2] = frame_bounds.x0 + 90;
		draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
		draw_string_set_font(_terminal_font);
	}

	for (long i = 0; i < block_count; i++)
	{
		long block_index = block_list[i];
		char age_string[2];
		char custom_string[1024];
		char render_string[1024];
		s_lruv_cache_block *cache_block = lruv_cache_block_get(cache, block_index);
		long age = lruv_block_get_age(cache, block_index);

		if (age < 9)
		{
			csnzprintf(age_string, sizeof(age_string), "%d", age);
		}
		else
		{
			csnzprintf(age_string, sizeof(age_string), "+");
		}

		custom_string[0] = '\0';
		if (callback)
		{
			callback(custom_string, sizeof(custom_string), block_index);
		}

		csnzprintf(render_string, sizeof(render_string), "|t%d |t%s |t%s", cache_block->page_count << cache->page_size_bits, age_string, custom_string);

		{
			rectangle2d bounds;

			bounds.x0 = 10;
			bounds.x1 = SHORT_MAX;
			bounds.y0 = 10 * i + 35;
			bounds.y1 = SHORT_MAX;
			draw_string_set_color(global_real_argb_white);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, render_string);
		}
	}

	draw_string_reset_state();
}

static void sort_render_page_list(s_lruv_cache *cache, long *list, long count)
{
	qsort_4byte(list, count, sort_render_page_list_compare, cache);
}
