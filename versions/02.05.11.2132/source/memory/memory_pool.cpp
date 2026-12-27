/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/memory_pool.h"
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\memory_pool.cpp"

enum
{
	k_block_header_signature = 'head',
	k_block_trailer_signature = 'tail',
	k_pool_signature = 'pool',

	k_memory_pool_block_alignment = 4
};

/* ---------- macros */

#ifndef DEBUG
#define memory_pool_verify(pool) ((void)0)
#endif

/* ---------- types */

struct s_memory_pool_block
{
	unsigned long header_signature;
	long size;
	void **reference;
	s_memory_pool_block *next_block;
	s_memory_pool_block *previous_block;
	unsigned long trailer_signature;
};

struct memory_pool
{
	unsigned long signature;
	char name[32];
	void *base_address;
	long size;
	long free_size;
	s_memory_pool_block *first_block;
	s_memory_pool_block *last_block;
	bool doesnt_track_references;
};

/* ---------- prototypes */

static long memory_pool_block_compute_actual_size(long size);
static s_memory_pool_block *memory_pool_block_new(memory_pool *pool, long actual_size);
static s_memory_pool_block *memory_pool_block_new_from_end_of_pool(memory_pool *pool, long size);
static s_memory_pool_block *memory_pool_block_new_from_front_of_pool(memory_pool *pool, long size);
static s_memory_pool_block *memory_pool_block_new_from_in_between_blocks(memory_pool *pool, long size);
#ifdef DEBUG
static void memory_pool_verify(memory_pool *pool);
#endif
static bool memory_pool_block_valid(memory_pool *pool, s_memory_pool_block *block);
static s_memory_pool_block *memory_pool_block_get(memory_pool *pool, void **reference);

/* ---------- code */

memory_pool *memory_pool_new(char const *name, long size)
{
	memory_pool *pool = (memory_pool *)debug_malloc(memory_pool_allocation_size(size), 0, THIS_FILE, 80, "memory_pool", name, NULL);

	if (pool)
	{
		memory_pool_initialize(pool, name, size);
	}

	return pool;
}

void memory_pool_dispose(memory_pool *pool)
{
	memory_pool_verify(pool);
	csmemset(pool, 0, sizeof(*pool));
	debug_free(pool, THIS_FILE, 95);
}

void memory_pool_toggle_reference_tracking(memory_pool *pool, bool track_references)
{
	match_assert(THIS_FILE, 104, pool!=NULL);
	match_assert(THIS_FILE, 105, pool->first_block==NULL);

	pool->doesnt_track_references = !track_references;
}

long memory_pool_allocation_size(long size)
{
	return size + sizeof(memory_pool);
}

void memory_pool_initialize(memory_pool *pool, char const *name, long size)
{
	csmemset(pool, 0, sizeof(*pool));

	pool->signature = k_pool_signature;
	strncpy(pool->name, name, sizeof(pool->name) - 1);
	pool->base_address = &pool[1];
	pool->size = size;
	pool->free_size = size;
	pool->first_block = NULL;
	pool->last_block = NULL;
	pool->doesnt_track_references = false;
}

void memory_pool_clear(memory_pool *pool)
{
	memory_pool_verify(pool);

	pool->first_block = NULL;
	pool->last_block = NULL;
	pool->free_size = pool->size;
}

bool memory_pool_block_allocate(memory_pool *pool, void **reference, long size)
{
	long actual_size = memory_pool_block_compute_actual_size(size);
	s_memory_pool_block *new_block;
	bool success;

	match_assert(THIS_FILE, 160, pool!=NULL);
	match_assert(THIS_FILE, 161, reference!=NULL);
	match_assert(THIS_FILE, 162, size>0);

	memory_pool_verify(pool);

	new_block = memory_pool_block_new(pool, actual_size);
	if (new_block)
	{
		match_assert(THIS_FILE, 179, memory_pool_block_valid(pool, new_block));

		new_block->reference = pool->doesnt_track_references ? NULL : reference;

		pool->free_size -= new_block->size;
		match_assert(THIS_FILE, 186, pool->free_size>=0);

		*reference = &new_block[1];
		success = true;
	}
	else
	{
		success = false;
	}

	return success;
}

bool memory_pool_block_reallocate(memory_pool *pool, void **reference, long new_size)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, reference);
	long actual_new_size = memory_pool_block_compute_actual_size(new_size);
	bool success = false;

	memory_pool_verify(pool);

	match_assert(THIS_FILE, 211, new_size>=0);
	match_assert(THIS_FILE, 212, memory_pool_block_valid(pool, block));

	if (!success)
	{
		byte *maximum_address = block->next_block ? (byte *)block->next_block : (byte *)pool->base_address + pool->size;

		if ((byte *)block + actual_new_size <= maximum_address)
		{
			pool->free_size += block->size - actual_new_size;
			match_assert(THIS_FILE, 223, pool->free_size>=0 && pool->free_size<=pool->size);
			block->size = actual_new_size;

			match_assert(THIS_FILE, 228, memory_pool_block_valid(pool, block));

			success = true;
		}
	}

	if (!success)
	{
		void *new_buffer;

		if (memory_pool_block_allocate(pool, &new_buffer, new_size))
		{
			s_memory_pool_block *new_block;

			match_assert(THIS_FILE, 242, actual_new_size>block->size);

			csmemcpy(new_buffer, *reference, block->size - sizeof(*block));
			memory_pool_block_free(pool, reference);

			new_block = memory_pool_block_get(pool, &new_buffer);
			new_block->reference = pool->doesnt_track_references ? NULL : reference;
			*reference = new_buffer;

			match_assert(THIS_FILE, 254, memory_pool_block_valid(pool, new_block));

			success = true;
		}
	}

	return success;
}

void memory_pool_block_free(memory_pool *pool, void **reference)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, reference);

	memory_pool_verify(pool);

	match_assert(THIS_FILE, 269, memory_pool_block_valid(pool, block));

	pool->free_size += block->size;
	match_assert(THIS_FILE, 273, pool->free_size<=pool->size);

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

#ifdef DEBUG
	csmemset(block, 0, block->size);
#endif
}

long memory_pool_get_block_size(memory_pool *pool, void **reference)
{
	s_memory_pool_block *block = memory_pool_block_get(pool, reference);

	match_assert(THIS_FILE, 296, memory_pool_block_valid(pool, block));

	return block->size;
}

void memory_pool_compact(memory_pool *pool)
{
	memory_pool_verify(pool);

	if (pool->doesnt_track_references)
	{
		match_warn(THIS_FILE, 308, "can't compact memory pool b/c it doesn't track references");
	}
	else if (pool->first_block)
	{
		s_memory_pool_block *block = pool->first_block;
		s_memory_pool_block *previous_block = NULL;
		void *end_of_previous_block = pool->base_address;

		while (block)
		{
			match_assert(THIS_FILE, 320, memory_pool_block_valid(pool, block));

			if (block > end_of_previous_block)
			{
				csmemmove(end_of_previous_block, block, block->size);
				block = (s_memory_pool_block *)end_of_previous_block;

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

			match_assert(THIS_FILE, 347, memory_pool_block_valid(pool, block));

			end_of_previous_block = (byte *)block + block->size;
			previous_block = block;
			block = block->next_block;
		}

		previous_block->next_block = NULL;
		pool->last_block = previous_block;
	}

	memory_pool_verify(pool);
}

void memory_pool_check_validity(memory_pool *pool)
{
	memory_pool_verify(pool);
}

long memory_pool_get_free_size(memory_pool *pool)
{
	return pool->free_size;
}

long memory_pool_get_used_size(memory_pool *pool)
{
	return pool->last_block == NULL ? 0 : (byte *)pool->last_block + pool->last_block->size - (byte *)pool->base_address;
}

long memory_pool_get_contiguous_free_size(memory_pool *pool)
{
	return pool->size - memory_pool_get_used_size(pool);
}

static long memory_pool_block_compute_actual_size(long size)
{
	size += sizeof(s_memory_pool_block);

	if (size & (k_memory_pool_block_alignment - 1))
	{
		size = (size | (k_memory_pool_block_alignment - 1)) + 1;
	}

	return size;
}

static s_memory_pool_block *memory_pool_block_new(memory_pool *pool, long actual_size)
{
	s_memory_pool_block *available_block = memory_pool_block_new_from_in_between_blocks(pool, actual_size);

	if (available_block == NULL)
	{
		available_block = memory_pool_block_new_from_front_of_pool(pool, actual_size);

		if (available_block == NULL)
		{
			available_block = memory_pool_block_new_from_end_of_pool(pool, actual_size);
		}
	}

	return available_block;
}

static s_memory_pool_block *memory_pool_block_new_from_end_of_pool(memory_pool *pool, long size)
{
	s_memory_pool_block *available_block;
	void *end_of_last_block = pool->last_block ? (byte *)pool->last_block + pool->last_block->size : pool->base_address;

	if ((byte *)end_of_last_block + size <= (byte *)pool->base_address + pool->size)
	{
		available_block = (s_memory_pool_block *)end_of_last_block;
		available_block->header_signature = k_block_header_signature;
		available_block->size = size;
		available_block->next_block = NULL;
		available_block->previous_block = pool->last_block;
		available_block->trailer_signature = k_block_trailer_signature;

		if (pool->first_block == NULL)
		{
			pool->first_block = available_block;
		}

		if (pool->last_block)
		{
			pool->last_block->next_block = available_block;
		}

		pool->last_block = available_block;

		match_assert(THIS_FILE, 427, memory_pool_block_valid(pool, available_block));
	}
	else
	{
		available_block = NULL;
	}

	return available_block;
}

static s_memory_pool_block *memory_pool_block_new_from_front_of_pool(memory_pool *pool, long size)
{
	s_memory_pool_block *available_block;

	if (pool->first_block && (byte *)pool->base_address + size <= (byte *)pool->first_block)
	{
		available_block = (s_memory_pool_block *)pool->base_address;
		available_block->header_signature = k_block_header_signature;
		available_block->size = size;
		available_block->next_block = pool->first_block;
		available_block->previous_block = NULL;
		available_block->trailer_signature = k_block_trailer_signature;

		pool->first_block->previous_block = available_block;
		pool->first_block = available_block;

		match_assert(THIS_FILE, 458, memory_pool_block_valid(pool, available_block));
	}
	else
	{
		available_block = NULL;
	}

	return available_block;
}

static s_memory_pool_block *memory_pool_block_new_from_in_between_blocks(memory_pool *pool, long size)
{
	s_memory_pool_block *available_block = NULL;
	s_memory_pool_block *block = pool->first_block;

	while (block)
	{
		s_memory_pool_block *next_block = block->next_block;

		if (next_block)
		{
			byte *end_of_this_block = (byte *)block + block->size;

			if (end_of_this_block + size <= (byte *)next_block)
			{
				available_block = (s_memory_pool_block *)end_of_this_block;
				available_block->header_signature = k_block_header_signature;
				available_block->size = size;
				available_block->next_block = next_block;
				available_block->previous_block = block;
				available_block->trailer_signature = k_block_trailer_signature;

				next_block->previous_block = available_block;
				block->next_block = available_block;

				match_assert(THIS_FILE, 497, memory_pool_block_valid(pool, available_block));
				break;
			}
		}

		block = next_block;
	}

	return available_block;
}

#ifdef DEBUG
static void memory_pool_verify(memory_pool *pool)
{
	s_memory_pool_block *block;
	s_memory_pool_block *previous_block;

	match_assert(THIS_FILE, 535, pool!=NULL);
	match_assert(THIS_FILE, 536, pool->signature==k_pool_signature);
	match_assert(THIS_FILE, 537, pool->size>0);

	for (block = pool->first_block, previous_block = NULL; block; previous_block = block, block = block->next_block)
	{
		match_assert(THIS_FILE, 548, memory_pool_block_valid(pool, block));
		match_assert(THIS_FILE, 549, block->previous_block==previous_block);
		match_assert(THIS_FILE, 550, block->next_block || pool->last_block==block);
	}
}
#endif

static bool memory_pool_block_valid(memory_pool *pool, s_memory_pool_block *block)
{
	bool valid;

	if (block == NULL)
	{
		valid = false;
	}
	else if (block->header_signature != k_block_header_signature)
	{
		valid = false;
	}
	else if (block->trailer_signature != k_block_trailer_signature)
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
	else if ((byte *)block + block->size > (byte *)pool->base_address + pool->size)
	{
		valid = false;
	}
	else
	{
		valid = true;
	}

	return valid;
}

static s_memory_pool_block *memory_pool_block_get(memory_pool *pool, void **reference)
{
	s_memory_pool_block *block;

	match_assert(THIS_FILE, 601, reference && (*reference));

	memory_pool_verify(pool);

	block = (s_memory_pool_block *)*reference - 1;

	if (!pool->doesnt_track_references)
	{
		match_vassert(THIS_FILE, 610, block->reference==reference, csprintf(temporary, "expected reference %08x but got %08x", block->reference, reference));
	}

	match_assert(THIS_FILE, 612, memory_pool_block_valid(pool, block));

#ifdef DEBUG
	{
		s_memory_pool_block *other_block;

		for (other_block = pool->first_block; other_block && block != other_block; other_block = other_block->next_block)
		{
		}

		match_assert(THIS_FILE, 621, other_block);
	}
#endif

	return block;
}
