#ifndef __ROCKALL_ALLOCATOR_H__
#define __ROCKALL_ALLOCATOR_H__
#pragma once

/* ---------- headers */

#include "cseries/allocation.h"

/* ---------- types */

class c_rockall_heap;

class c_rockall_allocator :
	public c_allocation_base
{
public:
	c_rockall_allocator(c_rockall_heap *rockall_heap);

	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);

private:
	c_rockall_heap *m_rockall_heap;
};

#endif // __ROCKALL_ALLOCATOR_H__
