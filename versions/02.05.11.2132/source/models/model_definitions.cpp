/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "effects/effect_definitions.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "models/model_animation_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "objects/damage_resistances.h"
#include "physics/collision_model_definitions.h"
#include "physics/physics_definitions.h"
#include "physics/physics_model_definitions.h"
#include "render/render_lod.h"

#include <stdio.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\models\\model_definitions.cpp"

#ifdef TAG_BUILD

enum
{
	k_model_error_length = 256
};

/* ---------- types */

/* before the models could fade out */
struct s_model_definition_v1
{
	tag_reference render_model;
	tag_reference collision_model;
	tag_reference animation_graph;
	tag_reference physics;
	tag_reference physics_model;
	real maximum_draw_distance;
	real cutoff_distances[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
	word shadow_fade_distance;
	word pad;
	tag_block variants;
	tag_block materials;
	tag_block damage_info;
	tag_block old_damage_info;
	tag_block runtime_regions;
	tag_block runtime_nodes;
	unsigned long runtime_node_list_checksum;
};

/* ---------- prototypes */

extern tag_block_definition model_variant_block;

static bool load_old_model_group(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static char *material_format(long tag_index, tag_block *block, long element_index, char *string);
static void model_postprocess_build_materials_from_collision_model(long model_index);
static void model_postprocess_materials(long model_index);
static void model_postprocess_lod(long model_index);
static void model_postprocess_build_regions_from_render_model(long model_index);
static void model_postprocess_build_regions_from_collision_model(long model_index);
static void model_postprocess_validate_collision_model(long model_index);
static void model_postprocess_validate_animation_graph(long model_index);
static void model_postprocess_validate_physics_model(long model_index);
static void model_postprocess_variant_inherit_states(long model_index, long variant_index, long region_index, long permutation_index, long parent_variant_index, long parent_region_index, long parent_permutation_index);
static void model_postprocess_variant_states(long model_index, long variant_index, long region_index, long permutation_index);
static void model_postprocess_clean_variants(long model_index);
static void model_postprocess_damage_resistance(long model_index);
static bool compare_instant_responses(void const *a, void const *b, void const *data);
static void model_postprocess_damage_info(long model_index);
static void model_postprocess_variant_inherit_permutations_recursive(long model_index, long variant_index, long region_index, unsigned long *used_variant_bitvector);
static void model_postprocess_variant_permutations(long model_index, long variant_index, long region_index);
static bool damage_info_postprocess(long tag_index, void *element, bool for_editing);
static void model_postprocess_variant_inheritance(long model_index);
static void model_postprocess_variant_regions(long model_index, long variant_index);
static void model_postprocess_variants(long model_index);
static bool model_postprocess(long tag_index, bool for_editing);

#endif // TAG_BUILD

/* ---------- globals */

char const *global_model_state_names[k_number_of_model_states] =
{
	"standard",
	"minor damage",
	"medium damage",
	"major damage",
	"destroyed",
	"blurred",
	"very blurred",
	"shield active",
	"shield inactive"
};

#ifdef TAG_BUILD

/* ---------- definitions */

static TAG_REFERENCE_DEFINITION(model_render_model_reference, RENDER_MODEL_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(model_collision_model_reference, COLLISION_MODEL_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(model_animation_reference, MODEL_ANIMATION_GRAPH_TAG);

static TAG_REFERENCE_DEFINITION(model_physics_reference, PHYSICS_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(model_physics_model_reference, PHYSICS_MODEL_DEFINITION_TAG);

TAG_ENUM(model_stencil_shadow_fade_distance_enum, k_number_of_model_shadow_fade_distances)
{
	"fade at super low detail level",
	"fade at low detail level",
	"fade at medium detail level",
	"fade at high detail level",
	"fade at super high detail level",
	"fade never"
};

TAG_FLAGS(model_variant_permutation_flags, k_number_of_model_variant_permutation_flags)
{
	"copy states to all permutations"
};

TAG_ENUM(model_state_enum, k_number_of_model_states)
{
	"default",
	"minor damage",
	"medium damage",
	"major damage",
	"destroyed",
	"blurred",
	"very blurred",
	"shield active",
	"shield inactive"
};

TAG_BLOCK_NAMED(model_variant_state_block, "state", k_number_of_model_states, sizeof(s_model_variant_state), NULL, NULL, NULL)
{
	{ _field_string_id, "permutation name" },
	FIELD_PAD(2),
	{ _field_enum, "state^", &model_state_enum },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(model_variant_permutation_block, "permutation", MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, sizeof(s_model_variant_permutation), NULL, NULL, NULL)
{
	{ _field_string_id, "permutation name^" },
	FIELD_PAD(1),
	{ _field_byte_flags, "flags", &model_variant_permutation_flags },
	FIELD_PAD(2),
	{ _field_real, "probability:(0,+inf)" },
	{ _field_block, "states", &model_variant_state_block },
	FIELD_PAD(9),
	FIELD_PAD(3),
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(model_variant_region_block, "region", MAXIMUM_REGIONS_PER_MODEL, sizeof(s_model_variant_region), NULL, NULL, NULL)
{
	{ _field_string_id, "region name^:must match region name in render_model" },
	FIELD_PAD(1),
	FIELD_PAD(1),
	{ _field_short_block_index, "parent variant", &model_variant_block },
	{ _field_block, "permutations", &model_variant_permutation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(model_variant_block, "variant", k_maximum_variants_per_model, sizeof(s_model_variant), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	FIELD_PAD(16),
	{ _field_block, "regions", &model_variant_region_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(model_material_block, "material", MAXIMUM_MATERIALS_PER_MODEL, sizeof(s_model_material), NULL, material_format, NULL)
{
	{ _field_string_id, "material name" },
	{ _field_enum, "material type", &global_material_type_enum },
	{ _field_short_integer, "damage section index" },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "global material name" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_FLAGS(model_damage_info_flags, NUMBER_OF_DAMAGE_RESISTANCE_FLAGS)
{
	"takes shield damage for children",
	"takes body damage for children",
	"always shields friendly damage",
	"passes area damage to children",
	"parent never takes body damage for us",
	"only damaged by explosives",
	"only damaged while occupied"
};

TAG_FLAGS(model_damage_section_flags, k_number_of_damage_section_flags)
{
	"absorbs body damage#damage to this section does not count against body vitality",
	"lives until object dies",
	"forces object to die",
	"dies when object dies",
	"dies when object is damaged",
	"disappears when shield is off",
	"causes head-maimed scream",
	"heatshottable",
	"ignores shields"
};

TAG_ENUM(instantaneous_damage_repsonse_response_type_enum, k_damage_response_type_count)
{
	"receives all damage",
	"receives area effect damage",
	"receives local damage"
};

TAG_FLAGS(instantaneous_damage_repsonse_flags, k_damage_response_flag_count)
{
	"kills parent#headshot, critical section, etc",
	"inhibits melee attack",
	"inhibits weapon attack",
	"inhibits walking",
	"forces drop weapon"
};

TAG_BLOCK(instantaneous_damage_repsonse_block, MAXIMUM_RESPONSES_PER_DAMAGE_SECTION, sizeof(s_instantaneous_damage_response), NULL, NULL, NULL)
{
	{ _field_enum, "response type^", &instantaneous_damage_repsonse_response_type_enum },
	FIELD_PAD(2),
	{ _field_long_flags, "flags", &instantaneous_damage_repsonse_flags },
	{ _field_real, "damage threshold#repsonse fires after crossing this threshold" },
	{ _field_tag_reference, "transition effect", &global_effect_reference },
	{ _field_string_id, "region" },
	{ _field_enum, "new state", &model_state_enum },
	{ _field_short_integer, "runtime region index*" },
	{ _field_string_id, "effect marker name" },
	FIELD_TERMINATOR
};

TAG_BLOCK(model_damage_section_block, MAXIMUM_DAMAGE_SECTIONS_PER_MODEL, sizeof(s_model_damage_section), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_long_flags, "flags", &model_damage_section_flags },
	{ _field_real_fraction, "vitality percentage:[0.1]#percentage of total object vitality" },
	{ _field_block, "instant responses", &instantaneous_damage_repsonse_block },
	FIELD_PAD(12),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_BLOCK(model_damage_info_block, 1, sizeof(s_model_damage_info), damage_info_postprocess, NULL, NULL)
{
	{ _field_long_flags, "flags", &model_damage_info_flags },
	{ _field_string_id, "global indirect material name#absorbes AOE or child damage" },
	FIELD_EXPLANATION("body", ""),
	{ _field_real, "maximum vitality" },
	{ _field_real, "body system shock#anything that kills us (body depleted) doing more than this amount of damage also destroys us" },
	{ _field_real_fraction, "friendly damage resistance:[0,1]#the fraction of damage caused by friendly units ignored by this object (zero means full damage)" },
	{ _field_tag_reference, "localized damage effect", &global_effect_reference },
	{ _field_real, "area damage effect threshold:[0,1]" },
	{ _field_tag_reference, "area damage effect", &global_effect_reference },
	{ _field_real, "body damaged threshold#when passing this vitality the 'body damaged' effect, below, is created" },
	{ _field_tag_reference, "body damaged effect", &global_effect_reference },
	{ _field_tag_reference, "body depleted effect", &global_effect_reference },
	{ _field_real, "body destroyed threshold#when passing this vitality (usually negative) the object is deleted" },
	{ _field_tag_reference, "body destroyed effect", &global_effect_reference },
	FIELD_EXPLANATION("shield", ""),
	{ _field_real, "maximum shield vitality#the default initial and maximum shield vitality of this object" },
	{ _field_string_id, "global shield material name" },
	{ _field_real, "minimum stun damage#the minimum damage required to stun this object's shields" },
	{ _field_real, "stun time:seconds#the length of time the shields stay stunned (do not recharge) after taking damage" },
	{ _field_real, "recharge time:seconds#the length of time it would take for the shields to fully recharge after being completely depleted" },
	{ _field_real, "shield damaged threshold" },
	{ _field_tag_reference, "shield damaged effect", &global_effect_reference },
	{ _field_tag_reference, "shield depleted effect", &global_effect_reference },
	{ _field_tag_reference, "shield recharging effect", &global_effect_reference },
	{ _field_block, "damage sections", &model_damage_section_block },
	{ _field_block, "nodes*", &global_damage_nodes_block },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_FLAGS(model_permutation_flags, k_number_of_model_permutation_flags)
{
	"cannot be chosen randomly"
};

TAG_BLOCK(model_permutation_block, MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, sizeof(s_model_permutation), NULL, NULL, NULL)
{
	{ _field_string_id, "name*^" },
	{ _field_byte_flags, "flags*", &model_permutation_flags },
	{ _field_char_integer, "collision permutation index*" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(model_region_block, MAXIMUM_REGIONS_PER_MODEL, sizeof(s_model_region), NULL, NULL, NULL)
{
	{ _field_string_id, "name*^" },
	{ _field_char_integer, "collision region index*" },
	{ _field_char_integer, "physics region index*" },
	FIELD_PAD(2),
	{ _field_block, "permutations*", &model_permutation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(model_node_block, MAXIMUM_NODES_PER_MODEL, sizeof(s_model_node), NULL, NULL, NULL)
{
	{ _field_string_id, "name*^" },
	{ _field_short_block_index, "parent node*", &model_node_block },
	{ _field_short_block_index, "first child node*", &model_node_block },
	{ _field_short_block_index, "next sibling node*", &model_node_block },
	FIELD_PAD(2),
	{ _field_real_point3d, "default translation*" },
	{ _field_real_quaternion, "default rotation*" },
	{ _field_real, "default inverse scale*" },
	{ _field_real_vector3d, "default inverse forward*" },
	{ _field_real_vector3d, "default inverse left*" },
	{ _field_real_vector3d, "default inverse up*" },
	{ _field_real_point3d, "default inverse position*" },
	FIELD_TERMINATOR
};

tag_field model_group_tags_v1[] =
{
	FIELD_EXPLANATION("MODEL", ""),
	{ _field_tag_reference, "render model", &model_render_model_reference },
	{ _field_tag_reference, "collision model", &model_collision_model_reference },
	{ _field_tag_reference, "animation", &model_animation_reference },
	{ _field_tag_reference, "physics", &model_physics_reference },
	{ _field_tag_reference, "physics_model", &model_physics_model_reference },
	FIELD_EXPLANATION("level of detail", 
		"If a model is further away than the LOD reduction distance, it will be reduced to that LOD.\n"
		"So the L1 reduction distance should be really long and the L5 reduction distance should be really short.\n"
		"This means distances should be in descending order, e.g. 5 4 3 2 1.\n"
		"\n"
		"Note that if we run out of memory or too many models are on screen at once, the engine may reduce\n"
		"models to a lower LOD BEFORE they reach the reduction distance for that LOD.\n"
		"\n"
		"If a model has a max draw distance, it will disappear when it reaches that distance. The max draw distance\n"
		"should be greater than all of the LOD reduction distances.\n"),
	{ _field_real, "max draw distance:world units" },
	{ _field_real, "reduce to L1:world units (super low)" },
	{ _field_real, "reduce to L2:world units (low)" },
	{ _field_real, "reduce to L3:world units (medium)" },
	{ _field_real, "reduce to L4:world units (high)" },
	{ _field_real, "reduce to L5:world units (super high)" },
	FIELD_SKIP(4),
	{ _field_enum, "stencil shadow fade distance", &model_stencil_shadow_fade_distance_enum },
	FIELD_PAD(2),
	{ _field_block, "variants", &model_variant_block },
	{ _field_block, "materials", &model_material_block },
	{ _field_block, "new damage info", &model_damage_info_block },
	{ _field_block, "damage resistance", &global_damage_resistance_block },
	{ _field_block, "", &model_region_block },
	{ _field_block, "", &model_node_block },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

tag_field model_group_tags_v2[] =
{
	FIELD_EXPLANATION("MODEL", ""),
	{ _field_tag_reference, "render model", &model_render_model_reference },
	{ _field_tag_reference, "collision model", &model_collision_model_reference },
	{ _field_tag_reference, "animation", &model_animation_reference },
	{ _field_tag_reference, "physics", &model_physics_reference },
	{ _field_tag_reference, "physics_model", &model_physics_model_reference },
	FIELD_EXPLANATION("level of detail", 
		"If a model is further away than the LOD reduction distance, it will be reduced to that LOD.\n"
		"So the L1 reduction distance should be really long and the L5 reduction distance should be really short.\n"
		"This means distances should be in descending order, e.g. 5 4 3 2 1.\n"
		"\n"
		"Note that if we run out of memory or too many models are on screen at once, the engine may reduce\n"
		"models to a lower LOD BEFORE they reach the reduction distance for that LOD.\n"
		"\n"
		"If a model has a begin fade distance and disappear distance, it will begin fading out at that distance,\n"
		"reaching zero alpha and disappearing at the disappear distance. These distances should be greater than all\n"
		"of the LOD reduction distances.\n"),
	{ _field_real, "disappear distance:world units" },
	{ _field_real, "begin fade distance:world units" },
	FIELD_PAD(4),
	{ _field_real, "reduce to L1:world units (super low)" },
	{ _field_real, "reduce to L2:world units (low)" },
	{ _field_real, "reduce to L3:world units (medium)" },
	{ _field_real, "reduce to L4:world units (high)" },
	{ _field_real, "reduce to L5:world units (super high)" },
	FIELD_SKIP(4),
	{ _field_enum, "stencil shadow fade distance", &model_stencil_shadow_fade_distance_enum },
	FIELD_PAD(2),
	{ _field_block, "variants", &model_variant_block },
	{ _field_block, "materials", &model_material_block },
	{ _field_block, "new damage info", &model_damage_info_block },
	{ _field_block, "damage resistance", &global_damage_resistance_block },
	{ _field_block, "", &model_region_block },
	{ _field_block, "", &model_node_block },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field_set model_field_sets[] =
{
	TAG_FIELD_SET(model_group_tags_v1, 0, load_old_model_group, sizeof(s_model_definition_v1)),
	TAG_FIELD_SET(model_group_tags_v2, 0, NULL, sizeof(s_model_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(model_block, "model", 1, model_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(model, MODEL_DEFINITION_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, model_postprocess, model_block);

TAG_FLAGS(continuous_damage_repsonse_effect_flags, 3)
{
	"effect stops upon object death",
	"effect stops upon section death",
	"effect stops upon section transition"
};

TAG_BLOCK(continuous_damage_repsonse_block, MAXIMUM_RESPONSES_PER_DAMAGE_SECTION, 0x38, NULL, NULL, NULL)
{
	{ _field_enum, "response type^", &instantaneous_damage_repsonse_response_type_enum },
	{ _field_word_flags, "effect flags", &continuous_damage_repsonse_effect_flags },
	{ _field_long_flags, "response flags", &instantaneous_damage_repsonse_flags },
	FIELD_PAD(32),
	{ _field_tag_reference, "effect", &global_effect_reference },
	FIELD_TERMINATOR
};

/* ---------- code */

static bool load_old_model_group(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	switch (version)
	{
	case 0:
		{
			s_model_definition_v1 const *old_models = (s_model_definition_v1 const *)old_elements;
			s_model_definition *new_models = (s_model_definition *)new_elements;
			long count = MIN(old_count, new_count);
			long index;

			csmemset(new_elements, 0, new_count * sizeof(s_model_definition));

			for (index = 0; index < count; index++)
			{
				s_model_definition_v1 const *old_model = &old_models[index];
				s_model_definition *new_model = &new_models[index];

				new_model->render_model = old_model->render_model;
				new_model->collision_model = old_model->collision_model;
				new_model->animation_graph = old_model->animation_graph;
				new_model->physics = old_model->physics;
				new_model->physics_model = old_model->physics_model;
				new_model->level_of_detail.disappear_distance = old_model->maximum_draw_distance;
				new_model->level_of_detail.begin_fade_distance = old_model->maximum_draw_distance;
				csmemcpy(new_model->level_of_detail.cutoff_distances, old_model->cutoff_distances, sizeof(new_model->level_of_detail.cutoff_distances));
				new_model->level_of_detail.shadow_fade_distance = old_model->shadow_fade_distance;
				new_model->variants = old_model->variants;
				new_model->materials = old_model->materials;
				new_model->damage_info = old_model->damage_info;
				new_model->old_damage_info = old_model->old_damage_info;
				new_model->runtime_regions = old_model->runtime_regions;
				new_model->runtime_nodes = old_model->runtime_nodes;
				new_model->runtime_node_list_checksum = old_model->runtime_node_list_checksum;
			}
		}
		break;

	default:
		match_vwarn(THIS_FILE, 302, false, "unknown model group version");
		return false;
	}

	return true;
}

static char *material_format(long tag_index, tag_block *block, long element_index, char *string)
{
	s_model_material const *material = TAG_BLOCK_GET_ELEMENT(block, element_index, s_model_material const);

	if (material->global_material_name != _string_id_empty_string)
	{
		sprintf(string, "%s (%s)", string_id_get_string_const(material->name), string_id_get_string_const(material->global_material_name));
	}
	else
	{
		sprintf(string, "%s", string_id_get_string_const(material->name));
	}

	return string;
}

/* The materials of the model get the order of those of the collision model. */
static void model_postprocess_build_materials_from_collision_model(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	long collision_model_index = model->collision_model.index;

	if (collision_model_index == NONE)
	{
		collision_model_index = tag_load(COLLISION_MODEL_DEFINITION_TAG, model->collision_model.name, FLAG(_tag_load_fail_silently_bit));
	}

	if (collision_model_index != NONE)
	{
		collision_model_definition *collision_model = collision_model_definition_get(collision_model_index);
		long collision_material_index;

		for (collision_material_index = 0; collision_material_index < collision_model->materials.count; collision_material_index++)
		{
			collision_model_material *collision_material = TAG_BLOCK_GET_ELEMENT(&collision_model->materials, collision_material_index, collision_model_material);
			long material_index;

			for (material_index = collision_material_index; material_index < model->materials.count; material_index++)
			{
				s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);

				if (material->name == collision_material->name)
				{
					break;
				}
			}

			if (material_index >= model->materials.count)
			{
				material_index = tag_block_add_element(&model->materials);

				if (material_index != NONE)
				{
					s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);

					material->name = collision_material->name;
				}
			}

			if (material_index != collision_material_index)
			{
				s_model_material temp = *TAG_BLOCK_GET_ELEMENT(&model->materials, collision_material_index, s_model_material);

				*TAG_BLOCK_GET_ELEMENT(&model->materials, collision_material_index, s_model_material) = *TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);
				*TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material) = temp;
			}
		}

		tag_block_resize(&model->materials, collision_model->materials.count);
	}
}

static void model_postprocess_materials(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	long material_index;

	for (material_index = 0; material_index < model->materials.count; material_index++)
	{
		s_model_material *model_material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);

		model_material->runtime_material_index = global_material_name_resolve(model_material->global_material_name);

		if (!global_get_material(model_material->runtime_material_index))
		{
			bool report = model_material->global_material_name != _string_id_empty_string;

			model_material->runtime_material_index = global_material_name_resolve(model_material->name);

			if (!global_get_material(model_material->runtime_material_index))
			{
				model_material->runtime_material_index = global_old_material_get_material_index(model_material->old_material_type);
				report = true;
			}

			if (report)
			{
				char const *global_material_name = string_id_get_string_const(model_material->global_material_name);
				char const *material_name = string_id_get_string_const(model_material->name);

				error(_error_silent, "### WARNING model '%s' material '%s' ('%s') couldn't find a global material named '%s'",
					tag_get_name(model_index),
					material_name,
					global_material_name,
					model_material->global_material_name != _string_id_empty_string ? global_material_name : material_name);
			}

			match_assert(THIS_FILE, 921, global_get_material(model_material->runtime_material_index) != NULL);
		}
	}
}

static void model_postprocess_lod(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	bool distances_set = false;
	long detail_level;

	for (detail_level = 0; detail_level < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; detail_level++)
	{
		if (model->level_of_detail.cutoff_distances[detail_level] != 0.0f)
		{
			distances_set = true;
			break;
		}
	}

	if (!render_lod_distances_valid(model->level_of_detail.cutoff_distances))
	{
		if (distances_set)
		{
			error(_error_silent, "### WARNING model '%s' level of detail distances are incorrect (must be in descending order)", tag_get_name(model_index));
		}

		render_lod_set_default_distances(model->level_of_detail.cutoff_distances);
	}
}

static void model_postprocess_build_regions_from_render_model(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	render_model_definition *render_model = render_model_definition_get(model->render_model.index);
	long region_index;
	long node_index;

	tag_block_resize(&model->runtime_regions, render_model->regions.count);

	for (region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region *render_region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);
		long permutation_index;

		region->name = render_region->name.m_id;
		region->collision_region_index = NONE;
		tag_block_resize(&region->permutations, render_region->permutations.count);

		for (permutation_index = 0; permutation_index < render_region->permutations.count; permutation_index++)
		{
			render_model_permutation *render_permutation = TAG_BLOCK_GET_ELEMENT(&render_region->permutations, permutation_index, render_model_permutation);
			s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);

			permutation->name = render_permutation->name.m_id;
			permutation->flags = 0;
			permutation->collision_permutation_index = NONE;

			if (*string_id_get_string_const(permutation->name) == '~')
			{
				SET_FLAG(permutation->flags, _model_permutation_cannot_be_chosen_randomly_bit, true);
			}
		}
	}

	tag_block_resize(&model->runtime_nodes, render_model->nodes.count);

	for (node_index = 0; node_index < render_model->nodes.count; node_index++)
	{
		render_model_node *render_node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);
		s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);

		node->name = render_node->name.m_id;
		node->parent_node_index = render_node->parent_node_index;
		node->first_child_node_index = render_node->first_child_node_index;
		node->next_sibling_node_index = render_node->next_sibling_node_index;
		node->default_translation = render_node->default_translation;
		node->default_rotation = render_node->default_rotation;
		node->default_inverse_matrix = render_node->default_inverse_matrix;
	}

	model->runtime_node_list_checksum = render_model->node_list_checksum;
}

static void model_postprocess_build_regions_from_collision_model(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	collision_model_definition *collision_model = collision_model_definition_get(model->collision_model.index);
	long region_index;
	long node_index;

	tag_block_resize(&model->runtime_regions, collision_model->regions.count);

	for (region_index = 0; region_index < collision_model->regions.count; region_index++)
	{
		collision_model_region *collision_region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);
		s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);
		long permutation_index;

		region->name = collision_region->name;
		region->collision_region_index = NONE;
		tag_block_resize(&region->permutations, collision_region->permutations.count);

		for (permutation_index = 0; permutation_index < collision_region->permutations.count; permutation_index++)
		{
			collision_model_permutation *collision_permutation = TAG_BLOCK_GET_ELEMENT(&collision_region->permutations, permutation_index, collision_model_permutation);
			s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);

			permutation->name = collision_permutation->name;
			permutation->flags = 0;
			permutation->collision_permutation_index = NONE;

			if (*string_id_get_string_const(permutation->name) == '~')
			{
				SET_FLAG(permutation->flags, _model_permutation_cannot_be_chosen_randomly_bit, true);
			}
		}
	}

	tag_block_resize(&model->runtime_nodes, collision_model->nodes.count);

	for (node_index = 0; node_index < collision_model->nodes.count; node_index++)
	{
		collision_model_node *collision_node = TAG_BLOCK_GET_ELEMENT(&collision_model->nodes, node_index, collision_model_node);
		s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);

		node->name = collision_node->name.m_id;
		node->parent_node_index = collision_node->parent_node_index;
		node->first_child_node_index = collision_node->first_child_node_index;
		node->next_sibling_node_index = collision_node->next_sibling_node_index;
		node->default_translation = *global_origin3d;
		node->default_rotation = *global_identity_quaternion;
		node->default_inverse_matrix = *global_identity4x3;
	}

	model->runtime_node_list_checksum = 0;
}

static void model_postprocess_validate_collision_model(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);

	if (model->collision_model.index != NONE)
	{
		collision_model_definition *collision_model = collision_model_definition_get(model->collision_model.index);
		char failure_reason[k_model_error_length] = "";
		bool valid = true;
		bool found;
		long node_index;
		long region_index;
		long model_region_index;

		if (collision_model->nodes.count != model->runtime_nodes.count)
		{
			strncpy(failure_reason, "node counts don't match", sizeof(failure_reason));
			valid = false;
			goto done;
		}

		for (node_index = 0; valid && node_index < model->runtime_nodes.count; node_index++)
		{
			s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);
			collision_model_node *collision_node = TAG_BLOCK_GET_ELEMENT(&collision_model->nodes, node_index, collision_model_node);

			if (collision_node->parent_node_index != node->parent_node_index ||
				collision_node->first_child_node_index != node->first_child_node_index ||
				collision_node->next_sibling_node_index != node->next_sibling_node_index)
			{
				strncpy(failure_reason, "node graph doesn't match", sizeof(failure_reason));
				valid = false;
				goto done;
			}
		}

		for (region_index = 0; valid && region_index < collision_model->regions.count; region_index++)
		{
			collision_model_region *collision_region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);
			found = false;
			long index;

			for (index = 0; index < model->runtime_regions.count; index++)
			{
				s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, index, s_model_region);

				if (region->name == collision_region->name)
				{
					region->collision_region_index = (char)region_index;
					found = true;
					break;
				}
			}

			if (!found)
			{
				csnzprintf(failure_reason, sizeof(failure_reason), "region '%s' has no corresponding model region", string_id_get_string_const(collision_region->name));
				valid = false;
				goto done;
			}
		}

		for (model_region_index = 0; valid && model_region_index < model->runtime_regions.count; model_region_index++)
		{
			s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, model_region_index, s_model_region);

			if (region->collision_region_index != NONE)
			{
				collision_model_region *collision_region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region->collision_region_index, collision_model_region);
				long permutation_index;

				for (permutation_index = 0; valid && permutation_index < region->permutations.count; permutation_index++)
				{
					s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);
					found = false;
					long collision_permutation_index;

					for (collision_permutation_index = 0; collision_permutation_index < collision_region->permutations.count; collision_permutation_index++)
					{
						collision_model_permutation *collision_permutation = TAG_BLOCK_GET_ELEMENT(&collision_region->permutations, collision_permutation_index, collision_model_permutation);

						if (collision_permutation->name == permutation->name)
						{
							permutation->collision_permutation_index = (char)collision_permutation_index;
							found = true;
							break;
						}
					}

					if (!found)
					{
						match_assert(THIS_FILE, 1213, collision_region->permutations.count>0);
						permutation->collision_permutation_index = 0;
					}
				}
			}
		}

		if (valid)
		{
			unsigned long matched_collision_materials[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_MATERIALS_PER_MODEL)];
			unsigned long matched_damage_materials[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_MATERIALS_PER_MODEL)];
			long material_index;

			csmemset(matched_collision_materials, 0, sizeof(matched_collision_materials));
			csmemset(matched_damage_materials, 0, sizeof(matched_damage_materials));

			for (material_index = 0; material_index < model->materials.count; material_index++)
			{
				s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);
				long collision_material_index;

				material->runtime_collision_material_index = NONE;
				material->runtime_damage_material_index = NONE;

				for (collision_material_index = 0; collision_material_index < collision_model->materials.count; collision_material_index++)
				{
					if (TAG_BLOCK_GET_ELEMENT(&collision_model->materials, collision_material_index, collision_model_material)->name == material->name)
					{
						material->runtime_collision_material_index = (short)collision_material_index;
						BIT_VECTOR_SET_FLAG(matched_collision_materials, collision_material_index, true);
						break;
					}
				}

				if (material->runtime_collision_material_index == NONE)
				{
					error(_error_silent, "### ERROR model '%s' material '%s' doesn't exist in the collision model", tag_get_name(model_index), string_id_get_string_const(material->name));
				}

				if (model->old_damage_info.count > 0)
				{
					damage_resistance *resistance = TAG_BLOCK_GET_ELEMENT(&model->old_damage_info, 0, damage_resistance);
					long damage_material_index;

					for (damage_material_index = 0; damage_material_index < resistance->materials.count; damage_material_index++)
					{
						damage_material *resistance_material = TAG_BLOCK_GET_ELEMENT(&resistance->materials, damage_material_index, damage_material);

						if (strcmp(resistance_material->name, string_id_get_string_const(material->name)) == 0)
						{
							material->runtime_damage_material_index = (short)damage_material_index;
							BIT_VECTOR_SET_FLAG(matched_damage_materials, damage_material_index, true);
							break;
						}
					}
				}
			}

			for (material_index = 0; material_index < collision_model->materials.count; material_index++)
			{
				collision_model_material *collision_material = TAG_BLOCK_GET_ELEMENT(&collision_model->materials, material_index, collision_model_material);

				if (!BIT_VECTOR_TEST_FLAG(matched_collision_materials, material_index))
				{
					error(_error_silent, "### WARNING model '%s' does not define material type for collision material '%s'", tag_get_name(model_index), string_id_get_string_const(collision_material->name));
				}
			}

			if (model->old_damage_info.count > 0)
			{
				damage_resistance *resistance = TAG_BLOCK_GET_ELEMENT(&model->old_damage_info, 0, damage_resistance);

				for (material_index = 0; material_index < resistance->materials.count; material_index++)
				{
					damage_material *resistance_material = TAG_BLOCK_GET_ELEMENT(&resistance->materials, material_index, damage_material);

					if (!BIT_VECTOR_TEST_FLAG(matched_damage_materials, material_index))
					{
						error(_error_silent, "### WARNING model '%s' has damage material settings for unknown material '%s'", tag_get_name(model_index), resistance_material->name);
					}

					if (resistance_material->body_damage_multiplier == 0.0f)
					{
						error(_error_silent, "### WARNING model '%s' damage material '%s' has zero body damage multiplier! (this is probably a bug)", tag_get_name(model_index), resistance_material->name);
					}
				}
			}
		}

done:
		if (!valid)
		{
			error(_error_silent, "### WARNING model '%s' collision model %s (will not be collideable)", tag_get_name(model_index), failure_reason);
			model->collision_model.index = NONE;
		}
	}
}

static void model_postprocess_validate_animation_graph(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);

	if (model->animation_graph.index != NONE)
	{
		animation_graph *graph = animation_graph_definition_get(model->animation_graph.index);
		char failure_reason[k_model_error_length] = "";

		if (graph->nodes.count != model->runtime_nodes.count)
		{
			strncpy(failure_reason, "node counts don't match", sizeof(failure_reason));
			goto invalid;
		}

		long node_index;
		short animation_index;

		for (node_index = 0; node_index < model->runtime_nodes.count; node_index++)
		{
			s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);
			animation_graph_node *graph_node = TAG_BLOCK_GET_ELEMENT(&graph->nodes, node_index, animation_graph_node);

			if (strncmp(graph_node->name.get_string(), string_id_get_string_const(node->name), TAG_STRING_LENGTH + 1) != 0 ||
				graph_node->parent_node_index != node->parent_node_index ||
				graph_node->first_child_node_index != node->first_child_node_index ||
				graph_node->next_sibling_node_index != node->next_sibling_node_index)
			{
				csnzprintf(failure_reason, sizeof(failure_reason), "node graph doesn't match at #%d '%s'/'%s'", node_index, string_id_get_string_const(node->name), graph_node->name.get_string());
				goto invalid;
			}
		}

		for (animation_index = 0; animation_index < graph->animations.count; animation_index++)
		{
			animation *graph_animation = animation_graph_get_animation(graph, animation_index);

			if (model->runtime_nodes.count != graph_animation->node_count ||
				model->runtime_node_list_checksum != 0 && graph_animation->node_list_checksum != 0 && model->runtime_node_list_checksum != graph_animation->node_list_checksum)
			{
				csnzprintf(failure_reason, sizeof(failure_reason), "animation '%s' node count/checksum doesn't match", graph_animation->name);
				goto invalid;
			}
		}

		return;

invalid:
		error(_error_silent, "### WARNING model '%s' animation graph %s (will not animate)", tag_get_name(model_index), failure_reason);
		model->animation_graph.index = NONE;
	}
}

static void model_postprocess_validate_physics_model(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);

	if (model->physics_model.index != NONE)
	{
		s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);
		char failure_reason[k_model_error_length] = "";
		bool valid = true;
		long region_index;
		long model_region_index;

		if (physics_model->nodes.count > 0)
		{
			if (physics_model->nodes.count != model->runtime_nodes.count)
			{
				strncpy(failure_reason, "node counts don't match", sizeof(failure_reason));
				valid = false;
				goto done;
			}

			long node_index;

			for (node_index = 0; node_index < model->runtime_nodes.count; node_index++)
			{
				s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);
				s_physics_model_node *physics_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, node_index, s_physics_model_node);

				if (physics_node->parent_node_index != node->parent_node_index ||
					physics_node->first_child_node_index != node->first_child_node_index ||
					physics_node->next_sibling_node_index != node->next_sibling_node_index)
				{
					strncpy(failure_reason, "node graph doesn't match", sizeof(failure_reason));
					valid = false;
					goto done;
				}
			}
		}

		for (region_index = 0; region_index < physics_model->regions.count; region_index++)
		{
			s_physics_model_region *physics_region = TAG_BLOCK_GET_ELEMENT(&physics_model->regions, region_index, s_physics_model_region);
			bool found = false;
			long index;

			for (index = 0; index < model->runtime_regions.count; index++)
			{
				s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, index, s_model_region);

				if (region->name == physics_region->name)
				{
					region->physics_region_index = (char)region_index;
					found = true;
					break;
				}
			}

			if (!found)
			{
				csnzprintf(failure_reason, sizeof(failure_reason), "region '%s' has no corresponding model region", string_id_get_string_const(physics_region->name));
				valid = false;
				goto done;
			}
		}

		for (model_region_index = 0; valid && model_region_index < model->runtime_regions.count; model_region_index++)
		{
			s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, model_region_index, s_model_region);

			if (region->physics_region_index != NONE)
			{
				s_physics_model_region *physics_region = TAG_BLOCK_GET_ELEMENT(&physics_model->regions, region->physics_region_index, s_physics_model_region);
				long permutation_index;

				for (permutation_index = 0; valid && permutation_index < region->permutations.count; permutation_index++)
				{
					s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);
					bool found = false;
					long physics_permutation_index;

					for (physics_permutation_index = 0; physics_permutation_index < physics_region->permutations.count; physics_permutation_index++)
					{
						s_physics_model_permutation *physics_permutation = TAG_BLOCK_GET_ELEMENT(&physics_region->permutations, physics_permutation_index, s_physics_model_permutation);

						if (physics_permutation->name == permutation->name)
						{
							permutation->physics_permutation_index = (char)physics_permutation_index;
							found = true;
							break;
						}
					}

					if (!found)
					{
						match_assert(THIS_FILE, 1530, physics_region->permutations.count>0);
						permutation->physics_permutation_index = 0;
					}
				}
			}
		}

done:
		if (!valid)
		{
			error(_error_silent, "### WARNING model '%s' physics model %s (will not be physical)", tag_get_name(model_index), failure_reason);

			/* an original bug: this is the wrong reference */
			model->collision_model.index = NONE;
		}
	}
}

static void model_postprocess_variant_inherit_states(long model_index, long variant_index, long region_index, long permutation_index, long parent_variant_index, long parent_region_index, long parent_permutation_index)
{
	s_model_definition *model = model_definition_get(model_index);
	s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
	s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);
	s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);
	s_model_variant *parent_variant = TAG_BLOCK_GET_ELEMENT(&model->variants, parent_variant_index, s_model_variant);
	s_model_variant_region *parent_region = TAG_BLOCK_GET_ELEMENT(&parent_variant->regions, parent_region_index, s_model_variant_region);
	s_model_variant_permutation *parent_permutation = TAG_BLOCK_GET_ELEMENT(&parent_region->permutations, parent_permutation_index, s_model_variant_permutation);
	long parent_state_index;

	for (parent_state_index = 0; parent_state_index < parent_permutation->states.count; parent_state_index++)
	{
		s_model_variant_state *parent_state = TAG_BLOCK_GET_ELEMENT(&parent_permutation->states, parent_state_index, s_model_variant_state);
		long state_index = NONE;
		long index;

		for (index = 0; index < variant_permutation->states.count; index++)
		{
			s_model_variant_state *state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, index, s_model_variant_state);

			if (state->state == parent_state->state)
			{
				state_index = index;
				break;
			}
		}

		if (state_index == NONE)
		{
			state_index = tag_block_add_element(&variant_permutation->states);

			if (state_index != NONE)
			{
				s_model_variant_state *state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, state_index, s_model_variant_state);

				state->permutation_name = parent_state->permutation_name;
				state->state = parent_state->state;
			}
			else
			{
				error(_error_silent, "### ERROR model_postprocess_variant_inherit_states: model '%s' variant '%s' region '%s' permutation '%s' couldn't add state '%s'",
					tag_get_name(model_index),
					string_id_get_string_const(variant->name),
					string_id_get_string_const(variant_region->region_name),
					string_id_get_string_const(variant_permutation->permutation_name),
					global_model_state_names[parent_state->state]);
			}
		}
	}
}

static void model_postprocess_variant_states(long model_index, long variant_index, long region_index, long permutation_index)
{
	s_model_definition *model = model_definition_get(model_index);
	s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
	s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);
	s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);
	unsigned long used_flattened_state_flags[BIT_VECTOR_SIZE_IN_LONGS(k_number_of_model_states)];
	long state_index;

	csmemset(used_flattened_state_flags, 0, sizeof(used_flattened_state_flags));

	for (state_index = 0; state_index < variant_permutation->states.count; state_index++)
	{
		s_model_variant_state *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, state_index, s_model_variant_state);
		long runtime_permutation_index = model_find_permutation_by_name(model_index, variant_region->runtime_region_index, variant_state->permutation_name);

		match_assert(THIS_FILE, 2055, variant_state->state>=0 && variant_state->state<k_number_of_model_states);

		if (runtime_permutation_index != NONE && !BIT_VECTOR_TEST_FLAG(used_flattened_state_flags, variant_state->state))
		{
			variant_state->runtime_permutation_index = (char)runtime_permutation_index;
			BIT_VECTOR_SET_FLAG(used_flattened_state_flags, variant_state->state, true);
		}
		else
		{
			if (runtime_permutation_index == NONE)
			{
				error(_error_silent, "### WARNING model '%s' variant '%s' region '%s' permutation '%s' state '%s' cannot find permutation '%s'",
					tag_get_name(model_index),
					string_id_get_string_const(variant->name),
					string_id_get_string_const(variant_region->region_name),
					string_id_get_string_const(variant_permutation->permutation_name),
					global_model_state_names[variant_state->state],
					string_id_get_string_const(variant_state->permutation_name));
			}
			else
			{
				error(_error_silent, "### WARNING model '%s' variant '%s' region '%s' permutation '%s' has duplicate state '%s'",
					tag_get_name(model_index),
					string_id_get_string_const(variant->name),
					string_id_get_string_const(variant_region->region_name),
					string_id_get_string_const(variant_permutation->permutation_name),
					global_model_state_names[variant_state->state]);
			}

			variant_state->runtime_permutation_index = NONE;
		}
	}
}

/* Removes everything that was found to be invalid. */
static void model_postprocess_clean_variants(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	long variant_index;

	for (variant_index = model->variants.count - 1; variant_index >= 0; variant_index--)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);

		if (variant->name != _string_id_empty_string)
		{
			long region_index;

			for (region_index = variant->regions.count - 1; region_index >= 0; region_index--)
			{
				s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);

				if (variant_region->runtime_region_index != NONE)
				{
					long permutation_index;

					for (permutation_index = variant_region->permutations.count - 1; permutation_index >= 0; permutation_index--)
					{
						s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);

						if (variant_permutation->runtime_permutation_index != NONE)
						{
							long state_index;

							for (state_index = variant_permutation->states.count - 1; state_index >= 0; state_index--)
							{
								s_model_variant_state *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, state_index, s_model_variant_state);

								if (variant_state->runtime_permutation_index == NONE)
								{
									tag_block_delete_element(&variant_permutation->states, state_index);
								}
							}
						}
						else
						{
							tag_block_delete_element(&variant_region->permutations, permutation_index);
						}
					}
				}
				else
				{
					tag_block_delete_element(&variant->regions, region_index);
				}
			}
		}
		else
		{
			tag_block_delete_element(&model->variants, variant_index);
		}
	}
}

static void model_postprocess_damage_resistance(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);

	if (model->old_damage_info.count > 0)
	{
		damage_resistance *resistance = TAG_BLOCK_GET_ELEMENT(&model->old_damage_info, 0, damage_resistance);

		if (!damage_resistance_build_nodes(model, &resistance->nodes))
		{
			error(_error_silent, "### ERROR model '%s' damage resistance is invalid, model will not be damageable", tag_get_name(model_index));
			tag_block_resize(&model->old_damage_info, 0);
		}
	}
}

static bool compare_instant_responses(void const *a, void const *b, void const *data)
{
	s_instantaneous_damage_response const *response_a = (s_instantaneous_damage_response const *)a;
	s_instantaneous_damage_response const *response_b = (s_instantaneous_damage_response const *)b;

	return response_a->damage_threshold > response_b->damage_threshold;
}

static void model_postprocess_damage_info(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);

	if (model->damage_info.count > 0)
	{
		s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model->damage_info, 0, s_model_damage_info);
		long section_index;

		if (!damage_resistance_build_nodes(model, &damage_info->nodes))
		{
			error(_error_silent, "### ERROR model '%s' damage resistance is invalid, model will not be damageable", tag_get_name(model_index));
			tag_block_resize(&model->old_damage_info, 0);
		}

		for (section_index = 0; section_index < damage_info->damage_sections.count; section_index++)
		{
			s_model_damage_section *section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, section_index, s_model_damage_section);
			long response_index;

			for (response_index = 0; response_index < section->instantaneous_responses.count; response_index++)
			{
				s_instantaneous_damage_response *response = TAG_BLOCK_GET_ELEMENT(&section->instantaneous_responses, response_index, s_instantaneous_damage_response);

				response->transition_region_swap.runtime_region_index = (short)model_find_region_by_name(model_index, response->transition_region_swap.region_name);
			}
		}
	}
}

static void model_postprocess_variant_inherit_permutations_recursive(long model_index, long variant_index, long region_index, unsigned long *used_variant_bitvector)
{
	s_model_definition *model = model_definition_get(model_index);
	s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
	s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);

	match_assert(THIS_FILE, 1670, used_variant_bitvector);

	if (variant_region->parent_variant_index != NONE && !TEST_FLAG(variant_region->runtime_flags, _model_variant_region_inherited_bit))
	{
		if (variant_region->parent_variant_index != variant_index)
		{
			if (!BIT_VECTOR_TEST_FLAG(used_variant_bitvector, variant_region->parent_variant_index))
			{
				s_model_variant *parent_variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_region->parent_variant_index, s_model_variant);
				long parent_region_index = NONE;
				long parent_variant_region_index;

				BIT_VECTOR_SET_FLAG(used_variant_bitvector, variant_region->parent_variant_index, true);

				for (parent_variant_region_index = 0; parent_variant_region_index < parent_variant->regions.count; parent_variant_region_index++)
				{
					s_model_variant_region *parent_region = TAG_BLOCK_GET_ELEMENT(&parent_variant->regions, parent_variant_region_index, s_model_variant_region);

					if (parent_region->region_name != _string_id_empty_string && parent_region->region_name == variant_region->region_name)
					{
						parent_region_index = parent_variant_region_index;
						break;
					}
				}

				if (parent_region_index != NONE)
				{
					s_model_variant_region *parent_region = TAG_BLOCK_GET_ELEMENT(&parent_variant->regions, parent_region_index, s_model_variant_region);
					long parent_permutation_index;

					if (parent_region->parent_variant_index)
					{
						model_postprocess_variant_inherit_permutations_recursive(model_index, variant_region->parent_variant_index, parent_region_index, used_variant_bitvector);
					}

					for (parent_permutation_index = 0; parent_permutation_index < parent_region->permutations.count; parent_permutation_index++)
					{
						s_model_variant_permutation *parent_permutation = TAG_BLOCK_GET_ELEMENT(&parent_region->permutations, parent_permutation_index, s_model_variant_permutation);
						long permutation_index = NONE;
						long variant_permutation_index;

						for (variant_permutation_index = 0; variant_permutation_index < variant_region->permutations.count; variant_permutation_index++)
						{
							s_model_variant_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, variant_permutation_index, s_model_variant_permutation);

							if (permutation->permutation_name == parent_permutation->permutation_name)
							{
								permutation_index = variant_permutation_index;
								break;
							}
						}

						if (permutation_index == NONE)
						{
							permutation_index = tag_block_add_element(&variant_region->permutations);

							if (permutation_index != NONE)
							{
								s_model_variant_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);

								permutation->permutation_name = parent_permutation->permutation_name;
								permutation->flags = parent_permutation->flags;
								permutation->probability = parent_permutation->probability;
								SET_FLAG(permutation->flags, _model_variant_permutation_inherited_bit, true);
							}
							else
							{
								error(_error_silent, "### ERROR model_postprocess_variant_inherit_permutations: model '%s' variant '%s' region '%s' couldn't add permutation '%s'",
									tag_get_name(model_index),
									string_id_get_string_const(variant->name),
									string_id_get_string_const(variant_region->region_name),
									string_id_get_string_const(parent_permutation->permutation_name));
							}
						}

						if (permutation_index != NONE)
						{
							model_postprocess_variant_inherit_states(model_index, variant_index, region_index, permutation_index, variant_region->parent_variant_index, parent_region_index, parent_permutation_index);
						}
					}

					SET_FLAG(variant_region->runtime_flags, _model_variant_region_inherited_bit, true);
				}
			}
			else
			{
				error(_error_silent, "### WARNING model '%s' variant '%s' region '%s' has cyclic inheritance",
					tag_get_name(model_index),
					string_id_get_string_const(variant->name),
					string_id_get_string_const(variant_region->region_name));
			}
		}
		else
		{
			error(_error_silent, "### WARNING model '%s' variant '%s' region '%s' tried to inherit itself",
				tag_get_name(model_index),
				string_id_get_string_const(variant->name),
				string_id_get_string_const(variant_region->region_name));
		}
	}
}

static void model_postprocess_variant_permutations(long model_index, long variant_index, long region_index)
{
	s_model_definition *model = model_definition_get(model_index);
	s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
	s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);
	real total_probability = 0.0f;
	long valid_permutation_count = 0;
	long permutation_index;

	for (permutation_index = 0; permutation_index < variant_region->permutations.count; permutation_index++)
	{
		s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);
		long runtime_permutation_index = model_find_permutation_by_name(model_index, variant_region->runtime_region_index, variant_permutation->permutation_name);

		if (runtime_permutation_index != NONE)
		{
			variant_permutation->runtime_permutation_index = (char)runtime_permutation_index;
			total_probability += MAX(0.0f, variant_permutation->probability);
			valid_permutation_count++;
			model_postprocess_variant_states(model_index, variant_index, region_index, permutation_index);
		}
		else
		{
			error(_error_silent, "### WARNING model '%s' variant '%s' region '%s' cannot find permutation '%s'",
				tag_get_name(model_index),
				string_id_get_string_const(variant->name),
				string_id_get_string_const(variant_region->region_name),
				string_id_get_string_const(variant_permutation->permutation_name));
			variant_permutation->runtime_permutation_index = NONE;
		}
	}

	for (permutation_index = 0; permutation_index < variant_region->permutations.count; permutation_index++)
	{
		s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);

		if (variant_permutation->runtime_permutation_index != NONE)
		{
			if (total_probability <= 0.0f)
			{
				variant_permutation->probability = 1.0f / valid_permutation_count;
			}
			else
			{
				variant_permutation->probability = MAX(0.0f, variant_permutation->probability / total_probability);
			}
		}
	}
}

static bool damage_info_postprocess(long tag_index, void *element, bool for_editing)
{
	s_model_damage_info *damage_info = (s_model_damage_info *)element;

	if (!for_editing)
	{
		real shield_recharge_ticks = damage_info->shield_recharge_time * TICKS_PER_SECOND;
		long section_index;

		damage_info->runtime_shield_recharge_velocity = shield_recharge_ticks != 0.0f ? 1.0f / shield_recharge_ticks : 1.0f;
		damage_info->runtime_global_shield_material_index = global_material_name_resolve(damage_info->global_shield_material_name);

		for (section_index = 0; section_index < damage_info->damage_sections.count; section_index++)
		{
			s_model_damage_section *section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, section_index, s_model_damage_section);

			if (section->instantaneous_responses.count > 0)
			{
				qsort_elements(section->instantaneous_responses.address, section->instantaneous_responses.count, sizeof(s_instantaneous_damage_response), compare_instant_responses, NULL);
			}
		}
	}

	return true;
}

static void model_postprocess_variant_inheritance(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	long variant_index;

	for (variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
		long region_index;

		for (region_index = 0; region_index < variant->regions.count; region_index++)
		{
			s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);
			long permutation_index;

			variant_region->runtime_flags = 0;

			for (permutation_index = 0; permutation_index < variant_region->permutations.count; permutation_index++)
			{
				s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);

				variant_permutation->flags &= MASK(k_number_of_model_variant_permutation_flags);
			}
		}
	}

	for (variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
		long region_index;

		for (region_index = 0; region_index < variant->regions.count; region_index++)
		{
			unsigned long used_variant_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_variants_per_model)];

			csmemset(used_variant_bitvector, 0, sizeof(used_variant_bitvector));
			BIT_VECTOR_SET_FLAG(used_variant_bitvector, variant_index, true);
			model_postprocess_variant_inherit_permutations_recursive(model_index, variant_index, region_index, used_variant_bitvector);
		}
	}

	for (variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
		long region_index;

		for (region_index = 0; region_index < variant->regions.count; region_index++)
		{
			s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);
			long source_permutation_index = NONE;
			long permutation_index;

			for (permutation_index = 0; permutation_index < variant_region->permutations.count; permutation_index++)
			{
				s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);

				if (TEST_FLAG(variant_permutation->flags, _model_variant_permutation_copy_states_to_all_permutations_bit))
				{
					if (source_permutation_index == NONE)
					{
						source_permutation_index = permutation_index;
					}
					else
					{
						error(_error_silent, "### WARNING model '%s' variant '%s' region '%s' has more than one permutation marked as copy-all-states",
							tag_get_name(model_index),
							string_id_get_string_const(variant->name),
							string_id_get_string_const(variant_region->region_name));
					}
				}
			}

			if (source_permutation_index != NONE)
			{
				for (permutation_index = 0; permutation_index < variant_region->permutations.count; permutation_index++)
				{
					if (permutation_index != source_permutation_index)
					{
						model_postprocess_variant_inherit_states(model_index, variant_index, region_index, permutation_index, variant_index, region_index, source_permutation_index);
					}
				}
			}
		}
	}
}

static void model_postprocess_variant_regions(long model_index, long variant_index)
{
	s_model_definition *model = model_definition_get(model_index);
	s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
	unsigned long used_region_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_REGIONS_PER_MODEL)];
	long valid_region_count = 0;
	long region_index;

	csmemset(used_region_bitvector, 0, sizeof(used_region_bitvector));
	csmemset(variant->runtime_variant_region_indices, NONE, sizeof(variant->runtime_variant_region_indices));

	for (region_index = 0; region_index < variant->regions.count; region_index++)
	{
		s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);
		long runtime_region_index = model_find_region_by_name(model_index, variant_region->region_name);

		if (runtime_region_index != NONE && !BIT_VECTOR_TEST_FLAG(used_region_bitvector, runtime_region_index))
		{
			variant->runtime_variant_region_indices[runtime_region_index] = (char)valid_region_count;
			valid_region_count++;
			variant_region->runtime_region_index = (char)runtime_region_index;
			BIT_VECTOR_SET_FLAG(used_region_bitvector, runtime_region_index, true);
			model_postprocess_variant_permutations(model_index, variant_index, region_index);
		}
		else
		{
			error(_error_silent, "### WARNING model '%s' variant '%s' %s region '%s'",
				tag_get_name(model_index),
				string_id_get_string_const(variant->name),
				runtime_region_index == NONE ? "cannot find" : "has duplicate",
				string_id_get_string_const(variant_region->region_name));
			variant_region->runtime_region_index = NONE;
		}
	}
}

static void model_postprocess_variants(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	string_id variant_names[k_maximum_variants_per_model];
	long variant_index;

	for (variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);

		if (variant->name != _string_id_empty_string)
		{
			bool duplicate = false;
			long index;

			for (index = 0; index < variant_index; index++)
			{
				if (variant_names[index] == variant->name)
				{
					duplicate = true;
					break;
				}
			}

			if (!duplicate)
			{
				model_postprocess_variant_regions(model_index, variant_index);
			}
			else
			{
				error(_error_silent, "### WARNING model '%s' has duplicate variant '%s'", tag_get_name(model_index), string_id_get_string_const(variant->name));
				variant->name = _string_id_empty_string;
			}
		}

		variant_names[variant_index] = variant->name;
	}
}

static bool model_postprocess(long tag_index, bool for_editing)
{
	bool success = true;

	model_postprocess_build_materials_from_collision_model(tag_index);

	if (!for_editing)
	{
		s_model_definition *model = model_definition_get(tag_index);

		if (model->render_model.index != NONE)
		{
			model_postprocess_build_regions_from_render_model(tag_index);
		}
		else if (model->collision_model.index != NONE)
		{
			model_postprocess_build_regions_from_collision_model(tag_index);
		}
		else
		{
			error(_error_silent, "### ERROR model '%s' has neither a render model or a collision model", tag_get_name(tag_index));
			success = false;
		}

		if (success)
		{
			model_postprocess_materials(tag_index);
			model_postprocess_lod(tag_index);
			model_postprocess_validate_collision_model(tag_index);
			model_postprocess_validate_animation_graph(tag_index);
			model_postprocess_validate_physics_model(tag_index);
			model_postprocess_variant_inheritance(tag_index);
			model_postprocess_variants(tag_index);
			model_postprocess_clean_variants(tag_index);
			model_postprocess_damage_resistance(tag_index);
			model_postprocess_damage_info(tag_index);
		}
	}

	return success;
}

#endif // TAG_BUILD
