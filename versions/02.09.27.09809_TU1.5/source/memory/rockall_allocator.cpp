/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/rockall_allocator.h"
#include "memory/rockall_heap.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\memory\\rockall_allocator.cpp"

/* ---------- public code */

c_rockall_allocator::c_rockall_allocator(c_rockall_heap *rockall_heap) :
	m_rockall_heap(rockall_heap)
{
	match_assert(THIS_FILE, 8, m_rockall_heap);
}

void *c_rockall_allocator::ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	match_assert(THIS_FILE, 25, m_rockall_heap);

	return m_rockall_heap->allocate(size);
}

void c_rockall_allocator::DEALLOCATE(void *pointer, char const *file, long line)
{
	m_rockall_heap->deallocate(pointer);
}
