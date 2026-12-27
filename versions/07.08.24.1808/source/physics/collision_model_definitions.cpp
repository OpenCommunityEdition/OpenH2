/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#endif
#include "memory/static_arrays.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_bsp_physics_definitions.h"
#include "physics/collision_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "tag_files/tag_import_definitions.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\physics\\collision_model_definitions.cpp"

#ifdef TAG_BUILD

/* ---------- structures */

/* The damage resistance moved into the model. */
struct OLD_damage_resistance
{
	byte unknown[600];
};

struct collision_model_definition_v0
{
	OLD_damage_resistance damage_resistance;
	long pad;
	tag_block errors;
	tag_block materials;
	tag_block regions;
	tag_block pathfinding_spheres;
	tag_block nodes;
};

struct collision_model_permutation_v0
{
	string_id name;
	byte pad0[24];
	tag_block bsps;
	tag_block bsp_physics;
	byte pad1[44];
};

struct collision_model_node_v0
{
	string_id name;
	short pad0;
	short parent_node_index;
	short next_sibling_node_index;
	short first_child_node_index;
	byte pad1[24];
};

/* ---------- prototypes */

static bool collision_model_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool collision_model_permutation_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool collision_model_node_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool collision_model_postprocess(long tag_index, bool for_editing);

/* ---------- definitions */

GLOBAL_TAG_STRUCT(OLD_global_damage_resistance_struct, 'DREZ', "", sizeof(struct OLD_damage_resistance))
{
	FIELD_PAD(600),
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(collision_model_material_block, "material", MAXIMUM_MATERIALS_PER_MODEL, sizeof(struct collision_model_material), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(collision_model_bsp_block, "bsp", MAXIMUM_BSPS_PER_COLLISION_REGION, sizeof(struct collision_model_bsp), NULL, NULL, NULL)
{
	{ _field_short_integer, "node index*" },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(16),
	{ _field_struct, "bsp*", &global_collision_bsp_struct },
	FIELD_TERMINATOR
};

static tag_field collision_model_permutation_fields_v0[] =
{
	{ _field_string_id, "name^*" },
	FIELD_PAD(24),
	{ _field_block, "bsps*", &collision_model_bsp_block },
	{ _field_block, "bsp_physics*", &collision_bsp_physics_block },
	FIELD_PAD(44),
	FIELD_TERMINATOR
};

static tag_field collision_model_permutation_fields_current[] =
{
	{ _field_string_id, "name^*" },
	{ _field_block, "bsps*", &collision_model_bsp_block },
	{ _field_block, "bsp_physics*", &collision_bsp_physics_block },
	FIELD_TERMINATOR
};

static tag_field_set collision_model_permutation_block_field_sets[] =
{
	TAG_FIELD_SET(collision_model_permutation_fields_v0, 0, collision_model_permutation_convert_v0, sizeof(struct collision_model_permutation_v0)),
	TAG_FIELD_SET(collision_model_permutation_fields_current, 0, NULL, sizeof(struct collision_model_permutation))
};

static TAG_BLOCK_WITH_FIELD_SETS(collision_model_permutation_block, "collision_model_permutation_block", MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, collision_model_permutation_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK_NAMED(collision_model_region_block, "region", MAXIMUM_REGIONS_PER_MODEL, sizeof(struct collision_model_region), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_block, "permutations*", &collision_model_permutation_block },
	FIELD_TERMINATOR
};

extern tag_block_definition collision_model_node_block;

static tag_field collision_model_node_fields_v0[] =
{
	{ _field_old_string_id, "name^*" },
	FIELD_PAD(2),
	{ _field_short_block_index, "parent node*", &collision_model_node_block },
	{ _field_short_block_index, "next sibling node*", &collision_model_node_block },
	{ _field_short_block_index, "first child node*", &collision_model_node_block },
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

static tag_field collision_model_node_fields_current[] =
{
	{ _field_string_id, "name^*" },
	FIELD_PAD(2),
	{ _field_short_block_index, "parent node*", &collision_model_node_block },
	{ _field_short_block_index, "next sibling node*", &collision_model_node_block },
	{ _field_short_block_index, "first child node*", &collision_model_node_block },
	FIELD_TERMINATOR
};

static tag_field_set collision_model_node_block_field_sets[] =
{
	TAG_FIELD_SET(collision_model_node_fields_v0, 0, collision_model_node_convert_v0, sizeof(struct collision_model_node_v0)),
	TAG_FIELD_SET(collision_model_node_fields_current, 0, NULL, sizeof(struct collision_model_node))
};

TAG_BLOCK_WITH_FIELD_SETS(collision_model_node_block, "collision_model_node_block", MAXIMUM_NODES_PER_MODEL, collision_model_node_block_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(collision_model_pathfinding_sphere_flags, NUMBER_OF_COLLISION_MODEL_PATHFINDING_SPHERE_FLAGS)
{
	"remains when open",
	"vehicle only",
	"with sectors"
};

TAG_BLOCK_NAMED(collision_model_pathfinding_sphere_block, "sphere", MAXIMUM_PATHFINDING_SPHERES_PER_COLLISION_MODEL, sizeof(struct collision_model_pathfinding_sphere), NULL, NULL, NULL)
{
	{ _field_short_block_index, "node*", &collision_model_node_block },
	{ _field_word_flags, "flags", &collision_model_pathfinding_sphere_flags },
	FIELD_USELESS_PAD(12),
	{ _field_real_point3d, "center*" },
	{ _field_real, "radius*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(collision_model_flags, NUMBER_OF_COLLISION_MODEL_FLAGS)
{
	"contains open edges"
};

static tag_field collision_model_fields_v0[] =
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

static tag_field collision_model_fields_current[] =
{
	{ _field_block, "import info*", &global_tag_import_info_block },
	{ _field_block, "errors*", &global_error_report_categories_block },
	{ _field_long_flags, "flags*", &collision_model_flags },
	FIELD_USELESS_PAD(124),
	{ _field_block, "materials*", &collision_model_material_block },
	{ _field_block, "regions*", &collision_model_region_block },
	{ _field_block, "pathfinding spheres*", &collision_model_pathfinding_sphere_block },
	{ _field_block, "nodes*", &collision_model_node_block },
	FIELD_TERMINATOR
};

static tag_field_set collision_model_block_field_sets[] =
{
	TAG_FIELD_SET(collision_model_fields_v0, 0, collision_model_convert_v0, sizeof(struct collision_model_definition_v0)),
	TAG_FIELD_SET(collision_model_fields_current, 0, NULL, sizeof(struct collision_model_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(collision_model_block, "collision_model", 1, collision_model_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(collision_model, COLLISION_MODEL_DEFINITION_TAG, 10, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, collision_model_postprocess, collision_model_block);

#endif

/* ---------- public code */

void collision_model_fixup(long collision_model_definition_index)
{
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, collision_model_definition_index);
	match_assert(THIS_FILE, 476, collision_model);

	for (long region_index = 0; region_index < collision_model->regions.count; region_index++)
	{
		collision_model_region *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

		for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			collision_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation);

			for (long bsp_physics_index = 0; bsp_physics_index < permutation->bsp_physics.count; bsp_physics_index++)
			{
				collision_model_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_physics_index, collision_model_bsp);
				s_collision_bsp_physics_definition *bsp_physics = TAG_BLOCK_GET_ELEMENT(&permutation->bsp_physics, bsp_physics_index, s_collision_bsp_physics_definition);

				collision_bsp_physics_fixup(bsp_physics, &bsp->bsp);
			}
		}
	}
}

void collision_model_flag_deterministic_nodes(long collision_model_definition_index, c_static_flags<k_maximum_collision_model_nodes> *flags)
{
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, collision_model_definition_index);
	match_assert(THIS_FILE, 504, collision_model);

	for (long region_index = 0; region_index < collision_model->regions.count; region_index++)
	{
		collision_model_region *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

		for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			collision_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation);

			for (long bsp_index = 0; bsp_index < permutation->bsp_physics.count; bsp_index++)
			{
				collision_model_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_index, collision_model_bsp);
				match_assert(THIS_FILE, 517, bsp);

				if (bsp->node_index >= 0)
				{
					flags->set(bsp->node_index, true);
				}
			}
		}
	}
}

#ifdef TAG_BUILD

static bool collision_model_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	collision_model_definition_v0 *old_collision_model = (collision_model_definition_v0 *)old_elements;
	collision_model_definition *new_collision_model = (collision_model_definition *)new_elements;

	match_assert(THIS_FILE, 117, old_count==1);
	match_assert(THIS_FILE, 118, new_count==1);
	match_assert(THIS_FILE, 121, version==0);
	match_assert(THIS_FILE, 122, old_element_size==sizeof(collision_model_definition_v0));
	match_assert(THIS_FILE, 123, new_element_size==sizeof(collision_model_definition));

	tag_block_move(&new_collision_model->errors, &old_collision_model->errors);
	tag_block_move(&new_collision_model->materials, &old_collision_model->materials);
	tag_block_move(&new_collision_model->regions, &old_collision_model->regions);
	tag_block_move(&new_collision_model->pathfinding_spheres, &old_collision_model->pathfinding_spheres);
	tag_block_move(&new_collision_model->nodes, &old_collision_model->nodes);

	return true;
}

static bool collision_model_permutation_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	collision_model_permutation_v0 *old_permutation = (collision_model_permutation_v0 *)old_elements;
	collision_model_permutation *new_permutation = (collision_model_permutation *)new_elements;

	match_assert(THIS_FILE, 287, version==0);
	match_assert(THIS_FILE, 288, old_fields==collision_model_permutation_fields_v0);
	match_assert(THIS_FILE, 289, old_count==1);
	match_assert(THIS_FILE, 290, old_element_size==sizeof(collision_model_permutation_v0));
	match_assert(THIS_FILE, 291, new_fields==collision_model_permutation_fields_current);
	match_assert(THIS_FILE, 292, new_count==1);
	match_assert(THIS_FILE, 293, new_element_size==sizeof(collision_model_permutation));

	new_permutation->name = old_permutation->name;
	tag_block_move(&new_permutation->bsps, &old_permutation->bsps);
	tag_block_move(&new_permutation->bsp_physics, &old_permutation->bsp_physics);

	return true;
}

static bool collision_model_node_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	collision_model_node_v0 const *old_node = (collision_model_node_v0 const *)old_elements;
	collision_model_node *new_node = (collision_model_node *)new_elements;

	match_assert(THIS_FILE, 388, version==0);
	match_assert(THIS_FILE, 389, old_fields==collision_model_node_fields_v0);
	match_assert(THIS_FILE, 390, old_count==1);
	match_assert(THIS_FILE, 391, old_element_size==sizeof(collision_model_node_v0));
	match_assert(THIS_FILE, 392, new_fields==collision_model_node_fields_current);
	match_assert(THIS_FILE, 393, new_count==1);
	match_assert(THIS_FILE, 394, new_element_size==sizeof(collision_model_node));

	new_node->name = old_node->name;
	new_node->pad = 0;
	new_node->parent_node_index = old_node->parent_node_index;
	new_node->next_sibling_node_index = old_node->next_sibling_node_index;
	new_node->first_child_node_index = old_node->first_child_node_index;

	return true;
}

long collision_model_count_bad_surfaces(long collision_model_definition_index)
{
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, collision_model_definition_index);
	match_assert(THIS_FILE, 178, collision_model);
	long bad_surface_count = 0;

	for (long region_index = 0; region_index < collision_model->regions.count; region_index++)
	{
		collision_model_region *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

		for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			collision_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation);

			for (long bsp_index = 0; bsp_index < permutation->bsps.count; bsp_index++)
			{
				bad_surface_count += collision_bsp_count_bad_surfaces(&TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_index, collision_model_bsp)->bsp);
			}
		}
	}

	return bad_surface_count;
}

void collision_model_build_bsp_physics(long collision_model_definition_index, long model_definition_index)
{
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, collision_model_definition_index);
	match_assert(THIS_FILE, 442, collision_model);

	if (!TEST_FLAG(collision_model->flags, _collision_model_contains_open_edges_bit))
	{
		for (long region_index = 0; region_index < collision_model->regions.count; region_index++)
		{
			collision_model_region *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

			for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				collision_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation);

				tag_block_resize(&permutation->bsp_physics, permutation->bsps.count);

				for (long bsp_index = 0; bsp_index < permutation->bsps.count; bsp_index++)
				{
					collision_model_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_index, collision_model_bsp);
					s_collision_bsp_physics_definition *bsp_physics = TAG_BLOCK_GET_ELEMENT(&permutation->bsp_physics, bsp_index, s_collision_bsp_physics_definition);

					collision_bsp_physics_build(bsp_physics, &bsp->bsp, model_definition_index);
				}
			}
		}
	}
}

static bool collision_model_postprocess(long tag_index, bool for_editing)
{
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);

	if (!for_editing)
	{
		match_assert(THIS_FILE, 148, collision_model);

		if (collision_model->import_info.count > 0)
		{
			tag_block_resize(&collision_model->import_info, 0);
		}

		long bad_surface_count = collision_model_count_bad_surfaces(tag_index);

		if (bad_surface_count > 0)
		{
			error(_error_category_objects, _error_silent, "### WARNING collision model '%s' has %d nonconvex surfaces", tag_get_name(tag_index), bad_surface_count);
		}
		if (TEST_FLAG(collision_model->flags, _collision_model_contains_open_edges_bit))
		{
			error(_error_category_objects, _error_silent, "### WARNING collision model '%s' has open edges (collision will not work properly)", tag_get_name(tag_index));
		}
	}

	return true;
}

#endif
