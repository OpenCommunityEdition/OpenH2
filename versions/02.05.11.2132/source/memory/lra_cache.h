#ifndef __LRA_CACHE_H__
#define __LRA_CACHE_H__
#pragma once

/* ---------- types */

struct lra_cache;

typedef void (*lra_new_block_proc)(void *reference, void *data);
typedef void (*lra_purge_block_proc)(void *reference);

/* ---------- prototypes */

lra_cache *lra_new(char *name, long size, lra_new_block_proc new_block_proc, lra_purge_block_proc purge_block_proc, void *base_address);
void lra_dispose(lra_cache *cache);
void lra_flush(lra_cache *cache);
void *lra_allocate(lra_cache *cache, long size, void *reference);
void lra_free(lra_cache *cache, void *pointer);
bool lra_is_locked(lra_cache *cache, void *pointer);
void lra_lock(lra_cache *cache, void *pointer);
void lra_unlock(lra_cache *cache, void *pointer);
unsigned char lra_full(lra_cache *cache);

#endif // __LRA_CACHE_H__
