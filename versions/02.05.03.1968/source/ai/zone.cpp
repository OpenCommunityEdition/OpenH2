/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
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

#define THIS_FILE "\\prophets\\source\\ai\\Zone.cpp"

/* ---------- types */

#ifdef TAG_BUILD
struct zone_definition_v1
{
	char name[32];
	unsigned long flags;
	short manual_structure_bsp_reference_index;
	short pad26;
	unsigned long unused28[10];
	tag_block firing_points;                      /* firing_position_definition */
	tag_block player_starting_locations;
	tag_block areas;                              /* area_definition */
	tag_block orders;
	tag_block actor_starting_locations;
	unsigned long unused8C[22];
};
#endif

/* ---------- globals */

zone_area_ref ZONE_AREA_REF_NONE = { NONE, NONE };

/* ---------- tag definitions */

#ifdef TAG_BUILD

static int fp_qsort(void const *a, void const *b);
static bool translate_zones_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool zone_postprocess(long tag_index, void *element, bool for_editing);

GLOBAL_TAG_BLOCK(areas_block, 64, sizeof(area_definition), NULL, NULL, NULL)
{
	{ _field_string, "name^`" },
	FIELD_PAD(32),
	FIELD_SKIP(16),
	FIELD_SKIP(4),
	FIELD_PAD(64),
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

TAG_FLAGS(zone_flags, NUMBER_OF_ZONE_FLAGS)
{
	"manual bsp index"
};

tag_field zone_v1[] =
{
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &zone_flags },
	{ _field_short_integer, "manual bsp index" },
	FIELD_PAD(2),
	FIELD_PAD(40),
	{ _field_block, "firing positions", &firing_positions_block },
	{ _field_block, "player starting locations", &scenario_players_block },
	{ _field_block, "areas", &areas_block },
	{ _field_block, "orders", &orders_block },
	{ _field_block, "starting locations", &actor_starting_locations_block },
	FIELD_PAD(88),
	FIELD_TERMINATOR
};

tag_field zone_v2[] =
{
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &zone_flags },
	{ _field_short_integer, "manual bsp index" },
	FIELD_PAD(2),
	FIELD_PAD(24),
	{ _field_block, "firing positions", &firing_positions_block },
	{ _field_block, "areas", &areas_block },
	FIELD_TERMINATOR
};

static tag_field_set zone_field_sets[] =
{
	TAG_FIELD_SET(zone_v1, 0, translate_zones_v1_v2, sizeof(zone_definition_v1)),
	TAG_FIELD_SET(zone_v2, 0, NULL, sizeof(zone_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(zone_block, "zone_block", 128, zone_field_sets, zone_postprocess, NULL, NULL, NULL);

#endif

/* ---------- code */

#ifdef TAG_BUILD

static bool translate_zones_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	zone_definition_v1 *old_zone = (zone_definition_v1 *)old_elements;
	zone_definition *new_zone = (zone_definition *)new_elements;

	if (version != 0 || old_element_size != sizeof(zone_definition_v1))
	{
		match_assert(THIS_FILE, 73, 0);
		return false;
	}

	tag_block_delete_all_elements(&old_zone->orders);
	tag_block_delete_all_elements(&old_zone->player_starting_locations);
	tag_block_delete_all_elements(&old_zone->actor_starting_locations);

	strcpy(new_zone->name, old_zone->name);
	new_zone->firing_points = old_zone->firing_points;
	new_zone->areas = old_zone->areas;

	return true;
}

static int fp_qsort(void const *a, void const *b)
{
	firing_position_definition const *fp0 = (firing_position_definition const *)a;
	firing_position_definition const *fp1 = (firing_position_definition const *)b;

	if (fp0->area_index > fp1->area_index)
	{
		return 1;
	}
	else if (fp0->area_index < fp1->area_index)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

static bool zone_postprocess(long tag_index, void *element, bool for_editing)
{
	zone_definition *zone = (zone_definition *)element;
	short c;
	short area_index;

	/* the firing positions of an area follow each other */
	qsort(zone->firing_points.address, zone->firing_points.count, sizeof(firing_position_definition), fp_qsort);

	if (zone->firing_points.count > 1)
	{
		firing_position_definition *fp_prev = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, 0, firing_position_definition);

		for (c = 1; c < zone->firing_points.count; c++)
		{
			firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, c, firing_position_definition);

			match_assert(THIS_FILE, 191, fp->area_index >= fp_prev->area_index);
			fp_prev = fp;
		}
	}

	for (c = 0; c < zone->areas.count; c++)
	{
		area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, c, area_definition);

		area->starting_index = NONE;
		area->count = 0;
	}

	if (zone->firing_points.count > 0)
	{
		short fp_index;
		short next_area_index;
		short current_area_index;
		area_definition *area;
		firing_position_definition *fp;

		fp_index = 0;
		fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, 0, firing_position_definition);
		next_area_index = fp->area_index;
		current_area_index = next_area_index;
		if (zone->areas.count > 0 && next_area_index >= 0)
		{
			area = TAG_BLOCK_GET_ELEMENT(&zone->areas, next_area_index, area_definition);
			area->starting_index = 0;
		}
		else
		{
			area = NULL;
		}

		while (true)
		{
			do
			{
				fp_index++;
				if (fp_index >= zone->firing_points.count)
				{
					break;
				}
				firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

				next_area_index = fp->area_index;
			} while (next_area_index == current_area_index);

			if (area != NULL)
			{
				area->count = fp_index - area->starting_index;
			}

			if (fp_index >= zone->firing_points.count)
			{
				break;
			}

			if (next_area_index < zone->areas.count && next_area_index >= 0)
			{
				area = TAG_BLOCK_GET_ELEMENT(&zone->areas, next_area_index, area_definition);
				area->starting_index = fp_index;
			}
			else
			{
				area = NULL;
			}
			current_area_index = next_area_index;
		}
	}

	for (area_index = 0; area_index < zone->areas.count; area_index++)
	{
		area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);

		if (area->count > 0)
		{
			short fp_index;
			real scale;

			area->mean_point = *global_origin3d;
			area->std_dev = 0.0f;

			for (fp_index = area->starting_index; fp_index < area->count + area->starting_index; fp_index++)
			{
				firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

				real_vector3d const *position = (real_vector3d const *)&fp->position;

				add_vectors3d(position, (real_vector3d *)&area->mean_point, (real_vector3d *)&area->mean_point);
			}
			scale = 1.0f / area->count;
			scale_vector3d((real_vector3d *)&area->mean_point, scale, (real_vector3d *)&area->mean_point);

			for (fp_index = area->starting_index; fp_index < area->count + area->starting_index; fp_index++)
			{
				firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

				real distance_squared = distance_squared3d(&fp->position, &area->mean_point);

				area->std_dev += distance_squared;
			}
			area->std_dev = square_root(area->std_dev / area->count);
		}
		else
		{
			area->mean_point = *global_origin3d;
			area->std_dev = 0.0f;
		}
	}

	return true;
}

#endif

void zones_initialize_for_new_map(void)
{
	scenario *scenario = global_scenario_get();

	for (short zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
	{
		zone_definition *zone_def = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);

		for (short fp_index = 0; fp_index < zone_def->firing_points.count; fp_index++)
		{
			firing_position_definition *fp_def = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, fp_index, firing_position_definition);

			fp_def->owner_actor_index = NONE;
		}
	}
}

bool zone_in_structure_bsp(long zone_index, structure_bsp *structure_bsp)
{
	zone_definition *zone_def = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(zone_index), zone_definition);
	real_point3d adjusted_position;
	short count = 0;

	for (short c = 0; c < zone_def->firing_points.count; c++)
	{
		firing_position_definition *fp_def = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, c, firing_position_definition);

		point_from_line3d(&fp_def->position, global_up3d, 0.05f, &adjusted_position);

		if (small_bsp3d_test_point(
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
