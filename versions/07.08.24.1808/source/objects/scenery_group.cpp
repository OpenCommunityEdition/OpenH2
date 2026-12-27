/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/collision_model_definitions.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\scenery_group.cpp"

/* scenery_fields_v1 and scenery_fields_v2 */
enum
{
	_old_scenery_pathfinding_dynamic = 0,
	_old_scenery_pathfinding_cut_out,
	_old_scenery_pathfinding_static,
	_old_scenery_pathfinding_none
};

/* scenery_fields_v1 */
enum
{
	_old_scenery_lightmapping_dynamic = 0,
	_old_scenery_lightmapping_per_vertex
};

/* ---------- prototypes */

void collision_model_build_bsp_physics(long collision_model_definition_index, long model_definition_index);

static bool convert_scenery_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_scenery_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool scenery_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

TAG_ENUM(old_scenery_pathfinding_policy_enum, 4)
{
	"Pathfinding DYNAMIC",
	"Pathfinding CUT-OUT",
	"Pathfinding STATIC",
	"Pathfinding NONE"
};

GLOBAL_TAG_ENUM(scenery_pathfinding_policy_enum, NUMBER_OF_SCENERY_PATHFINDING_POLICIES)
{
	"Pathfinding CUT-OUT",
	"Pathfinding STATIC",
	"Pathfinding DYNAMIC",
	"Pathfinding NONE"
};

TAG_ENUM(old_scenery_lightmapping_policy_enum, 2)
{
	"Dynamic",
	"Per-Vertex"
};

TAG_ENUM(scenery_lightmapping_policy_enum, 3)
{
	"Per-Vertex",
	"Per-Pixel (not implemented)",
	"Dynamic"
};

TAG_FLAGS(scenery_flags, 1)
{
	"physically simulates#stimulates?"
};

static tag_field scenery_fields_v1[] =
{
	{ _field_enum, "pathfinding policy", &old_scenery_pathfinding_policy_enum },
	{ _field_word_flags, "flags", &scenery_flags },
	{ _field_enum, "lightmapping policy", &old_scenery_lightmapping_policy_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(120),
	FIELD_TERMINATOR
};

static tag_field scenery_fields_v2[] =
{
	FIELD_EXPLANATION("Pathfinding", "Indicate whether, by default, we should create pathfinding data for this type of scenery"),
	{ _field_enum, "pathfinding policy", &old_scenery_pathfinding_policy_enum },
	{ _field_word_flags, "flags", &scenery_flags },
	FIELD_EXPLANATION("Lightmapping", "Indicate whether, by default, how we should lightmap this type of scenery"),
	{ _field_enum, "lightmapping policy", &scenery_lightmapping_policy_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(120),
	FIELD_TERMINATOR
};

static tag_field scenery_fields_v3[] =
{
	FIELD_EXPLANATION("Pathfinding", "Indicate whether, by default, we should create pathfinding data for this type of scenery"),
	{ _field_enum, "pathfinding policy", &scenery_pathfinding_policy_enum },
	{ _field_word_flags, "flags", &scenery_flags },
	FIELD_EXPLANATION("Lightmapping", "Indicate whether, by default, how we should lightmap this type of scenery"),
	{ _field_enum, "lightmapping policy", &scenery_lightmapping_policy_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(120),
	FIELD_TERMINATOR
};

static tag_field_set scenery_field_sets[] =
{
	TAG_FIELD_SET_FULL(scenery_fields_v1, 0, convert_scenery_v1, NONE, sizeof(_scenery_definition), 0, 0),
	TAG_FIELD_SET_FULL(scenery_fields_v2, 0, convert_scenery_v2, NONE, sizeof(_scenery_definition), 0, 0),
	TAG_FIELD_SET_FULL(scenery_fields_v3, 0, NULL, NONE, sizeof(_scenery_definition), 0, 0)
};

static TAG_BLOCK_WITH_FIELD_SETS(scenery_block, "scenery", 1, scenery_field_sets, NULL, NULL, NULL, handle_missing_scenery);

TAG_GROUP_WITH_BLOCK(scenery, SCENERY_DEFINITION_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, scenery_postprocess, scenery_block);

/* ---------- code */

static bool convert_scenery_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	scenery_definition const *old_scenery = (scenery_definition const *)old_elements;
	scenery_definition *new_scenery = (scenery_definition *)new_elements;

	new_scenery->object = old_scenery->object;
	new_scenery->scenery.flags = old_scenery->scenery.flags;

	switch (old_scenery->scenery.lightmapping_policy)
	{
	case _old_scenery_lightmapping_dynamic:
		new_scenery->scenery.lightmapping_policy = _scenery_lightmapping_policy_dynamic;
		break;
	case _old_scenery_lightmapping_per_vertex:
		new_scenery->scenery.lightmapping_policy = _scenery_lightmapping_policy_per_vertex;
		break;
	default:
		match_unreachable(THIS_FILE, 151);
		break;
	}

	switch (old_scenery->scenery.pathfinding_policy)
	{
	case _old_scenery_pathfinding_dynamic:
		new_scenery->scenery.pathfinding_policy = _scenery_pathfinding_policy_dynamic;
		break;
	case _old_scenery_pathfinding_cut_out:
		new_scenery->scenery.pathfinding_policy = _scenery_pathfinding_policy_cut_out;
		break;
	case _old_scenery_pathfinding_static:
		new_scenery->scenery.pathfinding_policy = _scenery_pathfinding_policy_static;
		break;
	case _old_scenery_pathfinding_none:
		new_scenery->scenery.pathfinding_policy = _scenery_pathfinding_policy_none;
		break;
	default:
		match_unreachable(THIS_FILE, 169);
		break;
	}

	return true;
}

static bool convert_scenery_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	scenery_definition const *old_scenery = (scenery_definition const *)old_elements;
	scenery_definition *new_scenery = (scenery_definition *)new_elements;

	new_scenery->object = old_scenery->object;
	new_scenery->scenery.flags = old_scenery->scenery.flags;
	new_scenery->scenery.lightmapping_policy = old_scenery->scenery.lightmapping_policy;

	switch (old_scenery->scenery.pathfinding_policy)
	{
	case _old_scenery_pathfinding_dynamic:
		new_scenery->scenery.pathfinding_policy = _scenery_pathfinding_policy_dynamic;
		break;
	case _old_scenery_pathfinding_cut_out:
		new_scenery->scenery.pathfinding_policy = _scenery_pathfinding_policy_cut_out;
		break;
	case _old_scenery_pathfinding_static:
		new_scenery->scenery.pathfinding_policy = _scenery_pathfinding_policy_static;
		break;
	case _old_scenery_pathfinding_none:
		new_scenery->scenery.pathfinding_policy = _scenery_pathfinding_policy_none;
		break;
	default:
		match_unreachable(THIS_FILE, 210);
		break;
	}

	return true;
}

static bool scenery_postprocess(long tag_index, bool for_editing)
{
	scenery_definition const *scenery_definition = (struct scenery_definition const *)tag_get(SCENERY_DEFINITION_TAG, tag_index);
	bool success = true;

	if (!for_editing)
	{
		match_assert(THIS_FILE, 235, scenery_definition);

		if (scenery_definition->object.model.index != NONE)
		{
			s_model_definition const *model = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, scenery_definition->object.model.index);

			if (model->physics_model.index == NONE && model->collision_model.index != NONE)
			{
				collision_model_build_bsp_physics(model->collision_model.index, scenery_definition->object.model.index);
			}
		}
	}

	return success;
}
