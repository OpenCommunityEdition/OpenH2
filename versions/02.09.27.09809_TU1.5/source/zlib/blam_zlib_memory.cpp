/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/memory_pool.h"
#include "zlib/blam_zlib_memory.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\zlib\\blam_zlib_memory.cpp"

/* ---------- public code */

void blam_zlib_initialize(s_memory_pool *heap, s_blam_zlib_memory *out_zlib_memory_tracker)
{
	match_assert(THIS_FILE, 26, heap);
	match_assert(THIS_FILE, 27, out_zlib_memory_tracker);

	memory_pool_toggle_reference_tracking(heap, false);
	memory_pool_toggle_allocation_from_anywhere_in_pool(heap, true);
	out_zlib_memory_tracker->heap = heap;
}

void blam_zlib_dispose(s_blam_zlib_memory *zlib_memory_tracker)
{
	match_assert(THIS_FILE, 39, zlib_memory_tracker);

	zlib_memory_tracker->heap = NULL;
}

void *blam_zlib_malloc(void *context, unsigned int count, unsigned int size)
{
	s_blam_zlib_memory *zlib_memory;
	void *pointer;
	bool success;

	match_assert(THIS_FILE, 50, context);
	zlib_memory = (s_blam_zlib_memory *)context;
	match_assert(THIS_FILE, 52, zlib_memory->heap);

	success = memory_pool_block_allocate(zlib_memory->heap, &pointer, count * size);
	match_assert(THIS_FILE, 57, success);
	match_assert(THIS_FILE, 58, pointer);

	return pointer;
}

void blam_zlib_free(void *context, void *pointer)
{
	s_blam_zlib_memory *zlib_memory;

	match_assert(THIS_FILE, 66, context);
	zlib_memory = (s_blam_zlib_memory *)context;
	match_assert(THIS_FILE, 68, zlib_memory->heap);

	memory_pool_block_free(zlib_memory->heap, &pointer);
}
