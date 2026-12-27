/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "shell/shell.h"
#include <stdio.h>
#include <string.h>
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\lruv_cache.cpp"

enum
{
	LRUV_CACHE_SIGNATURE = 'weee',

	k_maximum_lruv_cache_holes = 256
};

/* ---------- macros */

#define lruv_cache_block_get(cache, block_index) (DATUM_GET((cache)->blocks, (block_index), lruv_cache_block))

/* ---------- types */

struct lruv_cache
{
	char name[32];
	lruv_delete_block_proc delete_block_proc;
	lruv_locked_block_proc locked_block_proc;
	lruv_usage_block_proc usage_block_proc;
	long page_count;
	long page_size_bits;
	unsigned long frame_index;
	long first_block_index;
	long last_block_index;
	s_data_array *blocks;
	unsigned long signature;
};

struct lruv_cache_block : s_datum_header
{
	byte unused_flags[2];
	long page_count;
	long first_page_index;
	long next_block_index;
	long previous_block_index;
	unsigned long last_used_frame_index;
	unsigned long unused[1];
};

struct lruv_cache_hole
{
	long previous_block_index;
	unsigned long last_used_frame_index;
	long first_page_index;
	long page_count;
};

/* ---------- prototypes */

static long lruv_cache_bytes_to_pages(lruv_cache *cache, long size_in_bytes);
static void lruv_cache_verify(lruv_cache *cache, bool verify_blocks);

/* ---------- code */

lruv_cache *lruv_new(char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc)
{
	lruv_cache *cache = lruv_new_with_allocator(NULL, name, page_count, page_size_bits, maximum_block_count, delete_block_proc, locked_block_proc, usage_block_proc);

	return cache;
}

lruv_cache *lruv_new_with_allocator(lruv_allocate_proc allocate_proc, char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc)
{
	long buffer_size = lruv_allocation_size(maximum_block_count);
	lruv_cache *cache;

	if (!allocate_proc)
	{
		cache = (lruv_cache *)debug_malloc(buffer_size, 0, THIS_FILE, 106, "lruv_cache", name, NULL);
	}
	else
	{
		cache = (lruv_cache *)allocate_proc(name, "lruv cache", buffer_size);
	}

	lruv_initialize(cache, name, page_count, page_size_bits, maximum_block_count, delete_block_proc, locked_block_proc, usage_block_proc);

	return cache;
}

long lruv_allocation_size(long maximum_block_count)
{
	return sizeof(lruv_cache) + data_allocation_size(maximum_block_count, sizeof(lruv_cache_block));
}

void lruv_initialize(lruv_cache *cache, char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc)
{
	s_data_array *blocks = (s_data_array *)(cache + 1);

	match_assert(THIS_FILE, 138, name);
	match_assert(THIS_FILE, 139, page_size_bits>=0 && page_size_bits<SHORT_BITS);
	match_assert(THIS_FILE, 140, maximum_block_count>0);

	data_initialize((s_data_array *)(cache + 1), name, maximum_block_count, sizeof(lruv_cache_block));
	data_make_valid(blocks);

	csmemset(cache, 0, sizeof(*cache));
	strncpy(cache->name, name, sizeof(cache->name) - 1);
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
	lruv_cache_verify(cache, true);
}

void lruv_update_function_pointers(lruv_cache *cache, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc)
{
	match_assert(THIS_FILE, 177, cache);

	cache->delete_block_proc = delete_block_proc;
	cache->locked_block_proc = locked_block_proc;
}

void lruv_delete(lruv_cache *cache)
{
	lruv_cache_verify(cache, true);
	csmemset(cache, 0, sizeof(*cache));
	debug_free(cache, THIS_FILE, 192);
}

void lruv_idle(lruv_cache *cache)
{
	lruv_cache_verify(cache, false);
	cache->frame_index++;
}

void lruv_flush(lruv_cache *cache)
{
	c_data_iterator<lruv_cache_block> iterator;

	lruv_cache_verify(cache, true);

	iterator.begin(cache->blocks);
	while (iterator.next())
	{
		lruv_block_delete(cache, iterator.get_index());
	}
}

long lruv_block_new(lruv_cache *cache, long size, long minimum_age)
{
	long desired_page_count = lruv_cache_bytes_to_pages(cache, size);
	long new_block_index = NONE;
	lruv_cache_hole best_hole;
	bool best_hole_valid = false;
	long oldest_unlocked_block_index = NONE;
	unsigned long oldest_block_last_used_frame_index;

	match_assert(THIS_FILE, 254, desired_page_count>0);

	{
		lruv_cache_hole holes[k_maximum_lruv_cache_holes];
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
				lruv_cache_hole *hole = &holes[hole_write_index];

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
				lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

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

					_mm_prefetch((char const *)&((lruv_cache_block *)cache->blocks->data)[DATUM_INDEX_TO_ABSOLUTE_INDEX(block_index)], _MM_HINT_T0);
				}
				else
				{
					last_used_frame_index = 0;
					page_count = block->first_page_index - page_index;
					locked = false;
					match_assert(THIS_FILE, 346, page_count>0);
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
					lruv_cache_hole *hole = &holes[hole_index];

					_mm_prefetch((char const *)&holes[(hole_index + 1) % k_maximum_lruv_cache_holes], _MM_HINT_T0);

					if (last_used_frame_index > hole->last_used_frame_index)
					{
						hole->last_used_frame_index = last_used_frame_index;
					}

					hole->page_count += page_count;

					if (hole->page_count >= desired_page_count)
					{
						if (!best_hole_valid ||
							hole->last_used_frame_index < best_hole.last_used_frame_index ||
							(hole->last_used_frame_index == best_hole.last_used_frame_index && hole->page_count < best_hole.page_count))
						{
							best_hole = *hole;
							best_hole_valid = true;
						}

						match_assert(THIS_FILE, 389, hole_read_index==hole_index);
						hole_read_index = (hole_read_index + 1) % k_maximum_lruv_cache_holes;
					}
				}
			}
		}
	}

	if (best_hole_valid)
	{
		c_data_iterator<lruv_cache_block> block_iterator;

		block_iterator.begin(cache->blocks);
		while (block_iterator.next())
		{
			lruv_cache_block *block = block_iterator.get_datum();

			if (block->first_page_index < best_hole.first_page_index + desired_page_count && block->first_page_index + block->page_count > best_hole.first_page_index)
			{
				match_assert(THIS_FILE, 414, !cache->locked_block_proc || !cache->locked_block_proc(block_iterator.get_index()));
				lruv_block_delete(cache, block_iterator.get_index());
			}
		}

		if (cache->blocks->actual_count == cache->blocks->maximum_count && oldest_unlocked_block_index != NONE)
		{
			if (best_hole.previous_block_index == oldest_unlocked_block_index)
			{
				best_hole.previous_block_index = lruv_cache_block_get(cache, oldest_unlocked_block_index)->previous_block_index;
			}

			match_assert(THIS_FILE, 431, lruv_cache_block_get(cache, oldest_unlocked_block_index));
			match_assert(THIS_FILE, 432, !cache->locked_block_proc || !cache->locked_block_proc(oldest_unlocked_block_index));
			lruv_block_delete(cache, oldest_unlocked_block_index);
		}

		new_block_index = datum_new(cache->blocks);

		if (new_block_index != NONE)
		{
			lruv_cache_block *block = lruv_cache_block_get(cache, new_block_index);

			if (best_hole.previous_block_index == NONE)
			{
				if (cache->first_block_index == NONE)
				{
					match_assert(THIS_FILE, 447, cache->last_block_index==NONE);
					block->previous_block_index = NONE;
					cache->last_block_index = new_block_index;
				}
				else
				{
					lruv_cache_block *next_block = lruv_cache_block_get(cache, cache->first_block_index);

					match_assert(THIS_FILE, 455, next_block->previous_block_index==NONE);
					block->previous_block_index = NONE;
					next_block->previous_block_index = new_block_index;
				}
			}
			else
			{
				lruv_cache_block *previous_block = lruv_cache_block_get(cache, best_hole.previous_block_index);

				if (previous_block->next_block_index == NONE)
				{
					block->previous_block_index = cache->last_block_index;
					cache->last_block_index = new_block_index;
				}
				else
				{
					lruv_cache_block *next_block = lruv_cache_block_get(cache, previous_block->next_block_index);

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
				lruv_cache_block *previous_block = lruv_cache_block_get(cache, best_hole.previous_block_index);

				block->next_block_index = previous_block->next_block_index;
				previous_block->next_block_index = new_block_index;
			}

			block->first_page_index = best_hole.first_page_index;
			block->page_count = desired_page_count;
			block->last_used_frame_index = cache->frame_index;
			lruv_cache_verify(cache, true);
		}
	}

	return new_block_index;
}

void lruv_block_delete(lruv_cache *cache, long block_index)
{
	lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

	lruv_cache_verify(cache, true);

	if (cache->delete_block_proc)
	{
		cache->delete_block_proc(block_index);
	}

	if (block->previous_block_index != NONE)
	{
		lruv_cache_block *previous_block = lruv_cache_block_get(cache, block->previous_block_index);

		previous_block->next_block_index = block->next_block_index;
	}
	else
	{
		match_assert(THIS_FILE, 527, cache->first_block_index==block_index);
		cache->first_block_index = block->next_block_index;
	}

	if (block->next_block_index != NONE)
	{
		lruv_cache_block *next_block = lruv_cache_block_get(cache, block->next_block_index);

		next_block->previous_block_index = block->previous_block_index;
	}
	else
	{
		match_assert(THIS_FILE, 540, cache->last_block_index==block_index);
		cache->last_block_index = block->previous_block_index;
	}

	datum_delete(cache->blocks, block_index);
	lruv_cache_verify(cache, true);
}

void lruv_block_touch(lruv_cache *cache, long block_index)
{
	lruv_cache_block *block;

	lruv_cache_verify(cache, false);
	block = lruv_cache_block_get(cache, block_index);
	block->last_used_frame_index = cache->frame_index;
}

long lruv_block_get_age(lruv_cache *cache, long block_index)
{
	lruv_cache_block *block;
	long age;

	lruv_cache_verify(cache, false);
	block = lruv_cache_block_get(cache, block_index);
	age = cache->frame_index - block->last_used_frame_index;

	return age;
}

unsigned long lruv_block_get_address(lruv_cache *cache, long block_index)
{
	lruv_cache_block *block;

	lruv_cache_verify(cache, false);
	block = lruv_cache_block_get(cache, block_index);

	return block->first_page_index << cache->page_size_bits;
}

bool lruv_block_touched(lruv_cache *cache, long block_index)
{
	lruv_cache_block *block;

	lruv_cache_verify(cache, false);
	block = lruv_cache_block_get(cache, block_index);

	return block->last_used_frame_index == cache->frame_index;
}

void lruv_cache_get_page_usage(lruv_cache *cache, unsigned char *page_usage)
{
	c_data_iterator<lruv_cache_block> iterator;

	lruv_cache_verify(cache, true);
	csmemset(page_usage, 0, cache->page_count);

	iterator.begin(cache->blocks);
	while (iterator.next())
	{
		lruv_cache_block *block = iterator.get_datum();
		unsigned char block_usage = FLAG(_lruv_cache_page_usage_allocated_bit);

		if (cache->locked_block_proc && cache->locked_block_proc(iterator.get_index()))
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
			unsigned char custom = cache->usage_block_proc(iterator.get_index());

			match_assert(THIS_FILE, 648, (custom & FLAG_RANGE(0, k_lruv_cache_page_usage_flags_built_in_count-1)) == 0);
			block_usage |= custom;
		}

		csmemset(page_usage + block->first_page_index, block_usage, block->page_count);
	}
}

void lruv_resize(lruv_cache *cache, long new_page_count)
{
	c_data_iterator<lruv_cache_block> block_iterator;

	lruv_cache_verify(cache, true);

	block_iterator.begin(cache->blocks);
	while (block_iterator.next())
	{
		lruv_cache_block *block = block_iterator.get_datum();

		if (block->first_page_index + block->page_count > new_page_count)
		{
			lruv_block_delete(cache, block_iterator.get_index());
		}
	}

	cache->page_count = new_page_count;
}

long lruv_get_page_count(lruv_cache *cache)
{
	long page_count = cache->page_count;

	return page_count;
}

bool lruv_has_locked_proc(lruv_cache const *cache)
{
	match_assert(THIS_FILE, 700, cache);

	return cache->locked_block_proc != NULL;
}

void lruv_debug_to_file(char const *path, char const *failed_allocation_name, long failed_allocation_size, lruv_cache *cache, lruv_header_proc header_proc, lruv_name_block_proc name_block_proc)
{
	FILE *stream;

	lruv_cache_verify(cache, true);

	stream = fopen(path, "w+");
	if (stream)
	{
		long block_index;
		long page_index;

		fprintf(stream, "%s\n", shell_get_version());
		fprintf(stream, "%s (v1: only blocks used this frame are locked)\n", cache->name);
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
				lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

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
					name = name_block_proc(name_buffer, block_index);
					block_index = block->next_block_index;
				}
				else
				{
					page_count = block->first_page_index - page_index;
					match_assert(THIS_FILE, 787, page_count>0);
					page_index = block->first_page_index;
				}
			}

			fprintf(stream, "%s % 5d% 5d %s\n", locked ? "L" : " ", page_count, age >= 0 && age < 9999 ? age : 9999, name ? name : "");
		}

		fprintf(stream, "\n");
		fclose(stream);
	}
}

static long lruv_cache_bytes_to_pages(lruv_cache *cache, long size_in_bytes)
{
	long page_count = size_in_bytes >> cache->page_size_bits;

	if (size_in_bytes & MASK(cache->page_size_bits))
	{
		page_count++;
	}

	return page_count;
}

static void lruv_cache_verify(lruv_cache *cache, bool verify_blocks)
{
	match_assert(THIS_FILE, 825, cache);
	match_assert(THIS_FILE, 826, cache->signature==LRUV_CACHE_SIGNATURE);
	data_verify(cache->blocks);

	if (verify_blocks)
	{
		long block_index = cache->first_block_index;

		while (block_index != NONE)
		{
			lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

			if (block->previous_block_index == NONE)
			{
				match_assert(THIS_FILE, 841, cache->first_block_index==block_index);
			}
			else
			{
				lruv_cache_block *previous_block = lruv_cache_block_get(cache, block->previous_block_index);

				match_assert(THIS_FILE, 847, previous_block->next_block_index==block_index);
				match_assert(THIS_FILE, 848, previous_block->first_page_index<block->first_page_index);
				match_assert(THIS_FILE, 849, previous_block->first_page_index+previous_block->page_count<=block->first_page_index);
			}

			if (block->next_block_index == NONE)
			{
				match_assert(THIS_FILE, 855, cache->last_block_index==block_index);
			}
			else
			{
				lruv_cache_block *next_block = lruv_cache_block_get(cache, block->next_block_index);

				match_assert(THIS_FILE, 861, next_block->previous_block_index==block_index);
				match_assert(THIS_FILE, 862, next_block->first_page_index>block->first_page_index);
				match_assert(THIS_FILE, 863, block->first_page_index+block->page_count<=next_block->first_page_index);
			}

			block_index = block->next_block_index;
		}
	}
}
