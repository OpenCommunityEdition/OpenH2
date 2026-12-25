/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "units/vehicle_definitions.h"

/* ---------- public code */

void vehicle_definition_fixup(long vehicle_definition_index)
{
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle_definition_index);

	havok_vehicle_physics_definition_fixup(&vehicle_definition->vehicle.physics);
}
