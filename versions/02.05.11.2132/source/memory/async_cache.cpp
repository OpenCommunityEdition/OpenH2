/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/debug_memory.h"
#include "memory/async_cache.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\async_cache.cpp"

/* ---------- types */

/* follows the caller's data in every block */
struct async_cache_private_block
{
	long index;
	word last_used_time;
	bool used;
	bool volatile load_completed;
	long async_task_id;
};

struct async_cache
{
	char *name;
	long data_size;
	long block_size;
	long block_count;
	async_priority precache_priority;
	async_priority load_priority;
	async_cache_create_task_proc create_task_proc;
	async_cache_task_proc task_proc;
	async_cache_delete_block_proc delete_block_proc;
	word time;
	void *blocks;
};

/* ---------- prototypes */

static word private_block_get_age(async_cache *cache, async_cache_private_block *private_block);
static word compute_age_delta(word time, word earlier_time);
static void *async_cache_load_internal(async_cache *cache, long block_index, bool block, bool load);

/* ---------- code */

async_cache *async_cache_initialize(char *name, long data_size, long block_count, async_category category, async_priority precache_priority, async_priority load_priority, async_cache_create_task_proc create_task_proc, async_cache_task_proc task_proc, async_cache_delete_block_proc delete_block_proc)
{
	long block_size = data_size + sizeof(async_cache_private_block);
	long allocation_size = block_size * block_count + sizeof(async_cache);
	async_cache *cache = (async_cache *)debug_malloc(allocation_size, 0, THIS_FILE, 81, "async_cache", name, NULL);

	if (cache)
	{
		csmemset(cache, 0, allocation_size);
		cache->block_count = block_count;
		cache->data_size = data_size;
		cache->block_size = block_size;
		cache->load_priority = load_priority;
		cache->time = 0;
		cache->blocks = cache + 1;
		cache->name = name;
		cache->precache_priority = precache_priority;
		cache->create_task_proc = create_task_proc;
		cache->task_proc = task_proc;
		cache->delete_block_proc = delete_block_proc;
	}

	return cache;
}

void async_cache_dispose(async_cache *cache)
{
	if (cache)
	{
		debug_free(cache, THIS_FILE, 107);
	}
}

void *async_cache_internal_find(async_cache *cache, long block_index)
{
	void *result = NULL;
	long index;

	for (index = 0; index < cache->block_count; index++)
	{
		void *public_block = (byte *)cache->blocks + cache->block_size * index;
		async_cache_private_block *private_block = async_cache_private_block_get(cache, public_block);

		if (private_block->used && private_block->index == block_index)
		{
			result = public_block;
			break;
		}
	}

	return result;
}

void *async_cache_internal_get_slot(async_cache *cache)
{
	void *result = NULL;
	async_cache_private_block *private_result = NULL;
	long index;

	match_assert(THIS_FILE, 145, NULL != cache);

	cache->time++;

	for (index = 0; index < cache->block_count; index++)
	{
		void *public_block = (byte *)cache->blocks + cache->block_size * index;
		async_cache_private_block *private_block = async_cache_private_block_get(cache, public_block);

		/* blocks that are still being loaded stay */
		if (private_block->used && !private_block->load_completed)
		{
			continue;
		}

		if (!result)
		{
			result = public_block;
			private_result = private_block;
		}
		else if (private_block_get_age(cache, private_block) > private_block_get_age(cache, private_result))
		{
			result = public_block;
			private_result = private_block;
		}
	}

	if (result && private_result->used)
	{
		match_assert(THIS_FILE, 175, private_result->load_completed);

		cache->delete_block_proc(private_result->async_task_id, result);
		csmemset(result, 0, cache->block_size);
	}

	return result;
}

static word private_block_get_age(async_cache *cache, async_cache_private_block *private_block)
{
	word age = compute_age_delta(cache->time, private_block->last_used_time);

	return age;
}

static word compute_age_delta(word time, word earlier_time)
{
	word difference = 0;

	if (time >= earlier_time)
	{
		difference = time - earlier_time;
	}
	else
	{
		/* the time wrapped */
		difference = time;
		difference += UNSIGNED_SHORT_MAX - earlier_time;
	}

	return difference;
}

async_cache_private_block *async_cache_private_block_get(async_cache *cache, void *block)
{
	async_cache_private_block *private_block = NULL;

	if (block)
	{
		byte *address = (byte *)block;

		address += cache->data_size;
		private_block = (async_cache_private_block *)address;
	}

	return private_block;
}

void *async_cache_block_load(async_cache *cache, long block_index)
{
	void *result = async_cache_load_internal(cache, block_index, true, true);

	return result;
}

static void *async_cache_load_internal(async_cache *cache, long block_index, bool block, bool load)
{
	void *result = NULL;

	match_assert(THIS_FILE, 205, cache != NULL);

	if (cache)
	{
		bool task_added = false;
		async_priority priority = block ? cache->load_priority : cache->precache_priority;
		async_cache_private_block *private_block;

		result = async_cache_internal_find(cache, block_index);
		private_block = async_cache_private_block_get(cache, result);

		if (!result && load)
		{
			async_task task;

			result = async_cache_internal_get_slot(cache);
			private_block = async_cache_private_block_get(cache, result);

			cache->create_task_proc(block_index, result, &task);
			private_block->index = block_index;
			private_block->last_used_time = cache->time;
			private_block->async_task_id = NONE;
			private_block->load_completed = false;
			private_block->used = true;
			private_block->async_task_id = async_task_add(priority, &task, _async_category_none, cache->task_proc, &private_block->load_completed);
			task_added = true;
		}

		if (result && block && !private_block->load_completed)
		{
			if (!task_added)
			{
				async_task_change_priority(private_block->async_task_id, priority);
			}

			async_yield_until_done(&private_block->load_completed, true);
		}

		if (private_block)
		{
			private_block->last_used_time = cache->time;
			cache->time++;
		}
	}

	return result;
}

void *async_cache_block_precache(async_cache *cache, long block_index)
{
	void *result = async_cache_load_internal(cache, block_index, false, true);

	return result;
}

void *async_cache_block_loaded(async_cache *cache, long block_index)
{
	void *result = async_cache_load_internal(cache, block_index, false, false);

	return result;
}

void *async_cache_block_complete(async_cache *cache, long block_index)
{
	void *result = async_cache_load_internal(cache, block_index, true, false);

	return result;
}
