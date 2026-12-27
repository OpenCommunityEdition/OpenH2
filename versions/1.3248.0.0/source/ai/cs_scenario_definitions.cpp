#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/cl_engine.h"
#include "ai/cs_scenario_definitions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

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
