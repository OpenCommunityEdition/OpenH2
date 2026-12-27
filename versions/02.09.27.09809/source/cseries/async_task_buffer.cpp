/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"

/* ---------- constants */

enum
{
	k_default_async_buffer_size = 0x8000,
	k_dvd_sector_size = 0x800
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\cseries\\async_task_buffer.cpp"

/* ---------- types */

struct s_async_task_buffer_globals
{
	byte default_async_buffer[k_default_async_buffer_size];
	s_async_task *async_buffer_task;
	void *active_buffer;
	long active_buffer_size;
	bool non_default_buffer_in_use;
};

/* ---------- globals */

static s_async_task_buffer_globals g_async_task_buffer_state;

/* ---------- public code */

void async_task_buffer_initialize(void)
{
	g_async_task_buffer_state.async_buffer_task = NULL;
	g_async_task_buffer_state.active_buffer = g_async_task_buffer_state.default_async_buffer;
	g_async_task_buffer_state.active_buffer_size = sizeof(g_async_task_buffer_state.default_async_buffer);
}

void async_task_buffer_dispose(void)
{
}

long async_get_buffer_size(void)
{
	return g_async_task_buffer_state.active_buffer_size;
}

void *async_get_buffer(s_async_task *task_buffer_is_for, bool *virgin_buffer)
{
	if (virgin_buffer)
	{
		*virgin_buffer = g_async_task_buffer_state.async_buffer_task == task_buffer_is_for;
	}

	g_async_task_buffer_state.async_buffer_task = task_buffer_is_for;
	g_async_task_buffer_state.non_default_buffer_in_use = g_async_task_buffer_state.active_buffer != g_async_task_buffer_state.default_async_buffer;

	return g_async_task_buffer_state.active_buffer;
}

void async_release_buffer(void)
{
	g_async_task_buffer_state.non_default_buffer_in_use = false;
}

void async_set_buffer(void *new_buffer, long new_buffer_size)
{
	match_vassert(THIS_FILE, 72, !g_async_task_buffer_state.non_default_buffer_in_use,
		"attempting to set a new async task buffer while the old non-default one is in use");
	match_assert(THIS_FILE, 73, new_buffer);
	match_assert(THIS_FILE, 74, new_buffer_size>0);
#ifdef _XBOX
	match_vassert(THIS_FILE, 77, new_buffer_size % k_dvd_sector_size == 0,
		"async task buffer size must be aligned to DVD sector size");
#endif

	if (new_buffer)
	{
		g_async_task_buffer_state.active_buffer = new_buffer;
		g_async_task_buffer_state.active_buffer_size = new_buffer_size;
		g_async_task_buffer_state.async_buffer_task = NULL;
	}
}

void async_reset_buffer(void)
{
	match_vassert(THIS_FILE, 95, !g_async_task_buffer_state.non_default_buffer_in_use,
		"attempting to reset async task buffer while the old one is in use");

	g_async_task_buffer_state.active_buffer = g_async_task_buffer_state.default_async_buffer;
	g_async_task_buffer_state.active_buffer_size = sizeof(g_async_task_buffer_state.default_async_buffer);
	g_async_task_buffer_state.async_buffer_task = NULL;
}
