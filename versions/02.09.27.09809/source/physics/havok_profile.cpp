/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok.h"
#include "physics/havok_memory_interface.h"
#include "physics/havok_profile.h"
#include "physics/havok_referenced_object.h"

#include <hkbase/hkBase.h>
#include <hkdynamics2/world/hkSimulationIsland.h>
#include <hkdynamics2/world/hkWorld.h>

/* ---------- prototypes */

static void havok_simulation_statistics(long *active_island_count, long *total_island_count, long *active_entity_count, long *total_entity_count);

/* ---------- public code */

void havok_profile_display(char *buffer, long buffer_size)
{
	long active_island_count;
	long total_island_count;
	long active_entity_count;
	long total_entity_count;
	hkMemoryStatistics memory_statistics;

	havok_simulation_statistics(&active_island_count, &total_island_count, &active_entity_count, &total_entity_count);
	hkMemory::getInstance().getStatSynopsis(&memory_statistics);
	csnzappendf(buffer, buffer_size, "%d/%d havok entities (%d/%d islands) (pt%dk pu%dk ot%dk, op%dk t%dk)|n",
		active_entity_count,
		total_entity_count,
		active_island_count,
		total_island_count,
		memory_statistics.m_poolMemoryTotal / 1024,
		memory_statistics.m_poolMemoryUsed / 1024,
		memory_statistics.m_osMemoryTotal / 1024,
		memory_statistics.m_osHighMark / 1024,
		(memory_statistics.m_poolMemoryTotal + memory_statistics.m_osMemoryTotal) / 1024);
}

/* ---------- private code */

static void havok_simulation_statistics(long *active_island_count, long *total_island_count, long *active_entity_count, long *total_entity_count)
{
	*active_island_count = 0;
	*total_island_count = 0;
	*active_entity_count = 0;
	*total_entity_count = 0;

	if (g_havok_world)
	{
		hkArray<hkSimulationIsland *> const &inactive_islands = g_havok_world->getInactiveSimulationIslands();
		hkArray<hkSimulationIsland *> const &active_islands = g_havok_world->getActiveSimulationIslands();
		long inactive_island_count = inactive_islands.getSize();
		long inactive_entity_count = 0;
		long island_index;

		for (island_index = 0; island_index < inactive_island_count; island_index++)
		{
			inactive_entity_count += inactive_islands[island_index]->getEntities().getSize();
		}

		*active_island_count = active_islands.getSize();
		for (island_index = 0; island_index < *active_island_count; island_index++)
		{
			*active_entity_count += active_islands[island_index]->getEntities().getSize();
		}

		*total_island_count = inactive_island_count + *active_island_count;
		*total_entity_count = inactive_entity_count + *active_entity_count;
	}
}
