/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/firing_positions.h"
#include "ai/zone.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: the active scenario supplies the AI definitions. */
#include "cache/cache_files.h"
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif

#include <string.h>

/* ---------- globals */

zone_area_ref ZONE_AREA_REF_NONE = { NONE, NONE };

/* ---------- public code */

void zones_initialize_for_new_map(void)
{
}

bool zone_in_structure_bsp(long zone_index, structure_bsp *structure_bsp)
{
	zone_definition *zone_def = zone_definition_get(zone_index);
	real_point3d adjusted_position;
	short count = 0;

	for (short c = 0; c < zone_def->firing_points.count; c++)
	{
		real_point3d world_position;
		firing_position_definition *fp_def = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, c, firing_position_definition);

		ai_point_get_position(&fp_def->position, &world_position);
		point_from_line3d(&world_position, global_up3d, 0.05f, &adjusted_position);

		if (bsp3d_test_point(
			&(TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, collision_bsp))->bsp3d,
			0,
			&adjusted_position) != NONE)
		{
			count++;
		}
	}

	return 2 * count > zone_def->firing_points.count;
}

long zone_get_by_name(char const *zone_name)
{
	long zone_index = NONE;
	scenario *scenario = global_scenario_get();

	if (scenario != NULL)
	{
		for (long current_index = 0; current_index < scenario->ai_zones.count; current_index++)
		{
			zone_definition *zone_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, current_index, struct zone_definition);

			if (_strnicmp(zone_definition->name, zone_name, sizeof(zone_definition->name)) == 0)
			{
				zone_index = current_index;
				break;
			}
		}
	}

	return zone_index;
}

zone_definition *zone_definition_get(long index)
{
#ifdef OPENH2_NATIVE
	/* port: preserve datum decoding and check both arrays used in the area walk. */
	tag_block const &zones = global_scenario_get()->ai_zones;
	if (zones.count > SHORT_MAX || !cache_file_tag_block_valid<zone_definition>(zones) ||
		DATUM_INDEX_TO_ABSOLUTE_INDEX(index) >= zones.count)
		throw std::runtime_error("Invalid AI zone");
#endif
	zone_definition *result = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(index), zone_definition);
#ifdef OPENH2_NATIVE
	/* port: the AI uses short area indices and a fixed set of firing positions. */
	if (result->areas.count > SHORT_MAX || !cache_file_tag_block_valid<area_definition>(result->areas) ||
		result->firing_points.count > MAXIMUM_FIRING_POSITIONS_PER_ZONE ||
		!cache_file_tag_block_valid<firing_position_definition>(result->firing_points))
		throw std::runtime_error("Invalid AI zone definitions");
#endif

	return result;
}
