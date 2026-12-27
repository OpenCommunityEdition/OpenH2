/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok.h"
#include "physics/havok_debug.h"
#include "physics/havok_math.h"

#include <hkbase/hkBase.h>
#include <hkutilities2/visualdebugger/hkVisualDebugger.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\havok_debug.cpp"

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
	match_assert(THIS_FILE, 24, !g_debugger);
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
		if (g_debugger)
		{
			delete g_debugger;
			g_debugger = NULL;
		}

		g_debugger = hkVisualDebugger::create(g_havok_world, NULL, NULL);
		match_assert(THIS_FILE, 64, g_debugger);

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
