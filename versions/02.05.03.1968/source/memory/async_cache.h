#ifndef __ASYNC_CACHE_H__
#define __ASYNC_CACHE_H__
#pragma once

/* ---------- headers */

#include "cseries/async.h"

/* ---------- types */

struct async_cache;
struct async_cache_private_block;

typedef void (*async_cache_create_task_proc)(long block_index, void *block, async_task *task);
typedef async_completion (*async_cache_task_proc)(async_task *task);
typedef void (*async_cache_delete_block_proc)(long async_task_id, void *block);

/* ---------- prototypes */

async_cache *async_cache_initialize(char *name, long data_size, long block_count, async_category category, async_priority precache_priority, async_priority load_priority, async_cache_create_task_proc create_task_proc, async_cache_task_proc task_proc, async_cache_delete_block_proc delete_block_proc);
void async_cache_dispose(async_cache *cache);
void *async_cache_internal_find(async_cache *cache, long block_index);
void *async_cache_internal_get_slot(async_cache *cache);
async_cache_private_block *async_cache_private_block_get(async_cache *cache, void *block);
void *async_cache_block_load(async_cache *cache, long block_index);
void *async_cache_block_precache(async_cache *cache, long block_index);
void *async_cache_block_loaded(async_cache *cache, long block_index);
void *async_cache_block_complete(async_cache *cache, long block_index);

#endif // __ASYNC_CACHE_H__
