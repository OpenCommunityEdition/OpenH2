/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/cl_engine.h"
#include "ai/cs_scenario_definitions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\ai\\cs_scenario_definitions.cpp"

#define MAXIMUM_POINT_SETS_PER_MAP 200
#define MAXIMUM_POINTS_PER_SET 20

enum
{
	NUMBER_OF_CS_POINT_SET_FLAGS = 2
};

/* ---------- structures */

struct cs_point_v1
{
	char name[32];
	real_point3d position;
	long surface_index;
	real_euler_angles2d facing;
};

struct cs_point_set_v1
{
	char name[32];
	long pad1;
	long pad2[11];
	tag_block point_data;
	long pad3[12];
};

/* ---------- prototypes */

bool load_old_cs_point(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address);
bool load_old_cs_point_set(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address);

/* ---------- globals */

extern tag_block_definition scenario_structure_bsp_reference_block;

tag_field cs_point_fields_v1[] =
{
	{ _field_string, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_long_integer, "surface index" },
	{ _field_real_euler_angles2d, "facing direction" },
	FIELD_TERMINATOR
};

tag_field cs_point_fields_v2[] =
{
	{ _field_string, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_long_integer, "surface index" },
	{ _field_real_euler_angles2d, "facing direction" },
	FIELD_TERMINATOR
};

static tag_field_set cs_point_field_sets[] =
{
	TAG_FIELD_SET(cs_point_fields_v1, 0, load_old_cs_point, sizeof(cs_point_v1)),
	TAG_FIELD_SET(cs_point_fields_v2, 0, NULL, sizeof(struct cs_point))
};

TAG_BLOCK_WITH_FIELD_SETS(cs_point_block, "cs_point_block", 20, cs_point_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(cs_point_set_flags, NUMBER_OF_CS_POINT_SET_FLAGS)
{
	"manual reference frame",
	"turret deployment"
};

tag_field cs_point_set_fields_v1[] =
{
	{ _field_string, "name^" },
	FIELD_PAD(4),
	FIELD_PAD(44),
	{ _field_block, "points", &cs_point_block },
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

tag_field cs_point_set_fields_v2[] =
{
	{ _field_string, "name^" },
	{ _field_block, "points", &cs_point_block },
	{ _field_short_block_index, "bsp index", &scenario_structure_bsp_reference_block },
	{ _field_short_integer, "manual reference frame" },
	{ _field_long_flags, "flags", &cs_point_set_flags },
	FIELD_TERMINATOR
};

static tag_field_set cs_point_set_field_sets[] =
{
	TAG_FIELD_SET(cs_point_set_fields_v1, 0, load_old_cs_point_set, sizeof(cs_point_set_v1)),
	TAG_FIELD_SET(cs_point_set_fields_v2, 0, NULL, sizeof(struct cs_point_set))
};

TAG_BLOCK_WITH_FIELD_SETS(cs_point_set_block, "cs_point_set_block", 200, cs_point_set_field_sets, NULL, NULL, NULL, NULL);

GLOBAL_TAG_BLOCK(cs_script_data_block, 1, sizeof(struct cs_script_data), NULL, NULL, NULL)
{
	{ _field_block, "point sets", &cs_point_set_block },
	FIELD_PAD(120),
	FIELD_TERMINATOR
};

/* ---------- code */

bool load_old_cs_point(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
{
	if (version == 0 && old_size == sizeof(cs_point_v1))
	{
		cs_point_v1 *old_point = (cs_point_v1 *)old_address;
		cs_point *new_point = (cs_point *)new_address;

		new_point->facing = old_point->facing;
		strncpy_debug(new_point->name, old_point->name, sizeof(new_point->name));
		new_point->sector_index = old_point->surface_index;
		new_point->position.point = old_point->position;
		new_point->position.reference_frame = NONE;

		return true;
	}
	else
	{
		match_assert(THIS_FILE, 39, 0);
		return false;
	}
}

bool load_old_cs_point_set(unsigned long version, tag_field const *old_fields, long old_count, long old_size, void *old_address, tag_field const *new_fields, long new_count, long new_size, void *new_address)
{
	if (version == 0 && old_size == sizeof(cs_point_set_v1))
	{
		cs_point_set_v1 *old_set = (cs_point_set_v1 *)old_address;
		cs_point_set *new_set = (cs_point_set *)new_address;

		csstrnzcpy(new_set->name, old_set->name, sizeof(new_set->name));
		tag_block_move(&new_set->point_data, &old_set->point_data);
		new_set->manual_bsp_index = NONE;

		return true;
	}
	else
	{
		match_assert(THIS_FILE, 103, 0);
		return false;
	}
}

#endif // TAG_BUILD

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
