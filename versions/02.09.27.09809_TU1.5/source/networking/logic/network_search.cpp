/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "networking/logic/network_broadcast_search.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_matchmaking_search.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\network_search.cpp"

/* ---------- types */

struct s_network_search_globals
{
	long reference_count;
	bool xbox_live;
	long maximum_sessions;
	c_allocation_base *available_sessions_allocator;
	long available_sessions_count;
	s_available_session *available_sessions;
};

/* ---------- prototypes */

static bool network_search_begin();
static void network_search_end();
static bool network_search_session_valid(s_available_session *session);

/* ---------- globals */

static s_network_search_globals g_network_search_globals;

/* ---------- public code */

bool network_search_initialize()
{
	csmemset(&g_network_search_globals, 0, sizeof(g_network_search_globals));
	return true;
}

void network_search_dispose()
{
	network_search_end();
}

bool network_search_start(
	bool xbox_live,
	long maximum_sessions,
	c_allocation_base *session_allocator)
{
	bool success = false;

	if (g_network_search_globals.reference_count > 0)
	{
		match_assert(THIS_FILE, 71, maximum_sessions==g_network_search_globals.maximum_sessions);
		match_assert(THIS_FILE, 72, xbox_live==g_network_search_globals.xbox_live);
		match_assert(THIS_FILE, 73, session_allocator==g_network_search_globals.available_sessions_allocator);
	}
	else
	{
		g_network_search_globals.maximum_sessions = maximum_sessions;
		g_network_search_globals.xbox_live = xbox_live;
		g_network_search_globals.available_sessions_allocator = session_allocator;
	}

	success = network_search_begin();
	if (success)
	{
		g_network_search_globals.reference_count += 1;
	}

	return success;
}

void network_search_stop()
{
	match_assert(THIS_FILE, 95, g_network_search_globals.reference_count>0);

	g_network_search_globals.reference_count -= 1;

	if (g_network_search_globals.reference_count <= 0)
	{
		network_search_end();
		g_network_search_globals.maximum_sessions = 0;
		g_network_search_globals.available_sessions_allocator = NULL;
	}
}

bool network_search_is_complete()
{
	bool complete = false;

	if (g_network_search_globals.reference_count > 0 &&
		g_network_search_globals.available_sessions != NULL &&
		g_network_search_globals.xbox_live)
	{
		complete = network_matchmaking_sesssion_search_is_complete();
	}

	return complete;
}

void network_search_active(
	bool active)
{
	if (active)
	{
		match_assert(THIS_FILE, 134, g_network_search_globals.reference_count>0);
		network_search_begin();
	}
	else
	{
		network_search_end();
	}
}

long network_search_session_count()
{
	return g_network_search_globals.available_sessions_count;
}

s_available_session *network_search_session(
	long session_index)
{
	s_available_session *session = NULL;

	if (session_index >= 0 && session_index < g_network_search_globals.available_sessions_count)
	{
		s_available_session *test_session = &g_network_search_globals.available_sessions[session_index];
		if (network_search_session_valid(test_session))
		{
			session = test_session;
		}
	}

	return session;
}

/* ---------- private code */

static bool network_search_begin()
{
	bool search_begun = false;

	if (g_network_search_globals.available_sessions == NULL)
	{
		g_network_search_globals.available_sessions = (s_available_session *)g_network_search_globals.available_sessions_allocator->ALLOCATE(
			sizeof(s_available_session) * g_network_search_globals.maximum_sessions,
			THIS_FILE,
			180,
			"session_array",
			NULL,
			"network_search_globals.available_sessions");
	}

	if (g_network_search_globals.available_sessions != NULL)
	{
		g_network_search_globals.available_sessions_count = g_network_search_globals.maximum_sessions;

		if (g_network_search_globals.xbox_live)
		{
			search_begun = network_matchmaking_session_search_begin(
				g_network_search_globals.available_sessions_count,
				g_network_search_globals.available_sessions);
		}
		else
		{
			search_begun = network_broadcast_search_begin(
				g_network_search_globals.available_sessions_count,
				g_network_search_globals.available_sessions);
		}
	}

	return search_begun;
}

static void network_search_end()
{
	if (g_network_search_globals.xbox_live)
	{
		network_matchmaking_session_search_end();
	}
	else
	{
		network_broadcast_search_end();
	}

	if (g_network_search_globals.available_sessions != NULL)
	{
		g_network_search_globals.available_sessions_allocator->DEALLOCATE(
			g_network_search_globals.available_sessions,
			THIS_FILE,
			229);
		g_network_search_globals.available_sessions = NULL;
		g_network_search_globals.available_sessions_count = 0;
	}
}

static bool network_search_session_valid(
	s_available_session *session)
{
	bool valid = true;

	match_assert(THIS_FILE, 246, session);

	valid = valid && session->session_valid;

	return valid;
}
