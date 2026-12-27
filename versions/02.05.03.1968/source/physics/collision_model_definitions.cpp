/* ---------- headers */

#include "cseries/cseries.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\collision_model_definitions.cpp"

/* ---------- types */

/* The damage resistance moved into the model. */
struct collision_model_definition_v1
{
	byte damage_resistance[600];
	long pad;
	tag_block errors;
	tag_block materials;
	tag_block regions;
	tag_block pathfinding_spheres;
	tag_block nodes;
};

/* ---------- prototypes */

static bool collision_model_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool collision_model_postprocess(long tag_index, bool for_editing);

/* ---------- damage resistance */

GLOBAL_TAG_STRUCT(OLD_global_damage_resistance_struct, 'DREZ', "", 600)
{
	FIELD_PAD(600),
	FIELD_TERMINATOR
};

/* ---------- materials */

TAG_BLOCK_NAMED(collision_model_material_block, "material", MAXIMUM_MATERIALS_PER_MODEL, sizeof(collision_model_material), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	FIELD_TERMINATOR
};

/* ---------- regions */

TAG_BLOCK_NAMED(collision_model_bsp_block, "bsp", MAXIMUM_BSPS_PER_COLLISION_REGION, sizeof(collision_model_bsp), NULL, NULL, NULL)
{
	{ _field_short_integer, "node index*" },
	FIELD_PAD(2),
	FIELD_PAD(16),
	{ _field_struct, "bsp*", &global_collision_bsp_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(collision_model_permutation_block, "permutation", MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, sizeof(collision_model_permutation), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	FIELD_PAD(24),
	{ _field_block, "bsps*", &collision_model_bsp_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(collision_model_region_block, "region", MAXIMUM_REGIONS_PER_MODEL, sizeof(collision_model_region), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_block, "permutations*", &collision_model_permutation_block },
	FIELD_TERMINATOR
};

/* ---------- nodes */

TAG_BLOCK_NAMED(collision_model_node_block, "node", MAXIMUM_NODES_PER_MODEL, sizeof(collision_model_node), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^*" },
	FIELD_PAD(2),
	{ _field_short_block_index, "parent node*", &collision_model_node_block },
	{ _field_short_block_index, "next sibling node*", &collision_model_node_block },
	{ _field_short_block_index, "first child node*", &collision_model_node_block },
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

/* ---------- pathfinding spheres */

TAG_BLOCK_NAMED(collision_model_pathfinding_sphere_block, "sphere", MAXIMUM_PATHFINDING_SPHERES_PER_COLLISION_MODEL, sizeof(collision_model_pathfinding_sphere), NULL, NULL, NULL)
{
	{ _field_short_block_index, "node*", &collision_model_node_block },
	FIELD_PAD(2),
	FIELD_PAD(12),
	{ _field_real_point3d, "center*" },
	{ _field_real, "radius*" },
	FIELD_TERMINATOR
};

/* ---------- collision model */

tag_field collision_model_fields_v1[] =
{
	{ _field_struct, "OLD damage resistance", &OLD_global_damage_resistance_struct },
	FIELD_PAD(4),
	{ _field_block, "errors*", &global_error_report_categories_block },
	{ _field_block, "materials*", &collision_model_material_block },
	{ _field_block, "regions*", &collision_model_region_block },
	{ _field_block, "pathfinding spheres*", &collision_model_pathfinding_sphere_block },
	{ _field_block, "nodes*", &collision_model_node_block },
	FIELD_TERMINATOR
};

tag_field collision_model_fields_current[] =
{
	{ _field_block, "import info*", &global_tag_import_info_block },
	{ _field_block, "errors*", &global_error_report_categories_block },
	FIELD_PAD(128),
	{ _field_block, "materials*", &collision_model_material_block },
	{ _field_block, "regions*", &collision_model_region_block },
	{ _field_block, "pathfinding spheres*", &collision_model_pathfinding_sphere_block },
	{ _field_block, "nodes*", &collision_model_node_block },
	FIELD_TERMINATOR
};

static tag_field_set collision_model_field_sets[] =
{
	TAG_FIELD_SET(collision_model_fields_v1, 0, collision_model_convert_v1, sizeof(collision_model_definition_v1)),
	TAG_FIELD_SET(collision_model_fields_current, 0, NULL, sizeof(collision_model_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(collision_model_block, "collision_model", 1, collision_model_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(collision_model, COLLISION_MODEL_DEFINITION_TAG, 10, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, collision_model_postprocess, collision_model_block);

/* ---------- code */

static bool collision_model_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	collision_model_definition_v1 *old_collision_model = (collision_model_definition_v1 *)old_elements;
	collision_model_definition *new_collision_model = (collision_model_definition *)new_elements;

	match_assert(THIS_FILE, 110, old_count==1);
	match_assert(THIS_FILE, 111, new_count==1);
	match_assert(THIS_FILE, 114, version==0);
	match_assert(THIS_FILE, 115, old_element_size==sizeof(collision_model_definition_v1));
	match_assert(THIS_FILE, 116, new_element_size==sizeof(collision_model_definition));

	csmemcpy(&new_collision_model->errors, &old_collision_model->errors, sizeof(tag_block));
	csmemcpy(&new_collision_model->materials, &old_collision_model->materials, sizeof(tag_block));
	csmemcpy(&new_collision_model->regions, &old_collision_model->regions, sizeof(tag_block));
	csmemcpy(&new_collision_model->pathfinding_spheres, &old_collision_model->pathfinding_spheres, sizeof(tag_block));
	csmemcpy(&new_collision_model->nodes, &old_collision_model->nodes, sizeof(tag_block));

	return true;
}

static bool collision_model_postprocess(long tag_index, bool for_editing)
{
	collision_model_definition *collision_model = collision_model_definition_get(tag_index);

	if (!for_editing && collision_model->import_info.count > 0)
	{
		tag_block_resize(&collision_model->import_info, 0);
	}

	return true;
}

#endif // TAG_BUILD
