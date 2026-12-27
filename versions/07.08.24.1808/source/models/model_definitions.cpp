/* ---------- headers */

#include "cseries/cseries.h"
#include "models/model_definitions.h"
#ifdef TAG_BUILD
#include "animations/animation_definitions.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "game/materials.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage_resistances.h"
#include "physics/collision_model_definitions.h"
#include "physics/physics_model_definitions.h"
#include "scenario/scenario_load_parameters.h"
#include "shaders/shader_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_string_editor.h"
#include "units/dialogue_definitions.h"
#include "architect/h2alang/h2alang.h"

#include <string.h>
#endif

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "..\\models\\model_definitions.cpp"

#define PHYSICS_DEFINITION_TAG 'phys'

enum
{
	k_model_error_length = 256,
	k_model_load_parameter_length = 32,
	MAXIMUM_STATES_PER_MODEL_PERMUTATION = 10,
	k_maximum_objects_per_model_variant = 16,
	MAXIMUM_MODEL_TARGETS_PER_MODEL = 32
};

/* the states of the first version: the last four became flags */
enum
{
	_model_state_v1_blurred = k_number_of_model_states,
	_model_state_v1_very_blurred,
	_model_state_v1_shield_active,
	_model_state_v1_shield_inactive,
	k_number_of_model_states_v1
};

enum
{
	_model_variant_region_inherited_bit = 0
};

enum
{
	_model_variant_permutation_copy_states_to_all_permutations_bit = 0,
	k_number_of_model_variant_permutation_flags,

	_model_variant_permutation_inherited_bit = k_number_of_model_variant_permutation_flags
};

enum
{
	_model_private_contains_render_only_nodes_bit = 0,
	k_number_of_model_private_flags
};

/* ---------- macros */

#define collision_model_definition_get(index) ((collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, index))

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
	tag_block model_object_data;
};

struct s_model_variant_state_v1
{
	string_id permutation_name;
	short pad;
	word state;
};

typedef c_static_array<s_model_variant_state, MAXIMUM_PERMUTATIONS_PER_MODEL_REGION> c_permutation_states;
typedef c_static_array<long, MAXIMUM_PERMUTATIONS_PER_MODEL_REGION> c_permutation_order;

/* ---------- prototypes */

static bool model_variant_state_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static wchar_t *model_material_format(long tag_index, tag_block *block, long element_index, wchar_t *buffer, long buffer_size);
static tag_block *model_damage_section_block_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address);
static bool model_damage_section_block_match(tag_field const *field, tag_block_definition const *block_definition);
static bool model_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool model_postprocess(long tag_index, bool for_editing);

void physics_model_flag_deterministic_nodes(long physics_model_definition_index, c_static_flags<255> *deterministic_nodes);

#endif // TAG_BUILD

/* ---------- globals */

char const *global_model_state_names[k_number_of_model_states] =
{
	"standard",
	"minor damage",
	"medium damage",
	"major damage",
	"destroyed"
};

#ifdef TAG_BUILD

extern bool g_cache_file_build_in_progress;

/* the names of all materials, for the editor of the string ids */
class c_material_string_editor;
extern c_material_string_editor g_material_string_editor;

extern tag_block_definition global_damage_section_block;
extern tag_block_definition model_variant_block;
extern enum_definition global_material_type_enum;
extern tag_reference_definition global_shader_reference;

static real const default_cutoff_distances[NUMBER_OF_GEOMETRY_DETAIL_LEVELS] = { 10.0f, 8.0f, 6.0f, 4.0f, 2.0f, 0.0f };

/* ---------- definitions */

TAG_ENUM(model_object_data_type_enum, 3)
{
	"not set",
	"user defined",
	"auto generated"
};

TAG_BLOCK(model_object_data_block, 1, sizeof(s_model_object_data), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &model_object_data_type_enum },
	FIELD_PAD(2),
	{ _field_real_point3d, "offset*" },
	{ _field_real, "radius*" },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(model_variant_state_looping_effect_reference, EFFECT_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(model_render_model_reference, RENDER_MODEL_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(model_collision_model_reference, COLLISION_MODEL_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(model_physics_reference, PHYSICS_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(model_physics_model_reference, PHYSICS_MODEL_DEFINITION_TAG);

static tag_reference_definition model_variant_object_child_object_reference = { 2, OBJECT_DEFINITION_TAG };

static tag_reference_definition model_variant_dialogue_reference = { 2, DIALOGUE_DEFINITION_TAG };

TAG_ENUM(model_shadow_fade_distance_enum, 6)
{
	"fade at super high detail level",
	"fade at high detail level",
	"fade at medium detail level",
	"fade at low detail level",
	"fade at super low detail level",
	"fade never"
};

TAG_FLAGS(model_variant_permutation_flags, k_number_of_model_variant_permutation_flags)
{
	"copy states to all permutations"
};

char const *global_model_state_enum_strings[k_number_of_model_states] =
{
	"default",
	"minor damage",
	"medium damage",
	"major damage",
	"destroyed"
};

enum_definition global_model_state_enum = { k_number_of_model_states, global_model_state_enum_strings };

TAG_ENUM(model_variant_state_v1_enum, k_number_of_model_states_v1)
{
	"default",
	"minor damage",
	"medium damage",
	"major damage",
	"destroyed",
	"blurred (DEPRECIATED)",
	"very blurred (DEPRECIATED)",
	"shield active (DEPRECIATED)",
	"shield inactive (DEPRECIATED)"
};

TAG_FLAGS(model_variant_state_property_flags, k_number_of_model_state_property_flags)
{
	"blurred",
	"hella blurred",
	"shielded"
};

static tag_field model_variant_state_fields_v1[] =
{
	{ _field_string_id, "permutation name" },
	FIELD_PAD(2),
	{ _field_enum, "state^", &model_variant_state_v1_enum },
	FIELD_TERMINATOR
};

static tag_field model_variant_state_fields_v2[] =
{
	{ _field_string_id, "permutation name" },
	FIELD_PAD(1),
	{ _field_byte_flags, "property flags", &model_variant_state_property_flags },
	{ _field_enum, "state^", &global_model_state_enum },
	{ _field_tag_reference, "looping effect#played while the model is in this state", &model_variant_state_looping_effect_reference },
	{ _field_string_id, "looping effect marker name" },
	{ _field_real_fraction, "initial probability" },
	FIELD_TERMINATOR
};

static tag_field_set model_variant_state_block_field_sets[] =
{
	TAG_FIELD_SET(model_variant_state_fields_v1, 0, model_variant_state_convert_v1, sizeof(s_model_variant_state_v1)),
	TAG_FIELD_SET(model_variant_state_fields_v2, 0, NULL, sizeof(s_model_variant_state))
};

static TAG_BLOCK_WITH_FIELD_SETS(model_variant_state_block, "model_variant_state_block", MAXIMUM_STATES_PER_MODEL_PERMUTATION, model_variant_state_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK_NAMED(model_variant_permutation_block, "permutation", MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, sizeof(s_model_variant_permutation), NULL, NULL, NULL)
{
	{ _field_string_id, "permutation name^" },
	FIELD_PAD(1),
	{ _field_byte_flags, "flags", &model_variant_permutation_flags },
	FIELD_PAD(2),
	{ _field_real, "probability:(0,+inf)" },
	{ _field_block, "states", &model_variant_state_block },
	FIELD_PAD(5),
	FIELD_PAD(7),
	FIELD_TERMINATOR
};

TAG_ENUM(model_variant_region_sort_order_enum, 12)
{
	"no sorting",
	"-5 (closest)",
	"-4",
	"-3",
	"-2",
	"-1",
	"0 (same as model)",
	"1",
	"2",
	"3",
	"4",
	"5 (farthest)"
};

TAG_BLOCK_NAMED(model_variant_region_block, "region", MAXIMUM_REGIONS_PER_MODEL, sizeof(s_model_variant_region), NULL, NULL, NULL)
{
	{ _field_string_id, "region name^:must match region name in render_model" },
	FIELD_PAD(1),
	FIELD_PAD(1),
	{ _field_short_block_index, "parent variant", &model_variant_block },
	{ _field_block, "permutations", &model_variant_permutation_block },
	{ _field_enum, "sort order#negative values mean closer to the camera", &model_variant_region_sort_order_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(model_variant_object_block, "object", k_maximum_objects_per_model_variant, sizeof(s_model_variant_object), NULL, NULL, NULL)
{
	{ _field_string_id, "parent marker^" },
	{ _field_string_id, "child marker" },
	{ _field_tag_reference, "child object", &model_variant_object_child_object_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(model_variant_block, "variant", k_maximum_variants_per_model, sizeof(s_model_variant), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	FIELD_PAD(16),
	{ _field_block, "regions", &model_variant_region_block },
	{ _field_block, "objects", &model_variant_object_block },
	FIELD_PAD(8),
	{ _field_string_id, "dialogue sound effect" },
	{ _field_tag_reference, "dialogue", &model_variant_dialogue_reference },
	FIELD_TERMINATOR
};

s_block_index_custom_search_definition model_material_damage_section_search = { model_damage_section_block_search, model_damage_section_block_match };

TAG_BLOCK_NAMED(model_material_block, "material", MAXIMUM_MATERIALS_PER_MODEL, sizeof(s_model_material), NULL, model_material_format, NULL)
{
	{ _field_string_id, "material name" },
	{ _field_enum, "material type", &global_material_type_enum },
	{ _field_short_block_index_custom_search, "damage section", &model_material_damage_section_search },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "global material name", &g_material_string_editor, TAG_STRING_EDITOR_ID },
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

TAG_FLAGS(model_flags, k_number_of_model_flags)
{
	"active camo always on",
	"active camo always merge",
	"active camo never merge"
};

TAG_FLAGS(model_runtime_flags, k_number_of_model_private_flags)
{
	"contains run-time nodes"
};

TAG_FLAGS(model_target_lock_on_data_flags, k_number_of_model_target_lock_on_flags)
{
	"locked by human tracking",
	"locked by plasma tracking",
	"headshot",
	"vulnerable",
	"alwas locked by plasma tracking"
};

TAG_STRUCT(model_target_lock_on_data_struct, 'MTLO', "", sizeof(struct s_model_target_lock_on_data))
{
	FIELD_EXPLANATION("lock-on fields", ""),
	{ _field_long_flags, "flags", &model_target_lock_on_data_flags },
	{ _field_real, "lock on distance" },
	FIELD_TERMINATOR
};

TAG_BLOCK(model_target_block, MAXIMUM_MODEL_TARGETS_PER_MODEL, sizeof(s_model_target), NULL, NULL, NULL)
{
	{ _field_string_id, "marker name^#multiple markers become multiple spheres of the same radius" },
	{ _field_real, "size#sphere radius" },
	{ _field_angle, "cone angle#the target is only visible when viewed within this angle of the marker's x axis" },
	{ _field_short_block_index_custom_search, "damage section#the target is associated with this damage section", &model_material_damage_section_search },
	{ _field_short_block_index, "variant#the target will only appear with this variant", &model_variant_block },
	{ _field_real_fraction, "targeting relevance#higher relevances turn into stronger magnetisms" },
	{ _field_struct, "lock-on data", &model_target_lock_on_data_struct },
	FIELD_TERMINATOR
};

static tag_field model_group_tags_v1[] =
{
	FIELD_EXPLANATION("MODEL", ""),
	{ _field_tag_reference, "render model", &model_render_model_reference },
	{ _field_tag_reference, "collision model", &model_collision_model_reference },
	{ _field_tag_reference, "animation", &global_animation_graph_reference },
	{ _field_tag_reference, "physics", &model_physics_reference },
	{ _field_tag_reference, "physics model", &model_physics_model_reference },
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
	{ _field_enum, "shadow fade distance", &model_shadow_fade_distance_enum },
	FIELD_PAD(2),
	{ _field_block, "variants", &model_variant_block },
	{ _field_block, "materials", &model_material_block },
	{ _field_block, "new damage info", &global_damage_info_block },
	FIELD_PAD(12),
	{ _field_block, "", &model_region_block },
	{ _field_block, "", &model_node_block },
	FIELD_PAD(4),
	{ _field_block, "model object data", &model_object_data_block },
	FIELD_TERMINATOR
};

static tag_field model_group_tags_v2[] =
{
	FIELD_EXPLANATION("MODEL", ""),
	FIELD_CUSTOM('hlmt'),
	{ _field_tag_reference, "render model", &model_render_model_reference },
	{ _field_tag_reference, "collision model", &model_collision_model_reference },
	{ _field_tag_reference, "animation", &global_animation_graph_reference },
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
	{ _field_enum, "shadow fade distance", &model_shadow_fade_distance_enum },
	FIELD_PAD(2),
	{ _field_block, "variants", &model_variant_block },
	{ _field_block, "materials", &model_material_block },
	{ _field_block, "new damage info", &global_damage_info_block },
	{ _field_block, "targets", &model_target_block },
	{ _field_block, "", &model_region_block },
	{ _field_block, "", &model_node_block },
	FIELD_PAD(4),
	{ _field_block, "model object data", &model_object_data_block },
	FIELD_EXPLANATION("more stuff", ""),
	{ _field_tag_reference, "default dialogue#The default dialogue tag for this model (overriden by variants)", &model_variant_dialogue_reference },
	{ _field_tag_reference, "UNUSED*", &global_shader_reference },
	{ _field_long_flags, "flags", &model_flags },
	{ _field_string_id, "default dialogue effect#The default dialogue tag for this model (overriden by variants)" },
	{ _field_array_start, "render-only node flags*", (void *)sizeof(c_static_flags<MAXIMUM_NODES_PER_MODEL>) },
	{ _field_char_integer, "" },
	FIELD_ARRAY_END,
	{ _field_array_start, "render-only section flags*", (void *)sizeof(c_static_flags<MAXIMUM_NODES_PER_MODEL>) },
	{ _field_char_integer, "" },
	FIELD_ARRAY_END,
	{ _field_long_flags, "runtime flags*", &model_runtime_flags },
	{ _field_block, "scenario load parameters", &global_scenario_load_parameters_block },
	FIELD_EXPLANATION("HOLOGRAM", "hologram shader is applied whenever the control function from it's object is non-zero"),
	{ _field_tag_reference, "hologram shader", &global_shader_reference },
	{ _field_string_id, "hologram control function" },
	FIELD_TERMINATOR
};

static tag_field_set model_block_field_sets[] =
{
	TAG_FIELD_SET(model_group_tags_v1, 0, model_convert_v1, sizeof(struct s_model_definition_v1)),
	TAG_FIELD_SET(model_group_tags_v2, 0, NULL, sizeof(struct s_model_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(model_block, "model", 1, model_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(model, MODEL_DEFINITION_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, model_postprocess, model_block);

/* ---------- code */

static bool model_variant_state_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_model_variant_state_v1 const *old_state = (s_model_variant_state_v1 const *)old_elements;
	s_model_variant_state *new_state = (s_model_variant_state *)new_elements;

	new_state->permutation_name = old_state->permutation_name;

	if (old_state->state >= k_number_of_model_states)
	{
		new_state->state = _model_state_default;

		switch (old_state->state)
		{
		case _model_state_v1_blurred:
			new_state->state_property_flags = FLAG(_model_state_property_blurred_bit);
			break;

		case _model_state_v1_very_blurred:
			new_state->state_property_flags = FLAG(_model_state_property_very_blurred_bit);
			break;

		case _model_state_v1_shield_active:
			break;

		case _model_state_v1_shield_inactive:
			new_state->state_property_flags = FLAG(_model_state_property_shield_inactive_bit);
			break;

		default:
			match_unreachable(THIS_FILE, 650);
			break;
		}
	}
	else
	{
		new_state->state = old_state->state;
		new_state->state_property_flags = 0;
	}

	return true;
}

static wchar_t *model_material_format(long tag_index, tag_block *block, long element_index, wchar_t *buffer, long buffer_size)
{
	s_model_material const *material = TAG_BLOCK_GET_ELEMENT(block, element_index, s_model_material const);

	match_assert(THIS_FILE, 690, material);

	if (material->global_material_name != _string_id_empty_string)
	{
		csnzprintf(buffer, buffer_size, L"%s (%s)", c_string_converter(string_id_get_string_const(material->name)).get_wide(), c_string_converter(string_id_get_string_const(material->global_material_name)).get_wide());
	}
	else
	{
		csstrnzcpy(buffer, c_string_converter(string_id_get_string_const(material->name)).get_wide(), buffer_size);
	}

	return buffer;
}

static tag_block *model_damage_section_block_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address)
{
	tag_block *result = NULL;
	s_model_definition *model = model_definition_get(tag_index);

	match_assert(THIS_FILE, 746, model);

	if (model->damage_info.count > 0)
	{
		s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model->damage_info, 0, s_model_damage_info);

		result = &damage_info->damage_sections;
	}

	return result;
}

static bool model_damage_section_block_match(tag_field const *field, tag_block_definition const *block_definition)
{
	return block_definition == &global_damage_section_block;
}

static void model_strip_variant(long model_index, char const *variant_name)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 1033, model);
	bool variant_found = false;
	long variant_index;

	for (variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);

		if (strcmp(variant_name, string_id_get_string_const(variant->name)) == 0)
		{
			variant->name = _string_id_empty_string;
			variant_found = true;
			break;
		}
	}

	if (!variant_found)
	{
		error(_error_silent, "### ERROR model '%s' could not find variant '%s' to strip", tag_get_name(model_index), variant_name);
	}
}

static void model_strip_dialogue(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	long variant_index;

	tag_reference_set(&model->default_dialogue, NONE, "");

	for (variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);

		tag_reference_set(&variant->dialogue, NONE, "");
	}
}

/* The material of the shader whose name the name of the collision material ends with. */
static c_global_material_type model_find_material_type_from_shaders(long render_model_index, string_id material_name)
{
	c_global_material_type material_type = k_global_material_type_invalid;

	if (render_model_index != NONE)
	{
		char const *material_name_string = string_id_get_string_const(material_name);
		match_assert(THIS_FILE, 1224, material_name_string);
		unsigned long name_length = strlen(material_name_string);
		render_model_definition *render_model = render_model_definition_get(render_model_index);
		match_assert(THIS_FILE, 1228, render_model);
		long material_count = render_model->materials.count;
		long material_index;

		for (material_index = 0; material_index < material_count; material_index++)
		{
			geometry_material *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, material_index, geometry_material);

			if (material->shader.index != NONE)
			{
				char const *shader_name = tag_name_strip_path(material->shader.name);
				unsigned long shader_name_length = strlen(shader_name);

				if (name_length >= shader_name_length && csstricmp(&material_name_string[name_length - shader_name_length], shader_name) == 0)
				{
					/* the model does not depend on the shader */
					c_tag_group_dependencies_tracking_suspender suppress_shader_dependency;

					material_type = global_material_name_resolve(((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, material->shader.index))->material_name);
					break;
				}
			}
		}
	}

	return material_type;
}

static bool model_lod_distances_valid(real const *max_distances)
{
	bool result = false;

	match_assert(THIS_FILE, 1261, max_distances);

	if (max_distances[0] > 0.0f &&
		max_distances[1] <= max_distances[0] &&
		max_distances[2] <= max_distances[1] &&
		max_distances[3] <= max_distances[2] &&
		max_distances[4] <= max_distances[3] &&
		max_distances[5] == 0.0f)
	{
		result = true;
	}

	return result;
}

static void model_lod_set_default_distances(real *max_distances)
{
	match_assert(THIS_FILE, 1282, max_distances);

	csmemcpy(max_distances, default_cutoff_distances, sizeof(default_cutoff_distances));
}

static void model_postprocess_lod(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 1292, model);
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

	if (!model_lod_distances_valid(model->level_of_detail.cutoff_distances))
	{
		if (distances_set)
		{
			error(_error_category_objects, _error_silent, "### WARNING model '%s' level of detail distances are incorrect (must be in descending order)", tag_get_name(model_index));
		}

		model_lod_set_default_distances(model->level_of_detail.cutoff_distances);
	}

	if (model->level_of_detail.begin_fade_distance == 0.0f && model->level_of_detail.disappear_distance == 0.0f)
	{
		real begin_fade_scale = 60.0f;
		real disappear_scale = 80.0f;
		s_model_object_data *object_data = model->model_object_data.count > 0 ? TAG_BLOCK_GET_ELEMENT(&model->model_object_data, 0, s_model_object_data) : NULL;

		if (object_data)
		{
			model->level_of_detail.begin_fade_distance = begin_fade_scale * object_data->bounding_sphere_radius;
			model->level_of_detail.disappear_distance = disappear_scale * object_data->bounding_sphere_radius;
		}
		else
		{
			error(_error_category_objects, _error_silent, "### WARNING model '%s' didn't have begin fade or max draw distances set and we couldn't build defaults", tag_get_name(model_index));
		}
	}
}

static void model_postprocess_build_regions_from_render_model(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 1343, model);
	render_model_definition *render_model = render_model_definition_get(model->render_model.index);
	long region_index;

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

	for (long node_index = 0; node_index < render_model->nodes.count; node_index++)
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
	match_assert(THIS_FILE, 1415, model);
	collision_model_definition *collision_model = collision_model_definition_get(model->collision_model.index);
	long region_index;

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

	for (long node_index = 0; node_index < collision_model->nodes.count; node_index++)
	{
		collision_model_node *collision_node = TAG_BLOCK_GET_ELEMENT(&collision_model->nodes, node_index, collision_model_node);
		s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);

		node->name = collision_node->name;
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
	match_assert(THIS_FILE, 1489, model);

	if (model->collision_model.index != NONE)
	{
		collision_model_definition *collision_model = collision_model_definition_get(model->collision_model.index);
		char failure_reason[k_model_error_length] = "";
		bool failed = false;

		if (!failed)
		{
			if (collision_model->nodes.count != model->runtime_nodes.count)
			{
				csstrnzcpy(failure_reason, "node counts don't match", sizeof(failure_reason));
				failed = true;
			}
		}

		if (!failed)
		{
			for (long node_index = 0; !failed && node_index < model->runtime_nodes.count; node_index++)
			{
				s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);
				collision_model_node *collision_node = TAG_BLOCK_GET_ELEMENT(&collision_model->nodes, node_index, collision_model_node);

				if (collision_node->parent_node_index != node->parent_node_index ||
					collision_node->first_child_node_index != node->first_child_node_index ||
					collision_node->next_sibling_node_index != node->next_sibling_node_index)
				{
					csstrnzcpy(failure_reason, "node graph doesn't match", sizeof(failure_reason));
					failed = true;
					break;
				}
			}
		}

		if (!failed)
		{
			for (long region_index = 0; !failed && region_index < collision_model->regions.count; region_index++)
			{
				collision_model_region *collision_region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);
				long index;
				bool found = false;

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
					failed = true;
					break;
				}
			}
		}

		if (!failed)
		{
			for (long model_region_index = 0; !failed && model_region_index < model->runtime_regions.count; model_region_index++)
			{
				s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, model_region_index, s_model_region);

				if (region->collision_region_index != NONE)
				{
					collision_model_region *collision_region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region->collision_region_index, collision_model_region);

					for (long permutation_index = 0; !failed && permutation_index < region->permutations.count; permutation_index++)
					{
						s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);
						bool found = false;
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
							match_assert(THIS_FILE, 1599, collision_region->permutations.count>0);
							permutation->collision_permutation_index = 0;
						}
					}
				}
			}
		}

		if (!failed)
		{
			unsigned long matched_collision_materials[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_MATERIALS_PER_MODEL)];
			unsigned long matched_damage_materials[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_MATERIALS_PER_MODEL)];

			csmemset(matched_collision_materials, 0, sizeof(matched_collision_materials));
			csmemset(matched_damage_materials, 0, sizeof(matched_damage_materials));

			for (long material_index = 0; material_index < model->materials.count; material_index++)
			{
				s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);
				long collision_material_index;

				material->runtime_collision_material_index = NONE;
				material->runtime_damage_material_index = NONE;

				for (collision_material_index = 0; collision_material_index < collision_model->materials.count; collision_material_index++)
				{
					collision_model_material *collision_material = TAG_BLOCK_GET_ELEMENT(&collision_model->materials, collision_material_index, collision_model_material);

					if (collision_material->name == material->name)
					{
						material->runtime_collision_material_index = (short)collision_material_index;
						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1634, matched_collision_materials), collision_material_index, true);
						break;
					}
				}

				if (material->runtime_collision_material_index == NONE)
				{
					error(_error_category_objects, _error_silent, "### ERROR model '%s' material '%s' doesn't exist in the collision model", tag_get_name(model_index), string_id_get_string_const(material->name));
				}
			}

			for (long collision_material_index = 0; collision_material_index < collision_model->materials.count; collision_material_index++)
			{
				collision_model_material *collision_material = TAG_BLOCK_GET_ELEMENT(&collision_model->materials, collision_material_index, collision_model_material);

				if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1655, matched_collision_materials), collision_material_index))
				{
					error(_error_category_objects, _error_silent, "### WARNING model '%s' does not define material type for collision material '%s'", tag_get_name(model_index), string_id_get_string_const(collision_material->name));
				}
			}
		}

		if (failed)
		{
			error(_error_category_objects, _error_silent, "### WARNING model '%s' collision model %s (will not be collideable)", tag_get_name(model_index), failure_reason);
			model->collision_model.index = NONE;
		}
	}
}

static void model_postprocess_validate_animation_graph(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 1681, model);

	if (model->animation_graph.index != NONE)
	{
		c_model_animation_graph const *graph = c_model_animation_graph::get(model->animation_graph.index);
		char failure_reason[k_model_error_length] = "";
		bool failed = false;

		if (graph->get_node_count() != model->runtime_nodes.count)
		{
			csstrnzcpy(failure_reason, "node counts don't match", sizeof(failure_reason));
			failed = true;
		}

		if (!failed)
		{
			for (long node_index = 0; node_index < model->runtime_nodes.count; node_index++)
			{
				s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);
				animation_graph_node const *graph_node = graph->get_node(node_index);

				if (graph_node->name != node->name ||
					graph_node->parent_node_index != node->parent_node_index ||
					graph_node->first_child_node_index != node->first_child_node_index ||
					graph_node->next_sibling_node_index != node->next_sibling_node_index)
				{
					csnzprintf(failure_reason, sizeof(failure_reason), "node graph doesn't match at #%d '%s'/'%s'", node_index, string_id_get_string_const(node->name), string_id_get_string_const(graph_node->name));
					failed = true;
					break;
				}
			}
		}

		if (!failed)
		{
			for (short animation_index = 0; animation_index < graph->get_animation_count(); animation_index++)
			{
				c_animation_id animation_id;
				c_model_animation const *animation;

				animation_id.set_index(animation_index);
				animation = graph->get_animation_interface(animation_id);

				if (model->runtime_nodes.count == animation->get_node_count() &&
					(model->runtime_node_list_checksum == 0 || animation->get_node_checksum() == 0 || model->runtime_node_list_checksum == animation->get_node_checksum()))
				{
				}
				else
				{
					csnzprintf(failure_reason, sizeof(failure_reason), "animation '%s' node count/checksum doesn't match", animation->get_name());
					failed = true;
					break;
				}
			}
		}

		if (failed)
		{
			error(_error_category_objects, _error_silent, "### WARNING model '%s' animation graph %s (will not animate)", tag_get_name(model_index), failure_reason);
			model->animation_graph.index = NONE;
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
				state->state_property_flags = parent_state->state_property_flags;
			}
			else
			{
				error(_error_category_objects, _error_silent, "### ERROR model_postprocess_variant_inherit_states: model '%s' variant '%s' region '%s' permutation '%s' couldn't add state '%s'",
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
	long const flattened_state_count = k_number_of_model_states << k_number_of_model_state_property_flags;
	unsigned long used_flattened_state_flags[BIT_VECTOR_SIZE_IN_LONGS(flattened_state_count)];
	long state_index;

	csmemset(used_flattened_state_flags, 0, sizeof(used_flattened_state_flags));

	for (state_index = 0; state_index < variant_permutation->states.count; state_index++)
	{
		s_model_variant_state *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, state_index, s_model_variant_state);
		long flattened_state_index = (variant_state->state << k_number_of_model_state_property_flags) + variant_state->state_property_flags;

		match_assert(THIS_FILE, 2689, flattened_state_index>=0 && flattened_state_index<flattened_state_count);

		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2691, used_flattened_state_flags), flattened_state_index))
		{
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2693, used_flattened_state_flags), flattened_state_index, true);

			if (variant_state->permutation_name == _string_id_empty_string)
			{
				variant_state->runtime_permutation_index = NONE;
			}
			else
			{
				long runtime_permutation_index = model_find_permutation_by_name(model_index, variant_region->runtime_region_index, variant_state->permutation_name);

				if (runtime_permutation_index != NONE)
				{
					variant_state->runtime_permutation_index = (char)runtime_permutation_index;
				}
				else
				{
					char const *state_name = _tmpl_IN_RANGE<int>(variant_state->state, 0, k_number_of_model_states) ? global_model_state_names[variant_state->state] : "(error)";

					error(_error_category_objects, _error_silent, "### WARNING model '%s' variant '%s' region '%s' permutation '%s' state '%s' cannot find permutation '%s'",
						tag_get_name(model_index),
						string_id_get_string_const(variant->name),
						string_id_get_string_const(variant_region->region_name),
						string_id_get_string_const(variant_permutation->permutation_name),
						state_name,
						string_id_get_string_const(variant_state->permutation_name));
					variant_state->runtime_permutation_index = NONE;
				}
			}
		}
		else
		{
			char const *state_name = _tmpl_IN_RANGE<int>(variant_state->state, 0, k_number_of_model_states) ? global_model_state_names[variant_state->state] : "(error)";

			error(_error_category_objects, _error_silent, "### ERROR model '%s' variant '%s' region '%s' permutation '%s' has duplicate state '%s'",
				tag_get_name(model_index),
				string_id_get_string_const(variant->name),
				string_id_get_string_const(variant_region->region_name),
				string_id_get_string_const(variant_permutation->permutation_name),
				state_name);
			variant_state->state = NONE;
		}
	}
}

/* Removes everything that was found to be invalid. */
static void model_postprocess_clean_variants(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 2752, model);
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

					for (permutation_index = 0; permutation_index < variant_region->permutations.count; permutation_index++)
					{
						s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);
						long state_index;

						for (state_index = variant_permutation->states.count - 1; state_index >= 0; state_index--)
						{
							s_model_variant_state *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, state_index, s_model_variant_state);

							if (variant_state->state != (word)NONE)
							{
							}
							else
							{
								tag_block_delete_element(&variant_permutation->states, state_index);
							}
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

static void model_postprocess_resolve_references(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	long variant_index;

	resolve_tag_reference(&model->default_dialogue);

	for (variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
		long object_index;

		match_assert(THIS_FILE, 2825, variant->name!=_string_id_empty_string);

		resolve_tag_reference(&variant->dialogue);

		for (object_index = 0; object_index < variant->objects.count; object_index++)
		{
			s_model_variant_object *variant_object = TAG_BLOCK_GET_ELEMENT(&variant->objects, object_index, s_model_variant_object);

			resolve_tag_reference(&variant_object->child_object);
		}
	}
}

static bool model_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	if (version != 0)
	{
		match_vwarn(THIS_FILE, 397, false, "unknown model group version");
		return false;
	}

	long count = MIN(old_count, new_count);
	s_model_definition_v1 *old_models = (s_model_definition_v1 *)old_elements;
	s_model_definition *new_models = (s_model_definition *)new_elements;
	long index;

	for (index = 0; index < count; index++)
	{
		s_model_definition_v1 *old_model = &old_models[index];
		s_model_definition *new_model = &new_models[index];

		reassign_tag_reference_and_memory(&new_model->render_model, &old_model->render_model);
		reassign_tag_reference_and_memory(&new_model->collision_model, &old_model->collision_model);
		reassign_tag_reference_and_memory(&new_model->animation_graph, &old_model->animation_graph);
		reassign_tag_reference_and_memory(&new_model->physics, &old_model->physics);
		reassign_tag_reference_and_memory(&new_model->physics_model, &old_model->physics_model);
		new_model->level_of_detail.disappear_distance = old_model->maximum_draw_distance;
		new_model->level_of_detail.begin_fade_distance = old_model->maximum_draw_distance;
		csmemcpy(new_model->level_of_detail.cutoff_distances, old_model->cutoff_distances, sizeof(new_model->level_of_detail.cutoff_distances));
		new_model->level_of_detail.shadow_fade_distance = old_model->shadow_fade_distance;
		new_model->variants = old_model->variants;
		new_model->materials = old_model->materials;
		new_model->damage_info = old_model->damage_info;
		new_model->runtime_regions = old_model->runtime_regions;
		new_model->runtime_nodes = old_model->runtime_nodes;
		new_model->runtime_node_list_checksum = old_model->runtime_node_list_checksum;
		new_model->render_only_node_flags.clear();
		new_model->sections_requiring_render_only_nodes.clear();
	}

	return true;
}

static void model_postprocess_scenario_load_parameters(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	s_scenario_load_parameters *load_parameters = scenario_load_parameters_find(model_index, &model->scenario_load_parameters);

	if (load_parameters)
	{
		long string_offset = 0;
		char cull_string[k_model_load_parameter_length];
		char cull_parameter[k_model_load_parameter_length];

		while (scenario_load_parameters_next_command(&load_parameters->parameters, &string_offset, sizeof(cull_string), cull_string, sizeof(cull_parameter), cull_parameter))
		{
			if (strcmp(cull_string, "strip-variant") == 0)
			{
				model_strip_variant(model_index, cull_parameter);
			}
			else if (strcmp(cull_string, "strip-dialogue") == 0)
			{
				model_strip_dialogue(model_index);
			}
			else
			{
				error(_error_silent, "### ERROR model '%s': unknown load parameter command '%s' (recognized commands: strip-variant)", tag_get_name(model_index), cull_string);
			}
		}
	}

	tag_block_delete_all_elements(&model->scenario_load_parameters);
}

/* The materials of the model get the order of those of the collision model. */
static void model_postprocess_build_materials_from_collision_model(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 1088, model);
	long collision_model_index = model->collision_model.index;
	bool collision_model_loaded = false;

	if (collision_model_index == NONE)
	{
		collision_model_index = tag_loaded(COLLISION_MODEL_DEFINITION_TAG, model->collision_model.name);

		if (collision_model_index == NONE)
		{
			collision_model_index = tag_load(COLLISION_MODEL_DEFINITION_TAG, model->collision_model.name, FLAG(_tag_load_fail_silently_bit));
			collision_model_loaded = true;
		}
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
				s_model_material *model_material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);

				if (model_material->name == collision_material->name)
				{
					break;
				}
			}

			if (material_index >= model->materials.count)
			{
				material_index = tag_block_add_element(&model->materials);

				if (material_index != NONE)
				{
					s_model_material *model_material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);

					model_material->name = collision_material->name;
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

		if (collision_model_loaded)
		{
			tag_unload(collision_model_index);
		}
	}
}

static void model_postprocess_materials(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 1163, model);
	long material_index;

	for (material_index = 0; material_index < model->materials.count; material_index++)
	{
		s_model_material *model_material = TAG_BLOCK_GET_ELEMENT(&model->materials, material_index, s_model_material);

		model_material->runtime_material_type = global_material_name_resolve(model_material->global_material_name);

		if (!global_get_material(model_material->runtime_material_type))
		{
			bool report = model_material->global_material_name != _string_id_empty_string;

			model_material->runtime_material_type = global_material_name_resolve(model_material->name);

			if (!global_get_material(model_material->runtime_material_type))
			{
				model_material->runtime_material_type = model_find_material_type_from_shaders(model->render_model.index, model_material->name);

				if (!global_get_material(model_material->runtime_material_type))
				{
					report = true;
					model_material->runtime_material_type = k_global_material_type_default;
					match_assert(THIS_FILE, 1196, global_get_material(model_material->runtime_material_type) != NULL);
				}
			}

			if (report)
			{
				char const *global_material_name = string_id_get_string_const(model_material->global_material_name);
				char const *material_name = string_id_get_string_const(model_material->name);
				char const *missing_material_name = model_material->global_material_name != _string_id_empty_string ? global_material_name : material_name;

				error(_error_category_object_materials, _error_silent, "### WARNING model '%s' material '%s' ('%s') couldn't find a global material named '%s'",
					tag_get_name(model_index),
					material_name,
					global_material_name,
					missing_material_name);
			}
		}
	}
}

static void model_postprocess_variant_inherit_permutations_recursive(long model_index, long variant_index, long region_index, unsigned long *used_variant_bitvector)
{
	s_model_definition *model = model_definition_get(model_index);
	s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
	s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);

	match_assert(THIS_FILE, 2299, used_variant_bitvector);

	if (variant_region->parent_variant_index != NONE && !TEST_FLAG(variant_region->flags, _model_variant_region_inherited_bit))
	{
		if (variant_region->parent_variant_index != variant_index)
		{
			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2307, used_variant_bitvector), variant_region->parent_variant_index))
			{
				s_model_variant *parent_variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_region->parent_variant_index, s_model_variant);
				long parent_region_index = NONE;
				long parent_variant_region_index;

				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2313, used_variant_bitvector), variant_region->parent_variant_index, true);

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
								error(_error_category_objects, _error_silent, "### ERROR model_postprocess_variant_inherit_permutations: model '%s' variant '%s' region '%s' couldn't add permutation '%s'",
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

					SET_FLAG(variant_region->flags, _model_variant_region_inherited_bit, true);
				}
			}
			else
			{
				error(_error_category_objects, _error_silent, "### WARNING model '%s' variant '%s' region '%s' has cyclic inheritance",
					tag_get_name(model_index),
					string_id_get_string_const(variant->name),
					string_id_get_string_const(variant_region->region_name));
			}
		}
		else
		{
			error(_error_category_objects, _error_silent, "### WARNING model '%s' variant '%s' region '%s' tried to inherit itself",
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
	long permutation_index;

	for (permutation_index = 0; permutation_index < variant_region->permutations.count; permutation_index++)
	{
		s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);

		if (variant_permutation->permutation_name == _string_id_empty_string)
		{
			variant_permutation->runtime_permutation_index = NONE;
		}
		else
		{
			long runtime_permutation_index = model_find_permutation_by_name(model_index, variant_region->runtime_region_index, variant_permutation->permutation_name);

			if (runtime_permutation_index != NONE)
			{
				variant_permutation->runtime_permutation_index = (char)runtime_permutation_index;
			}
			else
			{
				error(_error_category_objects, _error_silent, "### WARNING model '%s' variant '%s' region '%s' cannot find permutation '%s'",
					tag_get_name(model_index),
					string_id_get_string_const(variant->name),
					string_id_get_string_const(variant_region->region_name),
					string_id_get_string_const(variant_permutation->permutation_name));
				variant_permutation->runtime_permutation_index = NONE;
			}
		}

		total_probability += MAX(0.0f, variant_permutation->probability);
		model_postprocess_variant_states(model_index, variant_index, region_index, permutation_index);
	}

	for (permutation_index = 0; permutation_index < variant_region->permutations.count; permutation_index++)
	{
		s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, permutation_index, s_model_variant_permutation);

		if (total_probability <= 0.0f)
		{
			variant_permutation->probability = 1.0f / variant_region->permutations.count;
		}
		else
		{
			variant_permutation->probability = MAX(0.0f, variant_permutation->probability / total_probability);
		}
	}
}

/* Finds the nodes that only the renderer needs: everything else has to be the same on all machines. */
static void model_postprocess_render_only_nodes(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);

	model->render_only_node_flags.clear();
	model->sections_requiring_render_only_nodes.clear();
	SET_FLAG(model->private_flags, _model_private_contains_render_only_nodes_bit, false);

	if (g_cache_file_build_in_progress)
	{
		c_static_flags<MAXIMUM_NODES_PER_MODEL> deterministic_node_flags;
		long node_index;

		deterministic_node_flags.clear();
		deterministic_node_flags.set(MODEL_ROOT_NODE_INDEX, true);

		if (model->render_model.index != NONE)
		{
			render_model_flag_deterministic_nodes(model->render_model.index, &deterministic_node_flags);
		}

		if (model->collision_model.index != NONE)
		{
			collision_model_flag_deterministic_nodes(model->collision_model.index, &deterministic_node_flags);
		}

		if (model->physics_model.index != NONE)
		{
			physics_model_flag_deterministic_nodes(model->physics_model.index, &deterministic_node_flags);
		}

		if (model->animation_graph.index != NONE)
		{
			animation_graph_flag_deterministic_nodes(model->animation_graph.index, &deterministic_node_flags);
		}

		for (node_index = model->runtime_nodes.count - 1; node_index >= 0; node_index--)
		{
			if (deterministic_node_flags.test(node_index))
			{
				s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);

				if (node->parent_node_index != NONE)
				{
					deterministic_node_flags.set(node->parent_node_index, true);
				}
			}
		}

		model->render_only_node_flags.copy(&deterministic_node_flags);
		model->render_only_node_flags.invert_bits();
		model->render_only_node_flags.keep_range(model->runtime_nodes.count);
		SET_FLAG(model->private_flags, _model_private_contains_render_only_nodes_bit, !model->render_only_node_flags.is_clear());

		if (!model->render_only_node_flags.is_clear() && model->render_model.index != NONE)
		{
			render_model_flag_sections_which_require_render_only_nodes(model->render_model.index, &model->render_only_node_flags, &model->sections_requiring_render_only_nodes);
		}
	}
}

long model_count_render_only_nodes(long model_index)
{
	long result = 0;

	if (model_index != NONE)
	{
		s_model_definition *model;

		model_postprocess_render_only_nodes(model_index);
		model = model_definition_get(model_index);
		result = bit_vector_count_bits(model->render_only_node_flags.get_bits_direct(), model->runtime_nodes.count);
	}

	return result;
}

static bool compare_permutation_states(long a, long b, void const *compare_data)
{
	match_assert(THIS_FILE, 1761, compare_data!=NULL);

	bool result = true;
	c_permutation_states const *permutation_states = (c_permutation_states const *)compare_data;
	s_model_variant_state const *state_a = &(*permutation_states)[a];
	s_model_variant_state const *state_b = &(*permutation_states)[b];

	if (state_b->state == state_a->state)
	{
		if (state_b->state_property_flags == state_a->state_property_flags)
		{
		}
		else if (state_b->state_property_flags > state_a->state_property_flags)
		{
			result = false;
		}
	}
	else if (state_b->state > state_a->state)
	{
		result = false;
	}

	return result;
}

/* Orders the permutations of a region from the least to the most damaged. */
static bool model_region_sort_permutations_by_state(long model_index, long region_index, c_permutation_order *permutation_order)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 1793, model);
	char perumutation_map_not_valid_reason[1024] = "";
	bool reason_valid = false;
	bool success = false;

	permutation_order->set_all(NONE);

	if (model->render_model.index != NONE)
	{
		s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);
		c_permutation_states model_states;
		c_static_flags<MAXIMUM_PERMUTATIONS_PER_MODEL_REGION> model_states_found;
		bool region_found = false;

		model_states_found.clear();
		success = true;

		for (long variant_index = 0; variant_index < model->variants.count; variant_index++)
		{
			/* an original bug: this is always the first variant */
			s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, 0, s_model_variant);
			long variant_region_index;

			for (variant_region_index = 0; variant_region_index < variant->regions.count; variant_region_index++)
			{
				s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, variant_region_index, s_model_variant_region);

				if (variant_region->region_name == region->name)
				{
					for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
					{
						s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);
						bool found = false;
						long variant_permutation_index;

						for (variant_permutation_index = 0; !found && variant_permutation_index < variant_region->permutations.count; variant_permutation_index++)
						{
							s_model_variant_permutation *variant_permutation = TAG_BLOCK_GET_ELEMENT(&variant_region->permutations, variant_permutation_index, s_model_variant_permutation);

							if (variant_permutation->states.count == 0)
							{
								if (variant_permutation->permutation_name == permutation->name)
								{
									model_states_found.set(permutation_index, true);
									csmemset(&model_states[permutation_index], 0, sizeof(s_model_variant_state));
									model_states[permutation_index].permutation_name = variant_permutation->permutation_name;
									model_states[permutation_index].state = _model_state_default;
									found = true;
								}
							}
							else
							{
								if (variant_permutation->states.count == 1)
								{
									s_model_variant_state *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, 0, s_model_variant_state);

									if (strlen(string_id_get_string_const(variant_state->permutation_name)) == 0)
									{
										found = true;
									}
								}

								if (!found)
								{
									bool default_state_found = false;

									match_assert(THIS_FILE, 1857, variant_permutation->states.count>0);

									for (long state_index = 0; !found && state_index < variant_permutation->states.count; state_index++)
									{
										s_model_variant_state *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, state_index, s_model_variant_state);

										if (variant_state->state == _model_state_default)
										{
											default_state_found = true;
											break;
										}
									}

									if (!default_state_found)
									{
										if (variant_permutation->permutation_name == permutation->name)
										{
											model_states_found.set(permutation_index, true);
											csmemset(&model_states[permutation_index], 0, sizeof(s_model_variant_state));
											model_states[permutation_index].permutation_name = variant_permutation->permutation_name;
											model_states[permutation_index].state = _model_state_default;
											found = true;
										}
									}

									if (!found)
									{
										for (long state_index = 0; !found && state_index < variant_permutation->states.count; state_index++)
										{
											s_model_variant_state *variant_state = TAG_BLOCK_GET_ELEMENT(&variant_permutation->states, state_index, s_model_variant_state);

											if (variant_state->permutation_name == permutation->name)
											{
												model_states_found.set(permutation_index, true);
												model_states[permutation_index] = *variant_state;
												found = true;
											}
										}
									}
								}
							}
						}
					}

					region_found = true;
				}
			}
		}

		if (!region_found && model->variants.count > 0)
		{
			csnzprintf(perumutation_map_not_valid_reason, sizeof(perumutation_map_not_valid_reason), "model has variants, but no variant regions named %s", string_id_get_string_const(region->name));
			reason_valid = true;
		}

		if (success)
		{
			for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				(*permutation_order)[permutation_index] = permutation_index;
			}

			qsort_4byte(permutation_order, region->permutations.count, compare_permutation_states, &model_states);
		}
	}

	if (!success && reason_valid)
	{
		error(_error_category_objects, _error_silent, "### WARNING model '%s' physics model could not construct variant permutation mapping: %s", tag_get_name(model_index), perumutation_map_not_valid_reason);
	}

	return success;
}

static void model_postprocess_validate_physics_model(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 1945, model);

	if (model->physics_model.index != NONE)
	{
		s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);
		char failure_reason[k_model_error_length] = "";
		bool failed = false;

		if (!failed)
		{
			for (long phantom_type_index = 0; phantom_type_index < physics_model->phantom_types.count; phantom_type_index++)
			{
				s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, phantom_type_index, s_physics_model_phantom_type);

				if (phantom_type->marker_name != _string_id_empty_string)
				{
					if (model->render_model.index == NONE)
					{
						csnzprintf(failure_reason, sizeof(failure_reason), "phantom references marker, but there is no render model attached to model tag");
						failed = true;
						break;
					}
					else
					{
						long marker_group_index = render_model_find_marker_group_by_name(model->render_model.index, phantom_type->marker_name);

						if (marker_group_index == NONE)
						{
							csnzprintf(failure_reason, sizeof(failure_reason), "phantom can not find marker named %s in render model", string_id_get_string_const(phantom_type->marker_name));
							failed = true;
							break;
						}
					}
				}
			}
		}

		if (!failed)
		{
			if (physics_model->nodes.count > 0)
			{
				if (physics_model->nodes.count != model->runtime_nodes.count)
				{
					csstrnzcpy(failure_reason, "node counts don't match", sizeof(failure_reason));
					failed = true;
				}
				else
				{
					for (long node_index = 0; node_index < model->runtime_nodes.count; node_index++)
					{
						s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);
						s_physics_model_node *physics_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, node_index, s_physics_model_node);

						if (physics_node->parent_node_index != node->parent_node_index ||
							physics_node->first_child_node_index != node->first_child_node_index ||
							physics_node->next_sibling_node_index != node->next_sibling_node_index)
						{
							csstrnzcpy(failure_reason, "node graph doesn't match", sizeof(failure_reason));
							failed = true;
							break;
						}
					}
				}
			}
		}

		if (!failed)
		{
			for (long region_index = 0; region_index < model->runtime_regions.count; region_index++)
			{
				s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);
				long permutation_index;

				region->physics_region_index = NONE;

				for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
				{
					s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);

					permutation->physics_permutation_index = NONE;
				}
			}

			for (long physics_region_index = 0; physics_region_index < physics_model->regions.count; physics_region_index++)
			{
				s_physics_model_region *physics_region = TAG_BLOCK_GET_ELEMENT(&physics_model->regions, physics_region_index, s_physics_model_region);
				bool found = false;

				for (long region_index = 0; region_index < model->runtime_regions.count; region_index++)
				{
					s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);

					if (region->name == physics_region->name)
					{
						region->physics_region_index = (char)physics_region_index;
						found = true;
						break;
					}
				}

				if (!found)
				{
					csnzprintf(failure_reason, sizeof(failure_reason), "region '%s' has no corresponding model region", string_id_get_string_const(physics_region->name));
					failed = true;
					break;
				}
			}
		}

		if (!failed)
		{
			for (long model_region_index = 0; model_region_index < model->runtime_regions.count; model_region_index++)
			{
				s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, model_region_index, s_model_region);
				c_permutation_order permutation_index_map;

				if (region->physics_region_index != NONE)
				{
					if (!model_region_sort_permutations_by_state(model_index, model_region_index, &permutation_index_map))
					{
					}
					else
					{
						s_physics_model_region *physics_region = TAG_BLOCK_GET_ELEMENT(&physics_model->regions, region->physics_region_index, s_physics_model_region);
						long last_physics_permutation_index = NONE;
						long order_index;

						/* a permutation without physics takes those of the one before it, the first ones those of the first that has some */
						for (order_index = 0; order_index < region->permutations.count; order_index++)
						{
							long permutation_index = permutation_index_map[order_index];
							s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);
							long found_permutation_index = NONE;
							long physics_permutation_index;

							permutation->physics_permutation_index = 0;

							for (physics_permutation_index = 0; physics_permutation_index < physics_region->permutations.count; physics_permutation_index++)
							{
								s_physics_model_permutation *physics_permutation = TAG_BLOCK_GET_ELEMENT(&physics_region->permutations, physics_permutation_index, s_physics_model_permutation);

								if (physics_permutation->name == permutation->name)
								{
									found_permutation_index = physics_permutation_index;
									break;
								}
							}

							if (found_permutation_index != NONE)
							{
								permutation->physics_permutation_index = (char)found_permutation_index;

								if (last_physics_permutation_index == NONE)
								{
									long previous_order_index;

									for (previous_order_index = 0; previous_order_index < order_index; previous_order_index++)
									{
										s_model_permutation *previous_permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index_map[previous_order_index], s_model_permutation);

										previous_permutation->physics_permutation_index = (char)found_permutation_index;
									}
								}

								last_physics_permutation_index = found_permutation_index;
							}
							else
							{
								permutation->physics_permutation_index = (char)last_physics_permutation_index;
							}

							if (permutation->physics_permutation_index == NONE)
							{
								for (long physics_permutation_index = 0; physics_permutation_index < physics_region->permutations.count; physics_permutation_index++)
								{
									s_physics_model_permutation *physics_permutation = TAG_BLOCK_GET_ELEMENT(&physics_region->permutations, physics_permutation_index, s_physics_model_permutation);

									if (physics_permutation->name == _string_id_wildcard)
									{
										permutation->physics_permutation_index = (char)physics_permutation_index;
										break;
									}
								}
							}
						}
					}
				}
			}
		}

		if (failed)
		{
			error(_error_category_objects, _error_silent, "### WARNING model '%s' physics model %s (will not be physical)", tag_get_name(model_index), failure_reason);
			model->physics_model.index = NONE;
		}
	}
}

static void model_postprocess_variant_inheritance(long model_index)
{
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 2167, model);
	long variant_index;

	for (variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
		long region_index;

		for (region_index = 0; region_index < variant->regions.count; region_index++)
		{
			s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);
			long permutation_index;

			variant_region->flags &= 0;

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
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2206, used_variant_bitvector), variant_index, true);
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
						error(_error_category_objects, _error_silent, "### WARNING model '%s' variant '%s' region '%s' has more than one permutation marked as copy-all-states",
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

	for (variant_index = 0; variant_index < model->variants.count; variant_index++)
	{
		s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);
		long region_index;

		for (region_index = 0; region_index < variant->regions.count; region_index++)
		{
			s_model_variant_region *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, region_index, s_model_variant_region);

			variant_region->parent_variant_index = NONE;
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

		if (runtime_region_index != NONE && !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2571, used_region_bitvector), runtime_region_index))
		{
			variant->runtime_variant_region_indices[runtime_region_index] = (char)valid_region_count;
			valid_region_count++;
			variant_region->runtime_region_index = (char)runtime_region_index;
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2575, used_region_bitvector), runtime_region_index, true);
			model_postprocess_variant_permutations(model_index, variant_index, region_index);
		}
		else
		{
			error(_error_category_objects, _error_silent, "### WARNING model '%s' variant '%s' %s region '%s'",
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
	string_id variant_names[k_maximum_variants_per_model];
	s_model_definition *model = model_definition_get(model_index);
	match_assert(THIS_FILE, 2505, model);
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
				error(_error_category_objects, _error_silent, "### WARNING model '%s' has duplicate variant '%s'", tag_get_name(model_index), string_id_get_string_const(variant->name));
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

		model_postprocess_scenario_load_parameters(tag_index);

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
			error(_error_category_objects, _error_silent, "### ERROR model '%s' has neither a render model or a collision model", tag_get_name(tag_index));
			success = false;
		}

		if (success)
		{
			model_postprocess_materials(tag_index);
			model_postprocess_lod(tag_index);
			model_postprocess_validate_collision_model(tag_index);
			model_postprocess_validate_animation_graph(tag_index);
			model_postprocess_variant_inheritance(tag_index);
			model_postprocess_variants(tag_index);
			model_postprocess_clean_variants(tag_index);
			model_postprocess_resolve_references(tag_index);
			model_postprocess_validate_physics_model(tag_index);
			damage_info_postprocess(tag_index, for_editing);
			model_postprocess_render_only_nodes(tag_index);
		}
	}

	return success;
}

#endif // TAG_BUILD
