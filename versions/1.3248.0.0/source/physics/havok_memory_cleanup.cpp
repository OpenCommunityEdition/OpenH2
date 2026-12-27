#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok_memory.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_memory_cleanup.cpp"

class hkSimulationIsland;

// The game tracks its cleanup flag at offset 0xF6 in the MCC island.
struct s_havok_simulation_island
{
	byte opaque[0xF6];
	bool requires_cleanup;
};

class hkIslandActivationListener
{
public:
	virtual ~hkIslandActivationListener();
};

struct s_havok_simulation_island_cleanup_globals
{
	bool simulation_island_requiring_cleanup;
	unsigned long merge_starting_overflow_memory_level;
	unsigned long collide_starting_overflow_memory_level;
	hkSimulationIsland *colliding_simulation_island;
	hkSimulationIsland *merging_simulation_island;
};

/* ---------- globals */

s_havok_simulation_island_cleanup_globals g_havok_simulation_island_cleanup_globals;

/* ---------- public code */

void __cdecl havok_notify_simulation_island_collide_start(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 189, g_havok_simulation_island_cleanup_globals.colliding_simulation_island==NULL);
	g_havok_simulation_island_cleanup_globals.colliding_simulation_island = simulation_island;
	g_havok_simulation_island_cleanup_globals.collide_starting_overflow_memory_level = havok_get_overflow_memory_usage();
}

void __cdecl havok_notify_simulation_island_collide_end(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 200, g_havok_simulation_island_cleanup_globals.colliding_simulation_island==simulation_island);
	g_havok_simulation_island_cleanup_globals.colliding_simulation_island = NULL;

	unsigned long overflow_memory_used = havok_get_overflow_memory_usage() - g_havok_simulation_island_cleanup_globals.collide_starting_overflow_memory_level;
	if (overflow_memory_used != 0)
	{
		reinterpret_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup = true;
		g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = true;
	}
}

void __cdecl havok_notify_simulation_island_merge_start(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 218, g_havok_simulation_island_cleanup_globals.merging_simulation_island==NULL);
	g_havok_simulation_island_cleanup_globals.merging_simulation_island = simulation_island;
	g_havok_simulation_island_cleanup_globals.merge_starting_overflow_memory_level = havok_get_overflow_memory_usage();
}

void __cdecl havok_notify_simulation_island_merge_end(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 229, g_havok_simulation_island_cleanup_globals.merging_simulation_island==simulation_island);
	g_havok_simulation_island_cleanup_globals.merging_simulation_island = NULL;

	unsigned long overflow_memory_used = havok_get_overflow_memory_usage() - g_havok_simulation_island_cleanup_globals.merge_starting_overflow_memory_level;
	if (overflow_memory_used != 0)
	{
		reinterpret_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup = true;
		g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = true;
	}
}

void havok_simulation_island_cleanup_resources_dispose_from_old_structure_bsp()
{
	g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = false;
}

void havok_memory_cleanup_dispose_agent_cleanup_listener(hkIslandActivationListener *agent_cleanup_listener)
{
	match_assert(THIS_FILE, 417, agent_cleanup_listener!=NULL);

	delete agent_cleanup_listener;
}
