/*
ROCKALL_HEAP.CPP

The port's c_rockall_heap. The game's own (memory/rockall_heap.cpp) is on top of Microsoft's Rockall library, which is not
ours to have. This is a plain first fit heap in the memory that the game gives it, for the interface of the same header.
Only c_fixed_memory_rockall_heap is in the game's executable.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/rockall_heap.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "port\\src\\rockall_heap.cpp"

enum
{
	k_block_alignment = 16,
	k_block_used = 1
};

/* ---------- types */

/* Before every block. The blocks fill the memory, one after another. */
struct s_heap_block
{
	unsigned long size_and_used;
	unsigned long previous_size;
	long requested_size;
	unsigned long pad;
};

/* At the start of the memory. The name is what the game's header has for the heap behind it. */
class ROCKALL_FRONT_END
{
public:
	s_heap_block *first;
	s_heap_block *end;
	RTL_CRITICAL_SECTION lock;
};

/* ---------- private code */

static unsigned long block_size(s_heap_block const *block)
{
	return block->size_and_used & ~k_block_used;
}

static bool block_used(s_heap_block const *block)
{
	return (block->size_and_used & k_block_used) != 0;
}

static s_heap_block *block_next(s_heap_block *block)
{
	return (s_heap_block *)((char *)block + block_size(block));
}

static void block_set(ROCKALL_FRONT_END *heap, s_heap_block *block, unsigned long size, bool used)
{
	block->size_and_used = size | (used ? k_block_used : 0);

	if (block_next(block) < heap->end)
	{
		block_next(block)->previous_size = size;
	}
}

/* ---------- public code */

c_rockall_heap::c_rockall_heap(ROCKALL_FRONT_END *rockall_front_end, bool is_debug_heap) :
	m_rockall_front_end(rockall_front_end),
	m_extant_allocation_count(0),
	m_is_debug_heap(is_debug_heap)
{
}

c_rockall_heap::~c_rockall_heap()
{
	/* the memory is the caller's, and nothing else is there to give back */
}

void *c_rockall_heap::allocate(long size)
{
	ROCKALL_FRONT_END *heap = m_rockall_front_end;
	unsigned long const needed = (((unsigned long)MAX(size, 1) + k_block_alignment - 1) & ~(k_block_alignment - 1)) + sizeof(s_heap_block);
	void *result = NULL;

	if (size < 0 || needed > (unsigned long)((char *)heap->end - (char *)heap->first))
	{
		return NULL;
	}

	EnterCriticalSection(&heap->lock);

	for (s_heap_block *block = heap->first; block < heap->end; block = block_next(block))
	{
		if (!block_used(block) && block_size(block) >= needed)
		{
			unsigned long const left = block_size(block) - needed;

			if (left >= sizeof(s_heap_block) + k_block_alignment)
			{
				block_set(heap, block, needed, true);
				block_set(heap, block_next(block), left, false);
			}
			else
			{
				block_set(heap, block, block_size(block), true);
			}
			block->requested_size = size;
			m_extant_allocation_count++;
			result = block + 1;
			break;
		}
	}

	LeaveCriticalSection(&heap->lock);

	return result;
}

void c_rockall_heap::deallocate(void *pointer)
{
	ROCKALL_FRONT_END *heap = m_rockall_front_end;
	s_heap_block *block = (s_heap_block *)pointer - 1;
	unsigned long size;

	if (!pointer)
	{
		return;
	}

	EnterCriticalSection(&heap->lock);

	match_assert(THIS_FILE, __LINE__, block>=heap->first && block<heap->end && block_used(block));

	size = block_size(block);
	if (block_next(block) < heap->end && !block_used(block_next(block)))
	{
		size += block_size(block_next(block));
	}
	if (block > heap->first)
	{
		s_heap_block *previous = (s_heap_block *)((char *)block - block->previous_size);

		if (!block_used(previous))
		{
			size += block_size(previous);
			block = previous;
		}
	}
	block_set(heap, block, size, false);
	m_extant_allocation_count--;

	LeaveCriticalSection(&heap->lock);
}

long c_rockall_heap::get_allocation_size(void *pointer)
{
	return ((s_heap_block *)pointer - 1)->requested_size;
}

c_fixed_memory_rockall_heap::c_fixed_memory_rockall_heap(void *start_address, long size, bool single_threaded_access) :
	c_rockall_heap((ROCKALL_FRONT_END *)start_address, false),
	m_allocated_page_count_tracker(0)
{
	ROCKALL_FRONT_END *heap = (ROCKALL_FRONT_END *)start_address;
	unsigned long const first = ((unsigned long)(heap + 1) + k_block_alignment - 1) & ~(k_block_alignment - 1);
	unsigned long const end = ((unsigned long)start_address + size) & ~(k_block_alignment - 1);

	match_assert(THIS_FILE, __LINE__, end>=first+sizeof(s_heap_block));

	InitializeCriticalSection(&heap->lock);
	heap->first = (s_heap_block *)first;
	heap->end = (s_heap_block *)end;
	heap->first->previous_size = 0;
	block_set(heap, heap->first, end - first, false);
}
