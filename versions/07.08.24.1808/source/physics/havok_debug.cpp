/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok.h"
#include "physics/havok_debug.h"
#include "physics/havok_math.h"

#include <hkbase/hkBase.h>
#include <hkutilities2/visualdebugger/hkVisualDebugger.h>

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok_debug.cpp"

enum
{
	k_havok_debug_port = 25001
};

/* ---------- globals */

#ifdef DEBUG
static hkVisualDebugger *g_debugger = NULL;
#endif

/* ---------- public code */

void havok_debug_initialize_for_new_map()
{
	match_assert(THIS_FILE, 29, !g_debugger);
}

void havok_debug_dispose_from_old_map()
{
#ifdef DEBUG
	if (g_debugger)
	{
		delete g_debugger;
		g_debugger = NULL;
	}
#endif
}

bool havok_debug_force_malloc()
{
	return false;
}

void havok_debug_update()
{
#ifdef DEBUG
	if (g_debugger)
	{
		hkVisualDebugger::step(0.0f);
	}
#endif
}

#ifdef DEBUG
void havok_debug_start()
{
	if (get_havok_constants()->havok_debug_mode != _havok_debug_mode_none && g_havok_world)
	{
		match_assert(THIS_FILE, 72, 0 && "FORCE_MALLOC is not defined.  The game will probably crash when you attach the havok visual debugger");

		if (g_debugger)
		{
			delete g_debugger;
			g_debugger = NULL;
		}

		g_debugger = hkVisualDebugger::create(g_havok_world, NULL, NULL);
		match_assert(THIS_FILE, 82, g_debugger);

		g_debugger->addViewer("Shapes");
		g_debugger->addViewer("DebugDisplay");
		g_debugger->addViewer("Broadphase");
		g_debugger->addViewer("Islands");
		g_debugger->addViewer("ContactPoints");
		g_debugger->addViewer("Constraint");

		if (get_havok_constants()->havok_debug_mode == _havok_debug_mode_movie)
		{
			g_debugger->capture("havok.hkm");
		}
		if (get_havok_constants()->havok_debug_mode == _havok_debug_mode_network)
		{
			g_debugger->serve(k_havok_debug_port);
		}
	}
}
#endif
