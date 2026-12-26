/* ---------- headers */

#include "memory/rockall_heap.h"
#include <assert.h>

extern "C"
{
	ROCKALL_FRONT_END *pages_create(void *memory, long size, long *allocated_pages);
	void pages_destroy(ROCKALL_FRONT_END *heap);
	void *pages_allocate(ROCKALL_FRONT_END *heap, long size);
	long pages_size(ROCKALL_FRONT_END *heap, void *block);
	void pages_release(ROCKALL_FRONT_END *heap, void *block);
}

/* ---------- public code */

char const *candidate_name()
{
	return "kirk";
}

c_rockall_heap::c_rockall_heap(ROCKALL_FRONT_END *heap, bool debug) :
	m_rockall_front_end(heap),
	m_extant_allocation_count(0),
	m_is_debug_heap(debug)
{
}

c_fixed_memory_rockall_heap::c_fixed_memory_rockall_heap(void *memory, long size, bool single_threaded_access) :
	c_rockall_heap(pages_create(memory, size, &m_allocated_page_count_tracker), false),
	m_allocated_page_count_tracker(0)
{
	assert(single_threaded_access);
}

c_rockall_heap::~c_rockall_heap()
{
	assert(!m_extant_allocation_count);
	pages_destroy(m_rockall_front_end);
}

void *c_rockall_heap::allocate(long size)
{
	void *block = pages_allocate(m_rockall_front_end, size);
	if (block)
		m_extant_allocation_count++;
	return block;
}

void c_rockall_heap::deallocate(void *block)
{
	pages_release(m_rockall_front_end, block);
	if (block)
		m_extant_allocation_count--;
}

long c_rockall_heap::get_allocation_size(void *block)
{
	return pages_size(m_rockall_front_end, block);
}

bool c_rockall_heap::verify_pointer(void *block)
{
	return pages_size(m_rockall_front_end, block) >= 0;
}

long c_fixed_memory_rockall_heap::get_backend_allocation_size() const
{
	return m_allocated_page_count_tracker * 4096;
}
