/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/cl_engine.h"
#include "ai/cs_scenario_definitions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

#ifdef TAG_BUILD

GLOBAL_TAG_BLOCK(cs_point_block, 20, sizeof(cs_point), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_long_integer, "surface index" },
	{ _field_real_euler_angles2d, "facing direction" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(cs_point_set_block, 200, sizeof(cs_point_set), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	FIELD_PAD(4),
	FIELD_PAD(44),
	{ _field_block, "points", &cs_point_block },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(cs_script_data_block, 1, sizeof(cs_script_data), NULL, NULL, NULL)
{
	{ _field_block, "point sets", &cs_point_set_block },
	FIELD_PAD(120),
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

short cs_point_set_index_by_name(char const *name)
{
	scenario *global_scenario = global_scenario_get();
	short result = NONE;

	if (global_scenario->cs_script_data.count > 0)
	{
		cs_script_data *pdata = TAG_BLOCK_GET_ELEMENT(&global_scenario->cs_script_data, 0, cs_script_data);
		for (short c = 0; c < pdata->point_sets.count; c++)
		{
			cs_point_set *pset = TAG_BLOCK_GET_ELEMENT(&pdata->point_sets, c, cs_point_set);
			if (csstricmp(pset->name, name) == 0)
			{
				result = c;
				break;
			}
		}
	}

	return result;
}

short cs_point_index_by_name(cs_point_set *pset, char const *name)
{
	short result = NONE;

	for (short c = 0; c < pset->point_data.count; c++)
	{
		cs_point *point = TAG_BLOCK_GET_ELEMENT(&pset->point_data, c, cs_point);
		if (csstricmp(point->name, name) == 0)
		{
			result = c;
			break;
		}
	}

	return result;
}
