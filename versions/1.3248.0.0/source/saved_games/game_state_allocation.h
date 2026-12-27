#pragma once

/* ---------- headers */

#include "cseries/allocation.h"

/* ---------- classes */

class c_gamestate_allocation : public c_allocation_base
{
public:
	c_gamestate_allocation(bool initialize)
	{
	}

	virtual void *allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void deallocate(void *pointer, char const *file, long line);
};

/* ---------- globals */

extern c_gamestate_allocation *g_gamestate_allocation;
