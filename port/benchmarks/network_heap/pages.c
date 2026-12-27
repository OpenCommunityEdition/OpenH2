/* ---------- headers */

#include <assert.h>
#include <stdlib.h>
#include "tables.h"

static long outstanding_spans;

static void *allocate_span(size_t bytes)
{
	void *span = malloc(bytes);
	if (span)
		outstanding_spans++;
	return span;
}

static void release_span(void *span)
{
	outstanding_spans--;
	free(span);
}

#define malloc allocate_span
#define free release_span
#ifndef _WIN32
/* Select upstream's Linux scalar-delete spelling while keeping x86 member calls. */
#define __thiscall __attribute__((thiscall))
#endif
#include "library/pages.c"
#undef free
#undef malloc

/* ---------- types */

enum
{
	k_page_size = 4096,
	k_maximum_pages = 256,
	k_holder_size = 0x34
};

/* sep27 reserves the first page for its page provider. */
struct s_page_heap
{
	struct c_page_allocator allocator;
	struct c_paged_heap_allocator *holder;
	long *allocated_pages;
	long count;
	unsigned char used[k_maximum_pages];
};

_Static_assert(sizeof(struct s_page_heap) <= k_page_size, "provider must fit in the first page");
_Static_assert(sizeof(struct c_paged_heap_allocator) <= k_holder_size, "holder overflow");
_Static_assert(sizeof(struct span) == 28, "x86 span");

/* ---------- private code */

static void __thiscall release_pages(struct c_page_allocator *allocator, unsigned char *address, long size, long user)
{
	struct s_page_heap *heap = (struct s_page_heap *)allocator;
	long offset = address - (unsigned char *)heap;
	long first = offset / k_page_size;
	long count = size / k_page_size;

	assert(!user && offset % k_page_size == 0 && size == count * k_page_size);
	assert(first > 0 && first + count <= heap->count);
	for (long page = first; page < first + count; page++)
	{
		assert(heap->used[page]);
		heap->used[page] = 0;
	}
	*heap->allocated_pages -= count;
}

static long __thiscall page_size(struct c_page_allocator *allocator)
{
	return k_page_size;
}

static void *__thiscall allocate_pages(struct c_page_allocator *allocator, long mask, long size, long user)
{
	struct s_page_heap *heap = (struct s_page_heap *)allocator;
	long count = size / k_page_size;
	long available = 0;

	assert(!user && mask == k_page_size - 1 && count > 0 && count * k_page_size == size);
	for (long page = 1; page < heap->count; page++)
	{
		available = heap->used[page] ? 0 : available + 1;
		if (available == count)
		{
			long first = page + 1 - count;
			memset(heap->used + first, 1, count);
			*heap->allocated_pages += count;
			return (unsigned char *)heap + first * k_page_size;
		}
	}
	return NULL;
}

/* ---------- public code */

struct c_paged_heap_allocator *pages_create(void *memory, long size, long *allocated_pages)
{
	static const struct page_methods methods = { release_pages, page_size, allocate_pages };
	static long page_sizes[] = { 1, 4, 16, 64, 0 };
	struct s_page_heap *heap = memory;
	struct c_paged_heap_allocator *holder = malloc(k_holder_size);

	assert(holder && size % k_page_size == 0 && size / k_page_size <= k_maximum_pages);
	memset(heap, 0, sizeof(*heap));
	heap->allocator.methods = &methods;
	heap->holder = holder;
	heap->allocated_pages = allocated_pages;
	heap->count = size / k_page_size;
	return c_paged_heap_allocator(holder, g_rockall_small_caches, g_rockall_large_caches,
		2048, 0, 1024, 0x100000, page_sizes, heap, 1, 0, 4, 1024, 0);
}

void pages_destroy(struct c_paged_heap_allocator *heap)
{
	struct s_page_heap *provider = (struct s_page_heap *)heap->heap;
	heap->methods->dispose(heap, 0);
	assert(!heap->spans && !*provider->allocated_pages && !outstanding_spans);
	free(heap);
}

void *pages_allocate(struct c_paged_heap_allocator *heap, long size)
{
	void *block = heap->methods->allocate(heap, size, 0, 0);
	if (!block)
	{
		heap->methods->compact(heap, 0);
		block = heap->methods->allocate(heap, size, 0, 0);
	}
	return block;
}

long pages_size(struct c_paged_heap_allocator *heap, void *block)
{
	long size;
	bool valid = heap->methods->get_info(heap, block, &size);
	assert(valid == (size >= 0));
	return size;
}

void pages_release(struct c_paged_heap_allocator *heap, void *block)
{
	heap->methods->release(heap, block, -1);
}

/* Outside the timed path. Account for every slot, including cached empty spans. */
long external_bytes(void *memory)
{
	struct c_paged_heap_allocator *heap = ((struct s_page_heap *)memory)->holder;
	long bytes = k_holder_size + sizeof(lock);
	for (struct span *span = heap->spans; span; span = span->next)
		bytes += sizeof(*span) + span->slots * sizeof(*span->sizes);
	return bytes;
}

/* A free slot can satisfy a request even if a smaller size class is full. */
long largest_slot(void *memory)
{
	struct c_paged_heap_allocator *heap = ((struct s_page_heap *)memory)->holder;
	long largest = 0;
	for (struct span *span = heap->spans; span; span = span->next)
	{
		if (span->live < span->slots && span->stride > largest)
			largest = span->stride;
	}
	return largest;
}
