#ifndef __HAVOK_MEMORY_CLEANUP_H__
#define __HAVOK_MEMORY_CLEANUP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class hkIslandActivationListener;

/* ---------- prototypes */

void havok_simulation_island_cleanup_resources_dispose_from_old_structure_bsp();
void havok_simulation_island_cleanup_resources();
hkIslandActivationListener *havok_memory_cleanup_initialize_agent_cleanup_listener();
void havok_memory_cleanup_dispose_agent_cleanup_listener(hkIslandActivationListener *agent_cleanup_listener);

#endif // __HAVOK_MEMORY_CLEANUP_H__
