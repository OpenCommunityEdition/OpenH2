#define CSERIES_ASSERT_ACTION_LOOP
#include "memory/data.h"
#include "math/color_math.h"
#include "memory/persist.h"
#include "memory/lruv_cache.h"
#include "saved_games/game_state_allocation.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\lruv_cache.cpp"
#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))
#define match_unreachable(file, line) match_vassert(file, line, false, "unreachable")
#define LONG_MAX 0x7fffffffL
#define SHORT_BITS 16
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define FLAG_RANGE(first_bit, last_bit) ((((FLAG((last_bit) - (first_bit)) - 1) << 1) | 1) << (first_bit))
#define lruv_cache_blocks(cache) ((s_data_array *)((cache) + 1))
#define lruv_cache_block_get(cache, block_index) ((s_lruv_cache_block *)datum_get(lruv_cache_blocks(cache), block_index))

extern c_no_allocation *g_no_allocation;

enum
{
	LRUV_CACHE_SIGNATURE = 'weee',
	LRUV_CACHE_FOOTER_SIGNATURE = 'lvft',

	k_maximum_lruv_cache_holes = 256,
	k_maximum_minimum_age = 8
};

unsigned long const k_lruv_max_frame_index = LONG_MAX;
unsigned long const k_post_wrap_frame_index = 256;

/* ---------- types */

struct s_lruv_cache
{
	char name[32];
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
	char name[32];
	e_hole_algorithm hole_algorithm;
	long page_count;
	long page_size_bits;
	unsigned long frame_index;
	long first_block_index;
	long last_block_index;
	unsigned long signature;
};

static_assert(sizeof(s_lruv_cache) == 0x80, "s_lruv_cache");
static_assert(sizeof(s_lruv_cache_block) == 0x18, "s_lruv_cache_block");

static void lruv_cache_verify(s_lruv_cache *cache, bool verify_blocks);
static void lruv_reset_failed_pages(s_lruv_cache *cache);

s_lruv_cache *lruv_new(char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc, lruv_usage_block_proc usage_block_proc, char const *file, long line, c_allocation_base *allocation)
{
	long buffer_size = lruv_allocation_size(maximum_block_count);
	s_lruv_cache *cache = (s_lruv_cache *)allocation->allocate(buffer_size, file, line, "lruv_cache", NULL, name);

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

	match_assert(THIS_FILE, 168, name);
	match_assert(THIS_FILE, 169, page_size_bits>=0 && page_size_bits<SHORT_BITS);
	match_assert(THIS_FILE, 170, maximum_block_count>0);

	data_initialize((s_data_array *)(cache + 1), name, maximum_block_count, sizeof(s_lruv_cache_block), 0, g_no_allocation);
	data_make_valid(blocks);

	csmemset(cache, 0, sizeof(*cache));
	csstrnzcpy(cache->name, name, sizeof(cache->name));
	cache->delete_block_proc = delete_block_proc;
	cache->locked_block_proc = locked_block_proc;
	cache->usage_block_proc = usage_block_proc;
	cache->page_count = page_count;
	cache->page_size_bits = page_size_bits;
	cache->signature = LRUV_CACHE_SIGNATURE;
	cache->first_block_index = NONE;
	cache->last_block_index = NONE;
	cache->frame_index = 1;
	cache->hole_algorithm = _lruv_hole_algorithm_age;
	if (allocation != g_gamestate_allocation)
	{
		cache->allocation = allocation;
	}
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
	if (allocation)
	{
		allocation->deallocate(cache, source_file, source_line);
	}
}

static void lruv_wrap_frame_index(s_lruv_cache *cache)
{
	c_data_iterator<s_lruv_cache_block> iterator;

	cache->frame_index = k_post_wrap_frame_index + 1;

	iterator.begin(lruv_cache_blocks(cache));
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
			match_assert(THIS_FILE, 272, (k_post_wrap_frame_index - iterator.m_datum->last_used_frame_index) == block_age);
		}
	}
}

static void lruv_reset_failed_pages(s_lruv_cache *cache)
{
	match_assert(THIS_FILE, 282, cache);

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
	return data_persist_compact_size(lruv_cache_blocks(cache)) + sizeof(s_lruv_persist_header) + sizeof(unsigned long);
}

bool lruv_persist(s_lruv_cache const *cache, c_persist_stream *persist_stream)
{
	bool success = false;

	if (persist_stream)
	{
		s_lruv_persist_header persist_header;

		csmemcpy(persist_header.name, cache->name, sizeof(cache->name));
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

		if (!data_persist(lruv_cache_blocks(cache), persist_stream, NULL))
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

		persist_header.name[0] = 0;
		if (!persist_stream->read(&persist_header, sizeof(persist_header)))
		{
			goto done;
		}

		if (persist_header.signature != cache->signature)
		{
			goto done;
		}

		if (strcmp_debug(persist_header.name, cache->name) != 0)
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

		if (!data_restore(lruv_cache_blocks(cache), persist_stream, NULL))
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

			block_iterator.begin(lruv_cache_blocks(cache));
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

	iterator.begin(lruv_cache_blocks(cache));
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

		iterator.begin(lruv_cache_blocks(cache));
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
			in_sync &= datum_try_and_get(lruv_cache_blocks(cache), iterator.get_index()) != NULL;
		}
	}

	return in_sync;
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

inline bool should_use_this_hole_blend(s_lruv_cache const *cache, s_lruv_cache_hole const *hole, s_lruv_cache_hole const *best_hole, bool prefer_unused = false)
{
	bool use_this_hole = false;
	long hole_age = MAX(cache->frame_index - hole->last_used_frame_index, 0);
	long best_hole_age = MAX(cache->frame_index - best_hole->last_used_frame_index, 0);
	long page_count = hole->page_count;
	long best_page_count = best_hole->page_count;

	use_this_hole = hole_age * best_page_count > best_hole_age * page_count || (prefer_unused && hole->last_used_frame_index == 0);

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

long lruv_block_new(s_lruv_cache *cache, long size, long minimum_age)
{
	long desired_page_count = lruv_cache_bytes_to_pages(cache, size);
	long new_block_index = NONE;
	/* An age of k_maximum_minimum_age or more indexes one past the end of failed_page_sizes. */
	long pinned_minimum_age = PIN(minimum_age, 0, k_maximum_minimum_age);

	match_assert(THIS_FILE, 601, desired_page_count>0);
	match_assert(THIS_FILE, 602, minimum_age>=0);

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
					}
					else
					{
						last_used_frame_index = 0;
						page_count = block->first_page_index - page_index;
						locked = false;
						match_assert(THIS_FILE, 712, page_count>0);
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
								case _lruv_hole_algorithm_blend_prefer_unused:
									use_this_hole = should_use_this_hole_blend(cache, hole, &best_hole, true);
									break;
								default:
									match_unreachable(THIS_FILE, 771);
									break;
								}
							}

							if (use_this_hole)
							{
								best_hole = *hole;
								best_hole_valid = true;
							}

							match_assert(THIS_FILE, 782, hole_read_index==hole_index);
							hole_read_index = (hole_read_index + 1) % k_maximum_lruv_cache_holes;
						}
					}
				}
			}
		}

		if (best_hole_valid)
		{
			c_data_iterator<s_lruv_cache_block> block_iterator;

			block_iterator.begin(lruv_cache_blocks(cache));
			while (block_iterator.next())
			{
				s_lruv_cache_block *block = block_iterator.get_datum();

				if (block->first_page_index < best_hole.first_page_index + desired_page_count && block->first_page_index + block->page_count > best_hole.first_page_index)
				{
					match_assert(THIS_FILE, 807, !cache->locked_block_proc || !cache->locked_block_proc(block_iterator.get_index()));
					lruv_block_delete(cache, block_iterator.get_index());
				}
			}

			if (lruv_cache_blocks(cache)->actual_count == lruv_cache_blocks(cache)->maximum_count && oldest_unlocked_block_index != NONE)
			{
				if (best_hole.previous_block_index == oldest_unlocked_block_index)
				{
					best_hole.previous_block_index = lruv_cache_block_get(cache, oldest_unlocked_block_index)->previous_block_index;
				}

				match_assert(THIS_FILE, 824, lruv_cache_block_get(cache, oldest_unlocked_block_index));
				match_assert(THIS_FILE, 825, !cache->locked_block_proc || !cache->locked_block_proc(oldest_unlocked_block_index));
				lruv_block_delete(cache, oldest_unlocked_block_index);
			}

			new_block_index = datum_new(lruv_cache_blocks(cache));

			if (new_block_index != NONE)
			{
				s_lruv_cache_block *block = lruv_cache_block_get(cache, new_block_index);

				if (best_hole.previous_block_index == NONE)
				{
					if (cache->first_block_index == NONE)
					{
						match_assert(THIS_FILE, 840, cache->last_block_index==NONE);
						block->previous_block_index = NONE;
						cache->last_block_index = new_block_index;
					}
					else
					{
						s_lruv_cache_block *next_block = lruv_cache_block_get(cache, cache->first_block_index);

						match_assert(THIS_FILE, 848, next_block->previous_block_index==NONE);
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
		match_assert(THIS_FILE, 930, cache->first_block_index==block_index);
		cache->first_block_index = block->next_block_index;
	}

	if (block->next_block_index != NONE)
	{
		s_lruv_cache_block *next_block = lruv_cache_block_get(cache, block->next_block_index);

		next_block->previous_block_index = block->previous_block_index;
	}
	else
	{
		match_assert(THIS_FILE, 943, cache->last_block_index==block_index);
		cache->last_block_index = block->previous_block_index;
	}

	datum_delete(lruv_cache_blocks(cache), block_index);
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

	block_iterator.begin(lruv_cache_blocks(cache));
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

			match_assert(THIS_FILE, 1074, (custom & FLAG_RANGE(0, k_lruv_cache_page_usage_flags_built_in_count-1)) == 0);
			block_usage |= custom;
		}

		csmemset(page_usage + block->first_page_index, block_usage, block->page_count);
	}
}

void lruv_resize(s_lruv_cache *cache, long new_page_count)
{
	c_data_iterator<s_lruv_cache_block> block_iterator;

	lruv_cache_verify(cache, true);

	block_iterator.begin(lruv_cache_blocks(cache));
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
	match_assert(THIS_FILE, 1126, cache);

	return cache->locked_block_proc != NULL;
}

long lruv_get_locked_pages(s_lruv_cache *cache, long minimum_age)
{
	long locked_pages = 0;
	c_data_iterator<s_lruv_cache_block> iterator;

	iterator.begin(lruv_cache_blocks(cache));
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

static void lruv_cache_verify(s_lruv_cache *cache, bool verify_blocks)
{
	match_assert(THIS_FILE, 1282, cache);
	match_assert(THIS_FILE, 1283, cache->signature==LRUV_CACHE_SIGNATURE);
	data_verify(lruv_cache_blocks(cache));

	if (verify_blocks)
	{
		long block_index = cache->first_block_index;

		while (block_index != NONE)
		{
			s_lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

			if (block->previous_block_index == NONE)
			{
				match_assert(THIS_FILE, 1298, cache->first_block_index==block_index);
			}
			else
			{
				s_lruv_cache_block *previous_block = lruv_cache_block_get(cache, block->previous_block_index);

				match_assert(THIS_FILE, 1304, previous_block->next_block_index==block_index);
				match_assert(THIS_FILE, 1305, previous_block->first_page_index<block->first_page_index);
				match_assert(THIS_FILE, 1306, previous_block->first_page_index+previous_block->page_count<=block->first_page_index);
			}

			if (block->next_block_index == NONE)
			{
				match_assert(THIS_FILE, 1312, cache->last_block_index==block_index);
			}
			else
			{
				s_lruv_cache_block *next_block = lruv_cache_block_get(cache, block->next_block_index);

				match_assert(THIS_FILE, 1318, next_block->previous_block_index==block_index);
				match_assert(THIS_FILE, 1319, next_block->first_page_index>block->first_page_index);
				match_assert(THIS_FILE, 1320, block->first_page_index+block->page_count<=next_block->first_page_index);
			}

			block_index = block->next_block_index;
		}
	}
}

bool sort_render_page_list_compare(long inA, long inB, void const *compare_data)
{
	s_lruv_cache *cache = (s_lruv_cache *)compare_data;
	s_lruv_cache_block *block_a = lruv_cache_block_get(cache, inA);
	s_lruv_cache_block *block_b = lruv_cache_block_get(cache, inB);
	long age_a = lruv_block_get_age(cache, inA);
	long age_b = lruv_block_get_age(cache, inB);
	bool a_is_old = age_a > 9;
	bool b_is_old = age_b > 9;
	bool result;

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

typedef _iobuf FILE;
extern "C" __declspec(dllimport) int fopen_s(FILE **stream, char const *path, char const *mode);
extern "C" __declspec(dllimport) int fclose(FILE *stream);
extern "C" int fprintf(FILE *stream, char const *format, ...);
char const *shell_get_version(void);

void lruv_debug_to_file(char const *path, char const *failed_allocation_name, long failed_allocation_size, s_lruv_cache *cache, lruv_header_proc header_proc, lruv_name_block_proc name_block_proc)
{
	FILE *stream;

	lruv_cache_verify(cache, true);

	if (fopen_s(&stream, path, "w+") == 0)
	{
		long block_index;
		long page_index;

		fprintf(stream, "%s\n", shell_get_version());
		fprintf(stream, "%s (v1: only blocks used this frame are locked)\n", cache->name);
		header_proc(stream);
		fprintf(stream, "\n#%d pages, each #%d bytes\n#%d blocks at frame index #%d\nfailed allocation of \"%s\" was #%d bytes (#%d pages)\n\n",
			cache->page_count,
			FLAG(cache->page_size_bits),
			lruv_cache_blocks(cache)->actual_count,
			cache->frame_index,
			failed_allocation_name,
			failed_allocation_size,
			lruv_cache_bytes_to_pages(cache, failed_allocation_size));

		block_index = cache->first_block_index;
		page_index = 0;
		while (page_index < cache->page_count)
		{
			char name_buffer[1024];
			unsigned long age = 0;
			char const *name = NULL;
			bool locked = false;
			long page_count;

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
					match_assert(THIS_FILE, 1212, page_count>0);
					page_index = block->first_page_index;
				}
			}

			fprintf(stream, "%s % 5d% 5d %s\n", locked ? "L" : " ", page_count, age >= 0 && age < 9999 ? age : 9999, name ? name : "");
		}

		fprintf(stream, "\n");
		fclose(stream);
	}
}

/* The fields read here are at the start of render_parameters. */
struct render_camera
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	bool mirrored;
	real vertical_field_of_view;
	real field_of_view_scale;
	rectangle2d viewport_bounds;
	rectangle2d window_bounds;
};

struct render_parameters
{
	render_camera camera;
};

enum e_font_id
{
	_terminal_font = 0
};

enum e_text_style
{
	_text_style_plain = NONE
};

enum e_text_justification
{
	_text_justification_left = 0
};

extern render_parameters render;
extern real_argb_color const *global_real_argb_white;
extern real_argb_color const *global_real_argb_black;
void draw_string_reset_state(void);
void draw_string_set_tab_stops(short const *tab_stops, short count);
void draw_string_set_color(real_argb_color const *color);
void draw_string_set_font(e_font_id font);
void draw_string_set_draw_mode(e_font_id font, e_text_style style, e_text_justification justification, unsigned long flags, real_argb_color const *color, real_argb_color const *shadow_color, bool truncate_text = false);
long font_get_line_height(e_font_id font);
void rasterizer_get_frame_bounds(rectangle2d *bounds);
void rasterizer_draw_string(rectangle2d const *bounds, rectangle2d const *clip_bounds, point2d *cursor, short height_adjust, char const *string);
void rasterizer_debug_begin(bool depth_test);
void rasterizer_debug_end(void);
void rasterizer_debug_begin_screenspace(void);
void rasterizer_debug_end_screenspace(void);
void rasterizer_debug_line_screenspace(point2d const *point0, point2d const *point1, real_argb_color const *color0, real_argb_color const *color1);
void qsort_4byte(void *base, unsigned int count, bool (*compare)(long, long, void const *), void const *compare_data);

void lruv_render_page_usage(s_lruv_cache *cache, char const *header, lruv_page_usage_color_proc callback, long row_count, long y_start)
{
	long const k_max_page_count = 32768;
	long page_count = MIN(lruv_get_page_count(cache), k_max_page_count);
	unsigned char page_info[k_max_page_count];
	long const row_width = render.camera.window_bounds.x1 - render.camera.window_bounds.x0;

	if (header)
	{
		e_font_id font = _terminal_font;
		rectangle2d bounds;
		long line_height = font_get_line_height(font);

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

	match_assert(THIS_FILE, 1368, page_count <= k_max_page_count);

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
				real_argb_color color_argb;
				long x = render.camera.window_bounds.x0 + page_index % row_width;
				long y = render.camera.window_bounds.y0 + y_start + 10 * (page_index / row_width * row_count + row);
				point2d line_point[2];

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

static void sort_render_page_list(s_lruv_cache *cache, long *list, long count)
{
	qsort_4byte(list, count, sort_render_page_list_compare, cache);
}

void lruv_render_page_list(s_lruv_cache *cache, char const *header, lruv_page_list_get_string_proc callback)
{
	long const k_lruv_render_page_list_count = 50;
	long block_list[250];
	long block_count = 0;
	c_data_iterator<s_lruv_cache_block> iterator;

	iterator.begin(lruv_cache_blocks(cache));
	while (iterator.next())
	{
		if (block_count >= NUMBEROF(block_list))
		{
			sort_render_page_list(cache, block_list, block_count);
			block_count = k_lruv_render_page_list_count;
		}

		match_assert(THIS_FILE, 1470, block_count < NUMBEROF(block_list));
		block_list[block_count] = iterator.get_index();
		block_count++;
	}

	sort_render_page_list(cache, block_list, block_count);
	block_count = MIN(block_count, k_lruv_render_page_list_count);

	draw_string_reset_state();

	{
		rectangle2d frame_bounds;
		short tab_stops[3];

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
		s_lruv_cache_block *cache_block = lruv_cache_block_get(cache, block_index);
		long age = lruv_block_get_age(cache, block_index);
		char age_string[2];
		char render_string[1024];
		char custom_string[1024];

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
			bounds.x1 = 32767;
			bounds.y0 = 10 * i + 35;
			bounds.y1 = 32767;
			draw_string_set_color(global_real_argb_white);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, render_string);
		}
	}

	draw_string_reset_state();
}

void lruv_cache_get_block_counts(s_lruv_cache *cache, long *used, long *maximum)
{
	*used = lruv_cache_blocks(cache)->actual_count;
	*maximum = lruv_cache_blocks(cache)->maximum_count;
}
