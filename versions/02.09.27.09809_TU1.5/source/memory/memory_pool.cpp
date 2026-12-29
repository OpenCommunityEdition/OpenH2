/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "data_mining/data_mining.h"
#include "memory/memory_pool.h"
#include "memory/static_arrays.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\memory\\memory_pool.cpp"

enum
{
	k_block_header_signature = 'head',
	k_pool_signature = 'pool',

	k_memory_pool_block_alignment = 16,

	k_uninitialized_pool_fill = 0xFE,
	k_allocated_block_fill = 0xCD,
	k_freed_block_fill = 0xDD
};

/* ---------- macros */

#ifndef DEBUG
#define memory_pool_verify(pool) ((void)0)
#endif

/* ---------- types */

struct s_memory_pool_block_header
{
	unsigned long header_signature;
	char const *file;
	long line;
	long timestamp;
};

struct s_memory_pool_block
{
	long size;
	void **reference;
	s_memory_pool_block *next_block;
	s_memory_pool_block *previous_block;
};

struct s_memory_pool
{
	unsigned long signature;
	c_static_string<32> name;
	c_allocation_base *allocation;
	void *base_address;
	long size;
	long free_size;
	s_memory_pool_block *first_block;
	s_memory_pool_block *last_block;
	bool doesnt_track_references;
	bool can_allocate_from_anywhere_in_the_pool;
	bool verification_disabled;
	bool debug;
};

/* ---------- prototypes */

static long memory_pool_compute_fixed_size(long fixed_memory_size);
static long memory_pool_block_compute_actual_size(s_memory_pool *pool, long size);
static s_memory_pool_block *memory_pool_block_new(s_memory_pool *pool, long actual_size, char const *file, long line);
static s_memory_pool_block *memory_pool_block_new_from_end_of_pool(s_memory_pool *pool, long size, char const *file, long line);
static s_memory_pool_block *memory_pool_block_initialize(s_memory_pool *pool, void *base_address, long size, char const *file, long line, s_memory_pool_block *next_block, s_memory_pool_block *previous_block);
static s_memory_pool_block *memory_pool_block_new_from_front_of_pool(s_memory_pool *pool, long size, char const *file, long line);
static s_memory_pool_block *memory_pool_block_new_from_in_between_blocks(s_memory_pool *pool, long size, char const *file, long line);
#ifdef DEBUG
static void memory_pool_verify(s_memory_pool *pool);
#endif
static bool memory_pool_block_valid(s_memory_pool *pool, s_memory_pool_block *block);
static s_memory_pool_block *memory_pool_block_get(s_memory_pool *pool, void **reference);
static s_memory_pool_block_header *memory_pool_block_get_header(s_memory_pool *pool, s_memory_pool_block *block);
static s_memory_pool_block *memory_pool_base_get_block(s_memory_pool *pool, void *base);
static void *memory_pool_block_get_base(s_memory_pool *pool, s_memory_pool_block *block);
static void *memory_pool_block_get_end_of_block(s_memory_pool *pool, s_memory_pool_block *block);
static unsigned int memory_pool_block_sizeof(s_memory_pool *pool);

/* ---------- code */

s_memory_pool *memory_pool_new(char const *name, long size, c_allocation_base *allocation)
{
	s_memory_pool *pool;

	if (allocation == NULL)
	{
		allocation = g_normal_allocation;
	}

	pool = (s_memory_pool *)allocation->ALLOCATE(memory_pool_allocation_size(size), THIS_FILE, 116, "memory_pool", name, NULL);
	if (pool)
	{
		memory_pool_initialize(pool, name, size, allocation);
	}

	return pool;
}

void memory_pool_dispose(s_memory_pool *pool)
{
	c_allocation_base *allocation;

	memory_pool_verify(pool);

	allocation = pool->allocation;
	csmemset(pool, 0, sizeof(*pool));
	allocation->DEALLOCATE(pool, THIS_FILE, 140);
}

s_memory_pool *fixed_memory_pool_new(char const *name, void *scratch_buffer, long scratch_size)
{
	s_memory_pool *pool = NULL;
	long size = memory_pool_compute_fixed_size(scratch_size);

	match_assert(THIS_FILE, 154, size>=0);

	if (memory_pool_compute_fixed_size(scratch_size) >= 0)
	{
		pool = (s_memory_pool *)scratch_buffer;
		memory_pool_initialize(pool, name, size, NULL);
	}

	return pool;
}

void fixed_memory_pool_free(s_memory_pool *pool)
{
	memory_pool_verify(pool);

	match_assert(THIS_FILE, 169, memory_pool_get_number_of_blocks(pool)==0);
	match_assert(THIS_FILE, 170, pool->free_size==pool->size);
}

void memory_pool_toggle_reference_tracking(s_memory_pool *pool, bool track_references)
{
	match_assert(THIS_FILE, 179, pool!=NULL);
	match_assert(THIS_FILE, 180, pool->first_block==NULL);

	pool->doesnt_track_references = !track_references;
}

void memory_pool_toggle_allocation_from_anywhere_in_pool(s_memory_pool *pool, bool can_allocate_from_anywhere)
{
	match_assert(THIS_FILE, 191, pool!=NULL);

	pool->can_allocate_from_anywhere_in_the_pool = can_allocate_from_anywhere;
}

void memory_pool_toggle_verification(s_memory_pool *pool, bool use_verification)
{
	match_assert(THIS_FILE, 202, pool!=NULL);

	pool->verification_disabled = !use_verification;
}

long memory_pool_allocation_size(long size)
{
	return size + sizeof(s_memory_pool) + k_memory_pool_block_alignment;
}

static long memory_pool_compute_fixed_size(long fixed_memory_size)
{
	return fixed_memory_size - memory_pool_allocation_size(0);
}

void memory_pool_initialize(s_memory_pool *pool, char const *name, long size, c_allocation_base *allocation)
{
	csmemset(pool, 0, sizeof(*pool));

	pool->signature = k_pool_signature;
	pool->name.set(name);
	pool->allocation = allocation;
	pool->base_address = (void *)(((unsigned long)&pool[1] + (k_memory_pool_block_alignment - 1)) & ~(k_memory_pool_block_alignment - 1));
	pool->size = size;
	pool->free_size = size;
	pool->first_block = NULL;
	pool->last_block = NULL;
	pool->doesnt_track_references = false;
	pool->can_allocate_from_anywhere_in_the_pool = false;
#if defined(DEBUG) || defined(OPENH2_NATIVE)
	/* port: TU includes the extra header in block addresses, sizes and pool capacity. */
	pool->debug = true;

	csmemset(pool->base_address, k_uninitialized_pool_fill, pool->size);
#else
	pool->debug = false;
#endif
}

void memory_pool_clear(s_memory_pool *pool)
{
	memory_pool_verify(pool);

	pool->first_block = NULL;
	pool->last_block = NULL;
	pool->free_size = pool->size;
}

bool memory_pool_block_allocate(s_memory_pool *pool, void **reference, long size, char const *file, long line)
{
	long actual_size = memory_pool_block_compute_actual_size(pool, size);
	s_memory_pool_block *new_block;
	bool success;

	match_assert(THIS_FILE, 283, pool!=NULL);
	match_assert(THIS_FILE, 284, reference!=NULL);
	match_assert(THIS_FILE, 285, size>0);

	memory_pool_verify(pool);

	new_block = memory_pool_block_new(pool, actual_size, file, line);
	if (new_block)
	{
		match_assert(THIS_FILE, 296, memory_pool_block_valid(pool, new_block));

		new_block->reference = pool->doesnt_track_references ? NULL : reference;

		pool->free_size -= new_block->size;
		match_assert(THIS_FILE, 303, pool->free_size>=0);

		*reference = &new_block[1];
		success = true;
	}
	else
	{
		success = false;
	}

	memory_pool_verify(pool);

	return success;
}

bool memory_pool_block_reallocate(s_memory_pool *pool, void **reference, long new_size, char const *file, long line)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, reference);
	long actual_new_size = memory_pool_block_compute_actual_size(pool, new_size);
	bool success = false;

	memory_pool_verify(pool);

	match_assert(THIS_FILE, 332, new_size>=0);
	match_assert(THIS_FILE, 333, memory_pool_block_valid(pool, block));

	if (!success)
	{
		byte *maximum_address = block->next_block ? (byte *)block->next_block : (byte *)pool->base_address + pool->size;

		if ((byte *)block + actual_new_size <= maximum_address)
		{
			s_memory_pool_block_header *header;

			pool->free_size += block->size - actual_new_size;
			match_assert(THIS_FILE, 344, pool->free_size>=0 && pool->free_size<=pool->size);
			block->size = actual_new_size;

			header = memory_pool_block_get_header(pool, block);
			if (header)
			{
				header->file = file;
				header->line = line;
				header->timestamp = system_milliseconds();
			}

			match_assert(THIS_FILE, 358, memory_pool_block_valid(pool, block));

			success = true;
		}
	}

	if (!success)
	{
		void *new_buffer;

		if (memory_pool_block_allocate(pool, &new_buffer, new_size, file, line))
		{
			s_memory_pool_block *new_block;

			match_assert(THIS_FILE, 372, actual_new_size>block->size);

			csmemcpy(new_buffer, *reference, block->size - memory_pool_block_sizeof(pool));
			memory_pool_block_free(pool, reference);

			new_block = memory_pool_block_get(pool, &new_buffer);
			new_block->reference = pool->doesnt_track_references ? NULL : reference;
			*reference = new_buffer;

			match_assert(THIS_FILE, 384, memory_pool_block_valid(pool, new_block));

			success = true;
		}
	}

	memory_pool_verify(pool);

	return success;
}

void memory_pool_block_free(s_memory_pool *pool, void **reference)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, reference);

	memory_pool_verify(pool);

	match_assert(THIS_FILE, 401, memory_pool_block_valid(pool, block));

	pool->free_size += block->size;
	match_assert(THIS_FILE, 405, pool->free_size<=pool->size);

	if (block->previous_block)
	{
		block->previous_block->next_block = block->next_block;
	}
	else
	{
		pool->first_block = block->next_block;
	}

	if (block->next_block)
	{
		block->next_block->previous_block = block->previous_block;
	}
	else
	{
		pool->last_block = block->previous_block;
	}

#if defined(DEBUG) || defined(OPENH2_NATIVE)
	/* port: preserve TU's freed block contents across native builds. */
	csmemset(memory_pool_block_get_base(pool, block), k_freed_block_fill, block->size);
#endif

	memory_pool_verify(pool);
}

bool memory_pool_block_verify(s_memory_pool *pool, void const **reference)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, (void **)reference);

	return memory_pool_block_valid(pool, block);
}

long memory_pool_get_block_size(s_memory_pool *pool, void **reference)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, reference);
	long header_size = memory_pool_block_sizeof(pool);
	long usable_size = block->size - header_size;

	match_assert(THIS_FILE, 456, usable_size >= 0);

	memory_pool_verify(pool);

	match_assert(THIS_FILE, 460, memory_pool_block_valid(pool, block));

	return block->size;
}

void memory_pool_compact(s_memory_pool *pool)
{
	memory_pool_verify(pool);

	if (pool->doesnt_track_references)
	{
		match_warn(THIS_FILE, 472, "can't compact memory pool b/c it doesn't track references");
	}
	else if (pool->first_block)
	{
		s_memory_pool_block *block = pool->first_block;
		s_memory_pool_block *previous_block = NULL;
		void *end_of_previous_block = pool->base_address;

		while (block)
		{
			void *base = memory_pool_block_get_base(pool, block);

			match_assert(THIS_FILE, 485, memory_pool_block_valid(pool, block));

			if (base > end_of_previous_block)
			{
				csmemmove(end_of_previous_block, base, block->size);

				base = end_of_previous_block;
				block = memory_pool_base_get_block(pool, base);

				if (pool->doesnt_track_references)
				{
					block->reference = NULL;
				}
				else
				{
					*block->reference = &block[1];
				}
			}

			block->previous_block = previous_block;

			if (previous_block)
			{
				previous_block->next_block = block;
			}
			else
			{
				pool->first_block = block;
			}

			match_assert(THIS_FILE, 521, memory_pool_block_valid(pool, block));

			end_of_previous_block = (byte *)base + block->size;
			previous_block = block;
			block = block->next_block;
		}

		previous_block->next_block = NULL;
		pool->last_block = previous_block;
	}

	memory_pool_verify(pool);
}

void memory_pool_check_validity(s_memory_pool *pool)
{
	memory_pool_verify(pool);
}

long memory_pool_get_free_size(s_memory_pool *pool)
{
	return pool->free_size;
}

long memory_pool_get_used_size(s_memory_pool *pool)
{
	return pool->last_block == NULL ? 0 : (byte *)pool->last_block + pool->last_block->size - (byte *)pool->base_address;
}

long memory_pool_get_number_of_blocks(s_memory_pool *pool)
{
	long count = 0;

	for (s_memory_pool_block *block = pool->first_block; block; block = block->next_block)
	{
		count++;
	}

	return count;
}

long memory_pool_get_contiguous_free_size(s_memory_pool *pool)
{
	return pool->size - memory_pool_get_used_size(pool);
}

void memory_pool_dump_to_file(s_memory_pool *pool, char const *dump_prefix)
{
#ifdef DEBUG
	char filename[256];
	FILE *dump_file;

	if (!pool->debug)
	{
		error(_error_silent, "memory pool %s was not a debug pool, cannot dump to file", pool->name.get_string());
		return;
	}

	match_assert(THIS_FILE, 588, pool);
	match_assert(THIS_FILE, 589, dump_prefix);

	csnzprintf(filename, sizeof(filename), "d:\\%s_memory_dump.txt", dump_prefix);

	dump_file = fopen(filename, "w");
	if (dump_file)
	{
		s_memory_pool_block *previous_block = NULL;
		long block_count = 0;
		long total_size = 0;
		long average;
		long min_size = LONG_MAX;
		long max_size = 0;

		fprintf(dump_file, "MEMORY POOL DUMP FOR '%s'\n", dump_prefix);
		fprintf(dump_file, "=========================\n");
		fprintf(dump_file, "\n\n");
		fprintf(dump_file, "pool '%s' size %d free %d\n", pool->name.get_string(), pool->size, pool->free_size);
		fprintf(dump_file, "\n");

		/* list the blocks from the oldest to the newest */
		while (true)
		{
			s_memory_pool_block *oldest_block = NULL;

			for (s_memory_pool_block *block = pool->first_block; block; block = block->next_block)
			{
				s_memory_pool_block_header *header = memory_pool_block_get_header(pool, block);
				s_memory_pool_block_header *previous_header = memory_pool_block_get_header(pool, previous_block);

				if (!previous_block || header->timestamp > previous_header->timestamp || (header->timestamp == previous_header->timestamp && block > previous_block))
				{
					if (!oldest_block || header->timestamp < memory_pool_block_get_header(pool, oldest_block)->timestamp)
					{
						oldest_block = block;
					}
				}
			}

			if (oldest_block)
			{
				long size = oldest_block->size - memory_pool_block_sizeof(pool);
				char const *file_name = "NULL";
				s_memory_pool_block_header *header = memory_pool_block_get_header(pool, oldest_block);

				if (header->file)
				{
					char const *separator = strrchr(header->file, '\\');

					file_name = separator ? separator + 1 : header->file;
				}

				fprintf(dump_file, "block@0x%08x size: %7d time: %10d from: %s(%d)\n", &oldest_block[1], size, header->timestamp, file_name, header->line);

				block_count++;
				total_size += size;
				min_size = MIN(min_size, size);
				max_size = MAX(max_size, size);

				previous_block = oldest_block;
			}
			else
			{
				break;
			}
		}

		{
			long test_block_count = 0;
			s_memory_pool_block *block;

			for (block = pool->first_block; block; block = block->next_block)
			{
				test_block_count++;
			}

			match_assert(THIS_FILE, 675, block_count==test_block_count);
		}

		average = block_count == 0 ? 0 : total_size / block_count;

		fprintf(dump_file, "\n");
		fprintf(dump_file, "%d blocks %d bytes (min/avg/max %d/%d/%d)\n", block_count, total_size, min_size, average, max_size);
		fclose(dump_file);

		if (data_mine_tracking_event(_event_file_upload))
		{
			data_mine_upload_file(dump_prefix, filename);
		}
	}
	else
	{
		error(_error_silent, "memory_pool_dump_to_file: couldn't open %s", filename);
	}
#endif
}

static long memory_pool_block_compute_actual_size(s_memory_pool *pool, long size)
{
	size += memory_pool_block_sizeof(pool);

	if (size & (k_memory_pool_block_alignment - 1))
	{
		size = (size | (k_memory_pool_block_alignment - 1)) + 1;
	}

	return size;
}

static s_memory_pool_block *memory_pool_block_new(s_memory_pool *pool, long actual_size, char const *file, long line)
{
	s_memory_pool_block *available_block;

	if (pool->can_allocate_from_anywhere_in_the_pool)
	{
		available_block = memory_pool_block_new_from_in_between_blocks(pool, actual_size, file, line);

		if (available_block == NULL)
		{
			available_block = memory_pool_block_new_from_front_of_pool(pool, actual_size, file, line);

			if (available_block == NULL)
			{
				available_block = memory_pool_block_new_from_end_of_pool(pool, actual_size, file, line);
			}
		}
	}
	else
	{
		available_block = memory_pool_block_new_from_end_of_pool(pool, actual_size, file, line);
	}

	return available_block;
}

static s_memory_pool_block *memory_pool_block_new_from_end_of_pool(s_memory_pool *pool, long size, char const *file, long line)
{
	s_memory_pool_block *available_block = NULL;
	void *end_of_last_block;

	if (pool->last_block == NULL)
	{
		end_of_last_block = pool->base_address;
	}
	else
	{
		end_of_last_block = memory_pool_block_get_end_of_block(pool, pool->last_block);
	}

	if ((byte *)end_of_last_block + size <= (byte *)pool->base_address + pool->size)
	{
		available_block = memory_pool_block_initialize(pool, end_of_last_block, size, file, line, NULL, pool->last_block);
	}

	return available_block;
}

static s_memory_pool_block *memory_pool_block_initialize(s_memory_pool *pool, void *base_address, long size, char const *file, long line, s_memory_pool_block *next_block, s_memory_pool_block *previous_block)
{
	s_memory_pool_block *new_block = memory_pool_base_get_block(pool, base_address);
	s_memory_pool_block_header *header = memory_pool_block_get_header(pool, new_block);

	if (header)
	{
		header->header_signature = k_block_header_signature;
		header->file = file;
		header->line = line;
		header->timestamp = system_milliseconds();
	}

	new_block->size = size;
	new_block->next_block = next_block;
	new_block->previous_block = previous_block;

	if (previous_block == NULL)
	{
		match_assert(THIS_FILE, 745, pool->first_block==next_block);
		pool->first_block = new_block;
	}
	else
	{
		previous_block->next_block = new_block;
	}

	if (next_block == NULL)
	{
		match_assert(THIS_FILE, 756, pool->last_block==previous_block);
		pool->last_block = new_block;
	}
	else
	{
		next_block->previous_block = new_block;
	}

#if defined(DEBUG) || defined(OPENH2_NATIVE)
	/* port: new native blocks must start with the same bytes as TU. */
	csmemset(&new_block[1], k_allocated_block_fill, new_block->size - memory_pool_block_sizeof(pool));
#endif

	match_assert(THIS_FILE, 769, memory_pool_block_valid(pool, new_block));

	return new_block;
}

static s_memory_pool_block *memory_pool_block_new_from_front_of_pool(s_memory_pool *pool, long size, char const *file, long line)
{
	s_memory_pool_block *available_block = NULL;
	void *start_of_first_block;

	if (pool->first_block == NULL)
	{
		start_of_first_block = (byte *)pool->base_address + pool->size;
	}
	else
	{
		start_of_first_block = memory_pool_block_get_base(pool, pool->first_block);
	}

	if ((byte *)pool->base_address + size <= start_of_first_block)
	{
		available_block = memory_pool_block_initialize(pool, pool->base_address, size, file, line, pool->first_block, NULL);
	}

	return available_block;
}

static s_memory_pool_block *memory_pool_block_new_from_in_between_blocks(s_memory_pool *pool, long size, char const *file, long line)
{
	s_memory_pool_block *available_block = NULL;
	s_memory_pool_block *block = pool->first_block;

	while (block)
	{
		s_memory_pool_block *next_block = block->next_block;

		if (next_block)
		{
			void *start_of_next_block = memory_pool_block_get_base(pool, next_block);
			void *end_of_this_block = memory_pool_block_get_end_of_block(pool, block);

			if ((byte *)end_of_this_block + size <= start_of_next_block)
			{
				available_block = memory_pool_block_initialize(pool, end_of_this_block, size, file, line, next_block, block);
				break;
			}
		}

		block = next_block;
	}

	return available_block;
}

#ifdef DEBUG
static void memory_pool_verify(s_memory_pool *pool)
{
	s_memory_pool_block *block;
	s_memory_pool_block *previous_block;

	match_assert(THIS_FILE, 896, pool!=NULL);
	match_assert(THIS_FILE, 897, pool->signature==k_pool_signature);
	match_assert(THIS_FILE, 898, pool->size>0);

	if (pool->verification_disabled)
	{
		return;
	}

	for (block = pool->first_block, previous_block = NULL; block; previous_block = block, block = block->next_block)
	{
		match_assert(THIS_FILE, 914, memory_pool_block_valid(pool, block));
		match_assert(THIS_FILE, 915, block->previous_block==previous_block);
		match_assert(THIS_FILE, 916, block->next_block || pool->last_block==block);
	}
}

#endif

static bool memory_pool_block_valid(s_memory_pool *pool, s_memory_pool_block *block)
{
	s_memory_pool_block_header *header = memory_pool_block_get_header(pool, block);
	bool valid;

	if (block == NULL)
	{
		valid = false;
	}
	else if (header && header->header_signature != k_block_header_signature)
	{
		valid = false;
	}
	else if (block->size <= 0)
	{
		valid = false;
	}
	else if (block < pool->base_address)
	{
		valid = false;
	}
	else if (memory_pool_block_get_end_of_block(pool, block) > (byte *)pool->base_address + pool->size)
	{
		valid = false;
	}
	else
	{
		valid = true;
	}

	return valid;
}

static s_memory_pool_block *memory_pool_block_get(s_memory_pool *pool, void **reference)
{
	long offset;
	s_memory_pool_block *block;

	match_assert(THIS_FILE, 969, reference && (*reference));

	memory_pool_verify(pool);

	offset = sizeof(s_memory_pool_block);
	block = (s_memory_pool_block *)((byte *)*reference - offset);

	if (!pool->doesnt_track_references)
	{
		match_vassert(THIS_FILE, 982, block->reference==reference, csnzprintf(temporary, sizeof(temporary), "expected reference %08x but got %08x", block->reference, reference));
	}

	match_assert(THIS_FILE, 984, memory_pool_block_valid(pool, block));

#ifdef DEBUG
	{
		s_memory_pool_block *other_block;

		for (other_block = pool->first_block; other_block && block != other_block; other_block = other_block->next_block)
		{
		}

		match_assert(THIS_FILE, 993, other_block);
	}
#endif

	return block;
}

static s_memory_pool_block_header *memory_pool_block_get_header(s_memory_pool *pool, s_memory_pool_block *block)
{
	s_memory_pool_block_header *result = NULL;

	if (pool->debug)
	{
		long offset = sizeof(s_memory_pool_block_header);

		result = (s_memory_pool_block_header *)offset_pointer(block, -offset);
	}

	return result;
}

static s_memory_pool_block *memory_pool_base_get_block(s_memory_pool *pool, void *base)
{
	s_memory_pool_block *result = (s_memory_pool_block *)base;

	if (pool->debug)
	{
		result = (s_memory_pool_block *)offset_pointer(result, sizeof(s_memory_pool_block_header));
	}

	return result;
}

static void *memory_pool_block_get_base(s_memory_pool *pool, s_memory_pool_block *block)
{
	void *result = block;

	if (pool->debug)
	{
		long offset = sizeof(s_memory_pool_block_header);

		result = offset_pointer(result, -offset);
	}

	return result;
}

static void *memory_pool_block_get_end_of_block(s_memory_pool *pool, s_memory_pool_block *block)
{
	void *base = memory_pool_block_get_base(pool, block);
	void *end_of_block = offset_pointer(base, block->size);

	return end_of_block;
}

static unsigned int memory_pool_block_sizeof(s_memory_pool *pool)
{
	unsigned int result = sizeof(s_memory_pool_block);

	if (pool->debug)
	{
		result += sizeof(s_memory_pool_block_header);
	}

	return result;
}
