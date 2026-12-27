#ifndef __HAVOK_SIMULATION_ISLAND_H__
#define __HAVOK_SIMULATION_ISLAND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_referenced_object.h"

#include <hkbase/hkBase.h>
#include <hkdynamics2/world/hkSimulationIsland.h>

/* ---------- constants */

enum e_havok_simulation_island_flags
{
	_havok_simulation_island_object_activated_bit = 0,
	_havok_simulation_island_object_deactivated_bit,

	k_havok_simulation_island_flags_count
};

/* ---------- types */

/* Bungie's copy of the SDK has these members at the end of hkSimulationIsland. */
struct s_havok_simulation_island :
	public hkSimulationIsland
{
	long flags_update_time;
	short flags;
	bool requires_cleanup;
};

#endif // __HAVOK_SIMULATION_ISLAND_H__
