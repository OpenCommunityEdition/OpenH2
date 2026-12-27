#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_orders.h"
#include "ai/firing_positions.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\zone.cpp"

/* ---------- globals */

zone_area_ref ZONE_AREA_REF_NONE = { NONE, NONE };

/* ---------- public code */

zone_definition *zone_definition_get(long index)
{
	zone_definition *result = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(index), zone_definition);

	return result;
}




bool zone_in_structure_bsp(long zone_index, structure_bsp *structure_bsp)
{
	zone_definition *zone_def = zone_definition_get(zone_index);
	real_point3d adjusted_position;
	short count = 0;

	match_assert(THIS_FILE, 512, zone_def);

	for (short c = 0; c < zone_def->firing_points.count; c++)
	{
		real_point3d world_position;
		firing_position_definition *fp_def = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, c, firing_position_definition);

		ai_point_get_position(&fp_def->position, &world_position);
		point_from_line3d(&world_position, global_up3d, 0.05f, &adjusted_position);

		if (bsp3d_test_point(
			&(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 523, structure_bsp)->collision_bsp, 0, collision_bsp))->bsp3d,
			0,
			&adjusted_position) != NONE)
		{
			count++;
		}
	}

	return 2 * count > zone_def->firing_points.count;
}
