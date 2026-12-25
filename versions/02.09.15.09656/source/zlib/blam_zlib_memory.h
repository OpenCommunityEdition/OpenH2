#ifndef __BLAM_ZLIB_MEMORY_H__
#define __BLAM_ZLIB_MEMORY_H__
#pragma once

/* ---------- headers */

#include "zlib/zlib.h"

/* ---------- types */

struct s_memory_pool;

struct s_blam_zlib_memory
{
	s_memory_pool *heap;
};

/* ---------- prototypes */

void blam_zlib_initialize(s_memory_pool *heap, s_blam_zlib_memory *out_zlib_memory_tracker);
void blam_zlib_dispose(s_blam_zlib_memory *zlib_memory_tracker);
void *blam_zlib_malloc(void *context, unsigned int count, unsigned int size);
void blam_zlib_free(void *context, void *pointer);

/* Bungie added these to compress.c and uncompr.c: compress2 and uncompress with allocation functions. */
extern "C"
{
	int compress3(Bytef *dest, uLongf *destLen, Bytef const *source, uLong sourceLen, int level, alloc_func in_alloc, free_func in_free, voidpf in_opaque);
	int uncompress2(Bytef *dest, uLongf *destLen, Bytef const *source, uLong sourceLen, alloc_func in_alloc, free_func in_free, voidpf in_opaque);
}

#endif // __BLAM_ZLIB_MEMORY_H__
