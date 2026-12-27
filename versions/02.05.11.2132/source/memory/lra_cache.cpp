/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/lra_cache.h"
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\lra_cache.cpp"

enum
{
	LRA_CACHE_SIGNATURE = 'lrac',
	LRA_BLOCK_SIGNATURE = 'Ablh',
};

enum
{
	_lra_block_locked_bit = 0,
	_lra_block_purged_bit,
	NUMBER_OF_LRA_BLOCK_FLAGS
};

/* ---------- macros */

#define lra_block_get(pointer) ((lra_cache_block *)(pointer) - 1)

/* ---------- types */

struct lra_cache_block
{
	void *reference;
	unsigned long signature;
	long size;
	lra_cache_block *next_block;
};

struct lra_cache
{
	char name[32];
	long size;
	byte *base_address;
	bool allocated_base_address;
	lra_cache_block *last_block;
	lra_new_block_proc new_block_proc;
	lra_purge_block_proc purge_block_proc;
	unsigned long signature;
};

/* ---------- prototypes */

static void lra_default_new_block_proc(void *reference, void *data);
static void lra_default_purge_block_proc(void *reference);
static void lra_purge_block(lra_cache *cache, lra_cache_block *block);
static long get_cache_block_offset(lra_cache *cache, lra_cache_block *block);
static void verify_lra_cache_block(lra_cache *cache, lra_cache_block *block);
static void verify_lra_cache(lra_cache *cache);

/* ---------- code */

lra_cache *lra_new(char *name, long size, lra_new_block_proc new_block_proc, lra_purge_block_proc purge_block_proc, void *base_address)
{
	lra_cache *cache = (lra_cache *)debug_malloc(sizeof(*cache), 0, THIS_FILE, 84, "lra_cache", name, NULL);

	match_assert(THIS_FILE, 86, size>=0);

	if (!new_block_proc || !purge_block_proc)
	{
		new_block_proc = lra_default_new_block_proc;
		purge_block_proc = lra_default_purge_block_proc;
	}

	if (cache)
	{
		bool allocated_base_address = false;

		if (!base_address)
		{
			base_address = debug_malloc(size, 0, THIS_FILE, 100, "lra_cache_data", name, NULL);
			allocated_base_address = true;
		}

		if (base_address)
		{
			match_assert(THIS_FILE, 105, !((long)base_address&3));

			csmemset(cache, 0, sizeof(*cache));
			strncpy(cache->name, name, sizeof(cache->name) - 1);
			cache->name[sizeof(cache->name) - 1] = 0;
			cache->size = size;
			cache->base_address = (byte *)base_address;
			cache->last_block = NULL;
			cache->signature = LRA_CACHE_SIGNATURE;
			cache->allocated_base_address = allocated_base_address;
			cache->purge_block_proc = purge_block_proc;
			cache->new_block_proc = new_block_proc;
			verify_lra_cache(cache);
		}
		else
		{
			debug_free(cache, THIS_FILE, 124);
			cache = NULL;
		}
	}

	return cache;
}

void lra_dispose(lra_cache *cache)
{
	verify_lra_cache(cache);

	if (cache->allocated_base_address)
	{
		debug_free(cache->base_address, THIS_FILE, 138);
	}

	debug_free(cache, THIS_FILE, 139);
}

void lra_flush(lra_cache *cache)
{
	verify_lra_cache(cache);

	if (cache->last_block)
	{
		lra_cache_block *block;

		for (block = (lra_cache_block *)cache->base_address; block; block = block->next_block)
		{
			lra_purge_block(cache, block);
		}
	}

	cache->last_block = NULL;
}

void *lra_allocate(lra_cache *cache, long size, void *reference)
{
	void *result = NULL;

	verify_lra_cache(cache);

	size += sizeof(lra_cache_block);

	if (size & 3)
	{
		size = (size | 3) + 1;
	}

	if (size >= 0 && size <= cache->size)
	{
		lra_cache_block *previous_block = cache->last_block;
		lra_cache_block *next_in_use_block = previous_block ? previous_block->next_block : NULL;
		lra_cache_block *first_overlapping_block = NULL;
		short wrap_count = 0;

		do
		{
			long free_offset = previous_block ? get_cache_block_offset(cache, previous_block) + previous_block->size : 0;

			if (next_in_use_block)
			{
				verify_lra_cache_block(cache, next_in_use_block);
			}

			if (next_in_use_block && free_offset + size > get_cache_block_offset(cache, next_in_use_block))
			{
				if (TEST_FLAG(next_in_use_block->signature, _lra_block_locked_bit))
				{
					first_overlapping_block = NULL;
					previous_block = next_in_use_block;
				}
				else if (!first_overlapping_block)
				{
					first_overlapping_block = next_in_use_block;
				}

				next_in_use_block = next_in_use_block->next_block;
			}
			else if (free_offset + size > cache->size)
			{
				next_in_use_block = (lra_cache_block *)cache->base_address;
				first_overlapping_block = previous_block = NULL;

				if (wrap_count++)
				{
					break;
				}
			}
			else
			{
				lra_cache_block *purge_block;
				lra_cache_block *block;

				for (purge_block = first_overlapping_block; purge_block && purge_block != next_in_use_block; purge_block = purge_block->next_block)
				{
					lra_purge_block(cache, purge_block);
				}

				block = (lra_cache_block *)(cache->base_address + free_offset);
				block->signature = LRA_BLOCK_SIGNATURE;
				block->size = size;
				block->reference = reference;
				block->next_block = next_in_use_block;
				result = block + 1;
				cache->new_block_proc(reference, result);

				if (previous_block)
				{
					previous_block->next_block = block;
				}

				cache->last_block = block;
			}
		}
		while (!result && true);
	}

	return result;
}

void lra_free(lra_cache *cache, void *pointer)
{
	lra_cache_block *block = lra_block_get(pointer);

	match_assert(THIS_FILE, 280, pointer);

	verify_lra_cache(cache);
	verify_lra_cache_block(cache, block);
	lra_purge_block(cache, block);
}

bool lra_is_locked(lra_cache *cache, void *pointer)
{
	lra_cache_block *block = lra_block_get(pointer);

	match_assert(THIS_FILE, 294, pointer);

	verify_lra_cache(cache);
	verify_lra_cache_block(cache, block);

	return TEST_FLAG(block->signature, _lra_block_locked_bit);
}

void lra_lock(lra_cache *cache, void *pointer)
{
	lra_cache_block *block = lra_block_get(pointer);

	match_assert(THIS_FILE, 308, pointer);

	verify_lra_cache(cache);
	verify_lra_cache_block(cache, block);
	block->signature |= FLAG(_lra_block_locked_bit);
}

void lra_unlock(lra_cache *cache, void *pointer)
{
	lra_cache_block *block = lra_block_get(pointer);

	match_assert(THIS_FILE, 324, pointer);

	verify_lra_cache(cache);
	verify_lra_cache_block(cache, block);
	block->signature &= ~FLAG(_lra_block_locked_bit);
}

unsigned char lra_full(lra_cache *cache)
{
	return cache->last_block && cache->last_block->next_block ? true : false;
}

static void lra_default_new_block_proc(void *reference, void *data)
{
	*(void **)reference = data;
}

static void lra_default_purge_block_proc(void *reference)
{
	*(void **)reference = NULL;
}

static void lra_purge_block(lra_cache *cache, lra_cache_block *block)
{
	if (!TEST_FLAG(block->signature, _lra_block_purged_bit))
	{
		cache->purge_block_proc(block->reference);
		block->signature &= ~FLAG(_lra_block_locked_bit);
		block->signature |= FLAG(_lra_block_purged_bit);
	}
}

static long get_cache_block_offset(lra_cache *cache, lra_cache_block *block)
{
	verify_lra_cache_block(cache, block);

	return (byte *)block - cache->base_address;
}

static void verify_lra_cache_block(lra_cache *cache, lra_cache_block *block)
{
	bool valid = false;

	if ((block->signature & ~MASK(NUMBER_OF_LRA_BLOCK_FLAGS)) == LRA_BLOCK_SIGNATURE &&
		block->size >= 0 &&
		block->size < cache->size)
	{
		long offset = (byte *)block - cache->base_address;

		if (offset >= 0 && offset + block->size <= cache->size)
		{
			long next_offset = block->next_block ? (byte *)block->next_block - cache->base_address : 0;

			if (next_offset >= 0 && next_offset + sizeof(*block) <= cache->size)
			{
				valid = true;
			}
		}
	}

	match_vassert(THIS_FILE, 408, valid, csprintf(temporary, "lra cache %s @%p block @%p appears to be corrupt", cache->name, cache, block));
}

static void verify_lra_cache(lra_cache *cache)
{
	bool valid = false;

	match_assert(THIS_FILE, 418, cache);

	if (cache->signature == LRA_CACHE_SIGNATURE && cache->base_address && cache->size >= 0)
	{
		valid = true;
	}

	match_vassert(THIS_FILE, 428, valid, csprintf(temporary, "lra cache %s @%p appears to be corrupt", cache->name, cache));

	if (cache->last_block)
	{
		verify_lra_cache_block(cache, cache->last_block);
	}
}
