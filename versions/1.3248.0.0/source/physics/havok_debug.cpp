#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok.h"
#include "physics/havok_debug.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_debug.cpp"

extern hkWorld *g_havok_world;
enum { k_havok_debug_port = 25001 };

// Declaration-only interface for the game-side debug hooks.
class hkVisualDebugger
{
public:
	virtual ~hkVisualDebugger();
	static hkVisualDebugger *create(hkWorld *world, void *context, void *options);
	static void step(real time);
	void addViewer(char const *name);
	void capture(char const *filename);
	void serve(long port);
};
extern hkVisualDebugger *g_debugger;

void havok_debug_initialize_for_new_map()
{
	match_assert(THIS_FILE, 29, !g_debugger);
}

void havok_debug_dispose_from_old_map()
{
	if (g_debugger)
	{
		delete g_debugger;
		g_debugger = NULL;
	}
}

bool havok_debug_force_malloc()
{
	return false;
}

void havok_debug_update()
{
	if (g_debugger)
	{
		hkVisualDebugger::step(0.0f);
	}
}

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
