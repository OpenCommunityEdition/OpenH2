/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_orders.h"
#include "ai/firing_positions.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "architect/h2alang/h2alang.h"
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

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_zone.cpp"

#ifdef TAG_BUILD
enum
{
	_zone_manual_bsp_index_bit = 0,
	NUMBER_OF_ZONE_FLAGS
};
#endif

/* ---------- types */

#ifdef TAG_BUILD

struct area_definition_v1
{
	char name[32];
	unsigned long flags;
	unsigned long unused24[7];
	real_point3d mean_point;
	real std_dev;
	short starting_index;
	short count;
	unsigned long cluster_occupancy_bitvector[BIT_VECTOR_SIZE_IN_LONGS(512)];
	unsigned long unused94[12];
};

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

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool translate_areas_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_zones_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static int __cdecl fp_qsort(void const *a, void const *b);
bool zone_postprocess(long tag_index, void *element, bool for_editing);
#endif

/* ---------- globals */

zone_area_ref ZONE_AREA_REF_NONE = { NONE, NONE };

/* ---------- tag definitions */

#ifdef TAG_BUILD

enum
{
	k_max_flight_references_per_area = 10
};

struct flight_hint_reference
{
	short flight_hint_index;
	short point_index;
};

extern tag_block_definition actor_starting_locations_block;
extern tag_block_definition firing_positions_block;
extern tag_block_definition orders_block;
extern tag_block_definition scenario_players_block;
extern tag_block_definition scenario_structure_bsp_reference_block;

TAG_BLOCK(flight_reference_block, k_max_flight_references_per_area, sizeof(struct flight_hint_reference), NULL, NULL, NULL)
{
	{ _field_short_integer, "flight hint index" },
	{ _field_short_integer, "poit index" },
	FIELD_TERMINATOR
};

TAG_FLAGS(area_flags, k_area_flags_count)
{
	"vehicle area",
	"perch",
	"manual reference frame"
};

static tag_field area_fields_v1[] =
{
	{ _field_string, "name^`" },
	{ _field_long_flags, "area flags", &area_flags },
	FIELD_PAD(28),
	FIELD_SKIP(16),
	FIELD_SKIP(4),
	FIELD_PAD(64),
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

static tag_field area_fields_v2[] =
{
	{ _field_string, "name^`" },
	{ _field_long_flags, "area flags", &area_flags },
	FIELD_SKIP(20),
	FIELD_SKIP(4),
	FIELD_PAD(64),
	{ _field_short_integer, "manual reference frame" },
	FIELD_PAD(2),
	{ _field_block, "flight_hints", &flight_reference_block },
	FIELD_TERMINATOR
};

static tag_field_set areas_field_sets[] =
{
	TAG_FIELD_SET(area_fields_v1, 0, translate_areas_v1_v2, sizeof(area_definition_v1)),
	TAG_FIELD_SET(area_fields_v2, 0, NULL, sizeof(struct area_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(areas_block, "areas_block", 64, areas_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(zone_flags, NUMBER_OF_ZONE_FLAGS)
{
	"manual bsp index"
};

static tag_field zone_v1[] =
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

static tag_field zone_v2[] =
{
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &zone_flags },
	{ _field_short_block_index, "manual bsp", &scenario_structure_bsp_reference_block },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(24),
	{ _field_block, "firing positions", &firing_positions_block },
	{ _field_block, "areas", &areas_block },
	FIELD_TERMINATOR
};

static tag_field_set zone_field_sets[] =
{
	TAG_FIELD_SET(zone_v1, 0, translate_zones_v1_v2, sizeof(zone_definition_v1)),
	TAG_FIELD_SET(zone_v2, 0, NULL, sizeof(struct zone_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(zone_block, "zone_block", 128, zone_field_sets, zone_postprocess, NULL, NULL, NULL);

#endif

/* ---------- private code */

#ifdef TAG_BUILD

static bool translate_areas_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(area_definition_v1))
	{
		match_assert(THIS_FILE, 76, 0);

		return false;
	}

	area_definition_v1 *old_area = (area_definition_v1 *)old_elements;
	area_definition *new_area = (area_definition *)new_elements;

	if (!valid_real(old_area->std_dev))
	{
		return false;
	}

	new_area->mean_point.point = old_area->mean_point;
	new_area->mean_point.reference_frame = NONE;
	new_area->flags = old_area->flags;
	new_area->starting_index = old_area->starting_index;
	new_area->count = old_area->count;
	new_area->std_dev = old_area->std_dev;
	csstrnzcpy(new_area->name, old_area->name, sizeof(new_area->name));
	csmemcpy(new_area->cluster_occupancy_bitvector, old_area->cluster_occupancy_bitvector, sizeof(new_area->cluster_occupancy_bitvector));

	return true;
}

static bool translate_zones_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0 || old_element_size != sizeof(zone_definition_v1))
	{
		match_assert(THIS_FILE, 187, 0);

		return false;
	}

	zone_definition_v1 *old_zone = (zone_definition_v1 *)old_elements;
	zone_definition *new_zone = (zone_definition *)new_elements;

	tag_block_delete_all_elements(&old_zone->orders);
	tag_block_delete_all_elements(&old_zone->player_starting_locations);
	tag_block_delete_all_elements(&old_zone->actor_starting_locations);

	csstrnzcpy(new_zone->name, old_zone->name, sizeof(new_zone->name));
	new_zone->firing_points = old_zone->firing_points;
	new_zone->areas = old_zone->areas;

	return true;
}

bool zone_postprocess(long tag_index, void *element, bool for_editing)
{
	zone_definition *zone = (zone_definition *)element;
	short area_index;
	area_definition *area;

	/* the firing positions of an area follow each other */
	qsort(tag_block_get_address(&zone->firing_points), zone->firing_points.count, sizeof(firing_position_definition), fp_qsort);

	if (zone->firing_points.count > 1)
	{
		firing_position_definition *fp_prev = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, 0, firing_position_definition);

		for (short c = 1; c < zone->firing_points.count; c++)
		{
			firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, c, firing_position_definition);

			match_assert(THIS_FILE, 305, fp->area_index >= fp_prev->area_index);
			fp_prev = fp;
		}
	}

	for (area_index = 0; area_index < zone->areas.count; area_index++)
	{
		area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
		area->starting_index = NONE;
		area->count = 0;
	}

	if (zone->firing_points.count > 0)
	{
		short fp_index = 0;
		firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);
		area_index = fp->area_index;
		short current_area_index = area_index;
		area_definition *current_area = NULL;

		if (zone->areas.count > 0 && area_index >= 0)
		{
			if (area_index >= zone->areas.count)
			{
				return false;
			}

			current_area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
			current_area->starting_index = fp_index;
		}
		else
		{
			current_area = NULL;
		}

		while (true)
		{
			while (area_index == current_area_index)
			{
				fp_index++;
				if (fp_index < zone->firing_points.count)
				{
					fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);
					area_index = fp->area_index;
				}
				else
				{
					break;
				}
			}

			if (current_area != NULL)
			{
				current_area->count = fp_index - current_area->starting_index;
			}

			if (fp_index < zone->firing_points.count)
			{
				if (area_index < zone->areas.count && area_index >= 0)
				{
					current_area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
					current_area->starting_index = fp_index;
				}
				else
				{
					current_area = NULL;
				}
				current_area_index = area_index;
			}
			else
			{
				break;
			}
		}
	}

	for (area_index = 0; area_index < zone->areas.count; area_index++)
	{
		area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);

		if (area->count > 0)
		{
			short reference_frame = NONE;
			real_point3d mean_position = *global_origin3d;

			if (zone->firing_points.count > 0)
			{
				bool multiple_reference_frames = false;
				firing_position_definition *first_fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, area->starting_index, firing_position_definition);
				short count = 0;

				reference_frame = first_fp->position.reference_frame;

				for (long fp_index = area->starting_index; fp_index < area->starting_index + area->count; fp_index++)
				{
					firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

					if (fp->position.reference_frame == reference_frame)
					{
						add_vectors3d((real_vector3d *)&fp->position.point, (real_vector3d *)&mean_position, (real_vector3d *)&mean_position);
						count++;
					}
					else
					{
						multiple_reference_frames = true;
					}
				}

				if (count > 0)
				{
					scale_vector3d((real_vector3d *)&mean_position, 1.0f / count, (real_vector3d *)&mean_position);
					area->std_dev = 0.0f;

					for (long fp_index = area->starting_index; fp_index < area->starting_index + area->count; fp_index++)
					{
						firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

						if (fp->position.reference_frame == reference_frame)
						{
							area->std_dev += distance_squared3d(&fp->position.point, &mean_position);
						}
					}

					area->std_dev = square_root(area->std_dev / count);
				}
				else
				{
					area->std_dev = 0.0f;
				}

				if (multiple_reference_frames)
				{
					/* "AI WARNING: zone %s area #%d (%s) spans multiple reference frames" in 2004 */
					error(
						_error_category_design,
						_error_silent,
						c_string_resource(2262).c_str(),
						c_string_converter(zone->name).get_wide(),
						area_index,
						c_string_converter(area->name).get_wide());
				}
			}
			else
			{
				area->std_dev = 0.0f;
			}

			area->mean_point.point = mean_position;
			area->mean_point.reference_frame = reference_frame;
		}
		else
		{
			area->mean_point.point = *global_origin3d;
			area->mean_point.reference_frame = NONE;
			area->std_dev = 0.0f;
		}
	}

	return true;
}

static int __cdecl fp_qsort(void const *a, void const *b)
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

#endif

/* ---------- public code */

void zones_initialize_for_new_map(void)
{
}

/* the tools of 2007 do not look at the firing positions */
bool zone_in_structure_bsp(long zone_index, structure_bsp *structure_bsp)
{
	return true;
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
	zone_definition *result = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(index), zone_definition);

	return result;
}
