#ifndef __GAME_STATE_ALLOCATION_H__
#define __GAME_STATE_ALLOCATION_H__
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

	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);
};

/* ---------- globals */

extern c_gamestate_allocation *g_gamestate_allocation;

#endif // __GAME_STATE_ALLOCATION_H__
